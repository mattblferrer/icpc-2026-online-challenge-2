#!/usr/bin/env python3
"""Speed check for refactors (M7): run FIXED_ITERS builds on the same instances.

    g++ -O2 -std=c++17 -DFIXED_ITERS=20000000 OLD.cpp -o bin/fx_old.exe   (same for NEW)
    python tools/speed.py bin/fx_old.exe bin/fx_new.exe [--reps 3] [--files ...]

With a fixed iteration budget the output must not depend on speed, so a pure refactor
must give byte-identical output. Prints the min wall time over --reps runs per binary and
instance (run sequentially with nothing else on the machine), the ratio to the first
binary, and DIFF when an output differs from the first binary's.
"""
import argparse
import glob
import os
import subprocess
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT = ["random_n500_s1000", "gain_n500_s1004", "mixed_n500_s1001", "heavy_n500_s1002",
           "risk_n300_s1001", "cost_n500_s1001", "edge_n500_s1002"]


CPU = None


def run(exe, inst):
    t0 = time.perf_counter()
    with open(inst, "rb") as fi:
        p = subprocess.Popen([exe], stdin=fi, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        if CPU is not None:  # pin: the bench machine has fast and slow core classes (F-18)
            import psutil
            psutil.Process(p.pid).cpu_affinity([CPU])
        out = p.communicate()[0]
    return time.perf_counter() - t0, out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("bins", nargs="+", help="FIXED_ITERS binaries; the first is the reference")
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--files", nargs="*", help="instances (default: 7 tune tests, N = 300-500)")
    ap.add_argument("--cpu", type=int, default=4, help="logical CPU to pin to (default 4, a Zen 5 core; -1 = no pin)")
    a = ap.parse_args()
    global CPU
    CPU = None if a.cpu < 0 else a.cpu
    files = a.files or [os.path.join(ROOT, "tests", "tune", t + ".in") for t in DEFAULT]
    files = [p for f in files for p in (sorted(glob.glob(f)) or [f])]
    bins = [os.path.abspath(b) for b in a.bins]
    names = [os.path.basename(b)[:14] for b in bins]
    tot = [0.0] * len(bins)
    diffs = 0
    print("%-22s" % "instance" + "".join("%22s" % n for n in names))
    for f in files:
        ref_t = ref_out = None
        row = "%-22s" % os.path.basename(f)[:22]
        # reps round-robin over the binaries, so slow load drift hits all of them alike
        runs = [[] for _ in bins]
        for _ in range(a.reps):
            for bi, b in enumerate(bins):
                runs[bi].append(run(b, f))
        for bi, b in enumerate(bins):
            t, out = min(runs[bi], key=lambda x: x[0])
            tot[bi] += t
            if bi == 0:
                ref_t, ref_out = t, out
                row += "%22s" % ("%.3fs" % t)
            else:
                d = out != ref_out
                diffs += d
                row += "%22s" % ("%.3fs x%.3f%s" % (t, t / ref_t, " DIFF" if d else ""))
        print(row, flush=True)
    print("%-22s" % "TOTAL" + "".join("%22s" % ("%.3fs" % t) for t in tot))
    for bi in range(1, len(bins)):
        print("%s / %s = %.3f" % (names[bi], names[0], tot[bi] / tot[0]))
    print("outputs differing from the reference: %d" % diffs)


if __name__ == "__main__":
    main()
