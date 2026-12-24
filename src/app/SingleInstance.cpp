#include "SingleInstance.h"

#include "ForwardedInvocation.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QStandardPaths>
#include <QTimer>

#include <memory>
#ifdef Q_OS_MACOS
#include <unistd.h>
#endif
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <aclapi.h>
#include <sddl.h>
#else
#include <sys/stat.h>
#endif

namespace Lane
{
namespace
{

// Ack lines the primary writes back; see the protocol note in the header.
constexpr char kAckOk[] = "ok\n";
constexpr char kAckError[] = "err\n";

// A forwarded payload is a handful of argv entries. Anything past this
// is a client that will never complete a frame, so the primary drops the
// connection instead of buffering without bound.
constexpr qsizetype kMaxPayloadBytes = 64 * 1024;

constexpr int kConnectTimeoutMs = 500;

// Windows' long path limit, and what fits in a notification.
constexpr qsizetype kMaxPathLength = 32767;
constexpr qsizetype kMaxShownFolder = 160;

// The file this copy was started from. An AppImage mounts itself at a new path
// every time, so there it is the image file.
QString ownExePath()
{
    const QString path = QCoreApplication::applicationFilePath();
    const QString image = qEnvironmentVariable("APPIMAGE");
    const QString mount = qEnvironmentVariable("APPDIR");
    // Both are inherited, so they count only when this binary is inside them.
    if (!image.isEmpty() && !mount.isEmpty() && path.startsWith(mount + QLatin1Char('/'))) {
        return image;
    }
    return path;
}

// Symlinks, ".." and slashes resolved; a file that is gone is only tidied.
QString resolvedPath(const QString &path)
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(QDir::fromNativeSeparators(path)) : canonical;
}
// The primary acks from its event loop, which at startup is still behind
// a discovery scan and an xdg-settings subprocess; wait that out rather
// than declaring a healthy daemon dead and rebinding over it.
constexpr int kAckTimeoutMs = 10000;
#ifdef Q_OS_WIN
// A pipe has no buffer: the write itself waits until the primary reads.
constexpr int kWriteTimeoutMs = kAckTimeoutMs;
#else
constexpr int kWriteTimeoutMs = 2000;
#endif
// Server side: a connection that never produces a frame is abandoned.
constexpr int kClientIdleTimeoutMs = 10000;
// Hold the lock only for connect/remove/bind, never for delivery/ack.
constexpr int kLockWaitMs = 5000;

#ifdef Q_OS_WIN
// The SID of the user Lane runs as, as text.
QString userSid()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return {};
    alignas(TOKEN_USER) BYTE buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    DWORD size = 0;
    QString sid;
    LPWSTR text = nullptr;
    if (GetTokenInformation(token, TokenUser, buffer, sizeof(buffer), &size)
        && ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(buffer)->User.Sid, &text)) {
        sid = QString::fromWCharArray(text);
        LocalFree(text);
    }
    CloseHandle(token);
    return sid;
}

// Any user can create a pipe with any free name, so ask who made this one
// before handing it a link. Administrators own what an elevated Lane makes.
bool pipeIsTrusted(HANDLE pipe)
{
    PSID owner = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if (GetSecurityInfo(pipe, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION, &owner, nullptr, nullptr, nullptr,
                        &descriptor) != ERROR_SUCCESS) {
        return false;
    }
    bool trusted = IsWellKnownSid(owner, WinBuiltinAdministratorsSid);
    LPWSTR text = nullptr;
    if (!trusted && ConvertSidToStringSidW(owner, &text)) {
        trusted = QString::fromWCharArray(text) == userSid();
        LocalFree(text);
    }
    LocalFree(descriptor);
    return trusted;
}
#endif

QString lockPath(const QString &socket)
{
#ifdef Q_OS_WIN
    return QDir::tempPath() + QLatin1Char('/') + socket + QLatin1String(".lock"); // a pipe is not a file
#else
    return socket + QLatin1String(".lock");
#endif
}

enum class ForwardResult {
    // The primary read the payload and acknowledged it.
    Forwarded,
    // Nothing is listening on the path: it is free (or stale) to bind.
    NoPrimary,
    // Something is listening but the handshake did not complete. The
    // caller must not rebind: that would unlink a live primary's socket.
    Failed,
};

// Sends our invocation to the primary listening on `path`. Called on the
// fast path before taking the claim lock, and again under it.
ForwardResult forwardToPrimary(const QString &path, bool shiftHeld, const QString &sender,
                               const QString &exePath, QLockFile *claimLock = nullptr)
{
    QLocalSocket probe;
    probe.connectToServer(path);
    if (!probe.waitForConnected(kConnectTimeoutMs)) {
        const auto err = probe.error();
        if (err == QLocalSocket::ServerNotFoundError || err == QLocalSocket::ConnectionRefusedError)
            return ForwardResult::NoPrimary;
#ifndef Q_OS_WIN
        // macOS reports ENOTSOCK (UnknownSocketError, errno 38) when a
        // stale regular file sits at the socket path, where Linux gives
        // ConnectionRefusedError. A path that exists but is not a socket
        // inode cannot have a live listener, so reclaiming is safe; this
        // check stays narrower than whitelisting UnknownSocketError.
        struct stat st;
        if (::stat(path.toLocal8Bit().constData(), &st) == 0 && !S_ISSOCK(st.st_mode))
            return ForwardResult::NoPrimary;
#endif
        qWarning("Lane: could not determine whether the primary is available: %s", qPrintable(probe.errorString()));
        return ForwardResult::Failed;
    }
    if (claimLock) claimLock->unlock();
#ifdef Q_OS_WIN
    const auto pipe = reinterpret_cast<HANDLE>(probe.socketDescriptor());
    if (!pipeIsTrusted(pipe)) {
        qWarning("Lane: another user owns Lane's pipe; not sending it the link");
        return ForwardResult::Failed;
    }
    // The click gave this process the right to come to the front. Pass it to
    // the running Lane, which shows the picker or starts the browser.
    ULONG server = 0;
    if (GetNamedPipeServerProcessId(pipe, &server)) {
        AllowSetForegroundWindow(server);
    }
#endif

    QJsonObject payload;
    payload.insert(QStringLiteral("args"), QJsonArray::fromStringList(QCoreApplication::arguments()));
    payload.insert(QStringLiteral("activationToken"), qEnvironmentVariable("XDG_ACTIVATION_TOKEN"));
    payload.insert(QStringLiteral("shift"), shiftHeld);
    payload.insert(QStringLiteral("sender"), sender);
    payload.insert(QStringLiteral("exe"), exePath);
    const QByteArray frame = QJsonDocument(payload).toJson(QJsonDocument::Compact) + '\n';

    // write() buffers, so a short return or a failed flush is the only
    // way to see that the primary went away mid-write. Treating either
    // as success is how a URL invocation silently disappears.
    if (probe.write(frame) != frame.size()) {
        qWarning("Lane: could not queue the forwarded invocation: %s", qPrintable(probe.errorString()));
        return ForwardResult::Failed;
    }
    if (probe.bytesToWrite() > 0 && !probe.waitForBytesWritten(kWriteTimeoutMs)) {
        qWarning("Lane: could not write the forwarded invocation: %s", qPrintable(probe.errorString()));
        return ForwardResult::Failed;
    }

    // Drain first: the ack can already be buffered by the time the
    // write completes, and waiting for *more* data would then block
    // until the primary hangs up and report a healthy delivery as a
    // timeout.
    QByteArray ack = probe.readAll();
    while (!ack.contains('\n') && ack.size() <= qsizetype(sizeof(kAckError))) {
        const bool more = probe.waitForReadyRead(kAckTimeoutMs);
        ack.append(probe.readAll());
        if (!more) {
            break;
        }
    }

    probe.disconnectFromServer();
    if (probe.state() != QLocalSocket::UnconnectedState) {
        probe.waitForDisconnected(kConnectTimeoutMs);
    }

    if (ack.isEmpty()) {
        qWarning("Lane: the running instance never acknowledged the forwarded invocation: %s",
                  qPrintable(probe.errorString()));
        return ForwardResult::Failed;
    }
    if (ack != kAckOk) {
        qWarning("Lane: the running instance rejected the forwarded invocation");
        return ForwardResult::Failed;
    }
    return ForwardResult::Forwarded;
}

} // namespace

QString singleInstanceSocketPath()
{
#ifdef Q_OS_WIN
    // A pipe name. One per user and session, because each session has its own
    // desktop to show the picker on.
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    return QStringLiteral("lane-%1-%2%3").arg(userSid()).arg(session).arg(qEnvironmentVariable("LANE_TEST_PIPE"));
#else
    QString dir = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (dir.isEmpty()) {
#ifdef Q_OS_MACOS
        // Per-user temp dir via confstr, not TMPDIR: TMPDIR can be unset
        // or redirected per process. The directory ends with a slash.
        char dirbuf[4096];
        const size_t n = confstr(_CS_DARWIN_USER_TEMP_DIR, dirbuf, sizeof(dirbuf));
        if (n == 0 || n > sizeof(dirbuf)) {
            return {};
        }
        dir = QString::fromLocal8Bit(dirbuf, static_cast<qsizetype>(n - 1));
#else
        dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
#endif
    }
#ifdef Q_OS_MACOS
    if (!dir.endsWith(QLatin1Char('/'))) dir += QLatin1Char('/');
    const QString path = dir + QStringLiteral("lane-%1.sock").arg(getuid());
#else
    const QString path = dir + QLatin1String("/lane-instance.sock");
#endif
#ifdef Q_OS_MACOS
    // Darwin sockaddr_un sun_path is 104 bytes including the NUL, so the
    // name must fit in 103. No fallback path: binding somewhere else is
    // how two instances both think they are primary.
    if (path.toLocal8Bit().size() > 103) {
        return {};
    }
#endif
    return path;
#endif
}

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent)
    , exePath(ownExePath())
{
}

QString SingleInstance::otherCopyNotice(const QJsonObject &payload) const
{
    // Another process wrote this. It is compared, never shown or run.
    const QString other = payload.value(QStringLiteral("exe")).toString();
    if (other.isEmpty() || other.size() > kMaxPathLength || exePath.isEmpty()
        || !isBareForwardedInvocation(payload.value(QStringLiteral("args")).toVariant().toStringList())) {
        return {};
    }
    // macOS runs a quarantined app from a new random path each time.
    const QLatin1String translocated("/AppTranslocation/");
    if (other.contains(translocated) || exePath.contains(translocated)) {
        return {};
    }
#ifdef Q_OS_WIN
    constexpr auto sensitivity = Qt::CaseInsensitive;
#else
    constexpr auto sensitivity = Qt::CaseSensitive;
#endif
    if (resolvedPath(other).compare(resolvedPath(exePath), sensitivity) == 0) {
        return {};
    }
    QString folder = QDir::toNativeSeparators(QFileInfo(exePath).absolutePath());
    folder.removeIf([](QChar ch) { return !ch.isPrint() && !ch.isSurrogate(); });
    if (folder.size() > kMaxShownFolder) {
        folder = QStringLiteral("...") + folder.right(kMaxShownFolder);
    }
    return QStringLiteral("Lane %1 is already running from %2. Quit it, then start the new one.")
        .arg(QCoreApplication::applicationVersion(), folder);
}

bool SingleInstance::fail(const QString &message)
{
    qCritical("%s", qPrintable(message));
    failure = message;
    return false;
}

bool SingleInstance::claim()
{
    QString path = singleInstanceSocketPath();
    if (path.isEmpty()) {
        return fail(QStringLiteral("Lane: the instance socket path exceeds 103 bytes; refusing to pick a fallback"));
    }
    path += socketSuffix;

    // Do not listen() first: QLocalServer unlinks and rebinds an
    // existing filesystem socket path without checking whether a live
    // process is listening on it, which orphans the real daemon on an
    // unlinked inode and makes it unreachable. Probe the path first.
    ForwardResult forwarded = forwardToPrimary(path, shiftHeld, sender, exePath);
    if (forwarded == ForwardResult::Failed) {
        return fail(QStringLiteral("Lane: could not safely forward this invocation via %1; "
                                     "refusing to replay it or replace the endpoint").arg(path));
    }
    if (forwarded == ForwardResult::Forwarded) {
        return false;
    }

    // Nobody answered, so the path is absent or stale and this process
    // intends to clear and rebind it. Two instances reaching this point
    // together would both unlink and rebind, and the loser of that race
    // keeps listening on an unlinked inode that no client can ever
    // reach again. Serialize clear-and-bind across processes.
    QLockFile lock(lockPath(path));
    lock.setStaleLockTime(0); // A live owner's age never makes the lock stale.
    if (!lock.tryLock(kLockWaitMs)) {
        return fail(QStringLiteral("Lane: could not take the single-instance claim lock at %1 (error %2)")
                         .arg(lockPath(path)).arg(int(lock.error())));
    }

    // Re-probe under the lock: another instance may have finished
    // binding between the probe above and this point, and its socket
    // must survive.
    forwarded = forwardToPrimary(path, shiftHeld, sender, exePath, &lock);
    if (forwarded == ForwardResult::Failed) {
        return fail(QStringLiteral("Lane: could not safely forward this invocation via %1; "
                                     "refusing to replay it or replace the endpoint").arg(path));
    }
    if (forwarded == ForwardResult::Forwarded) {
        return false;
    }

    QLocalServer::removeServer(path);

    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(path)) {
        // The claim lock prevents another cooperating instance from
        // binding here. Never report a failed bind as a delivered URL.
        return fail(QStringLiteral("Lane: could not listen on the single-instance socket at %1: %2")
                         .arg(path, m_server->errorString()));
    }

    connect(m_server, &QLocalServer::newConnection, this, &SingleInstance::handleNewConnection);
    return true;
}

// Ends a connection after its ack. Closing a Windows pipe discards what the
// client has not read yet, so there the client closes first.
static void finishClient(QLocalSocket *socket)
{
    socket->flush();
#ifdef Q_OS_WIN
    QTimer::singleShot(kClientIdleTimeoutMs, socket, &QLocalSocket::abort);
#else
    socket->disconnectFromServer();
#endif
}

void SingleInstance::handleNewConnection()
{
    struct ClientState {
        QByteArray buffer;
        bool handled = false;
    };
    while (QLocalSocket *socket = m_server->nextPendingConnection()) {
        socket->setReadBufferSize(kMaxPayloadBytes + 1);
        auto state = std::make_shared<ClientState>();
        auto readFrame = [this, socket, state]() {
            if (state->handled) return;
            state->buffer.append(socket->read(kMaxPayloadBytes + 1 - state->buffer.size()));
            const qsizetype end = state->buffer.indexOf('\n');
            if (state->buffer.size() > kMaxPayloadBytes) {
                state->handled = true;
                socket->write(kAckError);
                finishClient(socket);
                return;
            }
            if (end < 0) return;
            state->handled = true;
            state->buffer.truncate(end);
            QJsonParseError error;
            const QJsonDocument doc = QJsonDocument::fromJson(state->buffer, &error);
            if (error.error != QJsonParseError::NoError || !doc.isObject() || !onMessage) {
                socket->write(kAckError);
                finishClient(socket);
                return;
            }
            // Acknowledge before dispatch: handleArgs can run a nested
            // event loop. Never touch the socket after onMessage, since
            // the nested loop may have processed its deferred deletion.
            socket->write(kAckOk);
            finishClient(socket);
            onMessage(doc.object());
        };
        connect(socket, &QLocalSocket::readyRead, socket, readFrame);
        connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
        connect(socket, &QLocalSocket::errorOccurred, socket, &QLocalSocket::deleteLater);
        QTimer::singleShot(kClientIdleTimeoutMs, socket, [socket, state]() {
            if (!state->handled) {
                socket->abort();
                socket->deleteLater();
            }
        });
        // Data can precede installing readyRead on an accepted socket.
        if (socket->bytesAvailable() > 0) readFrame();
    }
}

} // namespace Lane
