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

bool ruleMatches(const Rule &rule, const Click &click)
{
    if (!rule.enabled || rule.pattern.trimmed().isEmpty()) {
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
    if (pattern.size() > (rule.regex ? 128 : 256)) {
        return false;
    }
    const QString input = haystack(rule, click).trimmed();
    if (input.isEmpty()) {
        return false;
    }
    if (rule.regex) {
        QRegularExpression re(boundedPattern(QRegularExpression::anchoredPattern(pattern)),
                              QRegularExpression::CaseInsensitiveOption);
        if (!re.isValid()) {
            return false;
        }
        return re.match(input).hasMatch();
    }
    return input.contains(pattern, Qt::CaseInsensitive);
}

} // namespace Lane
