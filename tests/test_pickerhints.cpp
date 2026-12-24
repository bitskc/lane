// Two regressions share this file: the picker key hints that only work
// while the filter field has focus must not linger once focus moves on
// (#83: number badge, comma/period ladder labels bound to
// fieldHintsActive; the Ctrl+C label follows copyHintActive since Ctrl+C
// stays live on a non-empty filter), and Alt+P must read a real targetId
// off the live ListView delegate (#57: a delegate that omits the
// required property leaves pickPrivate an empty string and it returns
// silently). Fails if the focus gate stays on after Tab, if any
// field-scoped label stays visible, or if the delegate drops targetId.

#include "app/Controller.h"
#include "app/ThemeIconProvider.h"

#include "windows_sandbox.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QWindow>

#include <QQuickItem>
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

void seedTarget()
{
    // A discovered browser is unavailable in the sandbox, but a custom
    // target is a real row all the same: it gets a shortcut badge, and it
    // is enough for the picker to have something to hint.
    QJsonObject t;
    t[QStringLiteral("id")] = QStringLiteral("custom:test-browser");
    t[QStringLiteral("name")] = QStringLiteral("Test Browser");
    t[QStringLiteral("browserName")] = QStringLiteral("test");
    t[QStringLiteral("exec")] = QStringLiteral("/bin/true");
    t[QStringLiteral("args")] = QJsonArray::fromStringList({});
    t[QStringLiteral("icon")] = QStringLiteral("application-x-executable");
    t[QStringLiteral("kind")] = QStringLiteral("custom");

    QJsonObject root;
    root[QStringLiteral("customTargets")] = QJsonArray{t};

    const QString path = configFile();
    QVERIFY2(QDir().mkpath(QFileInfo(path).absolutePath()), "config dir");
    QFile file(path);
    QVERIFY2(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "config file");
    file.write(QJsonDocument(root).toJson());
}

} // namespace

class PickerHintsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void fieldHintsHideWithFocus();
    void altPReadsTargetIdFromDelegate();
    void everyUrlOnTheCommandLineGetsATurn();
    void secondClickStartsAFreshSelection();
    void footerButtonsWorkFromTheKeyboard();
    void iconsNeverComeOutEmpty();
#ifdef Q_OS_LINUX
    void defaultHandlerIsAskedWithoutBlocking();
#endif
};

void PickerHintsTest::fieldHintsHideWithFocus()
{
    seedTarget();

    Controller c;
    c.openUrl(QStringLiteral("https://example.com/page"), /*forcePicker=*/true);
    QWindow *window = c.pickerWindow();
    QVERIFY2(window, "the picker must actually load");
    QVERIFY(window->isVisible());
    QVERIFY2(c.pickerModel()->rowCount() > 0,
             "the seeded custom target must be a picker row");

    QObject *filter = window->findChild<QObject *>(QStringLiteral("pickerFilter"));
    QObject *copyHint = window->findChild<QObject *>(QStringLiteral("hintCopyLabel"));
    QObject *widenHint = window->findChild<QObject *>(QStringLiteral("widenHintLabel"));
    QObject *narrowHint = window->findChild<QObject *>(QStringLiteral("narrowHintLabel"));
    QVERIFY2(filter, "pickerFilter not found");
    QVERIFY2(copyHint, "hintCopyLabel not found");
    QVERIFY2(widenHint, "widenHintLabel not found");
    QVERIFY2(narrowHint, "narrowHintLabel not found");

    // Focused, empty filter: the shared gate and every footer field-hint
    // advertise a working key. (The row number badge shares the same gate;
    // ListView delegates are not reachable via QObject::findChild from the
    // window, so the gate is what the test can observe for that path.)
    QTRY_VERIFY_WITH_TIMEOUT(filter->property("activeFocus").toBool(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(window->property("fieldHintsActive").toBool(), 5000);
    QVERIFY(copyHint->property("visible").toBool());
    QVERIFY(widenHint->property("visible").toBool());
    QVERIFY(narrowHint->property("visible").toBool());

    // Typed text kills the digit/comma/period keys but Ctrl+C is handled
    // before the empty-text early return, so its hint must stay up while
    // the field is focused. The other field hints must drop with the
    // keys they advertise.
    filter->setProperty("text", QStringLiteral("ex"));
    QTRY_VERIFY_WITH_TIMEOUT(!window->property("fieldHintsActive").toBool(), 5000);
    QVERIFY2(window->property("copyHintActive").toBool(),
             "Ctrl+C still works on a non-empty filter; its hint must not hide");
    QVERIFY2(copyHint->property("visible").toBool(),
             "Ctrl+C label must stay while the key still works");
    QVERIFY2(!widenHint->property("visible").toBool(),
             "the . key is dead on a non-empty filter");
    QVERIFY2(!narrowHint->property("visible").toBool(),
             "the , key is dead on a non-empty filter");
    filter->setProperty("text", QString());

    // Tab-equivalent: focus moves to the Always checkbox. Digits, Ctrl+C
    // and comma/period are all bound to the field, so the gate and every
    // field-scoped label must drop.
    QObject *alwaysBox = window->findChild<QObject *>(QStringLiteral("alwaysBox"));
    QVERIFY2(alwaysBox, "the Always checkbox needs an objectName to take focus");
    QVERIFY(QMetaObject::invokeMethod(alwaysBox, "forceActiveFocus"));
    QTRY_VERIFY_WITH_TIMEOUT(!filter->property("activeFocus").toBool(), 5000);
    QVERIFY2(!window->property("fieldHintsActive").toBool(),
             "fieldHintsActive must clear once the filter loses focus");
    QVERIFY2(!copyHint->property("visible").toBool(),
             "the Ctrl+C label must not linger after Tab");
    QVERIFY2(!widenHint->property("visible").toBool(),
             "the . label must not linger after Tab");
    QVERIFY2(!narrowHint->property("visible").toBool(),
             "the , label must not linger after Tab");

    // Focus back on the field restores the hints: they describe live keys
    // again.
    QVERIFY(QMetaObject::invokeMethod(filter, "forceActiveFocus"));
    QTRY_VERIFY_WITH_TIMEOUT(window->property("fieldHintsActive").toBool(), 5000);
    QVERIFY(copyHint->property("visible").toBool());
    QVERIFY(widenHint->property("visible").toBool());
    QVERIFY(narrowHint->property("visible").toBool());
}

void PickerHintsTest::altPReadsTargetIdFromDelegate()
{
    // Regression for #57: Alt+P used list.currentItem.targetId, but the
    // delegate once omitted the required property, so pickPrivate got an
    // empty string and returned silently. The role and the property must
    // agree on a real id, and pickPrivate must not take the unknown-id path.
    seedTarget();

    Controller c;
    c.openUrl(QStringLiteral("https://example.com/page"), /*forcePicker=*/true);
    QWindow *window = c.pickerWindow();
    QVERIFY2(window, "the picker must actually load");
    QVERIFY2(c.pickerModel()->rowCount() > 0, "seeded row required");

    QObject *list = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (list = window->findChild<QObject *>(QStringLiteral("pickerList"))) != nullptr, 5000);

    // The seeded custom target is not necessarily row 0: on macOS
    // discovery lists real installed browsers first, and pickPrivate on
    // one of those would launch it for real. Select the seeded row so the
    // delegate id read below belongs to the harmless target.
    const QString customId = QStringLiteral("custom:test-browser");
    int customRow = -1;
    for (int i = 0; i < c.pickerModel()->rowCount(); ++i) {
        if (c.pickerModel()->targetAt(i).id == customId) {
            customRow = i;
            break;
        }
    }
    QVERIFY2(customRow >= 0, "the seeded custom target must be a picker row");
    QVERIFY(list->setProperty("currentIndex", customRow));

    // Read the id through the same expression the Alt+P Shortcut uses:
    // list.currentItem.targetId (Picker.qml). itemAtIndex alone would
    // pass even if the current row were the one dropping the property.
    QQuickItem *row = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        (QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, row), Q_ARG(int, customRow)),
         row != nullptr),
        5000);

    QQuickItem *current = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        list->property("currentIndex").toInt() == customRow
            && (current = list->property("currentItem").value<QQuickItem *>()) != nullptr,
        5000);

    // These fail before pickPrivate runs, so a wrong current row can never
    // launch a real browser.
    const QString fromDelegate = current->property("targetId").toString();
    QVERIFY2(!fromDelegate.isEmpty(),
             "delegate must expose targetId; Alt+P reads it off currentItem");
    QCOMPARE(fromDelegate, customId);
    QCOMPARE(current->property("targetId").toString(), row->property("targetId").toString());

    // Empty id must still surface the fail-closed notice (the silent path).
    c.pickPrivate(QString());
    QCOMPARE(c.property("pickerNotice").toString(), QStringLiteral("No private mode available"));
    c.clearPickerNotice();

    // A real id must not take that unknown-id branch. A custom /bin/true
    // target has no private counterpart, so the named notice is the proof
    // pickPrivate resolved the target.
    c.pickPrivate(fromDelegate);
    QVERIFY2(c.property("pickerNotice").toString().startsWith(QStringLiteral("No private mode for ")),
             qPrintable(c.property("pickerNotice").toString()));
    c.clearPickerNotice();

    // Alt+N on a row that cannot: the notice, and the picker stays.
    QTest::keyClick(c.pickerWindow(), Qt::Key_N, Qt::AltModifier);
    QTRY_VERIFY(c.property("pickerNotice").toString().startsWith(QStringLiteral("No new window option for ")));
    QVERIFY(c.pickerWindow()->isVisible());
}

void PickerHintsTest::everyUrlOnTheCommandLineGetsATurn()
{
    // #137: only the last URL used to open, with no warning.
    seedTarget();

    Controller c;
    c.handleArgs({QStringLiteral("lane"), QStringLiteral("https://a.example/"),
                  QStringLiteral("https://b.example/"), QStringLiteral("https://c.example/")});
    for (const QString &host : {QStringLiteral("a.example"), QStringLiteral("b.example"), QStringLiteral("c.example")}) {
        QTRY_COMPARE_WITH_TIMEOUT(c.property("currentHost").toString(), host, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(c.pickerWindow() && c.pickerWindow()->isVisible(), 5000);
        QCOMPARE(c.pickerWasWaiting(), host != QLatin1String("a.example"));
        // The next one must wait while this picker is up.
        QTest::qWait(50);
        QCOMPARE(c.property("currentHost").toString(), host);
        c.cancelPicker();
    }
    QTest::qWait(50);
    QVERIFY(!c.pickerWindow()->isVisible());
}

void PickerHintsTest::secondClickStartsAFreshSelection()
{
    // #66: a link that arrives while the picker is up kept the old filter
    // and the old highlighted row.
    seedTarget();

    Controller c;
    c.openUrl(QStringLiteral("https://a.example/"), /*forcePicker=*/true);
    QObject *filter = c.pickerWindow()->findChild<QObject *>(QStringLiteral("pickerFilter"));
    QObject *list = c.pickerWindow()->findChild<QObject *>(QStringLiteral("pickerList"));
    QVERIFY(filter && list);
    QVERIFY(filter->setProperty("text", QStringLiteral("no such browser")));
    QCOMPARE(list->property("count").toInt(), 0);

    c.openUrl(QStringLiteral("https://b.example/"), /*forcePicker=*/true);
    QCOMPARE(filter->property("text").toString(), QString());
    QVERIFY(list->property("count").toInt() > 0);
    QCOMPARE(list->property("currentIndex").toInt(), qMax(0, c.pickerModel()->property("suggestedIndex").toInt()));
}

void PickerHintsTest::footerButtonsWorkFromTheKeyboard()
{
    // #140: Copy and Email could only be clicked.
    seedTarget();

    Controller c;
    c.openUrl(QStringLiteral("https://a.example/"), /*forcePicker=*/true);
    QWindow *window = c.pickerWindow();
    QTRY_VERIFY_WITH_TIMEOUT(window->isActive(), 5000);
    auto *copy = window->findChild<QQuickItem *>(QStringLiteral("copyHint"));
    auto *email = window->findChild<QQuickItem *>(QStringLiteral("emailHint"));
    QVERIFY(copy && email);
    QVERIFY(copy->width() > 0 && copy->height() > 0);
    QCOMPARE(copy->property("focusPolicy").toInt() & Qt::TabFocus, int(Qt::TabFocus));
    QCOMPARE(email->property("focusPolicy").toInt() & Qt::TabFocus, int(Qt::TabFocus));
    copy->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 5000); // copying closes the picker
}

void PickerHintsTest::iconsNeverComeOutEmpty()
{
    // #79: without an icon theme, rows had blank gaps.
    ThemeIconProvider provider;
    for (const char *id : {"edit-copy?ffffff", "mail-sent", "no-such-icon?123456"}) {
        QSize size;
        const QImage image = provider.requestPixmap(QString::fromLatin1(id), &size, QSize(64, 64)).toImage();
        QVERIFY2(!image.isNull(), id);
        bool drawn = false;
        for (int y = 0; y < image.height() && !drawn; ++y) {
            for (int x = 0; x < image.width() && !drawn; ++x) {
                drawn = image.pixelColor(x, y).alpha() > 0;
            }
        }
        QVERIFY2(drawn, id);
    }
    QVERIFY(QFile::exists(QStringLiteral(":/icons/app.lane.Lane.svg"))); // tray fallback
}

#ifdef Q_OS_LINUX
void PickerHintsTest::defaultHandlerIsAskedWithoutBlocking()
{
    // #132: xdg-mime used to run on the GUI thread, up to 1.5 s per query.
    seedTarget();
    QTemporaryDir bin;
    QVERIFY(bin.isValid());
    const QString state = bin.filePath(QStringLiteral("state"));
    QFile script(bin.filePath(QStringLiteral("xdg-mime")));
    QVERIFY(script.open(QIODevice::WriteOnly));
    // "default <desktop> <mime>" records the handler, "query default <mime>" reads it.
    script.write(QStringLiteral("#!/bin/sh\nif [ \"$1\" = default ]; then echo \"$3 $2\" >> '%1'\n"
                                "else sed -n \"s,^$3 ,,p\" '%1' 2>/dev/null; fi\nexit 0\n").arg(state).toUtf8());
    script.close();
    QVERIFY(script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    const QByteArray path = qgetenv("PATH");
    qputenv("PATH", QByteArray(QFile::encodeName(bin.path()) + ':' + path));
    const auto restorePath = qScopeGuard([path] { qputenv("PATH", path); });

    {
        Controller c;
        QTest::qWait(200);
        QVERIFY(!c.isDefaultBrowser());
        c.makeDefaultBrowser();
        QVERIFY(!c.isDefaultBrowser()); // returned before xdg-mime answered
        QTRY_VERIFY_WITH_TIMEOUT(c.isDefaultBrowser(), 5000);
    }
    QFile written(state);
    QVERIFY(written.open(QIODevice::ReadOnly));
    QCOMPARE(written.readAll(), QByteArray("x-scheme-handler/http app.lane.Lane.desktop\n"
                                           "x-scheme-handler/https app.lane.Lane.desktop\n"));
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
    PickerHintsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_pickerhints.moc"
