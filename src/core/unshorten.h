#pragma once
#include <QString>

#include <functional>

class QNetworkReply;
class QObject;

namespace Lane
{

// One HEAD request for a known shortener. `done` gets the redirect target, or
// `url` itself when there is nothing safe to follow; for any other host it is
// called before this returns. Destroying `context` aborts the request and
// `done` is never called.
void unshortenAsync(const QString &url, int timeoutMs, QObject *context, std::function<void(const QString &)> done);

// The same, blocking in a local event loop. For the command line only.
QString unshortenSync(const QString &url, int timeoutMs = 2000);

// Resolve a finished HEAD reply's Location header into the candidate
// destination: 3-tier Location extraction, relative resolution, the
// FullyEncoded render, then the isSafeOpenUrl + isPrivateOrLocalHost
// gates. Returns `url` unchanged when no safe target is found. Pure of
// network state beyond the reply; tested directly in test_unshorten.
QString redirectLocationToCandidate(const QString &url, QNetworkReply *reply);

} // namespace Lane
