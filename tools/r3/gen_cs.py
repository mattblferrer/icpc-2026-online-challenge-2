#!/usr/bin/env python3
"""Scratch generator (research round 3): wide cost scales with a non-binding budget.
usage: gen_cs.py K N SEED CONS > file.in
O log-uniform 1..50000, pin/pout log-uniform 1..10000, L0 log-uniform 1..200000,
S uniform 0..100, R uniform 0..1, B = K * Cost(Smith order).
CONS: 0 = unconstrained; 1 = light (N/4 forward edges of a random hidden order, 10% narrow intervals
around it); the hidden order is a noisy Smith order so it stays cheap.
"""
import math, random, sys

K, n, seed, cons = float(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
rng = random.Random("cs|%s|%d|%d|%d" % (sys.argv[1], n, seed, cons))
lu = lambda lo, hi: int(round(math.exp(rng.uniform(math.log(lo), math.log(hi)))))
def fmt(x):
    ip, fp = divmod(x, 1000)
    return str(ip) if fp == 0 else ("%d.%03d" % (ip, fp)).rstrip("0")
Q = [rng.randint(0, 100000) for _ in range(n)]
L0 = lu(1, 200000)
O = [lu(1, 50000) for _ in range(n)]
pin = [lu(1, 10000) for _ in range(n)]
pout = [lu(1, 10000) for _ in range(n)]
S = [[0 if i == j else rng.randint(0, 100000) for j in range(n)] for i in range(n)]
R = [[0 if i == j else rng.randint(0, 1000) for j in range(n)] for i in range(n)]
def cost_of(order):
    ctx, c = L0, 0
    for a in order:
        c += pin[a] * ctx + pout[a] * O[a]; ctx += O[a]
    return c
smith = sorted(range(n), key=lambda i: O[i] / pin[i])
hidden = sorted(range(n), key=lambda i: O[i] / pin[i] * math.exp(rng.gauss(0, 0.3)))
B = int(K * max(cost_of(smith), cost_of(hidden)))
assert B <= 10**15, B
pos = {a: k for k, a in enumerate(hidden)}
edges, iv = [], [(1, n)] * n
if cons:
    es = set()
    while len(es) < n // 4:
        i = rng.randrange(n - 1); j = min(n - 1, i + 1 + int(rng.expovariate(1 / 8.0)))
        es.add((hidden[i], hidden[j]))
    edges = sorted(es)
    iv = []
    for a in range(n):
        if rng.random() < 0.1:
            p = pos[a] + 1; w = rng.randint(0, 10); l = max(1, p - rng.randint(0, w)); iv.append((l, min(n, l + w)))
            if not (iv[-1][0] <= p <= iv[-1][1]): iv[-1] = (p, p)
        else:
            iv.append((1, n))
out = ["%d %d %d" % (n, L0, B)]
out += ["%s %d %d %d" % (fmt(Q[i]), O[i], pin[i], pout[i]) for i in range(n)]
out += [" ".join(fmt(x) for x in S[i]) for i in range(n)]
out += [" ".join(fmt(x) for x in R[i]) for i in range(n)]
out.append(str(len(edges)))
out += ["%d %d" % (u + 1, v + 1) for u, v in edges]
out += ["%d %d" % lr for lr in iv]
sys.stdout.write("\n".join(out) + "\n")
