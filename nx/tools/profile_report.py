#!/usr/bin/env python3
"""Names the console profiler's samples (nx_profiler.c, RTC_PROFILE=<ms>).

    python nx/tools/profile_report.py profile.txt release/return-to-castle-nx.elf [--label A] [--phase cgame] [--top 25]

The ELF must be the one from the same build as the .nro that ran. Prints, for
the samples kept by the filters:
  - how they split by frame phase and by A/B label (nx_abLabel);
  - how many were waiting in the kernel (a GPU fence, vsync, a lock, sleep);
  - self: the function the main thread was in;
  - inclusive: functions anywhere in the call chain (the chain is a stack scan,
    so it can hold stale entries: read it as "probably calling");
  - for waiting samples, the first caller outside libnx, i.e. what waited.
"""
import argparse
import bisect
import collections
import os
import shutil
import subprocess
import sys


def find_nm():
    for name in ("aarch64-none-elf-nm",):
        path = shutil.which(name)
        if path:
            return path
    exe = "aarch64-none-elf-nm" + (".exe" if os.name == "nt" else "")
    for root in (os.environ.get("DEVKITPRO", ""), r"C:\devkitPro\msys2\opt\devkitpro", r"C:\devkitPro", "/opt/devkitpro"):
        cand = os.path.join(root, "devkitA64", "bin", exe)
        if root and os.path.exists(cand):
            return cand
    sys.exit("aarch64-none-elf-nm not found: set DEVKITPRO or put devkitA64/bin on PATH")


def load_symbols(elf):
    out = subprocess.run([find_nm(), "-n", "-C", "--defined-only", elf], capture_output=True, text=True, check=True).stdout
    addrs, names = [], []
    for line in out.splitlines():
        parts = line.split(" ", 2)
        if len(parts) == 3 and parts[1] in "tTwW":
            addrs.append(int(parts[0], 16))
            names.append(parts[2])
    return addrs, names


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("profile")
    ap.add_argument("elf")
    ap.add_argument("--label", help="only samples with this nx_abLabel")
    ap.add_argument("--phase", help="only samples in a phase containing this text")
    ap.add_argument("--top", type=int, default=25)
    ap.add_argument("--log", action="store_true",
                    help="the first file is the game's log: print its [RTC-CORES] / [RTC-THREADS] lines "
                         "with the creating calls named")
    args = ap.parse_args()

    addrs, names = load_symbols(args.elf)

    def name(off):
        if not off:
            return "?"
        i = bisect.bisect_right(addrs, off) - 1
        return names[i] if i >= 0 else "0x%x" % off

    if args.log:
        import re
        plumbing = ("thread", "pthread", "__", "_", "svc")
        def named(m):
            fn = name(int(m.group(1), 16))
            return fn
        with open(args.profile, encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith(("[RTC-CORES]", "[RTC-THREADS]")):
                    line = re.sub(r"image\+0x([0-9a-f]+)", named, line.rstrip())
                    # keep the first callers that are not libnx / newlib plumbing
                    if " by " in line:
                        head, _, chain = line.partition(" by ")
                        calls = chain.split()
                        useful = [c for c in calls if not c.startswith(plumbing)] or calls
                        line = head + " by " + " < ".join(useful[:3])
                    print(line)
        return

    samples = []          # (phase, label, waiting, count, frames)
    phases, labels = {}, {}
    windows = 0
    with open(args.profile, encoding="utf-8", errors="replace") as f:
        for line in f:
            p = line.split()
            if not p:
                continue
            if p[0] == "window":
                windows += 1
                phases, labels = dict(phases), dict(labels)
            elif p[0] == "phase":
                phases[int(p[1])] = " ".join(p[2:])
            elif p[0] == "label":
                labels[int(p[1])] = " ".join(p[2:])
            elif p[0] == "s":
                ph, lb, wt, n = int(p[1]), int(p[2]), int(p[3]), int(p[4])
                frames = [int(x, 16) for x in p[5:]]
                samples.append((phases.get(ph, "?%d" % ph), labels.get(lb, "?%d" % lb), wt, n, frames))

    keep = [s for s in samples
            if (not args.label or s[1] == args.label) and (not args.phase or args.phase in s[0])]
    total = sum(s[3] for s in keep)
    print("%s: %d windows, %d samples kept of %d" % (args.profile, windows, total, sum(s[3] for s in samples)))
    if not total:
        return

    def pct(n):
        return "%5.1f%%" % (100.0 * n / total)

    def table(title, counter, top):
        print("\n" + title)
        for key, n in counter.most_common(top):
            print("  %s  %6d  %s" % (pct(n), n, key))

    by_phase, by_label, by_wait = collections.Counter(), collections.Counter(), collections.Counter()
    self_all, self_work, incl, waiter, wait_in = (collections.Counter() for _ in range(5))
    for ph, lb, wt, n, frames in keep:
        wt = wt or name(frames[0]).startswith("svc")   # in a libnx syscall wrapper
        by_phase[ph] += n
        by_label[lb] += n
        by_wait["waiting in the kernel" if wt else "running"] += n
        top = name(frames[0])
        self_all[top + (" [wait]" if wt else "")] += n
        if not wt:
            self_work[top] += n
        seen = set()
        for off in frames:
            fn = name(off)
            if off and fn not in seen:
                seen.add(fn)
                incl[fn] += n
        if wt:
            # the first caller that is not libnx / libc plumbing
            chain = [name(o) for o in frames[1:] if o]
            plumbing = ("svc", "_", "mutex", "condvar", "rmutex", "event", "wait", "nv", "binder", "usleep", "fs",
                        "st_", "nvc0", "nouveau", "PUSH", "pipe", "vbo_", "u_", "cli_", "thrd", "cnd_", "mtx_",
                        "pushbuf", "parcel", "update_program", "_mesa", "glsl",
                        "nwindow", "bq", "framebuffer", "switch_")
            who = next((c for c in chain if not c.startswith(plumbing)), "(deeper than the chain)")
            waiter[who] += n
            # and the Mesa / libnx path it waited in, for the driver side
            first = next((c for c in chain if not c.startswith(("svc", "wait", "event", "_"))), "?")
            wait_in[first] += n

    table("By phase of the frame", by_phase, 20)
    table("By A/B label", by_label, 20)
    table("Running or waiting", by_wait, 2)
    table("Self (where the main thread was), all samples", self_all, args.top)
    table("Self, running samples only (CPU work)", self_work, args.top)
    table("Inclusive (anywhere in the chain)", incl, args.top)
    if waiter:
        table("Waiting: the game function that waited", waiter, 15)
        table("Waiting: in which driver / system call", wait_in, 10)


if __name__ == "__main__":
    main()
