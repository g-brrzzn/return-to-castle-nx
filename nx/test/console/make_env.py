import os
os.chdir(r'E:\Projects\return-to-castle-nx')

def enter_map(m):
    # load, pass the pregame screen with the menu cursor, skip the cutscene, wait for play
    return "|".join([
        f"2000:spdevmap {m}", "0:@waitlevel 240", "1000:@cursor -2000 -2000", "300:@cursor 600 450",
        "500:@key mouse1", "1000:@skipcam 60", "0:@waitgame 60", "0:god", "0:notarget", "0:@mem",
    ])

def still(label, secs=12):
    # Standing still: the same scene in every state, so states compare.
    return "|".join([f"0:set nx_abLabel {label}", f"0:@mark state {label}", f"{secs * 1000}:@mem"])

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

# Walk, turn, fire: ~17 s of play by script.
PLAY = "|".join([
    "0:@hold lup 3000", "0:@hold rright 500", "0:@hold lup 3000", "0:@hold rleft 1000",
    "0:@key zr", "500:@hold lup 3000", "0:@hold rright 500", "0:@hold lup 3000", "0:@hold ldown 2000",
])

steps = ["15000:@mark main menu done"]
steps += [enter_map("forest")] + states() + ["0:set nx_abLabel play", PLAY]
steps += [enter_map("escape1")] + states() + ["0:set nx_abLabel play", PLAY]
# The tester plays with the fence wait (2); the log shows whether it holds 60 fps.
steps += [wait(2), "0:set nx_abLabel manual", "0:@mark automatic part done, manual part starts"]
script = "|".join(steps)

text = f"""# Return to Castle NX -- console test session kit4 (docs/TESTING.md, LEIA-ME.txt).
# Whether waiting for the GPU before a frame goes to the screen (nx_swapWait)
# turns 30 fps into 60. On forest and escape1, standing still, by nx_abLabel:
# A, W1, W2 at 1280x720 with nx_swapWait 0, 1 (glFinish), 2 (fence, sleeping);
# S, SW1, SW2 the same at 960x540; A2 is A again (the null control). Then the
# tester plays escape1 with nx_swapWait 2. RTC_PROFILE and RTC_CORES_LOG show
# where the time goes. Logs: sdmc:/return-to-castle/logs/
RTC_ARGS=+set developer 0
RTC_PERF_LOG=1
RTC_PROFILE=2
RTC_CORES_LOG=5
RTC_SYS_LOG=10
RTC_HITCH_MS=50
RTC_HANG_SECS=5
RTC_ERROR_DIALOG=1
RTC_MESA_CACHE=1
RTC_CMD_SCRIPT={script}
"""
open('nx/test/console/env.txt', 'w', encoding='utf-8', newline='\n').write(text)
print(len(script), script.count('|') + 1, 'steps')
