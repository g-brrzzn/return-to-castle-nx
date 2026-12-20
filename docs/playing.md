# Playing and testing

[docs](README.md) › Playing and testing

For players who have installed the port ([README](../README.md#how-to-install)) and want to play, change a setting
or send logs.

## What goes on the SD card

```text
sdmc:/
  switch/
    return-to-castle-nx.nro          the game
  return-to-castle/
    main/
      pak0.pk3  sp_pak1.pk3  sp_pak2.pk3  sp_pak3.pk3  (sp_pak4.pk3)   your game files
      wolfconfig.cfg                 your settings (written by the game)
      save/                          your saves (written by the game)
    cache/                           Mesa's shader cache folder (stays empty; safe to delete)
    logs/                            the log of the last two runs
    env.txt                          optional: settings for tests (docs/settings.md)
```

The `.pk3` files come from the `Main` folder of your PC install (retail, GOG or Steam, with the latest official
patch). `sp_pak4.pk3` is only in some editions (Game of the Year); copy it if you have it.

## Starting the game

**Start it by title override:** hold R while opening any installed game, then pick the app in the Homebrew Menu. That
runs it as an application, with the console's full memory. Every console test so far ran this way.

From the album (applet mode) the system gives homebrew much less memory; the game uses 480-610 MB in play, so it
may not fit there. **UNVERIFIED**: not tried.

## Controls

| Button | In play | In menus |
|---|---|---|
| Left stick | Move (click: sprint) | Menu cursor |
| Right stick | Look (click: crouch) | Menu cursor |
| ZR / ZL | Fire / binoculars and scopes | |
| R / L | Next weapon / alternate fire mode | |
| B / A | Jump / use | Back / click |
| Y / X | Reload / kick | |
| D-pad | Previous weapon, use item, lean left and right | Arrow keys |
| + / - | Menu / notebook | Back |

- **Pause menu (+):** X makes a quick save; Y loads it after asking (A loads, B cancels).
- **Saving with a name:** the Save page opens with one filled in (map, date and time): A on Save is enough. Picking
  another name opens the Switch's keyboard.
- **Cutscenes:** A, B or + skips them.
- The layout is applied once and saved with your settings, so changes made in the game's controls menu stay.
- **Aim assist:** near an enemy the right stick turns slower, and while either stick moves the view turns a little
  toward him (never on its own). Options > Controls > Misc > Aim Assist sets how much, from off (left end) to the
  most; it starts in the middle. In the upper half it is clearly stronger, and when a new enemy comes near the
  crosshair while you aim, the view takes a short quick pull onto him. Friendly characters are left alone.
- **Options > Controls > Misc** also has Look Speed (the right stick's turning), Invert Look, Gyro Aiming (off), Gyro
  Sensitivity and Vibration (shots, damage, explosions nearby; off at the left end)
  ([settings](settings.md#controls)).

## Saves and settings

- Saves are in `sdmc:/return-to-castle/main/save/`, in the game's own format (whether they load in iortcw on a PC
  has not been tried).
- Settings are in `wolfconfig.cfg` beside them. Deleting it brings back the defaults (the port applies its own
  once more).
- Uninstalling: delete `return-to-castle-nx.nro` and the `return-to-castle` folder (that removes your saves too:
  copy `save/` first if you want them).

## Changing a setting

The Switch has no keyboard for the game's console, so settings go in `sdmc:/return-to-castle/env.txt`:

```text
RTC_ARGS=+set nx_gyro 1 +set nx_uiCursorSpeed 300
```

Every setting, with what it does: [settings.md](settings.md).

## Sending logs

The game always writes its log to `sdmc:/return-to-castle/logs/return-to-castle-nx.log` (the run before is kept as
`return-to-castle-nx.prev.log`).

1. If something goes wrong in play, **mark the moment**: hold ZL + ZR and click the left stick. The log gets a
   `[RTC-MARK]` line at that frame.
2. Close the game (HOME, then X).
3. Send `return-to-castle-nx.log` (and `profile.txt` if a test session wrote one), with what you saw and roughly
   when. Open an issue with the bug report template.

**Never send the game's files (`.pk3`), saves you do not want public, or keys.** The log holds no personal data:
paths, settings, timings and the game's own messages.

## Test sessions

A console test session ("kit") is a folder with its own `README` in Portuguese (`LEIA-ME.txt`): copy its `sd/` to the
card's root and follow the steps. It puts an `env.txt` on the card; rename it to `env-teste.txt` afterwards to play
normally. How sessions are made: [TESTING.md](TESTING.md#console-sessions).
