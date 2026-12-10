#!/usr/bin/env python3
"""Scratch generator: symmetric / geometric S,R variants (research round 3).
usage: gen_sym.py KIND N SEED > file.in
KIND: symflat  (S,R symmetric uniform, O=0, unconstrained)
      geoflat  (agents in 2D, S = 100(1-d/sqrt2), R = d/sqrt2 symmetric, O=0, unconstrained)
      nearsym  (S = sym base + asym noise +-10, R likewise +-0.1, O=0, unconstrained)
      symcost  (S,R symmetric uniform, O/pin random, B = 1.3 Cost(Smith), unconstrained)
      geocost  (geometric S,R, O/pin random, B = 1.3 Cost(Smith), unconstrained)
      asymflat (S,R independent uniform: the control, like atsp diag)
"""
import math, random, sys

kind, n, seed = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
rng = random.Random("%s|%d|%d" % (kind, n, seed))

def fmt(x):
    ip, fp = divmod(x, 1000)
    return str(ip) if fp == 0 else ("%d.%03d" % (ip, fp)).rstrip("0")

Q = [rng.randint(0, 100000) for _ in range(n)]
L0 = rng.randint(1, 200000)
pin = [rng.randint(1, 200) for _ in range(n)]
pout = [rng.randint(1, 200) for _ in range(n)]
flat = kind.endswith("flat") or kind == "nearsym"
O = [0] * n if flat else [rng.randint(0, 3000) for _ in range(n)]

S = [[0] * n for _ in range(n)]
R = [[0] * n for _ in range(n)]
if kind.startswith("geo"):
    pts = [(rng.random(), rng.random()) for _ in range(n)]
    for i in range(n):
        for j in range(n):
            if i != j:
                d = math.dist(pts[i], pts[j]) / math.sqrt(2)
                S[i][j] = int(round(100000 * (1 - d)))
                R[i][j] = int(round(1000 * d))
elif kind == "asymflat":
    for i in range(n):
        for j in range(n):
            if i != j:
                S[i][j] = rng.randint(0, 100000); R[i][j] = rng.randint(0, 1000)
else:
    for i in range(n):
        for j in range(i + 1, n):
            s = rng.randint(0, 100000); r = rng.randint(0, 1000)
            S[i][j] = S[j][i] = s; R[i][j] = R[j][i] = r
    if kind == "nearsym":
        for i in range(n):
            for j in range(n):
                if i != j:
                    S[i][j] = min(100000, max(0, S[i][j] + rng.randint(-10000, 10000)))
                    R[i][j] = min(1000, max(0, R[i][j] + rng.randint(-100, 100)))

def cost_of(order):
    ctx, c = L0, 0
    for a in order:
        c += pin[a] * ctx + pout[a] * O[a]; ctx += O[a]
    return c

smith = sorted(range(n), key=lambda i: O[i] / pin[i])
B = 2 * cost_of(smith) if flat else int(cost_of(smith) * 1.3)
out = ["%d %d %d" % (n, L0, B)]
for i in range(n):
    out.append("%s %d %d %d" % (fmt(Q[i]), O[i], pin[i], pout[i]))
for i in range(n):
    out.append(" ".join(fmt(x) for x in S[i]))
for i in range(n):
    out.append(" ".join(fmt(x) for x in R[i]))
out.append("0")
for i in range(n):
    out.append("1 %d" % n)
sys.stdout.write("\n".join(out) + "\n")
