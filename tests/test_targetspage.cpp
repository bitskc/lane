// Browsers & apps: a real Controller and Settings window over two faked
// installed browsers (a Firefox with a container, and a Chromium).

#include "app/Controller.h"
#include "core/config.h"

#include <QAccessible>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(LaneUiPlugin)

using namespace Lane;

namespace
{

const QString kFirefox = QStringLiteral("browser:firefox:abc.Work");
const QString kContainer = kFirefox + QStringLiteral(":container:1");
const QString kChromium = QStringLiteral("browser:chromium:Default");

void writeFile(const QString &path, const QByteArray &content)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(f.write(content), content.size());
}

QQuickItem *findItem(QQuickItem *item, const QString &name)
{
    if (item->objectName() == name) {
        return item;
    }
    for (QQuickItem *child : item->childItems()) {
        if (QQuickItem *found = findItem(child, name)) {
            return found;
        }
    }
    return nullptr;
}

QStringList ids(const QVariantList &rows)
{
    QStringList out;
    for (const QVariant &row : rows) {
        out << row.toMap().value(QStringLiteral("targetId")).toString();
    }
    return out;
}

// Firefox's containers.json with these userContextId and name pairs.
void writeContainers(const QList<std::pair<int, QString>> &containers)
{
    QStringList identities;
    for (const auto &[id, name] : containers) {
        identities << QStringLiteral(R"({"userContextId":%1,"public":true,"name":"%2","color":"blue"})").arg(id).arg(name);
    }
    writeFile(QDir::homePath() + QStringLiteral("/cfg/mozilla/firefox/abc.Work/containers.json"),
              QByteArray(R"({"identities":[)") + identities.join(QLatin1Char(',')).toUtf8() + "]}");
}

// What the faked Firefox was started with.
QString launched()
{
    QFile f(QDir::homePath() + QStringLiteral("/launched"));
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

Config savedConfig()
{
    return loadConfig(defaultConfigPath());
}

// Settings on Browsers & apps, with every item laid out.
QQuickWindow *showTargetsPage(Controller &c)
{
    c.openSettings();
    auto *window = qobject_cast<QQuickWindow *>(c.settingsWindow());
    auto *nav = window ? window->findChild<QObject *>(QStringLiteral("settingsNav")) : nullptr;
    if (!nav) {
        return nullptr;
    }
    window->resize(920, 900);
    nav->setProperty("currentIndex", 1);
    return window;
}

QQuickItem *item(QQuickWindow *window, const QString &name)
{
    // The footer and the page are both under the window's content item.
    return findItem(window->contentItem(), name);
}

QPoint centre(QQuickItem *i)
{
    return i->mapToScene(QPointF(i->width() / 2, i->height() / 2)).toPoint();
}

void click(QQuickWindow *window, const QString &name, Qt::KeyboardModifiers modifiers = {})
{
    QQuickItem *i = nullptr;
    QTRY_VERIFY2((i = item(window, name)) && i->isVisible() && i->isEnabled() && i->height() > 0, qPrintable(name));
    QTest::qWait(30); // let the layout settle before aiming at it
    QTest::mouseClick(window, Qt::LeftButton, modifiers, centre(i));
}

} // namespace

class TargetsPageTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void init()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop")));
        QFile::remove(defaultConfigPath());
        QFile::remove(QDir::homePath() + QStringLiteral("/launched"));
        writeContainers({{1, QStringLiteral("Dev")}, {2, QStringLiteral("Dev")}});
    }

    void installedBrowserAppearsAfterThePickerCloses()
    {
        const QString entry = QDir::homePath() + QStringLiteral("/data/applications/brave-browser.desktop");
        const QString kBrave = QStringLiteral("browser:brave-browser");
        const auto listed = [](const Controller &c, const QString &prefix) {
            return !c.targetIds().filter(prefix).isEmpty();
        };
        Controller c;
        c.openUrl(QStringLiteral("https://example.com/"), /*forcePicker=*/true);
        QVERIFY(c.pickerWindow() && c.pickerWindow()->isVisible());
        writeFile(entry, "[Desktop Entry]\nType=Application\nName=Brave\nExec=brave-browser %u\n"
                         "Categories=Network;WebBrowser;\nMimeType=x-scheme-handler/http;x-scheme-handler/https;\n");
        QTest::qWait(5000); // past the watcher's quiet time
        QVERIFY(!listed(c, kBrave));
        c.cancelPicker();
        QTRY_VERIFY(listed(c, kBrave));

        QVERIFY(QFile::remove(entry));
        QTRY_VERIFY_WITH_TIMEOUT(!listed(c, kBrave), 10000);
    }

    // The fixture has two containers named Dev; only one of them can be opened.
    void duplicateContainerNameIsExplained()
    {
        Controller c;
        QQuickWindow *window = showTargetsPage(c);
        QVERIFY(window);
        QQuickItem *notice = nullptr;
        QTRY_VERIFY((notice = findItem(window->contentItem(), QStringLiteral("containerNotice"))));
        const QString text = notice->property("text").toString();
        QVERIFY2(text.contains(QLatin1String("has 2 containers named Dev.")), qPrintable(text));
        QVERIFY(text.endsWith(QLatin1String("Rename one there to get both.")));
        QAccessibleInterface *reader = QAccessible::queryAccessibleInterface(notice);
        QVERIFY(reader);
        QCOMPARE(reader->text(QAccessible::Name), text);
    }

    void containersEditedInTheBrowserShowAtTheNextClick()
    {
        Controller c;
        c.renameTarget(kContainer, QStringLiteral("Mine"));
        c.moveTarget(kContainer, 0);
        c.hideTarget(kContainer, true);
        const QString second = kFirefox + QStringLiteral(":container:2");
        const QString third = kFirefox + QStringLiteral(":container:3");

        writeContainers({{1, QStringLiteral("Office")}, {2, QStringLiteral("Dev")}, {3, QStringLiteral("Extra")}});
        c.openUrl(QStringLiteral("https://example.com/"), /*forcePicker=*/true);
        QVERIFY(c.targetIds().contains(second));
        QVERIFY(c.targetIds().contains(third));
        // Renamed in the browser, it keeps its id and so what was chosen for it.
        QVERIFY(!c.targetIds().contains(kContainer));
        const QVariantMap first = c.targetModel()->orderableTargets().constFirst().toMap();
        QCOMPARE(first.value(QStringLiteral("targetId")).toString(), kContainer);
        QCOMPARE(first.value(QStringLiteral("name")).toString(), QStringLiteral("Mine"));
        QVERIFY(first.value(QStringLiteral("discoveredName")).toString().endsWith(QLatin1String("Office")));
        c.cancelPicker();
    }

    void containerRenamedUnderThePickerOpensByItsNewName()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://example.com/"), /*forcePicker=*/true);
        writeContainers({{1, QStringLiteral("Office")}});
        c.pickId(kContainer);
        QTRY_VERIFY(launched().contains(QLatin1String("ext+container:name=Office&")));
        QVERIFY(!launched().contains(QLatin1String("name=Dev")));
    }

    void deletedContainerIsNotOpened()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://example.com/"), /*forcePicker=*/true);
        writeContainers({{3, QStringLiteral("Other")}});
        c.pickId(kContainer);
        QTRY_VERIFY(c.pickerNotice().startsWith(QLatin1String("Could not open in ")));
        QVERIFY(c.pickerWindow() && c.pickerWindow()->isVisible());
        QVERIFY(!c.targetIds().contains(kContainer));
        QVERIFY(launched().isEmpty()); // opening it by name would have created it
        c.cancelPicker();
    }

    void unreadableContainersFileKeepsTheLastList()
    {
        Controller c;
        const QString path = QDir::homePath() + QStringLiteral("/cfg/mozilla/firefox/abc.Work/containers.json");
        // Not a raw string: moc loses its place in one with quotes inside a class.
        writeFile(path, "{\"identities\":[{\"userCont");
        c.rediscover();
        QVERIFY(c.targetIds().contains(kContainer));
        QVERIFY(QFile::remove(path));
        QTest::qWait(2100); // past the rate limit, so this one runs at once
        c.rediscover();
        QVERIFY(c.targetIds().contains(kContainer));
    }

    void excludedBrowserDisappearsAndRestores()
    {
        Controller c;
        TargetModel *model = c.targetModel();
        QVERIFY(c.targetIds().contains(kContainer));
        QCOMPARE(model->browsers().size(), 2);

        // A per-row choice made before the browser is turned off.
        c.hideTarget(kContainer, true);
        c.setDefaultTargetId(kFirefox);
        QVERIFY(c.fallbackNotice().isEmpty());

        c.hideBrowser(QStringLiteral("firefox"), true);
        for (const QString &id : c.targetIds() + ids(model->orderableTargets()) + ids(model->incognitoTargets())) {
            QVERIFY2(!id.startsWith(QLatin1String("browser:firefox:")), qPrintable(id));
        }
        QCOMPARE(model->browsers().size(), 2); // still listed, so it can come back
        QVERIFY(c.fallbackNotice().contains(QLatin1String("instead")));
        QCOMPARE(savedConfig().hiddenBrowsers, QStringList{QStringLiteral("firefox")});
        QCOMPARE(savedConfig().hiddenTargetIds, QStringList{kContainer});

        c.hideBrowser(QStringLiteral("firefox"), false);
        QVERIFY(c.targetIds().contains(kFirefox));
        QVERIFY(!c.targetIds().contains(kContainer));
        QVERIFY(c.fallbackNotice().isEmpty());
        QVERIFY(savedConfig().hiddenBrowsers.isEmpty());
    }

    // The second "Dev" container is merged into the first; its id is still
    // saved in some configs. Changing the kept row leaves no trace of it.
    void changesReplaceFormerIds()
    {
        const QString former = kFirefox + QStringLiteral(":container:2");
        Config saved;
        saved.hiddenTargetIds = {kContainer, former};
        saved.targetAliases.insert(former, QStringLiteral("Old name"));
        saved.defaultTargetId = former;
        QVERIFY(saveConfig(defaultConfigPath(), saved));

        Controller c;
        QCOMPARE(c.defaultTargetId(), kContainer);
        c.hideTarget(kContainer, false);
        QVERIFY(savedConfig().hiddenTargetIds.isEmpty());
        QVERIFY(c.targetIds().contains(kContainer));
        c.renameTarget(kContainer, QString());
        QVERIFY(savedConfig().targetAliases.isEmpty());
        QVERIFY(!c.targetNames().contains(QStringLiteral("Old name")));
    }

    void browserSwitchTurnsTheBrowserOff()
    {
        Controller c;
        c.openSettings();
        auto *window = qobject_cast<QQuickWindow *>(c.settingsWindow());
        QVERIFY(window);
        auto *nav = window->findChild<QObject *>(QStringLiteral("settingsNav"));
        QVERIFY(nav);
        nav->setProperty("currentIndex", 1);
        QQuickItem *toggle = nullptr;
        QTRY_VERIFY((toggle = findItem(window->contentItem(), QStringLiteral("browser-firefox"))));
        QVERIFY(toggle->property("checked").toBool());
        toggle->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(savedConfig().hiddenBrowsers, QStringList{QStringLiteral("firefox")});
        // A screen reader's own "toggle" and "press" must reach the setting, not only the drawing.
        QAccessibleInterface *reader = QAccessible::queryAccessibleInterface(toggle);
        QVERIFY(reader && reader->actionInterface());
        reader->actionInterface()->doAction(QAccessibleActionInterface::toggleAction());
        QTRY_VERIFY(savedConfig().hiddenBrowsers.isEmpty());
        QTRY_VERIFY((toggle = findItem(window->contentItem(), QStringLiteral("browser-firefox"))));
        QTRY_VERIFY((reader = QAccessible::queryAccessibleInterface(toggle)));
        reader->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QTRY_COMPARE(savedConfig().hiddenBrowsers, QStringList{QStringLiteral("firefox")});
    }

    void longNameIsElidedAndStillRenames()
    {
        Controller c;
        const QString longName = QStringLiteral("A very long destination name ").repeated(5).trimmed();
        c.addCustomTarget(longName, QStringLiteral("/bin/true $url"));
        const QString id = ids(c.targetModel()->orderableTargets()).last();

        QQuickWindow *window = showTargetsPage(c);
        QVERIFY(window);
        QQuickItem *field = nullptr;
        QTRY_VERIFY((field = item(window, QString(QStringLiteral("name-") + id))));
        QQuickItem *label = findItem(field, QStringLiteral("nameLabel"));
        QVERIFY(label);
        QTRY_VERIFY(label->property("truncated").toBool());

        field->forceActiveFocus(Qt::TabFocusReason);
        QVERIFY(!label->isVisible());
        field->setProperty("text", QStringLiteral("Short"));
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(c.displayNameFor(id), QStringLiteral("Short"));
    }

    void searchTakesWordsFromTheNameAndKind()
    {
        Controller c;
        c.addCustomTarget(QStringLiteral("Zen Personal Banking"), QStringLiteral("/bin/true $url"));
        c.addCustomTarget(QStringLiteral("Zen Shopping"), QStringLiteral("/bin/true $url"));
        const QStringList all = ids(c.targetModel()->orderableTargets());
        const QString bank = QString(QStringLiteral("handle-") + all.at(all.size() - 2));
        const QString shop = QString(QStringLiteral("handle-") + all.at(all.size() - 1));

        QQuickWindow *window = showTargetsPage(c);
        QVERIFY(window);
        QTRY_VERIFY(item(window, bank) && item(window, shop));
        QObject *page = item(window, QStringLiteral("targetsPage"));
        QVERIFY(page);
        for (const char *typed : {"zen bank", "bank custom"}) {
            page->setProperty("searchText", QString::fromLatin1(typed));
            QTRY_VERIFY2(item(window, bank)->isVisible(), typed);
            QTRY_VERIFY2(!item(window, shop)->isVisible(), typed);
        }
        page->setProperty("searchText", QStringLiteral("   "));
        QTRY_VERIFY(item(window, shop)->isVisible());
    }

    void selectModeActsOnTheWholeSelection()
    {
        Controller c;
        c.addCustomTarget(QStringLiteral("One"), QStringLiteral("/bin/true $url"));
        c.addCustomTarget(QStringLiteral("Two"), QStringLiteral("/bin/true $url"));
        const QStringList start = ids(c.targetModel()->orderableTargets());
        QCOMPARE(start.size(), 5);
        QCOMPARE(c.targetCount(), 5); // Overview counts what this list shows
        const auto order = [&c] { return ids(c.targetModel()->orderableTargets()); };
        const auto row = [&start](int i) { return QString(QStringLiteral("select-") + start.at(i)); };
        const QStringList lastTwo = start.mid(3);
        const QStringList others = start.mid(0, 3);

        QQuickWindow *window = showTargetsPage(c);
        QVERIFY(window);
        click(window, QStringLiteral("selectButton"));
        click(window, row(3));
        click(window, row(4), Qt::ShiftModifier);
        QQuickItem *count = item(window, QStringLiteral("selectedCount"));
        QVERIFY(count);
        QTRY_COMPARE(count->property("text").toString(), QStringLiteral("2 selected"));

        click(window, QStringLiteral("moveTop"));
        QTRY_COMPARE(order(), lastTwo + others);
        QTest::qWait(300); // the resync, which the selection has to survive
        QCOMPARE(count->property("text").toString(), QStringLiteral("2 selected"));
        click(window, QStringLiteral("moveDown"));
        QTRY_COMPARE(order(), (QStringList{start.at(0)} + lastTwo + start.mid(1, 2)));
        click(window, QStringLiteral("moveBottom"));
        QTRY_COMPARE(order(), others + lastTwo);

        // Keyboard handle: the block moves one step, not the focused row.
        QTest::qWait(300);
        QQuickItem *handle = item(window, QString(QStringLiteral("handle-") + start.at(4)));
        QVERIFY(handle);
        handle->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE(order(), (start.mid(0, 2) + lastTwo + start.mid(2, 1)));

        // Dragging one selected row onto the first row takes both.
        QTest::qWait(300);
        handle = item(window, QString(QStringLiteral("handle-") + start.at(4)));
        QQuickItem *first = item(window, QString(QStringLiteral("handle-") + start.at(0)));
        QVERIFY(handle && first);
        const QPoint from = centre(handle);
        const QPoint to = centre(first);
        QTest::mousePress(window, Qt::LeftButton, {}, from);
        QTest::mouseMove(window, (from + to) / 2);
        QTest::mouseMove(window, to);
        QTest::mouseRelease(window, Qt::LeftButton, {}, to);
        QTRY_COMPARE(order(), lastTwo + others);

        click(window, QStringLiteral("hideSelected"));
        QTRY_COMPARE(savedConfig().hiddenTargetIds.size(), 2);
        QVERIFY(savedConfig().hiddenTargetIds.contains(start.at(3)));
        QVERIFY(savedConfig().hiddenTargetIds.contains(start.at(4)));
        click(window, QStringLiteral("showSelected"));
        QTRY_VERIFY(savedConfig().hiddenTargetIds.isEmpty());

        // Rows that vanish leave the selection.
        c.removeCustomTarget(start.at(4));
        QTRY_COMPARE(count->property("text").toString(), QStringLiteral("1 selected"));

        click(window, QStringLiteral("selectAll"));
        QTRY_COMPARE(count->property("text").toString(), QStringLiteral("4 selected"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!item(window, row(0))->isVisible());
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        std::fprintf(stderr, "temp dir failed\n");
        return 2;
    }
    const QString root = tmp.path();
    const QString run = root + QStringLiteral("/run");
    QDir().mkpath(run);
    QFile::setPermissions(run, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    qputenv("HOME", root.toUtf8());
    qputenv("CFFIXED_USER_HOME", root.toUtf8());
    qputenv("XDG_CONFIG_HOME", (root + QStringLiteral("/cfg")).toUtf8());
    qputenv("XDG_DATA_HOME", (root + QStringLiteral("/data")).toUtf8());
    qputenv("XDG_DATA_DIRS", (root + QStringLiteral("/share")).toUtf8());
    qputenv("XDG_RUNTIME_DIR", run.toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    qputenv("QT_QUICK_CONTROLS_STYLE", "Fusion");

    const auto desktop = [&root](const QByteArray &id, const QByteArray &name) {
        writeFile(root + QStringLiteral("/data/applications/") + QString::fromLatin1(id) + QStringLiteral(".desktop"),
                  "[Desktop Entry]\nType=Application\nName=" + name + "\nExec=" + id
                      + " %u\nCategories=Network;WebBrowser;\nMimeType=x-scheme-handler/http;x-scheme-handler/https;\n");
    };
    desktop("firefox", "Firefox");
    // A Firefox that only records what it was asked to open.
    const QString bin = root + QStringLiteral("/bin");
    writeFile(bin + QStringLiteral("/firefox"), "#!/bin/sh\nprintf '%s\\n' \"$@\" >> \"$HOME/launched\"\n");
    QFile::setPermissions(bin + QStringLiteral("/firefox"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    qputenv("PATH", QByteArray(bin.toUtf8() + ':' + qgetenv("PATH")));
    desktop("chromium", "Chromium");
    const QString gecko = root + QStringLiteral("/cfg/mozilla/firefox/");
    writeFile(gecko + QStringLiteral("profiles.ini"), "[Profile0]\nName=Work\nIsRelative=1\nPath=abc.Work\n");
    writeFile(gecko + QStringLiteral("abc.Work/prefs.js"), "\n");
    writeFile(gecko + QStringLiteral("abc.Work/containers.json"),
              R"({"identities":[{"userContextId":1,"public":true,"name":"Dev","color":"blue"},)"
              R"({"userContextId":2,"public":true,"name":"Dev","color":"blue"}]})");

    QApplication app(argc, argv);
    TargetsPageTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_targetspage.moc"
