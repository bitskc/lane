## MODIFIED Requirements

### Requirement: Security
Lane SHALL open only http and https; custom handlers SHALL run as argv, never through a shell. Lane SHALL judge a URL by a strict parse that never repairs malformed input into a different origin, SHALL classify a host as private or local on its canonical form, SHALL read a link document only when it is a regular file, and SHALL expand a URL placeholder only where the placeholder is a whole token. A Flatpak `--command` value SHALL be a bare name or a path under `/app`, never an interpreter, and the reference SHALL NOT be a runtime. A custom handler SHALL NOT be a program that only forwards links to the default browser.

#### Scenario: Refuse file URL
- **WHEN** Lane receives a `file:` or `javascript:` URL
- **THEN** it refuses to open it

#### Scenario: Shell rejected
- **WHEN** a custom handler uses `bash -c` or similar
- **THEN** Lane rejects it

#### Scenario: Windows interpreter rejected by name
- **WHEN** a custom handler's executable is `powershell.exe`, `pwsh.exe`, `python.exe`, `wscript.exe`, `cscript.exe` or `mshta.exe`
- **THEN** Lane rejects it, and an executable such as `firefox.exe` is still accepted

#### Scenario: Malformed URL is not repaired into another origin
- **WHEN** Lane receives `https://example.com..` or `http://example.com:99999/` as a click
- **THEN** after normalization the URL is still unsafe, and Lane does not open a rewritten host such as `https`

#### Scenario: Well-formed URLs still open
- **WHEN** Lane receives a URL with a literal space, `%20`, a stray `%`, an IDN host, a unicode path, an IPv6 literal or a port
- **THEN** it normalizes to a fully encoded URL that is safe to open, and `%20` is not decoded to a space

#### Scenario: Control and line-separator characters are refused
- **WHEN** a click contains CR, LF, NUL, U+2028 or U+2029
- **THEN** normalization leaves it unencoded and it is unsafe, and the sanitized form is empty

#### Scenario: Private host with a trailing dot
- **WHEN** a redirect target host is `localhost.`, `127.0.0.1.`, `2130706433.` or `metadata.google.internal.`
- **THEN** Lane treats it as private and does not follow the unshortened link
- **AND** `1.1.1.1.` is still public

#### Scenario: Private host in an IPv6 transition address
- **WHEN** a redirect target host is a NAT64 address such as `[64:ff9b::7f00:1]` or a 6to4 address such as `[2002:7f00:1::]` that embeds a private or loopback IPv4
- **THEN** Lane treats it as private
- **AND** `[64:ff9b::101:101]` (public 1.1.1.1) is not treated as private

#### Scenario: Link document is a decoy
- **WHEN** a `.webloc` file has a `URL` key and a separate note string containing `URL=https://evil.example/`
- **THEN** Lane routes the `URL` key's value and not the note

#### Scenario: Link document is not a regular file
- **WHEN** a `.webloc` or `.url` path is a fifo or a symlink to `/dev/zero`
- **THEN** Lane ignores it without blocking

#### Scenario: Link document entities
- **WHEN** a `.webloc` URL contains `&amp;`
- **THEN** Lane routes the URL with `&`

#### Scenario: Placeholder inside a longer token
- **WHEN** a custom argument is `--user-data-dir=%user`
- **THEN** it is passed unchanged, while `%u` and `--url=%u` expand to the URL

#### Scenario: Flatpak command outside the app
- **WHEN** a target runs `flatpak run --command=/tmp/evil com.brave.Browser`
- **THEN** Lane refuses to launch it, while `--command=brave` still launches

#### Scenario: Handler that forwards to the default browser
- **WHEN** the user adds `xdg-open $url` as a custom handler
- **THEN** Lane rejects it and says why
- **AND** a hand-edited one is not launched while Lane is the default browser

#### Scenario: Versioned interpreter
- **WHEN** a custom handler's executable is `python3.12`
- **THEN** Lane rejects it

#### Scenario: Refused handler already in the configuration
- **WHEN** config.json holds a custom handler Lane refuses, and Lane saves its settings
- **THEN** the handler is never offered or launched, and its entry is still in config.json

### Requirement: Discover browser profiles
Lane SHALL discover Gecko and Chromium profiles from XDG desktop files plus `profiles.ini` / `Local State`.

#### Scenario: Gecko profile discovery
- **WHEN** a Gecko browser (Firefox, Zen, LibreWolf, Floorp, Waterfox) is installed with a `profiles.ini`
- **THEN** Lane lists each profile as a destination

#### Scenario: Chromium profile discovery
- **WHEN** a Chromium browser (Brave, Chrome, Edge, Vivaldi, Opera) has profiles in `Local State`
- **THEN** Lane lists each profile as a destination

#### Scenario: Desktop entry sets variables
- **WHEN** a browser's entry is `Exec=env MOZ_X11=1 firefox %u`
- **THEN** Lane launches `firefox` with `MOZ_X11=1` added to its environment
