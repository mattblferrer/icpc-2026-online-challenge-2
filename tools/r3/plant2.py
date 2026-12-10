#!/usr/bin/env python3
"""plant.py plus two scaled modes (PLAN 11b, E-69): ivP = P% of agents narrow (as iv05/iv25, M = 0),
prP = M = P*N/100 local precedence edges with full intervals. Same RNG stream as plant.py, so
iv5 reproduces iv05 and iv25 reproduces iv25. Original docstring:
Research round 3: plant a near-optimal order under constraints.
usage: plant.py BASE.in P.order MODE COSTMODE SEED > out.in
(The RNG is seeded with the BASE file's name, so E-63..E-65 used bases named base1.in / base2.in,
made by `gen_sym.py asymflat 500 SEED`; P from `tools/ap_patch.py`, or `boost.py` for a boosted pi*.)
BASE: an unconstrained instance; P: an order (1-based), e.g. the assignment+patching order.
MODE: none | light (M=N/2, 90% full intervals, rest narrow) | medium (M=N, intervals +-N/6)
      | mixed (M=2N, 40% full / 30% +-N/4 / 15% +-3 / 15% exact) | dense (M=5000, local .3, full)
      | ivonly (light intervals, M=0) | preconly (M=N/2, full intervals)
      | iv05 / iv25 (5% / 25% of agents narrow (gen.py "narrow": width 0-6, 25% exact), M=0)
COSTMODE: flat (keep base O, B unchanged) | cost (O random 0..3000, B = Cost(P) * 1.02)
All constraints are satisfied by P, so P is valid in the output instance.
"""
import os, random, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen

base, pfile, mode, cmode, seed = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], int(sys.argv[5])
rng = random.Random("plant|%s|%s|%s|%d" % (os.path.basename(base), mode, cmode, seed))
tok = open(base).read().split()
it = iter(tok)
n, L0, B = int(next(it)), int(next(it)), int(next(it))
agents = [[next(it) for _ in range(4)] for _ in range(n)]
Srows = [[next(it) for _ in range(n)] for _ in range(n)]
Rrows = [[next(it) for _ in range(n)] for _ in range(n)]
P = [int(x) - 1 for x in open(pfile).read().split()]
assert sorted(P) == list(range(n))
pos = [0] * n
for k, a in enumerate(P):
    pos[a] = k + 1
if cmode == "cost":
    for a in agents:
        a[1] = str(rng.randint(0, 3000))
O = [int(a[1]) for a in agents]; pin = [int(a[2]) for a in agents]; pout = [int(a[3]) for a in agents]
if cmode == "cost":
    B = gen.cost_of(P, L0, O, pin, pout) * 102 // 100
assert gen.cost_of(P, L0, O, pin, pout) <= B
import re as _re
_m = _re.fullmatch(r"iv(\d+)", mode); _q = _re.fullmatch(r"pr(\d+)", mode)
SHARE = int(_m.group(1)) / 100 if _m else None
if _m: mode = "ivX"
if _q: PRM = int(_q.group(1)) * n // 100; mode = "prX"
spec = {"ivX": (0, 0.5, "ivX"), "prX": (PRM if _q else 0, 0.5, "full"), "none": (0, 0.5, "full"), "light": (n // 2, 0.5, "light"), "medium": (n, 0.5, "medium"),
        "mixed": (2 * n, 0.5, "mixed"), "dense": (5000, 0.3, "full"), "ivonly": (0, 0.5, "light"), "preconly": (n // 2, 0.5, "full"), "iv25": (0, 0.5, "iv25"), "iv05": (0, 0.5, "iv05")}[mode]
edges = [(P[i] + 1, P[j] + 1) for i, j in gen.make_edges(rng, n, spec[0], spec[1])] if spec[0] else []
rng.shuffle(edges)
def mk(p, m):
    if m in ("iv25", "iv05", "ivX"):
        if rng.random() < (SHARE if m == "ivX" else 0.25 if m == "iv25" else 0.05):
            return gen.make_interval(rng, n, p, "narrow")
        return 1, n
    return gen.make_interval(rng, n, p, m)
iv = [mk(pos[a], spec[2]) for a in range(n)]
out = ["%d %d %d" % (n, L0, B)] + [" ".join(a) for a in agents]
out += [" ".join(r) for r in Srows] + [" ".join(r) for r in Rrows]
out.append(str(len(edges))); out += ["%d %d" % e for e in edges]; out += ["%d %d" % lr for lr in iv]
sys.stdout.write("\n".join(out) + "\n")
