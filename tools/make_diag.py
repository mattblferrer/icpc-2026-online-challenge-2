#!/usr/bin/env python3
"""Diagnostic instances for the cost-flat, unconstrained regime (E-53..E-55). Deterministic.

    python tools/make_diag.py        # writes tests/diag/*.in

atsp_*: O = 0 (Cost is the same for every order), no precedence, every interval [1, N],
B = 2 * Cost, S uniform 0..smax, R uniform 0..rmax (thousandths): a pure asymmetric-TSP-path
instance on S - lam*R. random_*_noiv / _noprec: tests/large random instances with the intervals
widened to [1, N] / the precedence edges removed (needs tests/large, see make_tests.py --set large).
"""
import os
import random


def atsp(path, n, seed, rmax_milli, smax_milli=100000):
    rng = random.Random(seed)
    L0 = rng.randint(1, 200000)
    pin = [rng.randint(1, 500) for _ in range(n)]
    cost = sum(p * L0 for p in pin)  # O = 0 -> Cost = L0 * sum(pin) for every order
    out = ["%d %d %d" % (n, L0, 2 * cost)]
    for i in range(n):
        out.append("%d.%03d 0 %d %d" % (rng.randint(0, 100), 0, pin[i], rng.randint(1, 500)))
    fmt = lambda m: "%d.%03d" % (m // 1000, m % 1000)
    for i in range(n):
        out.append(" ".join("0" if i == j else fmt(rng.randint(0, smax_milli)) for j in range(n)))
    for i in range(n):
        out.append(" ".join("0" if i == j else fmt(rng.randint(0, rmax_milli)) for j in range(n)))
    out.append("0")
    out += ["1 %d" % n] * n
    open(path, "w", newline="\n").write("\n".join(out) + "\n")


def relax(src, dst, drop_iv, drop_prec):
    lines = open(src).read().split("\n")
    n = int(lines[0].split()[0])
    head = lines[:1 + 3 * n]
    m = int(lines[1 + 3 * n])
    prec = lines[2 + 3 * n: 2 + 3 * n + m]
    iv = lines[2 + 3 * n + m: 2 + 3 * n + m + n]
    if drop_prec:
        prec = []
    if drop_iv:
        iv = ["1 %d" % n] * n
    open(dst, "w", newline="\n").write("\n".join(head + [str(len(prec))] + prec + iv) + "\n")


def main():
    os.makedirs("tests/diag", exist_ok=True)
    atsp("tests/diag/atsp_n500_r1000_s1.in", 500, 1, 1000)
    atsp("tests/diag/atsp_n500_r0_s2.in", 500, 2, 0)
    atsp("tests/diag/atsp_n200_r1000_s3.in", 200, 3, 1000)
    for s in ["random_n500_s9000", "random_n500_s9001"]:
        src = "tests/large/%s.in" % s
        if os.path.exists(src):
            relax(src, "tests/diag/%s_noiv.in" % s, True, False)
            relax(src, "tests/diag/%s_noprec.in" % s, False, True)
    print("wrote", len(os.listdir("tests/diag")), "files in tests/diag")


if __name__ == "__main__":
    main()
