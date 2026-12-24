## Why

When a second Lane could not hand its link to the running one (hung, or not
ours), it logged and exited. The click did nothing and the link was gone.

## What Changes

The second process shows a window that names the problem, lists the link and
copies it. Later failures add to that window. A background start stays silent.

## Capabilities

- `lane`: ADDED Failed hand-off keeps the link.

## Impact

SingleInstance returns the failure instead of ending the process. No browser is
opened and nothing is killed: how to end the running Lane is said in words.
