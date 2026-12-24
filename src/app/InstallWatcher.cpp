#include "app/InstallWatcher.h"

#include <QDateTime>
#include <QDir>
#include <QSettings>

#ifdef Q_OS_WIN
#include <QWinEventNotifier>
#include <qt_windows.h>
#endif

namespace Lane
{

InstallWatcher::InstallWatcher(const QStringList &applicationDirs, const QStringList &registryKeys, QObject *parent)
    : QObject(parent)
    , m_dirs(applicationDirs)
    , m_keys(registryKeys)
{
    m_dirs.removeDuplicates();
    m_seen = snapshot();
    // Long enough for an installer to finish writing, and at most one rescan per burst.
    m_quiet.setSingleShot(true);
    m_quiet.setInterval(3000);
    connect(&m_quiet, &QTimer::timeout, this, [this] {
        const QStringList now = snapshot();
        if (now != m_seen) {
            m_seen = now;
            Q_EMIT changed();
        }
    });
    // shortcut: a folder that does not exist yet is not watched until Lane restarts.
    for (const QString &dir : std::as_const(m_dirs)) {
        if (QDir(dir).exists()) {
            m_watcher.addPath(dir);
        }
    }
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_quiet, qOverload<>(&QTimer::start));
#ifdef Q_OS_WIN
    for (const QString &path : std::as_const(m_keys)) {
        const HKEY root = path.startsWith(QLatin1String("HKEY_CURRENT_USER")) ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
        QString name = path.section(QLatin1Char('\\'), 1);
        HKEY key = nullptr;
        if (RegOpenKeyExW(root, qUtf16Printable(name), 0, KEY_NOTIFY, &key) != ERROR_SUCCESS) {
            // Not there until the first such browser: watch the parent instead.
            name = name.section(QLatin1Char('\\'), 0, -2);
            if (RegOpenKeyExW(root, qUtf16Printable(name), 0, KEY_NOTIFY, &key) != ERROR_SUCCESS) {
                continue;
            }
        }
        const HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        const auto arm = [key, event] {
            RegNotifyChangeKeyValue(key, TRUE, REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_THREAD_AGNOSTIC, event, TRUE);
        };
        arm();
        auto *notifier = new QWinEventNotifier(event);
        connect(notifier, &QWinEventNotifier::activated, this, [this, arm] {
            arm();
            m_quiet.start();
        });
        m_keyWatches.append({key, event, notifier});
    }
#endif
}

InstallWatcher::~InstallWatcher()
{
#ifdef Q_OS_WIN
    for (const KeyWatch &watch : std::as_const(m_keyWatches)) {
        delete watch.notifier; // before its handle is closed
        RegCloseKey(static_cast<HKEY>(watch.key));
        CloseHandle(watch.event);
    }
#endif
}

QStringList InstallWatcher::snapshot() const
{
    QStringList out;
    for (const QString &dir : m_dirs) {
        const auto entries = QDir(dir).entryInfoList({QStringLiteral("*.desktop"), QStringLiteral("*.app")},
                                                     QDir::Files | QDir::Dirs, QDir::Name);
        for (const QFileInfo &entry : entries) {
            out << entry.filePath() + QLatin1Char(' ') + QString::number(entry.lastModified().toMSecsSinceEpoch());
        }
    }
#ifdef Q_OS_WIN
    for (const QString &key : m_keys) {
        const auto names = QSettings(key, QSettings::NativeFormat).childGroups();
        for (const QString &name : names) {
            out << QString(key + QLatin1Char('\\') + name);
        }
    }
#endif
    return out;
}

} // namespace Lane
