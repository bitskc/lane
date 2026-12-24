#include "unshorten.h"

#include "lane_version.h"
#include "urlutil.h"

#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

namespace Lane
{

void unshortenAsync(const QString &url, int timeoutMs, QObject *context, std::function<void(const QString &)> done)
{
    if (!isShortener(url) || !isSafeOpenUrl(url)) {
        done(url);
        return;
    }

    auto *nam = new QNetworkAccessManager(context);
    nam->setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
    QNetworkRequest req{QUrl(url)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setTransferTimeout(timeoutMs);
    req.setRawHeader("User-Agent", QByteArray("Lane/") + LANE_VERSION_STRING);
    req.setMaximumRedirectsAllowed(0);

    QNetworkReply *reply = nam->head(req);
    // The transfer timeout only counts silence; this bounds the whole request.
    // abort() still emits finished, with no Location to follow.
    QTimer::singleShot(timeoutMs, reply, &QNetworkReply::abort);
    QObject::connect(reply, &QNetworkReply::finished, context, [url, reply, done = std::move(done)] {
        const QString result = redirectLocationToCandidate(url, reply);
        reply->deleteLater();
        done(result.isEmpty() ? url : result);
    });
}

QString unshortenSync(const QString &url, int timeoutMs)
{
    QObject context;
    QEventLoop loop;
    QString result = url;
    bool finished = false;
    unshortenAsync(url, timeoutMs, &context, [&](const QString &expanded) {
        result = expanded;
        finished = true;
        loop.quit();
    });
    if (!finished) {
        loop.exec();
    }
    return result;
}

QString redirectLocationToCandidate(const QString &url, QNetworkReply *reply)
{
    QUrl loc = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
    if (!loc.isValid()) {
        loc = reply->header(QNetworkRequest::LocationHeader).toUrl();
    }
    if (!loc.isValid()) {
        const QByteArray raw = reply->rawHeader("Location");
        if (!raw.isEmpty() && !raw.contains('\0') && raw.size() < 4096) {
            loc = QUrl::fromEncoded(raw);
        }
    }
    if (!loc.isValid()) {
        return url;
    }
    if (loc.isRelative()) {
        loc = QUrl(url).resolved(loc);
    }
    const QString candidate = redirectCandidate(loc);
    if (isSafeOpenUrl(candidate) && !isPrivateOrLocalHost(hostOf(candidate))) {
        return sanitizedOpenUrl(candidate);
    }
    return url;
}

} // namespace Lane
