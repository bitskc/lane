## Why

A link that opened in the wrong browser from a saved choice, a web app or the
fallback could not be sent elsewhere without finding and clicking it again.

## What Changes

The notification after a silent open says why and offers "Choose again".

## Capabilities

- `lane`: ADDED Choose again after a silent open.

## Impact

One link is held in memory, the newest, and only until it is used. It is not
written anywhere and is not a history, whether recent links are on or off.
Nothing is added when notifications are off.
