#!/usr/bin/env python3
"""Summarises an emulator benchmark run (nx/test/bench) and compares it with an earlier one.

    python nx/tools/bench_report.py <game log> [--save NAME] [--base NAME]

Reads the [perf] lines labelled "bench" (nx_abLabel), one block per map, and
prints the medians: frame time and fps with no cap, the main thread's CPU time
per frame and its pieces (cgame, renderer front end, back end), the work per
frame (batches, vertices), flare probes. --save keeps the summary as
_work/bench/NAME.json; --base compares with a saved one, in % (negative frame
or CPU time is faster).

Emulator numbers are relative. The CPU times come from the emulated kernel and
follow the guest code's work; GPU time is not measured in Ryubing.
"""
import argparse
import json
import os
import re
import statistics
import sys

FIELDS = [
    ("frame", r"frame_ms ([\d.]+)"),
    ("batches", r"batches (\d+)"),
    ("verts", r"verts (\d+)"),
    ("cpu", r"cpu frame ([\d.]+)"),
    ("cg", r"cg [\d.]+/([\d.]+)"),
    ("front", r"front [\d.]+/([\d.]+)"),
    ("back", r"back [\d.]+/([\d.]+)"),
    ("server", r"\| sv ([\d.]+)/"),
    ("flares", r"flares probed (\d+)"),
]


def read(log):
    blocks = {}
    with open(log, encoding="utf-8", errors="replace") as f:
        for line in f:
            if not line.startswith("[perf]") or " ab bench " not in line:
                continue
            m = re.search(r"map (\S+)", line)
            row = {}
            for name, pat in FIELDS:
                v = re.search(pat, line)
                if v:
                    row[name] = float(v.group(1))
            blocks.setdefault(m.group(1), []).append(row)
    out = {}
    for m, rows in blocks.items():
        rows = rows[2:] if len(rows) > 6 else rows   # skip the first seconds
        out[m] = {k: statistics.median(r[k] for r in rows if k in r) for k, _ in FIELDS if any(k in r for r in rows)}
        out[m]["fps"] = 1000.0 / out[m]["frame"] if out[m].get("frame") else 0
        out[m]["n"] = len(rows)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log")
    ap.add_argument("--save")
    ap.add_argument("--base")
    args = ap.parse_args()

    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "_work", "bench")
    cur = read(args.log)
    if not cur:
        sys.exit("no [perf] lines labelled bench in " + args.log)
    base = None
    if args.base:
        with open(os.path.join(root, args.base + ".json"), encoding="utf-8") as f:
            base = json.load(f)

    cols = ["fps", "frame", "cpu", "cg", "front", "back", "server", "batches", "verts", "flares"]
    print("%-9s %3s " % ("map", "n") + " ".join("%8s" % c for c in cols))
    for m, v in cur.items():
        print("%-9s %3d " % (m, v["n"]) + " ".join("%8.1f" % v.get(c, 0) for c in cols))
        if base and m in base:
            b = base[m]
            print("%-9s %3s " % ("  vs base", "") + " ".join(
                "%+7.0f%%" % (100.0 * (v.get(c, 0) - b.get(c, 0)) / b[c]) if b.get(c) else "%8s" % "-" for c in cols))
    if args.save:
        os.makedirs(root, exist_ok=True)
        with open(os.path.join(root, args.save + ".json"), "w", encoding="utf-8") as f:
            json.dump(cur, f, indent=1)
        print("saved as", args.save)


if __name__ == "__main__":
    main()
