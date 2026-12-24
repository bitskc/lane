// The Rules page: rows follow their rule when it moves (RulesPage.qml binds
// by row index), focus stays with the moved rule, and Add rule starts empty.

#include "app/Controller.h"
#include "core/config.h"
#include "windows_sandbox.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(LaneUiPlugin)

using namespace Lane;

namespace
{

void seedConfig()
{
    const QJsonObject target{{QStringLiteral("id"), QStringLiteral("custom:a")},
                             {QStringLiteral("name"), QStringLiteral("Alpha")},
                             {QStringLiteral("exec"), QStringLiteral("/bin/true")}};
    QJsonArray rules;
    for (const char *p : {"one.example", "two.example", "three.example"}) {
        rules.append(QJsonObject{{QStringLiteral("id"), QString::fromLatin1(p)},
                                 {QStringLiteral("pattern"), QString::fromLatin1(p)},
                                 {QStringLiteral("scope"), QStringLiteral("domain")},
                                 {QStringLiteral("targetId"), QStringLiteral("custom:a")}});
    }
    const QString path = defaultConfigPath();
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(QJsonObject{{QStringLiteral("customTargets"), QJsonArray{target}},
                                         {QStringLiteral("rules"), rules}})
                   .toJson());
}

// Repeater delegates are visual children only, so findChild() misses them.
void collect(QQuickItem *item, const QString &name, QList<QQuickItem *> &out)
{
    if (item->objectName() == name) {
        out << item;
    }
    const auto children = item->childItems();
    for (QQuickItem *child : children) {
        collect(child, name, out);
    }
}

QList<QQuickItem *> items(QWindow *window, const char *name)
{
    QList<QQuickItem *> out;
    collect(static_cast<QQuickWindow *>(window)->contentItem(), QString::fromLatin1(name), out);
    return out;
}

QQuickItem *inside(QQuickItem *row, const char *name)
{
    QList<QQuickItem *> out;
    collect(row, QString::fromLatin1(name), out);
    return out.isEmpty() ? nullptr : out.first();
}

} // namespace

class RulesPageTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void movedRulesKeepTheirRowsAndFocus();
};

void RulesPageTest::movedRulesKeepTheirRowsAndFocus()
{
    seedConfig();
    Controller c;
    c.openSettings();
    QWindow *window = c.settingsWindow();
    QVERIFY(window);
    QObject *nav = window->findChild<QObject *>(QStringLiteral("settingsNav"));
    QVERIFY(nav);
    nav->setProperty("currentIndex", 2);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));

    const auto patterns = [&c] {
        QStringList out;
        for (const Rule &r : c.ruleModel()->rules()) {
            out << r.pattern;
        }
        return out.join(QLatin1Char(' '));
    };
    // What each row on screen shows, top to bottom.
    const auto shown = [window] {
        QList<QQuickItem *> rows = items(window, "ruleRow");
        std::sort(rows.begin(), rows.end(), [](QQuickItem *a, QQuickItem *b) { return a->y() < b->y(); });
        QStringList out;
        for (QQuickItem *row : rows) {
            QQuickItem *field = inside(row, "rulePattern");
            out << field->property("text").toString();
        }
        return out.join(QLatin1Char(' '));
    };

    QTRY_COMPARE(items(window, "ruleRow").size(), 3);
    QQuickItem *first = items(window, "ruleRow").first();
    QQuickItem *down = inside(first, "ruleDown");
    down->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(down->hasActiveFocus());

    // Two presses move the same rule twice; at the bottom focus hops to Up.
    QTest::keyClick(window, Qt::Key_Space);
    QCOMPARE(patterns(), QStringLiteral("two.example one.example three.example"));
    QTRY_COMPARE(shown(), patterns());
    QVERIFY(down->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QCOMPARE(patterns(), QStringLiteral("two.example three.example one.example"));
    QTRY_COMPARE(shown(), patterns());
    QVERIFY(inside(first, "ruleUp")->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QCOMPARE(patterns(), QStringLiteral("two.example one.example three.example"));

    // An edit after the moves lands on the rule shown in that row.
    QQuickItem *field = inside(first, "rulePattern");
    field->setProperty("text", QStringLiteral("edited.example"));
    QVERIFY(QMetaObject::invokeMethod(field, "editingFinished"));
    QCOMPARE(patterns(), QStringLiteral("two.example edited.example three.example"));

    // The order is saved.
    QFile file(defaultConfigPath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonArray saved = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("rules")).toArray();
    QCOMPARE(saved.at(1).toObject().value(QStringLiteral("pattern")).toString(), QStringLiteral("edited.example"));

    // Add rule: empty, expanded, field focused.
    QQuickItem *add = items(window, "addRule").first();
    add->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Space);
    QCOMPARE(c.ruleModel()->rowCount(), 4);
    QCOMPARE(c.ruleModel()->rules().last().pattern, QString());
    QTRY_VERIFY(window->property("activeFocusItem").value<QQuickItem *>());
    QTRY_COMPARE(window->property("activeFocusItem").value<QQuickItem *>()->property("placeholderText").toString(),
                 QStringLiteral("For example github.com"));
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
    RulesPageTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_rulespage.moc"
