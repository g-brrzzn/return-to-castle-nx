# Writes the console session (nx/test/console/env.txt) and, with the same
# steps but each state held 2 s instead of 5, nx/test/console-quick/env.txt:
# the emulator run that checks the session goes through, in a fraction of the
# time. Run: python nx/test/console/make_env.py
import os

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
QUICK = False

# kit16: two CPU cuts for dam at its start, where kit15 docked ran at 34 fps
# (the main thread's CPU 16.1 ms): the dynamic lights' vertex loop in NEON
# (nx_dlightNeon) and the splines' distances summed once (nx_splineCache).
# Both switch at once, without a reload: each map is loaded once per mode and
# stood still in, the cuts on (1) and off (0) in the order 1, 0, 0, 1 so a
# drift over the minutes falls on both alike. No walking: dam reloads itself
# 10-15 s after kit15's walk, and a map command in that window is lost.
# A warm-up load of escape1 first; in play, the script asks on screen for the
# console to go into the dock (@waitmode: its line shows in play, not over the
# menus), then state D (1920x1080): dam, then escape1 (dynamic lights at its
# start too); in escape1's play it asks for the console to come out, and state
# A (handheld) does the same. The normal build (no PGO: its profile is for
# the code before the cuts).
# If the console never docks or undocks, @waitmode gives up and the session
# goes on; [RTC-APPLET] and the [RTC-CMD] @waitmode lines say which mode ran.
MAPS = ["dam", "escape1"]
CUTS = {1: "0:set nx_dlightNeon 1|0:set nx_splineCache 1", 0: "0:set nx_dlightNeon 0|0:set nx_splineCache 0"}
ORDER = [(1, "a"), (0, "a"), (0, "b"), (1, "b")]
ALL_ON = ("0:set nx_pakPrefetch 0|0:set nx_loadDrawMs 100|0:set nx_pakSmallRead 1|0:set nx_logAsync 0"
          "|0:set nx_texStage 1")
STATES = [
    ("D", "docked, 1920x1080", ALL_ON),
    ("A", "handheld", ALL_ON),
]
# Before each state, the mode it needs: (mode, seconds to wait). The wait runs
# in play, at the end of the state before (the warm-up for D).
MODES = {"D": ("docked", 120), "A": ("handheld", 120)}


def enter_map(m, lab):
    # The load runs under its state's label (L<state>), so the profile and the
    # [RTC-LOAD] lines split by state.
    return "|".join([
        f"0:set nx_abLabel L{lab}", f"2000:spdevmap {m}", "0:@waitlevel 240", "0:set nx_abLabel -",
        "1000:@cursor -2000 -2000", "300:@cursor 600 450", "500:@key mouse1", "1000:@skipcam 60",
        "0:@waitgame 60", "0:god", "0:notarget",
    ])


def play(label):
    # Walk and turn, as the level test does; god mode is on.
    hold = 1000 if QUICK else 3000
    return "|".join([f"0:set nx_abLabel {label}", f"0:@mark state {label}", f"0:@hold lup {hold}",
                     "0:@hold rright 600", f"0:@hold lup {hold}", "0:@hold rleft 1200", f"0:@hold lup {hold}",
                     "0:set nx_abLabel -"])


def still(label, secs=6):
    ms = 2000 if QUICK else secs * 1000
    return "|".join([f"0:set nx_abLabel {label}", f"0:@mark state {label}", f"{ms}:set nx_abLabel -",
                     "0:screenshotJPEG"])


HEADER = """# Return to Castle NX -- console test session kit16 (docs/TESTING.md, LEIA-ME.txt).
# Since kit15: two CPU cuts for dam (dynamic lights in NEON, splines' distances
# summed once), each switched on and off while standing still. Start the game
# out of the dock. In play, when the screen says so, put the console in the
# dock; in escape1, when it says so again, take it out. The rest is automatic:
# dam and escape1 docked, then in handheld. The game quits by itself.
# Logs: sdmc:/return-to-castle/logs/
"""


def build(error_dialog):
    steps = ["15000:@mark main menu" if not QUICK else "8000:@mark main menu"]
    # The warm-up: the first loads read a cold card; not compared.
    steps += ["0:@mark state W: warm-up (not compared)", ALL_ON, enter_map("escape1", "W")]
    for lab, what, cvars in STATES:
        if lab in MODES:
            mode, secs = MODES[lab]
            steps += [f"0:@waitmode {mode} {10 if QUICK else secs}"]
        steps += [f"0:@mark state {lab}: {what}", cvars]
        for m in MAPS:
            steps += [enter_map(m, lab)]
            for v, n in ORDER:
                steps += [CUTS[v], "1000:@mark cuts " + str(v), still(f"{m}-{lab}{v}{n}", 8)]
            steps += [CUTS[1]]
    steps += ["0:set nx_abLabel -", "0:@mark session done", "3000:quit"]
    script = "|".join(steps)
    settings = [
        "RTC_ARGS=+set developer 0", "RTC_PERF_LOG=1", "RTC_PROFILE=2", "RTC_CORES_LOG=5", "RTC_SYS_LOG=10",
        "RTC_HITCH_MS=50", "RTC_HANG_SECS=5", "RTC_FS_CENSUS=10", "RTC_AUTO_EXIT_SECS=900", f"RTC_ERROR_DIALOG={error_dialog}", "RTC_MESA_CACHE=1",
        "RTC_CMD_SCRIPT=" + script,
    ]
    return script, HEADER + "\n".join(settings) + "\n"


def write(path, text):
    path = os.path.join(ROOT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


script, text = build(1)
write("nx/test/console/env.txt", text)
print("console:", len(script), "chars,", script.count("|") + 1, "steps")

QUICK = True
script, text = build(0)
write("nx/test/console-quick/env.txt",
      "# Generated by nx/test/console/make_env.py: the console session with short states, for the emulator.\n" + text)
print("quick:", len(script), "chars,", script.count("|") + 1, "steps")
