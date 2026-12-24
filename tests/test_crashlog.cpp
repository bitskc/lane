#include "app/CrashLog.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <cstdlib>

class CrashLogTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    // Runs this program again as the process that crashes.
    void crashLeavesAPrivateLog()
    {
        QTemporaryDir home;
        QVERIFY(home.isValid());
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("HOME"), home.path());
        env.insert(QStringLiteral("CFFIXED_USER_HOME"), home.path());
        env.insert(QStringLiteral("XDG_DATA_HOME"), home.path() + QStringLiteral("/data"));
        QProcess child;
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--crash")});
        QVERIFY(child.waitForFinished(30000));
        QCOMPARE(child.exitStatus(), QProcess::CrashExit); // still dies of the signal

        QString folder = home.path();
#ifdef Q_OS_WIN // which has no variable to move the folder
        folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
        QStringList logs;
        QDirIterator it(folder, {QStringLiteral("crash-*.log")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            logs << it.next();
        }
        QCOMPARE(logs.size(), 1);
        QFile log(logs.first());
        QVERIFY(log.open(QIODevice::ReadOnly));
        const QByteArray text = log.readAll();
        QVERIFY2(text.startsWith("SIGABRT\n"), text.constData());
        QVERIFY2(text.contains("last words"), text.constData());
#ifndef Q_OS_WIN // the profile folder is private there
        const auto others = QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup
            | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
        QVERIFY(!(log.permissions() & others));
#endif
    }
};

int main(int argc, char **argv)
{
#ifdef Q_OS_WIN
    QStandardPaths::setTestModeEnabled(true);
#endif
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Lane"));
    if (app.arguments().contains(QStringLiteral("--crash"))) {
        Lane::CrashLog::install();
        qWarning("last words");
        std::abort();
    }
#ifdef Q_OS_WIN
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!data.contains(QLatin1String("qttest"))) {
        return 2;
    }
    QDir(data).removeRecursively();
#endif
    CrashLogTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_crashlog.moc"
