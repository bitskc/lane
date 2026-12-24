## Why
A link that was closed by mistake or opened in the wrong browser has to be found again in the app it came from (roadmap item 6).

## What Changes
- The tray menu gets "Recent links" with the last 10 links and a Clear entry. Choosing one shows the picker for it.
- Preferences can turn it off (`recentLinks`, on by default).

## Capabilities
### Modified Capabilities
- `lane`: the tray lists recent links, held in memory only.

## Impact
`Controller` (tray menu), config key `recentLinks`, Preferences.
