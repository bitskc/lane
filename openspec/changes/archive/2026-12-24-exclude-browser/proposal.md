# Proposal: exclude-browser

## Why

A browser with profiles and containers can only be removed from the picker one row at a time, and anything it gains later (a new container) shows up again.

## What changes

- New config key `hiddenBrowsers`: browsers turned off as a whole, by desktop app id.
- Browsers & apps gets a Browsers section with one switch per installed browser.
- A turned-off browser's targets behave like hidden targets everywhere and leave the Settings lists. Per-target choices are kept apart and come back.
- Settings says so when the fallback target is turned off.

## Capabilities
- `lane`: ADDED Excluding a browser.
