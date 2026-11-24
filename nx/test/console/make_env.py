# Writes the console session (nx/test/console/env.txt) and, with the same
# steps but each state held 2-3 s instead of 10-12, nx/test/console-quick/env.txt:
# the emulator run that checks the session goes through, in a fraction of the
# time. Run: python nx/test/console/make_env.py
import os

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
QUICK = False


def enter_map(m):
    # load, pass the pregame screen with the menu cursor, skip the cutscene, wait for play
    return "|".join([
        f"2000:spdevmap {m}", "0:@waitlevel 240", "1000:@cursor -2000 -2000", "300:@cursor 600 450",
        "500:@key mouse1", "1000:@skipcam 60", "0:@waitgame 60", "0:god", "0:notarget", "0:@mem",
    ])


def still(label, secs=12):
    # Standing still: the same scene in every state, so states compare.
    ms = max(2000, secs * 250) if QUICK else secs * 1000
    return "|".join([f"0:set nx_abLabel {label}", f"0:@mark state {label}", f"{ms}:@mem"])


def wait(mode):
    return f"0:set nx_swapWait {mode}"


def scale(s):
    # nx_vidRestart: a vid_restart that keeps the Switch's resolution, scaled.
    return "|".join([f"0:set nx_resolutionScale {s}", "0:nx_vidRestart", "0:@waitgame 90", "3000:@mem"])


def states():
    # A, W1, W2: 1280x720 with nx_swapWait 0 (as shipped), 1 (glFinish), 2
    # (fence, sleeping); S, SW1, SW2 the same at 960x540; A2: A again.
    return [wait(0), still("A"), wait(1), still("W1"), wait(2), still("W2"), wait(0),
            scale(0.75), still("S"), wait(1), still("SW1"), wait(2), still("SW2"), wait(0),
            scale(1), still("A2")]


def toggle(label, cvar, value, back):
    # One renderer setting changed alone, then put back.
    return [f"0:set {cvar} {value}", still(label, 10), f"0:set {cvar} {back}"]


def latched(label, sets, back):
    # Settings that need a vid_restart (nx_vidRestart keeps the resolution).
    on = [f"0:set {c} {v}" for c, v in sets] + ["0:nx_vidRestart", "0:@waitgame 90", "3000:@mem"]
    off = [f"0:set {c} {v}" for c, v in back] + ["0:nx_vidRestart", "0:@waitgame 90", "3000:@mem"]
    return on + [still(label, 10)] + off


def gpu_states():
    # What each renderer feature costs the GPU, at 1280x720 standing still:
    # each one off (or lighter) alone for 10 s; B is the reference before them.
    reference = ["0:set r_dynamiclight 1", "0:set r_textureMode GL_LINEAR_MIPMAP_LINEAR", "0:set r_fastsky 0",
                 "0:set r_drawSun 1", "0:set r_flares 1", "0:set r_lodbias 0", "0:set r_wolffog 1",
                 "0:set r_picmip 0", "0:set r_detailtextures 1", "0:nx_vidRestart", "0:@waitgame 90", "3000:@mem"]
    return (reference + [still("B", 10)] +
            toggle("dlight", "r_dynamiclight", 0, 1) +
            toggle("bilinear", "r_textureMode", "GL_LINEAR_MIPMAP_NEAREST", "GL_LINEAR_MIPMAP_LINEAR") +
            toggle("fastsky", "r_fastsky", 1, 0) +
            toggle("nosun", "r_drawSun", 0, 1) +
            toggle("noflares", "r_flares", 0, 1) +
            toggle("lod2", "r_lodbias", 2, 0) +
            toggle("nofog", "r_wolffog", 0, 1) +
            latched("picmip1", [("r_picmip", 1)], [("r_picmip", 0)]) +
            latched("nodetail", [("r_detailtextures", 0)], [("r_detailtextures", 1)]) +
            [still("B2", 10)])


# Walk, turn, fire: ~17 s of play by script.
PLAY = "|".join([
    "0:@hold lup 3000", "0:@hold rright 500", "0:@hold lup 3000", "0:@hold rleft 1000",
    "0:@key zr", "500:@hold lup 3000", "0:@hold rright 500", "0:@hold lup 3000", "0:@hold ldown 2000",
])

HEADER = """# Return to Castle NX -- console test session kit4 (docs/TESTING.md, LEIA-ME.txt).
# Whether waiting for the GPU before a frame goes to the screen (nx_swapWait)
# turns 30 fps into 60. On forest and escape1, standing still, by nx_abLabel:
# A, W1, W2 at 1280x720 with nx_swapWait 0, 1 (glFinish), 2 (fence, sleeping);
# S, SW1, SW2 the same at 960x540; A2 is A again (the null control). Then, at
# 1280x720 with the renderer's defaults set (r_dynamiclight 1, trilinear, sky,
# sun, flares, lodbias 0, fog, picmip 0, detail textures), each feature off
# alone: what it costs the GPU (B and B2 are the reference). Then the tester
# plays escape1 with nx_swapWait 2. RTC_PROFILE and RTC_CORES_LOG show where
# the time goes. Logs: sdmc:/return-to-castle/logs/
"""


def build(error_dialog):
    steps = ["15000:@mark main menu done" if not QUICK else "8000:@mark main menu done", "0:cvarlist r_"]
    steps += [enter_map("forest")] + states() + gpu_states() + ["0:set nx_abLabel play", PLAY]
    steps += [enter_map("escape1")] + states() + gpu_states() + ["0:set nx_abLabel play", PLAY]
    # The tester plays with the fence wait (2); the log shows whether it holds 60 fps.
    steps += [wait(2), "0:set nx_abLabel manual", "0:@mark automatic part done, manual part starts"]
    script = "|".join(steps)
    settings = [
        "RTC_ARGS=+set developer 0", "RTC_PERF_LOG=1", "RTC_PROFILE=2", "RTC_CORES_LOG=5", "RTC_SYS_LOG=10",
        "RTC_HITCH_MS=50", "RTC_HANG_SECS=5", f"RTC_ERROR_DIALOG={error_dialog}", "RTC_MESA_CACHE=1",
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
