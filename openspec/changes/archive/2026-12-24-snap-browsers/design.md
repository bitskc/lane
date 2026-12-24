# Design

Same shape as the Flatpak case: the Exec= line says how the browser is packaged,
and a column in the profile-root table says where that package keeps profiles.
Unlike Flatpak there is no fallback to the native store, so the two never mix.
Snaps see the home directory at its real path, so `--profile` needs no rewrite.

Facts and sources (checked 2026-12-24):

- Firefox snap sets `HOME: $SNAP_USER_COMMON` and `MOZ_LEGACY_HOME: 1`, so
  profiles are in `~/snap/firefox/common/.mozilla/firefox`:
  https://github.com/canonical/firefox-snap/blob/stable/snapcraft.yaml
  (`firefox.launcher` also imports old profiles into `$SNAP_USER_COMMON/.mozilla`).
- Chromium snap sets `CHROME_CONFIG_HOME: $SNAP_USER_COMMON`, so the user data
  directory is `~/snap/chromium/common/chromium`:
  https://git.launchpad.net/~chromium-team/chromium-browser/+git/snap-from-source/tree/snapcraft.yaml
- snapd names desktop files `<snap>_<file>.desktop` in
  `/var/lib/snapd/desktop/applications` and rewrites Exec= to
  `/snap/bin/<app>`; 2.60 also prefixes `env BAMF_DESKTOP_FILE_HINT=...`:
  https://github.com/canonical/snapd/blob/2.60/wrappers/desktop.go
- Arch and Fedora mount snaps at `/var/lib/snapd/snap`:
  https://github.com/canonical/snapd/blob/master/dirs/dirs.go

Other browser snaps (Brave, Opera, ...) are left as before: their profile
directories are not confirmed.
