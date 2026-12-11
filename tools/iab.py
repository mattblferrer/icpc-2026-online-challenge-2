#!/usr/bin/env python3
"""Interleaved timed A/B (13g): for each test, all builds run back to back on the same pinned core, in rotating
order, so load and the other core class hit every build alike (bench.py --ab runs one whole suite after the other).

    python tools/iab.py OUT.json base=EXE cand=EXE [cand2=EXE] --files GLOB... [--fast 0,2,4,6] [--slow 8,10,...] [--reps 1]

The first build is the reference. Results are split into fast and slow cores; every rep runs all tests on both.
"""
import argparse, collections, glob, json, os, queue, random, sys, tempfile, threading
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bench

ap = argparse.ArgumentParser()
ap.add_argument("out")
ap.add_argument("builds", nargs="+")
ap.add_argument("--files", nargs="+", required=True)
ap.add_argument("--fast", default="0,2,4,6")
ap.add_argument("--slow", default="8,10,12,14,16,18,20,22")
ap.add_argument("--reps", type=int, default=1)
a = ap.parse_args()
B = [b.split("=", 1) for b in a.builds]
B = [(n, os.path.abspath(e)) for n, e in B]
files = [f for g in a.files for f in sorted(glob.glob(g))]
loc = threading.local()


class Pin:  # run_one takes its CPU from here: always the calling worker's own
    def get(self):
        return loc.cpu

    def put(self, c):
        pass


bench.PIN_POOL = Pin()
res, lk = [], threading.Lock()


def worker(cls, cpu, q, tmp):
    loc.cpu = cpu
    while True:
        try:
            rep, k, f = q.get_nowait()
        except queue.Empty:
            return
        for i in range(len(B)):
            n, e = B[(i + k + rep) % len(B)]
            r = bench.run_one(e, f, tmp)
            with lk:
                res.append(dict(cls=cls, rep=rep, build=n, file=f, **r))


with tempfile.TemporaryDirectory() as tmp:
    th = []
    for cls, cp in (("fast", a.fast), ("slow", a.slow)):
        cpus = [int(c) for c in cp.split(",") if c]
        q = queue.Queue()
        jobs = [(rep, k, f) for rep in range(a.reps) for k, f in enumerate(files)]
        random.Random(1).shuffle(jobs)
        for j in jobs:
            q.put(j)
        for c in cpus:
            d = os.path.join(tmp, str(c))
            os.mkdir(d)
            th.append(threading.Thread(target=worker, args=(cls, c, q, d)))
    for t in th:
        t.start()
    for t in th:
        t.join()
json.dump(res, open(a.out, "w"))
for cls in ("fast", "slow"):
    R = [r for r in res if r["cls"] == cls]
    if not R:
        continue
    p = {(r["build"], r["file"], r["rep"]): r for r in R}
    for n, _ in B:
        x = [r for r in R if r["build"] == n]
        print("%s %-8s total %.3f invalid %d wall max %.2f, over 4.85 s: %d" % (cls, n, sum(r["points"] for r in x) / a.reps,
              sum(not r["valid"] for r in x), max(r["time"] for r in x), sum(r["time"] > 4.85 for r in x)))
    for n, _ in B[1:]:
        g, up, dn = collections.Counter(), 0, 0
        for f in files:
            d = sum(p[n, f, i]["points"] - p[B[0][0], f, i]["points"] for i in range(a.reps)) / a.reps
            g[os.path.basename(os.path.dirname(f))] += d
            up, dn = up + (d > 1e-5), dn + (d < -1e-5)
        print("%s %s - %s: %+.3f (up %d, down %d)  " % (cls, n, B[0][0], sum(g.values()), up, dn)
              + " ".join("%s %+.2f" % x for x in sorted(g.items())))
