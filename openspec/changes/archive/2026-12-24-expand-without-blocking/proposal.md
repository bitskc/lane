## Why

Expanding a short link ran a nested event loop inside `Controller::openUrl`
with user input excluded: up to 1.8 s per redirect hop with nothing on screen
and no way out.

## What Changes

- The daemon expands short links asynchronously.
- Past 150 ms an "Expanding link" card (the hold window) is shown; Esc opens
  the picker for the short link itself.
- Rules apply to the expanded link, as before. `--explain` stays blocking.

## Capabilities

### Modified Capabilities

- `lane`: single in-flight click.
