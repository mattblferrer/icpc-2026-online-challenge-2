#!/usr/bin/env python3
"""Token and cost report for this project's Claude Code sessions.

Reads the Claude Code transcripts (~/.claude/projects/<project>/*.jsonl, including
subagent transcripts) and totals token usage and estimated cost per model.

Usage:
  python scripts/cost.py                      # current session (latest transcript), incl. subagents
  python scripts/cost.py mark <name>          # record "now" as the start of a task/milestone
  python scripts/cost.py since <name>         # usage since that mark (all sessions in this project)
  python scripts/cost.py since <name> --row "Milestone 1"   # also print a COST.md row
  python scripts/cost.py marks                # list saved marks
  python scripts/cost.py --all                # everything in this project's transcripts

Prices: Anthropic first-party list prices (USD per 1M tokens), from the claude-api
reference cached 2026-11-03. Cache writes: 5-minute = 1.25x input, 1-hour = 2x input.
Web search: $0.01 per search. Update PRICES if prices change.

Coverage (checked against Claude Code's /cost on 2026-12-10):
- Main-session and subagent requests are in the transcripts. Their token counts and the
  per-token prices above reproduce /cost exactly when fed /cost's own token totals.
- The WebSearch tool's own Haiku calls are NOT in the transcripts. They're added as an
  estimate: each WebSearch call counted in the transcript x ~$0.012 (the $0.01 search fee
  plus ~15k input / ~1k output Haiku tokens, measured).
- Claude Code's background requests (e.g. auto-mode permission checks) aren't in the
  transcripts either. In the check, Opus came out ~5% below /cost ($4.30 vs $4.52).
  Treat totals as a slight underestimate.
"""
import argparse
import datetime as dt
import glob
import json
import os
import re
import sys

PRICES = {  # model: (input, output, cache_read) USD per 1M tokens
    "claude-opus-5-5": (4.00, 20.00, 0.20),
    "claude-sonnet-5-5": (2.00, 10.00, 0.10),
    "claude-haiku-5-5": (0.10, 0.50, 0.01),
    "claude-fable-5-2": (8.00, 40.00, 0.20),
}
HAIKU_LONG_PROMPT = 100_000  # Haiku 5.5 prompts above this are billed at 5x ($0.50 / $2.50)
WEB_SEARCH_USD = 0.01
WEBSEARCH_TOOL_EST_USD = 0.012  # per WebSearch tool call (Haiku sub-request + search fee), not in transcripts
CACHE_5M_MULT, CACHE_1H_MULT = 1.25, 2.0

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
MARKS_FILE = os.path.join(HERE, ".cost-marks.json")


def project_dir():
    base = os.path.join(os.path.expanduser("~"), ".claude", "projects")
    want = re.sub(r"[^A-Za-z0-9]", "-", REPO).lower()
    for d in os.listdir(base):
        if d.lower() == want:
            return os.path.join(base, d)
    sys.exit(f"No Claude Code transcripts found for {REPO} under {base}")


def load_requests(pdir):
    """One record per API request (deduped by message id across resumed sessions)."""
    files = glob.glob(os.path.join(pdir, "*.jsonl")) + glob.glob(
        os.path.join(pdir, "*", "subagents", "*.jsonl"))
    reqs, searches = {}, {}
    for f in files:
        with open(f, encoding="utf-8", errors="replace") as fh:
            for line in fh:
                try:
                    o = json.loads(line)
                except ValueError:
                    continue
                m = o.get("message")
                if o.get("type") != "assistant" or not isinstance(m, dict):
                    continue
                for b in m.get("content") or []:
                    if isinstance(b, dict) and b.get("type") == "tool_use" and b.get("name") == "WebSearch":
                        searches.setdefault(b.get("id"), o.get("timestamp", ""))
                u, model = m.get("usage"), m.get("model")
                if not u or not model or model.startswith("<"):
                    continue
                key = m.get("id") or o.get("requestId") or o.get("uuid")
                cc = u.get("cache_creation") or {}
                stu = u.get("server_tool_use") or {}
                rec = {
                    "model": model,
                    "ts": o.get("timestamp", ""),
                    "in": u.get("input_tokens", 0),
                    "out": u.get("output_tokens", 0),
                    "cr": u.get("cache_read_input_tokens", 0),
                    "cw5": cc.get("ephemeral_5m_input_tokens", 0),
                    "cw1": cc.get("ephemeral_1h_input_tokens", 0),
                    "ws": stu.get("web_search_requests", 0),
                }
                if not cc:  # older transcripts: no TTL split, assume 5-minute writes
                    rec["cw5"] = u.get("cache_creation_input_tokens", 0)
                old = reqs.get(key)
                if old is None:
                    reqs[key] = rec
                else:  # streamed lines repeat usage; keep the largest values, earliest time
                    for k in ("in", "out", "cr", "cw5", "cw1", "ws"):
                        old[k] = max(old[k], rec[k])
                    old["ts"] = min(old["ts"], rec["ts"]) if old["ts"] else rec["ts"]
    return list(reqs.values()), searches


def cost_of(r):
    p = PRICES.get(r["model"])
    if p is None:
        return None
    pin, pout, pcr = p
    if r["model"].startswith("claude-haiku-5-5") and r["in"] + r["cr"] + r["cw5"] + r["cw1"] > HAIKU_LONG_PROMPT:
        pin, pout, pcr = pin * 5, pout * 5, pcr * 5
    usd = (r["in"] * pin + r["out"] * pout + r["cr"] * pcr
           + r["cw5"] * pin * CACHE_5M_MULT + r["cw1"] * pin * CACHE_1H_MULT) / 1e6
    return usd + r["ws"] * WEB_SEARCH_USD


def fmt(n):
    return f"{n / 1e6:.2f}M" if n >= 1e6 else f"{n / 1e3:.1f}k" if n >= 1e3 else str(n)


def summarize(reqs, title, n_search=0):
    by = {}
    for r in reqs:
        s = by.setdefault(r["model"], {"n": 0, "in": 0, "out": 0, "cr": 0, "cw5": 0, "cw1": 0, "ws": 0, "usd": 0.0, "unpriced": 0})
        s["n"] += 1
        for k in ("in", "out", "cr", "cw5", "cw1", "ws"):
            s[k] += r[k]
        c = cost_of(r)
        if c is None:
            s["unpriced"] += 1
        else:
            s["usd"] += c
    search_usd = n_search * WEBSEARCH_TOOL_EST_USD
    total = sum(s["usd"] for s in by.values()) + search_usd
    print(title)
    if not reqs and not n_search:
        print("  (no requests)")
        return by, total
    ts = sorted(r["ts"] for r in reqs if r["ts"])
    print(f"  window: {ts[0]} -> {ts[-1]} (UTC), {len(reqs)} requests")
    for model, s in sorted(by.items(), key=lambda kv: -kv[1]["usd"]):
        extra = f", {s['ws']} web searches" if s["ws"] else ""
        warn = f"  [no price for {s['unpriced']} requests: add to PRICES]" if s["unpriced"] else ""
        print(f"  {model:20s} {fmt(s['in'])} in, {fmt(s['out'])} out, {fmt(s['cr'])} cache read, "
              f"{fmt(s['cw5'] + s['cw1'])} cache write{extra}  ${s['usd']:.2f}{warn}")
    if n_search:
        print(f"  {'WebSearch tool (est.)':20s} {n_search} calls x ${WEBSEARCH_TOOL_EST_USD}  ${search_usd:.2f}")
    print(f"  TOTAL ${total:.2f}  (transcript-based; /cost may be ~5% higher)")
    return by, total


def plan_row(by, total, task, n_search=0):
    date = dt.date.today().isoformat()
    models = " + ".join(sorted(by, key=lambda m: -by[m]["usd"]))
    tokens = "; ".join(
        f"{m}: {fmt(s['in'])} in, {fmt(s['out'])} out, {fmt(s['cr'])} cache read, {fmt(s['cw5'] + s['cw1'])} cache write"
        + (f", {s['ws']} web searches" if s["ws"] else "")
        for m, s in sorted(by.items(), key=lambda kv: -kv[1]["usd"]))
    split = ", ".join(f"{m.replace('claude-', '')} ${s['usd']:.2f}" for m, s in sorted(by.items(), key=lambda kv: -kv[1]["usd"]))
    if n_search:
        tokens += f"; WebSearch tool: {n_search} calls"
        split += f", WebSearch est. ${n_search * WEBSEARCH_TOOL_EST_USD:.2f}"
    return f"| {date} | {task} | {models} | {tokens} | **${total:.2f}** ({split}) | From scripts/cost.py. |"


def read_marks():
    if os.path.exists(MARKS_FILE):
        with open(MARKS_FILE, encoding="utf-8") as fh:
            return json.load(fh)
    return {}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["mark", "since", "marks"], help="optional subcommand")
    ap.add_argument("name", nargs="?", help="mark name")
    ap.add_argument("--all", action="store_true", help="report every request in this project's transcripts")
    ap.add_argument("--row", metavar="TASK", help="also print a COST.md row for TASK")
    a = ap.parse_args()

    if a.cmd == "mark":
        if not a.name:
            ap.error("mark needs a name")
        marks = read_marks()
        marks[a.name] = dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.000Z")
        with open(MARKS_FILE, "w", encoding="utf-8") as fh:
            json.dump(marks, fh, indent=2)
        print(f"Marked '{a.name}' at {marks[a.name]} (UTC)")
        return
    if a.cmd == "marks":
        for k, v in read_marks().items():
            print(f"  {k}: {v}")
        return

    pdir = project_dir()
    reqs, searches = load_requests(pdir)
    if a.cmd == "since":
        marks = read_marks()
        if a.name not in marks:
            sys.exit(f"No mark named '{a.name}'. Known: {', '.join(marks) or 'none'}")
        start = marks[a.name]
        reqs = [r for r in reqs if r["ts"] >= start]
        searches = {k: t for k, t in searches.items() if t >= start}
        title = f"Usage since mark '{a.name}' ({start} UTC):"
    elif a.all:
        title = "All usage in this project's transcripts:"
    else:  # current session = latest main transcript; include everything from its first message on
        mains = glob.glob(os.path.join(pdir, "*.jsonl"))
        latest = max(mains, key=os.path.getmtime)
        start = None
        with open(latest, encoding="utf-8", errors="replace") as fh:
            for line in fh:
                try:
                    t = json.loads(line).get("timestamp")
                except ValueError:
                    continue
                if t:
                    start = t
                    break
        reqs = [r for r in reqs if start and r["ts"] >= start]
        searches = {k: t for k, t in searches.items() if start and t >= start}
        title = f"Current session ({os.path.basename(latest)[:8]}..., since {start} UTC):"
    by, total = summarize(reqs, title, len(searches))
    if a.row:
        print()
        if reqs or searches:
            print(plan_row(by, total, a.row, len(searches)))
        else:
            print("(no requests in this window, so no row)")


if __name__ == "__main__":
    main()
