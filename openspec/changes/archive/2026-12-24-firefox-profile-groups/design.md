# Design

## Source
Firefox's `toolkit/profile` (SelectableProfileService): one database per
group, table `Profiles(id, path, name, ...)` in WAL mode; `path` is relative
to the Firefox data directory. A `[ProfileN]` section with `StoreID` names
the group, and its `Path` follows the profile last in use.

## Not writing
The connection is read-only with a 100 ms busy timeout and a unique name that
is removed again. When both `-wal` and `-shm` exist (Firefox is running) it
opens with `mode=ro`, so changes still in the log show. Otherwise it opens
with `immutable=1`, which creates no side files and takes no locks, and works
in a folder that cannot be written. After a crash that left a log without its
index, the log is ignored until Firefox runs again.

## Trust
Lane does not own these files. The store id must be letters, digits or
hyphens, since it becomes a file name. A profile path must be relative and
stay inside the data directory (checked on the text, so a linked profile
directory still works), and must exist with `prefs.js`.

## Ids and order
Ids stay `browser:<app>:<folder>`. The group's profiles are placed, in
database order, where its `profiles.ini` section is, so switching profile
changes neither ids nor order.

## Fallback
Any failure to read lists exactly what `profiles.ini` says.

## Not covered
A profile outside the Firefox data directory is listed only while
`profiles.ini` names it.
