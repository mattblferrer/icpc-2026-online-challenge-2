# Research — prior contests and related problems

Researched 2026-12-10. This summarizes what was found and what it means for PLAN.md. Decisions that follow from it go in DECISIONS.md.

## 1. Previous ICPC Online Challenge (Challenge 1, Aug 14–28 2026, CF 2251)

- **Problem:** edge–cloud collaborative LLM inference scheduling. It's an event-driven scheduler with throughput, TDR and TPOT metrics, which is **structurally unrelated** to 2291A. No algorithm carries over directly.
- **No official editorial was found.** Two top-100 participants published repos with their solutions and process write-ups:
  - **n-dlms/ICPC2026 (56th):**
    - Process: a local judge that validates and scores every output exactly; a test corpus with one "trap" case per known pitfall plus worst-case performance cases; A/B testing against a frozen previous binary; a decision log with rollback notes ("no decision = no code").
    - Main lesson: a reliably valid baseline beats a stronger solver that sometimes fails.
  - **EduardoTostesC (97th):**
    - Process: keep a banked best version, change one mechanism at a time, revert regressions immediately, close hypotheses that keep showing no effect.
    - Main lesson: structural changes gave far bigger gains than tuning constants. Specialist branches must be gated to inputs they were validated on, or they regress elsewhere.
- **A 125th-place participant without AI** used greedy plus Smith/SPT-style ordering (smaller jobs first to minimize average completion time). They also reconstructed hidden tests by making the judge echo data in error messages.
  - **We won't do this.** It's against the spirit of the contest. It's also useless here, because the final tests use fresh seeds (4 siblings per preliminary test).

## 2. Older Huawei challenges: winners' lessons (via n-dlms' compilation; secondhand, unverified)

| Contest | Takeaway |
| --- | --- |
| 2023 Online Challenge (CF 1885) | FakePsyho (10th): SA directly on the output state with 6 move types and incremental evaluation. gleb.astashkin (7th): abort check at 1.5 s of a 2 s limit. Degalat57: a **simplified score model** gave a false rank-1 lead that collapsed to about 100th on the full tests. |
| 2022 Online Challenge | qwerty787788: "smart" ideas lost to the day-1 greedy. eulerscheZahl: hard-constraint prefilter, then switches to a faster approximate scorer near the time limit. |
| 2025 Winter Challenge (CF 2177) | eulerscheZahl: two TLEs dropped him from 15th to 52nd. Falls back to a simpler valid answer after a mutation budget. |
| 2026 Huawei LLM-scheduling | About a third of one top competitor's archived versions died on timeouts. Their fix: count work units, use the clock only as an emergency brake, keep a 10–20% margin. |

**Common themes:** a greedy valid incumbent first; score-model fidelity; a conservative time margin; A/B against a frozen binary; distrust public-test-only gains.

## 3. Literature: what 2291A actually is

2291A combines two classic problems:

1. **Sequential Ordering Problem (SOP)**, also called precedence-constrained asymmetric TSP-path: the G and E terms plus the precedence constraints. The position intervals add a TSP-with-time-windows flavor.
2. **Single-machine total weighted completion time** (1‖ΣwC): the Cost term. Smith's rule is optimal without constraints, and precedence makes it NP-hard.

Relevant findings:

- **SOP-3-exchange** (Gambardella & Dorigo 2000) is the standard SOP local search. It is a **path-preserving 3-opt**: two adjacent blocks swap places, and **no segment is reversed**. That matters because reversal breaks asymmetric costs and precedence. Precedence is checked incrementally by extending one block one node at a time and labeling the nodes that become forbidden.
- **Skinderowicz** (arXiv 1705.01076) adds SA-style acceptance to SOP-3-exchange inside Ant Colony System. It reports best-known or improved results on 41 of 48 SOP benchmarks. SA on top of the block-exchange neighborhood is a proven combination.
- **Single-machine scheduling with setups:** ILS and SA studies find that **variable-length block insertion** beats single-job insertion and 2-block insertion.

### Key consequence: the block-exchange move fits 2291A's cost term well

Swap adjacent blocks A = π[i..j] and B = π[j+1..k]:

- Relative order is unchanged for pairs inside each block and for pairs with outside agents. Only the A×B cross pairs flip, so
  **ΔCost = ΣO(B)·Σpin(A) − ΣO(A)·Σpin(B)**, which is **O(1)** with prefix sums of O and pin over positions.
- ΔG and ΔE change only 3 edges (π[i−1]→π[i], π[j]→π[j+1], π[k]→π[k+1]), so they are **O(1)** too.
- Validity: no precedence edge a→b with a ∈ A, b ∈ B. Elements of A shift by +|B| and elements of B by −|A|, so each must still fit its [l, r]. This costs O(|A|+|B|) per move, or can be checked incrementally SOP-3-exchange style when one block grows a node at a time.
- **It covers the other moves:** adjacent swap is |A| = |B| = 1, insert is one block of size 1, and or-opt is one block of size 2–3.

## 4. Recommended plan changes (approved and applied 2026-12-10: IM-10, IM-11, IM-12, IR-1, IR-2)

1. **Make block exchange the main SA move.** It replaces the separate adjacent-swap, insert and or-opt moves, and has O(1) Δf plus an O(len) validity check. Keep the non-adjacent position swap as a secondary move. Don't add 2-opt reversal at all.
2. **Time control:** check the clock every 256 iterations or so and stop at about 4.5 s. Keep the validated best order from the start (the EDF + repair order) so something valid can always be printed.
3. **Test bench hygiene:** keep a held-out seed set that is never used for tuning. Promote a change only if it is valid on 100% of cases, never drops any family noticeably, and improves the total. A/B against a frozen copy of the previous binary in `bin/`.
4. **No test probing** or per-test fingerprinting: the final tests are fresh seeds, and it's against the spirit of the contest.
5. **Score fidelity:** never optimize a simplified objective. f must stay the exact log-score, which IM-1 already requires.

## 5. Round 2 (2026-12-10, after M9e): where is the remaining headroom?

**Question.** M9e ran ≈ 1.3× M8a's iterations on CF and scored exactly the same (E-51). Locally, 2× iterations still gain on random, edge and conflict (E-40). E-52 rules out the RNG change as the reason. So either the CF tests are converged for our SA, or our local families miss a regime that the CF tests contain.

### 5.1 Local diagnostics (E-52 to E-55, F-23, F-24; tools in IM-38)

- **Constrained instances (all local families):** the SA end state is a local optimum for a stronger neighborhood: segment exchange where two of the three new edges come from the candidate lists. That held on 27 of 27 N = 500 tests (E-54). Together with F-17 (window-optimal up to L = 14) and E-42 (restarts reach the same attractor), local search around the SA result has nothing left to find on these families.
- **Cost-flat, unconstrained instances (O = 0, no precedence, full intervals):** a different picture (F-23). Here:
  - the SA ends 0.7–0.8% below a local optimum (E-54);
  - its end temperature is too hot (T_end/T0 1e-3 gives +0.83%, E-55);
  - a simple assignment + patching construction beats it by +1.0–1.7% (E-53).
  
  The SA cannot improve the patched order even at a low start temperature, and 4× iterations give only +0.05–0.37%. The gap needs *both* conditions: with the cost term or the constraints kept, the SA converges and a cooler end hurts.
- **CF signature (F-24):** CF's run-to-run noise (≈ 0.28% per run) looks like our random and edge families, but its iteration gain (≈ 0) does not. Every CF test gained or stayed equal when M8a made the end hotter, which argues against many CF tests being cost-flat and unconstrained. Whether *some* are is unknown. The statement promises "controlled families in which each of these three order-dependent terms matters", and a gain-only family without constraints would be one.

### 5.2 Literature and practice

- **Random asymmetric TSP is a patching problem, not a local-search problem.** In the DIMACS ATSP experiments (Cirasella, Johnson, McGeoch, Zhang, ALENEX 2001; Johnson et al., the ATSP chapter of *The TSP and Its Variations*), no algorithm dominated across instance classes. The best tours came from Zhang's assignment-based truncated branch-and-bound / patching or from an iterated Kanellakis–Papadimitriou local search, and plain 3-opt-style local search was weaker on random-matrix instances. This matches E-53: on random S, the assignment solution is nearly a path already, and 3-edge moves can't reach that structure. Each improving edge forces in a random edge elsewhere.
- **Candidate sets.** LKH's α-nearness candidates beat nearest-neighbor lists. For an ATSP the natural analogue is the reduced cost from the assignment problem (W_ij − u_i − v_j). LKH-3 handles SOP and TSPTW directly. Together with ACS + SA on SOP-3-exchange (Skinderowicz) it holds most SOPLIB best-known solutions. A 2023 hybrid runs parallel branch-and-bound alongside LKH for SOP.
- **Tree search for SOP (Libralesso et al.).** Iterative beam search (width 1, 2, 4, …) with *prefix equivalence* (same set and same last node: keep the better prefix) found new best-known solutions on 6 of 7 open SOPLIB instances within 600 s. It is strongest at dense precedence and fails at 1% density, where pruning is weak. In 2291A the cost of a prefix depends on its order, but the context it leaves for the suffix depends only on its set, so the same dominance is exact for the linearized f.
- **Annealing schedule practice.**
  - Exponential cooling with T_end low enough that worsening moves are no longer accepted at the end. "Below 0.01" in normalized units (Minaiev's notes); otherwise the run's end is wasted.
  - Several short runs can beat one long run on small instances, but this has to be checked per problem (for us it didn't help: E-42, E-36).
  - Adaptive schedules such as the *modified Lam* schedule steer the temperature to a target acceptance rate (≈ 1.0 → 0.44 over the first 15%, hold to 65%, then → 0). That is one way to get a per-instance end temperature. It is reported to be sensitive to the cost scale and slow to settle.
- **Parallel tempering** was more consistent than SA on TSP in one study, but not clearly better than a tuned SA. With one core, the replicas would split our iterations (parked, IR-11).
- **Contest practice.** SA and beam search are the two core techniques (Psyho). Problem-specific construction often matters more than SA tuning.

### 5.3 Ideas and verdicts

| Idea | Evidence | Verdict |
| --- | --- | --- |
| Cost-flat / unconstrained test family | F-23: the regime exists and is absent from every local set | **Do first** (PLAN 10a): needed to measure anything below |
| End-game polish: two-candidate segment exchange after SA | +0.71–0.84% on cost-flat N = 500, 0 moves on every constrained test (E-54); costs milliseconds | **Plausible, low risk** (PLAN 10b) |
| Per-instance end temperature (acceptance-rate rule, pilot, or modified Lam) | E-55: +0.8% where cost is flat and unconstrained, −0.5 to −0.8 on tune if applied globally | **Plausible, needs a reliable regime test** (PLAN 10c) |
| Assignment + patching start (Hungarian O(N³) + Karp patching) | +0.5–1.7% over SA on cost-flat, unconstrained instances (E-53); invalid on every constrained local test | **Plausible for that regime only** (PLAN 10d) |
| Assignment reduced-cost candidate lists (α-nearness analogue) | Literature (LKH); candidate tweaks were neutral on constrained families (E-31, E-38) | **Speculative** (PLAN 10e) |
| Different RNG | E-52: no per-iteration gain | Rejected (IR-9) |
| Globally cooler end | E-55: −0.5 to −0.8 on tune | Rejected (IR-10) |
| Parallel tempering | One core; same attractor (E-42); no clear win in the literature | Parked (IR-11) |
| Beam search with prefix dominance | Tight families already window-optimal (F-17, E-54); large component | Parked (IR-12) |

**Bottom line.** On constrained instances like our local families the SA looks converged, both to its own neighborhoods and to the stronger ones tried here. The only measurable headroom is in the cost-flat, unconstrained regime, which the CF preliminary set may or may not contain. M10 targets that regime with changes that cost nothing elsewhere (10b), or that can be gated per instance (10c, 10d). A CF submission of 10b can then show whether the regime is there (PLAN 10f).

*Round 3 (§6) shows that this bottom line rested on comparisons of the SA with itself.*

## 6. Round 3 (2026-12-10, after M10b): why are we 2.4% behind?

**Question.** M10 changed nothing on CF (889.961, E-58). Is the remaining gap real, and where is it?

### 6.1 The gap is real and shared (F-26)

- A web search found a snapshot of the CF standings on the CLIST mirror: 912.23, 911.61 and 911.46 at the top, and 907.56 in 19th place. We are at 889.96.
- At least 19 contestants sit in a band 0.5% wide, 2.0–2.5% above us. That is not noise (the SD of a total is ≈ 0.7, F-22), so they share an advantage we lack.
- The contest runs until 2026-12-22 10:59 UTC.
- I found no public discussion of the problem.
- One GitHub repository from another participant appears to contain the statement. **I deliberately did not open it**: reading another contestant's material during an individual contest is off limits.
- The automated fetch of the CF announcement was blocked, so the user pasted it afterwards (`files/announcement.md`, F-28). It confirms the dates and that AI tools are allowed, and gives prizes to the top 50. It has no generator details and states no submission limit.

### 6.2 Hypotheses that failed

| Hypothesis | Test | Result |
| --- | --- | --- |
| CF matrices are (near-)symmetric, so 2-opt matters | E-59: reversal moves started from our output, on symmetric, geometric and near-symmetric instances | +0.48% only when exactly symmetric and cost-flat; otherwise 0 (IR-13) |
| The start order traps the SA in a worse basin | E-60: SA from the planted π\* vs our start, 20 tight/large tests | Same level from both starts |
| Wide cost scales make T0 (and so the end temperature) too hot for the edge terms | E-61: `gen_cs.py`, T_end/T0 1e-2 to 1e-3 | Cooler is worse (−1.2 to −2.3 on 10 tests) |
| Dense precedence with wide intervals is a regime we never tested | E-62: `gen_dag.py` | CF-like scores (18–31) but converged by self-reference: spread ≤ 0.6%, 10× time +0.3% |

### 6.3 The finding: planted references expose 1–9% gaps under constraints (F-27)

Every convergence test so far compared the SA with itself: more time, restarts, other starts, window DP, and a polish over its own candidate lists. A basin the SA never reaches is invisible to all of them. The only outside reference we had was E-53 on unconstrained instances, where assignment + patching beat the SA by 1–1.7% and more time did not close the gap.

**Test (E-63).** Take a near-optimal order P (assignment + patching on random S/R), and add constraints that P satisfies (`tools/r3/plant.py`). P is then a valid order of known quality.

| Constraints around P (cost-flat, N = 500, 2 instances × 2 seeds) | SA vs P |
| --- | --- |
| none | −1.0 / −1.3% |
| sparse precedence only (M = N/2, local) | −3.8 / −4.1% |
| 5% of agents with narrow intervals (width ≤ 6), nothing else | −6.3 / −7.5% |
| 10% narrow (light intervals), nothing else | −7.9 / −8.2% |
| 25% narrow, nothing else | −7.9 / −8.7% |
| light (precedence + 10% narrow) | −8.7 / −8.7% |
| medium (M = N, intervals ±N/6) | −0.7 to −1.8% |
| mixed (M = 2N, 15% exact, 15% ±3) | 0 to −0.5% |
| dense (M = 5000) | 0 (the order is forced) |

What the results show:

- The SA started from P stays at P, so the planted solution is a stable optimum that the SA's own run never finds.
- Its output shares only ≈ 100 of 499 edges with P.
- Its free agents sit in the wrong compartments between narrow-interval agents.
- **Planted π\* with a moderately strong path (E-65).** S on the path is ~ U(80, 100) among uniform noise, with the mixed constraint pattern of our mixed and edge families. The SA lands 2.2% below π\*, on both seeds.
- **Pins around a random order (E-64).** 5% narrow agents cost the SA 5% against its own unconstrained result, and 25% cost 10%. It scores the same whether or not the pins fit a near-optimal path. The true optimum there is unknown: quick scratch references were too weak to decide (E-66).

**Mechanism (hypothesis, PLAN 11b).**

- An agent with a narrow interval can't shift, so no block exchange can carry other agents across it (F-10). Only the position swap can, and it moves agents 1-for-1 between compartments.
- Sparse precedence similarly makes most targeted block moves invalid.
- So the SA's distribution of agents among compartments is fixed early, and the later search can only polish it.
- A typical contest SA with soft (penalized) constraints would not have this wall. That is a plausible reason why many contestants are ahead, **if** the CF tests carry narrow intervals or precedence, which most generator designs would include ("every agent has an allowed interval").

### 6.4 Literature notes

- **Partition crossover for the ATSP (GAPX; Tinós, Whitley, Ochoa, GECCO 2014).** It recombines two local optima into the best of 2^k offspring in O(N), and it tunnels between optima. It would need a constraint- and cost-aware version, so it is parked until 11b says whether the problem is reachability (11c, 11d) or recombination.
- **EAX GA for the ATSP (Nagata & Soler 2012).** The strongest known ATSP heuristic, but too heavy for 5 s with our constraints.

### 6.5 Ideas and verdicts

| Idea | Evidence | Verdict |
| --- | --- | --- |
| Planted-reference bench `tests/plant` | F-27: the only local measure that sees the gap | **Do first** (PLAN 11a) |
| Moves that pass pinned agents (hard constraints kept) | E-63/E-64: narrow intervals cost most; F-10 | **Plausible** (11c) |
| Soft intervals and precedence (penalty) | Common in contest SAs; would remove the wall | **Plausible; approved by the user** (11d, U-13, changes IM-2) |
| Constraint-aware assignment start | SA from P stays at P (E-63); 10d's AP start was invalid on constrained tests | **Plausible** (11e) |
| Ask for CF checker comments (cost / gain / risk per test) | Would show which CF tests are budget-, risk- or gain-limited | Done: CF shows points only (F-29) |
| 2-opt reversal | E-59 | Rejected (IR-13) |
| Cooler end with wide cost scales | E-61 | Rejected (IR-10) |
| Partition crossover (GAPX) | Literature only | Parked |

**Bottom line.** The SA is not near-optimal under constraints. It only looked converged because every check compared it with itself. With a planted reference it falls 4–9% short when a few agents have narrow intervals or there is sparse precedence. That is the most likely place for the 2.4% the top cluster has over us. M11 builds the reference bench first, then tests moves that pass pinned agents, soft constraints and a constraint-aware start against it.

## 7. Round 4 (2026-12-13, after M22): where else to look

**Question.** Six milestones in a row failed (M16, M18 to M22). Five of them tried to give the priced beam better per-state information, or feedback from a finished order. Is anything left outside that line?

### 7.1 Where we stand

- M17 scores 911.08 and is the final submission. Rank 50 is 912.0 (+0.10%), rank 1 is 914.7 (+0.40%) (F-73). The preliminary rank-50 line is probably 1 to 2 points above the typical run of the contestants near it (F-75).
- On CF, 22 of 25 tests take the wide beam (F-45). 7 to 10 tests give the same score in every version (F-74). The other ≈ 15 tests (≈ 540 points) carry the gap: ≈ +0.67% there, if rank 1 matches us elsewhere.
- Still moving: #10 (+0.41 since M13i) and #23 (+0.31), then #15, #14, #2 and #4. #6 swings by ≈ 1 point between runs, and #19's best run (M9) is +0.37 above today's.
- For scale, one width doubling is worth ≈ +0.10% (+0.07% at 64k to 128k, E-152), so +0.67% is ≈ 100× our width, and speed doesn't buy it (F-64). The top's orders come from a different construction or search, or from a test structure we don't model.

### 7.2 Where we fall short

1. **The final orders are local optima for every neighbourhood we know.**
   - Already known: window DP up to 14 (F-17, F-41), two-candidate segment exchange (E-54), swaps, block exchange and end rebuilds (E-145).
   - New this round (E-196, F-79): exact multi-way reassignment of up to 128 non-adjacent agents, or 32 equal-length segments, to each other's slots, with every other agent kept in place. It found 0 improvements on 28 final orders. Moving one agent breaks two arcs worth 85 to 95 of 100, and the slots it could move to offer only random arcs.
   - Two good orders share only a third of their arcs (E-143). The landscape is glassy: many optima of similar value, far apart. Improvements have to come from the construction.
2. **The beam's guidance is exhausted along the line we've followed.**
   - The score barely separates states (F-58).
   - The missing information is specific to each state, and it costs more than the width it would replace (F-76).
   - Better predictors still lost inside the beam (F-71).
   - Feedback from a finished order failed in three forms (F-78).
   - Every idea since 13q took its information from the relaxed paths.
3. **The cost model was never a source of per-state signal.**
   - How the beam prices the cost: the cost of the unplaced agents among themselves is the first-order Taylor term of the token cost around a reference that is an average over the beam's states (`reference()` in `main.cpp`). The cross term between the prefix and the unplaced agents is exact.
   - What it misses: states whose unplaced sets differ in heavy-O or heavy-pin agents all get the second-order term wrong, and it isn't the same error for each.
   - Size (rough estimate, 20 swapped agents): ≈ 0.006% of f at the edge cost scale, up to ≈ 0.05% with log-uniform O and pin. For comparison, the beam's scores spread by 0.02% and completions by 0.15% (E-153).
   - Relevance to CF: #10 and #23, the CF tests that still move, matched edge or wide-cost families in E-85.
4. **Our test distribution is our own.**
   - Every local family has i.i.d. uniform S and R in thousandths, sometimes with a planted path.
   - Two hints that CF's could differ:
     - Sample 1 has integer S, R with two decimals and Q with one.
     - The statement's story has agent roles (planners, retrievers, coders, reviewers, judges), which a generator could turn into role-structured S and R.
   - We have never generated structured matrices. A regime where our method is weak could be on CF and invisible locally: round 3's self-reference trap, one level up. Probing CF is out (IR-1). Generating such families locally and looking for a regime where our method behaves differently is not.
5. **The judge's CPU share is random.**
   - M17's CPU time per test ranges from 3.0 to 4.6 s against a 4.7 s wall-clock stop, and one test can vary by 3 s between runs (#18 got 1.4 s in M13j).
   - That is load on the judge: about 10% of compute is lost on average. There is nothing to fix (U-10), but it adds noise to every CF comparison (F-22).

### 7.3 Literature notes

- **The token cost is a minimum-latency (traveling repairman) cost.**
  - The agent at position k pays pin · (L0 + Σ of the earlier O): weighted start times, with travel time O_u from u to any agent.
  - The strongest heuristic for the minimum-latency problem is GILS-RVND (Silva et al. 2012). It evaluates moves in O(1) by concatenating subsequences, and with time windows the concatenation carries feasibility too.
  - Our SA already has O(1) Δf, and its window check could become O(1) the same way. But the SA isn't where the gap is (F-69, IR-38).
- **ng-path relaxation** (Baldacci, Mingozzi and Roberti 2011; Roberti and Mingozzi 2014 for the delivery-man problem, whose position-dependent cost is like ours; Bulhões, Sadykov and Uchoa 2017 for minimum latency).
  - A relaxed path may revisit an agent only after it has left the agent's neighbourhood.
  - Our relaxed paths revisit agents at 31% of positions (F-52), and few of those are immediate returns (5.4%, 13k). A memory of each agent's 8 best partners would remove the cycles inside clusters of good partners.
  - Cost: the DP state gains a memory subset (up to 2^8 per node). That rules out repricing every level; a pre-beam correction at most.
- **Two-sided beam search** (Libralesso et al., permutation flowshop, arXiv 2009.05800).
  - Each state grows a prefix and a suffix, and the side to extend is chosen at every level.
  - Our cost, windows and precedence all evaluate exactly on a suffix, because a suffix's T values follow from its set.
  - The end-of-order loss would probably move to the junction rather than vanish: mirrored beams moved it to the start (F-53).
- **Stochastic and diverse beam search** (Kool et al. 2019, Gumbel-top-k; Vijayakumar et al. 2016).
  - The next beam is sampled without replacement instead of taking the top W.
  - This is relevant because our selection is already close to random (F-58), and the lineages collapse to 1 to 8 ancestors 160 levels back (E-152).
- **NRPA and Beam NRPA** (Cazenave and Teytaud) hold best-known results on TSPTW benchmarks, using learned rollout policies. Here a rollout costs ≈ 20 µs at N = 500 (E-191), so 5 s allows ≈ 10^5 of them, far below NRPA's usual budget.
- **Sidney decomposition** (parametric min-cut) gives the structure of 1|prec|ΣwC. Our cost repair already gets within 0.01% of the best known cost (E-187), so there is nothing to gain.
- **Exponential neighbourhoods** (the Sarvanov–Doroshko assignment neighbourhood) were tested this round and found nothing (E-196, IR-45).

### 7.4 Ideas and verdicts

The beam changes take the usual path: a fixed-width lab screen, then the equal-time gate, then a port and a timed A/B.

| # | Idea | For | Against | Cost | Odds | Model / effort |
| --- | --- | --- | --- | --- | --- | --- |
| R1 | **Structure probes.** CF-like variants of our families: (a) sample-1 number formats; (b) role-structured S and R (e.g. 6 roles, S = role matrix + noise, R correlated with S); (c) wide cost scales on tests that still take the beam; (d) intervals of random width around π\*. For each: the beam / SA split, the gain per width doubling (fixed-width lab), and 5 s against 45 s. Look for a steep width slope, a wrong decision or a large gap to the long run. | The only way to look for a CF regime we don't model, without probing | A guess about the generator; a weak regime found locally needn't be on CF | $3–6 | 1 in 4 that something stands out | Sonnet / medium (`bench-runner`) |
| R2 | **Size of the second-order cost term.** For E-153's sampled states: c · (Smith cost of the unplaced set − its first-order part), its spread against the spreads of the beam's score and of completions, by cost scale. It gates B1. | Cheap, and it decides B1 | — | $2–4 | — | Opus / high (`solver-dev`) |
| B1 | **Second-order (Smith) cost term per state.** The unconstrained suffix cost from Smith-rank block sums, as the old `construct()` computed it (`lb`, IM-51), minus its first-order part. O(N/64) per child. | The first per-state signal not taken from the relaxed paths, and it's exact | Small at the edge scale, so only cost-heavy beam tests can gain; F-71 | $6–9 (lab) | 1 in 6; 1 in 3 if R2 shows ≥ 0.03% | Opus / high (`solver-dev`) |
| B2 | **Width (and K) profile over the levels** at equal total work: wider early, wider late, or U-shaped. Never tried: the clock keeps the width near uniform. | Lineages collapse 160 levels back, so width at some levels may be wasted | E-152's width curve is smooth; likely ±0.05%; width doesn't fix the end (F-53) | $3–5 (lab) | 1 in 5 | Opus / high (`solver-dev`) |
| B3 | **Stochastic beam:** admit children by score + σ · Gumbel noise, with σ near the score spread (0.02%). | Keeps more lineages while the score can't tell states apart | Forced diversity lost badly (IR-17); noise also drops good states | $3–5 (lab) | 1 in 8 | Opus / high (`solver-dev`) |
| B4 | **Two-sided beam** (prefix + suffix, side chosen per level) | Both ends built with full choice | Big change; mirrored beams only moved the loss; exact set matching at the junction | $15+ | 1 in 12 | Opus / xhigh (design) |
| B5 | **ng-path pricer** | Removes the cycles that make h optimistic for members of a cluster | 2^\|ng\| blow-up of the state; the missing information is about placed agents, not repeats (F-76) | $15+ | 1 in 15 | Opus / xhigh (design) |
| P1 | Exponential reassignment of agents or segments after the beam | — | E-196: 0 improvements | done | rejected (IR-45) | — |
| P2 | LK-style ejection chains: sequences of 4 to 6 block moves or swaps with losses in between | An order that is optimal for 3-opt can still have deeper improving moves | F-79, F-41, E-145: the gap is global | $6–10 | 1 in 15 | Opus / high |
| P3 | Exact crossover at common prefix-set cut points between the orders we already build (narrow beam, short SA, wide beam), with a 2-state DP over the segments | Free | 0 to 22 cut points per pair (IR-28); the orders share a third of their arcs | $2–4 | 1 in 20 | Opus / high |
| P4 | Polish the top m final beam states instead of only the best | Fits in the 0.3 s end SA | The end SA accepts only 8 to 84 moves on the best order (E-184) | $2–3 | 1 in 12 | Sonnet / medium |
| T1 | Give the 0.3 s end SA to the beam if the SA adds less than ≈ 7% more width would (≈ +0.01%) | A measurement settles it | Tiny either way | $1–2 | — | Sonnet / medium |
| T2 | CPU-time stop, or a 4.8 s stop | +0.03 to +0.13 points | A TLE costs ≈ 36 points (F-49); U-10 | — | Keep rejected | — |

### 7.5 Bottom line

For eight milestones, the beam's score was improved along one line: information from the relaxed paths. That line is exhausted, and nothing we know improves a final order locally (F-79). Three things are left, each a few dollars:

1. Look for a test structure we may be missing (R1).
2. A per-state signal of a different kind, from the cost model (R2, then B1).
3. Two cheap beam knobs that have never been tried (B2, B3).

The bold options (B4, B5) aren't worth starting with 9 days left unless R1, B2 or B3 points at the shape of the construction. M17 stays the final submission until a change clears a timed gate.

## 8. Round 5 (2026-12-20, after M24): risky ideas for the last two days

Standing: best 911.395 (M17r), top 50 ≈ 914.5, rank 1 = 915.5 (F-87). The contest ends 2026-12-22 10:59 UTC.

### 8.1 Findings

- **A whole class of tests never gets the priced beam.** When the budget is nearly binding and the cost scales are wide, the narrow beams die or the lead is too small, and M17 falls back to the SA. Sending those tests to the beam gains 3.5% each, +1.25% over 81 such tests, and costs nothing on 79 older tight tests (F-86, E-206, E-207).
- **CF's noise sits in five tests.** On the other 20, a single submission resolves about 0.1 to 0.15 points (F-85).
- A cost multiplier (E-205) and a width profile (E-208) don't help.

### 8.2 Ideas, ranked

Odds are judgement, for a gain on CF's total.

| # | Idea | Evidence | Upside on CF | Odds | Model / effort |
| --- | --- | --- | --- | --- | --- |
| R5-A | Beam on every tight test: no skip when the narrow beams die, `TTW_HB` off, beam ends 1 s earlier on those tests, SA if it dies, repair if over B | E-206, E-207 | +1 to +3 if #6 and #19 are of this kind; about −1 if #6 is a test where the beam loses | ≈ 1 in 3 | Opus / high |
| R5-B | CF as a paired tuning signal: submit 3 to 5 settings (`PR_T`, orphan weights, `PR_G`) and compare on the 20 stable tests only | F-85 | +0.2 to +0.6 | ≈ 1 in 2 | Sonnet / medium, user submits |
| R5-C | Late checkpoint: near level 375, re-solve prices for the top 1,000 to 2,000 states with their own unplaced sets and keep the best | Own-set prices correlate 0.65 to 0.75 with completions, the beam score 0.1 to 0.2; cost 0.05 to 0.1 ms per pass is an estimate. **Tested 2026-12-20: no gain even with free pricing, and ≈ 3 ms per state (E-213, IR-52)** | +0.5 to +1.5 | ≈ 1 in 6 | Opus / xhigh |
| R5-D | Islands: split the width into 4 to 8 lineages with shared prices and a quota each | None | +0.3 to +1 | ≈ 1 in 8 | Opus / high |
| R5-E | Arc fixing: fix arcs that several narrow priced beams agree on, then run the wide beam on the smaller problem | None | +0.5 to +1 | ≈ 1 in 10 | Opus / high |

Not worth the risk now: multithreading, a later stop or a CPU-time stop (U-10), probing CF for test features (IR-1).

## Sources

- [ICPC Challenge (Challenge 1) announcement](https://codeforces.com/blog/entry/155646)
- [Huawei Challenge August 2026 — some notes](https://codeforces.com/topic/157042/en2)
- [n-dlms/ICPC2026](https://github.com/n-dlms/ICPC2026) (including `docs/06-past-winners.md` and `docs/OPTIMIZATION_PLAYBOOK.md`)
- [EduardoTostesC/icpc-2026-huawei-challenge-solution](https://github.com/EduardoTostesC/icpc-2026-huawei-challenge-solution)
- [Gambardella & Dorigo 2000, ACS + SOP-3-exchange](https://pubsonline.informs.org/doi/fpi/10.1287/ijoc.12.3.237.12636)
- [Skinderowicz, improved ACS for SOP (arXiv 1705.01076)](https://arxiv.org/pdf/1705.01076)
- [Libralesso et al., tree search for SOP (arXiv 1911.12427)](https://arxiv.org/pdf/1911.12427)
- [ILS for single-machine scheduling with sequence-dependent setups](https://research.polyu.edu.hk/en/publications/iterated-local-search-for-single-machine-scheduling-with-sequence/)
- [ILS with variable-length block insertion (arXiv 1501.05882)](https://arxiv.org/pdf/1501.05882v2)
- [Minaiev, notes on simulated annealing](https://bminaiev.github.io/simulated-annealing)
- [Libralesso et al., tree search for SOP (HTML version)](https://ar5iv.arxiv.org/html/1911.12427)
- [Parallel B&B + LKH for SOP (2023)](https://par.nsf.gov/servlets/purl/10463085)
- [Cirasella, Johnson, McGeoch, Zhang: the ATSP, algorithms, instance generators and tests (ALENEX 2001)](https://profiles.wustl.edu/en/publications/the-asymmetric-traveling-salesman-problem-algorithms-instance-gen/)
- [Johnson et al., Experimental analysis of heuristics for the ATSP](https://repository.royalholloway.ac.uk/items/3bad85cf-26b3-ed3c-d331-cf4b1e81f7de/7)
- [Savelsbergh, k-exchange local search with time windows and precedence](https://repub.eur.nl/pub/1485/eur-few-cs-92-05.pdf)
- [Glover, TSP heuristics: ejection chains](https://leeds-faculty.colorado.edu/glover/fred%20pubs/429%20-%20TSP%20-%20problem%20heuristics%20-%20leading%20methods,%20implementations,%20latest%20advances.pdf)
- [Wang, Hyman, Percus, Caflisch: parallel tempering for the TSP](https://www.osti.gov/servlets/purl/960503)
- [Hybrid parallel tempering and SA](https://impact.ornl.gov/en/publications/hybrid-parallel-tempering-and-simulated-annealing-method/)
- [Lam-like annealing schedule (lecture code)](https://www.cs.put.poznan.pl/mkomosinski/lectures/optimization/extras/LamLikeAnnealing.cpp)
- [Variable annealing length and parallelism in SA (modified Lam discussion, arXiv 1709.02877)](https://arxiv.org/abs/1709.02877)
- [Psyho's tips for programming contests](https://adamstelmaszczyk.github.io/2023/09/06/psyhos-tips-for-programming-contests.html)
- Round 3: [CLIST mirror of the CF standings](https://clist.by/standings/icpc-2026-online-challenge-2-powered-by-huawei-72543238/) (search snapshot only)
- Round 3: [CF announcement of the 2026 ICPC Online Challenge 2](https://codeforces.com/blog/entry/159049) (dates from the search snippet; the page itself was not fetched)
- Round 3: [Tinós, Whitley, Ochoa: Generalized asymmetric partition crossover (GAPX), GECCO 2014](https://www.cs.stir.ac.uk/~goc/papers/AsymGPXGECCO2014.pdf)
- Round 3: [Veerapen et al.: tunnelling crossover networks for the ATSP](https://www.cs.stir.ac.uk/~goc/papers/tunnelling-crossover-networks.pdf)
- Round 3: [Nagata & Soler: EAX GA for the asymmetric TSP](https://riunet.upv.es/bitstream/10251/36442/7/Nagata_definitiva.pdf)
- Round 4: [Silva et al.: GILS-RVND for the minimum latency problem (EJOR 2012)](https://luizsatoru.github.io/conteudo/artigos/EJOR2012-Marcos.pdf)
- Round 4: [Santana, Plastino, Rosseti: MDM-GILS-RVND (arXiv 1908.10705)](https://arxiv.org/pdf/1908.10705)
- Round 4: [Bulhões, Sadykov, Uchoa: arc-based ng-path relaxation for minimum latency](https://www.math.u-bordeaux.fr/~rsadykov/papers/BulhoesSadykovUchoa_LOGIS17.pdf)
- Round 4: [Baldacci, Mingozzi, Roberti: new state-space relaxations for the TSPTW](https://pubsonline.informs.org/doi/fpi/10.1287/ijoc.1110.0456)
- Round 4: [Roberti & Mingozzi: dynamic ng-path relaxation for the delivery man problem](https://econpapers.repec.org/RePEc:inm:ortrsc:v:48:y:2014:i:3:p:413-424)
- Round 4: [Libralesso et al.: iterative beam search for the permutation flowshop (two-sided)](https://arxiv.org/pdf/2009.05800)
- Round 4: [Kool, van Hoof, Welling: stochastic beam search, Gumbel-top-k (arXiv 1903.06059)](https://arxiv.org/pdf/1903.06059)
- Round 4: [Vijayakumar et al.: diverse beam search (arXiv 1610.02424)](https://arxiv.org/pdf/1610.02424)
- Round 4: [Cazenave & Teytaud: NRPA for the TSPTW](https://www.lamsade.dauphine.fr/~cazenave/papers/tsptwnrpa.pdf)
- Round 4: [Cazenave: Beam NRPA](https://www.lamsade.dauphine.fr/~cazenave/papers/CazenaveBeam.pdf)
- Round 4: [Correa & Schulz: single-machine scheduling with precedence (Sidney decomposition)](https://www.dii.uchile.cl/~jcorrea/papers/Journals/CS2005.pdf)
- Round 4: [Decompositions, network flows and a precedence-constrained single-machine problem (parametric min-cut)](https://pubsonline.informs.org/doi/fpi/10.1287/opre.51.6.981.24912)
