# Proposal: test a link

## Why

Checking what a rule does needed `lane --explain` on the command line.

## What changes

- A "Test a link" field on the Rules page says where a link would go and why.
- `--explain` and the field share `explainLink()`.
- The field never opens or fetches anything, so short links are not expanded;
  the result says so.

## Capabilities
- `lane`: ADDED Test a link in Settings.
