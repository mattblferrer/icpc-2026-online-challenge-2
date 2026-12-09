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
| U-6 | 2026-12-10 | Record actual token / API cost per task | After each milestone or task, record the tokens and cost it actually used, read from Claude Code's `/cost` output before and after. Logged in COST.md (moved out of PLAN.md by U-8). Shows which steps use the most tokens, to guide cheaper AI use. Claude cannot read its own session token count directly. It can only see subagent token counts. Manual `/cost` readings superseded by U-7. |
| U-7 | 2026-12-10 | Automate cost readings with `scripts/cost.py` | Token and cost tracking is automated by a script in `scripts/` (not `tools/`, which is for solver tooling). `cost.py mark <name>` / `cost.py since <name> --row` replace manual `/cost` readings. Marks are stored in git-ignored `scripts/.cost-marks.json`. |
| U-8 | 2026-12-10 | Cost log lives in COST.md | The cost log, including actual cost per milestone, moved from PLAN.md into its own COST.md, so PLAN.md holds only planning. PLAN.md §7 keeps the model/effort *estimates*. |

## Implementation decisions

| ID | Date | Title | Description |
| --- | --- | --- | --- |
| IM-1 | 2026-12-10 | Optimize ln(score), not the score | f = ln(Q+G) − Cost/B − 0.002·E, with the exact Δf per move. This turns the product into a sum, so no hand-tuned weights between the gain, cost and risk terms are needed. Status: planned. |
| IM-2 | 2026-12-10 | All constraints hard during search | Precedence, intervals and Cost ≤ B are never violated, so there is no penalty method. Any violation scores 0, and moves can be checked cheaply. Status: planned. |
| IM-3 | 2026-12-10 | Cost in exact `long long` | Max ≈ 1.3e14 and B ≤ 1e15. The scorer also uses `long long` and `cost > budget`, so Cost = B is valid. Status: planned. |
| IM-4 | 2026-12-10 | Pairwise cost form | Cost = constant + Σ over a before b of O_a·pin_b. This gives O(1) adjacent-swap deltas and O(dist) insert/swap deltas. Smith's rule (ascending O/pin) minimizes cost alone. Status: planned. |
| IM-5 | 2026-12-10 | Starting order: tightened intervals + EDF | Tighten intervals using precedence, then build the order with EDF, breaking ties by Smith ratio. If Cost > B, run a cost-only repair. EDF with modified deadlines is the standard correct method for unit jobs with precedence and release dates/deadlines. Status: planned. |
| IM-6 | 2026-12-10 | Main search: simulated annealing | Moves: adjacent swap, insert, position swap, or-opt, biased toward short distances. T₀ is calibrated from sampled \|Δf\|. Time-based schedule, stopping at ≈ 4.6 s. Status: planned. Move set superseded by IM-10; time limit superseded by IM-11. |
| IM-7 | 2026-12-10 | `fullEval` check before printing | `fullEval` copies the scorer's arithmetic. The final order is checked with it before printing, because an invalid output scores 0 for the whole test. Status: planned. |
| IM-8 | 2026-12-10 | Generator valid by construction | Instances are built from a hidden permutation π\*, because `local_scorer.cpp` does not validate the input. Status: planned. |
| IM-9 | 2026-12-10 | Bench parses `points:`, not exit code | The scorer returns 1 for invalid output and 2 for usage or file errors. Status: planned. |
| IM-10 | 2026-12-10 | Block exchange is the primary SA move | Swap adjacent blocks A = π[i..j], B = π[j+1..k] (path-preserving, SOP-3-exchange style; RESEARCH.md §3). ΔCost = ΣO(B)·Σpin(A) − ΣO(A)·Σpin(B) and ΔG/ΔE (3 edges) are both O(1) with prefix sums. Validity is O(\|A\|+\|B\|). It covers adjacent swap, insert and or-opt. The non-adjacent position swap stays as a secondary move. Status: planned. |
| IM-11 | 2026-12-10 | Time control: stop at ≈ 4.5 s | Read `steady_clock` every 256 iterations and stop at ≈ 4.5 s of 5 s. Keep the validated EDF + repair order as the fallback incumbent. In past Huawei challenges, TLEs cost top contestants many ranks (RESEARCH.md §2). Status: planned. |
| IM-12 | 2026-12-10 | Bench hygiene: held-out set + A/B | Use a tuning seed set plus a held-out set never used for tuning. A/B every candidate against a frozen `bin/main_best`. Promote only if valid on 100% of cases, no family drops noticeably, and the total improves. Status: planned. |
| IM-13 | 2026-12-10 | Reals stored as exact integer thousandths | Every real has ≤ 3 decimals (statement), so Q, S and R are parsed by hand into `ll`/`int` thousandths. G and E become exact integer sums, so incremental ΔG/ΔE can never drift from `fullEval`. Points are still computed in `long double` like the scorer. Supersedes the `double[N][N]` storage in PLAN §2. Status: implemented (M1). |
| IM-14 | 2026-12-10 | Local check mode: `main ORDER_FILE < instance` | With a command-line argument, `main` reads that order (1-based ids), runs `fullEval` and prints scorer-style `valid/cost/gain/risk/points` lines to **stderr**, then exits. The judge passes no arguments, so this can't affect submissions. Used to cross-check `fullEval` against the scorer. Status: implemented (M1). |
| IM-15 | 2026-12-10 | Statement and samples kept in `files/` | The statement text (pasted by the user in session 1) is saved verbatim in `files/statement.md`, and the two samples in `files/samples/{1,2}.in` with their sample outputs as `.ans`. Before this, they existed only in a session transcript. |
| IM-16 | 2026-12-10 | Greedy construction: Smith with an exact EDF safety check | At each position, try the available agents in Smith order (O/pin ascending), at most 8. Take the first one for which EDF can still complete the remaining positions, checked exactly with heaps in O((N+M) log N). Otherwise take the EDF choice, which always keeps a feasible state feasible. If the EDF agent's deadline is the current position, it is taken directly. Tightening = ancestor/descendant counts (bitsets), then one forward pass on l and one backward pass on r. Status: implemented (M2). |
| IM-17 | 2026-12-10 | Budget repair: cost descent + ILS | `CostLS` holds perm, pos and prefix sums of O and pin. Descent is first-improvement over: block exchange with one block ≤ 8 long and the other any length (validity checked incrementally while the long block grows, breaking at the first violation), plus all non-adjacent position swaps (O(1) Δ). It always runs to a local minimum. While Cost > B: ILS with 2–7 random valid kicks (block exchange or swap) + descent, accepting ≤ best, and a randomized-Smith restart (noise σ = 0.3) every 20 iterations, until 4.5 s. Under `LOCAL`, `checkState` compares the incremental cost, pos and prefixes against a full recomputation after every descent and kick. Status: implemented (M2). |

## Facts established (don't re-verify)

| ID | Date | Title | Description |
| --- | --- | --- | --- |
| F-1 | 2026-12-10 | Scorer = statement formula | `long double`, no jury normalization. Checks run in order: token format → id range → duplicate → interval (as each token is read) → extra token → precedence → budget. |
| F-2 | 2026-12-10 | Extra output token is invalid | An extra token makes the whole output invalid. Print exactly N integers and send debug output to stderr only. |
| F-3 | 2026-12-10 | Scorer verified locally | The scorer compiles with the local g++ (MSYS2 14.2.0) and gives 14.0714859355 for sample 1 with `2 1 3 4`, which matches the statement. |
| F-4 | 2026-12-10 | Codeforces blocks automated fetches | Plain web fetches get HTTP 403. Contest materials are at the problem page's "Contest materials" link (`problem-a-local_scorer.zip`). The user downloads materials manually. |
| F-5 | 2026-12-10 | Template reads a test count | The template in `main.cpp` reads `cin >> t`. That line must be removed, since there is one instance per test. |
| F-6 | 2026-12-10 | Challenge 1 is unrelated | The previous challenge (CF 2251, Aug 2026) was event-driven edge–cloud LLM scheduling. Its solutions give process lessons only, no reusable algorithm. Details in RESEARCH.md §1–2. |
| F-7 | 2026-12-10 | 2291A = SOP + weighted completion time | G/E + precedence form a sequential ordering problem (precedence-constrained ATSP path). Cost is single-machine ΣwC. The standard SOP move is path-preserving block exchange (SOP-3-exchange), with no reversal. Swapping adjacent blocks A, B gives ΔCost = ΣO(B)·Σpin(A) − ΣO(A)·Σpin(B), which is O(1) with prefix sums. See RESEARCH.md §3. |
| F-8 | 2026-12-10 | Transcript usage vs `/cost` | Claude Code transcripts (`~/.claude/projects/<project>/*.jsonl` + `<session>/subagents/*.jsonl`) record per-request usage, including the 5m/1h cache-write split. A resumed session copies earlier messages, so dedupe by message id. Prices from the claude-api reference (Opus 5.5 $4/$20/$0.20 cache read; Haiku 5.5 $0.10/$0.50/$0.01; cache write 5m = 1.25× input, 1h = 2× input; web search $0.01) reproduce `/cost` exactly. Not in transcripts: the WebSearch tool's Haiku calls (about $0.012 per call) and background requests (about 5% of Opus cost). |
| F-9 | 2026-12-10 | `fullEval` matches the scorer exactly | Samples: sample 1 `2 1 3 4` → 14.0714859355, sample 2 `2 3 1` → 0.1836316438, and sample 2 `1 2 3` → budget exceeded, all identical to `local_scorer`. Randomized check: 300 instances (N ∈ {1,2,3,5,10,40,500}, Q = 0 cases, mixed whitespace and 0–3 decimal places, valid orders plus interval, precedence and budget failures) gave byte-identical scorer output in every case. Parsing an N = 500 instance (2.4 MB) takes ≈ 0.04 s. |
| F-10 | 2026-12-10 | Block exchange alone is disconnected under pinned agents | An agent with l = r (or a narrow window) can't shift, so no block exchange can move other agents across it. Brute-force case 7096 (N = 5, agent 3 pinned at position 2) got stuck at Cost 247,507,782 > B = 235,338,953 = the exact minimum. The non-adjacent position swap fixes it: the middle stays in place and ΔCost is O(1). The swap is therefore a required move, not an optional secondary one. |

## Experiments and results

For each version benchmarked, record the change, the bench total, per-family notes, and whether it was kept or reverted.

| ID | Date | Title | Description |
| --- | --- | --- | --- |
| E-1 | 2026-12-10 | M2 validity: block exchange only vs + swap | Throwaway generators (not the M3 bench). **Exact-minimum budgets** (B = true min Cost under the constraints): brute force for N = 3–8, block exchange only → 3/300 invalid (budget). Adding the swap move → 0/300, 0/1000 (new seeds), and 0/150 with a subset DP for N = 9–16 (15% pinned agents, up to 2N edges). **Large instances** (N ≤ 500, M ≤ 5000, interval widths full/narrow/exact/mixed, B = Cost(π\*) with π\* a noisy Smith order, factor 1.0–2): 760/760 valid, worst wall time 0.09 s, no `checkState` failure in 300 debug runs. Kept. |
| E-2 | 2026-12-10 | M2 submitted to Codeforces: 497.302 | Preliminary testset (25 tests): 497.302 total, ≈ 19.9 per test, all-valid assumed (a 0 would show as a much lower total). Around the bottom 20% of the leaderboard; the leader is ≈ 910 (≈ 36.4 per test). Expected: M2 optimizes Cost only and ignores G and E, which the SA of M4 targets. |

## Ideas rejected or parked

| ID | Date | Title | Description |
| --- | --- | --- | --- |
| IR-1 | 2026-12-10 | Test probing / per-test fingerprinting | Rejected. Some past contestants extracted hidden test data through judge error messages, or picked seeds per test. It's against the spirit of the contest, and useless here because the final tests are fresh seeds (4 siblings per preliminary test). |
| IR-2 | 2026-12-10 | 2-opt / segment reversal moves | Rejected. Reversing a segment flips every inner edge, which is bad for asymmetric S/R. It also breaks every precedence edge inside the segment, and costs O(len²) to check. The SOP literature uses path-preserving moves instead (IM-10). |
