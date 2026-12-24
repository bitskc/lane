#include "platform.h"

#include "core/matcher.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QGuiApplication>
#include <QObject>
#include <QPointer>
#include <QSettings>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QUrl>
#include <QWindow>

#include <qt_windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <tlhelp32.h>

#include <iterator>
#include <utility>

namespace Lane
{
namespace
{

const QString kProgId = QStringLiteral("LaneURL");
const QString kProgIdKey = QStringLiteral("Software\\Classes\\LaneURL");
const QString kClientKey = QStringLiteral("Software\\Clients\\StartMenuInternet\\Lane");
const QString kRunKey = QStringLiteral("Software\\Microsoft\\Windows\\CurrentVersion\\Run");

QSettings userKey(const QString &path)
{
    return QSettings(QStringLiteral("HKEY_CURRENT_USER\\") + path, QSettings::NativeFormat);
}

QString quotedExe()
{
    return QLatin1Char('"') + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + QLatin1Char('"');
}

QString openCommand()
{
    return quotedExe() + QLatin1String(" \"%1\"");
}

QString autostartCommand()
{
    return quotedExe() + QLatin1String(" --daemon");
}

// What Windows uses for a scheme right now, policies included. Reading the
// UserChoice key instead would miss those.
QString schemeInfo(const wchar_t *scheme, ASSOCSTR what)
{
    wchar_t buffer[1024];
    DWORD size = DWORD(std::size(buffer));
    if (FAILED(AssocQueryStringW(ASSOCF_IS_PROTOCOL, what, scheme, nullptr, buffer, &size))) {
        return {};
    }
    return QString::fromWCharArray(buffer);
}

// Lists Lane among the browsers in Windows Settings. For this user only, so
// it needs no administrator. http and https are all it claims.
void registerAsBrowser()
{
    const QString exe = quotedExe();
    const QString icon = exe + QLatin1String(",0");

    QSettings progId = userKey(kProgIdKey);
    progId.setValue(QStringLiteral("Default"), QStringLiteral("Lane link"));
    progId.setValue(QStringLiteral("URL Protocol"), QStringLiteral(""));
    progId.setValue(QStringLiteral("DefaultIcon/Default"), icon);
    progId.setValue(QStringLiteral("shell/open/command/Default"), openCommand());
    progId.sync();

    QSettings client = userKey(kClientKey);
    client.setValue(QStringLiteral("Default"), QStringLiteral("Lane"));
    client.setValue(QStringLiteral("DefaultIcon/Default"), icon);
    client.setValue(QStringLiteral("shell/open/command/Default"), exe);
    client.setValue(QStringLiteral("Capabilities/ApplicationName"), QStringLiteral("Lane"));
    client.setValue(QStringLiteral("Capabilities/ApplicationDescription"),
                    QStringLiteral("Sends each link to the right browser profile, web app or program."));
    client.setValue(QStringLiteral("Capabilities/ApplicationIcon"), icon);
    client.setValue(QStringLiteral("Capabilities/StartMenu/StartMenuInternet"), QStringLiteral("Lane"));
    client.setValue(QStringLiteral("Capabilities/URLAssociations/http"), kProgId);
    client.setValue(QStringLiteral("Capabilities/URLAssociations/https"), kProgId);
    client.sync();

    QSettings apps = userKey(QStringLiteral("Software\\RegisteredApplications"));
    apps.setValue(QStringLiteral("Lane"), QString(kClientKey + QLatin1String("\\Capabilities")));
    apps.sync();

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

class WindowsPlatform final : public QObject, public Platform
{
public:
    void setTrayIcon(QSystemTrayIcon *tray) override
    {
        m_tray = tray;
        connect(tray, &QSystemTrayIcon::messageClicked, this, [this] {
            if (const auto action = std::exchange(m_action, {})) {
                action();
            }
        });
    }

    void notify(const QString &summary, const QString &body, const QString &iconName,
                const QString &actionId, const QString &actionLabel,
                std::function<void()> action) override
    {
        Q_UNUSED(iconName);
        Q_UNUSED(actionId);
        if (!m_tray) {
            return;
        }
        // Tray messages have no buttons, so a click on the message is the action.
        m_action = std::move(action);
        const QString text = actionLabel.isEmpty()
            ? body
            : body + QStringLiteral("\nClick this message: %1").arg(actionLabel);
        m_tray->showMessage(summary, text, m_tray->icon(), 10000);
    }

    void autostartSet(bool on) override
    {
        QSettings run = userKey(kRunKey);
        if (on) {
            run.setValue(QStringLiteral("Lane"), autostartCommand());
        } else {
            run.remove(QStringLiteral("Lane"));
        }
    }

    bool autostartEnabled() const override
    {
        // An entry for another path is one from before Lane was moved.
        if (userKey(kRunKey).value(QStringLiteral("Lane")).toString().compare(autostartCommand(), Qt::CaseInsensitive)) {
            return false;
        }
        // Task Manager turns an entry off here. An odd first byte means off.
        BYTE data[12] = {};
        DWORD size = sizeof(data);
        const LSTATUS found = RegGetValueW(
            HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
            L"Lane", RRF_RT_REG_BINARY, nullptr, data, &size);
        return found != ERROR_SUCCESS || !(data[0] & 1);
    }

    AutostartStatus autostartStatus() override
    {
        AutostartStatus s;
        s.enabled = autostartEnabled();
        if (!s.enabled && !userKey(kRunKey).value(QStringLiteral("Lane")).toString()
                               .compare(autostartCommand(), Qt::CaseInsensitive)) {
            s.error = AutostartError::RequiresApproval;
        }
        return s;
    }

    bool watchesDefaultHandlerByFile() const override { return false; }

    void queryDefaultHandler(std::function<void(const DefaultHandlerState &)> done) override
    {
        done(defaultHandlerState());
    }

    void makeDefaultHandler(std::function<void(bool ok)> done) override
    {
        registerAsBrowser();
        if (defaultHandlerState().isDefault) {
            done(true); // only the path of lane.exe had changed
            return;
        }
        // Windows lets only the user choose a default browser. Open the page
        // and look now and then whether they did.
        QDesktopServices::openUrl(QUrl(QStringLiteral("ms-settings:defaultapps?registeredAppUser=Lane")));
        m_checksLeft = 150;
        m_check.setInterval(2000);
        m_check.disconnect();
        connect(&m_check, &QTimer::timeout, this, [this, done] {
            const bool isDefault = defaultHandlerState().isDefault;
            if (isDefault || --m_checksLeft <= 0) {
                m_check.stop();
                done(isDefault);
            }
        });
        m_check.start();
    }

    void configureOverlayWindow(QWindow *window, const QString &scope) override
    {
        Q_UNUSED(scope);
        // Tool keeps the overlay off the taskbar.
        window->setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    }

    bool registerActivation(std::function<void(const QStringList &args)> handleArgs,
                            std::function<void(const QString &url)> openUrl) override
    {
        // Windows starts lane.exe for each link; SingleInstance passes it on.
        Q_UNUSED(handleArgs);
        Q_UNUSED(openUrl);
        return true;
    }

    void requestActivationToken(QWindow *source, std::function<void(QString)> done, int timeoutMs) override
    {
        // launchTarget() grants the browser the foreground itself.
        Q_UNUSED(source);
        Q_UNUSED(timeoutMs);
        done(QString());
    }

    bool canReadShift() const override { return true; }
    bool shiftHeld() const override { return GetAsyncKeyState(VK_SHIFT) < 0; }

    // ShellExecute starts the browser as a child of the app that asked, unless
    // the shell or a broker did it for them; senderFromParent() rejects those.
    bool canReadSender() const override { return true; }
    QString linkSender() const override
    {
        const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE) {
            return {};
        }
        DWORD parentId = 0;
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
            if (entry.th32ProcessID == GetCurrentProcessId()) {
                parentId = entry.th32ParentProcessID;
                break;
            }
        }
        CloseHandle(snapshot);
        const HANDLE parent = parentId ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, parentId) : nullptr;
        if (!parent) {
            return {};
        }
        const auto started = [](HANDLE process) -> quint64 {
            FILETIME created{}, exited{}, kernel{}, user{};
            if (!GetProcessTimes(process, &created, &exited, &kernel, &user)) {
                return 0;
            }
            return (quint64(created.dwHighDateTime) << 32) | created.dwLowDateTime;
        };
        wchar_t path[1024];
        DWORD length = DWORD(std::size(path));
        QString sender;
        if (QueryFullProcessImageNameW(parent, 0, path, &length)) {
            sender = senderFromParent(QString::fromWCharArray(path, int(length)), started(parent),
                                      started(GetCurrentProcess()));
        }
        CloseHandle(parent);
        return sender;
    }

    bool prefersReducedMotion() const override
    {
        BOOL animations = TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0);
        return !animations;
    }

    void readClipboard(std::function<void(const QString &)> done) override
    {
        done(QGuiApplication::clipboard()->text().trimmed());
    }

private:
    static DefaultHandlerState defaultHandlerState()
    {
        const QString http = schemeInfo(L"http", ASSOCSTR_PROGID);
        const QString https = schemeInfo(L"https", ASSOCSTR_PROGID);
        const bool httpIsLane = http == kProgId;
        const bool httpsIsLane = https == kProgId;

        DefaultHandlerState s;
        s.answered = !http.isEmpty() || !https.isEmpty();
        s.currentHandler = schemeInfo(httpIsLane ? L"https" : L"http", ASSOCSTR_FRIENDLYAPPNAME);
        using Status = DefaultHandlerState::Status;
        if (httpIsLane != httpsIsLane) {
            s.status = Status::Partial;
        } else if (httpIsLane) {
            const QString command =
                userKey(kProgIdKey).value(QStringLiteral("shell/open/command/Default")).toString();
            s.isDefault = command.compare(openCommand(), Qt::CaseInsensitive) == 0;
            s.status = s.isDefault ? Status::Registered : Status::OtherCopy;
        }
        return s;
    }

    QPointer<QSystemTrayIcon> m_tray;
    std::function<void()> m_action;
    QTimer m_check;
    int m_checksLeft = 0;
};

} // namespace

Platform *platform()
{
    static WindowsPlatform instance;
    return &instance;
}

} // namespace Lane
