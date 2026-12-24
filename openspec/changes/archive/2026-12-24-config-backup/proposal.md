# Proposal: back up, export and import settings

## Why

Moving machines or undoing a bad edit meant knowing where the JSON file is.

## What changes

- Export and Import on the Preferences page, through QFileDialog (Qt Widgets
  is already linked and packaged on all three platforms).
- Import treats the file as hostile and waits for confirmation.

## Capabilities
- `lane`: ADDED Export and import settings.
