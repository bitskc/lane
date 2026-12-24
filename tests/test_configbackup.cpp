// Export and import through a real Controller: nothing changes until the
// import is confirmed, the old file is kept, and start at login is not taken
// from the file.

#include "app/Controller.h"
#include "windows_sandbox.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include "core/config.h"

Q_IMPORT_QML_PLUGIN(LaneUiPlugin)

using namespace Lane;

class ConfigBackupTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void importWaitsForConfirmation();
    void hurlImportAddsRules();
};

void ConfigBackupTest::importWaitsForConfirmation()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("in.json"));
    Config in;
    in.autostart = true;
    in.watchdogEnabled = false;
    Rule rule;
    rule.id = QStringLiteral("r");
    rule.pattern = QStringLiteral("imported.example");
    in.rules = {rule};
    in.firstRunSteps = QStringList{QStringLiteral("from-the-file")};
    QVERIFY(saveConfig(file, in));

    Controller c;
    const bool autostart = c.autostart();
    c.previewImport(file);
    QVERIFY(c.importSummary().contains(QStringLiteral("Rules: 1.")));
    QCOMPARE(c.ruleModel()->rowCount(), 0);
    c.cancelImport();
    c.confirmImport();
    QCOMPARE(c.ruleModel()->rowCount(), 0);

    c.previewImport(file);
    c.confirmImport();
    QCOMPARE(c.ruleModel()->rules().value(0).pattern, QStringLiteral("imported.example"));
    QVERIFY(!c.watchdogEnabled());
    QCOMPARE(c.autostart(), autostart);
    QVERIFY2(c.configMessage().startsWith(QStringLiteral("Settings imported.")), qPrintable(c.configMessage()));
    QCOMPARE(loadConfig(defaultConfigPath()).autostart, autostart);
    // This computer's setup list, not the file's.
    QVERIFY(loadConfig(defaultConfigPath()).firstRunSteps == QStringList());

    const QString exported = dir.filePath(QStringLiteral("out.json"));
    c.exportConfigTo(exported);
    QCOMPARE(loadConfig(exported).rules.value(0).pattern, QStringLiteral("imported.example"));
    QVERIFY(!loadConfig(exported).firstRunSteps);

    // A refused file says why and leaves the rules alone.
    c.previewImport(dir.filePath(QStringLiteral("nothing.json")));
    QVERIFY(c.importSummary().isEmpty());
    QVERIFY(!c.configMessage().isEmpty());
    QCOMPARE(c.ruleModel()->rowCount(), 1);
}

void ConfigBackupTest::hurlImportAddsRules()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("UserSettings.json"));
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    // No program to find on this machine: a rule on it is listed, not added.
    f.write(R"({"Browsers":[{"Id":"a","Name":"Gone","ExePath":"C:/no/such.exe"}],
                "Rulesets":[{"BrowserId":"a","Rules":["d$gone.example"]}]})");
    f.close();

    Controller c;
    const int before = c.ruleModel()->rowCount();
    c.previewImport(file);
    QVERIFY(c.importSummary().isEmpty()); // nothing to confirm
    QVERIFY(c.configMessage().contains(QStringLiteral("gone.example")));
    c.confirmImport();
    QCOMPARE(c.ruleModel()->rowCount(), before);
}

int main(int argc, char **argv)
{
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        return 2;
    }
    const QString run = tmp.path() + QStringLiteral("/run");
    QDir().mkpath(run);
    QFile::setPermissions(run, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    qputenv("HOME", tmp.path().toUtf8());
    qputenv("CFFIXED_USER_HOME", tmp.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", (tmp.path() + QStringLiteral("/cfg")).toUtf8());
    qputenv("XDG_DATA_HOME", (tmp.path() + QStringLiteral("/data")).toUtf8());
    qputenv("XDG_DATA_DIRS", (tmp.path() + QStringLiteral("/share")).toUtf8());
    qputenv("XDG_RUNTIME_DIR", run.toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    qputenv("QT_QUICK_CONTROLS_STYLE", "Fusion");

    useWindowsSandbox();
    QApplication app(argc, argv);
    ConfigBackupTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_configbackup.moc"
