#!/usr/bin/env python3
"""tests/cw: cost-relevant instances where the M11e construction beats the SA (PLAN 12e(a) step 1). Deterministic.

    python tools/make_cw.py [--out tests/cw]

Writes 15 instances from tools/r3/gen_cw.py (6 settings, N = 500 and N = 300) plus params.txt. The seeds were chosen
from a screen (4 seeds per setting) as ones where the construction is printed for both of the first two SA seeds
at 32M LOCAL iterations (E-93). Names: cw-{setting}_n{N}_s{seed}.in. LF newlines; two runs are byte-identical.
Settings (gen_cw.py keys; unlisted keys are the defaults q=zero m=r local=0.5 scale=edge A=0 sigma=0.5):
  n05k11  iv=n05 K=1.1 | lk15 iv=light K=1.5 | n05k15 iv=n05 K=1.5 | n25k15 iv=n25 K=1.5
  lk11    iv=light K=1.1 | n25a60 iv=n25 A=60 (K=2)
"""
import argparse
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "r3"))
import gen_cw  # noqa: E402

SETTINGS = {
    "n05k11": ["iv=n05", "K=1.1"],
    "lk15": ["iv=light", "K=1.5"],
    "n05k15": ["iv=n05", "K=1.5"],
    "n25k15": ["iv=n25", "K=1.5"],
    "lk11": ["iv=light", "K=1.1"],
    "n25a60": ["iv=n25", "A=60"],
}
TESTS = [  # (setting, N, seed)
    ("n05k11", 500, 101), ("n05k11", 500, 102), ("n05k11", 500, 103),
    ("lk15", 500, 101), ("lk15", 500, 102), ("lk15", 500, 103),
    ("n05k15", 500, 101), ("n05k15", 500, 102), ("n05k15", 300, 101),
    ("n25k15", 500, 101), ("n25k15", 500, 102), ("n25k15", 300, 102),
    ("lk11", 500, 102), ("lk11", 300, 101),
    ("n25a60", 500, 102),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(ROOT, "tests", "cw"))
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    lines = []
    for name, n, seed in TESTS:
        p = gen_cw.parse(SETTINGS[name])
        txt, _ = gen_cw.generate(n, seed, p)
        fn = "cw-%s_n%d_s%d.in" % (name, n, seed)
        with open(os.path.join(a.out, fn), "w", newline="\n") as f:
            f.write(txt)
        lines.append("%s  python tools/r3/gen_cw.py %d %d %s" % (fn, n, seed, " ".join(SETTINGS[name])))
    with open(os.path.join(a.out, "params.txt"), "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote %d tests to %s" % (len(TESTS), a.out))


if __name__ == "__main__":
    main()
