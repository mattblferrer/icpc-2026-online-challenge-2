#!/usr/bin/env python3
"""Greedy polish check (diagnostic, E-54): is an order a local optimum for segment exchange
(or-3opt, no reversal) where two of the three new edges come from top-K candidate lists?

    python tools/polish_check.py INSTANCE ORDER [K]      # K = 10 by default

Candidates are ranked by W = S - lam*R. A move is applied only if the exact order is valid
(intervals, precedence, Cost <= B) and the exact log-objective f improves; best-gain first.
Prints points before and after, the number of applied moves and of exact checks.
"""
import sys, math, numpy as np
def load(inst):
    tok = open(inst).read().split(); it = iter(tok)
    n, L0, B = int(next(it)), int(next(it)), int(next(it))
    Q, O, pin, pout = 0.0, [], [], []
    for _ in range(n):
        Q += float(next(it)); O.append(int(next(it))); pin.append(int(next(it))); pout.append(int(next(it)))
    S = np.array([[float(next(it)) for _ in range(n)] for _ in range(n)])
    R = np.array([[float(next(it)) for _ in range(n)] for _ in range(n)])
    m = int(next(it)); E = [(int(next(it)) - 1, int(next(it)) - 1) for _ in range(m)]
    iv = [(int(next(it)), int(next(it))) for _ in range(n)]
    return dict(n=n, L0=L0, B=B, Q=Q, O=O, pin=pin, pout=pout, S=S, R=R, E=E, iv=iv)
def evalf(I, p):
    n = I["n"]; pos = [0] * n
    for k, a in enumerate(p):
        lo, hi = I["iv"][a]
        if not (lo <= k + 1 <= hi): return None
        pos[a] = k
    for u, v in I["E"]:
        if pos[u] >= pos[v]: return None
    ctx, cost = I["L0"], 0
    for a in p: cost += I["pin"][a] * ctx + I["pout"][a] * I["O"][a]; ctx += I["O"][a]
    if cost > I["B"]: return None
    pa = np.array(p); G = I["S"][pa[:-1], pa[1:]].sum(); Er = I["R"][pa[:-1], pa[1:]].sum()
    f = (math.log(I["Q"] + G) if I["Q"] + G > 0 else -1e9) - cost / I["B"] - 0.002 * Er
    pts = 100 * (I["Q"] + G) / (I["Q"] + 100 * (n - 1)) * math.exp(-cost / I["B"] - 0.002 * Er) if I["Q"] + 100 * (n - 1) > 0 else 0
    return f, pts
def polish(I, p, K):
    n = I["n"]; S, R = I["S"], I["R"]
    f0, pts0 = evalf(I, p)
    pa = np.array(p); lam = 0.002 * (I["Q"] + S[pa[:-1], pa[1:]].sum())
    Wn = S - lam * R
    W = Wn.tolist(); Wl = [row + [0.0] for row in W] + [[0.0] * (n + 1)]
    cs = [[b for b in np.argsort(-Wn[a])[:K + 1] if b != a][:K] for a in range(n)]
    cp = [[a for a in np.argsort(-Wn[:, b])[:K + 1] if a != b][:K] for b in range(n)]
    moves = tried = 0; cur = list(p); fcur = f0
    while True:
        q = [n] + cur + [n]; L = len(q)
        pos = {v: i for i, v in enumerate(q) if v != n}
        cand = set()
        def add(i, j, k):
            a, x1, xe, y1, ye, c = q[i], q[i + 1], q[j], q[j + 1], q[k], q[k + 1]
            g = Wl[a][y1] + Wl[ye][x1] + Wl[xe][c] - Wl[a][x1] - Wl[xe][y1] - Wl[ye][c]
            if g > 1e-9: cand.add((g, i, j, k))
        for i in range(0, L - 3):
            a, x1 = q[i], q[i + 1]
            if a != n:
                for y1 in cs[a]:
                    j = pos[y1] - 1
                    if j <= i: continue
                    for ye in cp[x1]:
                        k = pos[ye]
                        if j + 1 <= k <= L - 2: add(i, j, k)
                    xe = q[j]
                    for c in cs[xe]:
                        k = pos[c] - 1
                        if j + 1 <= k <= L - 2: add(i, j, k)
            for ye in cp[x1]:
                k = pos[ye]
                if k <= i + 1 or k > L - 2: continue
                c = q[k + 1]
                if c == n: continue
                for xe in cp[c]:
                    j = pos[xe]
                    if i + 1 <= j < k: add(i, j, k)
        done = False
        for g, i, j, k in sorted(cand, reverse=True):
            q2 = q[:i + 1] + q[j + 1:k + 1] + q[i + 1:j + 1] + q[k + 1:]
            tried += 1
            r = evalf(I, q2[1:-1])
            if r and r[0] > fcur + 1e-12:
                cur, fcur = q2[1:-1], r[0]; moves += 1; done = True; break
        if not done: break
    return cur, moves, tried, pts0, evalf(I, cur)[1]
inst, order = sys.argv[1], sys.argv[2]
K = int(sys.argv[3]) if len(sys.argv) > 3 else 10
I = load(inst)
p = [int(x) - 1 for x in open(order).read().split()]
if I["n"] < 3: print("skip"); sys.exit()
cur, mv, tried, a, b = polish(I, p, K)
print("%-26s %8.4f -> %8.4f (%+.3f%%) moves %3d tried %5d" % (inst.replace("\\", "/").split("/")[-1], a, b, 100 * (b / a - 1) if a else 0, mv, tried))
