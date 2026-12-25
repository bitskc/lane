#include "config.h"

#include "launcher.h"
#include "router.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QFileInfo>
#include <QHash>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace Lane
{

QString pickerPolicyToString(PickerPolicy p)
{
    switch (p) {
    case PickerPolicy::Always:
        return QStringLiteral("always");
    case PickerPolicy::Conflict:
        return QStringLiteral("conflict");
    case PickerPolicy::Never:
        return QStringLiteral("never");
    case PickerPolicy::NoRule:
        break;
    }
    return QStringLiteral("no-rule");
}

PickerPolicy pickerPolicyFromString(const QString &s)
{
    if (s == QLatin1String("always")) {
        return PickerPolicy::Always;
    }
    if (s == QLatin1String("conflict")) {
        return PickerPolicy::Conflict;
    }
    if (s == QLatin1String("never")) {
        return PickerPolicy::Never;
    }
    return PickerPolicy::NoRule;
}

QString scopeToString(MatchScope s)
{
    switch (s) {
    case MatchScope::Domain:
        return QStringLiteral("domain");
    case MatchScope::Path:
        return QStringLiteral("path");
    case MatchScope::Any:
        break;
    }
    return QStringLiteral("any");
}

MatchScope scopeFromString(const QString &s)
{
    if (s == QLatin1String("domain")) {
        return MatchScope::Domain;
    }
    if (s == QLatin1String("path")) {
        return MatchScope::Path;
    }
    return MatchScope::Any;
}

QString locationToString(MatchLocation l)
{
    switch (l) {
    case MatchLocation::WindowTitle:
        return QStringLiteral("title");
    case MatchLocation::ProcessName:
        return QStringLiteral("process");
    case MatchLocation::Url:
        break;
    }
    return QStringLiteral("url");
}

MatchLocation locationFromString(const QString &s)
{
    if (s == QLatin1String("title")) {
        return MatchLocation::WindowTitle;
    }
    if (s == QLatin1String("process")) {
        return MatchLocation::ProcessName;
    }
    return MatchLocation::Url;
}

static QJsonObject targetToJson(const Target &t)
{
    QJsonObject o;
    o[QStringLiteral("id")] = t.id;
    o[QStringLiteral("name")] = t.name;
    o[QStringLiteral("browserName")] = t.browserName;
    o[QStringLiteral("exec")] = t.exec;
    o[QStringLiteral("args")] = QJsonArray::fromStringList(t.args);
    o[QStringLiteral("icon")] = t.icon;
    o[QStringLiteral("kind")] = kindName(t.kind);
    return o;
}

static bool targetFromJson(const QJsonObject &o, Target *out)
{
    Target t;
    t.id = o[QStringLiteral("id")].toString();
    t.name = o[QStringLiteral("name")].toString();
    t.browserName = o[QStringLiteral("browserName")].toString();
    t.exec = o[QStringLiteral("exec")].toString();
    t.icon = o[QStringLiteral("icon")].toString();
    t.kind = Kind::Custom;
    t.engine = Engine::Generic;
    const auto args = o[QStringLiteral("args")].toArray();
    for (const auto &a : args) {
        t.args << a.toString();
    }
    if (t.id.isEmpty()) {
        t.id = QStringLiteral("custom:") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    // isBlockedInterpreter() alone catches a literal blocked name, which
    // also covers a relative exec that is not resolvable on this machine
    // right now but plainly would be one if it were (keeps existing
    // behavior for a hand-typed "python3" etc. regardless of PATH). When
    // exec does resolve to a real file, additionally walk any symlink
    // chain: a customTargets entry can otherwise name an innocuous
    // absolute path that is itself a symlink to a blocked interpreter,
    // which launchTarget() would only catch at the moment of exec (see
    // launcher.cpp). Rejecting it here means it never even reaches the
    // picker. An exec that simply does not resolve to anything right now
    // (not installed yet, temporarily unmounted path, ...) is left in
    // place rather than dropped: launchTarget() will refuse to launch it
    // for the same reason, so there is no window where it can run
    // anything unverified, and dropping it here would permanently lose
    // the entry from config.json on the next save.
    bool blocked = isBlockedInterpreter(t.exec);
    if (!blocked) {
        const QString resolved = resolveExecutable(t.exec);
        if (!resolved.isEmpty()) {
#ifdef Q_OS_MACOS
            // Same rule set launchTarget() enforces on macOS: open,
            // osascript, directories and .app paths are refused there, so
            // keeping such an entry would only strand it in the picker.
            blocked = isBlockedInterpreterChainMac(resolved);
#else
            blocked = isBlockedInterpreterChain(resolved);
#endif
        }
    }
    if (blocked) {
        qWarning() << "Lane: ignoring customTargets entry" << t.id
                   << "because its exec is a blocked shell/interpreter, directly or via a symlink:" << t.exec;
        return false;
    }
    t.subtitle = t.browserName.isEmpty() ? QStringLiteral("App") : t.browserName;
    *out = t;
    return true;
}

// Generic: on Windows ConfigLocation also contains the application name, which
// is not set yet when migrateLegacyConfig() runs. Elsewhere both are the same.
QString defaultConfigPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/lane/config.json");
}

static QString legacyConfigPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/tern/config.json");
}

void migrateLegacyConfig(const QString &oldPath, const QString &newPath)
{
    if (QFile::exists(newPath)) {
        // The current location already has a file, whether from a previous
        // migration or a fresh save. Never overwrite it: this is what makes
        // the migration safe to run on every startup.
        return;
    }
    if (!QFile::exists(oldPath)) {
        return;
    }
    const QString newDir = QFileInfo(newPath).absolutePath();
    if (!QDir().mkpath(newDir)) {
        qWarning() << "Lane: could not create config directory for migration:" << newDir;
        return;
    }
    // Copy, never move or rename: the legacy file at ~/.config/tern is left
    // byte-for-byte intact no matter what happens here, so a failed or
    // partial migration can never lose the user's rules, remembered
    // destinations, aliases, or target order.
    if (QFile::copy(oldPath, newPath)) {
        qInfo() << "Lane: migrated config from" << oldPath << "to" << newPath;
    } else {
        qWarning() << "Lane: failed to migrate config from" << oldPath << "to" << newPath
                   << "- starting fresh at the new location instead";
    }
}

void migrateLegacyConfig()
{
    migrateLegacyConfig(legacyConfigPath(), defaultConfigPath());
}

// Top-level keys and their JSON types: b bool, n number, s string, S strings,
// M object of strings, O objects.
static const QHash<QString, char> &keyTypes()
{
    static const QHash<QString, char> types = {
        {QStringLiteral("version"), 'n'},          {QStringLiteral("pickerPolicy"), 's'},
        {QStringLiteral("closeOnFocusLoss"), 'b'}, {QStringLiteral("showUrl"), 'b'},
        {QStringLiteral("toast"), 'b'},            {QStringLiteral("unwrapO365"), 'b'},
        {QStringLiteral("unshorten"), 'b'},        {QStringLiteral("openUnwrapped"), 'b'},
        {QStringLiteral("preferPwa"), 'b'},        {QStringLiteral("holdAutoOpen"), 'b'},
        {QStringLiteral("holdMs"), 'n'},           {QStringLiteral("autostart"), 'b'},
        {QStringLiteral("defaultTargetId"), 's'},  {QStringLiteral("hiddenTargetIds"), 'S'},
        {QStringLiteral("hiddenBrowsers"), 'S'},   {QStringLiteral("targetOrder"), 'S'},
        {QStringLiteral("targetAliases"), 'M'},    {QStringLiteral("remembered"), 'M'},
        {QStringLiteral("rules"), 'O'},            {QStringLiteral("customTargets"), 'O'},
        {QStringLiteral("substitutions"), 'O'},    {QStringLiteral("stripTrackingParams"), 'b'},
        {QStringLiteral("activityRoutingEnabled"), 'b'}, {QStringLiteral("activityDefaults"), 'M'},
        {QStringLiteral("watchdogEnabled"), 'b'},
        {QStringLiteral("firstRunSteps"), 'S'},      {QStringLiteral("recentLinks"), 'b'},
    };
    return types;
}

static QStringList unknownKeys(const QJsonObject &o)
{
    QStringList unknown;
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (!keyTypes().contains(it.key())) {
            unknown << it.key();
        }
    }
    return unknown;
}

static Config configFromJson(const QJsonObject &o)
{
    Config c;
    c.version = o[QStringLiteral("version")].toInt(1);
    c.pickerPolicy = pickerPolicyFromString(o[QStringLiteral("pickerPolicy")].toString());
    c.closeOnFocusLoss = o[QStringLiteral("closeOnFocusLoss")].toBool(true);
    c.showUrl = o[QStringLiteral("showUrl")].toBool(true);
    c.recentLinks = o[QStringLiteral("recentLinks")].toBool(true);
    c.toast = o[QStringLiteral("toast")].toBool(true);
    c.unwrapO365 = o[QStringLiteral("unwrapO365")].toBool(true);
    c.unshorten = o[QStringLiteral("unshorten")].toBool(true);
    c.stripTrackingParams = o[QStringLiteral("stripTrackingParams")].toBool(true);
    c.watchdogEnabled = o[QStringLiteral("watchdogEnabled")].toBool(true);
    c.openUnwrapped = o[QStringLiteral("openUnwrapped")].toBool(false);
    c.preferPwa = o[QStringLiteral("preferPwa")].toBool(true);
    c.holdAutoOpen = o[QStringLiteral("holdAutoOpen")].toBool(false);
    // Same range as the schema and Controller::setHoldMs().
    c.holdMs = qBound(400, o[QStringLiteral("holdMs")].toInt(1600), 5000);
    c.autostart = o[QStringLiteral("autostart")].toBool(false);
    c.defaultTargetId = o[QStringLiteral("defaultTargetId")].toString();
    c.activityRoutingEnabled = o[QStringLiteral("activityRoutingEnabled")].toBool(false);

    const auto activityDefaults = o[QStringLiteral("activityDefaults")].toObject();
    for (auto it = activityDefaults.begin(); it != activityDefaults.end(); ++it) {
        c.activityDefaults.insert(it.key(), it.value().toString());
    }

    for (const auto &v : o[QStringLiteral("hiddenTargetIds")].toArray()) {
        c.hiddenTargetIds << v.toString();
    }
    for (const auto &v : o[QStringLiteral("hiddenBrowsers")].toArray()) {
        c.hiddenBrowsers << v.toString();
    }
    if (o.contains(QStringLiteral("firstRunSteps"))) {
        c.firstRunSteps = o[QStringLiteral("firstRunSteps")].toVariant().toStringList();
    }
    for (const auto &v : o[QStringLiteral("targetOrder")].toArray()) {
        c.targetOrder << v.toString();
    }
    const auto aliases = o[QStringLiteral("targetAliases")].toObject();
    for (auto it = aliases.begin(); it != aliases.end(); ++it) {
        c.targetAliases.insert(it.key(), it.value().toString());
    }

    const auto remembered = o[QStringLiteral("remembered")].toObject();
    for (auto it = remembered.begin(); it != remembered.end(); ++it) {
        c.remembered.insert(it.key(), it.value().toString());
    }

    for (const auto &v : o[QStringLiteral("rules")].toArray()) {
        const auto r = v.toObject();
        Rule rule;
        rule.id = r[QStringLiteral("id")].toString();
        if (rule.id.isEmpty()) {
            rule.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        }
        rule.pattern = r[QStringLiteral("pattern")].toString();
        rule.scope = scopeFromString(r[QStringLiteral("scope")].toString());
        rule.location = locationFromString(r[QStringLiteral("location")].toString());
        rule.regex = r[QStringLiteral("regex")].toBool(false);
        rule.targetId = r[QStringLiteral("targetId")].toString();
        rule.enabled = r[QStringLiteral("enabled")].toBool(true);
        rule.activity = r[QStringLiteral("activity")].toString();
        c.rules.append(rule);
    }

    for (const auto &v : o[QStringLiteral("customTargets")].toArray()) {
        Target t;
        if (targetFromJson(v.toObject(), &t)) {
            c.customTargets.append(t);
        } else {
            c.refusedTargets.append(v);
        }
    }

    for (const auto &v : o[QStringLiteral("substitutions")].toArray()) {
        const auto s = v.toObject();
        Substitution sub;
        sub.find = s[QStringLiteral("find")].toString();
        sub.replace = s[QStringLiteral("replace")].toString();
        sub.regex = s[QStringLiteral("regex")].toBool(false);
        c.substitutions.append(sub);
    }
    return c;
}

static bool hasType(const QJsonValue &v, char type)
{
    const auto all = [](const auto &items, auto check) {
        for (const QJsonValue item : items) {
            if (!check(item)) {
                return false;
            }
        }
        return true;
    };
    const auto isString = [](const QJsonValue &i) { return i.isString(); };
    switch (type) {
    case 'b':
        return v.isBool();
    case 'n':
        return v.isDouble();
    case 's':
        return v.isString();
    case 'S':
        return v.isArray() && all(v.toArray(), isString);
    case 'M':
        return v.isObject() && all(v.toObject(), isString);
    case 'O':
        return v.isArray() && all(v.toArray(), [](const QJsonValue &i) { return i.isObject(); });
    }
    return false;
}

// The first value of the wrong type, as "key" or "key.field"; empty when fine.
static QString wrongType(const QJsonObject &o)
{
    static const QHash<QString, char> entryTypes = {
        {QStringLiteral("id"), 's'},      {QStringLiteral("pattern"), 's'},  {QStringLiteral("scope"), 's'},
        {QStringLiteral("location"), 's'}, {QStringLiteral("targetId"), 's'}, {QStringLiteral("activity"), 's'},
        {QStringLiteral("regex"), 'b'},   {QStringLiteral("enabled"), 'b'},  {QStringLiteral("name"), 's'},
        {QStringLiteral("browserName"), 's'}, {QStringLiteral("exec"), 's'}, {QStringLiteral("icon"), 's'},
        {QStringLiteral("kind"), 's'},    {QStringLiteral("args"), 'S'},     {QStringLiteral("find"), 's'},
        {QStringLiteral("replace"), 's'},
    };
    for (auto it = o.begin(); it != o.end(); ++it) {
        const char type = keyTypes().value(it.key(), 0);
        if (!type) {
            continue;
        }
        if (!hasType(it.value(), type)) {
            return it.key();
        }
        if (type == 'O') {
            for (const QJsonValue entry : it.value().toArray()) {
                const QJsonObject fields = entry.toObject();
                for (auto f = fields.begin(); f != fields.end(); ++f) {
                    const char fieldType = entryTypes.value(f.key(), 0);
                    if (fieldType && !hasType(f.value(), fieldType)) {
                        return QString(it.key() + QLatin1Char('.') + f.key());
                    }
                }
            }
        }
    }
    return {};
}

// Keeps one copy of a file that is about to be rewritten without some of its
// values. Loads repeat before any save, so the same bytes are copied once.
static bool keepCopy(const QString &path, const QByteArray &raw, const QString &copyPath)
{
    const QFileInfo info(path);
    const QDir dir = info.dir();
    for (const QString &name : dir.entryList({info.fileName() + QStringLiteral(".corrupt-*")}, QDir::Files)) {
        QFile old(dir.filePath(name));
        if (old.open(QIODevice::ReadOnly) && old.readAll() == raw) {
            return true;
        }
    }
    return QFile::copy(path, copyPath);
}

Config loadConfig(const QString &path)
{
    Config c;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (QFileInfo::exists(path)) {
            qWarning() << "Lane: config at" << path << "cannot be read; using defaults and leaving it untouched";
            c.doNotOverwrite = path;
        }
        return c;
    }
    const QByteArray raw = f.readAll();
    f.close();
    const auto doc = QJsonDocument::fromJson(raw);
    const QString corruptPath = path + QStringLiteral(".corrupt-")
        + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddTHHmmssZ"));
    if (!doc.isObject()) {
        if (QFile::rename(path, corruptPath)) {
            qWarning() << "Lane: config at" << path << "is not valid JSON; moved it aside to" << corruptPath;
        } else {
            qWarning() << "Lane: config at" << path << "is not valid JSON and could not be moved aside; using defaults";
            c.doNotOverwrite = path;
        }
        return c;
    }
    const QJsonObject o = doc.object();
    // Tolerant on purpose: an unrecognized key (a typo like "pickerPolcy",
    // or a key from a newer/older Lane version) is ignored rather than
    // rejecting the whole config, but a typo that quietly becomes a default
    // is worth surfacing once per load.
    const QStringList unknown = unknownKeys(o);
    if (!unknown.isEmpty()) {
        qWarning() << "Lane: config at" << path << "has unrecognized key(s), ignoring:" << unknown;
    }
    c = configFromJson(o);
    // A wrong-typed value loads as empty or default, and the next save would
    // make that permanent. The other settings are still used.
    const QString bad = wrongType(o);
    if (!bad.isEmpty()) {
        if (keepCopy(path, raw, corruptPath)) {
            qWarning() << "Lane: the value of" << bad << "in" << path << "has the wrong type; kept a .corrupt- copy of the file";
        } else {
            qWarning() << "Lane: the value of" << bad << "in" << path << "has the wrong type and no copy could be made; leaving the file untouched";
            c.doNotOverwrite = path;
        }
    }
    return c;
}

ImportedConfig readConfigForImport(const QString &path)
{
    constexpr qint64 kMaxBytes = 1024 * 1024;
    ImportedConfig result;
    QFile f(path);
    // isFile(): reading a pipe or device could block forever.
    if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly)) {
        result.error = QStringLiteral("The file could not be read.");
        return result;
    }
    const QByteArray raw = f.read(kMaxBytes + 1);
    if (raw.size() > kMaxBytes) {
        result.error = QStringLiteral("The file is larger than 1 MB, so it is not a Lane settings file.");
        return result;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(raw);
    const QJsonObject o = doc.object();
    result.unknownKeys = unknownKeys(o);
    if (!doc.isObject() || result.unknownKeys.size() == o.size()) {
        result.error = QStringLiteral("The file is not a Lane settings file.");
        return result;
    }
    const QString bad = wrongType(o);
    if (!bad.isEmpty()) {
        result.error = QStringLiteral("The value of \"%1\" has the wrong type.").arg(bad);
        return result;
    }
    // Checked before the targets are resolved: merely looking at a network
    // path makes Windows connect to that server.
    for (const QJsonValue entry : o[QStringLiteral("customTargets")].toArray()) {
        for (const QString &key : {QStringLiteral("exec"), QStringLiteral("icon")}) {
            // Windows takes either slash, mixed too, and Qt turns them into "//".
            QString value = entry.toObject()[key].toString();
            if (value.replace(QLatin1Char('\\'), QLatin1Char('/')).startsWith(QLatin1String("//"))) {
                result.error = QStringLiteral("A custom destination points at a network path.");
                return result;
            }
        }
    }
    result.config = configFromJson(o);
    return result;
}

// Nothing from the file may hide or reorder what the user is asked to confirm.
QString visibleText(const QString &s)
{
    QString out;
    for (const QChar c : s) {
        const auto category = c.category();
        if (category == QChar::Other_Control || category == QChar::Other_Format
            || category == QChar::Separator_Line || category == QChar::Separator_Paragraph) {
            out += QStringLiteral("\\u%1").arg(static_cast<uint>(c.unicode()), 4, 16, QLatin1Char('0'));
        } else {
            out += c;
        }
    }
    return out;
}

QString quotedArg(QString arg)
{
    if (!arg.isEmpty() && !arg.contains(QLatin1Char(' ')) && !arg.contains(QLatin1Char('"'))) {
        return visibleText(arg);
    }
    arg.replace(QLatin1Char('"'), QLatin1String("\\\""));
    return QString(QLatin1Char('"') + visibleText(arg) + QLatin1Char('"'));
}

QString describeImport(const ImportedConfig &imported, const QList<Target> &targets)
{
    const Config &c = imported.config;
    QStringList lines{QStringLiteral("Rules: %1. Custom destinations: %2. Remembered sites: %3.")
                          .arg(c.rules.size())
                          .arg(c.customTargets.size())
                          .arg(c.remembered.size())};
    if (!c.customTargets.isEmpty()) {
        lines << QString() << QStringLiteral("These destinations run programs. Only import them if you trust the file:");
        for (const Target &t : c.customTargets) {
            QStringList command{quotedArg(t.exec)};
            for (const QString &arg : t.args) {
                command << quotedArg(arg);
            }
            lines << QStringLiteral("%1: %2").arg(visibleText(t.name), command.join(QLatin1Char(' ')));
        }
    }
    if (!c.substitutions.isEmpty()) {
        lines << QString() << QStringLiteral("These rewrite links before they open:");
        for (const Substitution &sub : c.substitutions) {
            lines << QStringLiteral("%1 becomes %2%3").arg(visibleText(sub.find), visibleText(sub.replace),
                                                          sub.regex ? QStringLiteral(" (regular expression)") : QString());
        }
    }
    QStringList missing;
    for (int i = 0; i < c.rules.size(); ++i) {
        if (!findTarget(targets, c.rules.at(i).targetId)) {
            missing << QStringLiteral("Rule %1: %2 opens in %3")
                           .arg(QString::number(i + 1), visibleText(c.rules.at(i).pattern), visibleText(c.rules.at(i).targetId));
        }
    }
    if (!missing.isEmpty()) {
        lines << QString() << QStringLiteral("Not on this computer. These rules are kept and shown as missing:") << missing;
    }
    if (!c.refusedTargets.isEmpty()) {
        lines << QString()
              << QStringLiteral("Left out because they run a shell or script interpreter: %1.").arg(c.refusedTargets.size());
    }
    if (!imported.unknownKeys.isEmpty()) {
        lines << QString() << QStringLiteral("Ignored, not a Lane setting: %1.").arg(visibleText(imported.unknownKeys.join(QStringLiteral(", "))));
    }
    return lines.join(QLatin1Char('\n'));
}

bool replaceConfig(const QString &path, const Config &next, QString *backupPath, QString *error)
{
    backupPath->clear();
    if (QFile::exists(path)) {
        const QString stem = path + QStringLiteral(".backup-")
            + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddTHHmmssZ"));
        QString backup = stem;
        for (int n = 2; QFile::exists(backup); ++n) {
            backup = QString(stem + QLatin1Char('-') + QString::number(n));
        }
        if (!QFile::copy(path, backup)) {
            *error = QStringLiteral("Lane could not back up the current settings, so nothing was changed.");
            return false;
        }
        *backupPath = backup;
    }
    if (!saveConfig(path, next)) {
        *error = QStringLiteral("Lane could not write its settings file, so nothing was changed.");
        return false;
    }
    return true;
}

bool saveConfig(const QString &path, const Config &config)
{
    if (path == config.doNotOverwrite) {
        return false;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QJsonObject o;
    o[QStringLiteral("version")] = config.version;
    o[QStringLiteral("pickerPolicy")] = pickerPolicyToString(config.pickerPolicy);
    o[QStringLiteral("closeOnFocusLoss")] = config.closeOnFocusLoss;
    o[QStringLiteral("showUrl")] = config.showUrl;
    o[QStringLiteral("recentLinks")] = config.recentLinks;
    o[QStringLiteral("toast")] = config.toast;
    o[QStringLiteral("unwrapO365")] = config.unwrapO365;
    o[QStringLiteral("unshorten")] = config.unshorten;
    o[QStringLiteral("stripTrackingParams")] = config.stripTrackingParams;
    o[QStringLiteral("watchdogEnabled")] = config.watchdogEnabled;
    o[QStringLiteral("openUnwrapped")] = config.openUnwrapped;
    o[QStringLiteral("preferPwa")] = config.preferPwa;
    o[QStringLiteral("holdAutoOpen")] = config.holdAutoOpen;
    o[QStringLiteral("holdMs")] = config.holdMs;
    o[QStringLiteral("autostart")] = config.autostart;
    o[QStringLiteral("defaultTargetId")] = config.defaultTargetId;
    o[QStringLiteral("activityRoutingEnabled")] = config.activityRoutingEnabled;
    o[QStringLiteral("hiddenTargetIds")] = QJsonArray::fromStringList(config.hiddenTargetIds);
    o[QStringLiteral("hiddenBrowsers")] = QJsonArray::fromStringList(config.hiddenBrowsers);
    o[QStringLiteral("targetOrder")] = QJsonArray::fromStringList(config.targetOrder);
    if (config.firstRunSteps) {
        o[QStringLiteral("firstRunSteps")] = QJsonArray::fromStringList(*config.firstRunSteps);
    }
    QJsonObject aliases;
    for (auto it = config.targetAliases.begin(); it != config.targetAliases.end(); ++it) {
        aliases.insert(it.key(), it.value());
    }
    o[QStringLiteral("targetAliases")] = aliases;

    QJsonObject remembered;
    for (auto it = config.remembered.begin(); it != config.remembered.end(); ++it) {
        remembered.insert(it.key(), it.value());
    }
    o[QStringLiteral("remembered")] = remembered;

    QJsonObject activityDefaults;
    for (auto it = config.activityDefaults.begin(); it != config.activityDefaults.end(); ++it) {
        activityDefaults.insert(it.key(), it.value());
    }
    o[QStringLiteral("activityDefaults")] = activityDefaults;

    QJsonArray rules;
    for (const auto &rule : config.rules) {
        QJsonObject r;
        r[QStringLiteral("id")] = rule.id;
        r[QStringLiteral("pattern")] = rule.pattern;
        r[QStringLiteral("scope")] = scopeToString(rule.scope);
        r[QStringLiteral("location")] = locationToString(rule.location);
        r[QStringLiteral("regex")] = rule.regex;
        r[QStringLiteral("targetId")] = rule.targetId;
        r[QStringLiteral("enabled")] = rule.enabled;
        r[QStringLiteral("activity")] = rule.activity;
        rules.append(r);
    }
    o[QStringLiteral("rules")] = rules;

    QJsonArray customs;
    for (const auto &t : config.customTargets) {
        customs.append(targetToJson(t));
    }
    for (const auto &v : config.refusedTargets) {
        customs.append(v);
    }
    o[QStringLiteral("customTargets")] = customs;

    QJsonArray subs;
    for (const auto &s : config.substitutions) {
        QJsonObject j;
        j[QStringLiteral("find")] = s.find;
        j[QStringLiteral("replace")] = s.replace;
        j[QStringLiteral("regex")] = s.regex;
        subs.append(j);
    }
    o[QStringLiteral("substitutions")] = subs;

    const QByteArray json = QJsonDocument(o).toJson(QJsonDocument::Indented);
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    if (f.write(json) != json.size()) {
        f.cancelWriting();
        return false;
    }
    return f.commit();
}

} // namespace Lane
