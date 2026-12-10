#!/usr/bin/env python3
"""PLAN 12b: planted reference in the cost-relevant regime.
usage: plant_cost.py N SEED SCALE SIGMA A CONS SLACK OUT.in OUT.ans

Reference P = Smith order with lognormal noise SIGMA (cheap), constraints planted around P,
B = Cost(P) * (1 + SLACK), so P is valid and the budget is tight around cheap orders.
SCALE (O / pin / pout / L0 as in gen.py): mixed | cost | heavy | dag
A: 0 = S uniform 0..100 on every arc; A > 0 = S on P's path ~ U(A, 100) with R on it ~ U(0, 0.3)
   (P is then cheap and gain-rich; the SA has to find P's path inside the budget).
R off the path: uniform 0..1 (0..0.15 for SCALE cost / heavy, as gen.py).
CONS: none | prec (M = N/2, local 0.5, full intervals) | mixed (M = 2N, gen.py "mixed" intervals)
      | dense (M = 5000, local 0.3, full intervals) | heavy (M = 5000, local 0.3, "narrow" intervals)
Writes OUT.in and OUT.ans = P (1-based). Deterministic in the arguments.
"""
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen  # noqa: E402

n, seed, scale, sigma, A, cons, slack = (int(sys.argv[1]), int(sys.argv[2]), sys.argv[3], float(sys.argv[4]),
                                         int(sys.argv[5]), sys.argv[6], float(sys.argv[7]))
oin, oans = sys.argv[8], sys.argv[9]
rng = random.Random("plantcost|" + "|".join(sys.argv[1:8]))
lu = gen.loguni
qm = [rng.randint(0, 100000) for _ in range(n)]
if scale == "mixed":
    O = [lu(rng, 1, 20000) if rng.random() > 0.05 else 0 for _ in range(n)]
    pin = [lu(rng, 1, 3000) for _ in range(n)]
    pout = [lu(rng, 1, 3000) for _ in range(n)]
    L0 = lu(rng, 1, 20000)
elif scale == "cost":
    O = [0 if rng.random() < 0.03 else lu(rng, 1, 50000) for _ in range(n)]
    pin = [lu(rng, 1, 10000) for _ in range(n)]
    pout = [lu(rng, 1, 10000) for _ in range(n)]
    L0 = lu(rng, 1, 5000)
elif scale == "heavy":
    O = [rng.randint(0, 5000) for _ in range(n)]
    pin = [lu(rng, 1, 1000) for _ in range(n)]
    pout = [lu(rng, 1, 1000) for _ in range(n)]
    L0 = lu(rng, 1, 200000)
elif scale == "dag":
    O = [lu(rng, 1, 50000) for _ in range(n)]
    pin = [lu(rng, 1, 10000) for _ in range(n)]
    pout = [lu(rng, 1, 10000) for _ in range(n)]
    L0 = lu(rng, 1, 200000)
else:
    sys.exit("bad SCALE")
P = gen.smith_order(rng, O, pin, sigma)
pos = [0] * n
for k, a in enumerate(P):
    pos[a] = k + 1
rmax = 150 if scale in ("cost", "heavy") else 1000
S = gen.rand_mat(rng, n, 0, 100000)
R = gen.rand_mat(rng, n, 0, rmax)
if A > 0:
    for k in range(n - 1):
        S[P[k]][P[k + 1]] = rng.randint(A * 1000, 100000)
        R[P[k]][P[k + 1]] = rng.randint(0, 300)
for i in range(n):
    S[i][i] = R[i][i] = 0
m, local, mode = {"none": (0, 0.5, "full"), "prec": (n // 2, 0.5, "full"), "mixed": (2 * n, 0.5, "mixed"),
                  "dense": (5000, 0.3, "full"), "heavy": (5000, 0.3, "narrow")}[cons]
edges = [(P[i] + 1, P[j] + 1) for i, j in gen.make_edges(rng, n, m, local)] if m else []
rng.shuffle(edges)
iv = [(1, n) if mode == "full" else gen.make_interval(rng, n, pos[i], mode) for i in range(n)]
c = gen.cost_of(P, L0, O, pin, pout)
B = max(1, min(int(c * (1 + slack)), gen.MAXB))
assert c <= B
out = ["%d %d %d" % (n, L0, B)]
out += ["%s %d %d %d" % (gen.fmt(qm[i]), O[i], pin[i], pout[i]) for i in range(n)]
out += [" ".join(gen.fmt(x) for x in S[i]) for i in range(n)]
out += [" ".join(gen.fmt(x) for x in R[i]) for i in range(n)]
out += [str(len(edges))] + ["%d %d" % e for e in edges] + ["%d %d" % x for x in iv]
with open(oin, "w", newline="\n") as f:
    f.write("\n".join(out) + "\n")
with open(oans, "w", newline="\n") as f:
    f.write(" ".join(str(a + 1) for a in P) + "\n")
