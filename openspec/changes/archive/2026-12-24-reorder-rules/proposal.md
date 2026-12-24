# Proposal: reorder rules

## Why

Rule order is priority, but the Rules page could not change it. With the
default picker policy, order did not even matter: matching rules that
disagreed opened the picker, against DESIGN.md and AGENTS.md.

## What changes

- Move up and Move down on each rule, saved in order.
- The first matching rule wins. The picker opens for disagreeing rules only
  under the `conflict` and `always` policies.
- Each rule is a one-line summary that expands to edit.
- Add rule starts empty and focused; an empty pattern matches nothing.

## Capabilities
- `lane`: ADDED Rule order is priority.
