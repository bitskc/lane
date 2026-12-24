# Proposal: bulk-edit-destinations

## Why

Destinations can only be hidden or moved one row at a time. Moving ten rows from the bottom to the top takes ten drags.

## What changes

- A select mode on Destinations: checkboxes, Shift+click ranges, select all, and Show, Hide, Move to top, up, down, bottom and Done in a bar that stays on screen.
- Dragging, or pressing Up or Down on, the handle of a selected row moves the whole selection as one block.
- `moveIdAmongSiblings` takes a list of ids; `moveTargets` and `hideTargets` save once.

## Capabilities
- `lane`: ADDED Bulk editing destinations.
