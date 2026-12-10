"""M11e step 1 runner (IM-47, E-80): AP-guided beam construction vs SA, and SA from the construction.

python tools/r3/run11e.py [--jobs 20] [--report-only]
Builds bin/construct.exe and the bin/m11e_init.cpp scratch SA (FIXED_ITERS 64M, T0MUL 1/0.1/0.01/0.001,
2 seeds), runs everything in parallel, stores bin/run11e/results.json, prints the tables.
"""
import argparse, glob, json, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BIN = os.path.join(ROOT, "bin")
OUT = os.path.join(BIN, "run11e")
SCORER = os.path.join(BIN, "local_scorer.exe")
CONS = os.path.join(BIN, "construct.exe")
SEEDS = [0x9E3779B97F4A7C15, 0x2545F4914F6CDD1D]  # tools/sweep.py seeds 1-2
T0S = ["1", "0.1", "0.01", "0.001"]
WS = [1, 8, 64, 256]
KAPPAS = ["0", "1"]
K = 8
ITERS = 64000000


def tests():
    t = sorted(glob.glob(os.path.join(ROOT, "tests/plantr/*.in")))
    for fam in ["b80-flat-mixed", "b80-cost-mixed", "ap-flat-iv05", "ap-flat-iv25", "ap-flat-light",
                "ap-flat-prec", "ap-flat-none"]:
        t += sorted(glob.glob(os.path.join(ROOT, "tests/plant/%s_n*.in" % fam)))
    t += sorted(glob.glob(os.path.join(ROOT, "tests/tune/*_n500_*.in")))
    t += sorted(glob.glob(os.path.join(ROOT, "tests/free/light_*.in")))
    return t


def family(t):
    d = os.path.basename(os.path.dirname(t))
    b = os.path.basename(t).split("_n")[0]
    if d == "plantr":
        return "r." + b.replace("rnd-flat-", "")
    if d == "tune":
        return "tune"
    if d == "free":
        return "free-light"
    return b


def score(inst, ordf):
    s = subprocess.run([SCORER, inst, ordf], capture_output=True, text=True)
    m = re.search(r"points:\s*([-\d.]+)", s.stdout)
    v = "valid: yes" in s.stdout
    return (float(m.group(1)) if m and v else 0.0), v


def sa_exe(t0, seed):
    return os.path.join(BIN, "m11e_t%s_s%d.exe" % (t0.replace(".", "p"), seed))


def build():
    jobs = [("g++", "-O2", "-std=c++17", os.path.join(ROOT, "tools/r3/construct.cpp"), "-o", CONS)]
    for t0 in T0S:
        for s in range(2):
            if s == 1 and t0 != "1":
                continue
            jobs.append(("g++", "-O2", "-std=c++17", "-DFIXED_ITERS=%d" % ITERS, "-DSA_SEED=%dULL" % SEEDS[s],
                         "-DT0MUL=%s" % t0, os.path.join(BIN, "m11e_init.cpp"), "-o", sa_exe(t0, s)))
    with ThreadPoolExecutor(8) as ex:
        for r in ex.map(lambda c: subprocess.run(c, capture_output=True, text=True), jobs):
            if r.returncode:
                sys.exit(r.stderr)


def tag(t):
    return os.path.basename(os.path.dirname(t)) + "_" + os.path.splitext(os.path.basename(t))[0]


def run_cons(t, W, kap):
    o = os.path.join(OUT, "%s_c_W%d_k%s.ord" % (tag(t), W, kap))
    with open(t) as fi, open(o, "w") as fo:
        r = subprocess.run([CONS, "--beam", str(W), "--k", str(K), "--kappa", kap], stdin=fi, stdout=fo,
                           stderr=subprocess.PIPE, text=True)
    m = re.search(r"RESULT (.*)", r.stderr)
    d = dict(kv.split("=") for kv in m.group(1).split()) if m else {}
    pts, val = score(t, o)
    return {"test": t, "kind": "cons", "W": W, "kappa": kap, "points": pts, "valid": val, "ord": o,
            "died": int(d.get("died", -1)), "fallback": int(d.get("fallback", -1)),
            "tap": float(d.get("tap", 0)), "tbeam": float(d.get("tbeam", 0)), "regret": float(d.get("regret", 0)),
            "beambest": float(d.get("beambest", 0))}


def run_sa(t, t0, seed, init=None):
    name = "%s_sa_t%s_s%d%s.out" % (tag(t), t0, seed, "_init" if init else "")
    o = os.path.join(OUT, name)
    env = dict(os.environ)
    env.pop("INIT_ORDER", None)
    if init:
        env["INIT_ORDER"] = init
    import time
    st = time.time()
    with open(t) as fi, open(o, "w") as fo:
        r = subprocess.run([sa_exe(t0, seed)], stdin=fi, stdout=fo, stderr=subprocess.PIPE, text=True, env=env)
    el = time.time() - st
    pts, val = score(t, o)
    used = ("valid, used" in r.stderr) if init else None
    return {"test": t, "kind": "sa", "t0": t0, "seed": seed, "init": bool(init), "init_used": used,
            "points": pts, "valid": val, "ord": o, "time": el}


def run_eval(t, what, ordf):
    with open(t) as fi:
        r = subprocess.run([CONS, "--eval", ordf], stdin=fi, capture_output=True, text=True)
    m = re.search(r"RESULT (.*)", r.stderr)
    d = dict(kv.split("=") for kv in m.group(1).split()) if m else {}
    return {"test": t, "kind": "eval", "what": what, "regret": float(d.get("regret", "nan")),
            "ap": float(d.get("ap", "nan")), "rc0": int(d.get("rc0", -1)), "lambda": float(d.get("lambda", 0)),
            "valid": int(d.get("valid", 0)), "points": float(d.get("points", 0))}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--jobs", type=int, default=20)
    ap.add_argument("--report-only", action="store_true")
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    jf = os.path.join(OUT, "results.json")
    T = tests()
    if not a.report_only:
        build()
        res = []
        with ThreadPoolExecutor(a.jobs) as ex:
            fut = [ex.submit(run_sa, t, "1", s) for t in T for s in range(2)]
            fut += [ex.submit(run_cons, t, W, k) for t in T for W in WS for k in KAPPAS]
            res = [f.result() for f in fut]
        best = {}
        for r in res:
            if r["kind"] == "cons" and r["valid"] and (r["test"] not in best or r["points"] > best[r["test"]]["points"]):
                best[r["test"]] = r
        with ThreadPoolExecutor(a.jobs) as ex:
            fut = [ex.submit(run_sa, t, t0, 0, best[t]["ord"]) for t in T if t in best for t0 in T0S]
            fut += [ex.submit(run_eval, t, "sa", [r for r in res if r["kind"] == "sa" and r["test"] == t
                                                 and r["seed"] == 0][0]["ord"]) for t in T]
            fut += [ex.submit(run_eval, t, "cons", best[t]["ord"]) for t in T if t in best]
            fut += [ex.submit(run_eval, t, "ans", os.path.splitext(t)[0] + ".ans") for t in T
                    if os.path.isfile(os.path.splitext(t)[0] + ".ans")]
            res += [f.result() for f in fut]
        # regret of the best SA-from-construction output
        with ThreadPoolExecutor(a.jobs) as ex:
            fut = []
            for t in T:
                c = [r for r in res if r["kind"] == "sa" and r["init"] and r["test"] == t]
                if c:
                    fut.append(ex.submit(run_eval, t, "sainit", max(c, key=lambda r: r["points"])["ord"]))
            res += [f.result() for f in fut]
        json.dump(res, open(jf, "w"), indent=1)
    res = json.load(open(jf))
    report(T, res)


def ref_points(t):
    ans = os.path.splitext(t)[0] + ".ans"
    return score(t, ans)[0] if os.path.isfile(ans) else None


def report(T, res):
    def get(t, **kw):
        return [r for r in res if r["test"] == t and all(r.get(k) == v for k, v in kw.items())]
    rows = {}
    for t in T:
        sa = [r["points"] for r in get(t, kind="sa", init=False)]
        cons = {(r["W"], r["kappa"]): r for r in get(t, kind="cons")}
        si = {r["t0"]: r["points"] for r in get(t, kind="sa", init=True)}
        ev = {r["what"]: r for r in get(t, kind="eval")}
        bc = max([c["points"] for c in cons.values()] + [0])
        rows[t] = dict(fam=family(t), sa=sum(sa) / len(sa), sa1=sa[0], cons=cons, bc=bc, si=si, ev=ev,
                       ref=ref_points(t))
    cfgs = [(W, k) for W in WS for k in KAPPAS]
    fams = []
    for t in T:
        if rows[t]["fam"] not in fams:
            fams.append(rows[t]["fam"])
    print("Per-family mean points (SA = M10b 64M, mean of 2 seeds; C = construction W/kappa; best C; SA from best C by T0MUL)")
    hdr = "%-16s %3s %7s " % ("family", "n", "SA") + " ".join("C%d/%s" % c for c in cfgs) + "  bestC " + \
        " ".join("I%s" % t0 for t0 in T0S) + "   ref"
    print(hdr)
    for f in fams + ["ALL"]:
        ts = [t for t in T if f == "ALL" or rows[t]["fam"] == f]
        mean = lambda xs: sum(xs) / len(xs)
        line = "%-16s %3d %7.2f " % (f, len(ts), mean([rows[t]["sa"] for t in ts]))
        line += " ".join("%6.2f" % mean([rows[t]["cons"][c]["points"] for t in ts]) for c in cfgs)
        line += " %6.2f " % mean([rows[t]["bc"] for t in ts])
        line += " ".join("%6.2f" % mean([rows[t]["si"].get(t0, 0) for t in ts]) for t0 in T0S)
        refs = [rows[t]["ref"] for t in ts if rows[t]["ref"]]
        line += "  %6.2f" % mean(refs) if len(refs) == len(ts) else ""
        print(line)
    print("\nPer-family mean gap%% to .ans reference (plant only): SA / bestC / best SA-from-C")
    for f in fams:
        ts = [t for t in T if rows[t]["fam"] == f and rows[t]["ref"]]
        if not ts:
            continue
        g = lambda p, t: 100 * (p / rows[t]["ref"] - 1)
        mean = lambda xs: sum(xs) / len(xs)
        print("%-16s SA %6.2f  bestC %6.2f  SAfromC %6.2f" % (
            f, mean([g(rows[t]["sa"], t) for t in ts]), mean([g(rows[t]["bc"], t) for t in ts]),
            mean([g(max(rows[t]["si"].values() or [0]), t) for t in ts])))
    print("\nPer test: SA mean, best C (cfg), best SA-from-C (T0MUL), regret (S-units) SA seed1 / bestC / SAfromC / ans, AP value, rc0 arcs SA/C")
    for t in T:
        r = rows[t]
        bcfg = max(r["cons"].values(), key=lambda c: c["points"])
        bsi = max(r["si"].items(), key=lambda kv: kv[1]) if r["si"] else ("-", 0)
        ev = r["ev"]
        rg = lambda w: ("%8.1f" % ev[w]["regret"]) if w in ev else "       -"
        print("%-34s SA %6.2f  C %6.2f (W%d/k%s)  I %6.2f (%s)  reg %s %s %s %s  AP %8.1f  rc0 %s/%s%s" % (
            os.path.basename(t)[:34], r["sa"], r["bc"], bcfg["W"], bcfg["kappa"], bsi[1], bsi[0], rg("sa"), rg("cons"),
            rg("sainit"), rg("ans"), ev["sa"]["ap"], ev["sa"]["rc0"], ev.get("cons", {}).get("rc0", "-"),
            "" if r["ref"] is None else "  ref %.2f" % r["ref"]))
    print("\nInvalid / died / fallback construction runs:")
    for t in T:
        for c in rows[t]["cons"].values():
            if not c["valid"] or c["died"] or c["fallback"]:
                print("  %s W%d k%s valid %s died %s fallback %s" % (os.path.basename(t), c["W"], c["kappa"],
                                                                     c["valid"], c["died"], c["fallback"]))
    print("\nConstruction time at N=500 (AP + beam, s): mean / max over N=500 tests")
    for W in WS:
        for k in KAPPAS:
            ts = [rows[t]["cons"][(W, k)] for t in T if "_n500_" in t]
            tt = [c["tap"] + c["tbeam"] for c in ts]
            print("  W%-4d k%s  %.3f / %.3f" % (W, k, sum(tt) / len(tt), max(tt)))
    sat = [r["time"] for r in res if r["kind"] == "sa"]
    print("SA run wall time max %.1f s" % max(sat))


if __name__ == "__main__":
    main()
