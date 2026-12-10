#!/usr/bin/env python3
"""Regenerate tests/tune and tests/holdout deterministically.

    python tools/make_tests.py            # both sets
    python tools/make_tests.py --set tune --per-family 5

    python tools/make_tests.py --set large   # tests/large: CF-like big instances (IM-33)

Tuning seeds start at 1000, held-out seeds at 5000 (disjoint). The large set
(not part of "both") has all N = 500, seeds from 9000: random, risk, conflict
seeds 9000-9003; edge seeds 9001-9003 (seeds % 5 of 0 and 4 force N = 1, 2).
"""
import argparse
import os
import sys
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZES = [500, 300, 500, 150, 300, 50]  # weighted to the large end
BASE = {"tune": 1000, "holdout": 5000}


def plan(set_name, per_family):
    jobs = []
    for fi, fam in enumerate(gen.FAMILIES):
        for i in range(per_family):
            seed = BASE[set_name] + i
            n = SIZES[(fi + i) % len(SIZES)]
            if fam == "edge":
                n = {0: 1, 4: 2}.get(seed % 5, n)
            d = os.path.join(ROOT, "tests", set_name)
            jobs.append((fam, n, seed, os.path.join(d, "%s_n%d_s%d.in" % (fam, n, seed))))
    return jobs


def plan_large():
    d = os.path.join(ROOT, "tests", "large")
    jobs = []
    for fam, seeds in [("random", range(9000, 9004)), ("risk", range(9000, 9004)),
                       ("conflict", range(9000, 9004)), ("edge", range(9001, 9004))]:
        for seed in seeds:
            jobs.append((fam, 500, seed, os.path.join(d, "%s_n500_s%d.in" % (fam, seed))))
    return jobs


def work(job):
    fam, n, seed, path = job
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", newline="\n") as f:
        f.write(gen.generate(fam, n, seed))
    return path


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--set", choices=["tune", "holdout", "both", "large"], default="both")
    ap.add_argument("--per-family", type=int, default=5)
    ap.add_argument("--jobs", type=int, default=8)
    a = ap.parse_args()
    if a.set == "large":
        jobs = plan_large()
    else:
        sets = ["tune", "holdout"] if a.set == "both" else [a.set]
        jobs = [j for s in sets for j in plan(s, a.per_family)]
    with Pool(a.jobs) as p:
        for path in p.imap_unordered(work, jobs):
            print(os.path.relpath(path, ROOT))


if __name__ == "__main__":
    main()
