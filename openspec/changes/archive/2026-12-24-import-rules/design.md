# Design

## Source
https://github.com/U-C-S/Hurl (MIT), read on 2026-12-24:
`Hurl.Library/Models` (Settings, Browser, Ruleset), `RuleMatch.cs`,
`Constants.cs` (`%APPDATA%\Hurl\UserSettings.json`) and
`Hurl.App/Helpers/UriLauncher.cs`. The launcher replaces `%URL%`; without it
the link goes before the arguments. Its JSON schema says `{url}`; the code is
what runs, so Lane follows the code.

## Adding, not replacing
Unlike a Lane settings file, a Hurl file is added to the current settings, at
confirmation time, with the same backup. Identical rules are not added twice.

## Destinations
A browser with no arguments, a profile, a Firefox profile or a private flag
maps to the destination Lane discovered for that program. Anything else becomes
a custom destination through `parseCustomCommand`, the check Settings uses, so
shells and interpreters are refused and the program must exist. Network paths
are refused before they are looked at. The preview shows each new command.

## Patterns
| Hurl | Lane |
| --- | --- |
| `d$host` | domain, anchored regex of the host |
| `d$*.host` | domain, the host and its subdomains |
| `s$url` or bare | anchored, case-sensitive regex of the whole URL |
| `r$regex` | case-sensitive regex found anywhere in the URL |

Lane matches the URL after unwrapping and cleaning it, so an exact-URL rule
that names a tracking parameter will not match. .NET and PCRE regular
expressions differ in places; a pattern Qt cannot read, or longer than Lane
accepts (128), is listed as not imported.
