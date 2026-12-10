# Cost log

Actual token usage and API cost of the AI work on this project, per milestone and per task. Planning lives in [PLAN.md](PLAN.md). The model/effort estimates are in PLAN.md §7, and the rubric is in [CLAUDE.md](CLAUDE.md).

## How to measure

Use `scripts/cost.py`:

1. At the start of a milestone or task, run `python scripts/cost.py mark <name>` (e.g. `m1`).
2. At the end, run `python scripts/cost.py since <name> --row "<task description>"`. It prints per-model tokens and cost, plus a ready-made row for the "Other tasks" table.
3. Milestones go in the "Milestones" table. Everything else (research, planning, doc work) goes in "Other tasks".

`python scripts/cost.py` with no arguments shows the current session's total. The script reads Claude Code's transcripts, including subagents, so Claude can run it itself.
It slightly underestimates: background requests aren't logged (≈5% of Opus cost in a check against `/cost`), and WebSearch calls are estimated. Use `/cost` when an exact figure matters.

## Milestones

Milestone numbers match PLAN.md §7.

| # | Milestone | Estimated model / effort | Actual model / effort | Tokens | Cost | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Parser + `fullEval` | Sonnet / medium | Opus 5.5 / medium | 30 in, 14.4k out, 1.30M cache read, 34.4k cache write | **$0.82** | Ran on Opus, above the Sonnet estimate, because the session's model wasn't switched. About a third of it went to recovering the statement and samples from the session-1 transcript (now saved in `files/`). The last few requests weren't in the transcript yet when measured. |
| 2 | Interval tightening + EDF + budget repair | Opus / high | Opus 5.5 / medium | 29 in, 34.0k out, 1.98M cache read, 37.8k cache write | **$1.38** | Effort was medium, below the high estimate. Includes the brute-force/DP validity harness and the swap-move fix (F-10). The last few requests weren't in the transcript yet when measured. |
| 3 | Generator + bench | Sonnet / medium | Sonnet 5.5 / medium (subagent) + Opus 5.5 (main: spec, review) | Sonnet: 28 in, 35.9k out, 980.1k cache read, 100.8k cache write. Opus: 11 in, 5.9k out, 796.8k cache read, 11.3k cache write | **$1.08** (Sonnet $0.71, Opus $0.37) | First delegated milestone (U-9). Sonnet did the build: 103k subagent tokens, 4.4 min. |
| 4 | SA with block exchange + time control | Opus / high | Opus 5.5 / high (`solver-dev` subagent) + Opus 5.5 (main: spec, review) | 63 in, 30.8k out, 2.57M cache read, 128.7k cache write | **$1.84** | Matched the estimate. Subagent: 110k tokens, 29 tool uses, 9.6 min. Tune 1028.8 → 1402.8, holdout 1021.9 → 1407.8 (E-4). |
| 5a | Secondary position-swap move; block-length tuning | Opus / medium | Opus 5.5 / high (`solver-dev` subagent, fixed effort) + Opus 5.5 (main: spec, review) | 86 in, 33.4k out, 3.77M cache read, 111.5k cache write | **$2.01** | Effort above the medium estimate: the `solver-dev` agent always runs at high. Subagent: 123k tokens, 39 tool uses, 14 min (stopped once by the user, then resumed). 5 variants (E-6…E-10). Tune 1398.4 → 1449.0, holdout ≈ +44 to +49. |
| 5b | Tune T₀, cooling schedule, move mix | Sonnet / medium | Sonnet 5.5 / medium (`bench-runner` subagent) + Opus 5.5 (main: spec, progress checks, review) | Sonnet: 126 in, 19.4k out, 4.89M cache read, 106.6k cache write. Opus: 39 in, 7.5k out, 1.48M cache read, 13.2k cache write | **$1.50** (Sonnet $0.95, Opus $0.55) | Matched the estimate. Subagent: 109k tokens, 63 tool uses, 28 min (≈ 18 variants, over the 10–14 asked; bench time dominates). Only the block-length mix helped: tune ≈ +5, holdout ≈ +3 to +4 (E-16). |
| 6–8a | M6 (headroom check, candidate-edge moves, planted/bound diagnostics, tight-budget study), M7 (packed S/R, fast math, timing/screening tools), M8a (annealing schedule) | Opus / xhigh (M6, M8); Opus / high via `solver-dev` (M7) | Opus 5.5 / xhigh, main session for everything except the window-DP experiment (`solver-dev` subagent, Opus / high, in a worktree) | 340 in, 208.4k out, 32.48M cache read, 550.7k cache write (whole period, main + subagent) | **$14.62** | One long autonomous session from the `m6` mark (2026-12-09 19:31 UTC) to 2026-12-10 03:54 UTC, 173 requests. M7 ran in the main session instead of `solver-dev` (context was already loaded). The DP subagent: 154.6k tokens, 48 tool uses, 25.5 min; the 25 min window around it cost $3.56 (main + subagent). Gains: tune ≈ 1452 → ≈ 1465 (fixed-iteration ≈ 1464.2), holdout ≈ 1455 → ≈ 1467 (E-23, E-26, E-33). |
| 9a–c | M9a speed pass 2, M9b CF-like re-screen + `tests/large`, M9c restart on stagnation, merge, A/Bs | Opus / high (`solver-dev`, 9a); Sonnet / medium (`bench-runner`, 9b); Opus / high (9c) | Opus 5.5 (main session at xhigh: specs, 9c prototype and screens, review, merge, A/Bs) + Opus 5.5 / high (`solver-dev` subagent, worktree) + Sonnet 5.5 / medium (`bench-runner` subagent) | Opus: 302 in, 139.5k out, 22.66M cache read, 343.3k cache write. Sonnet: 66 in, 9.0k out, 1.96M cache read, 77.0k cache write | **$9.97** (Opus $9.49, Sonnet $0.48) | 9a and 9b ran in parallel (screens pinned to the Zen 5c cores, IM-32). `solver-dev`: 197.6k tokens, 80 tool uses, 41.6 min. `bench-runner`: 78.9k tokens, 32 tool uses, 19.3 min. 9c ran in the main session instead of a subagent, above the Opus / high estimate. Result: +17–19% iterations; +1.21 iteration-matched, +1.47 timed on 95 tests (E-48). |
| 9e | Raise the search stop to 4.7 s; timing checks (pinned bench, internal clock, oversubscription); docs | Haiku / low | Opus 5.5 / xhigh (main session, mid-discussion) | 15 in, 7.5k out, 2.25M cache read, 10.9k cache write | **$0.69** | Above the Haiku / low estimate: done in the main session instead of a cheaper agent, and most of the cost is the timing verification (E-50), not the one-line edit. |

## Other tasks

| Date | Task | Model / effort used | Tokens | Cost | Notes |
| --- | --- | --- | --- | --- | --- |
| 2026-12-10 | Initial plan, scorer review, PLAN/DECISIONS/CLAUDE.md setup | Opus 5.5 / high | in session total below | in session total below | No reading before or after, so it can't be split out from the session total. |
| 2026-12-10 | Research: prior contests + literature (RESEARCH.md); applied its recommendations to PLAN/DECISIONS | Opus 5.5 + web-fetch subagents | in session total below; subagents ≥ 66.7k | in session total below | Subagents: 8.0k (failed Codeforces fetch) + 58.7k (GitHub repo summaries) + one follow-up whose count wasn't reported. Browser pages read inline added to the main session. |
| 2026-12-10 | **Session 1 total** (both rows above) | Opus 5.5 (main) + Haiku 5.5 (web-fetch subagents and web searches) | Opus: 2.3k in, 68.7k out, 7.4M cache read, 206.6k cache write. Haiku: 104.4k in, 23.3k out, 323.2k cache read, 95.2k cache write, 7 web searches | **$4.63** (Opus $4.52, Haiku $0.11) | From `/cost`: 12m 51s API time, 37m 15s wall time, +387/−57 lines. Cache reads are most of the Opus cost: each turn re-reads the growing context. Running `/clear` between milestones keeps later turns cheaper. |
| 2026-12-10 | Subagent setup (`.claude/agents/`, CLAUDE.md delegation section, U-9) | Opus 5.5 / medium | 5 in, 4.4k out, 456.1k cache read, 4.7k cache write | **$0.22** | From scripts/cost.py. |
