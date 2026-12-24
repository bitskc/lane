# Proposal: point out rules that can never apply

## Why

The first matching rule wins, so a broad rule above a narrow one silently
turns the narrow one off.

## What changes

- A quiet note on a rule that certainly never applies, with "Move above"
  when the two open different destinations.
- Certain means: same scope, both looking at the link, plain patterns where
  one contains the other or identical regular expressions, and compatible
  Activities. Otherwise Lane says nothing.

## Capabilities
- `lane`: ADDED Rules that can never apply are pointed out.
