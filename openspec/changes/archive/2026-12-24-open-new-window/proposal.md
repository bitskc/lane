# Proposal: open in a new window

## Why

Some links should not land among the tabs already open.

## What changes

- Alt+N in the picker opens the highlighted Gecko or Chromium profile with
  `--new-window`.
- Containers say it is unavailable. Their link is handed to an extension
  (several exist), and none documents what it does in a new window.

## Capabilities
- `lane`: ADDED Open in a new window.
