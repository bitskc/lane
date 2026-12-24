## Why

A browser removed or moved while Lane runs was still offered. Choosing it, or a
rule pointing at it, gave only a notification, and the link had to be clicked
again.

## What Changes

After a failed launch Lane rescans and shows the picker for the same link.

## Capabilities

- `lane`: ADDED Failed launch offers the link again.

## Impact

Once per link, and nothing opens without a choice. A link whose private open
failed stays out of recent links, also when edited. On macOS a launch through
/usr/bin/open can report success for a missing app; that case is not covered.
