# Writes the console session (nx/test/console/env.txt) and, with the same
# steps but each state held 2 s instead of 5, nx/test/console-quick/env.txt:
# the emulator run that checks the session goes through, in a fraction of the
# time. Run: python nx/test/console/make_env.py
import os

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
QUICK = False

# kit17: kit16's session (it did not run on a console), then the gyro and the
# aim assist by hand (below).
# kit16: two CPU cuts for dam at its start, where kit15 docked ran at 34 fps
# (the main thread's CPU 16.1 ms): the dynamic lights' vertex loop in NEON
# (nx_dlightNeon) and the splines' distances summed once (nx_splineCache).
# Both switch at once, without a reload: each map is loaded once per mode and
# stood still in, the cuts on (1) and off (0) in the order 1, 0, 0, 1 so a
# drift over the minutes falls on both alike. No walking: dam reloads itself
# 10-15 s after kit15's walk, and a map command in that window is lost.
# Handheld only: the main thread's CPU a frame is measured whatever the
# refresh waits, at the same CPU clock as docked (1020 MHz), so the milliseconds
# a cut saves handheld are the ones it saves docked (kit15: docked costs
# 0.2-0.3 ms more a frame in cgame and the front end, the same in both arms).
# A warm-up load of escape1 first; then state A: dam, then escape1 (dynamic
# lights at its start too). The normal build (no PGO: its profile is for the
# code before the cuts).
MAPS = ["dam", "escape1"]
CUTS = {1: "0:set nx_dlightNeon 1|0:set nx_splineCache 1", 0: "0:set nx_dlightNeon 0|0:set nx_splineCache 0"}
ORDER = [(1, "a"), (0, "a"), (0, "b"), (1, "b")]
ALL_ON = ("0:set nx_pakPrefetch 0|0:set nx_loadDrawMs 100|0:set nx_pakSmallRead 1|0:set nx_logAsync 0"
          "|0:set nx_texStage 1")
STATES = [
    ("A", "handheld", ALL_ON),
]
# Before each state, the mode it needs: (mode, seconds to wait). The wait runs
# in play, at the end of the state before (the warm-up for D).
MODES = {}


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


HEADER = """# Return to Castle NX -- console test session kit17 (docs/TESTING.md, LEIA-ME.txt).
# Since kit15: two CPU cuts for dam (dynamic lights in NEON, splines' distances
# summed once), each switched on and off while standing still, handheld; the
# gyro's rework and a stronger aim assist. Start the game out of the dock and
# leave it there; nothing to press until the gyro part. dam, then escape1.
# Then escape1 again for the gyro and the aim assist: the lines on
# screen say when to leave the console on a table, hold it still and turn it
# slowly; after that, free play. Quit from HOME when done.
# Logs: sdmc:/return-to-castle/logs/
"""


def say_for(text, secs):
    # The line on screen every 5 s for secs (the notify lines fade).
    every = 2 if QUICK else 5
    n = max(1, secs // every)
    return "|".join([f"0:@say {text}"] + [f"{every * 1000}:@say {text}" for _ in range(n - 1)] + [f"{every * 1000}:@mark said"])


def gyro_part():
    # The gyro (nx_gyroLog 1: how far it turned the view every 0.5 s) at rest,
    # held still and turned slowly, each under its own label; then free play
    # with the aim assist at its most (nx_aimAssistLog 1), quit from HOME.
    # nx_gyroDrift is archived: a config saved by the first version of the
    # rework keeps 0 (loose) over the new default, so it is set here.
    hold = 4 if QUICK else 15
    return "|".join([
        "0:@mark state G: gyro and aim assist by hand",
        "0:set nx_abLabel LG", "2000:spdevmap escape1", "0:@waitlevel 240", "0:set nx_abLabel -",
        "1000:@cursor -2000 -2000", "300:@cursor 600 450", "500:@key mouse1", "1000:@skipcam 60",
        "0:@waitgame 60", "0:god",
        "0:set nx_gyro 1", "0:set nx_gyroDrift 1", "0:set nx_gyroLog 1", "0:set nx_aimAssist 1", "0:set nx_aimAssistLog 1",
        say_for("GIROSCOPIO - ponha o console na mesa e nao toque nele", 5),
        "0:set nx_abLabel gyro-rest", say_for("console na mesa - nao toque", hold), "0:set nx_abLabel -",
        say_for("agora segure o console o mais parado que conseguir", 5),
        "0:set nx_abLabel gyro-still", say_for("segure parado", hold), "0:set nx_abLabel -",
        say_for("agora gire devagar para a esquerda e para a direita", 5),
        "0:set nx_abLabel gyro-slow", say_for("gire devagar", hold), "0:set nx_abLabel -",
        "0:set nx_abLabel free",
        say_for("JOGO LIVRE - giroscopio ligado e mira assistida no maximo - saia pelo HOME quando terminar", 15),
    ])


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
    steps += ["0:set nx_abLabel -", "0:@mark automatic part done", gyro_part()]
    if QUICK:
        steps += ["10000:set nx_abLabel -", "0:@mark session done", "3000:quit"]
    script = "|".join(steps)
    settings = [
        "RTC_ARGS=+set developer 0", "RTC_PERF_LOG=1", "RTC_PROFILE=2", "RTC_CORES_LOG=5", "RTC_SYS_LOG=10",
        "RTC_HITCH_MS=50", "RTC_HANG_SECS=5", "RTC_FS_CENSUS=10", f"RTC_AUTO_EXIT_SECS={300 if QUICK else 2400}", f"RTC_ERROR_DIALOG={error_dialog}", "RTC_MESA_CACHE=1",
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
