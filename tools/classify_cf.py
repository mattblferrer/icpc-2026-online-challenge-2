#!/usr/bin/env python3
"""PLAN 12a: match each CF test to the local regimes it resembles.

    python tools/classify_cf.py M5B.json M8A.json M11E.json [--top 3]

The three JSONs are tools/sweep.py outputs of the replayed versions at a CF-like budget
(M5b 20M, M8a 32M, M11e 32M iterations, 4 seeds; M5b runs at 0.61x M8a's speed, so equal CPU
gives it 0.61x the iterations). Features per test:
  pts   mean points (CF: mean of the 5 near-equivalent runs M8a..M11e; local: M11e)
  sd    run-to-run SD in % (CF: over those 5 runs; local: pooled M8a + M11e seeds)
  g58   M5b -> M8a gain in %
  size  0/1/2 (CF: M5b memory class in MB; local: N < 250 / < 400 / >= 400)
Only our own submissions' per-test points are used, and nothing is fed back into the
solver per test (IR-1).
"""
import argparse
import glob
import json
import math
import os
import re
import statistics as st

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SETS = ["tune", "holdout", "large", "conflict", "free", "m12", "plant", "plantr"]


def cf_features():
    pts, mb, sec = {}, {}, None
    for line in open(os.path.join(ROOT, "RESULTS.md"), encoding="utf-8"):
        if line.startswith("## Points per test"):
            sec = "p"
        elif line.startswith("## CPU time"):
            sec = "c"
        m = re.match(r"\|\s*(\d+)\s*\|(.*)", line)
        if not m or sec is None:
            continue
        c = [x.strip() for x in m.group(2).split("|")]
        if sec == "p":
            pts[int(m.group(1))] = [float(x) for x in c[:6]]
        else:
            mb[int(m.group(1))] = int(c[0])
    out = {}
    for t, p in pts.items():
        five = p[1:]
        m = st.mean(five)
        out[t] = dict(pts=m, sd=st.stdev(five) / m * 100, g58=(p[1] / p[0] - 1) * 100, size=mb[t])
    return out


def load(path):
    d = json.load(open(path))
    r = {}
    for run in d["runs"]:
        r.setdefault(run["test"], []).append(run)
    return r


def local_features(r5, r8, r11):
    where = {}
    for s in SETS:
        for f in glob.glob(os.path.join(ROOT, "tests", s, "*.in")):
            where[os.path.basename(f)] = (s, f)
    out = {}
    for t in r11:
        if t not in r5 or t not in r8:
            continue
        p5 = [x["points"] for x in r5[t]]
        p8 = [x["points"] for x in r8[t]]
        p11 = [x["points"] for x in r11[t]]
        if min(p5 + p8 + p11) <= 0:
            continue
        s, f = where.get(t, ("?", None))
        n = int(open(f).read(16).split()[0]) if f else 0
        pool = p8 + p11
        m11 = st.mean(p11)
        out[t] = dict(set=s, fam=r11[t][0]["family"], n=n, pts=m11,
                      sd=st.stdev(pool) / st.mean(pool) * 100, sd11=st.stdev(p11) / m11 * 100,
                      g58=(st.mean(p8) / st.mean(p5) - 1) * 100, g811=(m11 / st.mean(p8) - 1) * 100,
                      cf=st.mean(x["cost_factor"] for x in r11[t]),
                      q=st.mean(x["quality"] for x in r11[t]),
                      rf=st.mean(x["risk_factor"] for x in r11[t]),
                      size=0 if n < 250 else (1 if n < 400 else 2))
    return out


def dist(a, b):
    return math.sqrt((math.log(a["pts"] / b["pts"]) / 0.15) ** 2 + ((a["sd"] - b["sd"]) / 0.15) ** 2
                     + ((a["g58"] - b["g58"]) / 1.0) ** 2)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("m5b")
    ap.add_argument("m8a")
    ap.add_argument("m11e")
    ap.add_argument("--top", type=int, default=3)
    a = ap.parse_args()
    loc = local_features(load(a.m5b), load(a.m8a), load(a.m11e))
    cf = cf_features()

    print("Local families (M11e 32M, 4 seeds; sd pooled over M8a + M11e seeds)")
    print("%-10s %-9s %3s %5s %6s %6s %6s %7s %7s %6s %6s %6s" % (
        "set", "family", "n", "N", "pts", "sd%", "sd11%", "g58%", "g811%", "costF", "qual", "riskF"))
    groups = {}
    for t, v in loc.items():
        groups.setdefault((v["set"], v["fam"]), []).append(v)
    for (s, fam), vs in sorted(groups.items()):
        mean = lambda k: st.mean(v[k] for v in vs)
        print("%-10s %-9s %3d %5.0f %6.2f %6.3f %6.3f %+7.2f %+7.2f %6.3f %6.3f %6.3f" % (
            s, fam[:9], len(vs), mean("n"), mean("pts"), mean("sd"), mean("sd11"), mean("g58"),
            mean("g811"), mean("cf"), mean("q"), mean("rf")))

    print("\nCF tests (sorted by points) and their nearest local tests in the same size class")
    print("distance scales: points 15% (log), sd 0.15 pp, g58 1 pp")
    for t, c in sorted(cf.items(), key=lambda kv: kv[1]["pts"]):
        cand = sorted((dist(c, v), name, v) for name, v in loc.items() if v["size"] == c["size"])
        near = "  ".join("%s(%.1f: %.1f/%.2f/%+.1f)" % (name.replace(".in", ""), d, v["pts"], v["sd"], v["g58"])
                         for d, name, v in cand[:a.top])
        print("#%-2d %d %6.2f %5.3f %+5.2f | %s" % (t, c["size"], c["pts"], c["sd"], c["g58"], near))

    print("\nFamilies of each CF test's 10 nearest local tests")
    for t, c in sorted(cf.items(), key=lambda kv: kv[1]["pts"]):
        cand = sorted((dist(c, v), v["fam"]) for v in loc.values() if v["size"] == c["size"])[:10]
        cnt = {}
        for _, f in cand:
            cnt[f] = cnt.get(f, 0) + 1
        print("#%-2d %s" % (t, ", ".join("%s %d" % kv for kv in sorted(cnt.items(), key=lambda kv: -kv[1]))))


if __name__ == "__main__":
    main()
