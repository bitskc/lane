#include "Controller.h"

#include "InstallWatcher.h"
#include "platform/platform.h"
#include "ThemeIconProvider.h"
#include "core/config.h"
#include "core/destination.h"
#include "core/discovery.h"
#include "core/launcher.h"
#include "core/matcher.h"
#include "core/repoinfo.h"
#include "core/router.h"
#include "core/unshorten.h"
#include "core/urlutil.h"
#include "lane_version.h"

#ifdef HAVE_PLASMA_ACTIVITIES
#include <PlasmaActivities/Consumer>
#include <PlasmaActivities/Info>
#endif

#include <QClipboard>
#include <QCursor>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QPointer>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QThread>
#include <QLocale>
#include <QMenu>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickStyle>
#include <QScreen>
#include <QSet>
#include <QSharedPointer>
#include <QSystemTrayIcon>
#include <QUrl>
#include <QUuid>

#include <utility>

namespace Lane
{

Controller::Controller(QObject *parent)
    : QObject(parent)
    , m_pickerModel(new PickerModel(this))
    , m_targetModel(new TargetModel(this))
    , m_ruleModel(new RuleModel(this))
    , m_updateChecker(new UpdateChecker(QStringLiteral(LANE_VERSION_STRING), this))
{
    m_configPath = defaultConfigPath();
    // First run detection must happen before reload(): a launcher who
    // starts Lane with a URL still counts as "no config yet" and gets
    // Settings after the pick finishes, not before.
    m_firstRun = !QFile::exists(m_configPath);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        m_gate.quit();
        abortExpansion();
        if (std::exchange(m_expanding, false)) {
            hideHold();
        }
    });
    m_resolver = [](const QString &url, QObject *context, std::function<void(const QString &)> done) {
        unshortenAsync(url, 1800, context, std::move(done));
    };
    m_requestToken = [](QWindow *source, std::function<void(const QString &)> done) {
        // The fallback against a compositor that never answers lives in the
        // platform implementation (see Platform::requestActivationToken).
        platform()->requestActivationToken(source, std::move(done), 300);
    };
    m_notify = [](const QString &summary, const QString &body, const QString &icon, const QString &actionId,
                  const QString &actionLabel, std::function<void()> action) {
        platform()->notify(summary, body, icon, actionId, actionLabel, std::move(action));
    };
    // Most links answer sooner than this, and then nothing is drawn.
    m_expandingDelay.setSingleShot(true);
    m_expandingDelay.setInterval(150);
    connect(&m_expandingDelay, &QTimer::timeout, this, &Controller::showExpanding);
    reload();
    if (m_firstRun) {
        // Saved at once, so quitting half way does not lose the checklist.
        m_config.firstRunSteps = QStringList();
        persist();
    }
    const DiscoveryPaths paths = defaultDiscoveryPaths();
    auto *installs = new InstallWatcher(paths.applicationDirs + paths.bundleDirs, paths.browserKeys, this);
    connect(installs, &InstallWatcher::changed, this, [this] {
        m_rescanOwed = true;
        openNextWaitingUrl();
    });
#ifdef Q_OS_MACOS
    // App icon stays the color highway SVG (Info.plist / .icns). The status
    // item uses a separate monochrome road glyph so setIsMask stays readable
    // at menubar size instead of flattening the detailed app art.
    QIcon trayIcon(QStringLiteral(":/icons/app.lane.Lane-tray.svg"));
    trayIcon.setIsMask(true);
#else
    QIcon trayIcon = QIcon::fromTheme(QStringLiteral("app.lane.Lane"), QIcon(QStringLiteral(":/icons/app.lane.Lane.svg")));
#endif
    m_tray = new QSystemTrayIcon(trayIcon, this);
    m_tray->setToolTip(QStringLiteral("Lane\nLink router"));
    // QMenu's parent must be a QWidget. The tray does not take ownership
    // (Qt docs), and Controller is not a widget, so the menu is deleted
    // in the destructor instead.
    auto *menu = new QMenu();
    // Clipboard open is the first entry so the hot path stays at the top.
    [[maybe_unused]] auto *clipAction = menu->addAction(QStringLiteral("Open clipboard URL"),
                                       this, [this]() { openClipboardUrl(); });
    m_recentMenu = menu->addMenu(QStringLiteral("Recent links"));
    updateRecentMenu();
    menu->addAction(QStringLiteral("Settings"), this, &Controller::openSettings);
    // macOS may prompt on any pasteboard read, so it reads only when the entry
    // is picked, and the entry stays enabled. Elsewhere read when the menu
    // opens: change signals do not reach an unfocused app on Plasma Wayland.
#ifndef Q_OS_MACOS
    connect(menu, &QMenu::aboutToShow, this, [clipAction = QPointer<QAction>(clipAction)]() {
        platform()->readClipboard([clipAction](const QString &text) {
            if (clipAction) {
                clipAction->setEnabled(!Lane::clipboardUrlCandidate(text).isEmpty());
            }
        });
    });
#endif
    menu->addSeparator();
    menu->addAction(QStringLiteral("Rediscover browsers"), this, &Controller::rediscover);
    m_tray->setContextMenu(menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger) {
            openSettings();
        }
    });
    m_tray->show();
    platform()->setTrayIcon(m_tray);

    connect(m_updateChecker, &UpdateChecker::statusChanged, this, &Controller::updateStateChanged);

    // Quit Lane (task D2): not on Linux, where the daemon owns routing
    // and the tray spec forbids Quit. macOS and Windows start Lane again
    // for each link, so Quit is safe and expected there.
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    menu->addSeparator();
    menu->addAction(QStringLiteral("Quit Lane"), this, &Controller::requestQuit);
#endif

    connect(m_ruleModel, &RuleModel::rulesChanged, this, [this]() {
        m_config.rules = m_ruleModel->rules();
        persist();
    });

#ifdef HAVE_PLASMA_ACTIVITIES
    // Long-lived read-only view of the activities service. All routing
    // reads come from this cached state, so a link click never blocks on
    // a D-Bus round-trip. On a desktop without kactivitymanagerd the
    // consumer simply reports the null Activity and
    // m_currentActivityId stays empty.
    m_activities = new KActivities::Consumer(this);
    connect(m_activities, &KActivities::Consumer::currentActivityChanged, this, [this](const QString &id) {
        const QString normalized = QUuid(id).isNull() ? QString() : id;
        if (normalized == m_currentActivityId) {
            return;
        }
        m_currentActivityId = normalized;
        Q_EMIT activitiesChanged();
    });
    connect(m_activities, &KActivities::Consumer::activitiesChanged, this, [this](const QStringList &) {
        Q_EMIT activitiesChanged();
    });
    connect(m_activities, &KActivities::Consumer::serviceStatusChanged, this, [this](KActivities::Consumer::ServiceStatus) {
        Q_EMIT activitiesChanged();
    });
#endif

    // The watchdog only fires while the daemon lives; Controller is the
    // long-lived process object, so owning it here keeps it out of the
    // short-lived --pick/--explain invocations. macOS polls LaunchServices
    // instead (Platform::watchesDefaultHandlerByFile is false there).
    if (platform()->watchesDefaultHandlerByFile()) {
        m_defaultWatcher = new DefaultBrowserWatcher(this);
        connect(m_defaultWatcher, &DefaultBrowserWatcher::mimeappsChanged,
                this, &Controller::onMimeappsChanged);
        m_defaultWatcher->setEnabled(m_config.watchdogEnabled);
    } else {
        // No file to watch (macOS): poll LaunchServices instead. Same
        // handler, same watchdogEnabled gate.
        m_defaultPoll = new QTimer(this);
        m_defaultPoll->setInterval(60 * 1000);
        connect(m_defaultPoll, &QTimer::timeout, this, &Controller::onMimeappsChanged);
        if (m_config.watchdogEnabled) m_defaultPoll->start();
    }
}

Controller::~Controller()
{
    // Engines must die while their context object and models are still
    // valid, not after QObject has nulled the controller in QML bindings.
    delete m_pickerEngine;
    delete m_settingsEngine;
    delete m_holdEngine;
    QMenu *menu = m_tray->contextMenu();
    m_tray->setContextMenu(nullptr);
    delete menu;
}

QString Controller::activityNameFor(const QString &id) const
{
#ifdef HAVE_PLASMA_ACTIVITIES
    if (id.isEmpty()) {
        return {};
    }
    return KActivities::Info(id).name();
#else
    Q_UNUSED(id)
    return {};
#endif
}

QString Controller::currentActivityName() const
{
    return activityNameFor(m_currentActivityId);
}

QVariantList Controller::availableActivities() const
{
    QVariantList out;
#ifdef HAVE_PLASMA_ACTIVITIES
    if (!m_activities) {
        return out;
    }
    for (const QString &id : m_activities->activities()) {
        // Keep the raw id even before the service names it; a rule bound
        // to an unnamed id still routes correctly because rule matching
        // compares ids first.
        const QString name = activityNameFor(id);
        out.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), name.isEmpty() ? id : name},
        });
    }
#endif
    return out;
}

QString Controller::appVersion() const
{
    return QStringLiteral(LANE_VERSION_STRING);
}

QString Controller::projectUrl() const
{
    return githubProjectUrl();
}

QString Controller::updateCheckState() const
{
    switch (m_updateChecker->status()) {
    case UpdateChecker::Status::Checking:
        return QStringLiteral("checking");
    case UpdateChecker::Status::UpToDate:
        return QStringLiteral("up-to-date");
    case UpdateChecker::Status::UpdateAvailable:
        return QStringLiteral("update-available");
    case UpdateChecker::Status::Failed:
        return QStringLiteral("failed");
    case UpdateChecker::Status::Idle:
        break;
    }
    return QStringLiteral("idle");
}

QString Controller::updateLastChecked() const
{
    const QDateTime checkedAt = m_updateChecker->lastCheckedAt();
    if (!checkedAt.isValid()) {
        return QString();
    }
    return QStringLiteral("Last checked %1").arg(QLocale::system().toString(checkedAt, QLocale::ShortFormat));
}

void Controller::checkForUpdates()
{
    m_updateChecker->check();
}

void Controller::openExternalUrl(const QString &url)
{
    // Informational links in Lane's own Settings window (license, project
    // page, release notes) are app chrome, not a browsing click for Lane to
    // intercept, so this hands them to the desktop's own default-browser
    // resolution (QDesktopServices::openUrl) instead of calling openUrl()
    // directly.
    //
    // What that resolves to depends on who the default browser is:
    //   - Not Lane (this machine: Zen): the desktop opens Zen directly.
    //     Lane's pipeline and picker are never involved.
    //   - Lane itself: the OS hands the URL back to Lane (the same way it
    //     would for a link clicked in any other app), and Lane's normal
    //     openUrl() pipeline decides where it goes: a direct launch, a
    //     brief hold bar, or the picker if policy says to ask. That is
    //     intentional, not a bug: being the default browser means every
    //     https link, including this one, is subject to the same policy.
    //     It always terminates in a real target being launched or offered;
    //     Controller::launch() only ever spawns real discovered browsers,
    //     never Lane itself, so there is no loop back into this function.
    if (!isSafeOpenUrl(url) || isPrivateOrLocalHost(hostOf(url)) || isTestSandbox()) {
        return;
    }
    QDesktopServices::openUrl(QUrl(url));
}

QString Controller::currentPrettyUrl() const
{
    return displayUrl(m_click.openUrl);
}

bool Controller::currentSecure() const
{
    return parseUrl(m_click.openUrl).scheme.compare(QLatin1String("https"), Qt::CaseInsensitive) == 0
        && isSafeOpenUrl(m_click.openUrl);
}

void Controller::setAlwaysForHost(bool on)
{
    m_alwaysForHost = on && alwaysBlocked().isEmpty();
    m_alwaysForApp = m_alwaysForApp && !m_alwaysForHost; // one "always" at a time
    Q_EMIT currentChanged();
}

void Controller::setAlwaysForApp(bool on)
{
    m_alwaysForApp = on && !m_click.processName.isEmpty();
    m_alwaysForHost = m_alwaysForHost && !m_alwaysForApp;
    Q_EMIT currentChanged();
}

QString Controller::alwaysBlocked() const
{
    if (isPrivateOrLocalHost(m_click.host)) {
        return QStringLiteral("Not remembered for local addresses");
    }
    // Rules come before anything remembered, even where they make Lane ask.
    const QString reason = routeUnforced().reason;
    if (reason == QLatin1String("rule") || reason == QLatin1String("conflict")) {
        return QStringLiteral("A rule already decides this link");
    }
    return {};
}

Decision Controller::routeUnforced() const
{
    Click click = m_click;
    click.forcePicker = false;
    return route(click, m_targets, m_config);
}

QString Controller::storedKey() const
{
    const Decision d = routeUnforced();
    return d.reason == QLatin1String("remembered") ? d.memoryKey : QString();
}

QString Controller::storedChoice() const
{
    const Decision d = routeUnforced();
    return d.reason == QLatin1String("remembered") ? d.target.displayName() : QString();
}

void Controller::forgetChoice()
{
    const QString key = storedKey();
    if (!key.isEmpty()) {
        forgetHost(key);
        Q_EMIT currentChanged();
    }
}

void Controller::setRememberedTarget(const QString &host, const QString &targetId)
{
    if (!m_config.remembered.contains(host) || !findTarget(m_targets, targetId)) {
        return;
    }
    m_config.remembered.insert(host, targetId);
    persist();
    Q_EMIT settingsChanged();
}

bool Controller::isDefaultBrowser() const
{
    return m_isDefaultBrowser;
}

void Controller::refreshDefaultBrowserState()
{
    // The scheme handlers are authoritative for this URL-only router.
    // A desktop's broader "default browser" setting may also own HTML
    // files, about: or unknown: URLs, which Lane must not take over.
    // The answer can take a while; only the newest question counts, so a slow
    // older one cannot undo what a later one found.
    const int question = ++m_handlerQuestion;
    platform()->queryDefaultHandler([self = QPointer<Controller>(this), question](const Platform::DefaultHandlerState &state) {
        if (self && question == self->m_handlerQuestion) {
            self->applyDefaultHandlerState(state);
        }
    });
}

void Controller::applyDefaultHandlerState(const Platform::DefaultHandlerState &state)
{
    if (!state.answered) {
        // A slow or missing xdg-mime says nothing about who the default is.
        // Keep what was known, and keep a pending alert for the next answer.
        return;
    }
    m_handlerKnown = true;
    const bool was = m_isDefaultBrowser;
    m_isDefaultBrowser = state.isDefault;
    m_defaultHandlerName = state.currentHandler;
    using Status = Platform::DefaultHandlerState::Status;
    m_defaultHandlerStatus = QLatin1String(state.status == Status::Registered ? "registered"
                                        : state.status == Status::Partial    ? "partial"
                                        : state.status == Status::OtherCopy  ? "other-copy"
                                        : state.status == Status::Declined   ? "declined"
                                                                             : "unknown");
    Q_EMIT defaultBrowserChanged();

    // Only a real takeover is worth an interruption: Lane was the
    // default before this write and is not now. A user who never opted
    // in (was==false) or who made Lane the default themselves
    // (still true after) sees nothing.
    const bool alert = std::exchange(m_alertOnTakeover, false);
    if (!alert || !was || m_isDefaultBrowser) {
        return;
    }
    platform()->notify(QStringLiteral("Default browser changed"),
                        QStringLiteral("Something replaced Lane as the default browser. Restore it from here."),
                        QStringLiteral("app.lane.Lane"),
                        QStringLiteral("restore"),
                        QStringLiteral("Restore Lane"),
                        [self = QPointer<Controller>(this)]() {
                            if (self) {
                                self->makeDefaultBrowser();
                            }
                        });
}

void Controller::onMimeappsChanged()
{
    if (!m_config.watchdogEnabled) {
        return;
    }
    m_alertOnTakeover = true;
    refreshDefaultBrowserState();
}

QString Controller::pickerPolicy() const
{
    return pickerPolicyToString(m_config.pickerPolicy);
}

void Controller::setPickerPolicy(const QString &p)
{
    m_config.pickerPolicy = pickerPolicyFromString(p);
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setPreferPwa(bool on)
{
    m_config.preferPwa = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setToastEnabled(bool on)
{
    m_config.toast = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setUnwrapO365(bool on)
{
    m_config.unwrapO365 = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setUnshorten(bool on)
{
    m_config.unshorten = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setStripTrackingParams(bool on)
{
    m_config.stripTrackingParams = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setActivityRoutingEnabled(bool on)
{
    m_config.activityRoutingEnabled = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setWatchdogEnabled(bool on)
{
    m_config.watchdogEnabled = on;
    if (m_defaultWatcher) {
        m_defaultWatcher->setEnabled(on);
    }
    if (m_defaultPoll) {
        if (on) m_defaultPoll->start();
        else m_defaultPoll->stop();
    }
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setAutostartEnabled(bool on)
{
    m_config.autostart = on;
    platform()->autostartSet(on);
    persist();
    Q_EMIT settingsChanged();
}

QString Controller::autostartMessage() const
{
    const auto s = platform()->autostartStatus();
    switch (s.error) {
    case Platform::AutostartError::RequiresApproval:
#ifdef Q_OS_WIN
        return QStringLiteral("Turned off in Task Manager > Startup apps. Turn Lane on there");
#else
        return QStringLiteral("Approval needed in System Settings > General > Login Items");
#endif
    case Platform::AutostartError::InvalidSignature:
        return QStringLiteral("This build is unsigned, so macOS cannot register a login item");
    default:
        return {};
    }
}

void Controller::setCloseOnFocusLoss(bool on)
{
    m_config.closeOnFocusLoss = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setShowUrl(bool on)
{
    m_config.showUrl = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setRecentLinks(bool on)
{
    m_config.recentLinks = on;
    persist();
    updateRecentMenu();
    Q_EMIT settingsChanged();
}

void Controller::rememberRecent(const QString &url, const QString &shown)
{
    if (!m_config.recentLinks) {
        return;
    }
    // Host and path only: user info and query strings often carry secrets.
    QString label = QUrl(shown).toDisplayString(QUrl::RemoveScheme | QUrl::RemoveUserInfo | QUrl::RemoveQuery
                                                | QUrl::RemoveFragment);
    if (label.startsWith(QLatin1String("//"))) {
        label.remove(0, 2);
    }
    if (label.size() > 60) {
        label = label.left(40) + QChar(0x2026) + label.right(19);
    }
    m_recent.removeIf([&url](const Recent &r) { return r.url == url; });
    m_recent.prepend({url, label});
    if (m_recent.size() > 10) {
        m_recent.removeLast();
    }
    updateRecentMenu();
}

void Controller::forgetRecent(const QString &url)
{
    if (m_recent.removeIf([&url](const Recent &r) { return r.url == url; })) {
        updateRecentMenu();
    }
}

void Controller::updateRecentMenu()
{
    if (!m_config.recentLinks) {
        m_recent.clear();
    }
    if (!m_recentMenu) {
        return; // the constructor loads the config before it builds the tray
    }
    m_recentMenu->clear();
    for (const Recent &r : std::as_const(m_recent)) {
        // "&&" is a literal ampersand; a single one would mark a mnemonic.
        QString text = r.label;
        text.replace(QLatin1Char('&'), QLatin1String("&&"));
        m_recentMenu->addAction(text, this, [this, url = r.url] {
            // Queued: opening it rebuilds the menu this action belongs to.
            QMetaObject::invokeMethod(this, [this, url] { openUrl(url, true); }, Qt::QueuedConnection);
        });
    }
    m_recentMenu->addSeparator();
    m_recentMenu->addAction(QStringLiteral("Clear"), this, [this] {
        m_recent.clear();
        m_again = {};
        QMetaObject::invokeMethod(this, &Controller::updateRecentMenu, Qt::QueuedConnection);
    });
    m_recentMenu->menuAction()->setVisible(m_config.recentLinks);
    m_recentMenu->setEnabled(!m_recent.isEmpty());
}

void Controller::setDefaultTargetId(const QString &id)
{
    m_config.defaultTargetId = id;
    persist();
    Q_EMIT settingsChanged();
}

QString Controller::activityDefaultTarget(const QString &activityId) const
{
    return keptTargetId(m_config.activityDefaults.value(activityId));
}

void Controller::setActivityDefaultTarget(const QString &activityId, const QString &targetId)
{
    if (activityId.isEmpty()) {
        return;
    }
    if (targetId.isEmpty()) {
        m_config.activityDefaults.remove(activityId);
    } else {
        m_config.activityDefaults.insert(activityId, targetId);
    }
    persist();
    Q_EMIT settingsChanged();
}

QStringList Controller::targetIds() const
{
    QStringList ids;
    for (const auto &t : m_targets) {
        if (!t.hidden) {
            ids << t.id;
        }
    }
    return ids;
}

QStringList Controller::targetNames() const
{
    QStringList names;
    for (const auto &t : m_targets) {
        if (!t.hidden) {
            names << t.displayName();
        }
    }
    return names;
}

QString Controller::fallbackNotice() const
{
    const Target *chosen = findTarget(m_targets, m_config.defaultTargetId);
    if (!chosen || !chosen->hidden) {
        return {};
    }
    const Target *used = defaultTarget(m_targets, m_config);
    const QString off = chosen->displayName() + QStringLiteral(" is turned off, so it is not used as the fallback. ");
    return used ? QString(off + QStringLiteral("Lane uses ") + used->displayName() + QStringLiteral(" instead."))
                : QString(off + QStringLiteral("There is nothing else to fall back to."));
}

QStringList Controller::rememberedHosts() const
{
    return m_config.remembered.keys();
}

void Controller::setHoldAutoOpen(bool on)
{
    m_config.holdAutoOpen = on;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setHoldMs(int ms)
{
    // One range everywhere: schema minimum/maximum, the Preferences
    // spinbox, and this setter all agree on 400-5000 ms.
    ms = qBound(400, ms, 5000);
    if (ms == m_config.holdMs) {
        return;
    }
    m_config.holdMs = ms;
    persist();
    Q_EMIT settingsChanged();
}

void Controller::setDestinationIndex(int idx)
{
    idx = qBound(0, idx, qMax(0, m_destinationLadder.size() - 1));
    if (idx == m_destinationIndex) {
        return;
    }
    m_destinationIndex = idx;
    Q_EMIT currentChanged();
}

QString Controller::currentDestinationKey() const
{
    if (m_destinationLadder.isEmpty()) {
        return m_click.host;
    }
    return m_destinationLadder.value(m_destinationIndex, m_destinationLadder.constFirst());
}

bool Controller::canReadShift() const
{
    return platform()->canReadShift();
}

bool Controller::canReadSender() const
{
    return platform()->canReadSender();
}

void Controller::handleArgs(const QStringList &args, bool shiftHeld, const QString &sender)
{
    QStringList rest = args;
    // Both callers pass argv verbatim (QCoreApplication::arguments() at
    // startup, KDBusService::activateRequested's args on D-Bus Activate),
    // so argv[0] is always the program name. Strip it unconditionally:
    // matching on the name would treat a renamed binary's argv[0] as a
    // URL to open.
    if (!rest.isEmpty()) {
        rest.removeFirst();
    }
    bool daemon = false;
    bool forcePicker = false;
    QStringList urls;
    bool useClipboard = false;
    for (const QString &a : rest) {
        if (a == QLatin1String("--daemon")) {
            daemon = true;
        } else if (a == QLatin1String("--pick") || a == QLatin1String("-p")) {
            forcePicker = true;
        } else if (a == QLatin1String("--clipboard")) {
            useClipboard = true;
        } else if (a == QLatin1String("--settings") || a == QLatin1String("--configure")) {
            openSettings();
        } else if (a == QLatin1String("--rediscover")) {
            rediscover();
        } else if (!a.startsWith(QLatin1Char('-'))) {
            urls << a;
        }
    }
    if (useClipboard) {
        openClipboardUrl(forcePicker);
        return;
    }
    if (!urls.isEmpty()) {
        forcePicker = forcePicker || shiftHeld;
        const QString first = urls.takeFirst();
        for (const QString &u : std::as_const(urls)) {
            m_waitingUrls.append({u, forcePicker, QString(), sender});
        }
        openUrl(first, forcePicker, sender);
        return;
    }
#ifndef Q_OS_MACOS
    // Bare argv on Linux means "the user typed lane": onboarding opens
    // Settings. On macOS argv is always bare (links arrive through
    // QFileOpenEvent and login items launch with no args), so Settings
    // here must wait for maybeFirstRunSettings in main.cpp.
    if (!daemon && rest.isEmpty()) {
        openSettings();
    }
#else
    Q_UNUSED(daemon);
#endif
}

void Controller::openNextWaitingUrl()
{
    if (m_gate.inFlight() || m_gate.quitting() || m_pendingLaunches > 0
        || (m_pickerWindow && m_pickerWindow->isVisible())
        || (m_holdWindow && m_holdWindow->isVisible())) {
        return; // openUrl's end, the window's visibleChanged or the launch calls again
    }
    if (std::exchange(m_rescanOwed, false)) {
        reload(); // never under a picker or a click: see above
    }
    if (!m_failed.isEmpty()) {
        offerAgain(m_failed.takeFirst());
        return;
    }
    // Clicks queued behind a resolve go before the rest of a command line.
    ClickGate::Pending next;
    if (!m_gate.takeNext(&next)) {
        if (m_waitingUrls.isEmpty()) {
            return;
        }
        next = m_waitingUrls.takeFirst();
    }
    if (!next.activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", next.activationToken.toLocal8Bit());
    }
    m_nextClickWaited = true;
    openUrl(next.url, next.forcePicker, next.sender);
    m_nextClickWaited = false;
}

void Controller::openClipboardUrl(bool forcePicker)
{
    // The read may answer after the activation token of this request is gone
    // from the environment, so take it now and put it back for openUrl.
    const QByteArray token = qgetenv("XDG_ACTIVATION_TOKEN");
    qunsetenv("XDG_ACTIVATION_TOKEN");
    platform()->readClipboard([self = QPointer<Controller>(this), forcePicker, token](const QString &raw) {
        if (!self) {
            return;
        }
        // Scheme-less host/path strings are promoted here so
        // "developer.apple.com/enroll" on the pasteboard behaves like the
        // same text routed through normalizeInput on the click path.
        const QString text = Lane::clipboardUrlCandidate(raw);
        if (text.isEmpty()) {
            qInfo("Lane: --clipboard ignored; clipboard does not hold an http(s) URL");
#ifdef Q_OS_MACOS
            // Qt's tray message uses a notification API newer macOS drops.
            self->m_notify(QStringLiteral("Lane"), QStringLiteral("No URL on the clipboard"),
                           QStringLiteral("app.lane.Lane"), {}, {}, {});
#else
            if (self->m_tray) {
                self->m_tray->showMessage(QStringLiteral("Lane"),
                                          QStringLiteral("No URL on the clipboard"),
                                          QSystemTrayIcon::Information, 3000);
            }
#endif
            return;
        }
        if (!token.isEmpty()) {
            qputenv("XDG_ACTIVATION_TOKEN", token);
        }
        self->openUrl(text, forcePicker);
    });
}

void Controller::openUrl(const QString &url, bool forcePicker, const QString &sender)
{
    // lane:open?url=<encoded> arrives through the registered lane://
    // scheme (desktop Action on Linux, LaunchServices on macOS). Unwrap
    // before the ClickGate so the gate never holds a lane:// wrapper as
    // a "click". unwrapLaneUrl already ran the inner URL through
    // isSafeOpenUrl; a wrapped value that fails is a silent drop.
    const QString unwrapped = unwrapLaneUrl(url);
    if (!unwrapped.isEmpty()) {
        return openUrl(unwrapped, forcePicker, sender);
    }

    // KDBusService sets XDG_ACTIVATION_TOKEN in Lane's own environment for
    // the duration of the activateRequested/openRequested signal when the
    // click that invoked Lane carried one, and unsets it again right after
    // (see KDBusService::activateRequested docs). The first invocation
    // (no daemon running yet) can also inherit one directly at process
    // start. Either way, capture and consume it now so a later click that
    // carries no token of its own can never reuse a stale one.
    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN");
    if (!token.isEmpty()) {
        qunsetenv("XDG_ACTIVATION_TOKEN");
    }

    // Whatever ends this call, the next URL of the same command gets a turn.
    // Queued, so it runs after the picker or hold bar for this one is up.
    const auto next = qScopeGuard([this] {
        QMetaObject::invokeMethod(this, &Controller::openNextWaitingUrl, Qt::QueuedConnection);
    });
    if (url.trimmed().isEmpty()) {
        qInfo("Lane: ignoring an empty URL");
        return;
    }

    QString dropped;
    switch (m_gate.enter({url, forcePicker, token, sender}, &dropped)) {
    case ClickGate::Entry::Quit:
        // Lane is quitting. A click arriving now would start a full resolve
        // (a network round trip per shortener hop) only to be discarded,
        // so it never starts.
        return;
    case ClickGate::Entry::Queued:
        // A short link is still expanding, for up to ~1.8 s per hop. The
        // gate kept this one, with its own activation token.
        if (!dropped.isEmpty()) {
            qWarning("Lane: dropping a queued link open past the cap of %lld: %s",
                     static_cast<long long>(ClickGate::kMaxPending), qPrintable(hostOf(dropped)));
        }
        return;
    case ClickGate::Entry::Run:
        break;
    }

    m_pendingActivationToken = token;

    // A container made, renamed or deleted since the scan. Never under an open
    // picker: launch() checks the one that is picked there.
    if (!(m_pickerWindow && m_pickerWindow->isVisible()) && containersChanged(m_targets)) {
        reload();
    }

    if (m_holdAnimation && m_holdAnimation->state() == QAbstractAnimation::Running) {
        // Newest click wins: the in-flight hold's launch is discarded.
        // Deliberate policy (the user just asked about a different link),
        // but it must not be a silent drop.
        qInfo() << "Lane: discarding hold on" << hostOf(m_holdClick.openUrl) << "- superseded by a newer click";
        m_holdAnimation->stop();
        hideHold();
    }

    // Sender and Activity are those of the moment of the click, not of
    // whenever the expansion answers.
    m_resolving = {url, forcePicker, m_nextClickWaited, sender, {}, {}, {}, {}};
    // Activity context rides on the click, not the config: while routing
    // is off or no Activity is known both fields stay empty, and matcher/
    // router treat that as "no Activity in effect".
    if (m_config.activityRoutingEnabled) {
        m_resolving.activityId = m_currentActivityId;
        m_resolving.activityName = currentActivityName();
    }
    resolveClick();
}

bool Controller::editLink(const QString &text)
{
    if (text == m_click.editUrl) {
        return true; // nothing changed
    }
    const QString url = clipboardUrlCandidate(text); // adds https:// to a bare host
    if (url.isEmpty() || !isSafeOpenUrl(normalizeInput(url))) {
        m_pickerNotice = QStringLiteral("Enter an http or https address, without a user name or password");
        Q_EMIT pickerNoticeChanged();
        return false;
    }
    QString dropped;
    if (m_gate.enter({url, true, QString(), QString()}, &dropped) != ClickGate::Entry::Run) {
        return false;
    }
    // The same click with another address: sender and Activity stay.
    m_resolving.editedFrom << m_click.originalUrl;
    m_resolving.url = url;
    m_resolving.forcePicker = true;
    m_resolving.waited = false;
    m_resolving.expanded.clear();
    resolveClick();
    if (m_gate.inFlight()) {
        hidePicker(); // a short link: the rows still belong to the old one
    }
    return true;
}

void Controller::resolveClick()
{
    // The pipeline is run again after each hop, against the answers so far, so
    // its shortener, safety, loop and hop-limit checks stay in one place.
    QString missing;
    const Click click = runPipeline(m_resolving.url, m_config, [this, &missing](const QString &url) {
        const auto known = m_resolving.expanded.constFind(url);
        if (known != m_resolving.expanded.cend()) {
            return known.value();
        }
        missing = url;
        return url;
    });
    if (missing.isEmpty()) {
        finishClick(click);
        return;
    }
    if (!m_expansion) {
        m_expansion = new QObject(this);
        m_expandingDelay.start();
    }
    m_resolver(missing, m_expansion,
               [self = QPointer<Controller>(this), generation = m_generation, missing](const QString &expanded) {
                   if (!self || generation != self->m_generation) {
                       return; // cancelled, or Lane is going away
                   }
                   self->m_resolving.expanded.insert(missing, expanded);
                   self->resolveClick();
               });
}

void Controller::abortExpansion()
{
    ++m_generation;
    m_expandingDelay.stop();
    if (m_expansion) {
        // Later: this may run inside the request's own finished signal.
        m_expansion->deleteLater();
        m_expansion = nullptr;
    }
}

QString Controller::expandingHost() const
{
    return hostOf(m_resolving.url);
}

void Controller::showExpanding()
{
    m_expanding = true;
    Q_EMIT expandingChanged();
    // An earlier link's picker must not sit under the card.
    hidePicker();
    ensureHoldEngine();
    if (m_holdWindow) {
        m_holdWindow->show();
        m_holdWindow->requestActivate();
    }
}

void Controller::finishClick(Click click)
{
    abortExpansion();
    if (m_gate.quitting()) {
        m_gate.finish();
        return;
    }
    m_click = std::move(click);
    m_click.forcePicker = m_resolving.forcePicker;
    m_click.processName = m_resolving.sender;
    m_click.activityId = m_resolving.activityId;
    m_click.activityName = m_resolving.activityName;
    m_alwaysForHost = false;
    m_alwaysForApp = false;

    const Decision d = route(m_click, m_targets, m_config);
    if (d.reason != QLatin1String("blocked") && !m_resolving.noRecent) {
        rememberRecent(m_click.originalUrl, m_click.matchUrl);
    }

    m_destinationLadder = Lane::destinationLadder(m_click.matchUrl);
    const Target *suggested = d.action == Decision::Action::Launch ? &d.target : nullptr;
    m_destinationIndex = Lane::suggestedLadderIndex(m_click.matchUrl, suggested);
    // A stored choice starts on its own entry, so ticking the box replaces it.
    if (const int stored = m_destinationLadder.indexOf(storedKey()); stored >= 0) {
        m_destinationIndex = stored;
    }

    Q_EMIT currentChanged();
    // Cleared first: a hold reuses the card and must not draw as expanding.
    const bool card = std::exchange(m_expanding, false);
    if (card) {
        Q_EMIT expandingChanged();
    }
    applyDecision(d, card);
    if (card && !(m_holdAnimation && m_holdAnimation->state() == QAbstractAnimation::Running)) {
        hideHold();
    }
    m_pickerWasWaiting = m_resolving.waited && m_pickerWindow && m_pickerWindow->isVisible();

    m_gate.finish();

    // Commands that arrived during the nested loop run now that nothing is
    // in flight. Settings reloads, so it covers a rediscover that arrived
    // with it. Both are no-ops after quit.
    const ClickGate::Followup followup = m_gate.takeFollowup();
    if (followup.settings) {
        openSettings();
    } else if (followup.rediscover) {
        reload();
    }

    // The next link must not replace a picker this one left up, nor overtake a
    // launch that is still waiting for its token. It stays queued until then.
    // A hold bar is superseded at once: the newest click wins there.
    ClickGate::Pending queued;
    if (!(m_pickerWindow && m_pickerWindow->isVisible()) && m_pendingLaunches == 0 && m_gate.takeNext(&queued)) {
        if (!queued.activationToken.isEmpty()) {
            qputenv("XDG_ACTIVATION_TOKEN", queued.activationToken.toLocal8Bit());
        }
        openUrl(queued.url, queued.forcePicker, queued.sender);
    }
    QMetaObject::invokeMethod(this, &Controller::openNextWaitingUrl, Qt::QueuedConnection);
}

bool Controller::matchesSearch(const QString &typed, const QString &targetId, const QString &name) const
{
    const Target *t = findTarget(m_targets, targetId);
    // The discovered name too, so a renamed destination is still found by it.
    return containsWords(typed, t ? searchFields(*t) << t->discoveredName() : QStringList{name});
}

void Controller::pick(int row)
{
    const Target t = m_pickerModel->targetAt(row);
    if (t.id.isEmpty()) {
        return;
    }
    pickId(t.id);
}

void Controller::pickId(const QString &id)
{
    const Target *t = findTarget(m_targets, id);
    if (!t) {
        // Removed by a rescan while the picker was open.
        m_pickerNotice = QStringLiteral("That destination is no longer available");
        Q_EMIT pickerNoticeChanged();
        return;
    }
    pickTarget(*t);
}

void Controller::pickNewWindow(const QString &targetId)
{
    const Target *t = findTarget(m_targets, targetId);
    const Target variant = t ? newWindowVariant(*t) : Target();
    if (variant.id.isEmpty()) {
        m_pickerNotice = t ? QString(QStringLiteral("No new window option for ") + t->displayName())
                           : QStringLiteral("No new window option available");
        Q_EMIT pickerNoticeChanged();
        return;
    }
    pickTarget(variant);
}

void Controller::pickTarget(const Target &target)
{
    const Target *t = &target;
    if (m_alwaysForHost && !m_click.host.isEmpty() && t->kind != Kind::Action
        && isSafeOpenUrl(m_click.openUrl) && !isPrivateOrLocalHost(m_click.host)) {
        const QString key = currentDestinationKey();
        // A longer entry that matches this link would go on winning.
        const QStringList keys = m_config.remembered.keys();
        for (const QString &old : keys) {
            if (old.size() > key.size() && destinationKeyMatches(old, m_click.matchUrl)) {
                m_config.remembered.remove(old);
            }
        }
        m_config.remembered.insert(key, t->id);
        persist();
        // An open Settings window lists remembered hosts off
        // settingsChanged; without this the new entry is invisible
        // there until some unrelated mutation emits it.
        Q_EMIT settingsChanged();
    }
    if (m_alwaysForApp && t->kind != Kind::Action && isSafeOpenUrl(m_click.openUrl)) {
        m_ruleModel->addAppRule(m_click.processName, t->id);
        Q_EMIT settingsChanged();
        // Shown even with toasts off: one keypress made a lasting, broad rule.
        platform()->notify(QStringLiteral("Rule added"),
                           QStringLiteral("For links from %1: %2. Rules higher on the Rules page still come first.")
                               .arg(m_click.processName, t->displayName()),
                           QStringLiteral("app.lane.Lane"));
    }
    if (t->id == QLatin1String("action:copy")) {
        hidePicker();
        copyCurrent();
        return;
    }
    // Request the activation token while the picker window still holds
    // focus (below), then dismiss it: dismissing releases the layer-shell
    // exclusive keyboard grab, which must happen before the launched
    // target's window can take focus, but requesting the token needs the
    // window's still-fresh input event first.
    QWindow *window = (m_pickerWindow && m_pickerWindow->isVisible()) ? m_pickerWindow.data() : nullptr;
    requestActivationAndLaunch(*t, QStringLiteral("picker"), window, m_click);
    hidePicker();
}

void Controller::pickOriginal(const QString &targetId)
{
    if (linkChanges().isEmpty()) {
        return;
    }
    if (!findTarget(m_targets, targetId)) {
        pickId(targetId); // says it is gone; the picker keeps the cleaned link
        return;
    }
    // launch() runs the same safety check on this as on any other link.
    m_click.openUrl = m_click.originalUrl;
    m_click.expanded = false;
    m_click.unwrapped = false;
    m_click.removedFromOpen = 0;
    Q_EMIT currentChanged();
    pickId(targetId);
}

void Controller::pickPrivate(const QString &targetId)
{
    const Target *t = findTarget(m_targets, targetId);
    if (!t) {
        // Unresolvable id must not fail silently (that's how the delegate
        // targetId bug hid). Surface the same fail-closed notice.
        qWarning() << "Lane: pickPrivate got unknown target id" << targetId;
        m_pickerNotice = QStringLiteral("No private mode available");
        Q_EMIT pickerNoticeChanged();
        return;
    }
    const Target priv = privateCounterpart(m_targets, *t);
    if (priv.id.isEmpty()) {
        // Fail closed: never launch a normal window as a fallback. Leave
        // the picker open so the notice is visible and the user can try a
        // different target.
        m_pickerNotice = QStringLiteral("No private mode for ") + t->displayName();
        Q_EMIT pickerNoticeChanged();
        return;
    }
    // Deliberately does not go through pickId(): this bypasses
    // alwaysForHost/remembered persistence entirely so an ephemeral
    // Alt+P launch leaves no trace in config.remembered.
    QWindow *window = (m_pickerWindow && m_pickerWindow->isVisible()) ? m_pickerWindow.data() : nullptr;
    requestActivationAndLaunch(priv, QStringLiteral("picker-private"), window, m_click);
    hidePicker();
}

void Controller::clearPickerNotice()
{
    if (m_pickerNotice.isEmpty()) {
        return;
    }
    m_pickerNotice.clear();
    Q_EMIT pickerNoticeChanged();
}

void Controller::cancelPicker()
{
    hidePicker();
}

void Controller::copyCurrent()
{
    if (auto *clip = QGuiApplication::clipboard()) {
        const QString safe = sanitizedOpenUrl(m_click.openUrl);
        clip->setText(safe.isEmpty() ? displayUrl(m_click.openUrl) : safe);
    }
    hidePicker();
}

void Controller::emailCurrent()
{
    // Footer action sibling of copyCurrent(): routes the open URL through
    // the discovered action:email target (xdg-email) exactly as a list pick
    // would, minus always-remember persistence (Action kind is excluded by
    // pickId already).
    pickId(QStringLiteral("action:email"));
}

void Controller::openSettings()
{
    // A Settings open while a short link expands would reload targets under
    // the click that is still being routed, so it waits for that click. At quit it is
    // refused outright.
    if (!m_gate.requestSettings()) {
        return;
    }
    // An explicit Settings open does the onboarding job the first-run flag
    // was waiting to do, so it is consumed here and the later launch does
    // not open Settings a second time.
    m_firstRun = false;
    // Rescan browsers/profiles/containers when settings opens so the
    // Browsers & apps page and picker are not stuck on whatever the daemon
    // discovered at startup (e.g. after a Lane upgrade or a new Flatpak
    // browser install) until the user finds Rediscover on Overview. Skip
    // the rescan if the settings window is already open and visible: a
    // second tray activation while the user is mid-edit must not reset
    // models or prune remembered hosts out from under them on a transient
    // discovery miss.
    if (!(m_settingsWindow && m_settingsWindow->isVisible())) {
        reload();
    }
    refreshDefaultBrowserState();
    ensureSettingsEngine();
    if (m_settingsWindow) {
        m_settingsWindow->show();
        m_settingsWindow->requestActivate();
        m_settingsWindow->raise();
    }
}

void Controller::rediscover()
{
    // Remote callers (D-Bus Rescan action, CommandLine argv from a second
    // instance) can spam this. The gate owns the rate-limit window; inside
    // it we schedule one trailing rescan at window end (deduped by
    // m_rediscoverPending) instead of dropping the request, so
    // "edit config; lane --rediscover" always lands.
    switch (m_gate.requestRediscover()) {
    case ClickGate::Rediscover::RunNow:
        reload();
        return;
    case ClickGate::Rediscover::Deferred:
    case ClickGate::Rediscover::Refused:
        // In flight: the gate's follow-up runs the rescan itself.
        // Quitting: refused outright. Neither schedules a trailing timer.
        return;
    case ClickGate::Rediscover::QueueTrailing:
        break;
    }
    if (m_rediscoverPending) {
        return; // a trailing rescan for this burst is already scheduled
    }
    m_rediscoverPending = true;
    QTimer::singleShot(m_gate.trailingDelayMs(), this, [self = QPointer<Controller>(this)]() {
        if (!self) {
            return;
        }
        self->m_rediscoverPending = false;
        // The window is over by the time this fires; the recursive call
        // takes RunNow or defers to the gate again.
        self->rediscover();
    });
    qInfo("Lane: rediscover request queued (rate-limited)");
}

void Controller::makeDefaultBrowser()
{
    platform()->makeDefaultHandler([self = QPointer<Controller>(this)](bool) {
        if (!self) {
            return;
        }
        self->refreshDefaultBrowserState();
    });
}

void Controller::requestQuit()
{
    // Cancel an in-flight interaction first: a Quit that closed the app
    // mid-pick would silently drop the link the user just clicked. The
    // second Quit (nothing pending) exits. URLs still waiting their turn go
    // now, or each cancel would just bring up the next picker.
    m_waitingUrls.clear();
    m_gate.clearPending();
    if (m_pickerWindow && m_pickerWindow->isVisible()) {
        cancelPicker();
        return;
    }
    if (m_holdWindow && m_holdWindow->isVisible()) {
        cancelHold();
        return;
    }
    QCoreApplication::quit();
}

void Controller::hideTarget(const QString &id, bool hidden)
{
    hideTargets({id}, hidden);
}

void Controller::hideTargets(const QStringList &ids, bool hidden)
{
    for (const QString &id : ids) {
        m_config.hiddenTargetIds.removeAll(id);
        // Or a choice saved against an old id would outlive this one.
        if (const Target *t = findTarget(m_targets, id)) {
            for (const QString &alias : t->aliasIds) {
                m_config.hiddenTargetIds.removeAll(alias);
            }
        }
        if (hidden) {
            m_config.hiddenTargetIds.append(id);
        }
    }
    persist();
    // Hiding cannot change what is installed, so reapply config onto the
    // already-discovered list instead of re-scanning every desktop file,
    // Gecko profile, Chromium Local State, and PWA manifest again.
    m_targets = applyConfigToTargets(m_targets, m_config);
    m_targetModel->setTargets(m_targets);
    Q_EMIT settingsChanged();
}

void Controller::hideBrowser(const QString &browserId, bool hidden)
{
    m_config.hiddenBrowsers.removeAll(browserId);
    if (hidden) {
        m_config.hiddenBrowsers.append(browserId);
    }
    persist();
    m_targets = applyConfigToTargets(m_targets, m_config);
    m_targetModel->setTargets(m_targets);
    Q_EMIT settingsChanged();
}

QString Controller::displayNameFor(const QString &id) const
{
    if (const Target *t = findTarget(m_targets, id)) {
        return t->displayName();
    }
    return id;
}

QString Controller::rememberedTarget(const QString &host) const
{
    return m_config.remembered.value(host);
}

void Controller::forgetHost(const QString &host)
{
    m_config.remembered.remove(host);
    persist();
    Q_EMIT settingsChanged();
}

bool Controller::targetExists(const QString &id) const
{
    return findTarget(m_targets, id) != nullptr;
}

QString Controller::keptTargetId(const QString &id) const
{
    const Target *t = findTarget(m_targets, id);
    return t ? t->id : id;
}

bool Controller::targetHidden(const QString &id) const
{
    const Target *t = findTarget(m_targets, id);
    return t && t->hidden;
}

int Controller::activityIndex(const QString &activity) const
{
    const QString wanted = activity.trimmed();
    const QVariantList all = availableActivities();
    for (const QString &key : {QStringLiteral("id"), QStringLiteral("name")}) {
        for (int i = 0; i < all.size(); ++i) {
            if (all.at(i).toMap().value(key).toString().compare(wanted, Qt::CaseInsensitive) == 0) {
                return i;
            }
        }
    }
    return -1;
}

QStringList Controller::danglingRememberedHosts() const
{
    return danglingRememberedKeys(m_targets, m_config);
}

void Controller::clearDeadRemembered()
{
    // Explicit, user-confirmed action (the Settings "Clear dead" button).
    // reload() never auto-prunes: a discovery false negative that lasts
    // for the process lifetime (bare systemd unit missing XDG_DATA_DIRS,
    // Flatpak export dir mid-update) looks identical to an uninstall, and
    // any grace counted in reloads still deletes the user's routing
    // decision. At match time the router walks past a dangling key to the
    // next-best live remembered key, so a dead entry shadows nothing; it
    // stays visible on the Rules page until cleared.
    const QStringList dead = danglingRememberedKeys(m_targets, m_config);
    if (dead.isEmpty()) {
        return;
    }
    for (const auto &host : dead) {
        m_config.remembered.remove(host);
    }
    persist();
    Q_EMIT settingsChanged();
}

QString Controller::addCustomTarget(const QString &name, const QString &command)
{
    Target t;
    QString error;
    if (!parseCustomCommand(command, &t, &error)) {
        qWarning() << "Lane: rejected custom handler:" << error;
        return error;
    }
    t.name = name.trimmed().isEmpty() ? QFileInfo(t.exec).fileName() : name.trimmed();
    t.browserName = QStringLiteral("Custom");
    t.subtitle = QStringLiteral("Custom");
    t.id = QStringLiteral("custom:") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    t.icon = QStringLiteral("application-x-executable");
    m_config.customTargets.append(t);
    persist();
    // Adding a custom target cannot change what is installed, so reapply
    // config onto the already-discovered list instead of re-scanning every
    // desktop file, Gecko profile, Chromium Local State, and PWA manifest
    // again: the fresh id is not present in m_targets yet, so
    // applyConfigToTargets() appends it exactly as it would onto a freshly
    // discovered list.
    m_targets = applyConfigToTargets(m_targets, m_config);
    m_targetModel->setTargets(m_targets);
    Q_EMIT settingsChanged();
    return {};
}

void Controller::removeCustomTarget(const QString &id)
{
    QList<Target> kept;
    for (const auto &t : m_config.customTargets) {
        if (t.id != id) {
            kept.append(t);
        }
    }
    m_config.customTargets = kept;
    persist();
    // Removing a custom target cannot change what is installed, so drop it
    // from the already-discovered list instead of re-scanning every desktop
    // file, Gecko profile, Chromium Local State, and PWA manifest again.
    // applyConfigToTargets() only appends customTargets that are missing by
    // id, it never removes, so the entry must be erased here; the reapply
    // below then keeps hidden/alias/order consistent like the siblings.
    QList<Target> remaining;
    remaining.reserve(m_targets.size());
    for (const auto &t : m_targets) {
        if (t.id != id) {
            remaining.append(t);
        }
    }
    m_targets = remaining;
    m_targets = applyConfigToTargets(m_targets, m_config);
    m_targetModel->setTargets(m_targets);
    Q_EMIT settingsChanged();
}

void Controller::renameTarget(const QString &id, const QString &name)
{
    const QString trimmed = name.trimmed();
    if (const Target *t = findTarget(m_targets, id)) {
        for (const QString &alias : t->aliasIds) {
            m_config.targetAliases.remove(alias);
        }
    }
    if (trimmed.isEmpty()) {
        m_config.targetAliases.remove(id);
    } else {
        m_config.targetAliases.insert(id, trimmed);
    }
    for (auto &t : m_config.customTargets) {
        if (t.id == id) {
            t.name = trimmed.isEmpty() ? QFileInfo(t.exec).fileName() : trimmed;
            // Custom targets have no discovered name to fall back to like
            // browsers/PWAs do, so the live list's copy must be kept in
            // sync directly: applyConfigToTargets() below only appends
            // customTargets that are not already present by id, it never
            // refreshes fields on an entry that is already there.
            for (auto &live : m_targets) {
                if (live.id == id) {
                    live.name = t.name;
                    break;
                }
            }
            break;
        }
    }
    persist();
    // Renaming cannot change what is installed, so reapply config onto the
    // already-discovered list instead of re-scanning everything again.
    m_targets = applyConfigToTargets(m_targets, m_config);
    m_targetModel->setTargets(m_targets);
    Q_EMIT settingsChanged();
}

void Controller::moveTarget(const QString &id, int newIndex)
{
    moveTargets({id}, newIndex);
}

void Controller::moveTargets(const QStringList &ids, int newIndex)
{
    m_config.targetOrder = moveIdsAmongSiblings(m_targets, ids, newIndex);
    persist();
    // Reordering cannot change what is installed, so reapply config onto
    // the already-discovered list instead of re-scanning everything again.
    m_targets = applyConfigToTargets(m_targets, m_config);
    m_targetModel->setTargets(m_targets);
    Q_EMIT settingsChanged();
}

void Controller::reload()
{
    m_config = loadConfig(m_configPath);
    m_config.autostart = platform()->autostartEnabled();
    updateRecentMenu();
    m_targets = applyConfigToTargets(discoverTargets(defaultDiscoveryPaths()), m_config);
    if (m_config.defaultTargetId.isEmpty()) {
        if (const Target *t = defaultTarget(m_targets, m_config)) {
            m_config.defaultTargetId = t->id;
        }
    }
    m_targetModel->setTargets(m_targets);
    m_ruleModel->setRules(m_config.rules);
    // Deliberately does not auto-prune dangling remembered hosts. See
    // clearDeadRemembered(): only the explicit Rules-page action may
    // delete a user's routing decision.
    refreshDefaultBrowserState();
    Q_EMIT settingsChanged();
}

void Controller::persist()
{
    m_config.rules = m_ruleModel->rules();
    if (!saveConfig(m_configPath, m_config)) {
        // saveConfig() writes via QSaveFile, which only fails on a real
        // problem (disk full, permissions, ~/.config/lane unwritable,
        // ...), not a race with itself. Every settings/rule/target change
        // funnels through persist(), so this is the single place that can
        // tell the user their change was not actually saved instead of
        // silently discarding the failure and letting them believe it
        // was, only to find it gone on the next restart.
        platform()->notify(QStringLiteral("Could not save settings"),
                            QStringLiteral("Lane could not write its config file. This change may be lost on restart."),
                            QStringLiteral("dialog-error"));
    }
}

void Controller::applyDecision(const Decision &d, bool expandingCard)
{
    if (d.action == Decision::Action::Pick) {
        if (expandingCard) {
            hideHold(); // before the picker takes the keyboard
        }
        if (d.reason == QLatin1String("blocked")) {
            // Every row in the picker would fail the same isSafeOpenUrl()
            // check the moment it was launched (see launch() below), so a
            // picker here would be a list of destinations that all silently
            // fail. Say why up front instead.
            hidePicker();
            notifyBlocked();
            return;
        }
        m_pickerModel->reset(d.pickerTargets);
        showPicker();
        return;
    }
    // This click is not going to the picker. If the picker is still up
    // from a previous click it would keep showing that click's rows, and
    // a later pick() would retarget them at this click's URL.
    hidePicker();
    if (d.target.id == QLatin1String("action:copy")) {
        copyCurrent();
        return;
    }
    m_click.why = d.target.incognito ? QString() : silentReason(d);
    if (shouldHold(d.reason)) {
        startHold(d.target, d.reason, d.memoryKey);
        return;
    }
    // The card holds the keyboard by now, so the token the click came with may
    // be stale; it is still the fallback.
    QWindow *window = expandingCard ? m_holdWindow.data() : nullptr;
    requestActivationAndLaunch(d.target, d.reason, window, m_click, m_pendingActivationToken);
}

void Controller::showPicker()
{
    ensurePickerEngine();
    clearPickerNotice();
    if (m_pickerWindow) {
        // Open on the display the pointer is on, not the frontmost app's:
        // the click that raised the picker came from the user's cursor.
        QScreen *pointerScreen = QGuiApplication::screenAt(QCursor::pos());
        if (pointerScreen && m_pickerWindow->screen() != pointerScreen) {
            m_pickerWindow->setScreen(pointerScreen);
        }
        m_pickerWindow->show();
        m_pickerWindow->requestActivate();
        Q_EMIT pickerOpened();
    }
}

void Controller::preloadPicker()
{
    ensurePickerEngine();
}

void Controller::hidePicker()
{
    m_pickerWasWaiting = false;
    if (m_pickerWindow) {
        m_pickerWindow->hide();
    }
}

void Controller::completeFirstRunStep(const QString &step)
{
    if (!m_config.firstRunSteps || m_config.firstRunSteps->contains(step)) {
        return;
    }
    m_config.firstRunSteps->append(step);
    persist();
    Q_EMIT settingsChanged();
}

void Controller::endFirstRunChecklist()
{
    if (!m_config.firstRunSteps) {
        return;
    }
    m_config.firstRunSteps.reset();
    persist();
    Q_EMIT settingsChanged();
}

void Controller::maybeFirstRunSettings()
{
    if (!m_firstRun) {
        return;
    }
    m_firstRun = false;
    openSettings();
}

void Controller::offerAgain(const FailedLaunch &failed)
{
    reload(); // a browser that was removed or moved leaves the list
    m_click = failed.click;
    // No failed destination: "Choose again", so a failure here offers it once more.
    m_click.retried = !failed.targetId.isEmpty();
    m_click.why.clear();
    m_alwaysForHost = false;
    m_alwaysForApp = false;
    // An edit in this picker starts from this click, not from the latest one.
    m_resolving = {m_click.originalUrl, true, false, m_click.processName,
                   m_click.activityId, m_click.activityName, {}, {}, failed.privateOpen};
    m_destinationLadder = Lane::destinationLadder(m_click.matchUrl);
    m_destinationIndex = Lane::suggestedLadderIndex(m_click.matchUrl, nullptr);
    Q_EMIT currentChanged();
    QList<Target> rows = rankForPicker(m_click, m_targets, m_config);
    rows.removeIf([&failed](const Target &t) { return t.id == failed.targetId; });
    m_pickerModel->reset(rows);
    showPicker();
    if (!failed.notice.isEmpty()) {
        m_pickerNotice = failed.notice;
        Q_EMIT pickerNoticeChanged();
    }
}

void Controller::launch(const Target &target, const QString &reason, const QString &activationToken, const Click &click)
{
    // target.id is never empty here: Decision::Action::Launch always sets
    // d.target from an existing Target (router.cpp), and the only callers
    // of launch() -- applyDecision() and requestActivationAndLaunch() --
    // pass that already-resolved target through unchanged.
    if (target.incognito) {
        forgetRecent(click.originalUrl); // a private visit leaves no trace
        if (click.originalUrl == m_again.originalUrl) {
            m_again = {};
        }
        if (click.originalUrl == m_click.originalUrl) {
            for (const QString &earlier : std::as_const(m_resolving.editedFrom)) {
                forgetRecent(earlier);
            }
        }
    }
    if (!isSafeOpenUrl(click.openUrl)) {
        notifyBlocked();
        return;
    }
    if ((m_isDefaultBrowser || !m_handlerKnown) && target.kind == Kind::Custom
        && isLinkForwarder(resolveExecutable(target.exec))) {
        // A hand-edited handler such as xdg-open. While Lane is the default
        // browser the link would come straight back here. A link that starts
        // Lane is routed before the system has said who the default is.
        platform()->notify(QStringLiteral("Could not open in %1").arg(target.displayName()),
                            QStringLiteral("It passes links to the default browser, which can be Lane. Pick another destination."),
                            QStringLiteral("dialog-error"));
        return;
    }
    Target current = target;
    const bool gone = !refreshContainer(current);
    m_rescanOwed = m_rescanOwed || gone; // before the picker offers the link again
    if (gone || !launchTarget(current, click.openUrl, activationToken)) {
        if (!click.retried) {
            m_failed.append({click, target.id, QString(QStringLiteral("Could not open in ") + target.displayName()),
                             target.incognito});
            // Queued: the caller may still be about to hide the picker.
            QMetaObject::invokeMethod(this, &Controller::openNextWaitingUrl, Qt::QueuedConnection);
            return;
        }
        const bool suppressHost = reason == QLatin1String("picker-private");
        // picker-private launches never surface the host, so a failure
        // for one does not leak it into Plasma's notification history
        // either.
        platform()->notify(QStringLiteral("Could not open in %1").arg(target.displayName()),
                            !suppressHost && !click.host.isEmpty() ? click.host : QStringLiteral("The launch failed."),
                            QStringLiteral("dialog-error"));
        return;
    }
    if (m_config.toast) {
        toast(target, reason, click);
    }
    // A launch that just completed is a finished first interaction; the
    // link-first first-run case lands Settings here. macOS only: on
    // Linux a link-started first launch must not pop a window the user
    // did not ask for.
#ifdef Q_OS_MACOS
    maybeFirstRunSettings();
#endif
}

void Controller::requestActivationAndLaunch(const Target &target, const QString &reason, QWindow *window,
                                            const Click &click, const QString &fallbackToken)
{
    if (!window) {
        // No Lane-owned surface was involved (a silent rule/remembered/
        // default launch with no overlay ever shown): the best available
        // token is whatever this click's openUrl() call already received
        // from whoever invoked Lane, if anything.
        launch(target, reason, m_pendingActivationToken, click);
        return;
    }
    auto resolved = QSharedPointer<bool>::create(false);
    // `click` is captured by value: the token request is async and
    // m_click may already belong to a newer click by the time the
    // compositor answers, so the URL to open must come from the
    // snapshot, never from m_click at fire time.
    auto finish = [self = QPointer<Controller>(this), target, reason, click, resolved, fallbackToken](const QString &token) {
        if (*resolved || !self) {
            // Either the compositor already answered and the fallback
            // timer fired anyway, or vice versa; only the first launches.
            // A quit in between drops the launch instead of using a
            // controller that is already going away.
            return;
        }
        *resolved = true;
        --self->m_pendingLaunches;
        self->launch(target, reason, token.isEmpty() ? fallbackToken : token, click);
        QMetaObject::invokeMethod(self.data(), &Controller::openNextWaitingUrl, Qt::QueuedConnection);
    };
    ++m_pendingLaunches;
    m_requestToken(window, finish);
}

QString Controller::silentReason(const Decision &d) const
{
    if (d.reason == QLatin1String("remembered")) {
        return QString(QStringLiteral("Remembered for ") + d.memoryKey);
    }
    if (d.reason == QLatin1String("rule")) {
        for (const auto &rule : m_config.rules) {
            if (rule.id == d.ruleId) {
                return QString(QStringLiteral("Matched your rule for ") + rule.pattern);
            }
        }
    }
    if (d.reason == QLatin1String("pwa")) {
        return QStringLiteral("This address has its own web app");
    }
    if (d.reason == QLatin1String("default")) {
        return QStringLiteral("No rule or saved choice, so it went to your fallback");
    }
    return {};
}

void Controller::chooseAgain(quint64 id)
{
    if (id != m_againId || m_again.originalUrl.isEmpty()) {
        return; // an older notification, or already used
    }
    // Same queue as a failed launch, so it waits for an open picker or hold bar.
    m_failed.append({std::exchange(m_again, {}), {}, {}, false});
    openNextWaitingUrl();
}

void Controller::toast(const Target &target, const QString &reason, const Click &click)
{
    const bool suppressHost = reason == QLatin1String("picker-private");
    // picker-private launches are ephemeral by design: the host must
    // never land in Plasma's notification history for one of them.
    QString body = !suppressHost && !click.host.isEmpty() ? click.host : QStringLiteral("Link opened");
    QString actionId;
    QString actionLabel;
    std::function<void()> action;
    // "picker" and "picker-private" are the user's own choice.
    if (!click.why.isEmpty() && !reason.startsWith(QLatin1String("picker"))) {
        body = click.why;
        m_again = click;
        actionId = QStringLiteral("choose-again");
        actionLabel = QStringLiteral("Choose again");
        action = [self = QPointer<Controller>(this), id = ++m_againId] {
            if (self) {
                self->chooseAgain(id);
            }
        };
    }
    m_notify(QStringLiteral("Opened in %1").arg(target.displayName()), body,
             target.icon.isEmpty() ? QStringLiteral("app.lane.Lane") : target.icon, actionId, actionLabel,
             std::move(action));
}

void Controller::notifyBlocked()
{
    platform()->notify(QStringLiteral("Lane blocked this link"),
                        QStringLiteral("Only http and https links can be opened."),
                        QStringLiteral("security-high"));
}

QWindow *Controller::ensureEngine(QQmlApplicationEngine *&engine, const QString &module, const QString &name, const QString &warnPrefix)
{
    if (engine) {
        return nullptr;
    }
    engine = new QQmlApplicationEngine(this);
    const QByteArray warnTag = (QStringLiteral("Lane %1:").arg(warnPrefix)).toUtf8();
    connect(engine, &QQmlApplicationEngine::warnings, this, [warnTag](const QList<QQmlError> &warnings) {
        for (const auto &w : warnings) {
            qWarning() << warnTag.constData() << w.toString();
        }
    });
    engine->rootContext()->setContextProperty(QStringLiteral("controller"), this);
    // Theme icons without Kirigami.Icon.
    engine->addImageProvider(QStringLiteral("laneicon"), new ThemeIconProvider());
    engine->loadFromModule(module, name);
    if (engine->rootObjects().isEmpty()) {
        qWarning() << qPrintable(QStringLiteral("Lane: %1 QML failed to load").arg(warnPrefix));
        // Keep nothing from a failed load. Leaving the engine set made every
        // later call return here at the top as if the window already
        // existed, so a window that failed once could never be retried.
        delete engine;
        engine = nullptr;
        platform()->notify(QStringLiteral("Lane could not open a window"),
                            QStringLiteral("Its %1 window failed to load. Reinstalling Lane may help.").arg(warnPrefix),
                            QStringLiteral("dialog-error"));
        return nullptr;
    }
    auto *window = qobject_cast<QQuickWindow *>(engine->rootObjects().constFirst());
    if (window) {
        // Emitted on the thread that renders, which tells the loops apart.
        connect(window, &QQuickWindow::sceneGraphInitialized, window, [gui = thread(), warnPrefix] {
            const bool threaded = QThread::currentThread() != gui;
            qInfo("Lane: %s renders on %s", qPrintable(warnPrefix), threaded ? "its own thread" : "the GUI thread");
#ifdef Q_OS_MACOS
            if (threaded && qEnvironmentVariableIsEmpty("QSG_RENDER_LOOP")) {
                qWarning("Lane: the basic render loop is not in effect; the picker may freeze while fading in");
            }
#endif
        }, static_cast<Qt::ConnectionType>(Qt::DirectConnection | Qt::SingleShotConnection));
    }
    return window;
}

void Controller::ensurePickerEngine()
{
    QWindow *window = ensureEngine(m_pickerEngine, QStringLiteral("app.lane"), QStringLiteral("Picker"), QStringLiteral("picker"));
    if (!window) {
        return;
    }
    m_pickerWindow = window;
    connect(window, &QWindow::visibleChanged, this, &Controller::openNextWaitingUrl, Qt::QueuedConnection);
    platform()->configureOverlayWindow(m_pickerWindow);
}

void Controller::ensureSettingsEngine()
{
    QWindow *window = ensureEngine(m_settingsEngine, QStringLiteral("app.lane"), QStringLiteral("Settings"), QStringLiteral("settings"));
    if (!window) {
        return;
    }
    m_settingsWindow = window;
}


bool Controller::shouldHold(const QString &reason) const
{
    if (!m_config.holdAutoOpen || m_config.holdMs <= 0) {
        return false;
    }
    return reason == QLatin1String("remembered")
        || reason == QLatin1String("pwa")
        || reason == QLatin1String("default");
}

void Controller::startHold(const Target &target, const QString &reason, const QString &memoryKey)
{
    m_holdTarget = target;
    m_holdReason = reason;
    m_holdMemoryKey = memoryKey;
    m_holdClick = m_click;
    m_holdTargetName = target.displayName();
    m_holdDestinationKey = memoryKey.isEmpty() ? displayUrl(m_holdClick.openUrl) : memoryKey;
    m_holdProgress = 0;

    Q_EMIT holdChanged();
    Q_EMIT holdProgressChanged();

    ensureHoldEngine();
    if (m_holdWindow) {
        m_holdWindow->show();
        m_holdWindow->requestActivate();
    }

    if (!m_holdAnimation) {
        m_holdAnimation = new QVariantAnimation(this);
        connect(m_holdAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_holdProgress = v.toReal();
            Q_EMIT holdProgressChanged();
        });
        connect(m_holdAnimation, &QVariantAnimation::finished, this, [this]() {
            QWindow *window = (m_holdWindow && m_holdWindow->isVisible()) ? m_holdWindow.data() : nullptr;
            requestActivationAndLaunch(m_holdTarget, m_holdReason, window, m_holdClick);
            hideHold();
        });
    }
    m_holdAnimation->setDuration(qMax(1, m_config.holdMs));
    m_holdAnimation->setStartValue(0.0);
    m_holdAnimation->setEndValue(1.0);
    m_holdAnimation->start();
}

void Controller::confirmHold()
{
    if (!m_holdAnimation || m_holdAnimation->state() != QAbstractAnimation::Running) {
        return;
    }
    m_holdAnimation->stop();
    QWindow *window = (m_holdWindow && m_holdWindow->isVisible()) ? m_holdWindow.data() : nullptr;
    requestActivationAndLaunch(m_holdTarget, m_holdReason, window, m_holdClick);
    hideHold();
}

void Controller::cancelHold()
{
    if (m_expanding) {
        // Esc on the card: give up and ask where to open the short link itself.
        m_resolving.forcePicker = true;
        finishClick(runPipeline(m_resolving.url, m_config));
        return;
    }
    if (!m_holdAnimation || m_holdAnimation->state() != QAbstractAnimation::Running) {
        return;
    }
    m_holdAnimation->stop();
    hideHold();
    m_pickerModel->reset(rankForPicker(m_click, m_targets, m_config));
    showPicker();
}

void Controller::hideHold()
{
    if (m_holdWindow) {
        m_holdWindow->hide();
    }
}

void Controller::ensureHoldEngine()
{
    QWindow *window = ensureEngine(m_holdEngine, QStringLiteral("app.lane"), QStringLiteral("Hold"), QStringLiteral("hold"));
    if (!window) {
        return;
    }
    m_holdWindow = window;
    connect(window, &QWindow::visibleChanged, this, &Controller::openNextWaitingUrl, Qt::QueuedConnection);
    platform()->configureOverlayWindow(m_holdWindow, QStringLiteral("lane-hold"));
}

bool Controller::regexUsable(const QString &pattern) const
{
    return Lane::regexUsable(pattern);
}

QVariantMap Controller::ruleShadow(int row) const
{
    // The model's rules, not m_config's: see testLink().
    Config config = m_config;
    config.rules = m_ruleModel->rules();
    const int by = shadowingRule(m_targets, config, row);
    if (by < 0) {
        return {};
    }
    return {{QStringLiteral("by"), by},
            {QStringLiteral("differs"), findTarget(m_targets, config.rules.at(by).targetId)
                                            != findTarget(m_targets, config.rules.at(row).targetId)}};
}

QString Controller::testLink(const QString &url) const
{
    if (url.trimmed().isEmpty()) {
        return {};
    }
    // The page asks from its own rulesChanged handler, which runs before ours
    // has copied the model into m_config.
    Config config = m_config;
    config.rules = m_ruleModel->rules();
    const bool activities = config.activityRoutingEnabled;
    const auto [click, d] = explainLink(url, m_targets, config, {},
                                        activities ? m_currentActivityId : QString(),
                                        activities ? currentActivityName() : QString());
    const QString name = d.target.displayName();
    QString text;
    if (d.reason == QLatin1String("blocked")) {
        return QStringLiteral("Lane would not open this. It only opens http and https links without a user name or password in them.");
    } else if (d.reason == QLatin1String("rule")) {
        for (int i = 0; i < config.rules.size(); ++i) {
            if (config.rules.at(i).id == d.ruleId) {
                text = QStringLiteral("Opens in %1. Rule %2 matches: %3")
                           .arg(name, QString::number(i + 1), config.rules.at(i).pattern);
                break;
            }
        }
    } else if (d.reason == QLatin1String("remembered")) {
        text = QStringLiteral("Opens in %1. You chose to always use it for %2.").arg(name, d.memoryKey);
    } else if (d.reason == QLatin1String("pwa")) {
        text = QStringLiteral("Opens in %1, the web app for this address.").arg(name);
    } else if (d.reason == QLatin1String("default")) {
        text = QStringLiteral("Opens in %1, your fallback destination. No rule, remembered destination or web app matches.").arg(name);
    } else if (d.reason == QLatin1String("conflict")) {
        text = QStringLiteral("Lane would show the picker: matching rules point to different places.");
    } else if (d.reason == QLatin1String("empty")) {
        text = QStringLiteral("Lane would show the picker: there is nowhere to send this link.");
    } else {
        text = QStringLiteral("Lane would show the picker. No rule, remembered destination or web app decides this link.");
    }
    if (m_config.unshorten && isShortener(click.matchUrl)) {
        text += QStringLiteral(" This is a short link: a real click expands it first, so the result can differ.");
    }
    return text;
}

void Controller::chooseConfigFile(bool forExport)
{
    auto *dialog = new QFileDialog(nullptr, forExport ? QStringLiteral("Export settings") : QStringLiteral("Import settings"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setAcceptMode(forExport ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
    dialog->setFileMode(forExport ? QFileDialog::AnyFile : QFileDialog::ExistingFile);
    dialog->setNameFilter(forExport ? QStringLiteral("Lane settings (*.json)")
                                    : QStringLiteral("Lane or Hurl settings (*.json)"));
    dialog->setDefaultSuffix(QStringLiteral("json"));
    if (forExport) {
        dialog->selectFile(QStringLiteral("lane-settings.json"));
    }
    connect(dialog, &QFileDialog::fileSelected, this,
            forExport ? &Controller::exportConfigTo : &Controller::previewImport);
    // Modal to the settings window only: a clicked link must still get its picker.
    dialog->winId();
    dialog->windowHandle()->setTransientParent(m_settingsWindow);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->show();
}

void Controller::exportConfigTo(const QString &path)
{
    Config out = m_config;
    // Setup progress belongs to this computer.
    out.firstRunSteps.reset();
    m_configMessage = saveConfig(path, out)
        ? QStringLiteral("Settings exported to %1.").arg(QDir::toNativeSeparators(path))
        : QStringLiteral("Lane could not write %1.").arg(QDir::toNativeSeparators(path));
    Q_EMIT configBackupChanged();
}

void Controller::previewImport(const QString &path)
{
    m_hurlImport = {};
    const HurlImport hurl = readHurlImport(path, m_config, applyConfigToTargets(discoverTargets(defaultDiscoveryPaths()), m_config));
    if (hurl.recognised) {
        const bool some = !hurl.rules.isEmpty();
        m_importSummary = some ? hurl.summary : QString();
        // With nothing to add there is nothing to confirm, only a report.
        m_configMessage = some ? QString() : hurl.summary;
        m_hurlImport = hurl;
        Q_EMIT configBackupChanged();
        return;
    }
    const ImportedConfig imported = readConfigForImport(path);
    m_importSummary.clear();
    m_configMessage = imported.error;
    if (imported.error.isEmpty()) {
        m_importConfig = imported.config;
        m_importSummary = describeImport(
            imported, applyConfigToTargets(discoverTargets(defaultDiscoveryPaths()), imported.config));
    }
    Q_EMIT configBackupChanged();
}

void Controller::confirmImport()
{
    if (m_importSummary.isEmpty()) {
        return;
    }
    Config next = std::exchange(m_importConfig, {});
    const HurlImport hurl = std::exchange(m_hurlImport, {});
    m_importSummary.clear();
    if (hurl.recognised) {
        // Added to the settings as they are now, not as they were at preview.
        next = m_config;
        next.rules += hurl.rules;
        next.customTargets += hurl.customTargets;
    }
    // A file must not turn start at login on or off.
    next.autostart = m_config.autostart;
    next.firstRunSteps = m_config.firstRunSteps;
    QString backup;
    QString error;
    if (replaceConfig(m_configPath, next, &backup, &error)) {
        reload();
        // Starts or stops the takeover watcher to match, which reload() does not.
        setWatchdogEnabled(m_config.watchdogEnabled);
        m_configMessage = backup.isEmpty()
            ? QStringLiteral("Settings imported.")
            : QStringLiteral("Settings imported. The old ones are in %1.").arg(QDir::toNativeSeparators(backup));
    } else {
        m_configMessage = error;
    }
    Q_EMIT configBackupChanged();
}

void Controller::cancelImport()
{
    m_importConfig = {};
    m_hurlImport = {};
    m_importSummary.clear();
    Q_EMIT configBackupChanged();
}

} // namespace Lane
