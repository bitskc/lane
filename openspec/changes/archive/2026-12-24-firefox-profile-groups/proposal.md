# List every profile of a Firefox profile group

## Why
Firefox's profile manager keeps its profiles in a SQLite database.
`profiles.ini` names only one of each group, the one last in use, so Lane
showed one of them and lost the others, and the listed one changed when the
user switched.

## What Changes
- Read `Profile Groups/<StoreID>.sqlite`, read-only, and list every profile
  in it under the name Firefox shows.
- Link Qt Sql.
