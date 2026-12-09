# Plan — 2291A "Multi-Agent Collaboration Routing"

Problem: <https://codeforces.com/contest/2291/problem/A> (ICPC 2026 Online Challenge 2).
Optimization problem: output one valid permutation of N ≤ 500 agents; score per test in [0, 100].
Time limit 5 s, memory 256 MB, single instance per test.

Decisions and their reasons are logged in [DECISIONS.md](DECISIONS.md). Read it before changing anything below.

---

## 1. Objective, reformulated

Score = 100 · (Q+G)/U · e^(−Cost/B) · e^(−0.002·E). Maximize the log instead:

**f(π) = ln(Q + G) − Cost/B − 0.002·E**, subject to precedence, intervals, Cost ≤ B (all hard; any violation = 0 points).

- Q is constant. G (gain) and E (risk) are sums over consecutive pairs → asymmetric TSP-path structure.
- Combine them per edge for intuition only. The search uses the exact Δf, never a hand-weighted edge cost.
- **Cost decomposes pairwise:** Cost = L0·Σpin + Σpout·O (constant) + Σ over pairs (a before b) of O_a · pin_b.
  - Adjacent swap a,b → b,a changes Cost by **O_b·pin_a − O_a·pin_b**.
  - Cost alone is minimized by Smith's rule: ascending O/pin. Agents with O = 0 cost nothing early.
  - Max Cost ≈ 1.3e14 → exact in `long long`.
- All three terms matter: the cost factor and the risk factor can each reach about e^−1.

## 2. Input and preprocessing

- Custom `fread` parser. Reals have ≤ 3 digits before and after the decimal point, with no sign or exponent → parse digits by hand. There are up to 500k matrix entries.
- Store S and R as `double[N][N]` (flat arrays). Keep a precedence bit matrix `prec[u][v]` plus pred/succ adjacency lists.
- **Tighten intervals** (never removes a valid order):
  - topological order: l_v = max(l_v, l_u + 1)
  - reverse topological order: r_u = min(r_u, r_v − 1)
  - counting bounds via bitset ancestor/descendant sets: l_v ≥ 1 + |anc(v)|, r_u ≤ N − |desc(u)|

## 3. Feasible starting order

1. **Positions + precedence:** fill k = 1..N. Among available agents (all preds placed, l ≤ k), pick the smallest tightened deadline r (EDF). Break ties by Smith ratio O/pin so the start is already cheap.
2. **Budget:** if Cost > B, run a cost-only local search with the moves from §4 (constraints kept hard) until Cost ≤ B. Fallback: EDF restarts with perturbed tie-breaks.
   A valid order is guaranteed to exist, so this must always succeed. An output that is valid but poor still scores > 0.

## 4. Main search: simulated annealing on f

The state is always valid: `perm`, `pos[]`, G, E, Cost. Any move that breaks a constraint or makes Cost > B is rejected.

| Move | Δf computation | Validity check |
| --- | --- | --- |
| Adjacent swap | O(1): 3 edges + O_b·pin_a − O_a·pin_b | `!prec[a][b]`, both intervals |
| Insert x from i to j | edges O(1); ΔCost = ±(pin_x·ΣO − O_x·Σpin) over jumped range | loop the jumped range: no crossing `prec`, shifted agents stay in [l, r] |
| Swap positions i, j | edges O(1); ΔCost over pairs with in-between agents, O(dist) | no `prec[x][z]`, `prec[z][y]`, `prec[x][y]`; intervals |
| Or-opt (segment of 2–3) | O(len + dist) | same as insert |

- Use the exact Δf = ln(Q+G+ΔG) − ln(Q+G) − ΔCost/B − 0.002·ΔE.
- Pick move distance from a geometric-like distribution biased short, so the O(dist) checks stay cheap.
- **Temperature:** sample a few thousand valid moves and set T₀ ≈ median |Δf|. Cool geometrically to about 1e-3·T₀, with elapsed time as the schedule.
- **Time:** stop at about 4.6 s using `steady_clock`. Keep the best valid permutation. Recompute G, E and Cost from scratch periodically to stop drift.
- Optional: 2–3 restarts or perturbations within the time limit, keeping the best.

## 5. Evaluator and output

- `fullEval(perm)` copies the scorer's arithmetic exactly: `long long` context and cost, `cost ≤ B`, the same formula. Use it for periodic resyncs, choosing the best order, and a **final check before printing**.
- Print exactly N integers on one line. Nothing else goes to stdout, because an extra token scores 0. Debug output goes to stderr only.
- Single test per input: remove `cin >> t` from the template.

## 6. Local tooling

| Path | Purpose |
| --- | --- |
| `files/local_scorer.cpp` | Official scorer (unmodified). `g++ -O2 -std=c++17 files/local_scorer.cpp -o bin/local_scorer` |
| `tools/gen.cpp` (or `.py`) | Instance generator, valid by construction |
| `tools/bench.py` | Runs solver + scorer over `tests/`, prints a per-family table |
| `tests/`, `bin/` | Generated, git-ignored |

**Generator (the scorer does not validate input, so the generator must guarantee validity):**

1. Choose a hidden permutation π\*.
2. Add precedence edges only where pos\*(u) < pos\*(v), up to M = 5000 with varying density. This is acyclic and satisfied by π\*.
3. Make each interval [l_i, r_i] contain pos\*(i). Mix very narrow intervals with full-width ones.
4. Set B = Cost(π\*)·(1 + slack), with slack from 0 (as tight as sample 2) to large.
5. Write reals with ≤ 3 decimals.

**Families:** random/loose; cost-dominated (large O and pin variance, tight B); gain-dominated (hidden good Hamiltonian path in S); risk vs gain (R correlated with S); heavy constraints (M = 5000, narrow intervals); edge cases (N = 1, Q = 0, all O = 0, Cost = B exactly). A tight budget with a π\* that is not Smith-ordered stress-tests budget repair. Use several sizes, including N = 500.

**Bench output:** per test and per family: points, cost factor e^(−Cost/B), quality (Q+G)/U, risk factor e^(−0.002E), solver wall time (must stay < 5 s). Parse the scorer's `points:` / `cost:` / `gain:` / `risk:` lines, not its exit code.

## 7. Milestones

The "Model / effort" column is an estimate (see the rubric in CLAUDE.md). Re-estimate if a step turns out harder or easier than expected.

| # | Done | Milestone | Model / effort | Why |
| --- | --- | --- | --- | --- |
| 1 | [ ] | Parser + `fullEval`; check on samples 1 and 2 (sample 1, order `2 1 3 4` → 14.0714859355) | Sonnet / medium | Well-specified. Copying the scorer's arithmetic needs care, but no design work. |
| 2 | [ ] | Interval tightening + EDF construction + budget repair → always valid output. **First submittable version.** | Opus / high | Correctness-critical scheduling logic. A subtle bug means 0 points on a test. |
| 3 | [ ] | Generator + bench | Sonnet / medium | Mostly plumbing. The validity-by-construction rules (IM-8) are already set. |
| 4 | [ ] | SA with adjacent swap + insert | Opus / high | Incremental Δ and validity checks have to match `fullEval` exactly. Needs temperature calibration. |
| 5a | [ ] | Add swap and or-opt moves | Opus / high | Same delta and validity subtleties as step 4, on harder moves. |
| 5b | [ ] | Tune T₀, the cooling schedule and the move mix against the bench | Sonnet / medium | Mechanical parameter sweeps, logged in DECISIONS.md. |
| 6 | [ ] | Restarts and per-family tuning, if the bench shows gaps | Opus / xhigh | Open-ended ideation driven by the bench data. |
| — | — | Doc upkeep: DECISIONS.md rows, ticking boxes, lint fixes | Haiku / low | Mechanical edits. |

Record results and anything tried in DECISIONS.md as you go, including ideas that didn't help.
