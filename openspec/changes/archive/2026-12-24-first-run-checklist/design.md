## Decisions

- One config key, `firstRunSteps`: the manual steps done so far. Its presence is
  what shows the checklist, so existing configs, which lack it, are left alone.
- The default-browser and login ticks are read live from the system and are not
  stored.
- On the Overview page, not in a wizard window.
- The default browser changes only when its button is pressed.
