#!/usr/bin/env python3
"""Instance generator for CF 2291A (valid by construction, IM-8).

    python tools/gen.py --family F --n N --seed S > file.in

Families: random cost gain risk heavy mixed edge conflict (BENCH_FAMILIES, the tune/holdout
families), plus free and light (IM-39): cost-flat, (almost) unconstrained instances in the
F-23 regime. free: seed % 3 = 0 all O = 0, no precedence, all intervals [1, N]; 1 small O,
few non-local edges, 95% full intervals; 2 O as random with B = 50 Cost(pi*), no precedence,
full intervals. light: small O, 25-50% of N local edges, 90% full intervals, rest narrow.
Deterministic in (family, n, seed). Stdlib only.
Reals are built as integer thousandths and printed with <= 3 decimals.
"""
import argparse
import math
import random
import sys

BENCH_FAMILIES = ["random", "cost", "gain", "risk", "heavy", "mixed", "edge", "conflict"]
FAMILIES = BENCH_FAMILIES + ["free", "light"]
MAXB = 10**15
LAST_ORDER = []


def fmt(x):
    """integer thousandths -> '12.5' style token (no trailing zeros, no leading '.')."""
    ip, fp = divmod(x, 1000)
    if fp == 0:
        return str(ip)
    return ("%d.%03d" % (ip, fp)).rstrip("0")


def rand_mat(rng, n, lo, hi):
    f = rng.random
    span = hi - lo + 1
    return [[lo + int(f() * span) for _ in range(n)] for _ in range(n)]


def loguni(rng, lo, hi):
    return int(round(math.exp(rng.uniform(math.log(lo), math.log(hi)))))


def make_edges(rng, n, m_target, local=0.5):
    """Edges between pi* positions (0-based) i<j. Returns list of (i, j) position pairs."""
    cap = min(m_target, n * (n - 1) // 2, 5000)
    es = set()
    tries = 0
    while len(es) < cap and tries < 30 * cap + 100:
        tries += 1
        i = rng.randrange(n - 1) if n > 1 else 0
        if rng.random() < local:
            j = i + 1 + min(int(rng.expovariate(1 / 8.0)), n - i - 2)
        else:
            j = rng.randrange(i + 1, n)
        if j <= i or j >= n:
            continue
        es.add((i, j))
    if len(es) < cap:  # dense small case: fill deterministically
        allp = [(i, j) for i in range(n) for j in range(i + 1, n) if (i, j) not in es]
        rng.shuffle(allp)
        es.update(allp[: cap - len(es)])
    return sorted(es)


def make_interval(rng, n, p, mode):
    """p is the 1-based position in pi*. Returns (l, r) with l <= p <= r."""
    if mode == "wide":
        if rng.random() < 0.5:
            return 1, n
        return max(1, p - rng.randint(0, n)), min(n, p + rng.randint(0, n))
    if mode == "narrow":  # widths 0-3, 25% exact
        if rng.random() < 0.25:
            return p, p
        a, b = rng.randint(0, 3), rng.randint(0, 3)
        return max(1, p - a), min(n, p + b)
    if mode == "mixed":
        u = rng.random()
        if u < 0.4:
            return 1, n
        if u < 0.7:
            w = max(1, n // 4)
            return max(1, p - rng.randint(0, w)), min(n, p + rng.randint(0, w))
        if u < 0.85:
            return max(1, p - rng.randint(0, 3)), min(n, p + rng.randint(0, 3))
        return p, p
    if mode == "full":
        return 1, n
    if mode == "free":  # 95% [1, N], else a wide random span
        if rng.random() < 0.95:
            return 1, n
        return make_interval(rng, n, p, "wide")
    if mode == "light":  # 90% [1, N], else narrow
        if rng.random() < 0.9:
            return 1, n
        return make_interval(rng, n, p, "narrow")
    if mode == "medium":
        w = max(2, n // 6)
        return max(1, p - rng.randint(0, w)), min(n, p + rng.randint(0, w))
    raise ValueError(mode)


def smith_order(rng, O, pin, sigma):
    n = len(O)
    key = [(O[i] / pin[i]) * math.exp(rng.gauss(0, sigma)) + (0.0 if O[i] else -1e-9 * pin[i]) for i in range(n)]
    return sorted(range(n), key=lambda i: key[i])


def cost_of(order, L0, O, pin, pout):
    ctx, c = L0, 0
    for a in order:
        c += pin[a] * ctx + pout[a] * O[a]
        ctx += O[a]
    return c


def generate(family, n, seed):
    rng = random.Random("%s|%d|%d" % (family, n, seed))
    slack_milli = 1000  # B = Cost(pi*) * (1 + slack)
    Q = O = pin = pout = None
    edge_case = None
    if family == "edge":
        edge_case = seed % 5
        if edge_case == 0:
            n = 1
        elif edge_case == 4:
            n = 2
    n = max(1, n)

    # ---- agent parameters -------------------------------------------------
    qm = [rng.randint(0, 100000) for _ in range(n)]  # Q in thousandths
    L0 = loguni(rng, 1, 200000)
    mode, m_target, local = "wide", n, 0.5
    if family == "random":
        O = [rng.randint(0, 3000) for _ in range(n)]
        pin = [rng.randint(1, 200) for _ in range(n)]
        pout = [rng.randint(1, 200) for _ in range(n)]
        order = list(range(n)); rng.shuffle(order)
        m_target = rng.randint(0, n)
        slack_milli = 1000
    elif family == "cost":
        O = [0 if rng.random() < 0.03 else loguni(rng, 1, 50000) for _ in range(n)]
        pin = [loguni(rng, 1, 10000) for _ in range(n)]
        pout = [loguni(rng, 1, 10000) for _ in range(n)]
        L0 = loguni(rng, 1, 5000)
        order = smith_order(rng, O, pin, 0.3)
        m_target = rng.randint(n // 2, 2 * n)
        mode = "wide" if rng.random() < 0.5 else "medium"
        slack_milli = rng.choice([0, 1, 10, 100])
    elif family == "gain":
        O = [rng.randint(0, 2000) for _ in range(n)]
        pin = [rng.randint(1, 100) for _ in range(n)]
        pout = [rng.randint(1, 100) for _ in range(n)]
        order = list(range(n)); rng.shuffle(order)
        m_target = rng.randint(n // 2, 2 * n)
        mode = "medium"
        slack_milli = 1000
    elif family == "risk":
        O = [rng.randint(0, 2000) for _ in range(n)]
        pin = [rng.randint(1, 100) for _ in range(n)]
        pout = [rng.randint(1, 100) for _ in range(n)]
        order = list(range(n)); rng.shuffle(order)
        m_target = rng.randint(n // 2, 2 * n)
        mode = "medium"
        slack_milli = 1000
    elif family == "heavy":
        O = [rng.randint(0, 5000) for _ in range(n)]
        pin = [loguni(rng, 1, 1000) for _ in range(n)]
        pout = [loguni(rng, 1, 1000) for _ in range(n)]
        order = smith_order(rng, O, pin, 1.0)
        m_target = 5000
        local = 0.3
        mode = "narrow"
        slack_milli = rng.choice([50, 100, 300])
    elif family == "mixed":
        O = [loguni(rng, 1, 20000) if rng.random() > 0.05 else 0 for _ in range(n)]
        pin = [loguni(rng, 1, 3000) for _ in range(n)]
        pout = [loguni(rng, 1, 3000) for _ in range(n)]
        L0 = loguni(rng, 1, 20000)
        order = smith_order(rng, O, pin, 0.8)
        m_target = rng.randint(2 * n, 4 * n)
        mode = "mixed"
        slack_milli = rng.choice([10, 30, 100])
    elif family == "conflict":  # budget binds: B near min cost, high-S path in a costly order
        O = [loguni(rng, 1, 20000) for _ in range(n)]
        pin = [loguni(rng, 1, 3000) for _ in range(n)]
        pout = [loguni(rng, 1, 3000) for _ in range(n)]
        L0 = loguni(rng, 1, 20000)
        order = smith_order(rng, O, pin, 0.1)
        m_target = rng.randint(0, n)
        mode = "wide"
        slack_milli = rng.choice([0, 2, 10])
    elif family == "free":
        free_case = seed % 3
        pin = [rng.randint(1, 200) for _ in range(n)]
        pout = [rng.randint(1, 200) for _ in range(n)]
        order = list(range(n)); rng.shuffle(order)
        m_target, mode, slack_milli = 0, "full", 1000
        if free_case == 0:
            O = [0] * n
        elif free_case == 1:
            O = [rng.randint(0, 20) for _ in range(n)]
            L0 = loguni(rng, 20000, 200000)
            m_target = rng.randint(0, n // 20)
            local = 0.0
            mode = "free"
        else:
            O = [rng.randint(0, 3000) for _ in range(n)]
            slack_milli = 49000
    elif family == "light":
        O = [rng.randint(0, 20) for _ in range(n)]
        pin = [rng.randint(1, 200) for _ in range(n)]
        pout = [rng.randint(1, 200) for _ in range(n)]
        L0 = loguni(rng, 20000, 200000)
        order = list(range(n)); rng.shuffle(order)
        m_target = rng.randint(n // 4, n // 2)
        local = 0.5
        mode = "light"
    elif family == "edge":
        O = [rng.randint(0, 3000) for _ in range(n)]
        pin = [rng.randint(1, 500) for _ in range(n)]
        pout = [rng.randint(1, 500) for _ in range(n)]
        order = smith_order(rng, O, pin, 0.5)
        m_target = rng.randint(0, n)
        mode = "mixed"
        slack_milli = 1000
        if edge_case == 1:    # Q all 0
            qm = [0] * n
        elif edge_case == 2:  # all O = 0
            O = [0] * n
        elif edge_case == 3:  # Cost(pi*) == B exactly
            slack_milli = 0
    else:
        raise ValueError(family)

    pos = [0] * n  # 1-based position of each agent in pi*
    for k, a in enumerate(order):
        pos[a] = k + 1

    # ---- S and R (thousandths) ---------------------------------------------
    if n == 1:
        S, R = [[0]], [[0]]
    else:
        S, R = build_matrices(rng, family, n, order)
        for i in range(n):
            S[i][i] = 0
            R[i][i] = 0

    # ---- constraints ------------------------------------------------------
    edges = []
    if n > 1:
        edges = [(order[i] + 1, order[j] + 1) for i, j in make_edges(rng, n, m_target, local)]
        rng.shuffle(edges)
    iv = [make_interval(rng, n, pos[i], mode) for i in range(n)]

    global LAST_ORDER
    LAST_ORDER = order  # planted order pi* (0-based), for --answer
    c = cost_of(order, L0, O, pin, pout)
    B = c * (1000 + slack_milli) // 1000
    B = max(1, c, min(B, MAXB))
    assert c <= B <= MAXB

    out = ["%d %d %d" % (n, L0, B)]
    for i in range(n):
        out.append("%s %d %d %d" % (fmt(qm[i]), O[i], pin[i], pout[i]))
    for i in range(n):
        out.append(" ".join(fmt(x) for x in S[i]))
    for i in range(n):
        out.append(" ".join(fmt(x) for x in R[i]))
    out.append(str(len(edges)))
    for u, v in edges:
        out.append("%d %d" % (u, v))
    for l, r in iv:
        out.append("%d %d" % (l, r))
    return "\n".join(out) + "\n"


def build_matrices(rng, family, n, order):
    path = [(order[k], order[k + 1]) for k in range(n - 1)]
    if family == "conflict":
        # hidden high-S, low-R path along a random permutation, unrelated to the cheap order
        rho = list(range(n))
        rng.shuffle(rho)
        S = rand_mat(rng, n, 0, 50000)
        R = rand_mat(rng, n, 0, 500)
        for k in range(n - 1):
            S[rho[k]][rho[k + 1]] = rng.randint(85000, 100000)
            R[rho[k]][rho[k + 1]] = rng.randint(0, 100)
        return S, R
    if family in ("random", "cost", "edge", "heavy", "free", "light"):
        S = rand_mat(rng, n, 0, 100000)
        R = rand_mat(rng, n, 0, 1000)
        if family in ("cost", "heavy"):  # keep risk mild so cost/constraints dominate
            R = rand_mat(rng, n, 0, 150)
    elif family == "gain":
        # hidden high-S path; the rest low/noisy with a few decoys
        S = rand_mat(rng, n, 0, 40000)
        for i in range(n):
            row = S[i]
            for _ in range(max(1, n // 25)):
                row[rng.randrange(n)] = rng.randint(50000, 75000)
        for a, b in path:
            S[a][b] = rng.randint(80000, 100000)
        R = rand_mat(rng, n, 0, 100)
    elif family == "risk":
        S = rand_mat(rng, n, 0, 100000)
        g = rng.gauss
        R = [[min(1000, max(0, int(s * 0.009 + g(0, 90)))) for s in row] for row in S]
    elif family == "mixed":
        S = rand_mat(rng, n, 0, 60000)
        for a, b in path:
            S[a][b] = rng.randint(60000, 95000)
        for i in range(n):  # extra high-S decoys that are risky
            for _ in range(max(1, n // 20)):
                S[i][rng.randrange(n)] = rng.randint(70000, 100000)
        g = rng.gauss
        R = [[min(1000, max(0, int(s * 0.007 + g(0, 120)))) for s in row] for row in S]
        for a, b in path:  # hidden path is moderately safe
            R[a][b] = rng.randint(0, 250)
    else:
        raise ValueError(family)
    return S, R


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--family", required=True, choices=FAMILIES)
    ap.add_argument("--n", type=int, default=300)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--answer", metavar="FILE", help="also write the planted order pi* (1-based) to FILE")
    a = ap.parse_args()
    sys.stdout.write(generate(a.family, a.n, a.seed))
    if a.answer:
        with open(a.answer, "w") as f:
            f.write(" ".join(str(x + 1) for x in LAST_ORDER) + "\n")


if __name__ == "__main__":
    main()
