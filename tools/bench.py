#!/usr/bin/env python3
"""Bench: run a solver binary + the official scorer over a test set.

    python tools/bench.py                          # bin/main.exe on tests/tune
    python tools/bench.py --set holdout
    python tools/bench.py --bin bin/main.exe tests/tune/cost_*.in
    python tools/bench.py --ab bin/main_best.exe   # candidate (--bin) vs best, same tests

Per test: points, cost factor e^(-Cost/B), quality (Q+G)/U, risk factor e^(-0.002E), wall time.
The scorer's stdout lines are parsed, not its exit code (IM-9). Binaries are never built here.
"""
import argparse
import glob
import json
import math
import os
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCORER = os.path.join(ROOT, "bin", "local_scorer.exe")
TIME_WARN = 4.8
TIMEOUT = 12.0


def family_of(path):
    return os.path.basename(path).split("_")[0]


def instance_QU(path):
    with open(path) as f:
        tok = f.read(1 << 20).split()  # header + agent lines fit in the first MB for N <= 500
    n = int(tok[0])
    q = sum(float(tok[3 + 4 * i]) for i in range(n))
    u = q + 100.0 * (n - 1)
    return q, u


_REF_CACHE = {}


def ref_points(inst):
    """Points of the planted reference order next to inst (X.in -> X.ans), or None (IM-42)."""
    if inst in _REF_CACHE:
        return _REF_CACHE[inst]
    ans = os.path.splitext(inst)[0] + ".ans"
    val = None
    if os.path.isfile(ans):
        s = subprocess.run([SCORER, inst, ans], capture_output=True, text=True)
        for line in s.stdout.splitlines():
            if line.startswith("points:"):
                val = float(line.split(":", 1)[1])
    _REF_CACHE[inst] = val
    return val


PIN_POOL = None  # queue of logical CPUs to pin solver runs to (--pin), or None


def run_one(exe, inst, tmpdir):
    q, u = instance_QU(inst)
    out = os.path.join(tmpdir, "%s_%s.out" % (os.path.basename(exe), os.path.basename(inst)))
    r = {"test": os.path.basename(inst), "family": family_of(inst), "valid": False, "points": 0.0,
         "cost_factor": 0.0, "quality": 0.0, "risk_factor": 0.0, "time": 0.0, "note": "",
         "ref": ref_points(inst), "gap": None}
    ref = r["ref"]
    if ref is not None and ref > 0:
        r["gap"] = -100.0  # replaced below once the output is scored valid
    t0 = time.perf_counter()
    try:
        cpu = PIN_POOL.get() if PIN_POOL is not None else None
        try:
            with open(inst, "rb") as fi, open(out, "wb") as fo:
                p = subprocess.Popen([exe], stdin=fi, stdout=fo, stderr=subprocess.DEVNULL)
                if cpu is not None:
                    import psutil
                    try:
                        psutil.Process(p.pid).cpu_affinity([cpu])
                    except psutil.NoSuchProcess:
                        pass  # already done (N = 1)
                p.wait(timeout=TIMEOUT)
        except subprocess.TimeoutExpired:
            p.kill()
            raise
        finally:
            if cpu is not None:
                PIN_POOL.put(cpu)
        r["time"] = time.perf_counter() - t0
        if p.returncode != 0:
            r["note"] = "solver exit %d" % p.returncode
    except subprocess.TimeoutExpired:
        r["time"] = time.perf_counter() - t0
        r["note"] = "solver timeout"
        return r
    s = subprocess.run([SCORER, inst, out], capture_output=True, text=True)
    kv = {}
    for line in s.stdout.splitlines():
        if ":" in line:
            k, v = line.split(":", 1)
            kv[k.strip()] = v.strip()
    r["valid"] = kv.get("valid") == "yes"
    if not r["valid"]:
        r["note"] = (r["note"] + " " + kv.get("reason", "scorer gave no verdict")).strip()
        return r
    cost, budget = (int(x) for x in kv["cost"].split("/"))
    gain, risk = float(kv["gain"]), float(kv["risk"])
    r["points"] = float(kv["points"])
    if r["gap"] is not None:
        r["gap"] = 100.0 * (r["points"] / r["ref"] - 1.0)
    r["cost_factor"] = math.exp(-cost / budget)
    r["quality"] = 1.0 if u == 0 else (q + gain) / u
    r["risk_factor"] = math.exp(-0.002 * risk)
    return r


def run_all(exe, tests, jobs):
    with tempfile.TemporaryDirectory(prefix="bench_") as tmp, ThreadPoolExecutor(jobs) as ex:
        return list(ex.map(lambda t: run_one(exe, t, tmp), tests))


def mean(xs):
    return sum(xs) / len(xs) if xs else 0.0


def mean_gap(rs):
    g = [x["gap"] for x in rs if x.get("gap") is not None]
    return mean(g) if g else None


def has_ref(results):
    return any(r.get("gap") is not None for r in results)


def fg(v, w=7, sign=False):
    return (" " * w) if v is None else ("%+*.2f" if sign else "%*.2f") % (w, v)


def summarize(results):
    fams = {}
    for r in results:
        fams.setdefault(r["family"], []).append(r)
    rows = [(f, rs) for f, rs in sorted(fams.items())] + [("TOTAL", results)]
    out = []
    for f, rs in rows:
        v = [x for x in rs if x["valid"]]
        out.append({"family": f, "n": len(rs), "points": sum(x["points"] for x in rs),
                    "cost_f": mean([x["cost_factor"] for x in v]), "quality": mean([x["quality"] for x in v]),
                    "risk_f": mean([x["risk_factor"] for x in v]), "invalid": len(rs) - len(v),
                    "max_t": max((x["time"] for x in rs), default=0.0),
                    "gap": mean_gap(rs)})
    return out


def print_summary(title, results, verbose):
    print("\n== %s ==" % title)
    g = has_ref(results)
    if verbose:
        print("%-28s %9s %7s %7s %7s %6s%s  %s" % ("test", "points", "costF", "qual", "riskF", "time",
              "%8s" % "gap%" if g else "", "note"))
        for r in results:
            flag = "  !! INVALID" if not r["valid"] else ""
            if r["time"] > TIME_WARN:
                flag += "  !! SLOW"
            print("%-28s %9.4f %7.4f %7.4f %7.4f %6.2f%s  %s%s" % (r["test"], r["points"], r["cost_factor"],
                  r["quality"], r["risk_factor"], r["time"], (" " + fg(r["gap"], 7, True)) if g else "",
                  r["note"], flag))
        print()
    print("%-8s %3s %10s %7s %7s %7s %5s %6s%s" % ("family", "n", "points", "costF", "qual", "riskF", "inv", "maxT",
          "%8s" % "gap%" if g else ""))
    for s in summarize(results):
        warn = ""
        if s["invalid"]:
            warn += "  !! INVALID"
        if s["max_t"] > TIME_WARN:
            warn += "  !! SLOW"
        print("%-8s %3d %10.3f %7.4f %7.4f %7.4f %5d %6.2f%s%s" % (s["family"], s["n"], s["points"], s["cost_f"],
              s["quality"], s["risk_f"], s["invalid"], s["max_t"], (" " + fg(s["gap"], 7, True)) if g else "", warn))
    print("mean points/test: %.4f" % (sum(r["points"] for r in results) / max(1, len(results))))


def print_ab(cand, best, cname, bname):
    print("\n== A/B: %s (cand) - %s (best) ==" % (cname, bname))
    fc = {s["family"]: s for s in summarize(cand)}
    fb = {s["family"]: s for s in summarize(best)}
    g = has_ref(cand)
    print("%-8s %10s %10s %9s %8s %8s %8s %5s%s" % ("family", "cand", "best", "dPoints", "dCostF", "dQual", "dRiskF", "inv",
          "%8s" % "dGap" if g else ""))
    for f in fc:
        c, b = fc[f], fb[f]
        dg = (" " + fg(None if c["gap"] is None or b["gap"] is None else c["gap"] - b["gap"], 7, True)) if g else ""
        print("%-8s %10.3f %10.3f %+9.3f %+8.4f %+8.4f %+8.4f %5d%s" % (f, c["points"], b["points"],
              c["points"] - b["points"], c["cost_f"] - b["cost_f"], c["quality"] - b["quality"],
              c["risk_f"] - b["risk_f"], c["invalid"], dg))
    diffs = sorted(((c["points"] - b["points"], c["test"]) for c, b in zip(cand, best)))
    print("biggest drops:")
    for d, t in diffs[:5]:
        if d < 0:
            print("  %-28s %+9.4f" % (t, d))
    inv = [c["test"] for c in cand if not c["valid"]]
    if inv:
        print("!! candidate INVALID on: %s" % ", ".join(inv))


def save(results, exe, set_name):
    d = os.path.join(ROOT, "bench_results")
    os.makedirs(d, exist_ok=True)
    ts = time.strftime("%Y%m%d_%H%M%S")
    name = os.path.splitext(os.path.basename(exe))[0]
    path = os.path.join(d, "%s_%s_%s.json" % (ts, name, set_name))
    with open(path, "w") as f:
        json.dump({"binary": os.path.basename(exe), "set": set_name, "timestamp": ts, "tests": results,
                   "summary": summarize(results)}, f, indent=1)
    return path


def need(path, what):
    if not os.path.isfile(path):
        sys.exit("error: %s not found: %s (build it first; the bench never builds)" % (what, path))
    return path


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("files", nargs="*", help="explicit instance files (default: whole --set)")
    ap.add_argument("--set", default="tune", choices=["tune", "holdout", "plant", "plantr", "cw"])
    ap.add_argument("--bin", default=os.path.join("bin", "main.exe"))
    ap.add_argument("--ab", metavar="BEST_BIN", help="also run this binary and print deltas (cand - best)")
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--quiet", action="store_true", help="no per-test table")
    ap.add_argument("--timeout", type=float, default=TIMEOUT, help="solver timeout in s (default %(default)s)")
    ap.add_argument("--pin", help="comma-separated logical CPUs; each run is pinned to a free one and "
                    "--jobs becomes their count (e.g. 0,2,4,6 = the 4 fast Zen 5 cores, IM-29)")
    a = ap.parse_args()
    globals()["TIMEOUT"] = a.timeout
    if a.pin:
        import queue
        cpus = [int(c) for c in a.pin.split(",")]
        globals()["PIN_POOL"] = queue.Queue()
        for c in cpus:
            PIN_POOL.put(c)
        a.jobs = len(cpus)

    need(SCORER, "scorer")
    exe = need(os.path.abspath(a.bin), "solver")
    best = need(os.path.abspath(a.ab), "best solver") if a.ab else None
    if a.files:
        tests = [os.path.abspath(p) for f in a.files for p in (sorted(glob.glob(f)) or [f])]
        set_name = "custom"
    else:
        tests = sorted(glob.glob(os.path.join(ROOT, "tests", a.set, "*.in")))
        set_name = a.set
    if not tests:
        sys.exit("error: no tests found (run python tools/make_tests.py)")

    res = run_all(exe, tests, a.jobs)
    print_summary("%s on %s (%d tests)" % (os.path.basename(exe), set_name, len(tests)), res, not a.quiet)
    print("saved:", save(res, exe, set_name))
    if best:
        rb = run_all(best, tests, a.jobs)
        print_summary("%s on %s" % (os.path.basename(best), set_name), rb, False)
        print("saved:", save(rb, best, set_name))
        print_ab(res, rb, os.path.basename(exe), os.path.basename(best))
    if any(not r["valid"] for r in res):
        sys.exit(1)


if __name__ == "__main__":
    main()
