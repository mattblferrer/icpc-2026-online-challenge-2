#!/usr/bin/env python3
"""Planted-around-a-RANDOM-order test set tests/plantr (PLAN 11c, F-31). Deterministic.

    python tools/make_plantr.py [--out tests/plantr]

Like make_plant.py, but the planted order P is a uniformly random permutation, so the pins and
intervals do not sit on a good path (the plant set's ap-* references come from assignment + patching).
Bases: base{s}.in = `tools/r3/gen_sym.py asymflat 500 s` (s = 1, 2, 3), written under that name in a
work dir (plant.py seeds its RNG on the base basename). P = shuffle of 1..N with
random.Random("plantr|s"). For MODE in iv05, iv25, light, preconly, mixed:
`tools/r3/plant.py base{s}.in P MODE flat s` -> <out>/rnd-flat-{mode}_n500_s{s}.in (15 tests).
P is checked valid with bin/local_scorer.exe (abort otherwise). No .ans files (P is not a good
reference), so bench.py / sweep.py report points only. LF newlines; two runs are byte-identical.
"""
import argparse
import os
import random
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R3 = os.path.join(ROOT, "tools", "r3")
SCORER = os.path.join(ROOT, "bin", "local_scorer.exe")
PY = sys.executable
MODES = ["iv05", "iv25", "light", "preconly", "mixed"]
N = 500


def lf_write(path, data):
    if isinstance(data, str):
        data = data.encode()
    with open(path, "wb") as f:
        f.write(data.replace(b"\r\n", b"\n"))


def run(cmd):
    p = subprocess.run([PY] + cmd, capture_output=True)
    if p.returncode != 0:
        sys.exit("command failed: %s\n%s" % (cmd, p.stderr.decode()[-2000:]))
    return p.stdout


def check(inst, order):
    p = subprocess.run([SCORER, inst, order], capture_output=True, text=True)
    kv = {}
    for line in p.stdout.splitlines():
        if ":" in line:
            k, v = line.split(":", 1)
            kv[k.strip()] = v.strip()
    if kv.get("valid") != "yes":
        sys.exit("!! planted order INVALID for %s: %s" % (inst, p.stdout))
    return float(kv["points"])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(ROOT, "tests", "plantr"))
    a = ap.parse_args()
    if not os.path.isfile(SCORER):
        subprocess.check_call(["g++", "-O2", "-std=c++17", os.path.join(ROOT, "files", "local_scorer.cpp"),
                               "-o", SCORER])
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    names = []
    with tempfile.TemporaryDirectory(prefix="plantr_") as work:
        for s in (1, 2, 3):
            base = os.path.join(work, "base%d.in" % s)
            lf_write(base, run([os.path.join(R3, "gen_sym.py"), "asymflat", str(N), str(s)]))
            perm = list(range(1, N + 1))
            random.Random("plantr|%d" % s).shuffle(perm)
            order = os.path.join(work, "P%d.ord" % s)
            lf_write(order, " ".join(map(str, perm)) + "\n")
            for mode in MODES:
                name = "rnd-flat-%s_n%d_s%d" % (mode, N, s)
                inst = os.path.join(out, name + ".in")
                lf_write(inst, run([os.path.join(R3, "plant.py"), base, order, mode, "flat", str(s)]))
                pts = check(inst, order)
                names.append((name, pts))
    print("%-34s %10s" % ("test", "P points"))
    for nm, p in names:
        print("%-34s %10.4f" % (nm, p))
    print("%d tests" % len(names))


if __name__ == "__main__":
    main()
