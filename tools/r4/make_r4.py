#!/usr/bin/env python3
"""tests/r4: PLAN 23a structure probes, 54 tests (N = 500, seeds 1 to 3). Deterministic.

    python tools/r4/make_r4.py [--out tests/r4]

Names r4-{setting}_n500_s{seed}.in plus params.txt. Bases: n05k15 (iv=n05 K=1.5), lk15 (iv=light K=1.5), edge
(gen_cw defaults). Groups: base; a = fmt=s1 on each base; b = roles=6 and roles=6 rolep=1 on each base;
c = scale=mixed / scale=cost with iv=n05 and iv=light, K=1.5; d = iv=rand with K=1.5 and K=2.
"""
import argparse
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_r4  # noqa: E402

BASE = {"n05k15": ["iv=n05", "K=1.5"], "lk15": ["iv=light", "K=1.5"], "edge": []}
SETTINGS = {}  # name -> (group, base or None, keys)
for b, k in BASE.items():
    SETTINGS[b] = ("base", None, k)
    SETTINGS[b + "-s1"] = ("a", b, k + ["fmt=s1"])
    SETTINGS[b + "-r6"] = ("b", b, k + ["roles=6"])
    SETTINGS[b + "-r6p"] = ("b", b, k + ["roles=6", "rolep=1"])
for sc in ("mixed", "cost"):
    for iv, b in (("n05", "n05k15"), ("light", "lk15")):
        SETTINGS["%s-%s" % (sc, iv)] = ("c", b, ["scale=" + sc, "iv=" + iv, "K=1.5"])
for K in ("1.5", "2"):
    SETTINGS["rand-k" + K.replace(".", "")] = ("d", "edge", ["iv=rand", "K=" + K])
SEEDS = (1, 2, 3)
N = 500


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(ROOT, "tests", "r4"))
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    lines = []
    for name, (grp, base, keys) in SETTINGS.items():
        for s in SEEDS:
            p, new = gen_r4.parse(keys)
            txt, _ = gen_r4.generate(N, s, p, new)
            fn = "r4-%s_n%d_s%d.in" % (name, N, s)
            with open(os.path.join(a.out, fn), "w", newline="\n") as f:
                f.write(txt)
            lines.append("%s  group=%s base=%s  python tools/r4/gen_r4.py %d %d %s" % (fn, grp, base, N, s, " ".join(keys)))
    with open(os.path.join(a.out, "params.txt"), "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote %d tests to %s" % (len(lines), a.out))


if __name__ == "__main__":
    main()
