## Why

After unzipping a new version elsewhere, the old Lane keeps answering: the new one hands over and exits, so nothing tells the user they are still on the old copy.

## What Changes

- The hand-over carries the sender's program path.
- On a plain start from another path, the running Lane says its version and folder and asks to be quit first.
- README gets the Windows update steps. No self-update.

## Impact

src/app/SingleInstance.{h,cpp}, src/app/main.cpp. The new payload field is optional on both sides.
