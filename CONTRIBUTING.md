# Contributing

How changes are made here, so the port stays easy to merge with iortcw and every claim stays measured.

## Where code goes

- **New Switch code goes in `nx/`.** The engine (`SP/`) keeps iortcw's history and its `upstream` remote, so merges
  must stay easy.
- **A change inside `SP/` is a small block**, under `#ifdef __SWITCH__` where it can be, with a comment starting
  `Return to Castle NX:` that says why. Add it to the table in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#changes-inside-sp).
- **Prefer a hook to an edit:** `-Wl,--wrap=<function>` in `nx/platform.mk` puts the port in front of an engine
  function called from another file (not from its own file, nor through a function pointer set there).
- No game data in the repository, ever: no `.pk3`, no extracted files, no saves.

## Every change behind a switch

A change that alters behaviour or speed gets a cvar (or an `env.txt` key) that turns it off, documented in
[docs/settings.md](docs/settings.md). When something breaks on a console the tester turns it off instead of waiting
for a build, and one build can be compared with itself.

## Measuring

The rules are [recomp-playbook](https://github.com/g-brrzzn/recomp-playbook) guide 01:

| Where | Proves | Does not prove |
|---|---|---|
| Build | It compiles and links | That it runs |
| Emulator (Ryubing) | No crash or new error, the same images and game; the CPU work of a change (main thread's CPU time on a fixed scene) | Frame rate, GPU time, how frames reach the screen |
| Console | Speed, memory, the real driver | |

- Every number says where it was measured. Anything not measured on a console is written **UNVERIFIED**.
- Read the clocks (`[RTC-CLOCK]`) before trusting a speed number: two sessions once tuned a GPU that sat at 76.8 MHz.
- Compare only states of one session (by their `ab` label) or scenes of similar load.

## Before sending a change

1. `make -C nx` with no new warnings.
2. In the emulator ([docs/TESTING.md](docs/TESTING.md#emulator-runs)): `h0`, and with game files `smoke` and
   whichever test covers the change (`savemenu`, `aspect`, `level`, `levels`, `bench` for CPU changes).
3. Update the docs it touches: [ARCHITECTURE.md](docs/ARCHITECTURE.md) for files and hooks,
   [settings.md](docs/settings.md) for cvars, [CHANGELOG.md](CHANGELOG.md) for players.

## Console sessions

Only the console measures speed, and a tester's time is scarce: one session answers as much as it can, in a few
minutes. Generate it (`nx/test/console/make_env.py`), run its short form in the emulator first, stage it
(`nx/test/stage_console.ps1 -Label kitN`), and write its results in [docs/progress-log.md](docs/progress-log.md):
build, what changed, expected, measured, found, open. When a later session overturns a conclusion, add **Later
found** to the old entry instead of rewriting it. [docs/TESTING.md](docs/TESTING.md#console-sessions).

## Commits

One topic per commit; the subject says what changed for the game ("Faster loads and saves: …"), the body why and
what was measured. Generic techniques learned here go to recomp-playbook, not to this repository's history.
