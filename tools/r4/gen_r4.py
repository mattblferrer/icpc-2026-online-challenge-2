#!/usr/bin/env python3
"""PLAN 23a: structure probes. Wraps tools/r3/gen_cw.py's generate(); with only gen_cw's keys the bytes are gen_cw's.

    python tools/r4/gen_r4.py N SEED [key=val ...] > out.in

gen_cw keys (q iv m local K scale A sigma) are passed through unchanged. New keys, applied after generation
(constraints, B, L0, O, pin, pout are those of the gen_cw instance, so a setting differs from its base only in
what the key changes):
  fmt    milli (default) | s1: S rounded to integers, R to 2 decimals, Q to 1 decimal (sample 1's format)
  roles  0 (default) | g: each agent gets a role in 0..g-1 uniformly; S_ij = clip(Ms[ri][rj] + N(0, sn), 0, 100),
         R_ij = clip(Mr[ri][rj] + N(0, rn), 0, 1), Ms ~ U(0,100), Mr ~ U(0,1), in thousandths
  sn     role noise on S (default 10)
  rn     role noise on R (default 0.1)
  rolep  0 (default) | 1: pipeline, Ms[r][(r+1) mod g] ~ U(80,100), every other Ms entry ~ U(0,60)
  iv     rand: width w = U(0, N-1) per agent, window [l, l+w] with l uniform among the windows containing pos*(i)
         (any other value goes to gen_cw)
Valid by construction and deterministic in the arguments.
"""
import os
import random
import sys
from decimal import Decimal, ROUND_HALF_UP

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "r3"))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen  # noqa: E402
import gen_cw  # noqa: E402

NEW = dict(fmt="milli", roles="0", sn="10", rn="0.1", rolep="0")


def parse(specs):
    cw, new = [], dict(NEW)
    for s in specs:
        k, _, v = s.partition("=")
        if k in NEW:
            new[k] = v
        elif k == "iv" and v == "rand":
            new["iv"] = "rand"
        else:
            cw.append(s)
    return gen_cw.parse(cw), new


def rnd(x, nd):
    return str(Decimal(x).quantize(Decimal(1).scaleb(-nd), rounding=ROUND_HALF_UP))


def tok(x, nd):
    s = rnd(x, nd)
    if "." in s:
        s = s.rstrip("0").rstrip(".")
    return s


def generate(n, seed, p, new):
    txt, order = gen_cw.generate(n, seed, p)
    if new["fmt"] == "milli" and new["roles"] == "0" and "iv" not in new:
        return txt, order
    L = txt.split("\n")
    head = L[0]
    ag = L[1:1 + n]
    S = L[1 + n:1 + 2 * n]
    R = L[1 + 2 * n:1 + 3 * n]
    rest = L[1 + 3 * n:]  # m, edges, intervals, ""
    rng = random.Random("genr4|%d|%d|%s|%s" % (n, seed, ",".join("%s=%s" % kv for kv in sorted(p.items())),
                                              ",".join("%s=%s" % kv for kv in sorted(new.items()))))
    g = int(new["roles"])
    if g > 0:
        sn, rn = float(new["sn"]), float(new["rn"])
        if new["rolep"] == "1":
            Ms = [[rng.uniform(80, 100) if c == (r + 1) % g else rng.uniform(0, 60) for c in range(g)] for r in range(g)]
        else:
            Ms = [[rng.uniform(0, 100) for _ in range(g)] for _ in range(g)]
        Mr = [[rng.uniform(0, 1) for _ in range(g)] for _ in range(g)]
        role = [rng.randrange(g) for _ in range(n)]
        S, R = [], []
        for i in range(n):
            si, ri = [], []
            for j in range(n):
                if i == j:
                    si.append(0), ri.append(0)
                    continue
                si.append(int(round(min(100.0, max(0.0, Ms[role[i]][role[j]] + rng.gauss(0, sn))) * 1000)))
                ri.append(int(round(min(1.0, max(0.0, Mr[role[i]][role[j]] + rng.gauss(0, rn))) * 1000)))
            S.append(" ".join(gen.fmt(x) for x in si))
            R.append(" ".join(gen.fmt(x) for x in ri))
    if new.get("iv") == "rand":
        m = int(rest[0])
        pos = [0] * n
        for k, a in enumerate(order):
            pos[a] = k + 1
        iv = []
        for i in range(n):
            w = rng.randint(0, n - 1)
            lo, hi = max(1, pos[i] - w), min(pos[i], n - w)
            l = rng.randint(lo, hi)
            iv.append("%d %d" % (l, l + w))
        rest = rest[:1 + m] + iv + [""]
    if new["fmt"] == "s1":
        ag2 = []
        for a in ag:
            t = a.split(" ")
            t[0] = tok(t[0], 1)
            ag2.append(" ".join(t))
        ag = ag2
        S = [" ".join(tok(x, 0) for x in r.split(" ")) for r in S]
        R = [" ".join(tok(x, 2) for x in r.split(" ")) for r in R]
    return "\n".join([head] + ag + S + R + rest), order


if __name__ == "__main__":
    p, new = parse(sys.argv[3:])
    txt, _ = generate(int(sys.argv[1]), int(sys.argv[2]), p, new)
    sys.stdout.buffer.write(txt.encode())
