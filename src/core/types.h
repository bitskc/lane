#pragma once

#include <algorithm>
#include <QColor>
#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QList>
#include <QMap>

#include <optional>

namespace Lane
{

enum class Engine {
    Generic,
    Chromium,
    Gecko,
    Pwa,
    Action,
};

enum class Kind {
    BrowserProfile,
    Pwa,
    Custom,
    Action,
    Container,
};

enum class MatchScope {
    Any,
    Domain,
    Path,
};

enum class MatchLocation {
    Url,
    WindowTitle,
    ProcessName,
};

enum class PickerPolicy {
    Always,
    NoRule,
    Conflict,
    Never,
};

struct Target {
    QString id;
    // Ids that also mean this target: duplicates discovery merged into it.
    // findTarget() resolves them so saved rules keep working.
    QStringList aliasIds;
    Kind kind = Kind::BrowserProfile;
    Engine engine = Engine::Generic;
    QString name;
    QString browserName;
    QString subtitle;
    QString exec;
    QStringList args;
    // NAME=VALUE pairs a desktop entry's "Exec=env NAME=VALUE prog" asked
    // for. Discovery only, never read from or written to config.json.
    QStringList environment;
    QString icon;
    QString profileKey;
    QString profileDir;
    QString pwaUlid;
    QString pwaScope;
    // macOS .app bundle identity. Set only on targets discovered from an
    // application bundle; empty on Linux desktop-file targets. The
    // launcher keys /usr/bin/open invocations and direct bundle-executable
    // launches off these; they are runtime-only and never serialized to
    // config.json.
    QString bundleId;
    QString bundlePath;
    int containerId = 0;
    QString containerName;
    QColor color;
    // containers.json as it was when this container was read (see
    // containersChanged()). Discovery only.
    QString containersStamp;
    QString customName;
    bool hidden = false;
    // The installed browser a "browser:" target came from (the desktop app
    // id) and that app's icon. Set by discovery, never written to config.json.
    QString browserId;
    QString browserIcon;
    // browserId is in hiddenBrowsers. `hidden` is set too; this one also
    // takes the row out of the Settings lists.
    bool browserHidden = false;
    bool isBrowserDefault = false;
    bool incognito = false;
    bool frameless = false;
    // Transient display hint for the picker only: set by rankForPicker()
    // on its returned copy so PickerModel can badge the suggested row.
    // Never persisted, never set on discovery output or on Controller's
    // m_targets, and never consulted by routing.
    bool suggested = false;

    // The id this row had when its browser was a single entry. What was saved
    // against it (hidden, name, position) still applies. Other aliasIds are
    // merged duplicate containers, rows of their own, and do not count: turning
    // one of those off did not turn off the one that was kept.
    QString formerId() const
    {
        for (const QString &alias : aliasIds) {
            if (alias.endsWith(QLatin1String(":default"))) {
                return alias;
            }
        }
        return {};
    }

    QString displayName() const
    {
        if (!customName.isEmpty()) {
            return customName;
        }
        if (kind == Kind::Pwa || kind == Kind::Action || kind == Kind::Custom) {
            return name;
        }
        if (name.isEmpty() || name.compare(browserName, Qt::CaseInsensitive) == 0) {
            return browserName;
        }
        return browserName + QStringLiteral(" · ") + name;
    }

    QString discoveredName() const
    {
        if (kind == Kind::Pwa || kind == Kind::Action || kind == Kind::Custom) {
            return name;
        }
        if (name.isEmpty() || name.compare(browserName, Qt::CaseInsensitive) == 0) {
            return browserName;
        }
        return browserName + QStringLiteral(" · ") + name;
    }
};

struct Rule {
    QString id;
    QString pattern;
    MatchScope scope = MatchScope::Domain;
    MatchLocation location = MatchLocation::Url;
    bool regex = false;
    QString targetId;
    bool enabled = true;
    // Optional Plasma Activity scope: an Activity ID or name this rule is
    // limited to. Empty means the rule applies in every Activity. Only
    // consulted while activityRoutingEnabled is on and the desktop
    // reports a current Activity.
    QString activity;
};

struct Substitution {
    QString find;
    QString replace;
    bool regex = false;
};

struct Click {
    QString originalUrl;
    QString matchUrl;
    QString openUrl;
    // openUrl before link rewrites: what the picker lets you edit, so that
    // running the edited address again does not rewrite it twice.
    QString editUrl;
    QString host;
    QString path;
    QString processName;
    QString windowTitle;
    bool forcePicker = false;
    // Plasma Activity the click arrived under. activityId carries the
    // Activity UUID and activityName its display name (a rule's activity
    // filter may name either). Both stay empty when
    // activityRoutingEnabled is off, when Lane runs on a non-Plasma
    // desktop, or when the activities service has not answered yet; in
    // every one of those cases routing is identical to Lane without
    // Activity support.
    QString activityId;
    QString activityName;
    // Tracking-parameter keys the clean-links cleaner dropped from
    // matchUrl (see runPipeline() in pipeline.cpp). Empty when
    // stripTrackingParams is off, the URL had no query, or nothing
    // matched the banned-key set.
    QStringList removedTrackingParams;
    // How openUrl differs from originalUrl, for the picker to say so. All stay
    // unset when an O365 wrapper opens as it was.
    bool expanded = false;
    bool unwrapped = false;
    int removedFromOpen = 0;
    // Offered again after its destination failed to start; a second failure only notifies.
    bool retried = false;
    // Why it opens without asking, in words for the notification. Empty after a pick.
    QString why;
};

struct Decision {
    enum class Action {
        Launch,
        Pick,
        Copy,
    };
    Action action = Action::Pick;
    Target target;
    QString reason;
    QString ruleId;
    QString memoryKey;
    QList<Target> pickerTargets;
};

struct Config {
    int version = 1;
    PickerPolicy pickerPolicy = PickerPolicy::NoRule;
    bool closeOnFocusLoss = true;
    bool showUrl = true;
    bool recentLinks = true; // the list itself is never saved
    bool toast = true;
    bool unwrapO365 = true;
    bool unshorten = true;
    bool stripTrackingParams = true;
    bool watchdogEnabled = true;
    bool openUnwrapped = false;
    bool preferPwa = true;
    bool holdAutoOpen = false;
    int holdMs = 1600;
    bool autostart = false;
    QString defaultTargetId;
    QStringList hiddenTargetIds;
    // Browsers turned off as a whole, by Target::browserId. Kept apart from
    // hiddenTargetIds so turning one back on restores the per-row choices.
    QStringList hiddenBrowsers;
    QList<Rule> rules;
    QStringList targetOrder;
    QMap<QString, QString> targetAliases;
    QMap<QString, QString> remembered;
    QList<Target> customTargets;
    // customTargets entries refused at load. Never offered or launched, only
    // written back, so a stricter rule does not delete what the user wrote.
    QJsonArray refusedTargets;
    // Set by loadConfig() when the file at this path could not be read or set
    // aside: these settings are not what is in it, so saveConfig() refuses it.
    QString doNotOverwrite;
    // Manual steps of the first-run checklist already done. Present only while
    // the checklist is showing, so a config that predates it never gets one.
    std::optional<QStringList> firstRunSteps;
    // Off by default: Activity-scoped rules and activityDefaults only
    // take effect when the user opts in and a current Plasma Activity is
    // known (the Controller stamps Click::activityId/activityName only
    // while this is on).
    bool activityRoutingEnabled = false;
    // Plasma Activity ID -> target ID fallback. Checked when no rule,
    // remembered destination, or PWA matched, and takes precedence over
    // defaultTargetId only while Activity routing is active.
    QMap<QString, QString> activityDefaults;
    QList<Substitution> substitutions;
};

inline QString kindName(Kind k)
{
    switch (k) {
    case Kind::Pwa:
        return QStringLiteral("pwa");
    case Kind::Custom:
        return QStringLiteral("app");
    case Kind::Action:
        return QStringLiteral("action");
    case Kind::Container:
        return QStringLiteral("container");
    case Kind::BrowserProfile:
        return QStringLiteral("browser");
    }
    return QStringLiteral("browser");
}

// Every typed word appears somewhere in one of the fields. Nothing typed matches.
inline bool containsWords(const QString &typed, const QStringList &fields)
{
    const QStringList words = typed.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return std::all_of(words.cbegin(), words.cend(), [&fields](const QString &word) {
        return std::any_of(fields.cbegin(), fields.cend(), [&word](const QString &field) {
            return field.contains(word, Qt::CaseInsensitive);
        });
    });
}

// What the picker and Browsers & apps search in a destination.
inline QStringList searchFields(const Target &t)
{
    return {t.displayName(), t.subtitle, t.browserName, kindName(t.kind)};
}

inline QString engineName(Engine e)
{
    switch (e) {
    case Engine::Chromium:
        return QStringLiteral("chromium");
    case Engine::Gecko:
        return QStringLiteral("gecko");
    case Engine::Pwa:
        return QStringLiteral("pwa");
    case Engine::Action:
        return QStringLiteral("action");
    case Engine::Generic:
        return QStringLiteral("generic");
    }
    return QStringLiteral("generic");
}

} // namespace Lane
