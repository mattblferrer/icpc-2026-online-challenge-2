#!/usr/bin/env python3
"""PLAN 11b, E-71: relax-then-repair start for interval-only plant instances.
Usage: repair_pins.py INST UNCONSTRAINED_ORDER P_ORDER OUT
Then start the SA from OUT with the diag build (tools/r3/diag11b.patch, env INIT_ORDER=OUT)."""
import sys
# INST UNCONSTRAINED_ORDER P_ORDER OUT: constrained agents (interval != [1,N]) go to their
# positions in P (inside their windows by construction); the free agents fill the other positions
# in the order they have in the unconstrained solution. Valid when there is no precedence.
inst, uo, po, out = sys.argv[1:5]
t = open(inst).read().split(); n = int(t[0])
i0 = 3 + 4 * n + 2 * n * n
m = int(t[i0]); assert m == 0, "precedence present"
iv = [(int(t[i0 + 1 + 2 * a]), int(t[i0 + 2 + 2 * a])) for a in range(n)]
U = [int(x) - 1 for x in open(uo).read().split()]
P = [int(x) - 1 for x in open(po).read().split()]
cons = [iv[a] != (1, n) for a in range(n)]
res = [-1] * n
for k, a in enumerate(P):
    if cons[a]: res[k] = a
free = iter(a for a in U if not cons[a])
for k in range(n):
    if res[k] < 0: res[k] = next(free)
open(out, "w").write(" ".join(str(a + 1) for a in res) + "\n")
print(sum(cons), "constrained agents placed")
