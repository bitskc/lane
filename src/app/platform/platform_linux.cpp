#include "platform.h"
#include "linux_handler_state.h"
#include "app/Autostart.h"
#include "app/DBusActivation.h"
#include "core/discovery.h"

#include <LayerShellQt/Window>
#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QProcess>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QHash>
#include <QObject>
#include <QPair>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>

#include <memory>
#include <utility>

#ifdef HAVE_KWAYLANDEXTRAS
#include <KWaylandExtras>
#endif

namespace Lane
{
namespace
{

// Dispatches org.freedesktop.Notifications ActionInvoked/NotificationClosed
// signals back to the lambda a notify() call supplied, keyed by the
// notification id the Notify call returned. Needs Q_OBJECT for
// QDBusConnection::connect's slot matching, so it is moc'd out of this
// .cpp file directly (see the #include at the bottom).
class NotificationDispatcher : public QObject
{
    Q_OBJECT
public:
    static NotificationDispatcher &instance()
    {
        static NotificationDispatcher dispatcher;
        return dispatcher;
    }

    void remember(uint id, const QString &actionId, std::function<void()> action)
    {
        m_pending.insert(id, qMakePair(actionId, std::move(action)));
    }

private Q_SLOTS:
    void onActionInvoked(uint id, const QString &actionKey)
    {
        auto pending = m_pending.take(id);
        if (pending.first == actionKey && pending.second) {
            pending.second();
        }
    }

    void onNotificationClosed(uint id, uint)
    {
        m_pending.remove(id);
    }

private:
    NotificationDispatcher()
    {
        QDBusConnection::sessionBus().connect(
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("/org/freedesktop/Notifications"),
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("ActionInvoked"),
            this, SLOT(onActionInvoked(uint,QString)));
        QDBusConnection::sessionBus().connect(
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("/org/freedesktop/Notifications"),
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("NotificationClosed"),
            this, SLOT(onNotificationClosed(uint,uint)));
    }

    QHash<uint, QPair<QString, std::function<void()>>> m_pending;
};

// Needs to be a QObject too: KWaylandExtras::xdgActivationToken()'s
// QFuture::then(context, ...) continuation and the fallback QTimer both
// want a context object that outlives the request, so the singleton
// itself (never destroyed before the app exits) serves as that context.
class LinuxPlatform final : public QObject, public Platform
{
    Q_OBJECT
public:
    void notify(const QString &summary, const QString &body, const QString &iconName,
                const QString &actionId, const QString &actionLabel,
                std::function<void()> action) override
    {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.isConnected()) {
            qWarning("Lane: no D-Bus session bus available, dropping notification: %s", qPrintable(summary));
            return;
        }

        QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("/org/freedesktop/Notifications"),
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("Notify"));

        QStringList actions;
        if (!actionId.isEmpty()) {
            actions << actionId << actionLabel;
        }

        QVariantMap hints;
        hints.insert(QStringLiteral("desktop-entry"), QStringLiteral("app.lane.Lane"));

        msg << QStringLiteral("Lane")   // app_name
            << quint32(0)                // replaces_id
            << iconName                  // app_icon
            << summary
            << body
            << actions
            << hints
            << qint32(10000);            // expire_timeout, ~10s

        QDBusPendingCall call = bus.asyncCall(msg);
        if (actionId.isEmpty() || !action) {
            // No action to wire up: fire and forget, nothing to dispatch
            // when ActionInvoked fires later.
            return;
        }
        auto *watcher = new QDBusPendingCallWatcher(call);
        QObject::connect(watcher, &QDBusPendingCallWatcher::finished, watcher,
                          [actionId, action](QDBusPendingCallWatcher *w) {
            const QDBusPendingReply<uint> reply = *w;
            if (!reply.isError()) {
                NotificationDispatcher::instance().remember(reply.value(), actionId, action);
            }
            w->deleteLater();
        });
    }

    void autostartSet(bool on) override
    {
        setAutostart(on);
    }

    bool autostartEnabled() const override
    {
        return Lane::autostartEnabled();
    }

    void requestActivationToken(QWindow *source, std::function<void(QString)> done, int timeoutMs) override
    {
#ifdef HAVE_KWAYLANDEXTRAS
        auto resolved = std::make_shared<bool>(false);
        auto finish = [done, resolved](const QString &token) {
            if (*resolved) {
                // Either the compositor already answered and the fallback
                // timer fired anyway, or vice versa; only the first call
                // reaches the caller.
                return;
            }
            *resolved = true;
            done(token);
        };
        KWaylandExtras::xdgActivationToken(source, QString()).then(this, finish);
        QTimer::singleShot(timeoutMs, this, [finish]() { finish(QString()); });
#else
        Q_UNUSED(source);
        Q_UNUSED(timeoutMs);
        done(QString());
#endif
    }

    AutostartStatus autostartStatus() override
    {
        AutostartStatus s;
        s.enabled = Lane::autostartEnabled();
        return s;
    }

    bool watchesDefaultHandlerByFile() const override { return true; }

    void queryDefaultHandler(std::function<void(const DefaultHandlerState &)> done) override
    {
        struct Answers {
            int waiting = 2;
            std::pair<bool, QString> http, https;
        };
        auto answers = std::make_shared<Answers>();
        const auto query = [answers, done](const char *scheme, std::pair<bool, QString> Answers::*slot) {
            runXdgMime({QStringLiteral("query"), QStringLiteral("default"),
                        QStringLiteral("x-scheme-handler/") + QLatin1String(scheme)}, 1500,
                       [answers, done, slot](bool ok, const QString &output) {
                (*answers).*slot = {ok, output};
                if (--answers->waiting == 0) {
                    auto state = linuxDefaultHandlerState(answers->http.first, answers->http.second,
                                                          answers->https.first, answers->https.second);
                    // xdg-mime answers with a file name; people know the app's name.
                    if (state.currentHandler.endsWith(QLatin1String(".desktop"))) {
                        state.currentHandler = desktopEntryName(defaultDiscoveryPaths().applicationDirs, state.currentHandler);
                    }
                    done(state);
                }
            });
        };
        query("http", &Answers::http);
        query("https", &Answers::https);
    }

    void makeDefaultHandler(std::function<void(bool ok)> done) override
    {
        // One after the other: both rewrite mimeapps.list. The limit is long
        // because killing a write half way could damage that file.
        if (std::exchange(m_claiming, true)) {
            return; // a second click while the first is still writing
        }
        const auto claim = [](const char *scheme, std::function<void()> next) {
            runXdgMime({QStringLiteral("default"), QStringLiteral("app.lane.Lane.desktop"),
                        QStringLiteral("x-scheme-handler/") + QLatin1String(scheme)}, 30000,
                       [next](bool, const QString &) { next(); });
        };
        claim("http", [this, claim, done]() {
            claim("https", [this, done]() {
                m_claiming = false;
                queryDefaultHandler([done](const DefaultHandlerState &state) { done(state.isDefault); });
            });
        });
    }

    void configureOverlayWindow(QWindow *window, const QString &scope) override
    {
        auto *ls = LayerShellQt::Window::get(window);
        if (!ls) { // null on X11 / non-wlroots — window behaves as normal
            qWarning() << "Lane: layer-shell unavailable; falling back to normal window";
            return;
        }
        ls->setLayer(LayerShellQt::Window::LayerOverlay);
        LayerShellQt::Window::Anchors anchors;
        anchors.setFlag(LayerShellQt::Window::AnchorTop);
        anchors.setFlag(LayerShellQt::Window::AnchorBottom);
        anchors.setFlag(LayerShellQt::Window::AnchorLeft);
        anchors.setFlag(LayerShellQt::Window::AnchorRight);
        ls->setAnchors(anchors);
        ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
        ls->setExclusiveZone(-1);
        ls->setScope(scope);
        ls->setWantsToBeOnActiveScreen(true);
        ls->setActivateOnShow(true);
        auto *screen = window->screen() ? window->screen() : QGuiApplication::primaryScreen();
        if (screen) {
            window->setGeometry(screen->geometry());
        }
    }

    bool registerActivation(std::function<void(const QStringList &args)> handleArgs,
                            std::function<void(const QString &url)> openUrl) override
    {
        return Lane::registerActivation(std::move(handleArgs), std::move(openUrl));
    }

    bool prefersReducedMotion() const override
    {
        // Linux has no single "reduce motion" setting that is practical
        // to poll across desktops; the animations it would gate are the
        // macOS-cheap ones, so false is the honest answer here.
        return false;
    }

    void readClipboard(std::function<void(const QString &)> done) override
    {
        QString text;
        if (auto *clip = QGuiApplication::clipboard()) {
            text = clip->text().trimmed();
        }
        if (!text.isEmpty()) {
            done(text);
            return;
        }
        // Plasma Wayland: unfocused clients cannot read the selection.
        // Klipper keeps a copy and exposes it over D-Bus.
        QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.kde.klipper"), QStringLiteral("/klipper"),
            QStringLiteral("org.kde.klipper.klipper"), QStringLiteral("getClipboardContents"));
        msg.setAutoStartService(false);
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 1000), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [done](QDBusPendingCallWatcher *w) {
            const QDBusPendingReply<QString> reply = *w;
            w->deleteLater();
            done(reply.isError() ? QString() : reply.value().trimmed());
        });
    }

private:
    bool m_claiming = false;

    // Runs xdg-mime without blocking. `done` is called once: on exit, or when
    // the program cannot start. After `limitMs` it is killed. `ok` means it ran
    // to its end; the output is empty when it reported an error.
    static void runXdgMime(const QStringList &args, int limitMs, std::function<void(bool ok, const QString &output)> done)
    {
        auto *process = new QProcess(QCoreApplication::instance());
        connect(process, &QProcess::finished, process, [process, done](int code, QProcess::ExitStatus status) {
            if (QCoreApplication::closingDown()) {
                return; // quit killed it; start nothing new
            }
            process->deleteLater();
            done(status == QProcess::NormalExit,
                 code == 0 ? QString::fromUtf8(process->readAllStandardOutput()).trimmed() : QString());
        });
        connect(process, &QProcess::errorOccurred, process, [process, done](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                process->deleteLater();
                done(false, QString());
            }
        });
        QTimer::singleShot(limitMs, process, &QProcess::kill);
        process->start(QStringLiteral("xdg-mime"), args);
    }
};

} // namespace

Platform *platform()
{
    static LinuxPlatform instance;
    return &instance;
}

} // namespace Lane

#include "platform_linux.moc"
