# Snap browser profiles

## Why
Ubuntu's Firefox and Chromium are snaps. Their profiles live under `~/snap`,
which Lane did not read, so they showed as one "Default" entry (or showed the
profiles of an old deb install).

## What Changes
- A desktop entry that launches `/snap/bin/firefox` or `/snap/bin/chromium`
  reads that snap's own profile store.
- `/var/lib/snapd/desktop/applications` is scanned.
- The old `browser:<app>:default` id still resolves to the default profile.
