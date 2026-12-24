#pragma once

#include <QFileSystemWatcher>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QTimer>

class QWinEventNotifier;

namespace Lane
{

// Says when a program was installed or removed, without polling: the
// application folders are watched, and on Windows the registry keys browsers
// register under. Profile files are not watched; browsers rewrite theirs all
// the time.
class InstallWatcher : public QObject
{
    Q_OBJECT
public:
    InstallWatcher(const QStringList &applicationDirs, const QStringList &registryKeys, QObject *parent = nullptr);
    ~InstallWatcher() override;

Q_SIGNALS:
    // Once per burst, after it has been quiet, and only if the list of
    // programs differs.
    void changed();

private:
    QStringList snapshot() const;

    QStringList m_dirs;
    QStringList m_keys;
    QStringList m_seen;
    QFileSystemWatcher m_watcher;
    QTimer m_quiet;
#ifdef Q_OS_WIN
    struct KeyWatch {
        void *key;
        void *event;
        QWinEventNotifier *notifier;
    };
    QList<KeyWatch> m_keyWatches;
#endif
};

} // namespace Lane
