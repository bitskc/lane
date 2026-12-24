## MODIFIED Requirements

### Requirement: Route links
Lane SHALL route in order: explicit rules, path-scoped remembered destination, unique PWA scope, picker policy, default target. A saved target id that discovery merged into another target SHALL resolve to that target everywhere a target id is stored.

#### Scenario: Rule wins
- **WHEN** a URL matches an explicit rule
- **THEN** Lane opens it in the rule target immediately, with no hold

#### Scenario: Path-scoped memory
- **WHEN** the user remembers a destination for `github.com/bitskc`
- **THEN** Lane opens `github.com/bitskc/*` there, and other `github.com` paths still ask

#### Scenario: Merged duplicate container
- **WHEN** a rule, remembered destination or default names a container that was merged into another container of the same name
- **THEN** Lane opens the container that was kept, and the entry is not reported as broken

#### Scenario: Empty link
- **WHEN** Lane is asked to open an empty URL
- **THEN** it does nothing and shows no picker

### Requirement: Discover containers
Firefox/Zen containers (contextual identities) SHALL be destinations where `containers.json` exists and a protocol-handler extension is present. Containers of one profile whose names are exactly equal SHALL be one destination, the first in file order.

#### Scenario: Container target
- **WHEN** a profile has containers and a protocol-handler extension
- **THEN** Lane lists each container as a destination and launches it via `ext+container:` argv

#### Scenario: Names that differ in case
- **WHEN** a profile has the built-in "Work" and a user-made "work"
- **THEN** both are destinations

### Requirement: CLI without daemon
`lane --list` and `lane --explain URL` SHALL work without the unique daemon. `--explain` SHALL resolve the link the same way a click does and print both the URL used for matching and the URL that would open. Several URLs on one command line SHALL each be opened, in order.

#### Scenario: Explain
- **WHEN** the user runs `lane --explain https://example.com`
- **THEN** Lane prints the routing decision and exits

#### Scenario: Several URLs
- **WHEN** the user runs `lane https://a.example https://b.example` and both need the picker
- **THEN** the picker for `b.example` opens after the one for `a.example` is closed

### Requirement: Strip tracking parameters
When tracking parameter stripping is enabled (`stripTrackingParams: true`), Lane SHALL remove well-known surveillance and campaign query parameters from HTTP and HTTPS URLs before matching rules or routing to a destination. Non-tracking query parameters SHALL remain unmodified in their exact byte order and encoding. The rest of the URL (scheme, host, path, fragment) SHALL NOT be re-encoded or altered. Parameters are separated by `&` only; `;` is data.

Lane SHALL remove identity keys, which landing pages read to recognise the reader, from `matchUrl` only and SHALL keep them in `openUrl`. Every other listed key is removed from both.

The stripping rule SHALL match:
1. Any query parameter whose percent-decoded key starts with `utm_` (case-insensitive).
2. Known global tracker keys (case-insensitive): `fbclid`, `gclid`, `gbraid`, `wbraid`, `msclkid`, `twclid`, `_ga`, `_gl`, `dclid`, `yclid`, `ttclid`, `li_fat_id`, `rb_clickid`, `s_cid`, `wickedid`, `igshid`; plus any key with prefix `hsa_` (case-insensitive). `ref` is NOT a tracker and is never stripped.
3. Host-scoped tracker keys: `si` SHALL be stripped only when the host is `youtube.com`, `youtu.be`, `music.youtube.com`, or `open.spotify.com`.
4. Identity keys (case-insensitive, `matchUrl` only): `mkt_tok`, `mc_eid`, `mc_cid`, `_hsenc`, `_hsmi`, `oly_enc_id`, `oly_anon_id`, `vero_id`.

#### Scenario: Campaign tracking parameters stripped
- **WHEN** Lane processes a URL containing `https://example.com/article?utm_source=twitter&id=42&fbclid=xyz`
- **AND** `stripTrackingParams` is `true`
- **THEN** Lane sets `matchUrl` to `https://example.com/article?id=42`; because the link is not a wrapped/shortened URL, `openUrl` equals that same clean `matchUrl`

#### Scenario: Stripping must not re-encode parameters or path
- **WHEN** Lane processes `https://bücher.de/café?token=YWJj==&utm_source=x#section?utm_source=y`
- **AND** `stripTrackingParams` is `true`
- **THEN** Lane produces `https://bücher.de/café?token=YWJj==#section?utm_source=y`
- **AND** the host is NOT converted to punycode, the path `/café` is NOT re-encoded, and `token=YWJj==` does NOT have `=` replaced by `%3D`

#### Scenario: Host-scoped tracker parameter (si)
- **WHEN** Lane processes `https://youtu.be/dQw4w9WgXcQ?si=abcdef123456&t=10`
- **THEN** Lane normalizes the URL to `https://youtu.be/dQw4w9WgXcQ?t=10`
- **AND WHEN** Lane processes `https://example.com/?si=search_idx&lang=en`
- **THEN** `si` is preserved as `https://example.com/?si=search_idx&lang=en`

#### Scenario: Case-insensitive and prefix utm stripping
- **WHEN** Lane processes `https://example.com/?UTM_Source=twitter&utm_id=GA123&q=query`
- **THEN** Lane normalizes the URL to `https://example.com/?q=query`

#### Scenario: Non-HTTP schemes ignored
- **WHEN** Lane processes a non-HTTP URL like `mailto:test@example.com?subject=Hello&utm_source=test`
- **THEN** the URL is left unmodified

#### Scenario: Safelinks (O365) wrapped links
- **WHEN** Lane processes an O365-wrapped link containing tracking parameters in the inner target
- **AND** `openUnwrapped` is `false`
- **THEN** trackers are stripped from `matchUrl` for rule evaluation, but `openUrl` remains the original O365 wrapper

#### Scenario: Identity key survives in the opened URL
- **WHEN** Lane processes `https://example.com/lp?mkt_tok=abc&utm_source=x`
- **THEN** `matchUrl` is `https://example.com/lp` and `openUrl` is `https://example.com/lp?mkt_tok=abc`

#### Scenario: Semicolon is data
- **WHEN** Lane processes `https://example.com/?q=foo;utm_source=bar`
- **THEN** the URL is left unmodified

## ADDED Requirements

### Requirement: Rules page tells the truth about unusable references
The Rules page SHALL show when a rule or remembered destination cannot take effect, and SHALL NOT display a different value in place of one it does not recognise.

#### Scenario: Hidden destination
- **WHEN** a rule or remembered destination points at a target the user hid
- **THEN** the page says the target is hidden, and "Clear broken entries" does not remove it

#### Scenario: Unknown Activity
- **WHEN** a rule names an Activity that no running Activity has as id or name
- **THEN** the page shows that value as unknown, not "Any activity"

### Requirement: Clipboard host detection
Lane SHALL treat scheme-less clipboard text as a link only when its host is a public IPv4 address or ends in a TLD-shaped label, and SHALL refuse a bare name ending in a common file extension.

#### Scenario: File name
- **WHEN** the clipboard holds `invoice.zip`, `main.cpp` or `v1.2`
- **THEN** Lane does not offer to open it

#### Scenario: Deliberate address
- **WHEN** the clipboard holds `example.zip/x`
- **THEN** Lane opens `https://example.zip/x`
