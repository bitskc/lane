## Why

A browser installed while Lane is running is missing from the picker until the
user thinks to choose Rediscover.

## What Changes

- Lane notices installs and removals and rescans by itself.
- Profile files are not watched.

## Capabilities

### New Capabilities

### Modified Capabilities

- `lane`: rescans when a program is installed or removed.

## Impact

New InstallWatcher in the app; no new dependency, no polling.
