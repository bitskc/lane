#pragma once

#include "ClickGate.h"
#include "PickerModel.h"
#include "RuleModel.h"
#include "TargetModel.h"
#include "UpdateChecker.h"
#include "DefaultBrowserWatcher.h"
#include "core/hurlimport.h"
#include "core/types.h"
#include "platform/platform.h"
#include "core/pipeline.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QVariant>
#include <QVariantAnimation>
#include <QWindow>
#include <QTimer>

#include <functional>

class QMenu;
class QSystemTrayIcon;

#ifdef HAVE_PLASMA_ACTIVITIES
namespace KActivities
{
class Consumer;
}
#endif
class ClickPathTest;

namespace Lane
{

class Controller : public QObject
{
    Q_OBJECT
    Q_PROPERTY(PickerModel *pickerModel READ pickerModel CONSTANT)
    Q_PROPERTY(TargetModel *targetModel READ targetModel CONSTANT)
    Q_PROPERTY(RuleModel *ruleModel READ ruleModel CONSTANT)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(bool quitShortcutEnabled READ quitShortcutEnabled CONSTANT)
    Q_PROPERTY(QString currentUrl READ currentUrl NOTIFY currentChanged)
    Q_PROPERTY(QString editableUrl READ editableUrl NOTIFY currentChanged)
    Q_PROPERTY(QString currentHost READ currentHost NOTIFY currentChanged)
    Q_PROPERTY(QString currentPrettyUrl READ currentPrettyUrl NOTIFY currentChanged)
    Q_PROPERTY(bool currentSecure READ currentSecure NOTIFY currentChanged)
    Q_PROPERTY(bool alwaysForHost READ alwaysForHost WRITE setAlwaysForHost NOTIFY currentChanged)
    Q_PROPERTY(QString senderName READ senderName NOTIFY currentChanged)
    Q_PROPERTY(bool alwaysForApp READ alwaysForApp WRITE setAlwaysForApp NOTIFY currentChanged)
    // Why "Always" cannot apply to this link, or empty.
    Q_PROPERTY(QString alwaysBlocked READ alwaysBlocked NOTIFY currentChanged)
    // Where a stored "Always" sends this link, by name, or empty.
    Q_PROPERTY(QString storedChoice READ storedChoice NOTIFY currentChanged)
    Q_PROPERTY(bool isDefaultBrowser READ isDefaultBrowser NOTIFY defaultBrowserChanged)
    // Name of the app currently holding http/https (e.g. "OpenIn",
    // "Safari"); empty when the OS cannot report one.
    Q_PROPERTY(QString defaultHandlerName READ defaultHandlerName NOTIFY defaultBrowserChanged)
    // One of registered, partial, other-copy, declined, unknown: the
    // state machine behind the Overview button and takeover alert.
    Q_PROPERTY(QString defaultHandlerStatus READ defaultHandlerStatus NOTIFY defaultBrowserChanged)
    // Live read of the OS reduce-motion setting; gates the Hold ring and
    // dim-fade animations. Not NOTIFY: QML reads it at each show.
    Q_PROPERTY(bool reduceMotion READ reduceMotion NOTIFY settingsChanged)
    Q_PROPERTY(QString pickerPolicy READ pickerPolicy WRITE setPickerPolicy NOTIFY settingsChanged)
    Q_PROPERTY(bool preferPwa READ preferPwa WRITE setPreferPwa NOTIFY settingsChanged)
    Q_PROPERTY(bool toastEnabled READ toastEnabled WRITE setToastEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool unwrapO365 READ unwrapO365 WRITE setUnwrapO365 NOTIFY settingsChanged)
    Q_PROPERTY(bool unshorten READ unshorten WRITE setUnshorten NOTIFY settingsChanged)
    Q_PROPERTY(bool stripTrackingParams READ stripTrackingParams WRITE setStripTrackingParams NOTIFY settingsChanged)
    Q_PROPERTY(bool watchdogEnabled READ watchdogEnabled WRITE setWatchdogEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool autostart READ autostart WRITE setAutostartEnabled NOTIFY settingsChanged)
    // macOS notification denial, read live; drives the Overview banner.
    Q_PROPERTY(bool notificationsDenied READ notificationsDenied NOTIFY settingsChanged)
    // Human-readable autostart blocker (requires-approval, unsigned
    // build) for the Settings toggle description; empty when fine.
    Q_PROPERTY(QString autostartMessage READ autostartMessage NOTIFY settingsChanged)
    Q_PROPERTY(bool closeOnFocusLoss READ closeOnFocusLoss WRITE setCloseOnFocusLoss NOTIFY settingsChanged)
    Q_PROPERTY(bool showUrl READ showUrl WRITE setShowUrl NOTIFY settingsChanged)
    Q_PROPERTY(bool recentLinks READ recentLinks WRITE setRecentLinks NOTIFY settingsChanged)
    Q_PROPERTY(bool canReadShift READ canReadShift CONSTANT)
    Q_PROPERTY(bool canReadSender READ canReadSender CONSTANT)
    Q_PROPERTY(QString defaultTargetId READ defaultTargetId WRITE setDefaultTargetId NOTIFY settingsChanged)
    Q_PROPERTY(int targetCount READ targetCount NOTIFY settingsChanged)
    Q_PROPERTY(bool firstRunChecklist READ firstRunChecklist NOTIFY settingsChanged)
    Q_PROPERTY(QStringList firstRunSteps READ firstRunSteps NOTIFY settingsChanged)
    Q_PROPERTY(QStringList targetIds READ targetIds NOTIFY settingsChanged)
    Q_PROPERTY(QStringList targetNames READ targetNames NOTIFY settingsChanged)
    // Empty unless the chosen fallback target is turned off.
    Q_PROPERTY(QString fallbackNotice READ fallbackNotice NOTIFY settingsChanged)
    Q_PROPERTY(QStringList rememberedHosts READ rememberedHosts NOTIFY settingsChanged)
    Q_PROPERTY(bool holdAutoOpen READ holdAutoOpen WRITE setHoldAutoOpen NOTIFY settingsChanged)
    Q_PROPERTY(int holdMs READ holdMs WRITE setHoldMs NOTIFY settingsChanged)
    Q_PROPERTY(qreal holdProgress READ holdProgress NOTIFY holdProgressChanged)
    Q_PROPERTY(QString holdTargetName READ holdTargetName NOTIFY holdChanged)
    Q_PROPERTY(QString holdDestinationKey READ holdDestinationKey NOTIFY holdChanged)
    Q_PROPERTY(QStringList destinationLadder READ destinationLadder NOTIFY currentChanged)
    Q_PROPERTY(int destinationIndex READ destinationIndex WRITE setDestinationIndex NOTIFY currentChanged)
    Q_PROPERTY(QString currentDestinationKey READ currentDestinationKey NOTIFY currentChanged)
    Q_PROPERTY(QString projectUrl READ projectUrl CONSTANT)
    // Settings file import: the text awaiting confirmation (empty when none)
    // and the outcome of the last export or import.
    Q_PROPERTY(QString importSummary READ importSummary NOTIFY configBackupChanged)
    Q_PROPERTY(QString configMessage READ configMessage NOTIFY configBackupChanged)
    // The pending import adds rules instead of replacing the settings.
    Q_PROPERTY(bool importAddsRules READ importAddsRules NOTIFY configBackupChanged)
    Q_PROPERTY(QString updateCheckState READ updateCheckState NOTIFY updateStateChanged)
    Q_PROPERTY(QString updateLatestVersion READ updateLatestVersion NOTIFY updateStateChanged)
    Q_PROPERTY(QString updateReleaseUrl READ updateReleaseUrl NOTIFY updateStateChanged)
    Q_PROPERTY(QString updateErrorMessage READ updateErrorMessage NOTIFY updateStateChanged)
    Q_PROPERTY(QString updateLastChecked READ updateLastChecked NOTIFY updateStateChanged)
    Q_PROPERTY(QString pickerNotice READ pickerNotice NOTIFY pickerNoticeChanged)
    // What Lane changed in the link the picker will open; empty when nothing.
    Q_PROPERTY(QString linkChanges READ linkChanges NOTIFY currentChanged)
    // The hold card is on screen because a short link is slow to expand.
    Q_PROPERTY(bool expanding READ expanding NOTIFY expandingChanged)
    Q_PROPERTY(QString expandingHost READ expandingHost NOTIFY expandingChanged)
    Q_PROPERTY(bool activityRoutingEnabled READ activityRoutingEnabled WRITE setActivityRoutingEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString currentActivityId READ currentActivityId NOTIFY activitiesChanged)
    Q_PROPERTY(QString currentActivityName READ currentActivityName NOTIFY activitiesChanged)
    Q_PROPERTY(QVariantList availableActivities READ availableActivities NOTIFY activitiesChanged)
public:
    explicit Controller(QObject *parent = nullptr);
    ~Controller() override;

    PickerModel *pickerModel() const { return m_pickerModel; }
    TargetModel *targetModel() const { return m_targetModel; }
    RuleModel *ruleModel() const { return m_ruleModel; }
    QString appVersion() const;
    // StandardKey.Quit shortcuts exist for the macOS status-item quit
    // path (spec: accessory app must offer a discoverable quit). On
    // Linux the daemon owns routing and shortcut-quit is off-spec.
    bool quitShortcutEnabled() const {
#ifdef Q_OS_MACOS
        return true;
#else
        return false;
#endif
    }
    QString projectUrl() const;
    QString updateCheckState() const;
    QString updateLatestVersion() const { return m_updateChecker->latestVersion(); }
    QString updateReleaseUrl() const { return m_updateChecker->releaseUrl(); }
    QString updateErrorMessage() const { return m_updateChecker->errorMessage(); }
    QString updateLastChecked() const;
    QString pickerNotice() const { return m_pickerNotice; }
    QString linkChanges() const { return linkChangeSummary(m_click); }
    bool expanding() const { return m_expanding; }
    QString expandingHost() const;
    QWindow *holdWindow() const { return m_holdWindow; }
    // Test seam: stands in for the HEAD request. Same contract as
    // unshortenAsync(), without the timeout.
    using Resolver = std::function<void(const QString &url, QObject *context, std::function<void(const QString &)> done)>;
    void setResolver(Resolver resolver) { m_resolver = std::move(resolver); }
    // Test seam: stands in for the compositor's activation token answer.
    using TokenRequester = std::function<void(QWindow *source, std::function<void(const QString &token)> done)>;
    void setTokenRequester(TokenRequester requester) { m_requestToken = std::move(requester); }
    // Test seam: stands in for the "Opened in" notification.
    using Notifier = std::function<void(const QString &summary, const QString &body, const QString &icon,
                                        const QString &actionId, const QString &actionLabel,
                                        std::function<void()> action)>;
    void setNotifier(Notifier notifier) { m_notify = std::move(notifier); }
    bool activityRoutingEnabled() const { return m_config.activityRoutingEnabled; }
    void setActivityRoutingEnabled(bool on);
    // The Activity the next clicked link will be attributed to. Empty on
    // non-Plasma desktops and before the activities service answers; the
    // picker and rule engine treat empty as "no Activity in effect".
    QString currentActivityId() const { return m_currentActivityId; }
    QString currentActivityName() const;
    // [{id, name}] of every known Plasma Activity, for the per-rule
    // Activity picker in Settings. Empty when the activities service is
    // absent or still synchronizing.
    QVariantList availableActivities() const;

    QString currentUrl() const { return m_click.openUrl; }
    QString editableUrl() const { return m_click.editUrl; }
    QString currentHost() const { return m_click.host; }
    QString currentPrettyUrl() const;
    bool currentSecure() const;
    bool alwaysForHost() const { return m_alwaysForHost; }
    // The app this link came from, empty when unknown.
    QString senderName() const { return m_click.processName; }
    bool alwaysForApp() const { return m_alwaysForApp; }
    void setAlwaysForApp(bool on);
    void setAlwaysForHost(bool on);
    QString alwaysBlocked() const;
    QString storedChoice() const;
    Q_INVOKABLE void forgetChoice();
    // The search box on Browsers & apps: a destination by id, or else just the name.
    Q_INVOKABLE bool matchesSearch(const QString &typed, const QString &targetId, const QString &name) const;
    Q_INVOKABLE void setRememberedTarget(const QString &host, const QString &targetId);

    bool isDefaultBrowser() const;
    QString defaultHandlerName() const { return m_defaultHandlerName; }
    QString defaultHandlerStatus() const { return m_defaultHandlerStatus; }
    QString pickerPolicy() const;
    void setPickerPolicy(const QString &p);
    bool preferPwa() const { return m_config.preferPwa; }
    void setPreferPwa(bool on);
    bool toastEnabled() const { return m_config.toast; }
    void setToastEnabled(bool on);
    bool unwrapO365() const { return m_config.unwrapO365; }
    void setUnwrapO365(bool on);
    bool unshorten() const { return m_config.unshorten; }
    void setUnshorten(bool on);
    bool stripTrackingParams() const { return m_config.stripTrackingParams; }
    void setStripTrackingParams(bool on);
    bool watchdogEnabled() const { return m_config.watchdogEnabled; }
    void setWatchdogEnabled(bool on);
    bool autostart() const { return m_config.autostart; }
    void setAutostartEnabled(bool on);
    bool closeOnFocusLoss() const { return m_config.closeOnFocusLoss; }
    void setCloseOnFocusLoss(bool on);
    bool reduceMotion() const { return platform()->prefersReducedMotion(); }
    bool notificationsDenied() const { return platform()->notificationsDenied(); }
    QString autostartMessage() const;
    QStringList rememberedHosts() const;

    bool holdAutoOpen() const { return m_config.holdAutoOpen; }
    void setHoldAutoOpen(bool on);
    int holdMs() const { return m_config.holdMs; }
    void setHoldMs(int ms);
    qreal holdProgress() const { return m_holdProgress; }
    QString holdTargetName() const { return m_holdTargetName; }
    QString holdDestinationKey() const { return m_holdDestinationKey; }
    QStringList destinationLadder() const { return m_destinationLadder; }
    int destinationIndex() const { return m_destinationIndex; }
    void setDestinationIndex(int idx);
    QString currentDestinationKey() const;
    bool showUrl() const { return m_config.showUrl; }
    bool recentLinks() const { return m_config.recentLinks; }
    void setRecentLinks(bool on);
    QMenu *recentMenu() const { return m_recentMenu; } // the tray's "Recent links"
    void setShowUrl(bool on);
    QString defaultTargetId() const { return keptTargetId(m_config.defaultTargetId); }
    void setDefaultTargetId(const QString &id);
    // Per-Activity fallback (config.activityDefaults): empty when the
    // Activity has no fallback set, in which case defaultTargetId applies.
    // Plain Q_INVOKABLE, not a Q_PROPERTY: keyed by activityId, same shape
    // as rememberedTarget()/forgetHost() below.
    Q_INVOKABLE QString activityDefaultTarget(const QString &activityId) const;
    Q_INVOKABLE void setActivityDefaultTarget(const QString &activityId, const QString &targetId);
    // As Settings lists destinations: no private windows, no copy or email actions.
    int targetCount() const { return m_targetModel->orderableTargets().size(); }
    QStringList targetIds() const;
    QStringList targetNames() const;
    QString fallbackNotice() const;
    Q_INVOKABLE void confirmHold();
    Q_INVOKABLE void cancelHold();

    bool canReadShift() const;
    bool canReadSender() const;
    // shiftHeld forces the picker for the links in args, not for --clipboard.
    Q_INVOKABLE void handleArgs(const QStringList &args, bool shiftHeld = false, const QString &sender = QString());
    Q_INVOKABLE void openUrl(const QString &url, bool forcePicker = false, const QString &sender = QString());
    // Replaces the link in the picker with an edited one and runs it through
    // the pipeline again. False, with a notice saying why, when it is not a
    // safe web address; the picker then keeps the link it had.
    Q_INVOKABLE bool editLink(const QString &text);
    // Reads the system clipboard (trimmed) and routes it when it parses
    // as an http(s) URL; otherwise says so (tray message, a notification on
    // macOS). Wired to --clipboard, the tray menu entry, and
    // the Linux desktop Action.
    Q_INVOKABLE void openClipboardUrl(bool forcePicker = false);
    Q_INVOKABLE void pick(int row);
    Q_INVOKABLE void pickId(const QString &id);
    // Alt+O: opens the link as it was clicked, without Lane's changes, in
    // this target. Does nothing when nothing was changed.
    Q_INVOKABLE void pickOriginal(const QString &targetId);
    // Alt+P from the picker: launches the highlighted target's private
    // counterpart (privateCounterpart() in router.cpp) instead of the
    // target itself. Bypasses pickId() entirely so it never touches
    // alwaysForHost/remembered persistence. Fails closed with
    // pickerNotice set (and the picker left open) when the target has no
    // private counterpart.
    Q_INVOKABLE void pickPrivate(const QString &targetId);
    // Alt+N: like pickId(), but in a new window. Leaves the picker open with
    // pickerNotice set when the destination cannot do that.
    Q_INVOKABLE void pickNewWindow(const QString &targetId);
    Q_INVOKABLE void clearPickerNotice();
    Q_INVOKABLE void cancelPicker();
    // Loads the picker without showing it, so the first link does not wait.
    void preloadPicker();
    Q_INVOKABLE void copyCurrent();
    Q_INVOKABLE void emailCurrent();
    Q_INVOKABLE void openSettings();
    Q_INVOKABLE void rediscover();
    Q_INVOKABLE void makeDefaultBrowser();

    // Cancels a pending pick or hold, or quits the app when nothing is
    // pending (decision D2; reachable from the status item and ⌘Q).
    Q_INVOKABLE void requestQuit();
    // Opens Settings once on a first run: immediately when there is no
    // link, or after the first pick/launch when a link started Lane.
    // No-op after the first call.
    Q_INVOKABLE void maybeFirstRunSettings();
    // Test seam, not a QML API: the flag is otherwise only observable by
    // whether Settings happens to open.
    bool firstRunPending() const { return m_firstRun; }
    bool firstRunChecklist() const { return m_config.firstRunSteps.has_value(); }
    QStringList firstRunSteps() const { return m_config.firstRunSteps.value_or(QStringList()); }
    Q_INVOKABLE void completeFirstRunStep(const QString &step);
    // Done or skipped: the checklist does not come back.
    Q_INVOKABLE void endFirstRunChecklist();
    QWindow *settingsWindow() const { return m_settingsWindow; }
    QWindow *pickerWindow() const { return m_pickerWindow; }
    Q_INVOKABLE void hideTarget(const QString &id, bool hidden);
    Q_INVOKABLE void hideTargets(const QStringList &ids, bool hidden);
    Q_INVOKABLE void hideBrowser(const QString &browserId, bool hidden);
    Q_INVOKABLE QString displayNameFor(const QString &id) const;
    Q_INVOKABLE QString rememberedTarget(const QString &host) const;
    Q_INVOKABLE void forgetHost(const QString &host);
    Q_INVOKABLE QString addCustomTarget(const QString &name, const QString &command);
    Q_INVOKABLE bool targetExists(const QString &id) const;
    // The current id for a saved one: a merged container's old id becomes the
    // kept container's. Unknown ids come back unchanged. Settings compares
    // ids by string, so it must see the same target routing uses.
    Q_INVOKABLE QString keptTargetId(const QString &id) const;
    // True while the picker shows a URL that waited its turn. The browser
    // opened for the previous one is still taking focus then, so on macOS
    // losing focus must not dismiss it.
    Q_INVOKABLE bool pickerWasWaiting() const { return m_pickerWasWaiting; }
    // True when the id resolves but the user hid it: routing skips it.
    Q_INVOKABLE bool targetHidden(const QString &id) const;
    // Position in availableActivities of a rule's activity value, which may
    // be an id or a name (as the matcher accepts). -1 when it is neither.
    Q_INVOKABLE int activityIndex(const QString &activity) const;
    // Where url would go and why, in words. Opens nothing, fetches nothing.
    Q_INVOKABLE QString testLink(const QString &url) const;
    Q_INVOKABLE bool regexUsable(const QString &pattern) const;
    // Empty unless the rule in this row can never apply. Otherwise "by" is the
    // row of the rule above that matches first, and "differs" says whether the
    // two open different destinations.
    Q_INVOKABLE QVariantMap ruleShadow(int row) const;
    Q_INVOKABLE QStringList danglingRememberedHosts() const;
    Q_INVOKABLE void clearDeadRemembered();
    Q_INVOKABLE void removeCustomTarget(const QString &id);
    Q_INVOKABLE void renameTarget(const QString &id, const QString &name);
    Q_INVOKABLE void moveTarget(const QString &id, int newIndex);
    Q_INVOKABLE void moveTargets(const QStringList &ids, int newIndex);
    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void openExternalUrl(const QString &url);
    QString importSummary() const { return m_importSummary; }
    QString configMessage() const { return m_configMessage; }
    bool importAddsRules() const { return m_hurlImport.recognised; }
    // Native file dialog, then exportConfigTo() or previewImport().
    Q_INVOKABLE void chooseConfigFile(bool forExport);
    Q_INVOKABLE void exportConfigTo(const QString &path);
    Q_INVOKABLE void previewImport(const QString &path);
    Q_INVOKABLE void confirmImport();
    Q_INVOKABLE void cancelImport();
Q_SIGNALS:
    void currentChanged();
    void settingsChanged();
    void defaultBrowserChanged();
    void holdProgressChanged();
    void holdChanged();
    void updateStateChanged();
    void pickerNoticeChanged();
    void expandingChanged();
    // A click wants the picker, whether or not it was already on screen.
    void pickerOpened();
    void activitiesChanged();
    void configBackupChanged();
private:
    void reload();
    // Remembers the choice if asked to, launches, closes the picker.
    void pickTarget(const Target &target);
    void persist();
    // Routes the pending click, or starts the next short-link hop and returns;
    // the answer calls back into this.
    void resolveClick();
    void finishClick(Click click);
    // Drops the request in flight, if any, so that its answer is ignored.
    void abortExpansion();
    void showExpanding();
    // `expandingCard`: the "Expanding link" card is up, so a silent launch
    // takes its activation token from that window.
    void applyDecision(const Decision &d, bool expandingCard);
    void showPicker();
    void hidePicker();
    // Opens the next waiting link (a queued click, then the rest of one
    // command line) once no picker, hold bar or pending launch is in the way.
    void openNextWaitingUrl();
    void launch(const Target &target, const QString &reason, const QString &activationToken, const Click &click);
    // Requests a fresh xdg-activation token from `window` (its most recent
    // input event authorizes the token) and launches once the compositor
    // answers, or immediately once a short deadline passes with no answer.
    // `window` is null for a launch with no Lane-owned surface involved
    // (nothing was ever shown), in which case whatever inbound activation
    // token this click arrived with (see openUrl()) is used instead.
    // `click` is a snapshot taken at decision time: the token request is
    // async and m_click may already belong to a newer click by the time
    // the compositor answers, so the URL to open must never be re-read
    // from m_click at fire time.
    void requestActivationAndLaunch(const Target &target, const QString &reason, QWindow *window, const Click &click,
                                    const QString &fallbackToken = {});
    void toast(const Target &target, const QString &reason, const Click &click);
    QString silentReason(const Decision &d) const;
    // Offers the last silently opened link again, if `id` is still that one.
    void chooseAgain(quint64 id);
    // A link whose destination did not start, waiting for the picker to be free.
    struct FailedLaunch {
        Click click;
        QString targetId;
        QString notice;
        bool privateOpen = false;
    };
    // Shows the picker for it again. Never opens anything by itself.
    void offerAgain(const FailedLaunch &failed);
    void notifyBlocked();
    QWindow *ensureEngine(QQmlApplicationEngine *&engine, const QString &module, const QString &name, const QString &warnPrefix);
    void ensurePickerEngine();
    void ensureSettingsEngine();
    void ensureHoldEngine();
    bool shouldHold(const QString &reason) const;
    void startHold(const Target &target, const QString &reason, const QString &memoryKey);
    void hideHold();
    // Asks the platform; the answer lands in applyDefaultHandlerState().
    void refreshDefaultBrowserState();
    void applyDefaultHandlerState(const Platform::DefaultHandlerState &state);
    // Runs after the debounced watcher fires: compares the last-known
    // default state against a fresh check and raises the takeover alert
    // only on a real loss.
    void onMimeappsChanged();
    // Looks up the display name for an Activity ID. Returns an empty
    // string when there is no Plasma activities support or the service
    // has not described the Activity yet.
    QString activityNameFor(const QString &id) const;

    Config m_config;
    Config m_importConfig;
    HurlImport m_hurlImport;
    QString m_importSummary;
    QString m_configMessage;
    QString m_configPath;
    QList<Target> m_targets;
    Click m_click;
    bool m_alwaysForHost = false;
    bool m_alwaysForApp = false;
    Decision routeUnforced() const; // what would happen without the picker
    QString storedKey() const;
    // Set by pickPrivate() when the highlighted target has no private
    // counterpart (fail closed); read by Picker.qml's inline notice.
    // Cleared on every showPicker() and whenever the QML picker list
    // selection moves to a different target.
    QString m_pickerNotice;
    // Cached result of the last HTTP/HTTPS handler check (see
    // refreshDefaultBrowserState()); isDefaultBrowser() only reads this,
    // it never spawns xdg-mime itself.
    bool m_isDefaultBrowser = false;
    int m_handlerQuestion = 0;
    // false until the system has answered once.
    bool m_handlerKnown = false;
    // The next answer was asked for by the watchdog: report a takeover.
    bool m_alertOnTakeover = false;
    // Watches mimeapps.list for a browser update or app that grabs the
    // http/https handler; owned by the takeover alert it can raise.
    DefaultBrowserWatcher *m_defaultWatcher = nullptr;
    // macOS has no mimeapps.list to watch; this timer polls
    // defaultHandlerState() every 60 s while watchdogEnabled so a
    // browser update that takes over http/https still raises the alert.
    QTimer *m_defaultPoll = nullptr;
    // Cached halves of the last defaultHandlerState() call, kept next to
    // m_isDefaultBrowser for the Overview and takeover alert.
    QString m_defaultHandlerName;
    QString m_defaultHandlerStatus = QStringLiteral("unknown");
    // Whatever inbound XDG_ACTIVATION_TOKEN this click's openUrl() call
    // carried (from KDBusService relaying a caller's token, or inherited at
    // process start), consumed at most once per click. Used only for a
    // direct silent launch; the picker and hold paths request their own
    // fresh token instead (see requestActivationAndLaunch()).
    QString m_pendingActivationToken;
    // Current Plasma Activity snapshot, fed by KActivities::Consumer when
    // Lane is built against PlasmaActivities. Left empty forever
    // otherwise, which keeps every Activity-aware code path inert.
    QString m_currentActivityId;

#ifdef HAVE_PLASMA_ACTIVITIES
    KActivities::Consumer *m_activities = nullptr;
#endif

    PickerModel *m_pickerModel = nullptr;
    TargetModel *m_targetModel = nullptr;
    RuleModel *m_ruleModel = nullptr;
    UpdateChecker *m_updateChecker = nullptr;

    QQmlApplicationEngine *m_pickerEngine = nullptr;
    QQmlApplicationEngine *m_settingsEngine = nullptr;
    QQmlApplicationEngine *m_holdEngine = nullptr;
    QPointer<QWindow> m_pickerWindow;
    QPointer<QWindow> m_settingsWindow;
    QPointer<QWindow> m_holdWindow;
    // No discovered or configured target can be made private in a test.
    friend class ::ClickPathTest;
    void rememberRecent(const QString &url, const QString &shown);
    void forgetRecent(const QString &url);
    void updateRecentMenu();
    // Newest first. Memory only: never written to disk, config or logs.
    struct Recent {
        QString url;
        QString label;
    };
    QList<Recent> m_recent;
    QMenu *m_recentMenu = nullptr;
    QSystemTrayIcon *m_tray = nullptr;

    QVariantAnimation *m_holdAnimation = nullptr;
    Target m_holdTarget;
    QString m_holdReason;
    QString m_holdMemoryKey;
    // Snapshot of the click the running hold belongs to. The hold's
    // finished/confirm paths launch asynchronously, and m_click may have
    // moved on to a newer click by then.
    Click m_holdClick;
    QString m_holdTargetName;
    QString m_holdDestinationKey;
    qreal m_holdProgress = 0;
    QStringList m_destinationLadder;
    int m_destinationIndex = 0;
    // Ordering rules for one in-flight click (queue, deferred commands,
    // abandon at quit). While a short link expands, another link,
    // --rediscover, --settings or a quit can arrive; ClickGate decides what
    // each does and Controller performs it.
    ClickGate m_gate;
    // The click being resolved, with what was true when it was made.
    struct Resolving {
        QString url;
        bool forcePicker = false;
        bool waited = false;
        QString sender; // never logged
        QString activityId;
        QString activityName;
        // Short link -> where it redirects, filled one hop at a time.
        QHash<QString, QString> expanded;
        // What this click's link was before it was edited in the picker.
        QStringList editedFrom;
        // A private open of this link failed: neither it nor an edit of it is recorded.
        bool noRecent = false;
    };
    Resolving m_resolving;
    QList<FailedLaunch> m_failed;
    // The one link "Choose again" can bring back. Memory only, never a list.
    Click m_again;
    quint64 m_againId = 0;
    Resolver m_resolver;
    TokenRequester m_requestToken;
    Notifier m_notify;
    // Launches still waiting for their token. Nothing queued opens past one,
    // or links would open out of order.
    int m_pendingLaunches = 0;
    // Owns the network objects of the click being expanded.
    QPointer<QObject> m_expansion;
    // Bumped whenever a click ends, so a late answer is recognised.
    quint64 m_generation = 0;
    QTimer m_expandingDelay;
    bool m_expanding = false;
    // Set by openNextWaitingUrl() for the openUrl() call it makes.
    bool m_nextClickWaited = false;
    // The rest of `lane url1 url2 ...`. A separate click still replaces the
    // picker (newest wins); URLs from one command take turns instead.
    QList<ClickGate::Pending> m_waitingUrls;
    bool m_pickerWasWaiting = false;

    // Pending trailing rescan for rediscover(): the gate decides when a
    // burst sits inside the rate-limit window; this flag dedupes the
    // single trailing QTimer per burst. See rediscover() in Controller.cpp.
    bool m_rediscoverPending = false;
    // A program was installed or removed; rescan once no window is up.
    bool m_rescanOwed = false;

    // True until the first interaction completes (pick, launch, or a
    // first launch with no link): opens Settings once, per decision D2's
    // onboarding rule. Set in the ctor from "no config file on disk".
    bool m_firstRun = false;
};

} // namespace Lane
