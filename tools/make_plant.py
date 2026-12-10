#!/usr/bin/env python3
"""Planted-reference test set tests/plant (PLAN 11a, F-27, IM-41, IM-42). Deterministic.

    python tools/make_plant.py [--out tests/plant] [--jobs 8]

Builds on the research-round-3 scripts in tools/r3/ (gen_sym.py, boost.py, plant.py) and
tools/ap_patch.py, which are called as subprocesses and not changed.

Bases (6), written as base{s}.in in a work dir (plant.py seeds its RNG on this basename, so
seeds 1-2 reproduce E-63):  s = 1..4 -> `gen_sym.py asymflat 500 s`; s = 5, 6 -> `asymflat 300 s`
(O = 0, S and R independent uniform, no constraints).
References per base:
  ap   P = tools/ap_patch.py order (assignment + Karp patching); instance = base{s}.in
  b80  P = boost.py base{s}.in 80 0.3 s (random pi*, S on its path ~U(80,100), R ~U(0,0.3));
       instance = boost{s}.in
Families (11), (ref, costmode, mode), file prefix <ref>-<costmode>-<mode>:
  1 ap-flat-none  2 ap-flat-light  3 ap-flat-iv05  4 ap-flat-iv25  5 ap-flat-prec (plant mode
  preconly)  6 ap-flat-medium  7 ap-flat-mixed  8 ap-cost-medium  9 ap-cost-mixed
  10 b80-flat-mixed  11 b80-cost-mixed
Family index f = 0..10 gets 3 tests: N = 500 with seeds (f % 4) + 1 and ((f + 1) % 4) + 1, and
N = 300 with seed 5 + (f % 2): 33 tests. plant.py's SEED argument is the base seed s.
Output: <out>/<ref>-<costmode>-<mode>_n<N>_s<s>.in, plus the reference order next to it as the
same name with .ans (1-based, one line). Every .ans is checked with bin/local_scorer.exe and the
script aborts unless it prints `valid: yes`. Prints a table: test, reference points.
bench.py / sweep.py pick up the .ans files and report gap = 100*(points/ref - 1).
Files are written with LF newlines; two runs give byte-identical files.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R3 = os.path.join(ROOT, "tools", "r3")
SCORER = os.path.join(ROOT, "bin", "local_scorer.exe")
PY = sys.executable

FAMILIES = [("ap", "flat", "none"), ("ap", "flat", "light"), ("ap", "flat", "iv05"), ("ap", "flat", "iv25"),
            ("ap", "flat", "preconly"), ("ap", "flat", "medium"), ("ap", "flat", "mixed"),
            ("ap", "cost", "medium"), ("ap", "cost", "mixed"), ("b80", "flat", "mixed"), ("b80", "cost", "mixed")]
LABEL = {"preconly": "prec"}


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


def norm(path):
    with open(path, "rb") as f:
        d = f.read()
    lf_write(path, d)


def make_base(work, s):
    n = 500 if s <= 4 else 300
    base = os.path.join(work, "base%d.in" % s)
    lf_write(base, run([os.path.join(R3, "gen_sym.py"), "asymflat", str(n), str(s)]))
    ap_ord = os.path.join(work, "ap%d.ord" % s)
    run([os.path.join(ROOT, "tools", "ap_patch.py"), base, ap_ord])
    boost_in, boost_ord = os.path.join(work, "boost%d.in" % s), os.path.join(work, "boost%d.ord" % s)
    run([os.path.join(R3, "boost.py"), base, "80", "0.3", str(s), boost_in, boost_ord])
    for p in (ap_ord, boost_in, boost_ord):
        norm(p)
    return {"ap": (base, ap_ord), "b80": (boost_in, boost_ord)}


def make_test(work, out, refs, f, s):
    ref, cm, mode = FAMILIES[f]
    inst, order = refs[s][ref]
    n = 500 if s <= 4 else 300
    name = "%s-%s-%s_n%d_s%d" % (ref, cm, LABEL.get(mode, mode), n, s)
    lf_write(os.path.join(out, name + ".in"), run([os.path.join(R3, "plant.py"), inst, order, mode, cm, str(s)]))
    with open(order, "rb") as fo:
        lf_write(os.path.join(out, name + ".ans"), fo.read().split(b"\n")[0].strip() + b"\n")
    return name


def check(out, name):
    p = subprocess.run([SCORER, os.path.join(out, name + ".in"), os.path.join(out, name + ".ans")],
                       capture_output=True, text=True)
    kv = {}
    for line in p.stdout.splitlines():
        if ":" in line:
            k, v = line.split(":", 1)
            kv[k.strip()] = v.strip()
    if kv.get("valid") != "yes":
        sys.exit("!! reference order INVALID for %s: %s" % (name, p.stdout))
    return float(kv["points"])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(ROOT, "tests", "plant"))
    ap.add_argument("--jobs", type=int, default=8)
    a = ap.parse_args()
    if not os.path.isfile(SCORER):
        subprocess.check_call(["g++", "-O2", "-std=c++17", os.path.join(ROOT, "files", "local_scorer.cpp"),
                               "-o", SCORER])
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="plant_") as work, ThreadPoolExecutor(a.jobs) as ex:
        refs = dict(zip(range(1, 7), ex.map(lambda s: make_base(work, s), range(1, 7))))
        jobs = []
        for f in range(len(FAMILIES)):
            for s in ((f % 4) + 1, ((f + 1) % 4) + 1, 5 + (f % 2)):
                jobs.append((f, s))
        names = list(ex.map(lambda j: make_test(work, out, refs, *j), jobs))
        pts = list(ex.map(lambda nm: check(out, nm), names))
    print("%-34s %10s" % ("test", "ref points"))
    for nm, p in zip(names, pts):
        print("%-34s %10.4f" % (nm, p))
    print("%d tests, ref points %.3f .. %.3f" % (len(names), min(pts), max(pts)))


if __name__ == "__main__":
    main()
