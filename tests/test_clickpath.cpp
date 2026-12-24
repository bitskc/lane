// The whole click path in a real Controller: openUrl or argv in, routing,
// picker or hold bar, and a child process out. The browser is this program
// again: started with --browser it writes down the URL it was given.

#include "app/Controller.h"
#include "app/PickerModel.h"

#include "windows_sandbox.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QWindow>

#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(LaneUiPlugin)

using namespace Lane;

namespace
{

QString sandbox; // set in main()

QDir launchDir()
{
    return QDir(sandbox + QStringLiteral("/launched"));
}

// What the browser was started with, sorted. Every child has a file of its own.
QStringList launched()
{
    QStringList urls;
    for (const QString &name : launchDir().entryList({QStringLiteral("*.txt")}, QDir::Files)) {
        QFile f(launchDir().filePath(name));
        if (f.open(QIODevice::ReadOnly)) {
            urls << QString::fromUtf8(f.readAll());
        }
    }
    urls.sort();
    return urls;
}

int browserMain(const QString &dir, const QString &url)
{
    const QString file = dir + QLatin1Char('/') + QString::number(QCoreApplication::applicationPid());
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly) || f.write(url.toUtf8()) < 0) {
        return 1;
    }
    f.close();
    return f.rename(file + QStringLiteral(".txt")) ? 0 : 1; // never seen half written
}

void writeFile(const QString &path, const QByteArray &content)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(f.write(content), content.size());
}

bool visible(QWindow *window)
{
    return window && window->isVisible();
}

} // namespace

class ClickPathTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void init()
    {
        launchDir().removeRecursively();
        QVERIFY(QDir().mkpath(launchDir().path()));

        const QString id = QStringLiteral("custom:fake");
        const QJsonObject target{{QStringLiteral("id"), id},
                                 {QStringLiteral("name"), QStringLiteral("Fake")},
                                 {QStringLiteral("exec"), QCoreApplication::applicationFilePath()},
                                 {QStringLiteral("args"), QJsonArray{QStringLiteral("--browser"), launchDir().path(),
                                                                     QStringLiteral("$url")}},
                                 {QStringLiteral("kind"), QStringLiteral("custom")}};
        const QJsonObject rule{{QStringLiteral("pattern"), QStringLiteral("rule.example")},
                               {QStringLiteral("scope"), QStringLiteral("domain")},
                               {QStringLiteral("targetId"), id}};
        const QJsonObject config{
            {QStringLiteral("customTargets"), QJsonArray{target}},
            {QStringLiteral("rules"), QJsonArray{rule}},
            {QStringLiteral("remembered"),
             QJsonObject{{QStringLiteral("first.example"), id}, {QStringLiteral("second.example"), id}}},
            {QStringLiteral("holdAutoOpen"), true},
            {QStringLiteral("holdMs"), 400},
            {QStringLiteral("toast"), false},
            {QStringLiteral("unshorten"), false},
        };
        writeFile(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                      + QStringLiteral("/lane/config.json"),
                  QJsonDocument(config).toJson());
    }

    void ruleLaunchesWithoutPicker()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://rule.example/a?utm_source=x&id=1"));
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://rule.example/a?id=1")});
        QVERIFY(!visible(c.pickerWindow()));
    }

    void pickLaunchesTheClickedUrl()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://other.example/"), /*forcePicker=*/true);
        QVERIFY(visible(c.pickerWindow()));
        QVERIFY(launched().isEmpty());
        c.pickId(QStringLiteral("custom:fake"));
        QVERIFY(!visible(c.pickerWindow()));
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://other.example/")});
    }

    void newerClickReplacesTheHold()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://first.example/"));
        c.openUrl(QStringLiteral("https://second.example/"));
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://second.example/")});
        QTest::qWait(1000); // longer than a hold plus the token timeout
        QCOMPARE(launched(), QStringList{QStringLiteral("https://second.example/")});
    }

    void cancelledHoldShowsThePicker()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://first.example/"));
        c.cancelHold();
        QVERIFY(visible(c.pickerWindow()));
        QTest::qWait(1000);
        QVERIFY(launched().isEmpty());
    }

    void argvRoutesEveryUrlAndHonoursPick()
    {
        Controller c;
        c.handleArgs({QStringLiteral("lane"), QStringLiteral("https://rule.example/1"),
                      QStringLiteral("https://rule.example/2")});
        const QStringList both{QStringLiteral("https://rule.example/1"), QStringLiteral("https://rule.example/2")};
        QTRY_COMPARE(launched(), both);

        c.handleArgs({QStringLiteral("lane"), QStringLiteral("-p"), QStringLiteral("https://rule.example/3")});
        QVERIFY(visible(c.pickerWindow()));
        QCOMPARE(launched(), both);
    }

#ifndef Q_OS_MACOS // reads the real pasteboard there
    void clipboardGoesThroughTheRules()
    {
        Controller c;
        QGuiApplication::clipboard()->setText(QStringLiteral("  https://rule.example/clip \n"));
        c.handleArgs({QStringLiteral("lane"), QStringLiteral("--clipboard")});
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://rule.example/clip")});
    }
#endif
};

int main(int argc, char **argv)
{
    if (argc == 4 && qstrcmp(argv[1], "--browser") == 0) {
        return browserMain(QString::fromLocal8Bit(argv[2]), QString::fromLocal8Bit(argv[3]));
    }
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        return 2;
    }
    sandbox = tmp.path();
    const QString run = sandbox + QStringLiteral("/run");
    QDir().mkpath(run);
    QFile::setPermissions(run, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    qputenv("HOME", sandbox.toUtf8());
    // macOS resolves paths through this and ignores HOME.
    qputenv("CFFIXED_USER_HOME", sandbox.toUtf8());
    for (const char *name : {"XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_DATA_DIRS"}) {
        qputenv(name, QByteArray(sandbox.toUtf8() + '/' + name));
    }
    qputenv("XDG_RUNTIME_DIR", run.toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    qputenv("QT_QUICK_CONTROLS_STYLE", "Fusion");

    useWindowsSandbox();
    QApplication app(argc, argv);
    ClickPathTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_clickpath.moc"
