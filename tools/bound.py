#!/usr/bin/env python3
"""Upper bound on the points of an instance (diagnostic for headroom; needs numpy + scipy).

    python tools/bound.py tests/tune/*.in [--json RESULT.json]

f = ln(Q+G) - Cost/B - 0.002E. For any lam > 0, ln x <= ln lam - 1 + x/lam (tangent), so
    ln(Q+G) - 0.002E <= ln lam - 1 + Q/lam + (1/lam) * sum over path edges of (S - 0.002*lam*R).
The path sum is bounded by an assignment problem (cycle cover with a dummy node, no self loops).
Cost is bounded below by the unconstrained Smith order (ascending O/pin), which minimizes
sum over (a before b) of O_a*pin_b. Precedence and intervals are ignored, so the bound is loose
on heavily constrained instances. Points <= 100/U * exp(min over lam of the bound - Cmin/B).
With --json, also prints each test's points from a bench result and the gap to the bound.
"""
import argparse
import glob
import json
import math
import os

import numpy as np
from scipy.optimize import linear_sum_assignment


def read(path):
    tok = open(path).read().split()
    it = iter(tok)
    n, L0, B = int(next(it)), int(next(it)), int(next(it))
    Q, O, pin, pout = [], [], [], []
    for _ in range(n):
        Q.append(float(next(it))), O.append(int(next(it))), pin.append(int(next(it))), pout.append(int(next(it)))
    S = np.array([float(next(it)) for _ in range(n * n)]).reshape(n, n)
    R = np.array([float(next(it)) for _ in range(n * n)]).reshape(n, n)
    return n, L0, B, Q, O, pin, pout, S, R


def smith_cost(n, L0, O, pin, pout):
    order = sorted(range(n), key=lambda i: (O[i] / pin[i]))
    ctx, c = L0, 0
    for a in order:
        c += pin[a] * ctx + pout[a] * O[a]
        ctx += O[a]
    return c


def ap_max(W):
    """Max-weight cycle cover of the path problem: W is n x n, a dummy node closes the path."""
    n = W.shape[0]
    M = np.zeros((n + 1, n + 1))
    M[:n, :n] = W
    big = 1e9
    for i in range(n):
        M[i, i] = -big
    M[n, n] = -big
    r, c = linear_sum_assignment(M, maximize=True)
    return M[r, c].sum()


def bound(path):
    n, L0, B, Q, O, pin, pout, S, R = read(path)
    q = sum(Q)
    U = q + 100.0 * (n - 1)
    cmin = smith_cost(n, L0, O, pin, pout)
    if n == 1:
        return (100.0 if U == 0 else 100.0 * q / U) * math.exp(-cmin / B), cmin / B
    best = math.inf
    lo, hi = max(q, 1.0), q + 100.0 * (n - 1)
    lams = [lo * (hi / lo) ** (k / 24) for k in range(25)]
    for lam in lams:
        ap = ap_max(S - 0.002 * lam * R)
        best = min(best, math.log(lam) - 1 + q / lam + ap / lam)
    return 100.0 / U * math.exp(best - cmin / B), cmin / B


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("files", nargs="+")
    ap.add_argument("--json", help="bench result JSON to compare against")
    a = ap.parse_args()
    res = {}
    if a.json:
        res = {x["test"]: x["points"] for x in json.load(open(a.json))["tests"]}
    files = [p for f in a.files for p in (sorted(glob.glob(f)) or [f])]
    fam = {}
    for p in files:
        ub, cr = bound(p)
        t = os.path.basename(p)
        ours = res.get(t)
        line = "%-24s UB %8.3f  Cmin/B %.4f" % (t, ub, cr)
        if ours is not None:
            line += "  ours %8.3f  gap %6.2f%%" % (ours, 100 * (1 - ours / ub) if ub > 0 else 0)
            s = fam.setdefault(t.split("_")[0], [0.0, 0.0])
            s[0] += ub
            s[1] += ours
        print(line, flush=True)
    for f, (u, o) in sorted(fam.items()):
        print("%-8s UB %8.3f ours %8.3f gap %6.2f%%" % (f, u, o, 100 * (1 - o / u)))


if __name__ == "__main__":
    main()
