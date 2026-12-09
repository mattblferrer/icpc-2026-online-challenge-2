# Decision log

Every user choice, implementation decision, established fact, and experiment result for 2291A goes here.
Check this before proposing an idea, because it may already have been decided or tried.

How to add an entry: add a row to the right section's table. Each section has its own ID prefix: U (user decisions), IM (implementation), F (facts), E (experiments and results), IR (ideas rejected or parked). Use the next number after the highest ID with that prefix. IDs are never reused or renumbered. If an entry is superseded, keep the row and add "Superseded by <ID>" to its description.

## User decisions

| ID | Date | Title | Description |
| --- | --- | --- | --- |
| U-1 | 2026-12-10 | Repo layout: tools in subfolders | `main.cpp` (solution) stays at the root. The official scorer goes in `files/local_scorer.cpp`, matching the statement's path. Generator and bench go in `tools/`. Generated tests and binaries go in `tests/` and `bin/`, both git-ignored. |
| U-2 | 2026-12-10 | Bench script language: Python | Python 3.14 is installed. It handles processes, output parsing, timing and tables more easily than bash. |
| U-3 | 2026-12-10 | Private GitHub remote is OK | The contest forbids sharing code, so the remote must stay **private** until the contest ends. Never make it public or push it anywhere else. |
| U-4 | 2026-12-10 | Decision log uses tables with per-section IDs | Every section of this file is a table with the columns ID, Date, Title, Description. IDs use a per-section prefix (U-, IM-, F-, E-, IR-) and count from 1 within each section, so adding an entry never renumbers existing ones. |
| U-5 | 2026-12-10 | Estimate model and effort for every plan step | Every planned or implemented step gets a recommended model (Haiku / Sonnet / Opus) and effort level (low → max), using the rubric in CLAUDE.md. Lets cheap work go to cheaper models and keeps high effort for correctness-critical work and ideation. The milestones table in PLAN.md has a "Model / effort" column. |

## Implementation decisions

| ID | Date | Title | Description |
| --- | --- | --- | --- |
| IM-1 | 2026-12-10 | Optimize ln(score), not the score | f = ln(Q+G) − Cost/B − 0.002·E, with the exact Δf per move. This turns the product into a sum, so no hand-tuned weights between the gain, cost and risk terms are needed. Status: planned. |
| IM-2 | 2026-12-10 | All constraints hard during search | Precedence, intervals and Cost ≤ B are never violated, so there is no penalty method. Any violation scores 0, and moves can be checked cheaply. Status: planned. |
| IM-3 | 2026-12-10 | Cost in exact `long long` | Max ≈ 1.3e14 and B ≤ 1e15. The scorer also uses `long long` and `cost > budget`, so Cost = B is valid. Status: planned. |
| IM-4 | 2026-12-10 | Pairwise cost form | Cost = constant + Σ over a before b of O_a·pin_b. This gives O(1) adjacent-swap deltas and O(dist) insert/swap deltas. Smith's rule (ascending O/pin) minimizes cost alone. Status: planned. |
| IM-5 | 2026-12-10 | Starting order: tightened intervals + EDF | Tighten intervals using precedence, then build the order with EDF, breaking ties by Smith ratio. If Cost > B, run a cost-only repair. EDF with modified deadlines is the standard correct method for unit jobs with precedence and release dates/deadlines. Status: planned. |
| IM-6 | 2026-12-10 | Main search: simulated annealing | Moves: adjacent swap, insert, position swap, or-opt, biased toward short distances. T₀ is calibrated from sampled \|Δf\|. Time-based schedule, stopping at ≈ 4.6 s. Status: planned. |
| IM-7 | 2026-12-10 | `fullEval` check before printing | `fullEval` copies the scorer's arithmetic. The final order is checked with it before printing, because an invalid output scores 0 for the whole test. Status: planned. |
| IM-8 | 2026-12-10 | Generator valid by construction | Instances are built from a hidden permutation π\*, because `local_scorer.cpp` does not validate the input. Status: planned. |
| IM-9 | 2026-12-10 | Bench parses `points:`, not exit code | The scorer returns 1 for invalid output and 2 for usage or file errors. Status: planned. |

## Facts established (don't re-verify)

| ID | Date | Title | Description |
| --- | --- | --- | --- |
| F-1 | 2026-12-10 | Scorer = statement formula | `long double`, no jury normalization. Checks run in order: token format → id range → duplicate → interval (as each token is read) → extra token → precedence → budget. |
| F-2 | 2026-12-10 | Extra output token is invalid | An extra token makes the whole output invalid. Print exactly N integers and send debug output to stderr only. |
| F-3 | 2026-12-10 | Scorer verified locally | The scorer compiles with the local g++ (MSYS2 14.2.0) and gives 14.0714859355 for sample 1 with `2 1 3 4`, which matches the statement. |
| F-4 | 2026-12-10 | Codeforces blocks automated fetches | Plain web fetches get HTTP 403. Contest materials are at the problem page's "Contest materials" link (`problem-a-local_scorer.zip`). The user downloads materials manually. |
| F-5 | 2026-12-10 | Template reads a test count | The template in `main.cpp` reads `cin >> t`. That line must be removed, since there is one instance per test. |

## Experiments and results

For each version benchmarked, record the change, the bench total, per-family notes, and whether it was kept or reverted.

| ID | Date | Title | Description |
| --- | --- | --- | --- |

## Ideas rejected or parked

| ID | Date | Title | Description |
| --- | --- | --- | --- |
