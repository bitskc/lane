# AGENTS.md

Guide for AI agents (Claude Code, Codex, and similar) that need to
configure or inspect Lane without a GUI.

The `version` key in `config.json` below is a schema version integer
for the config file format. It is not the app version. The app
version comes from CMake (`project(lane VERSION x.y.z)` in
`CMakeLists.txt`) and shows up in `lane --version` and the Settings
sidebar. Don't confuse the two.

## Config file

Path: `~/.config/lane/config.json`

A JSON schema is at `docs/config.schema.json`. The inline shape below
covers the same fields for quick reference.

The settings window writes this same file. You can edit it by hand or
with a script. A running daemon keeps its config in memory until you
reload it. After editing config.json, ask the running instance to
reload:

```bash
lane --rediscover
```

That contacts the running daemon over D-Bus when one is already up (the
new process hands off and exits). If no daemon is running, it starts the
full background process: reloads `config.json`, rescans browser targets,
and stays resident. It is not a lightweight one-shot CLI that exits after
the reload.
Flatpak-packaged browsers (Zen, Firefox, Brave, and others) are discovered
too; their profile data lives under `~/.var/app/<app-id>/` instead of the
native paths. The Firefox and Chromium snaps keep theirs under
`~/snap/<name>/common/`. Firefox profile groups come from
`Profile Groups/<StoreID>.sqlite` beside `profiles.ini`, opened read-only;
without it, only what `profiles.ini` names is listed. To restart the whole process instead:

```bash
pkill -f "lane --daemon"
lane --daemon &
```

## JSON shape

Top-level keys:

```json
{
  "version": 1,
  "pickerPolicy": "no-rule",
  "closeOnFocusLoss": true,
  "showUrl": true,
  "recentLinks": true,
  "toast": true,
  "unwrapO365": true,
  "unshorten": true,
  "openUnwrapped": false,
  "preferPwa": true,
  "stripTrackingParams": true,
  "watchdogEnabled": true,
  "holdAutoOpen": false,
  "holdMs": 1600,
  "autostart": false,
  "activityRoutingEnabled": false,
  "defaultTargetId": "",
  "hiddenTargetIds": [],
  "hiddenBrowsers": [],
  "targetOrder": [],
  "targetAliases": {},
  "remembered": {},
  "rules": [],
  "activityDefaults": {},
  "customTargets": [],
  "substitutions": []
}
```

### pickerPolicy

Controls when the picker overlay appears.

- `"no-rule"` - show picker when no rule matched (default)
- `"always"` - always show picker
- `"conflict"` - show picker only when multiple targets match
- `"never"` - never show picker, use default target

### holdAutoOpen / holdMs

Hold is a Gmail-undo style bar for convenience opens. When the routing
decision is `remembered`, `pwa`, or `default` and `holdAutoOpen` is
true (default false), Lane waits `holdMs` milliseconds (default 1600)
before launching. Enter opens immediately. Esc or Space cancels the hold
and shows the picker. Rules skip the hold and open immediately.

### rules

Array of rule objects. Rules are checked in order. First match wins.
With `pickerPolicy` `"conflict"` or `"always"`, matching rules that point
to different targets open the picker instead.

```json
{
  "id": "uuid-string",
  "pattern": "github.com/bitskc",
  "scope": "path",
  "location": "url",
  "regex": false,
  "targetId": "target-id-from-list",
  "enabled": true
}
```

`activity` (optional, omitted above): a Plasma Activity ID or name the
rule is limited to. Only in effect while `activityRoutingEnabled` is
true; an empty or missing value applies the rule in every Activity.

- `scope`: `"any"`, `"domain"`, or `"path"`: the whole URL, the host, or
  the path and query. Plain patterns match any piece of that, with two
  exceptions in `domain` and `path` scope:
  - A pattern with a host before a `/` (or a pasted `https://` address)
    matches that host or its subdomains, plus the path from there on, whole
    segments only: `github.com/bitskc` matches `/bitskc/lane`, not
    `/bitskc-other`.
  - A `domain` pattern with a dot matches whole labels: `x.com` matches
    `api.x.com`, not `dropbox.com`.
- `location`: `"url"` (default), or `"process"` to match the program a link
  came from (Windows only, for example `slack.exe`; an uncertain sender
  matches nothing). `"title"` is parsed for compatibility and never matches.
- `regex`: if true, `pattern` is a regular expression. Keep regex
  patterns anchored and length-capped. Avoid patterns that can match
  arbitrarily long strings.
- `targetId`: the target ID from `lane --list`. Must match exactly.

To add a rule safely:

1. Run `lane --list` to get the target ID you want.
2. Run `lane --explain <url>` to confirm your pattern matches.
3. Add the rule to the `rules` array with a unique `id` (any UUID).
4. Run `lane --rediscover` so the running daemon picks up the change.

Do not point rules at custom handlers that run wild interpreter commands
(`python -c`, `bash -c`, `sh -c`). Custom handlers run as argv, not
through a shell, but a rule that routes to a dangerous handler is still
dangerous.

### activityRoutingEnabled / activityDefaults

`activityRoutingEnabled` (default false) opts in to Plasma
Activity-aware routing. While it is on, a rule's `activity` field
restricts it to the named Activity, and `activityDefaults` maps an
Activity ID to a fallback target that wins over `defaultTargetId` when
no rule, remembered destination, or PWA matched:

```json
{
  "activityRoutingEnabled": true,
  "activityDefaults": {
    "2b8f6c9e-1a2b-4c3d-9e8f-7a6b5c4d3e2f": "browser:zen:work"
  }
}
```

On a desktop without the Plasma activities service (Sway, GNOME, a
minimal container) the current Activity is simply unknown, so scoped
rules apply everywhere and `activityDefaults` is never consulted;
routing is identical to having the toggle off.

### remembered

Object mapping destination keys to target IDs. Keys are path-scoped
destinations like `github.com/bitskc`, not just bare hosts.

```json
{
  "remembered": {
    "github.com/bitskc": "firefox-default",
    "mail.google.com": "zen-work"
  }
}
```

The picker writes to this map when you press Alt+A (always for this
site). Comma narrows the remembered path, dot widens it.

### customTargets

Array of custom target objects for apps or handlers that Lane does not
auto-discover. Each has `id`, `name`, `exec`, `args`, `icon`, and
optionally `browserName` and `kind`.

On load, every custom target becomes a custom app (`Kind::Custom`). The
loader ignores any `kind` value in the file. On save, the settings UI
writes `kind` (usually `"app"`) and `browserName`, but those fields do
not change how a hand-edited entry is loaded.


### Containers

Firefox/Zen contextual identities (containers) show up in `lane --list`
as their own targets, kind `container` (fourth column). The ID looks like
`browser:app.zen_browser.zen:t4v0evw9.Default (release):container:2`:
the parent profile's desktop id and folder name, with
`:container:<userContextId>` appended. Rules can point `targetId` at one
of these the same as any other target.

Flatpak Zen keeps profiles under `~/.var/app/app.zen_browser.zen/.zen`,
not `~/.config/zen`. Lane releases before Flatpak discovery landed (v0.2.0
and earlier) list a fake `browser:<desktop-id>:default` row with no
containers. Build from `main` or run a newer binary, then
`lane --rediscover` (or open Settings, which rescans) so the running
daemon picks up Zen and its containers.

Lane only lists containers for a profile where it can tell a
protocol-handler extension (Open URL in Container, Default Container
Handler, or similar) is installed. Without one, the browser has
nothing to act on an `ext+container` link with, so Lane doesn't offer
the container as a target at all.

Container launch args use a `$urlEncoded` placeholder (the http(s)
URL, percent-encoded) instead of `$url`, since the URL is embedded
inside an `ext+container:name=...&url=...` query value rather than
passed on its own. You don't need to do anything with this when
writing a rule; just set `targetId` to the container's ID.

### firstRunSteps

Written only for a new install, while the first-run checklist is on the
Overview page. Do not add it to an existing config. Removing it dismisses the
checklist.

### hiddenBrowsers

Array of browsers that are turned off as a whole. Every profile,
container and private window of a listed browser is hidden, including
ones created later. Each entry is the desktop file name without
`.desktop` (`firefox`, `org.mozilla.firefox`), `macapp:<bundle id>`
on macOS or `winapp:<registered name>` on Windows. It is the part of a `browser:` target id after `browser:` and
before the profile. `hiddenTargetIds` is left alone, so turning the
browser back on restores the earlier per-target choices.

### targetOrder

Array of target IDs in display order. The picker shows one flat list in
exactly this order (unlisted targets follow in discovery order); the
matching web app or remembered destination keeps its position and only
gets the Suggested badge and initial selection. Empty or missing means
discovery order. Incognito/private targets are not orderable and never
appear in this list.

### targetAliases

Object mapping target IDs to custom display names. Empty value or missing
key means use the discovered name. Rename a target in settings to set or
clear an alias.

### substitutions

Array of find/replace pairs applied to the URL before matching.

```json
{
  "find": "old-string",
  "replace": "new-string",
  "regex": false
}
```

## CLI inspection

```bash
lane --version                 # print the installed version and exit
lane --help                    # print usage and exit
lane --config-path             # print the config file path and exit
lane --list                    # print targets: id, name, exec, kind
lane --explain https://example.com   # print the routing decision for a URL
lane --explain --from slack.exe https://example.com   # as if that app sent it
lane --settings                # open settings
lane --configure               # alias for --settings
lane --rediscover              # reload config/rescan via running daemon (starts full process if none)
lane --daemon                  # run in the background without opening settings
lane -p https://example.com    # route a URL and force the picker
```

`--explain` shows the matched URL, the URL the browser would open, host,
action (launch/pick/copy), reason, target, and `memoryKey` when the decision came from a
remembered destination. Use it to verify rules before committing them.

## Restart note

Lane runs as a resident daemon with a unique D-Bus name
(`app.lane.Lane`). Only one instance runs at a time. The settings window
writes config while the daemon runs. If you edit config.json directly,
run `lane --rediscover` to reload the file and refresh targets. That
contacts the running daemon over D-Bus when one is already up; if none
is running, it starts the full background process and stays resident.
Restart the daemon if you prefer a full process reset.

## gstack

When developing in this repo, gstack is the team toolchain for AI-assisted
work. Claude Code is gated on it by a hook; the `## gstack` section of
`CLAUDE.md` has the install steps and the gate details. Other agents are not
gated. Do not install gstack yourself: ask the user to install it for your
host (`./setup --host <name>`, or `--host auto`, from a gstack checkout).

For web browsing in that work, use gstack's browse tool (the /browse skill in
Claude Code) when it is installed. Never use mcp__claude-in-chrome__* tools.
