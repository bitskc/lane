// Browsers & apps: a real Controller and Settings window over two faked
// installed browsers (a Firefox with a container, and a Chromium).

#include "app/Controller.h"
#include "core/config.h"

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

Config savedConfig()
{
    return loadConfig(defaultConfigPath());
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
    desktop("chromium", "Chromium");
    const QString gecko = root + QStringLiteral("/cfg/mozilla/firefox/");
    writeFile(gecko + QStringLiteral("profiles.ini"), "[Profile0]\nName=Work\nIsRelative=1\nPath=abc.Work\n");
    writeFile(gecko + QStringLiteral("abc.Work/prefs.js"), "\n");
    writeFile(gecko + QStringLiteral("abc.Work/containers.json"),
              R"({"identities":[{"userContextId":1,"public":true,"name":"Dev","color":"blue"}]})");

    QApplication app(argc, argv);
    TargetsPageTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_targetspage.moc"
