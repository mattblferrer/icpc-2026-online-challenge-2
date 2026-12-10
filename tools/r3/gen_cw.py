#!/usr/bin/env python3
"""PLAN 12e(a) step 1: generator for cost-relevant instances where the M11e construction can beat the SA.

    python tools/r3/gen_cw.py N SEED [key=val ...] > out.in

Starts from gen.py's edge recipe (edge_n500_s9001: Q = 0, O U(0,3000), pin/pout U(1,500), Smith order
with sigma 0.5, M ~ U(0,N), "mixed" intervals, B = 2 Cost(pi*), S U(0,100), R U(0,1)) and varies one factor
per key (defaults reproduce that recipe, except that M is drawn the same way from this file's own RNG):
  q       zero | small (U(0,10)) | uni (U(0,100))                       default zero
  iv      mixed | light | n05 (5% narrow, rest full) | n25 | full | medium | narrow   default mixed
  m       edge count: an int, or r (U(0,N)), or xN (e.g. x2 = 2N)      default r
  local   share of local precedence edges                               default 0.5
  K       B = floor(K * Cost(pi*))                                      default 2
  scale   edge | cost | mixed | heavy | dag   (O / pin / pout / L0 draws)  default edge
  A       0 = S uniform; else S on pi*'s path ~ U(A,100), R on it ~ U(0,0.3)   default 0
  sigma   noise of the Smith order pi*                                  default 0.5
Valid by construction (pi* satisfies precedence, intervals, Cost <= B). Deterministic in the arguments.
generate(n, seed, params) returns (text, planted order 0-based) for Python callers; the CLI writes LF newlines.
"""
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen  # noqa: E402

DEF = dict(q="zero", iv="mixed", m="r", local="0.5", K="2", scale="edge", A="0", sigma="0.5")


def parse(specs):
    p = dict(DEF)
    for s in specs:
        k, _, v = s.partition("=")
        if k not in DEF:
            raise SystemExit("unknown key " + k)
        p[k] = v
    return p


def ivmake(rng, n, pos, mode):
    if mode == "n05":
        return (1, n) if rng.random() >= 0.05 else gen.make_interval(rng, n, pos, "narrow")
    if mode == "n25":
        return (1, n) if rng.random() >= 0.25 else gen.make_interval(rng, n, pos, "narrow")
    return gen.make_interval(rng, n, pos, mode)


def generate(n, seed, p):
    rng = random.Random("gencw|%d|%d|%s" % (n, seed, ",".join("%s=%s" % kv for kv in sorted(p.items()))))
    lu = gen.loguni
    if p["q"] == "zero":
        qm = [0] * n
    elif p["q"] == "small":
        qm = [rng.randint(0, 10000) for _ in range(n)]
    else:
        qm = [rng.randint(0, 100000) for _ in range(n)]
    L0 = lu(rng, 1, 200000)
    sc = p["scale"]
    if sc == "edge":
        O = [rng.randint(0, 3000) for _ in range(n)]
        pin = [rng.randint(1, 500) for _ in range(n)]
        pout = [rng.randint(1, 500) for _ in range(n)]
    elif sc == "cost":
        O = [0 if rng.random() < 0.03 else lu(rng, 1, 50000) for _ in range(n)]
        pin = [lu(rng, 1, 10000) for _ in range(n)]
        pout = [lu(rng, 1, 10000) for _ in range(n)]
        L0 = lu(rng, 1, 5000)
    elif sc == "mixed":
        O = [lu(rng, 1, 20000) if rng.random() > 0.05 else 0 for _ in range(n)]
        pin = [lu(rng, 1, 3000) for _ in range(n)]
        pout = [lu(rng, 1, 3000) for _ in range(n)]
        L0 = lu(rng, 1, 20000)
    elif sc == "heavy":
        O = [rng.randint(0, 5000) for _ in range(n)]
        pin = [lu(rng, 1, 1000) for _ in range(n)]
        pout = [lu(rng, 1, 1000) for _ in range(n)]
    elif sc == "dag":
        O = [lu(rng, 1, 50000) for _ in range(n)]
        pin = [lu(rng, 1, 10000) for _ in range(n)]
        pout = [lu(rng, 1, 10000) for _ in range(n)]
    else:
        raise SystemExit("bad scale")
    order = gen.smith_order(rng, O, pin, float(p["sigma"]))
    pos = [0] * n
    for k, a in enumerate(order):
        pos[a] = k + 1
    S = gen.rand_mat(rng, n, 0, 100000)
    R = gen.rand_mat(rng, n, 0, 1000)
    A = int(p["A"])
    if A > 0:
        for k in range(n - 1):
            S[order[k]][order[k + 1]] = rng.randint(A * 1000, 100000)
            R[order[k]][order[k + 1]] = rng.randint(0, 300)
    for i in range(n):
        S[i][i] = R[i][i] = 0
    mv = p["m"]
    m = rng.randint(0, n) if mv == "r" else int(float(mv[1:]) * n) if mv[0] == "x" else int(mv)
    edges = [(order[i] + 1, order[j] + 1) for i, j in gen.make_edges(rng, n, m, float(p["local"]))] if m else []
    rng.shuffle(edges)
    iv = [ivmake(rng, n, pos[i], p["iv"]) for i in range(n)]
    c = gen.cost_of(order, L0, O, pin, pout)
    B = max(1, c, min(int(c * float(p["K"])), gen.MAXB))
    out = ["%d %d %d" % (n, L0, B)]
    out += ["%s %d %d %d" % (gen.fmt(qm[i]), O[i], pin[i], pout[i]) for i in range(n)]
    out += [" ".join(gen.fmt(x) for x in S[i]) for i in range(n)]
    out += [" ".join(gen.fmt(x) for x in R[i]) for i in range(n)]
    out += [str(len(edges))] + ["%d %d" % e for e in edges] + ["%d %d" % x for x in iv]
    return "\n".join(out) + "\n", order


if __name__ == "__main__":
    txt, _ = generate(int(sys.argv[1]), int(sys.argv[2]), parse(sys.argv[3:]))
    sys.stdout.buffer.write(txt.encode())
