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
#include <QRegularExpression>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QWindow>

#include <QAccessible>
#include <QQuickItem>
#include <QQuickWindow>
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

void seedTarget(int count = 1)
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
    QJsonArray targets{t};
    for (int i = 1; i < count; ++i) {
        t[QStringLiteral("id")] = QStringLiteral("custom:test-browser-%1").arg(i);
        t[QStringLiteral("name")] = QStringLiteral("Test Browser %1").arg(i);
        targets.append(t);
    }
    root[QStringLiteral("customTargets")] = targets;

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
    void questionMarkListsEveryAction();
    void altPReadsTargetIdFromDelegate();
    void everyUrlOnTheCommandLineGetsATurn();
    void secondClickStartsAFreshSelection();
    void footerButtonsWorkFromTheKeyboard();
    void iconsNeverComeOutEmpty();
    void restingPointerKeepsTheSuggestion();
    void selectionIsAnnounced();
    void numberPadDigitsActLikeTopRow();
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
    QObject *keysHint = window->findChild<QObject *>(QStringLiteral("keysHintLabel"));
    QVERIFY2(filter, "pickerFilter not found");
    QVERIFY2(keysHint, "keysHintLabel not found");
    const auto hint = [keysHint] { return keysHint->property("text").toString(); };

    // Focused, empty filter: the shared gate and the footer hint
    // advertise a working key. (The row number badge shares the same gate;
    // ListView delegates are not reachable via QObject::findChild from the
    // window, so the gate is what the test can observe for that path.)
    QTRY_VERIFY_WITH_TIMEOUT(filter->property("activeFocus").toBool(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(window->property("fieldHintsActive").toBool(), 5000);
    QCOMPARE(hint(), QStringLiteral("? more"));

    // Typed text kills the digit/comma/period keys but Ctrl+C is handled
    // before the empty-text early return, so its hint must stay up while
    // the field is focused. The other field hints must drop with the
    // keys they advertise.
    filter->setProperty("text", QStringLiteral("ex"));
    QTRY_VERIFY_WITH_TIMEOUT(!window->property("fieldHintsActive").toBool(), 5000);
    QVERIFY2(window->property("copyHintActive").toBool(),
             "Ctrl+C still works on a non-empty filter; its hint must not hide");
    QCOMPARE(hint(), QStringLiteral("more")); // "?" is text now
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
    QCOMPARE(hint(), QStringLiteral("more"));

    // Focus back on the field restores the hints: they describe live keys
    // again.
    QVERIFY(QMetaObject::invokeMethod(filter, "forceActiveFocus"));
    QTRY_VERIFY_WITH_TIMEOUT(window->property("fieldHintsActive").toBool(), 5000);
    QCOMPARE(hint(), QStringLiteral("? more"));
}

void PickerHintsTest::questionMarkListsEveryAction()
{
    seedTarget();

    Controller c;
    c.openUrl(QStringLiteral("https://a.example/"), /*forcePicker=*/true);
    auto *window = qobject_cast<QQuickWindow *>(c.pickerWindow());
    QVERIFY(window);
    QTRY_VERIFY_WITH_TIMEOUT(window->isActive(), 5000);
    auto *filter = window->findChild<QQuickItem *>(QStringLiteral("pickerFilter"));
    auto *keys = window->findChild<QQuickItem *>(QStringLiteral("pickerKeys"));
    auto *list = window->findChild<QQuickItem *>(QStringLiteral("pickerList"));
    QVERIFY(filter && keys && list);
    QTRY_VERIFY_WITH_TIMEOUT(filter->hasActiveFocus(), 5000);
    QVERIFY(!keys->isVisible());

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    // Focus stays on the filter, so a screen reader is told the list opened.
    static QString announced;
    announced.clear();
    const auto previous = QAccessible::installUpdateHandler([](QAccessibleEvent *event) {
        if (event->type() == QAccessible::Announcement)
            announced = static_cast<QAccessibleAnnouncementEvent *>(event)->message();
    });
    const auto restore = qScopeGuard([previous] { QAccessible::installUpdateHandler(previous); });
#endif
    QTest::keyClick(window, Qt::Key_Question, Qt::ShiftModifier);
    QTRY_VERIFY(keys->isVisible());
    QVERIFY(!list->isVisible());
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QVERIFY2(announced.startsWith(QStringLiteral("Actions and shortcuts shown")), qPrintable(announced));
#endif
    // One destination: the note must not promise eight.
    auto *note = window->findChild<QObject *>(QStringLiteral("keysNote"));
    QVERIFY(note);
    QCOMPARE(c.pickerModel()->rowCount() == 1,
             note->property("text").toString() == QStringLiteral("Type to filter. 1 or Enter opens the row."));
    QCOMPARE(filter->property("text").toString(), QString());

    // A row that is not on screen is never opened, by number or by Enter.
    QTest::keyClick(window, Qt::Key_1);
    QTRY_VERIFY(!keys->isVisible());
    QVERIFY(window->isVisible());
    QTest::keyClick(window, Qt::Key_Question, Qt::ShiftModifier);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!keys->isVisible());
    QVERIFY(window->isVisible());

    // On a short screen the extra lines give the key list room.
    c.openUrl(QStringLiteral("https://a.example/"), /*forcePicker=*/true, QStringLiteral("chat"));
    c.setProperty("alwaysForApp", true);
    auto *appBox = window->findChild<QQuickItem *>(QStringLiteral("appBox"));
    QVERIFY(appBox);
    QTRY_VERIFY(appBox->isVisible());
    const int height = window->height();
    window->resize(window->width(), 300);
    QTest::keyClick(window, Qt::Key_Question, Qt::ShiftModifier);
    QTRY_VERIFY(keys->isVisible());
    QTRY_VERIFY(!appBox->isVisible());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(appBox->isVisible());
    c.setProperty("alwaysForApp", false);
    window->resize(window->width(), height);

    // Escape goes back to the destinations, not out of the picker.
    QTest::keyClick(window, Qt::Key_Question, Qt::ShiftModifier);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!keys->isVisible());
    QVERIFY(window->isVisible());

    // A screen reader's press on the checkbox reaches the setting.
    auto *box = window->findChild<QQuickItem *>(QStringLiteral("alwaysBox"));
    QAccessibleInterface *reader = QAccessible::queryAccessibleInterface(box);
    QVERIFY(reader && reader->actionInterface());
    for (const QString &action : {QAccessibleActionInterface::toggleAction(), QAccessibleActionInterface::pressAction()}) {
        const bool before = c.property("alwaysForHost").toBool();
        reader->actionInterface()->doAction(action);
        QCOMPARE(c.property("alwaysForHost").toBool(), !before);
        QCOMPARE(reader->state().checked != 0, !before);
    }

    // Private window has no other control, so its row in the list must work.
    // It acts on the current row, which must be the seeded one: on macOS the
    // real installed browsers come first and would be launched.
    int customRow = -1;
    for (int i = 0; i < c.pickerModel()->rowCount(); ++i) {
        if (c.pickerModel()->targetAt(i).id == QLatin1String("custom:test-browser")) {
            customRow = i;
        }
    }
    QVERIFY(customRow >= 0);
    QVERIFY(list->setProperty("currentIndex", customRow));
    auto *button = window->findChild<QQuickItem *>(QStringLiteral("keysButton"));
    QVERIFY(button);
    QTest::mouseClick(window, Qt::LeftButton, {}, button->mapToScene({button->width() / 2, button->height() / 2}).toPoint());
    QTRY_VERIFY(keys->isVisible());
    auto *row = window->findChild<QQuickItem *>(QStringLiteral("keyPrivate"));
    QVERIFY(row);
    QTRY_VERIFY(row->height() > 0);
    QTest::qWait(50);
    QTest::mouseClick(window, Qt::LeftButton, {}, row->mapToScene({row->width() / 2, row->height() / 2}).toPoint());
    // The seeded custom app has no private mode, so the picker says so.
    QTRY_VERIFY(c.property("pickerNotice").toString().startsWith(QStringLiteral("No private mode for ")));
    QVERIFY(!keys->isVisible());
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

void PickerHintsTest::restingPointerKeepsTheSuggestion()
{
    // A picker that opened under the pointer used to move the selection to
    // whatever row was there, so Enter opened the wrong browser.
    seedTarget(3);

    Controller c;
    c.openUrl(QStringLiteral("https://a.example/"), /*forcePicker=*/true);
    auto *window = qobject_cast<QQuickWindow *>(c.pickerWindow());
    QVERIFY(window);
    QTRY_VERIFY_WITH_TIMEOUT(window->isActive(), 5000);
    auto *list = window->findChild<QQuickItem *>(QStringLiteral("pickerList"));
    QVERIFY(list);
    QVERIFY(list->property("count").toInt() > 1);
    const int suggested = list->property("currentIndex").toInt();
    const int other = suggested == 0 ? 1 : 0;
    QQuickItem *row = nullptr;
    QTRY_VERIFY((QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, row), Q_ARG(int, other)),
                 row && row->height() > 0));
    QTest::qWait(200); // the card finishes scaling in
    const QPoint rest = row->mapToScene({row->width() / 2, row->height() / 2}).toPoint();

    // The first position seen is where the pointer already was, however often
    // the window system repeats it.
    QTest::mouseMove(window, rest);
    QTest::mouseMove(window, rest);
    QCOMPARE(list->property("currentIndex").toInt(), suggested);

    QTest::mouseMove(window, rest + QPoint(8, 0));
    QTRY_COMPARE(list->property("currentIndex").toInt(), other);

    // A second link starts over: the pointer is resting again.
    c.openUrl(QStringLiteral("https://b.example/"), /*forcePicker=*/true);
    QTest::mouseMove(window, rest + QPoint(8, 0));
    QCOMPARE(list->property("currentIndex").toInt(), suggested);

    // Slow movement, one pixel an event, still adds up.
    for (int x = 9; x <= 12; ++x)
        QTest::mouseMove(window, rest + QPoint(x, 0));
    QTRY_COMPARE(list->property("currentIndex").toInt(), other);
}

void PickerHintsTest::selectionIsAnnounced()
{
#if QT_VERSION < QT_VERSION_CHECK(6, 8, 0)
    QSKIP("Accessible.announce needs Qt 6.8");
#else
    seedTarget(3);

    Controller c;
    c.openUrl(QStringLiteral("https://a.example/"), /*forcePicker=*/true);
    auto *window = qobject_cast<QQuickWindow *>(c.pickerWindow());
    QVERIFY(window);
    QTRY_VERIFY_WITH_TIMEOUT(window->isActive(), 5000);
    auto *filter = window->findChild<QQuickItem *>(QStringLiteral("pickerFilter"));
    auto *list = window->findChild<QQuickItem *>(QStringLiteral("pickerList"));
    QVERIFY(filter && list);
    QTRY_VERIFY_WITH_TIMEOUT(filter->hasActiveFocus(), 5000);

    static QString announced;
    announced.clear();
    const auto previous = QAccessible::installUpdateHandler([](QAccessibleEvent *event) {
        if (event->type() == QAccessible::Announcement)
            announced = static_cast<QAccessibleAnnouncementEvent *>(event)->message();
    });
    const auto restore = qScopeGuard([previous] { QAccessible::installUpdateHandler(previous); });

    const auto spoken = [&](int row) {
        const Target target = c.pickerModel()->targetAt(row);
        return QStringLiteral("^%1(, .+)?, %2 of %3$")
            .arg(QRegularExpression::escape(target.name))
            .arg(row + 1)
            .arg(c.pickerModel()->rowCount());
    };
    const auto matches = [&](int row) { return QRegularExpression(spoken(row)).match(announced).hasMatch(); };

    list->setProperty("currentIndex", 0);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY2(matches(1), qPrintable(announced));
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY2(matches(0), qPrintable(announced));

    announced.clear();
    filter->setProperty("text", QStringLiteral("Test Browser 2"));
    QTRY_VERIFY2(announced.startsWith(QStringLiteral("Test Browser 2,")) && matches(0), qPrintable(announced));

    filter->setProperty("text", QStringLiteral("no such browser"));
    QTRY_COMPARE(announced, QStringLiteral("No matching destinations"));
#endif
}

void PickerHintsTest::numberPadDigitsActLikeTopRow()
{
    seedTarget();

    Controller c;
    c.openUrl(QStringLiteral("https://a.example/"), /*forcePicker=*/true);
    auto *window = qobject_cast<QQuickWindow *>(c.pickerWindow());
    QVERIFY(window);
    QTRY_VERIFY_WITH_TIMEOUT(window->isActive(), 5000);
    auto *filter = window->findChild<QQuickItem *>(QStringLiteral("pickerFilter"));
    auto *keys = window->findChild<QQuickItem *>(QStringLiteral("pickerKeys"));
    QVERIFY(filter && keys);
    QTRY_VERIFY_WITH_TIMEOUT(filter->hasActiveFocus(), 5000);

    // With the key list up a digit goes back to the rows instead of opening
    // one, so this takes the digit path without launching anything.
    QTest::keyClick(window, Qt::Key_Question, Qt::ShiftModifier);
    QTRY_VERIFY(keys->isVisible());
    QTest::keyClick(window, Qt::Key_1, Qt::KeypadModifier);
    QTRY_VERIFY(!keys->isVisible());
    QCOMPARE(filter->property("text").toString(), QString());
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
