#include <QApplication>
#include <QClipboard>
#include <QDeadlineTimer>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSemaphore>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QTimer>

#include <atomic>

#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif
#ifdef Q_OS_MACOS
#include <unistd.h>
#endif

#include "../src/app/ForwardedInvocation.h"
#include "../src/app/HandoffNotice.h"
#include "../src/app/SingleInstance.h"

using namespace Lane;

namespace
{

// A forwarding invocation is a separate process in production: it blocks
// on its own socket while the primary's event loop accepts, reads and
// acknowledges. Running claim() on a worker thread reproduces that
// relationship; calling it inline would deadlock, because the thread
// waiting for the ack is the only one that could deliver it.
class ClaimRunner : public QThread
{
public:
    explicit ClaimRunner(QSemaphore *gate = nullptr)
        : m_gate(gate)
    {
    }

    ~ClaimRunner() override
    {
        quit();
        wait(5000);
    }

    void run() override
    {
        SingleInstance instance;
        instance.onMessage = [this](const QJsonObject &payload) {
            m_token = payload.value(QStringLiteral("activationToken")).toString();
            m_args = payload.value(QStringLiteral("args")).toArray().size();
            m_shift = payload.value(QStringLiteral("shift")).toBool();
            m_sender = payload.value(QStringLiteral("sender")).toString();
            received = true;
        };
        if (m_gate) {
            m_gate->acquire();
        }
        instance.shiftHeld = shiftHeld;
        instance.sender = sender;
        if (!exePath.isEmpty()) {
            instance.exePath = exePath;
        }
        claimed = instance.claim();
        m_failure = instance.failure;
        if (claimed) {
            // Primary: serve forwarded payloads until the test stops us.
            exec();
        }
        done = true;
    }

    bool shiftHeld = false;
    QString sender;
    QString exePath;
    std::atomic<bool> claimed{false};
    std::atomic<bool> received{false};
    std::atomic<bool> done{false};

    // Written in run(), read only after the thread has been joined.
    QString token() const { return m_token; }
    int argCount() const { return m_args; }
    bool shift() const { return m_shift; }
    QString failure() const { return m_failure; }

private:
    QSemaphore *m_gate = nullptr;
    QString m_token;
    int m_args = 0;
    bool m_shift = false;
    QString m_failure;

    QString m_sender;
};

QByteArray frameFor(const QJsonObject &payload)
{
    return QJsonDocument(payload).toJson(QJsonDocument::Compact) + '\n';
}

#ifndef Q_OS_WIN // a pipe is not a file
// Inode identity of the bound socket: the point of the claim lock is
// that a live primary's socket file is never unlinked and rebound.
ino_t inodeOf(const QString &path)
{
    struct stat st = {};
    if (::stat(path.toUtf8().constData(), &st) != 0) {
        return 0;
    }
    return st.st_ino;
}
#endif

} // namespace

// SingleInstance binds its socket under XDG_RUNTIME_DIR; each test
// points that at a fresh temporary dir so runs never see a real daemon
// or each other's sockets.
class SingleInstanceTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_runtime;

    QString socketPath() const { return singleInstanceSocketPath(); }

private Q_SLOTS:
    void init()
    {
        QVERIFY(m_runtime.isValid());
        qputenv("XDG_RUNTIME_DIR", m_runtime.path().toUtf8());
        qputenv("LANE_TEST_PIPE", QByteArray::number(QCoreApplication::applicationPid())); // Windows
    }

    void cleanup()
    {
        qunsetenv("XDG_RUNTIME_DIR");
        QFile::remove(socketPath());
        QFile::remove(socketPath() + QStringLiteral(".lock"));
        QFile::remove(socketPath() + QStringLiteral("-notice.lock"));
    }

    void primaryClaimsAndHolds()
    {
        SingleInstance first;
        bool delivered = false;
        bool shift = false;
        QString sender;
        QString exe;
        first.onMessage = [&delivered, &shift, &sender, &exe](const QJsonObject &payload) {
            exe = payload.value(QStringLiteral("exe")).toString();
            delivered = payload.contains(QStringLiteral("args"));
            shift = payload.value(QStringLiteral("shift")).toBool();
            sender = payload.value(QStringLiteral("sender")).toString();
        };
        QVERIFY(first.claim());
#ifndef Q_OS_WIN
        const ino_t bound = inodeOf(socketPath());
        QVERIFY(bound != 0);
#endif

        // A second instance must forward and report "not primary".
        ClaimRunner second;
        second.shiftHeld = true;
        second.sender = QStringLiteral("slack.exe");
        second.exePath = QStringLiteral("/elsewhere/lane");
        second.start();
        QTRY_VERIFY_WITH_TIMEOUT(second.done.load(), 15000);
        QVERIFY(second.wait(5000));
        QCOMPARE(second.claimed.load(), false);
        QVERIFY(delivered);
        QVERIFY(shift);
        QCOMPARE(sender, QStringLiteral("slack.exe"));
        QCOMPARE(exe, QStringLiteral("/elsewhere/lane"));

        // The live primary's socket must still be the one on disk: a
        // forwarding instance that unlinks and rebinds leaves the real
        // daemon listening on an orphaned inode.
#ifndef Q_OS_WIN
        QCOMPARE(inodeOf(socketPath()), bound);
#endif
    }

    // Unzipping a new version elsewhere leaves the old copy answering.
    void anotherCopyIsNamedOnAPlainStart()
    {
        QCoreApplication::setApplicationVersion(QStringLiteral("1.2.3"));
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("old")));
        QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("new")));
        const QString running = dir.path() + QStringLiteral("/old/lane");
        const QString other = dir.path() + QStringLiteral("/new/lane");
        for (const QString &path : {running, other}) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
        }

        SingleInstance primary;
        primary.exePath = running;
        const auto payload = [](const QString &exe, const QStringList &args = {QStringLiteral("lane")}) {
            QJsonObject object;
            object.insert(QStringLiteral("args"), QJsonArray::fromStringList(args));
            object.insert(QStringLiteral("exe"), exe);
            return object;
        };

        const QString folder = QDir::toNativeSeparators(dir.path() + QStringLiteral("/new"));
        QCOMPARE(primary.otherCopyNotice(payload(other)),
                 QStringLiteral("Lane 1.2.3 is already running from %1. Quit it, then start the new one.")
                     .arg(QDir::toNativeSeparators(dir.path() + QStringLiteral("/old"))));
        QVERIFY(!primary.otherCopyNotice(payload(other)).contains(folder));

        // The same file, however it is written.
        QCOMPARE(primary.otherCopyNotice(payload(running)), QString());
        QCOMPARE(primary.otherCopyNotice(payload(dir.path() + QStringLiteral("/new/../old/lane"))), QString());
#ifdef Q_OS_WIN
        QCOMPARE(primary.otherCopyNotice(payload(QDir::toNativeSeparators(running).toUpper())), QString());
#else
        const QString link = dir.path() + QStringLiteral("/link");
        QVERIFY(QFile::link(running, link));
        QCOMPARE(primary.otherCopyNotice(payload(link)), QString());
#endif

        // A link is opened, not commented on. An older copy says nothing about itself.
        QCOMPARE(primary.otherCopyNotice(payload(other, {QStringLiteral("lane"), QStringLiteral("https://a.example/")})),
                 QString());
        QJsonObject older;
        older.insert(QStringLiteral("args"), QJsonArray{QStringLiteral("lane")});
        QCOMPARE(primary.otherCopyNotice(older), QString());

        // macOS runs a downloaded app from a new random path each time.
        QCOMPARE(primary.otherCopyNotice(payload(QStringLiteral("/private/var/x/AppTranslocation/1/d/lane"))), QString());

        // The folder shown is this process's own, never text another process sent.
        primary.exePath = dir.path() + QLatin1Char('/') + QString(400, QLatin1Char('a')) + QStringLiteral("\n/lane");
        const QString notice = primary.otherCopyNotice(payload(other));
        QVERIFY(!notice.isEmpty());
        QVERIFY(notice.size() < 300);
        QVERIFY(!notice.contains(QLatin1Char('\n')));
    }

    // A primary that is drawing its first picker does not read for a while.
    // On Windows a write to its pipe waits for that read.
    void busyPrimaryStillGetsTheLink()
    {
        SingleInstance first;
        bool delivered = false;
        first.onMessage = [&delivered](const QJsonObject &) { delivered = true; };
        QVERIFY(first.claim());

        ClaimRunner second;
        second.start();
        QThread::msleep(3000); // blocks the primary's event loop
        QTRY_VERIFY_WITH_TIMEOUT(second.done.load(), 15000);
        QVERIFY(!second.claimed.load());
        QVERIFY(delivered);
    }

    // A secondary LSUIElement relaunch has only argv[0]. A forwarded command
    // must not be treated as that relaunch: --clipboard owns the picker and
    // Settings would otherwise steal its keyboard focus.
    void bareForwardedInvocationRequiresNoCommand()
    {
        QVERIFY(isBareForwardedInvocation({}));
        QVERIFY(isBareForwardedInvocation({QStringLiteral("lane")}));
        QVERIFY(!isBareForwardedInvocation({QStringLiteral("lane"), QStringLiteral("--clipboard")}));
        QVERIFY(!isBareForwardedInvocation({QStringLiteral("lane"), QStringLiteral("--settings")}));
        QVERIFY(!isBareForwardedInvocation({QStringLiteral("lane"), QStringLiteral("--rediscover")}));
        QVERIFY(!isBareForwardedInvocation({QStringLiteral("lane"), QStringLiteral("--pick")}));
        QVERIFY(!isBareForwardedInvocation({QStringLiteral("lane"), QStringLiteral("https://example.com")}));
    }

    void aQuoteInALinkCannotAddOptions()
    {
        const QString link = QStringLiteral("https://example.com/");
        QVERIFY(hasOptionsAfterLink({link, QStringLiteral("-platformpluginpath"), QStringLiteral("//evil/share")}));
        QVERIFY(hasOptionsAfterLink({QStringLiteral("HTTP://x"), QStringLiteral("y"), QStringLiteral("--config-path")}));
        QVERIFY(!hasOptionsAfterLink({link}));
        QVERIFY(!hasOptionsAfterLink({link, link}));
        QVERIFY(!hasOptionsAfterLink({QStringLiteral("--pick"), link}));
        QVERIFY(!hasOptionsAfterLink({}));
    }

    void concurrentClaimsYieldExactlyOnePrimary()
    {
        // Both threads probe an empty path at the same time. Without a
        // serialized clear-and-bind both bind: the loser unlinks the
        // winner's socket and keeps listening on an unreachable inode.
        QSemaphore gate;
        ClaimRunner a(&gate);
        ClaimRunner b(&gate);
        a.start();
        b.start();
        QTest::qWait(50);
        gate.release(2);

        QTRY_VERIFY_WITH_TIMEOUT(a.done.load() || b.done.load(), 20000);
        ClaimRunner &loser = a.done.load() && !a.claimed.load() ? a : b;
        ClaimRunner &winner = (&loser == &a) ? b : a;
        QTRY_VERIFY_WITH_TIMEOUT(loser.done.load(), 20000);
        QVERIFY(loser.wait(5000));

        QCOMPARE(loser.claimed.load(), false);
        QTRY_VERIFY_WITH_TIMEOUT(winner.claimed.load(), 5000);
        // The forwarded invocation reached the winner rather than
        // vanishing into an orphaned socket.
        QTRY_VERIFY_WITH_TIMEOUT(winner.received.load(), 5000);

        winner.quit();
        QVERIFY(winner.wait(5000));
    }

    // Hung, or not ours: it takes the connection and never answers. The caller
    // gets the reason back instead of the process ending with the link.
    void silentPrimaryIsReportedToTheCaller()
    {
        QLocalServer silent;
        QVERIFY(silent.listen(socketPath()));

        ClaimRunner second;
        second.start();
        QTRY_VERIFY_WITH_TIMEOUT(second.done.load(), 30000);
        QVERIFY(second.wait(5000));
        QVERIFY(!second.claimed.load());
        QVERIFY(!second.failure().isEmpty());
    }

    void handoffLinksAreTheLinksOfACommandLine()
    {
        QCOMPARE(handoffLinks({QStringLiteral("lane"), QStringLiteral("--pick"), QStringLiteral("https://a.example/"),
                               QStringLiteral("lane://open?url=https%3A%2F%2Fb.example%2F")}),
                 (QStringList{QStringLiteral("https://a.example/"), QStringLiteral("https://b.example/")}));
    }

    // One window: a later failure adds its link to it, and Copy takes them all.
    void noticeGathersLaterLinks()
    {
        const QString first = QStringLiteral("https://a.example/");
        const QString later = QStringLiteral("https://b.example/");
        QLocalSocket client;
        QString shown;
        QString copied;
        QTimer::singleShot(0, this, [&] {
            client.connectToServer(socketPath() + QStringLiteral("-notice"));
            QVERIFY(client.waitForConnected(1000));
            QJsonObject payload;
            payload.insert(QStringLiteral("args"), QJsonArray{QStringLiteral("lane"), later});
            client.write(frameFor(payload));
            client.flush();
        });
        // The first window of a process can take over a second on a busy machine.
        const QDeadlineTimer deadline(20000);
        QTimer poll;
        connect(&poll, &QTimer::timeout, this, [&] {
            QWidget *dialog = QApplication::activeModalWidget();
            if (!dialog) {
                return;
            }
            shown = dialog->findChild<QPlainTextEdit *>()->toPlainText();
            if (!shown.contains(later) && !deadline.hasExpired()) {
                return;
            }
            poll.stop();
            for (QPushButton *button : dialog->findChildren<QPushButton *>()) {
                if (button->text() == QLatin1String("Copy link")) {
                    button->click();
                }
            }
            copied = QGuiApplication::clipboard()->text();
            dialog->close();
        });
        poll.start(50);
        showHandoffNotice({QStringLiteral("lane"), first});
        const QString both = first + QLatin1Char('\n') + later;
        QCOMPARE(shown, both);
        QCOMPARE(copied, both);
    }

#ifndef Q_OS_WIN // a pipe goes away with its process
    void staleSocketIsReclaimed()
    {
        auto *first = new SingleInstance;
        QVERIFY(first->claim());
        const QString path = socketPath();
        QVERIFY(QFile::exists(path));

        // Destroying the server closes and unlinks the socket; a plain
        // file left in its place is what a crashed daemon leaves behind.
        delete first;
        if (QFile::exists(path)) {
            QVERIFY(QFile::remove(path));
        }
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();

        SingleInstance second;
        QVERIFY(second.claim());

        // And the recovered listener really is live.
        QLocalSocket client;
        client.connectToServer(path);
        QVERIFY(client.waitForConnected(1000));
        client.disconnectFromServer();
    }
#endif

    void forwardedPayloadCarriesToken()
    {
        SingleInstance first;
        QString gotToken;
        first.onMessage = [&gotToken](const QJsonObject &payload) {
            gotToken = payload.value(QStringLiteral("activationToken")).toString();
        };
        QVERIFY(first.claim());

        qputenv("XDG_ACTIVATION_TOKEN", "tok-123");
        ClaimRunner second;
        second.start();
        QTRY_VERIFY_WITH_TIMEOUT(second.done.load(), 15000);
        QVERIFY(second.wait(5000));
        qunsetenv("XDG_ACTIVATION_TOKEN");

        QCOMPARE(second.claimed.load(), false);
        QCOMPARE(gotToken, QStringLiteral("tok-123"));
    }

    void payloadSplitAcrossWritesIsDelivered()
    {
        SingleInstance first;
        QStringList gotArgs;
        first.onMessage = [&gotArgs](const QJsonObject &payload) {
            for (const QJsonValue &v : payload.value(QStringLiteral("args")).toArray()) {
                gotArgs << v.toString();
            }
        };
        QVERIFY(first.claim());

        QJsonObject payload;
        payload.insert(QStringLiteral("args"),
                        QJsonArray{QStringLiteral("lane"), QStringLiteral("https://example.com/")});
        const QByteArray frame = frameFor(payload);

        QLocalSocket client;
        client.connectToServer(socketPath());
        QVERIFY(client.waitForConnected(1000));
        // Half a frame must not be parsed as a whole one, and must not
        // be dropped either.
        client.write(frame.left(frame.size() / 2));
        client.flush();
        QTest::qWait(100);
        QVERIFY(gotArgs.isEmpty());
        client.write(frame.mid(frame.size() / 2));
        client.flush();

        QTRY_COMPARE_WITH_TIMEOUT(gotArgs.size(), 2, 5000);
        QCOMPARE(gotArgs.at(1), QStringLiteral("https://example.com/"));
        QTRY_VERIFY_WITH_TIMEOUT(client.bytesAvailable() > 0, 5000);
        QVERIFY(client.readAll().startsWith("ok"));
    }

    void malformedPayloadIsRejectedNotIgnored()
    {
        SingleInstance first;
        bool delivered = false;
        first.onMessage = [&delivered](const QJsonObject &) { delivered = true; };
        QVERIFY(first.claim());

        QLocalSocket client;
        client.connectToServer(socketPath());
        QVERIFY(client.waitForConnected(1000));
        client.write("{ not json \n");
        client.flush();

        // The sender is told the payload was rejected instead of
        // exiting 0 on a message nobody acted on.
        QTRY_VERIFY_WITH_TIMEOUT(client.bytesAvailable() > 0, 5000);
        QVERIFY(client.readAll().startsWith("err"));
        QVERIFY(!delivered);
    }

    void oversizedPayloadIsDropped()
    {
        SingleInstance first;
        bool delivered = false;
        first.onMessage = [&delivered](const QJsonObject &) { delivered = true; };
        QVERIFY(first.claim());

        QLocalSocket client;
        client.connectToServer(socketPath());
        QVERIFY(client.waitForConnected(1000));
        // No frame terminator, more than the payload cap: the primary
        // must not buffer it without bound.
        client.write(QByteArray(80 * 1024, 'x'));
        client.flush();

        QTRY_VERIFY_WITH_TIMEOUT(client.bytesAvailable() > 0 || client.state() == QLocalSocket::UnconnectedState, 5000);
        QVERIFY(!delivered);
    }

#ifdef Q_OS_MACOS
    void socketPathUsesConfstrTempDir()
    {
        // With the test override cleared, the path must come from
        // confstr(_CS_DARWIN_USER_TEMP_DIR) and carry the uid.
        qunsetenv("XDG_RUNTIME_DIR");
        const QString path = singleInstanceSocketPath();
        QVERIFY2(!path.isEmpty(), "real temp-dir path must fit in 103 bytes");
        QVERIFY(path.contains(QStringLiteral("lane-%1.sock").arg(getuid())));
        QVERIFY(path.startsWith(QStringLiteral("/var/folders/")));
        // Restore the sandbox for cleanup().
        qputenv("XDG_RUNTIME_DIR", m_runtime.path().toUtf8());
    }

    void socketPathOverlongFailsInsteadOfFallingBack()
    {
        // A base dir that pushes the socket name past 103 bytes must
        // yield an empty path (caller fails), not a relocated socket.
        QTemporaryDir base;
        QVERIFY(base.isValid());
        qputenv("XDG_RUNTIME_DIR",
                (base.path() + QLatin1Char('/') + QString(110, QLatin1Char('y'))).toUtf8());
        QVERIFY(singleInstanceSocketPath().isEmpty());
    }
#endif
};

QTEST_MAIN(SingleInstanceTest)
#include "test_singleinstance.moc"
