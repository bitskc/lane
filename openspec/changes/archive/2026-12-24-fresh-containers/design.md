## Decisions

- Compare the time and size of containers.json, only for profiles that already
  have containers. No file watcher: browsers rewrite profile files often.
- Ids stay on userContextId, so rules, names and order follow a rename.
- A missing or half-written file keeps the last list that could be read.
