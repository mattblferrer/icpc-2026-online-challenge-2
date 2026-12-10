#!/usr/bin/env python3
"""Assignment + Karp patching order for an instance (diagnostic, E-53; needs numpy + scipy).

    python tools/ap_patch.py INSTANCE OUT          # then: bin/main OUT < INSTANCE  (fullEval)

Maximum-weight assignment on W = S - lam*R (lam = 0.002*(Q + 0.85*100*(N-1)), a typical
Q+G) with a dummy node closing the path, then cycles merged by the cheapest 2-exchange
(Karp patching). Ignores Cost, precedence and intervals, so the order is often invalid.
"""
import sys

import numpy as np
from scipy.optimize import linear_sum_assignment


def main(inst, out):
    tok = open(inst).read().split()
    it = iter(tok)
    n, L0, B = int(next(it)), int(next(it)), int(next(it))
    Q = 0.0
    for _ in range(n):
        Q += float(next(it)); next(it); next(it); next(it)
    S = np.array([[float(next(it)) for _ in range(n)] for _ in range(n)])
    R = np.array([[float(next(it)) for _ in range(n)] for _ in range(n)])
    lam = 0.002 * (Q + 0.85 * 100 * (n - 1))
    M = np.zeros((n + 1, n + 1))
    M[:n, :n] = S - lam * R
    np.fill_diagonal(M, -1e9)
    r, c = linear_sum_assignment(M, maximize=True)
    succ = dict(zip(r, c))
    seen, cycles = set(), []
    for s in range(n + 1):
        if s in seen:
            continue
        cyc, x = [], s
        while x not in seen:
            seen.add(x); cyc.append(x); x = succ[x]
        cycles.append(cyc)
    while len(cycles) > 1:  # merge into the largest cycle by the best 2-exchange
        cycles.sort(key=len, reverse=True)
        big, best = cycles[0], None
        for ci in range(1, len(cycles)):
            for a in big:
                for b in cycles[ci]:
                    d = M[a, succ[b]] + M[b, succ[a]] - M[a, succ[a]] - M[b, succ[b]]
                    if best is None or d > best[0]:
                        best = (d, ci, a, b)
        _, ci, a, b = best
        succ[a], succ[b] = succ[b], succ[a]
        cycles = [big + cycles[ci]] + [cy for k, cy in enumerate(cycles) if k not in (0, ci)]
    p, x = [], succ[n]
    while x != n:
        p.append(x); x = succ[x]
    open(out, "w").write(" ".join(str(v + 1) for v in p) + "\n")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
