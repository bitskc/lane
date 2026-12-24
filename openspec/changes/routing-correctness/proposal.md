# Proposal: routing-correctness

## Why
Seven open issues share one theme: Lane routes, opens or reports something other than what the user saved or asked for, and does not say so. Root causes were established by reading the code paths (gstack investigate).

| Issue | Root cause | Fix |
|---|---|---|
| #64, #70 | One denylist, written for matching where over-stripping is free, is reused for the URL the browser opens | Two tiers: identity keys leave `matchUrl` only. Split on `&` only. `--explain` prints the opened URL |
| #67 | Target identity is the container number, launch identity is its name; merging by name drops numbers that config still points at | `Target::aliasIds`, resolved in `findTarget()`. Merge on exact names |
| #69 | A rule's Activity may be an id or a name, the page only looks up ids and clamps "not found" to "Any activity" | Look up both, name an unknown value |
| #89 | A hidden target exists, so it is not "broken", yet routing skips it | Label it as hidden. It is never offered to Clear broken entries |
| #65 | The private-window sort assumes every id ends in `:private` or `:incognito`; Tor is `browser:<app>:tor` | Rank Tor with the app's first profile |
| #137 | Each positional URL overwrites the previous one | Open them in turn |
| #123 | Any dotted token counts as a host | Require a TLD-shaped last label; refuse common file extensions with nothing after them |
| #143 (part) | `holdMs` unclamped on load; `--explain` skips unshortening; email row after a reorder; empty URL opens a picker | Fixed at each source |

## Explicitly not in this change
- **Case-insensitive remembered keys (#143).** Paths are case-sensitive on purpose (`urlutil.h`), and hosts are already lower-cased.
- **Per-host exceptions for clean links, signed URLs that cover `utm_*`.** Lane cannot tell a signature from any other value. The switch in Preferences turns cleaning off.
- **Separate clicks.** A new click still replaces an open picker. Only URLs from one command line take turns.

## Capabilities
- `lane`: MODIFIED Route links, Discover containers, CLI without daemon, Strip tracking parameters. ADDED Rules page tells the truth about unusable references, Clipboard host detection.
