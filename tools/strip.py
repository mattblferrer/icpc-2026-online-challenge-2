#!/usr/bin/env python3
"""Produce the Codeforces submission file from main.cpp (F-32: sources over 65,535 chars are rejected).

    python tools/strip.py [SRC] [-o OUT]          # defaults: SRC = main.cpp, OUT = submit.cpp
    python tools/strip.py -D FIXED_ITERS=2000000 -o X.cpp   # fold with other settings, e.g. to compare outputs
    python tools/strip.py --keep-settings -o X.cpp          # skip step 3: X.cpp takes the same -D flags as main.cpp

Steps, one output line per remaining input line (so compiler line numbers stay roughly useful):
  1. Remove `//` and `/* */` comments outside string and char literals (handles '"', escaped
     quotes, `//` inside strings, digit separators such as 1'000, a trailing `\\` continuing a
     // comment). A /* */ comment between tokens becomes one space.
  2. Resolve the LOCAL conditionals, nesting-aware: `#ifdef LOCAL`, `#ifndef LOCAL`,
     `#if defined(LOCAL)` / `#if !defined(LOCAL)` are dropped and the branch that is live when LOCAL is
     undefined is kept (the `#else` lines, or nothing).
  3. Fold the settings (IM-64): `#ifndef X` / `#define X number` / `#endif` disappears and the number
     replaces X everywhere; conditionals that depend only on settings, or on macros main.cpp never
     defines (FIXED_ITERS, EXACTMATH), are resolved. A setting that is #undef'd or defined elsewhere
     too (PRICE) and the conditionals on it stay. The output therefore takes no -D flags any more.
  4. Strip leading/trailing whitespace of each line and drop empty lines. Lines ending in `\\`
     keep their newline. Preprocessor directives stay on their own lines.
  5. Remove the spaces inside a line that separate no tokens (next to punctuation; IM-60). Directives
     and literals stay as they are. The compiled code is identical (compare the g++ -S outputs).
Output is UTF-8 with LF newlines. Non-ASCII characters left after stripping are reported.
Prints input/output characters and bytes. Exit 1 if the output has >= 64,000 characters or still
contains the identifier LOCAL; exit 2 on an unsupported construct (#elif on a LOCAL test, unbalanced #endif).
Limitations: raw string literals are not handled (main.cpp has none). Deterministic.
"""
import argparse
import os
import re
import sys

LIMIT = 64000


def strip_comments(lines):
    """Return lines with comments removed (line count preserved)."""
    out = []
    in_block = False
    in_line_cmt = False  # // comment continued by a trailing backslash
    for raw in lines:
        s = raw
        res = []
        i, n = 0, len(s)
        if in_line_cmt:
            in_line_cmt = s.rstrip().endswith("\\")
            out.append("")
            continue
        while i < n:
            c = s[i]
            if in_block:
                j = s.find("*/", i)
                if j < 0:
                    i = n
                else:
                    in_block = False
                    i = j + 2
                    res.append(" ")
                continue
            if c == '"' or c == "'":
                if c == "'" and i > 0 and s[i - 1].isalnum():
                    # digit separator (1'000) if the preceding pp-number starts with a digit
                    k = i - 1
                    while k >= 0 and (s[k].isalnum() or s[k] in "_'."):
                        k -= 1
                    if s[k + 1].isdigit():
                        res.append(c)
                        i += 1
                        continue
                j = i + 1
                while j < n and s[j] != c:
                    j += 2 if s[j] == "\\" else 1
                res.append(s[i:j + 1])
                i = j + 1
                continue
            if c == "/" and i + 1 < n and s[i + 1] == "/":
                in_line_cmt = s.rstrip().endswith("\\")
                break
            if c == "/" and i + 1 < n and s[i + 1] == "*":
                in_block = True
                i += 2
                continue
            res.append(c)
            i += 1
        out.append("".join(res))
    return out


DIRECTIVE = re.compile(r"^\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)$")


def local_test(kind, rest):
    """Return +1 if the condition is true iff LOCAL is defined, -1 if iff undefined, 0 if unrelated."""
    rest = rest.strip()
    if kind == "ifdef" and rest == "LOCAL":
        return 1
    if kind == "ifndef" and rest == "LOCAL":
        return -1
    if kind in ("if", "elif"):
        if re.fullmatch(r"defined\s*\(\s*LOCAL\s*\)|defined\s+LOCAL", rest):
            return 1
        if re.fullmatch(r"!\s*defined\s*\(\s*LOCAL\s*\)|!\s*defined\s+LOCAL", rest):
            return -1
    if re.search(r"\bLOCAL\b", rest):
        sys.exit("strip.py: unsupported LOCAL condition: #%s %s" % (kind, rest))
    return 0


def resolve_local(lines):
    out = []
    # stack entries: None for ordinary conditionals, else [sign, in_else]
    stack = []

    def live():
        for e in stack:
            if e is not None and (e[0] == 1) != e[1]:
                # sign +1 (ifdef LOCAL): keep only the else branch; sign -1 (ifndef): keep the if branch
                return False
        return True

    for ln in lines:
        m = DIRECTIVE.match(ln)
        if not m:
            if live():
                out.append(ln)
            continue
        kind, rest = m.group(1), m.group(2)
        if kind in ("ifdef", "ifndef", "if"):
            t = local_test(kind, rest)
            stack.append([t, False] if t else None)
            if not t and live():
                out.append(ln)
        elif kind == "elif":
            if not stack:
                sys.exit("strip.py: #elif without #if")
            if stack[-1] is not None or local_test(kind, rest):
                sys.exit("strip.py: #elif on a LOCAL conditional is unsupported")
            if live():
                out.append(ln)
        elif kind == "else":
            if not stack:
                sys.exit("strip.py: #else without #if")
            if stack[-1] is not None:
                stack[-1][1] = True
            elif live():
                out.append(ln)
        else:  # endif
            if not stack:
                sys.exit("strip.py: #endif without #if")
            e = stack.pop()
            if e is None and live():
                out.append(ln)
    if stack:
        sys.exit("strip.py: unterminated conditional")
    return out


GUARD = re.compile(r"\s*#\s*define\s+(\w+)\s+(-?(?:0[xX][0-9a-fA-F]+|\d+\.?\d*(?:[eE][+-]?\d+)?)[uUlLfF]*)\s*$")
PIECE = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])\'|[A-Za-z_]\w*|\d[\w.\']*')


def fold(lines, values):
    """Put the settings' numbers in place of their names and resolve the conditionals on them. values: given by -D."""
    values = dict(values)
    defs = {}  # name -> number of #define / #undef lines
    for ln in lines:
        m = re.match(r"\s*#\s*(?:define|undef)\s+(\w+)", ln)
        if m:
            defs[m.group(1)] = defs.get(m.group(1), 0) + 1
    fixed = set()  # settings to fold
    for a, b, c in zip(lines, lines[1:], lines[2:]):
        m = GUARD.match(b)
        if m and re.match(r"\s*#\s*ifndef\s+%s\s*$" % m.group(1), a) and re.match(r"\s*#\s*endif", c) and defs[m.group(1)] == 1:
            fixed.add(m.group(1))

    def known(x):  # foldable, or never defined in the file; __x86_64__ and the like belong to the compiler
        return x in values or x in fixed or (x not in defs and not x.startswith("_"))

    def truth(kind, cond):
        if kind != "if":
            return (cond in values) == (kind == "ifdef")
        e = re.sub(r"defined\s*(?:\(\s*(\w+)\s*\)|(\w+))", lambda m: str(int((m.group(1) or m.group(2)) in values)), cond)
        e = re.sub(r"[A-Za-z_]\w*", lambda m: values.get(m.group(0), "0"), e)
        if not re.fullmatch(r"[\d\s()!&|<>=+*/.-]+", e):
            sys.exit("strip.py: cannot evaluate #if %s" % cond)
        return bool(eval(re.sub(r"!(?!=)", " not ", e.replace("&&", " and ").replace("||", " or "))))

    def put(m):
        v = values.get(m.group(0)) if m.group(0) in values else None
        return m.group(0) if v is None else "(%s)" % v if v.startswith("-") else v

    out, stack, i = [], [], 0  # stack: [live, keep the directives]
    while i < len(lines):
        ln = lines[i]
        m = DIRECTIVE.match(ln)
        if m:
            kind, cond = m.group(1), m.group(2).strip()
            if kind == "ifndef" and cond in fixed:
                if all(e[0] for e in stack):
                    values.setdefault(cond, GUARD.match(lines[i + 1]).group(2))
                i += 3
                continue
            if kind in ("if", "ifdef", "ifndef"):
                names = [x for x in re.findall(r"[A-Za-z_]\w*", cond) if x != "defined"]
                keep = not all(known(x) for x in names)
                if keep and any(x in fixed for x in names):
                    sys.exit("strip.py: #%s %s mixes settings with macros it cannot fold" % (kind, cond))
                live = all(e[0] for e in stack)
                if keep and live:
                    out.append(ln)
                stack.append([True if keep or not live else truth(kind, cond), keep])
            elif kind == "elif":
                sys.exit("strip.py: #elif is unsupported")
            else:
                live = all(e[0] for e in stack[:-1])
                if stack[-1][1]:
                    if live:
                        out.append(ln)
                elif kind == "else":
                    stack[-1][0] = not stack[-1][0]
                if kind == "endif":
                    stack.pop()
        elif all(e[0] for e in stack):
            if ln.lstrip().startswith("#"):
                if any(x in fixed for x in re.findall(r"[A-Za-z_]\w*", ln)):
                    sys.exit("strip.py: a directive uses a folded setting: %s" % ln.strip())
                out.append(ln)
            else:
                out.append(PIECE.sub(put, ln))
        i += 1
    if stack:
        sys.exit("strip.py: unterminated conditional")
    return out, len(fixed)


def strip_ws(lines):
    out = []
    for ln in lines:
        t = ln.strip()
        if t:
            out.append(t)
    return out


OPS = set("+-*/%&|^<>=!:.~?#")


def squeeze(lines):
    """Remove spaces that separate no tokens. Kept: between two word characters, before a literal after a
    word, around '.' next to a word, and between two operator characters."""
    out = []
    directive = False  # a directive, or its continuation lines
    for ln in lines:
        directive = directive or ln.startswith("#")
        if directive:
            directive = ln.endswith("\\")
            out.append(ln)
            continue
        res, i, n = [], 0, len(ln)
        word = lambda c: c.isalnum() or c == "_"
        while i < n:
            c = ln[i]
            if c == '"' or (c == "'" and not re.search(r"(?<![\w.])\d[\w.']*$", ln[:i])):
                j = i + 1
                while j < n and ln[j] != c:
                    j += 2 if ln[j] == "\\" else 1
                res.append(ln[i:j + 1])
                i = j + 1
                continue
            if c in " \t":
                j = i
                while j < n and ln[j] in " \t":
                    j += 1
                p, q = ln[i - 1], ln[j] if j < n else ""
                if (word(p) and (word(q) or q in "\"'.")) or (p == "." and word(q)) or (p in OPS and q in OPS):
                    res.append(" ")
                i = j
                continue
            res.append(c)
            i += 1
        out.append("".join(res))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src", nargs="?", default="main.cpp")
    ap.add_argument("-o", "--out", default="submit.cpp")
    ap.add_argument("-D", dest="defs", action="append", default=[], metavar="NAME[=VALUE]", help="a setting other than main.cpp's default")
    ap.add_argument("--keep-settings", action="store_true", help="leave the settings and their conditionals in")
    a = ap.parse_args()
    with open(a.src, "rb") as f:
        raw = f.read()
    text = raw.decode("utf-8")
    lines = text.replace("\r\n", "\n").replace("\r", "\n").split("\n")
    res = resolve_local(strip_comments(lines))
    if not a.keep_settings:
        res, nf = fold(strip_ws(res), dict((d.split("=", 1) + ["1"])[:2] for d in a.defs))
        print("settings folded: %d" % nf)
    res = squeeze(strip_ws(res))
    out = "\n".join(res) + "\n"
    od = os.path.dirname(os.path.abspath(a.out))
    os.makedirs(od, exist_ok=True)
    with open(a.out, "wb") as f:
        f.write(out.encode("utf-8"))
    nonascii = sorted(set(ch for ch in out if ord(ch) > 127))
    print("input : %d chars, %d bytes (%s)" % (len(text), len(raw), a.src))
    print("output: %d chars, %d bytes (%s), %d lines" % (len(out), len(out.encode("utf-8")), a.out, len(res)))
    rc = 0
    if nonascii:
        print("non-ASCII characters left: %s" % " ".join("U+%04X" % ord(c) for c in nonascii))
    if len(out) >= LIMIT:
        print("FAIL: output has >= %d characters" % LIMIT)
        rc = 1
    if re.search(r"\bLOCAL\b", out):
        print("FAIL: output still contains the identifier LOCAL")
        rc = 1
    return rc


if __name__ == "__main__":
    sys.exit(main())
