## Decisions

- Watch the application folders (QFileSystemWatcher) and, on Windows,
  Software\Clients\StartMenuInternet (RegNotifyChangeKeyValue).
- Wait for three quiet seconds, then compare the program list. Unrelated files
  such as mimeinfo.cache change nothing.
- Never rescan under an open picker or a click being routed.
- Not watched: profiles.ini and Local State. Chromium rewrites Local State
  constantly, so this needs its own design.
