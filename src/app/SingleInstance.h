#pragma once

#include <QObject>
#include <QString>

#include <functional>

class QJsonObject;
class QLocalServer;

namespace Lane
{

// Local-socket based single-instance guard, replacing KDBusService's
// uniqueness half (the D-Bus name claim in DBusActivation.h covers the
// rest, i.e. the systemd readiness signal and DBusActivatable handlers).
//
// Wire protocol, both halves implemented here: a forwarding invocation
// writes one compact JSON object terminated by '\n' and waits for the
// primary's one-line ack ("ok" = accepted, anything else = rejected).
// The terminator makes a payload that arrives in several reads
// recoverable, and the ack is what lets a forwarding process tell
// "delivered" from "the primary died mid-handshake" instead of
// exiting 0 on a message nobody ever read.

// The runtime socket path claim() binds and forwarding invocations
// connect to. Exported for tests. On macOS the path is
// <confstr(_CS_DARWIN_USER_TEMP_DIR)>lane-<uid>.sock and an empty return
// means it exceeded 103 bytes (callers must fail, not pick a fallback);
// XDG_RUNTIME_DIR overrides the base directory so tests stay sandboxed. On
// Windows it is a pipe name, which LANE_TEST_PIPE extends for tests.
QString singleInstanceSocketPath();


class SingleInstance : public QObject
{
    Q_OBJECT
public:
    explicit SingleInstance(QObject *parent = nullptr);

    // Tries to become the primary instance. Returns true if this process
    // is primary (it now owns the listening socket; newConnection will
    // invoke `onMessage` for every later invocation's forwarded payload).
    // Returns false after this process has forwarded its own invocation
    // (args/activationToken) to the already-running primary
    // *and that primary acknowledged it*; the caller must exit(0) in
    // that case. Blocks for up to a few seconds while forwarding, since
    // the primary acks from its event loop and may be busy with its own
    // startup scan.
    //
    // Also returns false, with `failure` set, when it could do neither: a live
    // primary that does not acknowledge the payload (rebinding over it would
    // orphan it), or a bind that fails with nobody else listening. The caller
    // has then to keep the link from getting lost.
    bool claim();

    // Why claim() failed. Never holds the link.
    QString failure;

    // Appended to the socket name, for a second socket beside Lane's own.
    QString socketSuffix;

    // Shift as this process found it, forwarded with the invocation: the
    // primary would read the key too late.
    bool shiftHeld = false;
    QString sender;
    // Where this copy of Lane runs from, read at start: a package update
    // replaces the file under a running process.
    QString exePath;

    // For the primary: what to tell the user when a plain start (no link) came
    // from another copy of Lane. Empty otherwise, also for a sender too old to
    // say where it is.
    QString otherCopyNotice(const QJsonObject &payload) const;

    // Invoked on the primary instance for every payload a later `lane`
    // invocation forwards. Payload shape:
    // {"args": [...], "activationToken": "...", "shift": false, "sender": "", "exe": ""}
    std::function<void(const QJsonObject &)> onMessage;

private:
    bool fail(const QString &message);
    void handleNewConnection();

    QLocalServer *m_server = nullptr;
};

} // namespace Lane
