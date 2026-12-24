// First-run flag (design D2). Settings is the onboarding, so it opens at
// most once: an explicit Settings open consumes the flag, and the startup
// hook must not open it again. A config file that already exists is not a
// first run. Fails if openSettings() leaves the flag set.

#include "app/Controller.h"
#include "core/discovery.h"

#include "windows_sandbox.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QWindow>

#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(LaneUiPlugin)

using namespace Lane;

namespace
{

QString configFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/lane/config.json");
}

void removeConfig()
{
    QFile::remove(configFile());
}

QJsonObject savedConfig()
{
    QFile file(configFile());
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// Delegates and cards are visual children, so findChild() can miss them.
QQuickItem *find(QQuickItem *item, const QString &name)
{
    if (item->objectName() == name && item->isVisible()) {
        return item;
    }
    const auto children = item->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = find(child, name)) {
            return found;
        }
    }
    return nullptr;
}

QQuickItem *shown(QWindow *window, const char *name)
{
    return find(static_cast<QQuickWindow *>(window)->contentItem(), QString::fromLatin1(name));
}

bool press(QWindow *window, const char *name)
{
    QQuickItem *item = shown(window, name);
    if (!item) {
        return false;
    }
    item->forceActiveFocus(Qt::TabFocusReason);
    if (!item->hasActiveFocus()) {
        return false;
    }
    QTest::keyClick(window, Qt::Key_Space);
    return true;
}

} // namespace

class FirstRunTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void explicitSettingsConsumesFirstRun();
    void existingConfigIsNotFirstRun();
    void checklistStaysUntilSkipped();
    void defaultHandlerIsNamedLikeTheApp();
#ifdef Q_OS_LINUX
    void checklistEndsWhenEveryStepIsDone();
#endif
};

void FirstRunTest::explicitSettingsConsumesFirstRun()
{
    removeConfig();
    QVERIFY2(!QFile::exists(configFile()), "this case needs a missing config file");

    Controller fresh;
    QVERIFY2(fresh.firstRunPending(), "no config file means first run");

    fresh.openSettings();
    QVERIFY2(!fresh.firstRunPending(), "an explicit Settings open consumes first run");
    QWindow *window = fresh.settingsWindow();
    QVERIFY2(window, "Settings must actually load");
    QVERIFY(window->isVisible());

    fresh.maybeFirstRunSettings();
    QCOMPARE(fresh.settingsWindow(), window);
    QVERIFY2(!fresh.firstRunPending(), "the startup hook must not reopen first-run Settings");
}

void FirstRunTest::existingConfigIsNotFirstRun()
{
    const QString path = configFile();
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(file.write("{}\n") >= 0);
    file.close();

    Controller again;
    QVERIFY2(!again.firstRunPending(), "an existing config is not a first run");
    QVERIFY2(!again.firstRunChecklist(), "someone with a config never sees the checklist");
    again.maybeFirstRunSettings();
    QVERIFY2(again.settingsWindow() == nullptr, "startup hook must not open Settings when config exists");
}

void FirstRunTest::checklistStaysUntilSkipped()
{
    removeConfig();
    {
        Controller fresh;
        QVERIFY(fresh.firstRunChecklist());
    }
    // Quitting half way keeps it.
    Controller c;
    QVERIFY(c.firstRunChecklist());
    c.openSettings();
    QWindow *window = c.settingsWindow();
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTRY_VERIFY(shown(window, "firstRunBrowsers"));
    QVERIFY2(!shown(window, "makeDefault"), "one button for the default browser, not two");

    QVERIFY(press(window, "firstRunBrowsers"));
    QObject *nav = window->findChild<QObject *>(QStringLiteral("settingsNav"));
    QCOMPARE(nav->property("currentIndex").toInt(), 1);
    QCOMPARE(c.firstRunSteps(), QStringList{QStringLiteral("browsers")});
    nav->setProperty("currentIndex", 0);

    QTRY_VERIFY(shown(window, "firstRunSkip"));
    QVERIFY(press(window, "firstRunSkip"));
    QVERIFY(!c.firstRunChecklist());
    QVERIFY(!savedConfig().contains(QStringLiteral("firstRunSteps")));
    QTRY_VERIFY(shown(window, "makeDefault"));
    Controller later;
    QVERIFY(!later.firstRunChecklist());
}

void FirstRunTest::defaultHandlerIsNamedLikeTheApp()
{
    QTemporaryDir dir;
    QFile file(dir.filePath(QStringLiteral("brave-browser.desktop")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[Desktop Action new]\nName=New window\n[Desktop Entry]\nName[de]=Mutig\nName=Brave Web Browser\n");
    file.close();
    const QStringList dirs{dir.path()};
    QCOMPARE(desktopEntryName(dirs, QStringLiteral("brave-browser.desktop")), QStringLiteral("Brave Web Browser"));
    QCOMPARE(desktopEntryName(dirs, QStringLiteral("gone.desktop")), QStringLiteral("gone"));
}

#ifdef Q_OS_LINUX
void FirstRunTest::checklistEndsWhenEveryStepIsDone()
{
    // A fake xdg-mime: "default <desktop> <mime>" records, "query default" reads.
    QTemporaryDir bin;
    const QString state = bin.filePath(QStringLiteral("state"));
    QFile script(bin.filePath(QStringLiteral("xdg-mime")));
    QVERIFY(script.open(QIODevice::WriteOnly));
    script.write(QStringLiteral("#!/bin/sh\nif [ \"$1\" = default ]; then echo \"$3 $2\" >> '%1'\n"
                                "else sed -n \"s,^$3 ,,p\" '%1' 2>/dev/null; fi\nexit 0\n").arg(state).toUtf8());
    script.close();
    QVERIFY(script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    const QByteArray path = qgetenv("PATH");
    qputenv("PATH", QByteArray(QFile::encodeName(bin.path()) + ':' + path));
    const auto restorePath = qScopeGuard([path] { qputenv("PATH", path); });

    removeConfig();
    Controller c;
    c.openSettings();
    QWindow *window = c.settingsWindow();
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTRY_VERIFY(shown(window, "firstRunAutostart"));

    QVERIFY(press(window, "firstRunAutostart"));
    QVERIFY(c.autostart());
    // The ticked step loses its button without losing the keyboard.
    QTRY_VERIFY(!shown(window, "firstRunAutostart"));
    QVERIFY(static_cast<QQuickWindow *>(window)->activeFocusItem()->isVisible());
    c.completeFirstRunStep(QStringLiteral("browsers"));
    c.completeFirstRunStep(QStringLiteral("picker"));
    QTest::qWait(200);
    QVERIFY2(!QFile::exists(state), "nothing changes the default browser until the button is pressed");
    QVERIFY(c.firstRunChecklist());

    QVERIFY(press(window, "firstRunDefault"));
    QTRY_VERIFY_WITH_TIMEOUT(c.isDefaultBrowser(), 5000);
    QTRY_VERIFY(!c.firstRunChecklist());
    c.setAutostartEnabled(false);
}
#endif

int main(int argc, char **argv)
{
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        std::fprintf(stderr, "temp dir failed\n");
        return 2;
    }
    const QString run = tmp.path() + QStringLiteral("/run");
    QDir().mkpath(run);
    QFile::setPermissions(run, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    qputenv("HOME", tmp.path().toUtf8());
    // QStandardPaths on macOS ignores HOME and resolves through Foundation,
    // which honors CFFIXED_USER_HOME; without this the seeded config lands
    // in the real ~/Library/Preferences/lane/config.json.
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
    FirstRunTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_firstrun.moc"
