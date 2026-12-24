# Proposal: rules match what they say

## Why

The README's own example (`github.com/bitskc`, Path) could never match, and
a Domain rule `x.com` also caught `dropbox.com`.

## What changes

- In Domain and Path scope, a host before "/" (or a pasted address) means
  that host and path prefix.
- A dotted Domain pattern matches whole labels.
- An invalid regular expression is reported on the rule.

## Capabilities
- `lane`: ADDED Address and domain patterns.
