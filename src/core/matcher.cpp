#include "matcher.h"

#include <QDebug>

#include "urlutil.h"

#include <QRegularExpression>

namespace Lane
{

static QString haystack(const Rule &rule, const Click &click)
{
    switch (rule.location) {
    case MatchLocation::WindowTitle:
        return click.windowTitle;
    case MatchLocation::ProcessName:
        return click.processName;
    case MatchLocation::Url:
        break;
    }

    if (rule.scope == MatchScope::Domain) {
        return hostOf(click.matchUrl);
    }
    if (rule.scope == MatchScope::Path) {
        return pathOf(click.matchUrl);
    }
    return click.matchUrl;
}

bool ruleActivityMatches(const Rule &rule, const QString &currentActivityId, const QString &currentActivityName)
{
    const QString wanted = rule.activity.trimmed();
    if (wanted.isEmpty() || currentActivityId.isEmpty()) {
        return true;
    }
    return wanted.compare(currentActivityId, Qt::CaseInsensitive) == 0
        || (!currentActivityName.isEmpty() && wanted.compare(currentActivityName, Qt::CaseInsensitive) == 0);
}

QString senderFromParent(const QString &parentExe, quint64 parentStarted, quint64 childStarted)
{
    // A parent that started after its child is a new process with a reused id.
    if (parentStarted == 0 || childStarted == 0 || parentStarted > childStarted) {
        return {};
    }
    const QString name = parentExe.mid(std::max(parentExe.lastIndexOf(QLatin1Char('\\')),
                                                parentExe.lastIndexOf(QLatin1Char('/'))) + 1);
    // These start programs on somebody else's behalf, so who sent the link is unknown.
    static const QStringList intermediaries{
        QStringLiteral("applicationframehost"), QStringLiteral("cmd"),           QStringLiteral("conhost"),
        QStringLiteral("cscript"),              QStringLiteral("dllhost"),       QStringLiteral("explorer"),
        QStringLiteral("lane"),                 QStringLiteral("msedgewebview2"), QStringLiteral("openwith"),
        QStringLiteral("powershell"),           QStringLiteral("pwsh"),          QStringLiteral("rundll32"),
        QStringLiteral("runtimebroker"),        QStringLiteral("services"),      QStringLiteral("sihost"),
        QStringLiteral("svchost"),              QStringLiteral("windowsterminal"), QStringLiteral("wscript"),
    };
    const QString base = name.toLower();
    return intermediaries.contains(base.endsWith(QLatin1String(".exe")) ? base.chopped(4) : base) ? QString() : name;
}

static bool plainMatches(const QString &input, const QString &pattern)
{
    return input.contains(pattern, Qt::CaseInsensitive);
}

static QRegularExpression ruleRegex(const QString &pattern)
{
    return QRegularExpression(boundedPattern(QRegularExpression::anchoredPattern(pattern)),
                              QRegularExpression::CaseInsensitiveOption);
}

bool regexUsable(const QString &pattern)
{
    const QString trimmed = pattern.trimmed();
    return trimmed.size() <= 128 && ruleRegex(trimmed).isValid();
}

static bool isDottedDomain(const QString &pattern)
{
    return pattern.contains(QLatin1Char('.')) && !pattern.startsWith(QLatin1Char('.'))
        && !pattern.endsWith(QLatin1Char('.'));
}

// A domain with a dot in it names whole labels, so "x.com" is not inside
// "dropbox.com". Anything else is a piece of the name.
static bool domainMatches(const QString &host, const QString &pattern)
{
    if (!isDottedDomain(pattern)) {
        return plainMatches(host, pattern);
    }
    for (qsizetype at = host.indexOf(pattern, 0, Qt::CaseInsensitive); at >= 0;
         at = host.indexOf(pattern, at + 1, Qt::CaseInsensitive)) {
        const qsizetype end = at + pattern.size();
        if ((at == 0 || host.at(at - 1) == QLatin1Char('.')) && (end == host.size() || host.at(end) == QLatin1Char('.'))) {
            return true;
        }
    }
    return false;
}

// "github.com/bitskc", or a pasted address: that host (or a subdomain of it)
// and the path from there on, whole segments only.
static bool addressMatches(const QString &address, const QString &url)
{
    const ParsedUrl want = parseUrl(QStringLiteral("https://") + address);
    const ParsedUrl got = parseUrl(url);
    if (!want.valid || !got.valid
        || (got.host != want.host && !got.host.endsWith(QLatin1Char('.') + want.host))
        || (want.url.port() != -1 && want.url.port() != got.url.port())) {
        return false;
    }
    if (!pathWithinPrefix(got.path, want.path, Qt::CaseInsensitive)) {
        return false;
    }
    if (want.query.isEmpty()) {
        return true;
    }
    // With a query the path must be that page itself.
    return pathWithinPrefix(want.path, got.path, Qt::CaseInsensitive)
        && QString(got.query + QLatin1Char('&')).startsWith(want.query + QLatin1Char('&'), Qt::CaseInsensitive);
}

// What a plain Domain or Path pattern means as an address. text is empty when it
// is only a piece to look for. strict: it is not also looked for as a piece.
struct Address {
    QString text;
    bool strict = false;
};

static Address addressOf(const Rule &rule)
{
    if (rule.regex || rule.location != MatchLocation::Url || rule.scope == MatchScope::Any) {
        return {};
    }
    static const QRegularExpression scheme(QStringLiteral("^https?://"), QRegularExpression::CaseInsensitiveOption);
    const QString pattern = rule.pattern.trimmed();
    QString address = pattern;
    address.remove(scheme);
    const bool pasted = address.size() != pattern.size();
    const qsizetype slash = address.indexOf(QLatin1Char('/'));
    if (!pasted && slash <= 0) {
        return {};
    }
    // "docs/api" has no host to speak of: it is still also a piece of a path.
    const QString first = address.left(slash);
    return {address, pasted || first.contains(QLatin1Char('.')) || first.contains(QLatin1Char(':'))};
}

// An empty, oversized or broken pattern matches nothing.
static bool patternUsable(const Rule &rule)
{
    const QString pattern = rule.pattern.trimmed();
    return !pattern.isEmpty() && (rule.regex ? regexUsable(pattern) : pattern.size() <= 256);
}

bool ruleCovers(const Rule &upper, const Rule &lower)
{
    if (upper.location != MatchLocation::Url || lower.location != MatchLocation::Url || upper.scope != lower.scope
        || upper.regex != lower.regex || !patternUsable(upper) || !patternUsable(lower)) {
        return false;
    }
    const QString above = upper.pattern.trimmed();
    const QString below = lower.pattern.trimmed();
    if (upper.regex) {
        return above == below;
    }
    if (above.compare(below, Qt::CaseInsensitive) == 0) {
        return true;
    }
    if (upper.scope == MatchScope::Any) {
        return plainMatches(below, above);
    }
    const Address high = addressOf(upper);
    const Address low = addressOf(lower);
    if (!high.text.isEmpty()) {
        // Only a narrower address is certainly inside an address.
        return high.strict && low.strict && addressMatches(high.text, QStringLiteral("https://") + low.text);
    }
    const bool domain = upper.scope == MatchScope::Domain;
    if (!low.text.isEmpty()) {
        // Every host of the address below has its host in it.
        return domain && low.strict && domainMatches(parseUrl(QStringLiteral("https://") + low.text).host, above);
    }
    if (domain && isDottedDomain(above)) {
        return isDottedDomain(below) && domainMatches(below, above);
    }
    return plainMatches(below, above);
}

bool ruleMatches(const Rule &rule, const Click &click)
{
    if (!rule.enabled || !patternUsable(rule)) {
        return false;
    }
    if (!ruleActivityMatches(rule, click.activityId, click.activityName)) {
        return false;
    }
    if (rule.location == MatchLocation::WindowTitle) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            qWarning() << "Lane: rule" << rule.id
                       << "matches a window title, which Lane cannot see";
        }
    }
    const QString pattern = rule.pattern.trimmed();
    if (rule.regex ? !regexUsable(pattern) : pattern.size() > 256) {
        return false;
    }
    const Address address = addressOf(rule);
    if (!address.text.isEmpty()) {
        if (addressMatches(address.text, click.matchUrl)) {
            return true;
        }
        if (address.strict) {
            return false;
        }
    }
    const QString input = haystack(rule, click).trimmed();
    if (input.isEmpty()) {
        return false;
    }
    if (rule.regex) {
        return ruleRegex(pattern).match(input).hasMatch();
    }
    return rule.location == MatchLocation::Url && rule.scope == MatchScope::Domain ? domainMatches(input, pattern)
                                                                              : plainMatches(input, pattern);
}

} // namespace Lane
