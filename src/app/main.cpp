#include "app/Controller.h"
#include "app/CrashLog.h"
#include "app/ForwardedInvocation.h"
#include "app/platform/platform.h"
#include "app/HandoffNotice.h"
#include "app/SingleInstance.h"
#ifdef Q_OS_MACOS
#include "app/UrlEventFilter.h"
#endif
#include "core/config.h"
#include "core/discovery.h"
#include "core/unshorten.h"
#include "core/router.h"
#include "lane_version.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#ifdef Q_OS_MACOS
#include <QQuickWindow>
#endif
#include <QSocketNotifier>
#include <QTimer>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

#ifdef Q_OS_WIN
// lane.exe is a GUI program, so a terminal gives it no output. Borrow the
// terminal's, unless the output already goes to a file or a pipe.
static void attachTerminal()
{
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if ((!out || out == INVALID_HANDLE_VALUE) && AttachConsole(ATTACH_PARENT_PROCESS)) {
        std::freopen("CONOUT$", "w", stdout);
        std::freopen("CONOUT$", "w", stderr);
    }
}
#else
namespace
{
int g_sigtermPipe[2] = {-1, -1};

void handleSigterm(int)
{
    // write() is async-signal-safe. The GUI thread turns the byte into quit().
    char byte = 1;
    if (g_sigtermPipe[1] >= 0) {
        const ssize_t n = ::write(g_sigtermPipe[1], &byte, 1);
        (void)n;
    }
}
}
#endif

static const char *actionName(Lane::Decision::Action action)
{
    switch (action) {
    case Lane::Decision::Action::Launch:
        return "launch";
    case Lane::Decision::Action::Pick:
        return "pick";
    case Lane::Decision::Action::Copy:
        return "copy";
    }
    return "pick";
}

static int explainUrl(const QString &url, const QString &sender)
{
    const auto cfg = Lane::loadConfig(Lane::defaultConfigPath());
    const auto targets = Lane::applyConfigToTargets(Lane::discoverTargets(Lane::defaultDiscoveryPaths()), cfg);
    // Resolve short links like a real click does, or the printed decision
    // is for the shortener instead of the page.
    Lane::UnshortenFn unshorten;
    if (cfg.unshorten) {
        unshorten = [](const QString &u) { return Lane::unshortenSync(u, 1800); };
    }
    const auto [click, d] = Lane::explainLink(url, targets, cfg, unshorten, {}, {}, sender);
    std::fprintf(stdout, "url\t%s\n", qPrintable(click.originalUrl));
    std::fprintf(stdout, "match\t%s\n", qPrintable(click.matchUrl));
    std::fprintf(stdout, "open\t%s\n", qPrintable(click.openUrl));
    if (!click.removedTrackingParams.isEmpty()) {
        std::fprintf(stdout, "cleaned\t%s\n", qPrintable(click.removedTrackingParams.join(QStringLiteral(", "))));
    }
    std::fprintf(stdout, "host\t%s\n", qPrintable(click.host));
    std::fprintf(stdout, "action\t%s\n", actionName(d.action));
    std::fprintf(stdout, "reason\t%s\n", qPrintable(d.reason));
    if (!d.memoryKey.isEmpty()) {
        std::fprintf(stdout, "memoryKey\t%s\n", qPrintable(d.memoryKey));
    }
    if (!d.target.id.isEmpty()) {
        std::fprintf(stdout, "target\t%s\t%s\n", qPrintable(d.target.id), qPrintable(d.target.displayName()));
    }
    if (d.action == Lane::Decision::Action::Pick) {
        for (const auto &t : d.pickerTargets) {
            std::fprintf(stdout, "candidate\t%s\t%s\n", qPrintable(t.id), qPrintable(t.displayName()));
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    // Read first, in the process the click started. On Windows that process only
    // forwards the link, and by the time the running Lane has it, the key may
    // be up. Linux has no way to ask and answers false.
    bool shift = false;
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    shift = Lane::platform()->shiftHeld();
#endif
    // Also here: only this process's parent is the app that opened the link.
    QString sender;
#ifdef Q_OS_WIN
    sender = Lane::platform()->linkSender();
#endif
#ifdef Q_OS_WIN
    // Before QApplication, which acts on Qt's own options.
    QStringList given;
    for (int i = 1; i < argc; ++i) {
        given << QString::fromLocal8Bit(argv[i]);
    }
    if (Lane::hasOptionsAfterLink(given)) {
        qCritical("Lane: refusing options after a link");
        return 1;
    }
#endif
    // Plasma's platformtheme plugin calls QQuickStyle::setStyle("org.kde.desktop")
    // from inside QApplication's init, which drags Kirigami and
    // qqc2-desktop-style into the process. The env var outranks that
    // hook, so it is set here, before QGuiApplication constructs the
    // platform theme. The qtquickcontrols2.conf resource covers hosts
    // that do not run a KDE platformtheme plugin.
    qputenv("QT_QUICK_CONTROLS_STYLE", "Fusion");

#ifdef Q_OS_MACOS
    // Observed on a MacBook with Qt Quick's threaded render loop: after a
    // re-show, the picker window gets about 3 frames and then none. The
    // render thread is idle, the fade-in freezes at a partial opacity
    // and the card stays mostly transparent until the window is hidden.
    // With QSG_RENDER_LOOP=basic the stall did not occur in testing (Qt
    // 6.11). Check again after a Qt upgrade: Controller::ensureEngine logs a
    // warning when the setting had no effect. The
    // cause inside the threaded loop is not identified. A non-empty
    // QSG_RENDER_LOOP in the environment still wins; Qt ignores an empty
    // one, so that case gets the basic loop too.
    const bool laneSetRenderLoop = qEnvironmentVariableIsEmpty("QSG_RENDER_LOOP");
    if (laneSetRenderLoop) {
        qputenv("QSG_RENDER_LOOP", "basic");
    }
#endif

    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    Lane::migrateLegacyConfig();
    app.setApplicationName(QStringLiteral("Lane"));
    app.setOrganizationName(QStringLiteral("lane"));
    app.setOrganizationDomain(QStringLiteral("lane.app"));
    app.setDesktopFileName(QStringLiteral("app.lane.Lane"));
    app.setApplicationVersion(QStringLiteral(LANE_VERSION_STRING));
    Lane::CrashLog::install();

#ifdef Q_OS_MACOS
    // LaunchServices posts QFileOpenEvent to the application object from
    // the first click, including events raised before Controller exists;
    // the filter queues them and drains once openUrl is wired below.
    Lane::UrlEventFilter urlEvents(&app);
    app.installEventFilter(&urlEvents);
#endif

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Lane — Plasma link router"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption daemonOpt(QStringLiteral("daemon"), QStringLiteral("Run in the background without opening settings"));
    QCommandLineOption pickOpt(QStringList{QStringLiteral("p"), QStringLiteral("pick")}, QStringLiteral("Always show the picker"));
    QCommandLineOption listOpt(QStringLiteral("list"), QStringLiteral("Print discovered targets and exit"));
    QCommandLineOption explainOpt(QStringLiteral("explain"), QStringLiteral("Print the routing decision and exit"));
    QCommandLineOption settingsOpt(QStringList{QStringLiteral("settings"), QStringLiteral("configure")}, QStringLiteral("Open settings"));
    QCommandLineOption rediscoverOpt(QStringLiteral("rediscover"), QStringLiteral("Reload config and rescan browser targets in the running daemon"));
    QCommandLineOption configPathOpt(QStringLiteral("config-path"), QStringLiteral("Print the config file path and exit"));
    QCommandLineOption clipboardOpt(QStringLiteral("clipboard"), QStringLiteral("Route the URL currently on the clipboard"));
    parser.addOption(daemonOpt);
    parser.addOption(pickOpt);
    parser.addOption(listOpt);
    parser.addOption(explainOpt);
    QCommandLineOption fromOpt(QStringLiteral("from"), QStringLiteral("With --explain: the app the link came from"),
                               QStringLiteral("app"));
    parser.addOption(fromOpt);
    parser.addOption(settingsOpt);
    parser.addOption(rediscoverOpt);
    parser.addOption(configPathOpt);
    parser.addOption(clipboardOpt);
    parser.addPositionalArgument(QStringLiteral("url"), QStringLiteral("URL to open"), QStringLiteral("[url]"));
    parser.process(app);

#ifdef Q_OS_WIN
    if (parser.isSet(configPathOpt) || parser.isSet(listOpt) || parser.isSet(explainOpt)) {
        attachTerminal();
    }
#endif

    if (parser.isSet(configPathOpt)) {
        std::fprintf(stdout, "%s\n", qPrintable(Lane::defaultConfigPath()));
        return 0;
    }

    if (parser.isSet(listOpt)) {
        const auto cfg = Lane::loadConfig(Lane::defaultConfigPath());
        const auto targets = Lane::applyConfigToTargets(Lane::discoverTargets(Lane::defaultDiscoveryPaths()), cfg);
        std::fprintf(stdout, "targets: %lld\n", static_cast<long long>(targets.size()));
        for (const auto &t : targets) {
            if (t.hidden) {
                continue;
            }
            std::fprintf(stdout,
                         "%s\t%s\t%s\t%s\n",
                         qPrintable(t.id),
                         qPrintable(t.displayName()),
                         qPrintable(t.exec),
                         qPrintable(kindName(t.kind)));
        }
        return 0;
    }

    if (parser.isSet(explainOpt)) {
        const auto urls = parser.positionalArguments();
        if (urls.isEmpty()) {
            std::fprintf(stderr, "lane --explain needs a URL\n");
            return 1;
        }
        return explainUrl(urls.first(), parser.value(fromOpt));
    }
    if (parser.isSet(fromOpt)) {
        std::fprintf(stderr, "lane --from only works with --explain\n");
        return 1;
    }

    // Unique-instance must be claimed before Controller does its startup
    // work (discovery scan + bounded default-handler queries):
    // a duplicate `lane <url>` invocation that reaches past this line is
    // about to exit once the socket refuses a second listener, so
    // anything spent building a Controller here is wasted.
    Lane::SingleInstance instance;
    instance.shiftHeld = shift;
    instance.sender = sender;
    if (!instance.claim()) {
        if (instance.failure.isEmpty()) {
            return 0;
        }
        // A background start has no link and nobody waiting for it.
        if (!parser.isSet(daemonOpt)) {
            Lane::showHandoffNotice(QCoreApplication::arguments());
        }
        return 1;
    }

#ifdef Q_OS_MACOS
    // QSGRenderLoop::instance() reads QSG_RENDER_LOOP once, when the first
    // QQuickWindow is constructed (the software adaptation also caches it
    // in a static), and every later window reuses that loop. Constructing
    // one throwaway window here, before Controller can create the real
    // ones, pins the loop; the variable then goes so browsers and other
    // children Lane spawns do not inherit it. Only done when Lane set it.
    if (laneSetRenderLoop) {
        QQuickWindow loopPrimer;
        qunsetenv("QSG_RENDER_LOOP");
    }
#endif

    Lane::Controller controller;

    instance.onMessage = [&controller, &instance](const QJsonObject &payload) {
        const QString token = payload.value(QStringLiteral("activationToken")).toString();
        if (!token.isEmpty()) {
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
        }
        QStringList args;
        for (const QJsonValue &v : payload.value(QStringLiteral("args")).toArray()) {
            args << v.toString();
        }
#ifdef Q_OS_MACOS
        // A second Finder/Spotlight launch of an LSUIElement app forwards
        // an empty argv. Without a window that feels like a dead click.
        // Cold start stays tray-only when already configured (login item);
        // only this secondary path opens Settings. A forwarded command such
        // as --clipboard must not also open Settings: it would steal focus
        // from the picker that command just opened.
        const bool bareRelaunch = Lane::isBareForwardedInvocation(args);
#endif
        const QString otherCopy = instance.otherCopyNotice(payload);
        if (!otherCopy.isEmpty()) {
            // Linux notification bodies are read as markup.
#ifdef Q_OS_LINUX
            const QString body = otherCopy.toHtmlEscaped();
#else
            const QString body = otherCopy;
#endif
            Lane::platform()->notify(QStringLiteral("Lane is already running"), body, QStringLiteral("app.lane.Lane"));
        }
        controller.handleArgs(args, payload.value(QStringLiteral("shift")).toBool(),
                              payload.value(QStringLiteral("sender")).toString());
#ifdef Q_OS_MACOS
        if (bareRelaunch) {
            controller.openSettings();
        }
#endif
        if (!token.isEmpty()) {
            qunsetenv("XDG_ACTIVATION_TOKEN");
        }
    };

    // Bus-name acquisition is the systemd Type=dbus readiness signal and
    // the only way a launcher's gtk-launch/Open call can reach a running
    // daemon; a failure here is as fatal as KDBusService::Unique's used
    // to be. On macOS this always succeeds (LaunchServices needs none).
    if (!Lane::platform()->registerActivation(
            [&controller](const QStringList &args) { controller.handleArgs(args); },
            [&controller](const QString &url) { controller.openUrl(url); })) {
        std::fprintf(stderr, "lane: could not register D-Bus activation; exiting\n");
        return 1;
    }

    controller.handleArgs(QCoreApplication::arguments(), shift, sender);

    // Loading the picker blocks the GUI thread, so wait until a link that
    // started Lane has been launched.
    QTimer::singleShot(1000, &controller, &Lane::Controller::preloadPicker);

#ifdef Q_OS_MACOS
    // Any URL events queued during startup dispatch here, in order,
    // after positional argv is handled so an explicit URL wins first.
    // Links queued during startup get Shift as it was at launch; later ones
    // as it is when they arrive.
    urlEvents.setSink([&controller, shift](const QString &url) { controller.openUrl(url, shift); });
    urlEvents.setSink([&controller](const QString &url) {
        controller.openUrl(url, Lane::platform()->shiftHeld());
    });
#endif

#ifdef Q_OS_MACOS
    // First launch with no link (and not --daemon/--settings): onboarding
    // means Settings opens now. On Linux handleArgs() already does this;
    // on macOS it only opens Settings via --settings, so the bare-start
    // case needs this. When a link did start Lane the flag survives until
    // the pick or launch completes, and maybeFirstRun fires from launch().
    // --rediscover and --pick are commands, not a bare launch. Opening
    // Settings on top of them hides the thing the user just asked for.
    if (parser.positionalArguments().isEmpty() && !parser.isSet(daemonOpt) && !parser.isSet(settingsOpt)
        && !parser.isSet(rediscoverOpt) && !parser.isSet(pickOpt)) {
        controller.maybeFirstRunSettings();
    }
#endif

#ifndef Q_OS_WIN // Qt turns the end of a Windows session into a quit
    // Whoever started Lane may close our stderr while we keep running (a
    // Raycast script does); the next log line must not kill the app.
    ::signal(SIGPIPE, SIG_IGN);

    // systemctl restart sends SIGTERM. Without this, the process dies
    // without running ~Controller. The pipe hop
    // is what makes the handler allowed to call into Qt.
    // Linux: pipe2 sets CLOEXEC+NONBLOCK atomically. macOS advertises pipe2
    // as a weak libSystem symbol that is NULL on current runtimes, so a
    // direct call SIGSEGVs at startup (KERN_INVALID_ADDRESS at 0); use
    // pipe+fcntl there instead. CLOEXEC is set before any browser launch.
    bool pipeOk = false;
#ifdef Q_OS_MACOS
    if (::pipe(g_sigtermPipe) == 0) {
        ::fcntl(g_sigtermPipe[0], F_SETFD, FD_CLOEXEC);
        ::fcntl(g_sigtermPipe[1], F_SETFD, FD_CLOEXEC);
        ::fcntl(g_sigtermPipe[0], F_SETFL, O_NONBLOCK);
        ::fcntl(g_sigtermPipe[1], F_SETFL, O_NONBLOCK);
        pipeOk = true;
    }
#else
    pipeOk = (::pipe2(g_sigtermPipe, O_CLOEXEC | O_NONBLOCK) == 0);
#endif
    if (!pipeOk) {
        std::fprintf(stderr, "lane: could not set up SIGTERM handling (%s); a restart will not shut down cleanly\n",
                     std::strerror(errno));
    } else {
        auto *sigterm = new QSocketNotifier(g_sigtermPipe[0], QSocketNotifier::Read, &app);
        QObject::connect(sigterm, &QSocketNotifier::activated, &app, [sigterm] {
            sigterm->setEnabled(false);
            char byte = 0;
            const ssize_t n = ::read(g_sigtermPipe[0], &byte, 1);
            (void)n;
            QCoreApplication::quit();
        });
        struct sigaction action{};
        action.sa_handler = handleSigterm;
        sigemptyset(&action.sa_mask);
        action.sa_flags = 0;
        ::sigaction(SIGTERM, &action, nullptr);
        ::sigaction(SIGINT, &action, nullptr); // Ctrl+C in a terminal
    }
#endif

    return app.exec();
}
