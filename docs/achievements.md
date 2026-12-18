# Recomp Achievements

The port supports [Recomp Achievements](https://github.com/elripalda/RecompAchievements), the achievement system
in RecompLauncher. The SDK is vendored in `third_party/recomp_achievements/` (Recomp Achievements License 1.0,
free for any game) and linked into the port on Windows and Linux; the Switch build skips it.

This port is a recompiled PC executable, not a console, so it uses the **events** source only: the game fires
named events from its own code, and the achievement list hosted by RecompLauncher maps each name to an
achievement. There is no console memory and no memory rules.

## What the port calls

| Call | Where |
| --- | --- |
| `rl_ach_set_info("sh3-pc", PORT_VERSION)` | `main` in `src/runtime/rt_core.c` |
| `rl_ach_init("", NULL, NULL)` | `main` in `src/runtime/rt_core.c`, once at launch |
| `rl_ach_frame()` | `rt_ach_frame` in `src/runtime/rt_core.c`, called once per presented frame in `src/d3d8/d3d8.c` |
| `rl_ach_event("first_save")` | `rt_ach_frame` in `src/runtime/rt_core.c`, the first time a save file appears in `savedata/` after the game started |

Outside RecompLauncher (`RL_SESSION` not set) every call returns at once, so the port behaves the same.

## Events

| Event | Fired when | Achievement in the starter list |
| --- | --- | --- |
| `first_save` | a new file appears in `savedata/` in the game folder (saves already there at launch do not count) | First Save, 5 points, progression |

Firing an event twice is fine: an achievement unlocks once. Use short, stable names.

### Adding an event

Put `rl_ach_event("name");` in the code that sees the milestone - a boss flag, an ending, a room, the first
load - then add it to the list:

```c
/* src/game/... where the game decides the milestone */
rl_ach_event("boss_god");
```

`src/game/sh3.c` holds the hand-written game wrappers; a real story event needs one of the game's own variables
or a hooked function, which is why only `first_save` exists so far (the runtime can see save files without the
game's code). Event names in `src/runtime/rt_core.c`, `src/game/sh3.c` and the list must match.

If a save file already has progress, call `rl_ach_save_loaded()` and then `rl_ach_event_earlier("name")` for
each milestone the save has, when a load hook exists. There is no load hook in this port yet.

## List

`docs/achievements-list.json` is a starter list for RecompLauncher (`"source": "events"`,
`"game": "sh3-pc"`, `"console": "ps2"` because Silent Hill 3 is a PS2 title). The full list is hosted by
RecompLauncher: claim the recomp at <https://recompstore.com/hub> and write the list under PC recomps,
Achievements, or send the recomp to the RecompLauncher team and they write it with you.

## Testing

Set `RL_ACH_TEST=<path to a list.json>` when starting the port. The SDK then reads the list from the file,
does not need RecompLauncher, and writes `rl_achievements_test.log` beside its working folder with what it
received. `first_save` can be tested by saving in game.
