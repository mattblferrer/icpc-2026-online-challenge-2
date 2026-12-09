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
