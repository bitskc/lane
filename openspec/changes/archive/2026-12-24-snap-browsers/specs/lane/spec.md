## ADDED Requirements

### Requirement: Discover snap browser profiles
Lane SHALL read the profiles of the Firefox and Chromium snaps from
`~/snap/<name>/common/`, and SHALL keep them separate from native and Flatpak
installs of the same browser.

#### Scenario: Snap beside a native install
- **WHEN** both a deb Firefox and the Firefox snap have profiles
- **THEN** each desktop entry lists only its own profiles
- **AND** a saved `browser:firefox_firefox:default` id opens the snap's default profile
