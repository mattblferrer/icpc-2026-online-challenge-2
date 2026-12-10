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
- Store Q, S and R as exact integer thousandths (`int`, flat N·N arrays), so G and E are exact integer sums (IM-13). Keep a precedence bit matrix `prec[u][v]` plus pred/succ adjacency lists.
- **Tighten intervals** (never removes a valid order):
  - topological order: l_v = max(l_v, l_u + 1)
  - reverse topological order: r_u = min(r_u, r_v − 1)
  - counting bounds via bitset ancestor/descendant sets: l_v ≥ 1 + |anc(v)|, r_u ≤ N − |desc(u)|

## 3. Feasible starting order

1. **Positions + precedence:** fill k = 1..N. EDF (smallest tightened deadline r among available agents) always keeps a feasible partial order feasible. The greedy prefers the available agent with the best Smith ratio O/pin instead, but only if EDF can still complete the rest (exact check, up to 8 candidates per position). Otherwise it takes the EDF choice (IM-16).
2. **Budget:** cost-only descent with block exchange **and** position swap (both O(1) ΔCost), always run to a local minimum. If Cost > B, iterated local search (random valid kicks + descent) with a randomized-Smith restart every 20 iterations, until Cost ≤ B or the time limit (4.7 s, U-12) (IM-17). Block exchange alone is not enough (F-10).
   A valid order is guaranteed to exist, so this must always succeed. An output that is valid but poor still scores > 0.

## 4. Main search: simulated annealing on f

The state is always valid: `perm`, `pos[]`, G, E, Cost. Any move that breaks a constraint or makes Cost > B is rejected.

**Primary move: block exchange** (path-preserving, SOP-3-exchange style; see RESEARCH.md §3 and IM-10). Swap adjacent blocks A = π[i..j] and B = π[j+1..k]:

- **ΔCost = ΣO(B)·Σpin(A) − ΣO(A)·Σpin(B)** → O(1) with prefix sums of O and pin over positions. Only the A×B pairs flip order.
- **ΔG, ΔE:** 3 edges change (π[i−1]→π[i], π[j]→π[j+1], π[k]→π[k+1]) → O(1). Handle i = 1 and k = N, where that edge doesn't exist.
- **Validity:** no precedence edge a→b with a ∈ A, b ∈ B. Every a ∈ A must satisfy pos+|B| ≤ r_a, and every b ∈ B must satisfy pos−|A| ≥ l_b. Check in O(|A|+|B|), exiting early on the first failure.
- **On accept:** rotate the range i..k, then update `pos[]` and the prefix sums over i..k.
- **Special cases it covers:** adjacent swap (|A| = |B| = 1), insert (one block of size 1), or-opt (one block of size 2–3).
- **Sampling:** pick i, then |A| and |B| from short-biased distributions (mostly 1, sometimes up to about 10–30). Mix single-element blocks with segments.

| Move | Δf computation | Validity check |
| --- | --- | --- |
| Block exchange (primary) | O(1) | O(\|A\|+\|B\|): cross precedence + shifted intervals |
| Swap positions p < q (secondary, required: F-10) | edges O(1); ΔCost = (pin_x − pin_y)·ΣO(mid) + (O_y − O_x)·Σpin(mid) + O_y·pin_x − O_x·pin_y, **O(1)** with prefix sums | no successor of x in (p, q], no predecessor of y in [p, q); intervals of x and y |
| Candidate-edge move (50% of moves, IM-25) | same as the block exchange / swap it builds | same |

Candidate-edge moves (M6a): pick a pair (a, b) from top-10 successor/predecessor lists by S − 0.002·(Q+G)·R, and build a block exchange or swap that makes b follow a. Uniform moves remain for the other 50%.

Not used: 2-opt/segment reversal (see IR-2).

- Use the exact Δf = ln(Q+G+ΔG) − ln(Q+G) − ΔCost/B − 0.002·ΔE. Never optimize a simplified proxy (IM-1).
- **Temperature:** sample a few thousand valid moves and set T₀ ≈ median |Δf|. Cool geometrically to about 1e-3·T₀, with elapsed time as the schedule.
- **Time (IM-11, U-12):** read `steady_clock` every 256 iterations and stop at **≈ 4.7 s** (4.5 s until M9e). Keep the validated EDF + repair order from the start as the fallback incumbent, so something valid is always printable. Keep the best valid permutation. Recompute G, E and Cost from scratch periodically to stop drift.
- **Restart on stagnation (M9c, IM-36):** if the current run's best f has not improved for 25% of the run and more than 20% is left, restart from the best order after 200 random valid within-budget moves, with a fresh T0 → T_end schedule over the remaining time. The global best is kept.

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
| `tools/make_plant.py`, `tests/plant` | 33 planted-reference tests (`X.in` + reference order `X.ans`) built from `tools/r3/`; `bench.py` / `sweep.py` report gap% = 100·(points/ref − 1) (IM-42) |
| `tools/make_plantr.py`, `tests/plantr` | 15 tests with constraints planted around a random order (iv05, iv25, light, preconly, mixed × 3 seeds, N = 500), no `.ans`; `--set plantr` in bench/sweep, points only (IM-45) |
| `tools/make_diag.py`, `tools/ap_patch.py`, `tools/polish_check.py` | Diagnostics for the cost-flat, unconstrained regime (IM-38): diag instances, assignment + patching order, local-optimality check for two-candidate segment exchange |
| `tests/`, `bin/` | Generated, git-ignored |

**Generator (the scorer does not validate input, so the generator must guarantee validity):**

1. Choose a hidden permutation π\*.
2. Add precedence edges only where pos\*(u) < pos\*(v), up to M = 5000 with varying density. This is acyclic and satisfied by π\*.
3. Make each interval [l_i, r_i] contain pos\*(i). Mix very narrow intervals with full-width ones.
4. Set B = Cost(π\*)·(1 + slack), with slack from 0 (as tight as sample 2) to large.
5. Write reals with ≤ 3 decimals.

**Families:** random/loose; cost-dominated (large O and pin variance, tight B); gain-dominated (hidden good Hamiltonian path in S); risk vs gain (R correlated with S); heavy constraints (M = 5000, narrow intervals); edge cases (N = 1, Q = 0, all O = 0, Cost = B exactly). A tight budget with a π\* that is not Smith-ordered stress-tests budget repair. Use several sizes, including N = 500.

**Bench output:** per test and per family: points, cost factor e^(−Cost/B), quality (Q+G)/U, risk factor e^(−0.002E), solver wall time (must stay < 5 s). Parse the scorer's `points:` / `cost:` / `gain:` / `risk:` lines, not its exit code.

**Bench hygiene (IM-12):**

- **Two seed sets:** a *tuning* set used during development, and a *held-out* set that is never used for tuning. Check the held-out set only before promoting a version.
- **A/B against a frozen binary:** copy the current best to `bin/main_best`, and compare each candidate against it on the same tests.
- **Promotion rule:** a candidate is promoted only if it is valid on 100% of cases, no family drops noticeably, and the total improves (on tuning and held-out). Log the result in DECISIONS.md → Experiments either way.
- **No test probing or per-test fingerprinting (IR-1).** Gains should come from the algorithm, not from knowing the tests.

## 7. Milestones

The "Model / effort" column is an estimate (see the rubric in CLAUDE.md). Re-estimate if a step turns out harder or easier than expected.
Actual tokens and cost per milestone are logged in [COST.md](COST.md).

| # | Done | Milestone | Model / effort | Why |
| --- | --- | --- | --- | --- |
| 1 | [x] | Parser + `fullEval`; check on samples 1 and 2 (sample 1, order `2 1 3 4` → 14.0714859355) | Sonnet / medium | Well-specified. Copying the scorer's arithmetic needs care, but no design work. |
| 2 | [x] | Interval tightening + EDF construction + budget repair → always valid output. **First submittable version.** | Opus / high | Correctness-critical scheduling logic. A subtle bug means 0 points on a test. |
| 3 | [x] | Generator + bench | Sonnet / medium | Mostly plumbing. The validity-by-construction rules (IM-8) are already set. |
| 4 | [x] | SA with the block-exchange move (prefix sums, O(1) Δf) + time control | Opus / high | Incremental Δ, prefix-sum updates and validity checks have to match `fullEval` exactly. Needs temperature calibration. |
| 5a | [x] | Add the secondary position-swap move to SA (its cost Δ and validity already exist in `CostLS`, M2); tune the block-length distribution | Opus / medium | One more O(dist) move. The delta logic is simpler than block exchange, but must still match `fullEval`. |
| 5b | [x] | Tune T₀, the cooling schedule and the move mix against the bench | Sonnet / medium | Mechanical parameter sweeps, logged in DECISIONS.md. |
| 6 | [x] | Restarts and per-family tuning, if the bench shows gaps. Headroom check first (E-19): 10× time gives only +0.66%, so restarts are out and new moves are the lever. | Opus / xhigh | Open-ended ideation driven by the bench data. |
| 6a | [x] | Candidate-edge moves (top-K successor/predecessor lists) in SA: sweep share/K/swap fraction, holdout, promote (E-20) | Opus / xhigh (main session, mid-ideation) | Sampler only; deltas/validity are the shared ones, but needs a `SA_CHECK_EVERY=1` stress run. |
| 6b | [x] | Tight-budget instances (CF tests scoring 25–32, F-14): soft budget penalty or other ideas, behind macros. Result: no gain; local tight families are window-optimal (F-17), at the constrained cost minimum, and near-converged even when the budget binds (F-19). Soft budget dropped (IR-6), DP polish parked (IR-5). | Opus / xhigh | Changes how the budget constraint is handled in SA (IM-2): ask the user before promoting. |
| 7 | [x] | **Micro-optimization pass** (result: the libm `log1p`/`exp` calls were half the SA time → 1.9× (E-26); the packed S/R matrix −7% (E-25); divisions, O3 and `vector` → static array did nothing (E-27, E-28); incremental `curF` inconclusive under load (E-37); RNG consolidation not tried, worth ≤ +0.5 on the E-24 curve): check whether per-line / per-function optimizations raise SA iterations/s enough to matter: `vector` → C-style / `static` arrays, S and R interleaved in one array (one cache line per edge lookup), cheaper RNG/`exp` in the Metropolis test, avoiding the `best = cur.perm` copy on every new best, hoisting bounds and `N` into locals, `int` vs `ll` prefix sums. Add a deterministic fixed-iteration mode (`-DFIXED_ITERS`) so a refactor can be checked for byte-identical output, measure it/s per change, and keep only changes that pay. | Opus / high (`solver-dev`) | Touches the hot loop in `main.cpp`: output must stay identical. The it/s gain only turns into points where E-19 shows headroom (random, edge). |
| 8a | [x] | Annealing schedule: T_end/T0 1e-3 → 3e-2 (the run froze for its last half, E-33) | Opus / xhigh | Found from a best-f trace; screened with `sweep.py`, confirmed with a pinned timed A/B. |
| 9a | [x] | **Speed pass 2.** Result: **×0.853 time, +17–19% iterations** in timed runs (E-43, E-44, E-46): RNG fields carved from one draw (2 `next()` calls per iteration instead of ≈ 8) and position-indexed interval slack; incremental `curF`, `uint16_t` candidate lists and CSR adjacency did not pay (E-45). At its measured iteration gain it is +1.21 on 95 tests × 2 seeds vs M8a (E-48). CF rewards iterations about twice as much as our bench (E-39), so re-try the hot-loop savings: (1) incremental `curF += df`, exact `fOf` only when the state may beat the best (≤ 3%, E-37 was inconclusive under load); (2) draw several random numbers from one `FastRng::next()` call in `sampleAny` / `sampleLen` / `sampleTargeted`; (3) cheaper candidate-move sampling (fewer dependent loads). Check each with `tools/speed.py` (pinned, FIXED_ITERS) on a **quiet machine** (check CPU load first, F-20); keep only changes that pay; then a fixed-iteration screen and a pinned timed A/B. Expected ≈ +1–3 on CF. | Opus / high (`solver-dev`, worktree) | Hot-loop code in `main.cpp`; RNG changes alter outputs, so they are judged by screens, not byte identity. |
| 9b | [x] | **Tune for CF-like compute and add a CF-like bench set.** Result: `tests/large/` added (IM-33); every variant is below the defaults at 32M iterations, so they hold (E-41). 32M → 64M gains sit mostly in random (E-40). (1) Re-screen T_end/T0, `TGT_PCT_V`, the block-length mix and `SWAP_PCT_V` with `sweep.py --iters 32000000` (about half our iterations, like a slower or loaded judge, F-21) and check the current defaults are still best there. (2) Add a `tests/large/` set weighted to the CF gainers: N = 500 random, edge, risk and conflict, several seeds each (generated with `tools/gen.py`, same style as `make_tests.py`), and include it in screens via `--files`. | Sonnet / medium (`bench-runner`) | Mechanical sweeps and test generation. Can run in parallel with 9a, since `sweep.py` is load-independent. |
| 9c | [x] | **Restart on stagnation.** Result: shipped (IM-36), but worth only +0.025 on 95 tests: every stagnating instance returns to the same attractor, from the start order or from a random walk off the best (E-42, E-47). If the best f has not improved for ≈ 25% of the run, restart the SA from a fresh randomized order (randomized Smith/EDF start or a heavy perturbation of the best) for the remaining time and keep the better result. Targets the CF tests that did not move (#12, #13, #20, #25: lowest scorers, E-39). Time-limited instances never stagnate, so they should be unaffected. Locally, measurable only on the few tight tests whose seeds disagree (mixed_n500_s1001, heavy_n500_s1002/1004, F-17), so it is partly a blind bet. Ship only if neutral-or-better on the screens. | Opus / high | New control flow in `anneal`; the restart state must stay valid (`SA_CHECK_EVERY=1` stress run). |
| 9d | ~~[ ]~~ | **Dropped by the user (U-10): too risky.** ~~Stop on CPU time instead of wall time.~~ CF reports CPU time and sometimes gives us only 55–90% of a core (#6: 2531 ms, F-21). Stopping at ≈ 4.5 s of process CPU time (`GetProcessTimes` from `windows.h` under `#ifdef _WIN32`, with a wall-clock cap) would give those tests up to ≈ 80% more iterations. Risk: an unknown CF wall-clock limit means TLE = 0 points on that test. | Opus / high | Hard rule "stop at about 4.5 s" (CLAUDE.md, IM-11) changes; needs the user's decision on the risk. |
| 9e | [x] | **Done (U-12): the user chose to raise the limit after M9.** Verified in E-50: the solver stops at 4.7002 s; all 95 tests valid. Raise TIME_LIMIT 4.5 → 4.7 s. ≈ +4% iterations, worth ≈ +0.3 points. Max CF time so far is 4515 ms against the 5 s limit, so TLE risk is small but not zero. | Haiku / low (one constant) | Trivial edit; the decision is the risk trade-off. |
| 9f | [x] | **Generator check.** Result: rejected (E-52, IR-9). At equal iterations the M9a sampler is not worse than M8a's (+0.43), and splitmix64 / folded xorshift64* are within noise (+0.22 / +0.12, mixed by family). So E-51's hypothesis (2) is out: CF tests look converged at M8a's budget. | Opus / xhigh (main session) | Screens only; no code kept. |
| 10a | [x] | **Cost-flat / unconstrained test family.** Result (IM-39, E-56): `gen.py` families `free` (3 sub-cases: O = 0 / small O / B = 50·Cost) and `light` (cost-flat with sparse precedence and 10% narrow intervals), `make_tests.py --set free` → `tests/free/` (10 tests). `free` reproduces F-23 (the polish finds moves on all 7 tests; T_end/T0 1e-2 gives +2.02 on free and +0.82 on atsp). `light` is already a local optimum and a cooler end loses up to −0.94 there, so it serves as a "must stay neutral" check. Add `gen.py --family free`: Cost (nearly) the same for every order (O = 0 or a B so loose that Cost/B barely moves), no or few precedence edges, mostly full intervals, S/R as in random. Optionally also `light`: sparse precedence, ≤ 10% narrow intervals. Put 6–10 N = 300–500 tests in `tests/large/` (or a new `--set free`) so screens see the regime. Keep `tools/make_diag.py` for the extreme cases. Why: F-23 regime, absent from every local set. | Sonnet / medium (`bench-runner`) | Generator plumbing. The validity-by-construction rules (IM-8) are unchanged. |
| 10b | [x] | **End-game polish.** Result (IM-40, E-57, E-58): fixed-iteration screen +2.20 on 108 tests (free +1.28, atsp +0.88, every other family 0.00, no test/seed pair worse), stress clean. CF 889.961 (+0.147 vs M9e, noise). Promoted as the current best (`bin/submit_m10b.cpp`); the CF run replaced the quiet-machine timed A/B. After SA, run a greedy best-gain descent on the best order with segment exchange where two of the three new edges are candidate edges (the E-54 neighborhood, all three pairings), plus the position swap with a candidate edge. Use exact O(1) Δ from `CostLS` / `SAState`, the existing validity checks, and Cost ≤ B; stop at the time limit. Reserve ≈ 20–40 ms at N = 500 (measure it). Then `fullEval` as always. Evidence: +0.71–0.84% on cost-flat N = 500, and 0 improving moves on all 27 constrained N = 500 tests, so it should be neutral elsewhere apart from the reserve (≈ 0.5–1% of iterations). Screen on 10a's family plus the 95-test set, stress check, pinned timed A/B. | Opus / high (`solver-dev`) | Correctness-critical deltas and validity in `main.cpp`. |
| 10c | parked | **Parked after research round 3:** F-25 shows no cost-flat regime on CF, and E-61 shows a cooler end losing elsewhere. **Per-instance end temperature.** Choose T_end/T0 between 3e-2 and ≈ 1e-3 per instance with a rule that tells the regimes apart. Candidates: (1) the uphill acceptance rate or the share of improving moves in a short pilot at the end temperature; (2) two short pilot anneals compared on f; (3) a modified-Lam schedule (target acceptance rate) for the last phase only. Evidence: E-55, where a global change is +0.8 on cost-flat tests and −0.5 to −0.8 on tune. Ship only if the 95-test screen is neutral and 10a's family gains. | Opus / xhigh | Schedule redesign that affects every test: ask the user before promoting. |
| 10d | → 11e | **Folded into 11e**, the constraint-aware version. **Assignment + patching start.** Hungarian algorithm (O(N³), ≈ 0.05–0.2 s at N = 500, to measure) on W = S − λR with precedence-reversed edges forbidden, then Karp patching. If the order passes `fullEval` (intervals, precedence, budget), use it as the SA start with a low T0, or keep it as best-so-far and anneal from the usual start. Skip it when the instance is constrained (cheap test: share of full intervals and M). Evidence: +0.5–1.7% over SA on cost-flat, unconstrained instances, but invalid on every constrained local test (E-53). | Opus / high | New construction plus time budgeting. Output still gated by `fullEval`. |
| 10e | parked | **Parked after research round 3** (depends on 10d / 11e). *(Speculative)* **Reduced-cost candidate lists.** Rank candidate successors and predecessors by the assignment reduced cost W_ij − u_i − v_j (from 10d's duals) instead of raw W, like LKH's α-nearness. Screen on free + constrained. Candidate-list tweaks were neutral before (E-31, E-38), so only worth trying if 10d is in. | Opus / high | Sampler change only, but it needs 10d's Hungarian. |
| 10f | [x] | **CF probe (user decision).** Result (E-58, F-25): the user submitted 10b: 889.961, +0.147 vs M9e, within noise. No CF signature of the regime, so 10c–10e are not recommended (the user decides). After 10b (and 10c / 10d if they pass), the user decides whether to submit. A change of ≥ 2 points would show cost-flat, unconstrained tests in the CF set (F-22: SD of a total difference ≈ 0.7). No change means M10 has nothing more to give on CF, and further work should go elsewhere. Only the last positive submission counts, so submit only versions that are at least neutral locally. | — (user) | Submission decision. |
| 11a | [x] | **Result (IM-42, E-67):** `tests/plant` (33 tests, 11 families) and gap% reporting in bench/sweep are in; the M10b baseline is -2.66% mean gap (narrow-interval families -6 to -7%, precedence-only -3.6%, mixed/medium about -0.5%). **Planted-reference test set `tests/plant`** (research round 3, F-27). Add `tools/make_plant.py`, built from `tools/r3/` (IM-41). For seeds 1–4 at N = 500 plus 2 at N = 300, use two bases: asymflat (O = 0) and a cost base (O random, B = 1.02·Cost(P)). Use two references P: assignment + patching (`ap_patch.py`) and a boosted path (A = 80). Constraint modes: none, light, iv05, iv25, preconly, medium, mixed. Write `X.in` and the reference order `X.ans`, ≈ 30 tests. `bench.py` and `sweep.py` report the gap to the reference per test and per family, as 100·(points/ref − 1). Keep the set out of the tune/holdout totals. | Sonnet / medium (`bench-runner`) | Generator and tooling plumbing. The scripts and the planting rule already exist (IM-41); scipy is already used by `ap_patch.py`. |
| 11b | [x] | **Result (F-30, E-68 to E-71, IM-43):** the gap is structural, and the next step is 11d. Constraints invalidate 66–99% of the block moves that pass Metropolis. 1% narrow agents already cost ≈ 3.5%. 10× iterations close only ≈ 20% of the gap. An unconstrained order repaired onto the pins beats the hard SA, which can't improve it. Narrow agents are crossed all the time, so they are not walls: the long block moves are what is lost. 11c is deferred until 11d is measured. **Diagnose the gap on `tests/plant`.** (1) Count SA rejections by cause (interval, precedence, budget) per move type. (2) Measure how the gap grows with the share of narrow agents (0, 1, 2, 5, 10, 25%) and with precedence density. (3) Check whether narrow agents act as walls: after the first part of the run, do free agents stop crossing them? The result decides between 11c and 11d (or both). | Opus / xhigh (main session) | Open-ended diagnosis from LOCAL-build stats. |
| 11c | [x] | **Result: rejected (IM-46, E-77 to E-79, F-33, IR-15).** Behind `PT` (default 0). Correct (21-test identity, 93-instance stress with brute checks), but the best variant only moves the plant mean gap from −2.66% to −2.57%, the narrow families stay within ±0.3 pp, and the O(range) cost loses the timed A/B (plant −1.5, tune −1.0). Random-pin set `tests/plantr` added (IM-45, E-76). **Moves that pass pinned agents, with hard constraints kept.** A "pin-transparent" block exchange: on the range [i..k], agents whose interval can't take the shift stay in place, and the exchange runs on the other agents. ΔCost comes from the pairs whose order flips (O(range) scan). ΔG/ΔE come from the block boundaries plus both edges of every agent skipped over. Validity is checked as now on the moved agents, plus precedence across the skipped ones. Use it where a plain block exchange in the range would hit a narrow agent, and in the candidate moves. Screen on `tests/plant`, the 95-test set and free; stress with `SA_CHECK_EVERY=1`. | Opus / high (`solver-dev`) | New incremental deltas that must match `fullEval`. |
| 11d | [x] | **Result: not promoted (IM-44, E-72 to E-75, F-31, IR-14).** Implemented behind `SOFT` (default 0, byte-identical to M10b). Best variant: plant mean gap −2.55% vs −2.66%. Every variant loses −0.9 to −6.1 on the 95-test set + free. The soft loop is 1.4–4.4× slower per iteration. A nearly unconstrained soft state is −2.5% on iv05 but ends at −6.6% once fitted to the pins (F-31). The code is parked on branch `m11d-soft` (U-14), since `main.cpp` must stay under CF's 65,535-character limit (F-32). **Soft intervals and precedence. Approved by the user (U-13); this changes IM-2.** Allow interval and precedence violations at a penalty μ·(Σ distance outside [l, r] + number of violated edges), with μ ramped so the state is feasible well before the end. The budget stays hard. Keep the best fully feasible state; the final order passes `fullEval` as always. ΔPenalty for block exchange and swap is O(\|A\|+\|B\|), the same scans as `valid`. Many contest SAs handle constraints this way, and if CF tests carry narrow intervals, this is the simplest explanation of F-26. Prototype after 11b and compare with 11c on `tests/plant`. | Opus / high (`solver-dev`) | Changes how SA handles constraints (IM-2, approved in U-13). Correctness-critical penalty deltas and feasibility tracking. |
| 11e | [ ] | **Constraint-aware start and restarts** (absorbs 10d). The SA started from the planted order stays there (E-63), so a better basin is worth a lot where constraints trap the search. Build a valid start from the assignment solution: forbid arcs that break precedence, patch, repair feasibility (EDF-style insertion of the pinned and precedence-bound agents), then repair cost. Anneal from the better of this start and the current one, or split the run between them. | Opus / high | New construction plus time budgeting. Output is still gated by `fullEval`. |
| 11f | [ ] | **CF submission** of the first variant that closes ≥ ⅓ of the `tests/plant` gap and stays neutral (≥ −0.5) on the 95-test set and free. The user decides. A gain of ≥ 2 points shows that the regime is in the CF set (F-22). | — (user) | Submission decision. |
| 11g | [x] | **CF information** (user, ≈ 5 min). **Result (F-29):** CF shows only the points per test, with no checker comment. Standings: rank 1 913.013, rank 50 908.322. Refresh the standings again after 11f. (1) Do the CF test details show a checker comment beyond the points (cost, gain, risk)? If so, paste them for M10b: they tell which CF tests are budget-binding, risk-heavy or gain-heavy. (2) Refresh the standings (top score, our rank) before and after 11f. | — (user) | Only the user can see the submission page (F-4). |
| — | — | Doc upkeep: DECISIONS.md rows, ticking boxes, lint fixes | Haiku / low | Mechanical edits. |

Record results and anything tried in DECISIONS.md as you go, including ideas that didn't help.

### Where to start (as of 2026-12-10, after research round 3)

- **Gap:** CF standings show at least 19 contestants at 907.5–912.2, a band 0.5% wide, against our 889.96 (F-26). That is a shared, systematic advantage of ≈ 2.4%. The contest ends 2026-12-22 10:59 UTC, and prizes go to ranks 1–50 (F-28). The first target is rank 50, at 908.322 on 2026-12-10: +18.4 points (+2.1%) from M10b. Rank 1 is 913.013 (F-29).
- **Main finding (F-27, RESEARCH.md §6):** our "converged" evidence only compared the SA with itself. With a known good order planted into the instance, the SA ends 1–9% below it under constraints. It does worst with a few narrow intervals (−6 to −9%) or sparse precedence (−4%), and it misses a moderately strong planted path under mixed intervals (−2.2%). The local families had no reference that could show this.
- **Next:** 11a–11d are done (E-67 to E-79). Both ways around the pins failed: soft constraints (11d, F-31) and moves across fixed pins (11c, F-33). The SA's paths don't fit the pins, and its neighbourhood is not the limit. Open: a reworked 11e (an anchor-aware construction or start that builds the path around the pins), judged on b80-* and `tests/plantr`, not on ap-* gaps (F-31). Or step back: the plant gap is local evidence, and whether CF has this regime is unknown (F-26). The user decides the direction.
- Everything below this point describes the state before round 3.

### State after M10b and its CF probe

- **Current best:** `main.cpp` = M10b (M9e + end-game polish, IM-40; `47d7ca2` = `bin/submit_m10b.cpp`, frozen as `bin/main_best.exe`). CF preliminary **889.961** (E-58, `RESULTS.md`), the same as M8a / M9e within noise. A single submission can't resolve changes below ≈ 1–2 points (F-22). Fixed-iteration reference at 64M, 4 seeds, 108 tests (tune, holdout, large, free, atsp): 4584.077 (E-57: 4581.875 + 2.202).
- **What is known:**
  - On every local family the SA is converged in practice, but only when compared with itself (F-27: against planted references it is 1–9% short under constraints). Its end states are window-optimal (F-17) and local optima for two-candidate segment exchange (E-54). Restarts reach the same attractor (E-42). The RNG is not the problem (E-52).
  - The only measured headroom is the cost-flat, unconstrained regime (F-23): +0.7–1.7% from a polish, a cooler end or an assignment start (E-53 to E-55). `tests/free` now covers it (IM-39), and the polish takes the measured part (IM-40). The CF set shows no sign of it (F-25).
  - Research summary: RESEARCH.md §5.
- **Workflow:** screen with `tools/sweep.py` (deterministic, 22 threads). Confirm with `tools/bench.py --ab bin/main_best.exe --pin 0,2,4,6`. Time refactors with `tools/speed.py` (pinned). The laptop has fast and slow cores (F-18) and is sometimes shared (F-20), so check CPU load before any timing.
- **Next (superseded by round 3, above):** M10a, 10b and 10f are done. The CF probe found no cost-flat regime (F-25), so 10c–10e (per-instance end temperature, assignment start, reduced-cost lists) would mostly help tests CF doesn't have. The user decides whether to stop M10 there. Every local family is converged and so are the CF tests (E-51, E-58); any further gain needs a new idea for the lowest CF tests (#12, #13, #20, #25: ≈ 25–29 points, unchanged since M5b). Open-ended ideation: Opus / xhigh.
