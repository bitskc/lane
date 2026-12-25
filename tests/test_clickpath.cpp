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
#include <QAction>
#include <QMenu>
#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QSystemTrayIcon>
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

// The activation token each child was started with, in no particular order.
QByteArray tokens()
{
    QByteArray all;
    for (const QString &name : launchDir().entryList({QStringLiteral("*.token")}, QDir::Files)) {
        QFile f(launchDir().filePath(name));
        if (f.open(QIODevice::ReadOnly)) {
            all += f.readAll();
        }
    }
    return all;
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
    QFile token(file + QStringLiteral(".token"));
    const QByteArray value = qgetenv("XDG_ACTIVATION_TOKEN");
    if (!value.isEmpty() && (!token.open(QIODevice::WriteOnly) || token.write(value + '\n') < 0)) {
        return 1;
    }
    token.close();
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

// Stands in for the HEAD request: keeps every question until the test answers.
struct FakeResolver {
    struct Request {
        QString url;
        QPointer<QObject> context;
        std::function<void(const QString &)> done;
    };
    QList<Request> requests;

    void install(Controller &c)
    {
        c.setResolver([this](const QString &url, QObject *context, std::function<void(const QString &)> done) {
            requests.append({url, context, std::move(done)});
        });
    }
};

void enableUnshorten()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/lane/config.json");
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QJsonObject config = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    config[QStringLiteral("unshorten")] = true;
    writeFile(path, QJsonDocument(config).toJson());
}

const QString kShort = QStringLiteral("https://bit.ly/abc");

void addRewrite(const QString &find, const QString &replace)
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/lane/config.json");
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QJsonObject config = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    config[QStringLiteral("substitutions")] = QJsonArray{
        QJsonObject{{QStringLiteral("find"), find}, {QStringLiteral("replace"), replace}}};
    writeFile(path, QJsonDocument(config).toJson());
}

// A destination whose program is gone, and a rule that picks it.
void addBroken()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/lane/config.json");
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QJsonObject config = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    QJsonArray targets = config[QStringLiteral("customTargets")].toArray();
    targets.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("custom:broken")},
                               {QStringLiteral("name"), QStringLiteral("Broken")},
                               {QStringLiteral("exec"), QString(sandbox + QStringLiteral("/no-such-browser"))},
                               {QStringLiteral("args"), QJsonArray{QStringLiteral("$url")}},
                               {QStringLiteral("kind"), QStringLiteral("custom")}});
    config[QStringLiteral("customTargets")] = targets;
    QJsonArray rules = config[QStringLiteral("rules")].toArray();
    rules.append(QJsonObject{{QStringLiteral("pattern"), QStringLiteral("broken.example")},
                             {QStringLiteral("scope"), QStringLiteral("domain")},
                             {QStringLiteral("targetId"), QStringLiteral("custom:broken")}});
    config[QStringLiteral("rules")] = rules;
    writeFile(path, QJsonDocument(config).toJson());
}

struct Toast {
    QString body;
    QString label;
    std::function<void()> action;
};

// Turns "Opened in" notifications on and keeps them.
void captureToasts(Controller &c, QList<Toast> &toasts)
{
    c.setToastEnabled(true);
    c.setNotifier([&toasts](const QString &, const QString &body, const QString &, const QString &,
                            const QString &label, std::function<void()> action) {
        toasts.append({body, label, std::move(action)});
    });
}

QStringList pickerIds(Controller &c)
{
    QStringList ids;
    auto *model = c.pickerModel();
    for (int row = 0; row < model->rowCount(); ++row) {
        ids << model->targetAt(row).id;
    }
    return ids;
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
        const QJsonObject appRule{{QStringLiteral("pattern"), QStringLiteral("slack")},
                                  {QStringLiteral("location"), QStringLiteral("process")},
                                  {QStringLiteral("targetId"), id}};
        const QJsonObject config{
            {QStringLiteral("customTargets"), QJsonArray{target}},
            {QStringLiteral("rules"), QJsonArray{rule, appRule}},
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

    void preloadedPickerWaitsHidden()
    {
        Controller c;
        QSignalSpy opened(&c, &Controller::pickerOpened);
        c.preloadPicker();
        QWindow *window = c.pickerWindow();
        QVERIFY(window);
        QVERIFY(!window->isVisible());
        QCOMPARE(opened.count(), 0);
        c.openUrl(QStringLiteral("https://other.example/"), /*forcePicker=*/true);
        QCOMPARE(c.pickerWindow(), window); // the click reuses it
        QVERIFY(window->isVisible());
        QCOMPARE(opened.count(), 1);
    }

    void appRuleFollowsTheSender()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://other.example/a"));
        QVERIFY(visible(c.pickerWindow())); // unknown sender: no source rule
        c.pickerWindow()->close();
        c.openUrl(QStringLiteral("https://other.example/b"), false, QStringLiteral("slack.exe"));
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://other.example/b")});
        // As the running Lane gets it from the process the click started.
        c.handleArgs({QStringLiteral("lane"), QStringLiteral("https://other.example/c")}, false,
                     QStringLiteral("slack.exe"));
        QTRY_COMPARE(launched().size(), 2);
    }

    void alwaysForTheAppMakesARule()
    {
        Controller c;
        // No sender: nothing to make a rule from.
        c.openUrl(QStringLiteral("https://other.example/a"));
        c.setAlwaysForApp(true);
        QVERIFY(!c.alwaysForApp());
        c.pickerWindow()->close();

        c.openUrl(QStringLiteral("https://other.example/b"), false, QStringLiteral("mail.exe"));
        QCOMPARE(c.senderName(), QStringLiteral("mail.exe"));
        QObject *box = c.pickerWindow()->findChild<QObject *>(QStringLiteral("appBox"));
        QVERIFY(box);
        QVERIFY(!box->property("visible").toBool()); // no second line until asked for
        // Alt+F ticks it.
        c.pickerWindow()->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(c.pickerWindow()));
        QTest::keyClick(c.pickerWindow(), Qt::Key_F, Qt::AltModifier);
        QTRY_VERIFY(c.alwaysForApp());
        QTRY_VERIFY(box->property("visible").toBool());
        QCOMPARE(box->property("text").toString(), QStringLiteral("Always for links from mail.exe"));
        // One "always" at a time.
        c.setAlwaysForHost(true);
        c.setAlwaysForApp(true);
        QVERIFY(!c.alwaysForHost());
        c.pickId(QStringLiteral("custom:fake"));
        QTRY_COMPARE(launched().size(), 1);

        c.openUrl(QStringLiteral("https://third.example/"), false, QStringLiteral("mail.exe"));
        QTRY_COMPARE(launched().size(), 2); // by the new rule, no picker
        QCOMPARE(c.ruleModel()->rules().last().pattern, QStringLiteral("mail.exe"));

        // A private pick leaves no rule.
        const int rules = c.ruleModel()->rules().size();
        for (auto &t : c.m_targets) {
            t.incognito = true;
        }
        c.openUrl(QStringLiteral("https://fourth.example/"), false, QStringLiteral("chat.exe"));
        c.setAlwaysForApp(true);
        c.pickPrivate(QStringLiteral("custom:fake"));
        QCOMPARE(c.ruleModel()->rules().size(), rules);
        QTRY_COMPARE(launched().size(), 3);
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

    // The box must not offer to remember what would never be used.
    void alwaysSaysWhyItCannotRemember_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<QString>("why");
        QTest::newRow("local") << "http://localhost:3000/" << "Not remembered for local addresses";
        QTest::newRow("lan") << "http://192.168.1.10/" << "Not remembered for local addresses";
        QTest::newRow("rule") << "https://rule.example/a" << "A rule already decides this link";
        QTest::newRow("free") << "https://other.example/" << "";
    }

    void alwaysSaysWhyItCannotRemember()
    {
        QFETCH(QString, url);
        QFETCH(QString, why);
        Controller c;
        c.openUrl(url, /*forcePicker=*/true);
        QVERIFY(visible(c.pickerWindow()));
        c.setProperty("alwaysForHost", true); // Alt+A
        QCOMPARE(c.property("alwaysForHost").toBool(), why.isEmpty());
        QCOMPARE(c.property("alwaysBlocked").toString(), why);
        auto *box = c.pickerWindow()->findChild<QQuickItem *>(QStringLiteral("alwaysBox"));
        QVERIFY(box);
        QCOMPARE(box->isEnabled(), why.isEmpty());
        if (!why.isEmpty()) {
            QCOMPARE(box->property("text").toString(), why);
        }
        // The pick itself still works once.
        c.pickId(QStringLiteral("custom:fake"));
        QTRY_COMPARE(launched(), QStringList{url});
    }

    void storedChoiceIsShownReplacedAndForgotten()
    {
        Controller c;
        // Never launched here; adding a destination needs a program that exists.
        QCOMPARE(c.addCustomTarget(QStringLiteral("Other"), QLatin1Char('"') + QCoreApplication::applicationFilePath() + QStringLiteral("\" $url")), QString());
        const QString other = c.targetIds().value(c.targetNames().indexOf(QStringLiteral("Other")));
        QVERIFY(other.startsWith(QStringLiteral("custom:")) && other != QStringLiteral("custom:fake"));
        const QUrl deep(QStringLiteral("https://first.example/org/repo"));

        c.openUrl(deep.toString(), /*forcePicker=*/true);
        QCOMPARE(c.property("storedChoice").toString(), QStringLiteral("Fake"));
        // The box names the entry that applies, not a narrower new one.
        QCOMPARE(c.property("currentDestinationKey").toString(), QStringLiteral("first.example"));
        auto *forget = c.pickerWindow()->findChild<QQuickItem *>(QStringLiteral("forgetChoice"));
        QVERIFY(forget && forget->isVisible());
        QMetaObject::invokeMethod(forget, "clicked");
        QVERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.property("storedChoice").toString(), QString());
        QVERIFY(!forget->isVisible());
        QCOMPARE(c.rememberedHosts(), QStringList{QStringLiteral("second.example")});

        // Settings can send a stored choice elsewhere.
        c.setRememberedTarget(QStringLiteral("second.example"), other);
        QCOMPARE(c.rememberedTarget(QStringLiteral("second.example")), other);
    }

    void tickingAlwaysReplacesWhatWouldOverrideIt()
    {
        Controller c;
        const auto pick = [&c](const QString &url, int rung) {
            c.openUrl(url, /*forcePicker=*/true);
            if (rung >= 0) {
                c.setProperty("destinationIndex", rung);
            }
            c.setProperty("alwaysForHost", true);
            c.pickId(QStringLiteral("custom:fake"));
        };
        pick(QStringLiteral("https://third.example/org/repo"), 1);
        QVERIFY(c.rememberedHosts().contains(QStringLiteral("third.example/org")));
        // Widening to the whole site drops the narrower entry, which would still win.
        pick(QStringLiteral("https://third.example/org/repo"), 0);
        QVERIFY(c.rememberedHosts().contains(QStringLiteral("third.example")));
        QVERIFY(!c.rememberedHosts().contains(QStringLiteral("third.example/org")));
        QTRY_COMPARE(launched().size(), 2);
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

    void shiftShowsThePickerDespiteARule()
    {
        Controller c;
        c.handleArgs({QStringLiteral("lane"), QStringLiteral("https://rule.example/1")}, /*shiftHeld=*/true);
        QVERIFY(visible(c.pickerWindow()));
        QTest::qWait(200);
        QVERIFY(launched().isEmpty());
    }

    void recentLinksListWhatWasOpenedWithoutSecrets()
    {
        Controller c;
        const auto entries = [&c] {
            QStringList texts;
            for (const QAction *a : c.recentMenu()->actions()) {
                if (!a->isSeparator()) {
                    texts << a->text();
                }
            }
            return texts;
        };
        QVERIFY(!c.recentMenu()->isEnabled());

        c.openUrl(QStringLiteral("https://rule.example/a?token=hunter2#frag"));
        c.openUrl(QStringLiteral("https://user:hunter2@blocked.example/"));
        c.openUrl(QStringLiteral("https://other.example/b"));
        const QStringList both{QStringLiteral("other.example/b"), QStringLiteral("rule.example/a"),
                               QStringLiteral("Clear")};
        QCOMPARE(entries(), both);

        QFile config(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                     + QStringLiteral("/lane/config.json"));
        c.setCloseOnFocusLoss(true); // saves the config
        QVERIFY(config.open(QIODevice::ReadOnly));
        QVERIFY(!config.readAll().contains("rule.example/a"));

        c.pickerWindow()->hide();
        QTRY_COMPARE(launched().size(), 1);
        c.recentMenu()->actions().at(1)->trigger();
        QTRY_VERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://rule.example/a?token=hunter2#frag"));
        QCOMPARE(entries().first(), QStringLiteral("rule.example/a"));

        c.recentMenu()->actions().last()->trigger();
        QTRY_COMPARE(entries(), QStringList{QStringLiteral("Clear")});
        c.openUrl(QStringLiteral("https://other.example/c"));
        c.setRecentLinks(false);
        QCOMPARE(entries(), QStringList{QStringLiteral("Clear")});
        QVERIFY(!c.recentMenu()->menuAction()->isVisible());
        c.openUrl(QStringLiteral("https://other.example/d"));
        QCOMPARE(entries(), QStringList{QStringLiteral("Clear")});
    }

    void privateLaunchesLeaveNoRecentLink()
    {
        Controller c;
        const auto listed = [&c] { return c.recentMenu()->actions().size() - 2; }; // separator, Clear
        const QString link = QStringLiteral("https://other.example/a?utm_source=x");
        c.openUrl(link); // ordinary open first
        c.pickId(QStringLiteral("custom:fake"));
        QTRY_COMPARE(launched().size(), 1);
        QCOMPARE(listed(), 1);

        for (auto &t : c.m_targets) {
            t.incognito = true;
        }
        // Alt+P from the picker.
        c.openUrl(link);
        c.pickPrivate(QStringLiteral("custom:fake"));
        QTRY_COMPARE(listed(), 0);
        // A rule whose target is private.
        c.openUrl(QStringLiteral("https://rule.example/secret"));
        QTRY_COMPARE(listed(), 0);
        // "Open original".
        c.openUrl(link, /*forcePicker=*/true);
        c.pickOriginal(QStringLiteral("custom:fake"));
        QTRY_COMPARE(listed(), 0);
        // An edited link, along with the one it was edited from.
        c.openUrl(link, /*forcePicker=*/true);
        QVERIFY(c.editLink(QStringLiteral("https://other.example/b")));
        QCOMPARE(listed(), 2);
        c.pickPrivate(QStringLiteral("custom:fake"));
        QTRY_COMPARE(listed(), 0);
        // Every browser has written, so none spills into the next test.
        QTRY_COMPARE(launched().size(), 5);
    }

    void failedLaunchOffersTheLinkAgain()
    {
        addBroken();
        Controller c;
        c.openUrl(QStringLiteral("https://broken.example/a"));
        QTRY_VERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://broken.example/a"));
        QCOMPARE(c.pickerNotice(), QStringLiteral("Could not open in Broken"));
        QVERIFY(!pickerIds(c).contains(QStringLiteral("custom:broken")));
        QTest::qWait(1000);
        QVERIFY(launched().isEmpty()); // nothing opens by itself
        c.pickId(QStringLiteral("custom:fake"));
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://broken.example/a")});
    }

    void aSecondFailureDoesNotBringThePickerBack()
    {
        addBroken();
        Controller c;
        c.openUrl(QStringLiteral("https://broken.example/a"));
        QTRY_VERIFY(visible(c.pickerWindow()));
        c.pickId(QStringLiteral("custom:broken"));
        QTest::qWait(1000);
        QVERIFY(!visible(c.pickerWindow()));
    }

    void failedLinksWaitForEachOther()
    {
        addBroken();
        Controller c;
        c.handleArgs({QStringLiteral("lane"), QStringLiteral("https://broken.example/1"),
                      QStringLiteral("https://broken.example/2")});
        QTRY_VERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://broken.example/1"));
        QTest::qWait(300);
        QCOMPARE(c.currentUrl(), QStringLiteral("https://broken.example/1"));
        c.cancelPicker();
        // The link is current before its launch fails and the picker returns.
        QTRY_VERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://broken.example/2"));
    }

    void failedPrivateOpenStaysOutOfRecentLinks()
    {
        addBroken();
        Controller c;
        const auto listed = [&c] { return c.recentMenu()->actions().size() - 2; }; // separator, Clear
        for (auto &t : c.m_targets) {
            t.incognito = t.id == QLatin1String("custom:broken");
        }
        c.openUrl(QStringLiteral("https://broken.example/secret"));
        QTRY_VERIFY(visible(c.pickerWindow()));
        QCOMPARE(listed(), 0);
        QVERIFY(c.editLink(QStringLiteral("https://other.example/secret2")));
        QCOMPARE(listed(), 0);
        QTest::qWait(300);
        QVERIFY(launched().isEmpty());
    }

    void chooseAgainShowsThePickerForTheSameLink()
    {
        Controller c;
        QList<Toast> toasts;
        captureToasts(c, toasts);
        c.openUrl(QStringLiteral("https://rule.example/a?id=1"));
        QTRY_COMPARE(toasts.size(), 1);
        QCOMPARE(toasts[0].body, QStringLiteral("Matched your rule for rule.example"));
        QCOMPARE(toasts[0].label, QStringLiteral("Choose again"));
        QVERIFY(toasts[0].action);
        QVERIFY(!visible(c.pickerWindow()));
        toasts[0].action();
        QTRY_VERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://rule.example/a?id=1"));
        QVERIFY(c.pickerNotice().isEmpty());
        QTRY_COMPARE(launched().size(), 1);
        c.cancelPicker();
        toasts[0].action(); // spent
        QTest::qWait(200);
        QVERIFY(!visible(c.pickerWindow()));
    }

    void aTickFromAnEarlierLinkIsDroppedOnChooseAgain()
    {
        Controller c;
        QList<Toast> toasts;
        captureToasts(c, toasts);
        c.openUrl(QStringLiteral("https://other.example/a"), false, QStringLiteral("slack.exe")); // by the app rule
        QTRY_COMPARE(toasts.size(), 1);
        c.openUrl(QStringLiteral("https://other.example/b"), false, QStringLiteral("mail.exe"));
        c.setAlwaysForApp(true);
        QVERIFY(c.alwaysForApp());
        c.cancelPicker();
        toasts[0].action();
        QTRY_VERIFY(visible(c.pickerWindow()));
        QVERIFY(!c.alwaysForApp());
        QTRY_COMPARE(launched().size(), 1);
    }

    void chooseAgainKeepsOnlyTheNewestLink()
    {
        Controller c;
        QList<Toast> toasts;
        captureToasts(c, toasts);
        c.openUrl(QStringLiteral("https://first.example/"));
        QTRY_COMPARE(toasts.size(), 1);
        QCOMPARE(toasts[0].body, QStringLiteral("Remembered for first.example"));
        c.openUrl(QStringLiteral("https://rule.example/2"));
        QTRY_COMPARE(toasts.size(), 2);
        QVERIFY(toasts[0].action);
        toasts[0].action();
        QTest::qWait(200);
        QVERIFY(!visible(c.pickerWindow()));
        toasts[1].action();
        QTRY_VERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://rule.example/2"));
        QTRY_COMPARE(launched().size(), 2);
    }

    void noChooseAgainForPrivateOrPickedOpens()
    {
        Controller c;
        QList<Toast> toasts;
        captureToasts(c, toasts);
        // A silent open has the action, so its absence below means something.
        c.openUrl(QStringLiteral("https://rule.example/open"));
        QTRY_COMPARE(toasts.size(), 1);
        QVERIFY(toasts[0].action);
        c.openUrl(QStringLiteral("https://other.example/"), /*forcePicker=*/true);
        c.pickId(QStringLiteral("custom:fake"));
        QTRY_COMPARE(toasts.size(), 2);
        QVERIFY(!toasts[1].action);
        for (auto &t : c.m_targets) {
            t.incognito = true;
        }
        c.openUrl(QStringLiteral("https://rule.example/secret"));
        QTRY_COMPARE(toasts.size(), 3);
        QVERIFY(!toasts[2].action);
        QTRY_COMPARE(launched().size(), 3);
    }

    void editedLinkGoesThroughThePipelineAgain()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://other.example/a"), /*forcePicker=*/true);
        QWindow *window = c.pickerWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        QObject *field = window->findChild<QObject *>(QStringLiteral("linkEdit"));
        QVERIFY(field);

        // Esc restores.
        QTest::keyClick(window, Qt::Key_L, Qt::AltModifier);
        QTRY_VERIFY(field->property("visible").toBool());
        QCOMPARE(field->property("text").toString(), QStringLiteral("https://other.example/a"));
        // Alt+N would act on the link as it was.
        QTest::keyClick(window, Qt::Key_N, Qt::AltModifier);
        QCOMPARE(c.pickerNotice(), QString());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!field->property("visible").toBool());
        QVERIFY(visible(window));

        // Refused: the reason shows, the field stays and the link is unchanged.
        QTest::keyClick(window, Qt::Key_L, Qt::AltModifier);
        field->setProperty("text", QStringLiteral("file:///etc/passwd"));
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(!c.pickerNotice().isEmpty());
        QVERIFY(field->property("visible").toBool());
        QCOMPARE(c.currentUrl(), QStringLiteral("https://other.example/a"));

        // Applied: cleaned like a clicked link, and nothing opens by itself.
        field->setProperty("text", QStringLiteral("rule.example/b?utm_source=x"));
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!field->property("visible").toBool());
        QCOMPARE(c.currentUrl(), QStringLiteral("https://rule.example/b"));
        QVERIFY(c.pickerNotice().isEmpty());
        QVERIFY(visible(window));
        QVERIFY(launched().isEmpty());
    }

    void editingDoesNotRewriteTwice()
    {
        addRewrite(QStringLiteral("reddit.com"), QStringLiteral("old.reddit.com"));
        Controller c;
        c.openUrl(QStringLiteral("https://reddit.com/a"), /*forcePicker=*/true);
        QWindow *window = c.pickerWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        QObject *field = window->findChild<QObject *>(QStringLiteral("linkEdit"));
        QVERIFY(field);
        const auto edit = [&](const QString &from, const QString &to) {
            QTest::keyClick(window, Qt::Key_L, Qt::AltModifier);
            QTRY_VERIFY(field->property("visible").toBool());
            field->setProperty("text", field->property("text").toString().replace(from, to));
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(!field->property("visible").toBool());
        };
        edit(QString(), QString()); // unchanged
        QCOMPARE(c.currentUrl(), QStringLiteral("https://old.reddit.com/a"));
        edit(QStringLiteral("/a"), QStringLiteral("/b"));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://old.reddit.com/b"));
        // The recent entry of an edited link, opened again.
        c.recentMenu()->actions().first()->trigger();
        QTest::qWait(50);
        QCOMPARE(c.currentUrl(), QStringLiteral("https://old.reddit.com/b"));
        // A newly typed address is rewritten like a clicked one.
        QVERIFY(c.editLink(QStringLiteral("reddit.com/c")));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://old.reddit.com/c"));
    }

    // A short link takes a moment; the rows of the old link must not stay live.
    void editingToAShortLinkHidesTheOldRows()
    {
        enableUnshorten();
        Controller c;
        FakeResolver fake;
        fake.install(c);
        c.openUrl(QStringLiteral("https://other.example/old"), /*forcePicker=*/true);
        QVERIFY(c.editLink(kShort));
        QVERIFY(!visible(c.pickerWindow()));
        QCOMPARE(fake.requests.size(), 1);
        fake.requests[0].done(QStringLiteral("https://other.example/new"));
        QTRY_VERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://other.example/new"));
        QVERIFY(launched().isEmpty());
    }

    void pickerOffersTheOriginalLink()
    {
        Controller c;
        const QString clicked = QStringLiteral("https://other.example/?id=1&utm_source=a&utm_medium=b");
        c.openUrl(clicked, /*forcePicker=*/true);
        QCOMPARE(c.linkChanges(), QStringLiteral("Removed 2 tracking parameters"));
        QObject *button = c.pickerWindow()->findChild<QObject *>(QStringLiteral("openOriginal"));
        QVERIFY(button);
        QTRY_VERIFY(button->property("visible").toBool());
        c.pickOriginal(QStringLiteral("custom:fake"));
        QVERIFY(!visible(c.pickerWindow()));
        QTRY_COMPARE(launched(), QStringList{clicked});
    }

    void vanishedTargetLeavesTheCleanedLink()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://other.example/?id=1&utm_source=a"), /*forcePicker=*/true);
        c.pickOriginal(QStringLiteral("custom:gone"));
        QVERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), QStringLiteral("https://other.example/?id=1"));
        QCOMPARE(c.linkChanges(), QStringLiteral("Removed 1 tracking parameter"));
    }

    void keysPressTheFocusedButton_data()
    {
        QTest::addColumn<int>("key");
        QTest::newRow("return") << int(Qt::Key_Return);
        QTest::newRow("enter") << int(Qt::Key_Enter);
    }

    void keysPressTheFocusedButton()
    {
        QFETCH(int, key);
        Controller c;
        const QString clicked = QStringLiteral("https://other.example/?id=1&utm_source=a");
        c.openUrl(clicked, /*forcePicker=*/true);
        QWindow *window = c.pickerWindow();
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowActive(window));
        // The key opens the selected row, and on Windows the real installed
        // browsers are listed too. Make sure it is the fake one.
        QObject *filter = window->findChild<QObject *>(QStringLiteral("pickerFilter"));
        QVERIFY(filter);
        filter->setProperty("text", QStringLiteral("Fake"));
        QCOMPARE(c.pickerModel()->rowCount(), 1);
        QCOMPARE(c.pickerModel()->targetAt(0).id, QStringLiteral("custom:fake"));
        auto *button = window->findChild<QQuickItem *>(QStringLiteral("openOriginal"));
        QVERIFY(button);
        button->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(button->hasActiveFocus());
        QTest::keyClick(window, Qt::Key(key));
        QTRY_COMPARE(launched(), QStringList{clicked});
    }

    void nothingChangedMeansNoOriginalToOpen()
    {
        Controller c;
        c.openUrl(QStringLiteral("https://other.example/"), /*forcePicker=*/true);
        QCOMPARE(c.linkChanges(), QString());
        c.pickOriginal(QStringLiteral("custom:fake"));
        QVERIFY(visible(c.pickerWindow()));
    }

    void rulesApplyToTheExpandedLink()
    {
        enableUnshorten();
        Controller c;
        FakeResolver fake;
        fake.install(c);
        c.openUrl(kShort);
        QCOMPARE(fake.requests.size(), 1);
        QCOMPARE(fake.requests[0].url, kShort);
        QVERIFY(launched().isEmpty());
        fake.requests[0].done(QStringLiteral("https://rule.example/long"));
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://rule.example/long")});
        QVERIFY(!c.expanding());
        QTest::qWait(300);
        QVERIFY(!visible(c.holdWindow())); // answered before the card was due
    }

    void slowExpansionShowsTheCard()
    {
        enableUnshorten();
        Controller c;
        FakeResolver fake;
        fake.install(c);
        c.openUrl(kShort);
        QVERIFY(!visible(c.holdWindow()));
        QTRY_VERIFY(visible(c.holdWindow()));
        QVERIFY(c.expanding());
        QCOMPARE(c.expandingHost(), QStringLiteral("bit.ly"));
        fake.requests[0].done(QStringLiteral("https://rule.example/slow"));
        QVERIFY(!visible(c.holdWindow()));
        QVERIFY(!c.expanding());
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://rule.example/slow")});
    }

    void cancelOpensThePickerForTheShortLink()
    {
        enableUnshorten();
        Controller c;
        FakeResolver fake;
        fake.install(c);
        c.openUrl(kShort);
        QTRY_VERIFY(c.expanding());
        c.cancelHold();
        QVERIFY(visible(c.pickerWindow()));
        QVERIFY(!visible(c.holdWindow()));
        QCOMPARE(c.currentUrl(), kShort);
        // The answer arrives after all: nothing moves.
        fake.requests[0].done(QStringLiteral("https://rule.example/late"));
        QCOMPARE(c.currentUrl(), kShort);
        QTest::qWait(500);
        QVERIFY(launched().isEmpty());
        QCOMPARE(fake.requests.size(), 1);
    }

    void secondClickWaitsForTheExpansion()
    {
        enableUnshorten();
        Controller c;
        FakeResolver fake;
        fake.install(c);
        c.openUrl(kShort);
        c.openUrl(QStringLiteral("https://rule.example/second"));
        QTest::qWait(300);
        QVERIFY(launched().isEmpty());
        fake.requests[0].done(QStringLiteral("https://rule.example/first"));
        const QStringList both{QStringLiteral("https://rule.example/first"),
                               QStringLiteral("https://rule.example/second")};
        QTRY_COMPARE(launched(), both);
    }

    // Esc on the card while another link waits: the first one's picker stays.
    void queuedClickWaitsForThePickerToClose()
    {
        enableUnshorten();
        Controller c;
        FakeResolver fake;
        fake.install(c);
        c.openUrl(kShort);
        qputenv("XDG_ACTIVATION_TOKEN", "token-of-the-second");
        c.openUrl(QStringLiteral("https://rule.example/second"));
        qunsetenv("XDG_ACTIVATION_TOKEN");
        QTRY_VERIFY(c.expanding());
        c.cancelHold();
        QTest::qWait(500);
        QVERIFY(visible(c.pickerWindow()));
        QCOMPARE(c.currentUrl(), kShort);
        QVERIFY(launched().isEmpty());
        c.cancelPicker();
        QTRY_COMPARE(launched(), QStringList{QStringLiteral("https://rule.example/second")});
        QTRY_COMPARE(tokens(), QByteArray("token-of-the-second\n"));
    }

    void queuedClickDoesNotOvertakeAPendingLaunch()
    {
        enableUnshorten();
        Controller c;
        FakeResolver fake;
        fake.install(c);
        std::function<void(const QString &)> answerToken;
        c.setTokenRequester([&](QWindow *, std::function<void(const QString &)> done) {
            answerToken = std::move(done);
        });
        c.openUrl(kShort);
        c.openUrl(QStringLiteral("https://rule.example/second"));
        QTRY_VERIFY(c.expanding());
        fake.requests[0].done(QStringLiteral("https://rule.example/first"));
        QVERIFY(answerToken);
        QTest::qWait(300);
        QVERIFY(launched().isEmpty());
        QCOMPARE(c.currentUrl(), QStringLiteral("https://rule.example/first"));
        answerToken(QString());
        const QStringList both{QStringLiteral("https://rule.example/first"),
                               QStringLiteral("https://rule.example/second")};
        QTRY_COMPARE(launched(), both);
    }

    void answerAfterTheControllerIsGone()
    {
        enableUnshorten();
        FakeResolver fake;
        {
            Controller c;
            fake.install(c);
            c.openUrl(kShort);
        }
        QVERIFY(!fake.requests[0].context); // destroying it aborts the request
        fake.requests[0].done(QStringLiteral("https://rule.example/gone"));
        QTest::qWait(300);
        QVERIFY(launched().isEmpty());
    }

    // macOS may prompt on any pasteboard read, so opening the menu must not
    // read it there; elsewhere the entry follows the clipboard.
    void clipboardEntryReadsOnMenuOpenExceptOnMacos()
    {
        Controller c;
        QGuiApplication::clipboard()->setText(QStringLiteral("not a link"));
        QMenu *menu = c.m_tray->contextMenu();
        Q_EMIT menu->aboutToShow();
#ifdef Q_OS_MACOS
        QVERIFY(menu->actions().constFirst()->isEnabled());
#else
        QVERIFY(!menu->actions().constFirst()->isEnabled());
#endif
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
