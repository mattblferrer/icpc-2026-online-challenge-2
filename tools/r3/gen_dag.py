#!/usr/bin/env python3
"""Scratch generator (research round 3): dense precedence DAG with wide intervals.
usage: gen_dag.py SIGMA LOCAL N SEED SLACK > file.in
O log-uniform 1..50000, pin/pout log-uniform 1..10000 (cost-family scales), hidden order =
Smith with lognormal noise SIGMA (large SIGMA ~ random), M = 5000 edges forward in the hidden
order (fraction LOCAL short-range), all intervals [1, N], S/R uniform, B = Cost(hidden)*(1+SLACK).
"""
import math, os, random, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen

sigma, local, n, seed, slack = float(sys.argv[1]), float(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), float(sys.argv[5])
rng = random.Random("dag|%s|%s|%d|%d|%s" % (sys.argv[1], sys.argv[2], n, seed, sys.argv[5]))
qm = [rng.randint(0, 100000) for _ in range(n)]
L0 = gen.loguni(rng, 1, 200000)
O = [gen.loguni(rng, 1, 50000) for _ in range(n)]
pin = [gen.loguni(rng, 1, 10000) for _ in range(n)]
pout = [gen.loguni(rng, 1, 10000) for _ in range(n)]
order = gen.smith_order(rng, O, pin, sigma)
S = gen.rand_mat(rng, n, 0, 100000)
R = gen.rand_mat(rng, n, 0, 1000)
for i in range(n):
    S[i][i] = R[i][i] = 0
edges = [(order[i] + 1, order[j] + 1) for i, j in gen.make_edges(rng, n, 5000, local)]
rng.shuffle(edges)
c = gen.cost_of(order, L0, O, pin, pout)
B = int(c * (1 + slack))
out = ["%d %d %d" % (n, L0, B)]
out += ["%s %d %d %d" % (gen.fmt(qm[i]), O[i], pin[i], pout[i]) for i in range(n)]
out += [" ".join(gen.fmt(x) for x in S[i]) for i in range(n)]
out += [" ".join(gen.fmt(x) for x in R[i]) for i in range(n)]
out.append(str(len(edges)))
out += ["%d %d" % e for e in edges]
out += ["1 %d" % n] * n
sys.stdout.write("\n".join(out) + "\n")
