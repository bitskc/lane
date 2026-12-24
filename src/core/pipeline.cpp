#include "pipeline.h"

#include "urlutil.h"

#include <QByteArray>
#include <QRegularExpression>
#include <QSet>

namespace Lane
{

namespace
{

bool isBannedTrackingKey(const QString &decodedKey)
{
    // High-confidence unique tracking keys: the campaign-suite prefixes
    // below plus exactly what surveys of newsletter/social/ad-platform
    // links keep turning up. "ref" is intentionally absent; it is a real
    // functional parameter (GitHub/GitLab branch refs), not a tracker.
    // Keys the landing page itself reads belong in isIdentityKey() instead.
    static const QSet<QString> kExactBanned = {
        QStringLiteral("fbclid"),      QStringLiteral("gclid"),      QStringLiteral("gbraid"),
        QStringLiteral("wbraid"),      QStringLiteral("msclkid"),    QStringLiteral("twclid"),
        QStringLiteral("_ga"),         QStringLiteral("_gl"),        QStringLiteral("dclid"),
        QStringLiteral("yclid"),       QStringLiteral("ttclid"),     QStringLiteral("li_fat_id"),
        QStringLiteral("rb_clickid"),  QStringLiteral("s_cid"),      QStringLiteral("wickedid"),
        QStringLiteral("igshid"),
    };
    const QString lower = decodedKey.toLower();
    if (lower.startsWith(QLatin1String("utm_")) || lower.startsWith(QLatin1String("hsa_"))) {
        return true;
    }
    return kExactBanned.contains(lower);
}

// Newsletter keys that tell the landing page who the reader is: preference
// centres, unsubscribe pages and gated articles stop working without them.
// Dropped for matching, kept in the URL the browser opens.
bool isIdentityKey(const QString &decodedKey)
{
    static const QSet<QString> kIdentity = {
        QStringLiteral("mkt_tok"),    QStringLiteral("mc_eid"),      QStringLiteral("mc_cid"),
        QStringLiteral("_hsenc"),     QStringLiteral("_hsmi"),       QStringLiteral("oly_enc_id"),
        QStringLiteral("oly_anon_id"), QStringLiteral("vero_id"),
    };
    return kIdentity.contains(decodedKey.toLower());
}

bool isSiTrackedHost(const QString &host)
{
    static const QSet<QString> kSiHosts = {
        QStringLiteral("youtube.com"),
        QStringLiteral("youtu.be"),
        QStringLiteral("music.youtube.com"),
        QStringLiteral("open.spotify.com"),
    };
    return kSiHosts.contains(host);
}

} // namespace

QString stripTrackingParams(const QString &url, QStringList *removedKeys, bool keepIdentity)
{
    if (removedKeys) {
        removedKeys->clear();
    }

    // Scheme guard, read straight off the raw text (never through QUrl):
    // mailto:, file:, tel:, etc. pass through completely untouched.
    const int colonIdx = url.indexOf(QLatin1Char(':'));
    if (colonIdx <= 0) {
        return url;
    }
    const QString scheme = url.left(colonIdx).toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        return url;
    }

    // Locate '#' first so a '?' that only appears inside the fragment
    // (e.g. https://app/#/route?utm_source=x) is never mistaken for the
    // query start. The query must live between the ':' scheme and '#'.
    const int fragmentIdx = url.indexOf(QLatin1Char('#'), colonIdx);
    const int queryEnd = fragmentIdx < 0 ? url.size() : fragmentIdx;
    const int queryIdx = url.indexOf(QLatin1Char('?'), colonIdx);
    if (queryIdx < 0 || queryIdx >= queryEnd) {
        return url;
    }

    const QString prefix = url.left(queryIdx);
    const QString rawQuery = url.mid(queryIdx + 1, queryEnd - queryIdx - 1);
    const QString suffix = url.mid(queryEnd); // "" when there is no fragment

    // hostOf() is a read-only QUrl::fromUserInput() parse used purely to
    // decide the "si" host allowlist below; it never feeds back into the
    // reconstructed string, so it cannot corrupt anything.
    const bool siTracked = isSiTrackedHost(hostOf(url));

    // Split on '&' only: servers treat ';' as data, so "q=a;utm_source=b" is
    // one value and cutting it would change the page that opens.
    bool dropped = false;
    QStringList kept;
    for (const QString &segment : rawQuery.split(QLatin1Char('&'), Qt::SkipEmptyParts)) {
        const QString rawKey = segment.section(QLatin1Char('='), 0, 0);
        const QString decodedKey = QString::fromUtf8(QByteArray::fromPercentEncoding(rawKey.toUtf8()));
        const bool drop = isBannedTrackingKey(decodedKey)
            || (!keepIdentity && isIdentityKey(decodedKey))
            || (siTracked && decodedKey.compare(QLatin1String("si"), Qt::CaseInsensitive) == 0);
        if (!drop) {
            kept << segment;
            continue;
        }
        dropped = true;
        if (removedKeys) {
            *removedKeys << rawKey;
        }
    }

    if (!dropped) {
        return url; // no tracker removed: leave every byte alone
    }
    if (kept.isEmpty()) {
        return prefix + suffix; // dropped everything: remove the '?' too
    }
    return prefix + QLatin1Char('?') + kept.join(QLatin1Char('&')) + suffix;
}

Click runPipeline(const QString &rawUrl, const Config &config, const UnshortenFn &unshorten)
{
    Click click;
    click.originalUrl = normalizeInput(rawUrl);
    QString working = click.originalUrl;

    if (config.unwrapO365) {
        working = unwrapO365(working);
    }
    const bool unwrapped = working != click.originalUrl;

    if (config.unshorten && unshorten) {
        static constexpr int kMaxUnshortenHops = 4;
        QSet<QString> visited;
        for (int hop = 0; hop < kMaxUnshortenHops; ++hop) {
            if (!isShortener(working) || !isSafeOpenUrl(working)) {
                break;
            }
            if (visited.contains(working)) {
                // Redirect loop: A -> B -> A. Stop where we are rather than spin.
                break;
            }
            visited.insert(working);
            const QString expanded = unshorten(working);
            if (expanded == working || !isSafeOpenUrl(expanded) || isPrivateOrLocalHost(hostOf(expanded))) {
                break;
            }
            working = expanded;
            click.expanded = true;
        }
    }

    const QString beforeRewrites = working;
    for (const auto &sub : config.substitutions) {
        if (sub.find.isEmpty() || sub.find.size() > 128) {
            continue;
        }
        if (sub.regex) {
            const QRegularExpression re(boundedPattern(sub.find));
            if (re.isValid()) {
                working.replace(re, sub.replace);
            }
        } else {
            working.replace(sub.find, sub.replace, Qt::CaseInsensitive);
        }
    }

    // The cleaner is byte-exact (only dropped segments change), so the
    // browser gets a clean URL too, minus the identity keys the page may
    // need. An O365 wrapper still opens as the untouched original below
    // unless openUnwrapped is set.
    if (config.stripTrackingParams) {
        click.matchUrl = stripTrackingParams(working, &click.removedTrackingParams);
    } else {
        click.matchUrl = working;
    }

    const bool wrapped = isO365Wrapper(click.originalUrl);
    if (wrapped && !config.openUnwrapped) {
        click.openUrl = click.originalUrl;
        click.editUrl = click.originalUrl;
        click.expanded = false;
    } else {
        QStringList removed;
        click.openUrl = config.stripTrackingParams ? stripTrackingParams(working, &removed, true) : working;
        click.removedFromOpen = removed.size();
        click.editUrl = config.stripTrackingParams ? stripTrackingParams(beforeRewrites, &removed, true)
                                                   : beforeRewrites;
        click.unwrapped = unwrapped;
    }

    click.host = hostOf(click.matchUrl);
    click.path = pathOf(click.matchUrl);
    return click;
}

QString linkChangeSummary(const Click &click)
{
    QStringList changes;
    if (click.unwrapped) {
        changes << QStringLiteral("unwrapped Outlook link");
    }
    if (click.expanded) {
        changes << QStringLiteral("expanded short link");
    }
    if (click.removedFromOpen > 0) {
        changes << (click.removedFromOpen == 1
                        ? QStringLiteral("removed 1 tracking parameter")
                        : QStringLiteral("removed %1 tracking parameters").arg(click.removedFromOpen));
    }
    QString line = changes.join(QStringLiteral(", "));
    if (!line.isEmpty()) {
        line[0] = line.at(0).toUpper();
    }
    return line;
}

} // namespace Lane
