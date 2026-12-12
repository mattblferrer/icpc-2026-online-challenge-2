#!/usr/bin/env python3
"""Parallel, deterministic variant screening with FIXED_ITERS builds (M7/M8).

    python tools/sweep.py base="" seg10="-DSEG_PCT_V=10" seg20="-DSEG_PCT_V=20" [--iters 64000000]
           [--seeds 2] [--set tune|holdout|both] [--jobs 22] [--src main.cpp]

Each variant NAME="FLAGS" is compiled as
    g++ -O2 -std=c++17 -DFIXED_ITERS=ITERS -DSA_SEED=s FLAGS SRC -o bin/sw_NAME_sS.exe
for --seeds SA seeds. Every (variant, seed, test) run then goes through one thread pool.
With a fixed iteration budget the output does not depend on machine load or on which
core class a run lands on, so all hardware threads can be used and the runs are
reproducible. The first variant is the reference: per-family totals (averaged over seeds)
and deltas against it are printed. Caveat: this hides per-iteration speed differences, so
confirm a winner with the timed bench (tools/bench.py --ab).
"""
import argparse
import glob
import json
import os
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bench  # noqa: E402  (reuses run_one and the scorer parsing)

ROOT = bench.ROOT
SEEDS = [0x9E3779B97F4A7C15, 0x2545F4914F6CDD1D, 0x5851F42D4C957F2D, 0x14057B7EF767814F]


def short(f):
    """Column label: plant families ap-flat-X -> f.X, ap-cost-X -> c.X, b80-flat-X -> bf.X, b80-cost-X -> bc.X."""
    for a, b in (("rnd-flat-", "r."), ("ap-flat-", "f."), ("ap-cost-", "c."), ("b80-flat-", "bf."), ("b80-cost-", "bc.")):
        if f.startswith(a):
            f = b + f[len(a):]
    return f[:8]


def build(name, flags, iters, seed, src):
    exe = os.path.join(ROOT, "bin", "sw_%s_s%d.exe" % (name, seed))
    cmd = ["g++", "-O2", "-std=c++17", "-DFIXED_ITERS=%d" % iters, "-DSA_SEED=%dULL" % SEEDS[seed]]
    cmd += flags.split() + [src, "-o", exe]
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        sys.exit("build failed for %s:\n%s" % (name, p.stderr[-2000:]))
    return exe


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("variants", nargs="+", help='NAME="FLAGS"; the first is the reference')
    ap.add_argument("--iters", type=int, default=64000000)
    ap.add_argument("--seeds", type=int, default=1)
    ap.add_argument("--set", default="tune", choices=["tune", "holdout", "plant", "plantr", "cw", "both", "none"])
    ap.add_argument("--jobs", type=int, default=22)
    ap.add_argument("--src", default=os.path.join(ROOT, "main.cpp"))
    ap.add_argument("--files", nargs="*", help="explicit instances or globs (added to --set unless --set none)")
    ap.add_argument("--cpus", help="pin this script and its children (builds, runs) to logical CPUs, "
                    "e.g. 8-23 (the Zen 5c cores) to leave 0-7 free for timing (F-18)")
    a = ap.parse_args()
    if a.iters % 256:
        sys.exit("--iters must be a multiple of 256")
    if a.cpus:  # Windows children inherit the parent's affinity
        import psutil
        cpus = [c for part in a.cpus.split(",") for c in
                (range(int(part.split("-")[0]), int(part.split("-")[1]) + 1) if "-" in part else [int(part)])]
        psutil.Process().cpu_affinity(cpus)
    bench.TIMEOUT = 600.0
    var = []
    for v in a.variants:
        name, _, flags = v.partition("=")
        var.append((name, flags.strip().strip('"')))
    sets = {"both": ["tune", "holdout"], "none": []}.get(a.set, [a.set])
    tests = [t for st in sets for t in sorted(glob.glob(os.path.join(ROOT, "tests", st, "*.in")))]
    tests += [os.path.abspath(p) for f in (a.files or []) for p in (sorted(glob.glob(f)) or [f])]
    # A test listed twice would run twice at once into the same .out file (E-183): keep the first.
    seen = set()
    tests = [t for t in tests if not (os.path.normcase(t) in seen or seen.add(os.path.normcase(t)))]
    t0 = time.time()
    with ThreadPoolExecutor(max_workers=min(len(var) * a.seeds, 12)) as ex:
        exes = {(n, s): ex.submit(build, n, f, a.iters, s, os.path.abspath(a.src))
                for n, f in var for s in range(a.seeds)}
        exes = {k: v.result() for k, v in exes.items()}
    tmp = tempfile.mkdtemp(prefix="sweep_")
    jobs = [(n, s, t) for t in tests for n, _ in var for s in range(a.seeds)]
    jobs.sort(key=lambda j: -os.path.getsize(j[2]))  # big instances first
    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        futs = {j: ex.submit(bench.run_one, exes[(j[0], j[1])], j[2], tmp) for j in jobs}
        res = {j: f.result() for j, f in futs.items()}
    fams = sorted({bench.family_of(t) for t in tests})
    # per variant: family -> mean over seeds of the family total
    tab, invalid, maxt = {}, {}, {}
    for n, _ in var:
        tab[n] = {f: 0.0 for f in fams}
        invalid[n] = sum(not res[(n, s, t)]["valid"] for s in range(a.seeds) for t in tests)
        maxt[n] = max(res[(n, s, t)]["time"] for s in range(a.seeds) for t in tests)
        for t in tests:
            f = bench.family_of(t)
            tab[n][f] += sum(res[(n, s, t)]["points"] for s in range(a.seeds)) / a.seeds
    ref = var[0][0]
    print("iters %d, seeds %d, set %s, %d tests, %.0f s" % (a.iters, a.seeds, a.set, len(tests), time.time() - t0))
    print("%-14s" % "variant" + "".join("%9s" % short(f) for f in fams) + "%11s%8s%7s" % ("TOTAL", "inv", "maxT"))
    for n, _ in var:
        tot = sum(tab[n].values())
        print("%-14s" % n[:14] + "".join("%9.2f" % tab[n][f] for f in fams) + "%11.3f%8d%7.1f" % (tot, invalid[n], maxt[n]))
        if n != ref:
            print("%-14s" % "  vs ref" + "".join("%+9.2f" % (tab[n][f] - tab[ref][f]) for f in fams)
                  + "%+11.3f" % (tot - sum(tab[ref].values())))
    if any(res[j]["gap"] is not None for j in jobs):  # planted references (.ans next to the .in)
        rt = [t for t in tests if bench.ref_points(t) is not None]
        rf = sorted({bench.family_of(t) for t in rt})
        gap = {}
        for n, _ in var:
            gap[n] = {}
            for f in rf:
                v = [res[(n, s, t)]["gap"] for t in rt if bench.family_of(t) == f for s in range(a.seeds)]
                gap[n][f] = sum(v) / len(v)
            gap[n]["ALL"] = sum(res[(n, s, t)]["gap"] for t in rt for s in range(a.seeds)) / (len(rt) * a.seeds)
        print("\nmean gap to reference, % (100*(points/ref-1); per family, over seeds and tests)")
        print("%-14s" % "variant" + "".join("%9s" % short(f) for f in rf) + "%9s" % "MEAN")
        for n, _ in var:
            print("%-14s" % n[:14] + "".join("%+9.2f" % gap[n][f] for f in rf) + "%+9.2f" % gap[n]["ALL"])
            if n != ref:
                print("%-14s" % "  vs ref" + "".join("%+9.2f" % (gap[n][f] - gap[ref][f]) for f in rf)
                      + "%+9.2f" % (gap[n]["ALL"] - gap[ref]["ALL"]))
    out = os.path.join(ROOT, "bench_results", time.strftime("%Y%m%d_%H%M%S") + "_sweep.json")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w") as f:
        json.dump({"iters": a.iters, "seeds": a.seeds, "set": a.set, "variants": var,
                   "runs": [dict(res[j], variant=j[0], seed=j[1]) for j in jobs]}, f, indent=1)
    print("saved:", out)
    if any(invalid.values()):
        sys.exit(1)


if __name__ == "__main__":
    main()
