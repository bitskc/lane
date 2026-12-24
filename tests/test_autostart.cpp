#include "app/Autostart.h"

#include <QCoreApplication>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Lane;

class AutostartTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void execArgument_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("expected");
        QTest::newRow("plain") << QStringLiteral("/usr/bin/lane") << QStringLiteral("/usr/bin/lane");
        QTest::newRow("space") << QStringLiteral("/opt/my apps/lane") << QStringLiteral("\"/opt/my apps/lane\"");
        QTest::newRow("percent") << QStringLiteral("/opt/50%/lane") << QStringLiteral("/opt/50%%/lane");
        QTest::newRow("dollar") << QStringLiteral("/opt/$x/lane") << QStringLiteral(R"("/opt/\\$x/lane")");
        QTest::newRow("backslash") << QStringLiteral(R"(/opt/a\b/lane)") << QStringLiteral(R"("/opt/a\\\\b/lane")");
    }
    void execArgument()
    {
        QFETCH(QString, path);
        QFETCH(QString, expected);
        QCOMPARE(desktopExecArgument(path), expected);
    }

    void setAndClear()
    {
        const QString file = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
            + QStringLiteral("/autostart/app.lane.Lane.desktop");
        QVERIFY(!autostartEnabled());
        setAutostart(true);
        QVERIFY(autostartEnabled());
        QFile f(file);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(f.readAll());
        const QString line = QStringLiteral("\nExec=") + desktopExecArgument(QCoreApplication::applicationFilePath())
            + QStringLiteral(" --daemon\n");
        QVERIFY(text.contains(line));
        f.close();
        setAutostart(false);
        QVERIFY(!autostartEnabled());
        QVERIFY(!QFile::exists(file));
    }
};

int main(int argc, char **argv)
{
    // Before any path lookup, so the real autostart folder is never touched.
    // macOS resolves paths through CFFIXED_USER_HOME.
    QTemporaryDir home;
    if (!home.isValid()) {
        return 2;
    }
    qputenv("HOME", home.path().toUtf8());
    qputenv("CFFIXED_USER_HOME", home.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", (home.path() + QStringLiteral("/cfg")).toUtf8());
    QCoreApplication app(argc, argv);
    AutostartTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_autostart.moc"
