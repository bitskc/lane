#include "hurlimport.h"

#include "config.h"
#include "launcher.h"
#include "urlutil.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QUuid>

#include <algorithm>

namespace Lane
{

namespace
{

QString pathKey(const QString &path)
{
    return QDir::cleanPath(QString(path).replace(QLatin1Char('\\'), QLatin1Char('/'))).toLower();
}

// Hurl takes the path from the registry's icon value, which may be quoted.
QString unquoted(QString path)
{
    path = path.trimmed();
    if (path.size() > 1 && path.startsWith(QLatin1Char('"')) && path.endsWith(QLatin1Char('"'))) {
        path = path.mid(1, path.size() - 2);
    }
    return path;
}

QJsonObject byId(const QJsonArray &array, const QString &id)
{
    for (const QJsonValue value : array) {
        const QJsonObject o = value.toObject();
        if (!id.isEmpty() && o[QStringLiteral("Id")].toString().compare(id, Qt::CaseInsensitive) == 0) {
            return o;
        }
    }
    return {};
}

// The destination Lane already has for "this program with these arguments":
// only plain, profile and private launches. Anything else returns nullptr.
const Target *discovered(const QList<Target> &targets, const QString &exe, const QStringList &args)
{
    static const QStringList privateFlags{QStringLiteral("--incognito"), QStringLiteral("--inprivate"),
                                          QStringLiteral("--private"), QStringLiteral("--private-window"),
                                          QStringLiteral("-private-window"), QStringLiteral("-private")};
    QString directory; // Chromium --profile-directory
    QString profile;   // Firefox -P name or --profile path
    bool incognito = false;
    for (int i = 0; i < args.size(); ++i) {
        const QString &a = args.at(i);
        if (a == QLatin1String("%URL%")) {
            continue;
        }
        if (privateFlags.contains(a)) {
            incognito = true;
        } else if (a.startsWith(QLatin1String("--profile-directory="))) {
            directory = a;
        } else if ((a == QLatin1String("-P") || a == QLatin1String("-profile") || a == QLatin1String("--profile"))
                   && i + 1 < args.size()) {
            profile = args.at(++i);
        } else {
            return nullptr;
        }
    }
    auto sameProgram = [&](const Target &t) {
        return t.kind == Kind::BrowserProfile && t.containerName.isEmpty() && pathKey(t.exec) == pathKey(exe);
    };
    const auto normal = std::find_if(targets.begin(), targets.end(), [&](const Target &t) {
        if (!sameProgram(t) || t.incognito) {
            return false;
        }
        if (!directory.isEmpty()) {
            return t.args.contains(directory);
        }
        if (!profile.isEmpty()) {
            return t.profileKey == profile || pathKey(t.profileDir) == pathKey(profile);
        }
        return t.isBrowserDefault;
    });
    if (normal == targets.end()) {
        return nullptr;
    }
    if (!incognito) {
        return &*normal;
    }
    const auto priv = std::find_if(targets.begin(), targets.end(), [&](const Target &t) {
        return sameProgram(t) && t.incognito && t.profileDir == normal->profileDir;
    });
    return priv == targets.end() ? nullptr : &*priv;
}

// Sets pattern, scope and regex so that Lane matches what Hurl matched.
bool toLanePattern(const QString &stored, Rule *rule)
{
    const bool prefixed = stored.size() >= 2 && stored.at(1) == QLatin1Char('$')
        && QStringLiteral("drs").contains(stored.at(0));
    const QChar mode = prefixed ? stored.at(0) : QLatin1Char('s');
    const QString content = prefixed ? stored.mid(2) : stored;
    if (content.trimmed().isEmpty()) {
        return false;
    }
    static const QRegularExpression special(QStringLiteral(R"(([\\^$.|?*+()\[\]{}]))"));
    auto literal = [](QString s) { return s.replace(special, QStringLiteral(R"(\\1)")); };
    rule->regex = true;
    rule->scope = mode == QLatin1Char('d') ? MatchScope::Domain : MatchScope::Any;
    if (mode == QLatin1Char('d')) {
        // Lane anchors a regex to the whole host and ignores case, as Hurl does.
        rule->pattern = content.startsWith(QLatin1String("*."))
            ? QString(QStringLiteral(R"((.*\.)?)") + literal(content.mid(2)))
            : literal(content);
    } else if (mode == QLatin1Char('s')) {
        rule->pattern = QString(QStringLiteral("(?-i)") + literal(content)); // whole URL, case matters
    } else {
        // Hurl finds a regex anywhere in the URL and case matters.
        if (!QRegularExpression(content).isValid()) {
            return false;
        }
        rule->pattern = QString(QStringLiteral("(?-i).*(?:") + content + QStringLiteral(").*"));
    }
    return rule->pattern.size() <= 128; // ruleMatches() ignores longer ones
}

} // namespace

HurlImport readHurlImport(const QString &path, const Config &current, const QList<Target> &targets)
{
    HurlImport result;
    QFile f(path);
    // isFile(): reading a pipe or device could block forever.
    if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly)) {
        return result;
    }
    QByteArray raw = f.read(1024 * 1024 + 1);
    if (raw.size() > 1024 * 1024) {
        return result;
    }
    if (raw.startsWith("\xef\xbb\xbf")) {
        raw.remove(0, 3);
    }
    const QJsonObject o = QJsonDocument::fromJson(raw).object();
    if (!o[QStringLiteral("Browsers")].isArray()) {
        return result;
    }
    result.recognised = true;
    const QJsonArray browsers = o[QStringLiteral("Browsers")].toArray();
    const bool matching = o[QStringLiteral("AppSettings")].toObject()[QStringLiteral("RuleMatching")].toBool();

    QStringList added;
    QStringList commands;
    QStringList skipped;
    int already = 0;
    QList<Target> known = targets;
    known += current.customTargets;

    for (const QJsonValue value : o[QStringLiteral("Rulesets")].toArray()) {
        const QJsonObject set = value.toObject();
        const QString title = set[QStringLiteral("RulesetName")].toString();
        const QJsonArray patterns = set[QStringLiteral("Rules")].toArray();
        auto skip = [&](const QString &what, const QString &why) {
            skipped << QString(visibleText(title.isEmpty() ? what : title + QStringLiteral(": ") + what)
                               + QStringLiteral(" (") + why + QLatin1Char(')'));
        };
        auto skipAll = [&](const QString &why) {
            for (const QJsonValue pattern : patterns) {
                skip(pattern.toString(), why);
            }
        };

        const QJsonObject browser = byId(browsers, set[QStringLiteral("BrowserId")].toString());
        if (browser.isEmpty()) {
            skipAll(QStringLiteral("its browser is not in the file"));
            continue;
        }
        QString launchArgs = browser[QStringLiteral("LaunchArgs")].toString();
        QString name = browser[QStringLiteral("Name")].toString();
        const QString alternateId = set[QStringLiteral("AlternateLaunchId")].toString();
        if (!alternateId.isEmpty()) {
            const QJsonObject alternate = byId(browser[QStringLiteral("AlternateLaunches")].toArray(), alternateId);
            if (alternate.isEmpty()) {
                skipAll(QStringLiteral("its alternate launch is not in the file"));
                continue;
            }
            launchArgs = alternate[QStringLiteral("LaunchArgs")].toString();
            name = QString(name + QStringLiteral(" · ") + alternate[QStringLiteral("ItemName")].toString());
        }
        const QString exe = unquoted(browser[QStringLiteral("ExePath")].toString());
        QStringList args = QProcess::splitCommand(launchArgs);

        Target target;
        QString refused;
        const Target *found = discovered(known, exe, args);
        if (found) {
            target = *found;
        } else if (QString(exe).replace(QLatin1Char('\\'), QLatin1Char('/')).startsWith(QLatin1String("//"))) {
            // Merely looking at a network path makes Windows connect to it.
            refused = QStringLiteral("its program is on a network path");
        } else {
            QString error;
            const QString command = QString(QLatin1Char('"') + exe + QLatin1Char('"'));
            if (parseCustomCommand(command, &target, &error)) {
                // Without %URL%, Hurl puts the link first.
                const bool placed = launchArgs.contains(QLatin1String("%URL%"));
                for (QString &a : args) {
                    a.replace(QLatin1String("%URL%"), QLatin1String("$url"));
                }
                if (!placed) {
                    args.prepend(QStringLiteral("$url"));
                }
                target.args = args;
                const auto same = std::find_if(known.begin(), known.end(), [&](const Target &t) {
                    return t.kind == Kind::Custom && pathKey(t.exec) == pathKey(target.exec) && t.args == target.args;
                });
                if (same != known.end()) {
                    target = *same;
                } else {
                    target.id = QStringLiteral("custom:") + QUuid::createUuid().toString(QUuid::WithoutBraces);
                    target.name = name.isEmpty() ? QFileInfo(exe).completeBaseName() : name;
                    target.subtitle = QStringLiteral("App");
                }
            } else {
                refused = error;
            }
        }

        for (const QJsonValue pattern : patterns) {
            const QString stored = pattern.toString();
            if (!refused.isEmpty()) {
                skip(stored, refused);
                continue;
            }
            Rule rule;
            if (!toLanePattern(stored, &rule)) {
                skip(stored, QStringLiteral("Lane cannot read this pattern, or it is too long"));
                continue;
            }
            rule.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            rule.targetId = target.id;
            rule.enabled = matching;
            const auto duplicate = [&](const Rule &r) {
                return r.pattern == rule.pattern && r.scope == rule.scope && r.regex == rule.regex
                    && r.targetId == rule.targetId;
            };
            if (std::any_of(current.rules.begin(), current.rules.end(), duplicate)
                || std::any_of(result.rules.begin(), result.rules.end(), duplicate)) {
                ++already;
                continue;
            }
            result.rules << rule;
            added << QStringLiteral("%1 opens in %2").arg(visibleText(stored), visibleText(target.displayName()));
            if (target.kind == Kind::Custom && !found
                && std::none_of(known.begin(), known.end(), [&](const Target &t) { return t.id == target.id; })) {
                QStringList command{quotedArg(target.exec)};
                for (const QString &arg : std::as_const(target.args)) {
                    command << quotedArg(arg);
                }
                commands << QStringLiteral("%1: %2").arg(visibleText(target.name), command.join(QLatin1Char(' ')));
                result.customTargets << target;
                known << target;
            }
        }
    }

    QStringList lines{QStringLiteral("This is a Hurl settings file. Its rules are added after yours; nothing of yours "
                                     "is replaced. Hurl's other settings are not imported."),
                      QString(), QStringLiteral("Rules to add: %1.").arg(result.rules.size())};
    lines << added;
    if (!matching && !result.rules.isEmpty()) {
        lines << QStringLiteral("Rule matching is off in Hurl, so these rules are added switched off.");
    }
    if (!commands.isEmpty()) {
        lines << QString() << QStringLiteral("These new destinations run programs. Only import them if you trust the file:")
              << commands;
    }
    if (already > 0) {
        lines << QString() << QStringLiteral("Already in Lane: %1.").arg(already);
    }
    if (!skipped.isEmpty()) {
        lines << QString() << QStringLiteral("Not imported:") << skipped;
    }
    result.summary = lines.join(QLatin1Char('\n'));
    return result;
}

} // namespace Lane
