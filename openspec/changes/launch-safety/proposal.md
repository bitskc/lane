# Proposal: launch-safety

## Why

| Issue | Root cause | Fix |
|---|---|---|
| #76, #51 | `--command` is checked against a list of bad names, and that list misses versioned names | Require a value inside the app (bare name or `/app/...`), refuse runtimes, strip version suffixes before the name check |
| #135 | `xdg-open` is a valid program, but it asks the desktop for the default browser, which is Lane | Refuse link forwarders when added. Refuse to launch an existing one while Lane is the default |
| #52 | `env` is unwrapped to find the program and its assignments are thrown away | Carry them in `Target::environment` |

## Explicitly not in this change
- **An allowlist of browser commands (#76).** It would break any Flatpak browser Lane has not heard of. Inside the sandbox a bare name can only reach what the app or runtime ships.
- **Hardlinks and copies of flatpak (#51).** Creating one takes the user's own privileges.
- **Distrusting desktop entries in the home directory (#136).** See design D3.

## Capabilities
- `lane`: MODIFIED Security, Discover browser profiles.
