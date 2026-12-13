# CLAUDE.md

Heuristic-optimization solution for Codeforces 2291A "Multi-Agent Collaboration Routing" (ICPC 2026 Online Challenge 2).
Output one valid permutation of N ≤ 500 agents that maximizes a score in [0, 100]. 5 s / 256 MB, one instance per test.

- **PLAN.md**: the algorithm and milestones. Follow it and tick milestones as they are done.
- **COST.md**: actual token usage and API cost per milestone and per task.
- **DECISIONS.md**: every decision, established fact and experiment result. **Read it before proposing or trying anything.** Whenever a choice is made, a fact is verified, or an experiment finishes (including failed ones), add a row to the matching section's table. The columns are ID, Date, Title, Description. IDs carry a per-section prefix: U- (user), IM- (implementation), F- (facts), E- (experiments), IR- (rejected ideas). Use the next number for that prefix, and never renumber existing IDs. Don't repeat work it already covers.

## Layout

- `main.cpp`: the solution source. Single file, C++17/20, no non-standard libraries. The file submitted to Codeforces is `submit.cpp` in the top-level folder, made from it by `tools/strip.py` (U-18, IM-52). Regenerate it whenever `main.cpp` changes and include it in commits (U-26).
- `files/local_scorer.cpp`: official scorer. **Never modify.**
- `files/statement.md`, `files/samples/`: problem statement and the two samples (`.in` / `.ans`). `files/announcement.md`: the contest announcement (dates, prizes, AI allowed; F-28).
- `tools/`: instance generator and `bench.py` (Python 3). `tools/r3/`: research-round-3 generators, including `plant.py`, which builds constraints around a known good order so the SA can be measured against a reference (IM-41, F-27).
- `scripts/`: workflow scripts. `cost.py` reports token usage and cost from Claude Code transcripts (see COST.md).
- `RESULTS.md`: every Codeforces submission in one place (totals, per-test points and CPU times, one column per run), pasted by the user (F-14, IM-37).
- `tests/`, `bin/`: generated inputs and binaries. Git-ignored.

## Commands

```sh
g++ -O2 -std=c++17 files/local_scorer.cpp -o bin/local_scorer
g++ -O2 -std=c++17 main.cpp -o bin/main
bin/main < tests/X.in > tests/X.out && bin/local_scorer tests/X.in tests/X.out
bin/main tests/X.out < tests/X.in   # fullEval of a given order, printed to stderr (IM-14)
python tools/make_tests.py                 # (re)generate tests/tune and tests/holdout (deterministic); --set large -> tests/large (15 x N=500, IM-33); --set free -> tests/free (10 cost-flat, unconstrained tests, IM-39)
python tools/gen.py --family mixed --n 300 --seed 7 > tests/X.in
python tools/bench.py                       # bin/main.exe on tests/tune (--set holdout|plant, or explicit files; gap% when X.ans exists)
python tools/bench.py --ab bin/main_best.exe --pin 0,2,4,6   # timed A/B, pinned to the 4 fast Zen 5 cores (F-18)
python tools/iab.py out.json base=bin/a.exe cand=bin/b.exe --files "tests/cw/*.in" --reps 2   # interleaved timed A/B on fast and slow cores; prefer it to bench.py --ab (F-46)
python tools/sweep.py base="" v1="-DFOO=1" --seeds 2   # deterministic parallel screen (FIXED_ITERS, 22 threads, IM-28); --set plant adds gap% rows
python tools/speed.py bin/fx_old.exe bin/fx_new.exe     # time FIXED_ITERS builds, flag output diffs (IM-27)
g++ -O2 -std=c++17 -DTLIM=45 main.cpp -o bin/main_long45.exe   # long-run reference (bench with --timeout 70)
python tools/make_diag.py                   # tests/diag: cost-flat, unconstrained instances (IM-38, F-23)
python tools/make_plant.py                 # tests/plant: 33 planted-reference tests X.in + X.ans; bench.py/sweep.py --set plant report gap% to the reference (IM-42)
python tools/make_plantr.py                # tests/plantr: 15 tests (modes iv05/iv25/light/preconly/mixed x 3 seeds) planted around a RANDOM order, no .ans; sweep.py/bench.py --set plantr report points only (PLAN 11c)
python tools/polish_check.py X.in X.out     # is an order locally optimal for two-candidate segment exchange? (E-54)
python tools/ap_patch.py X.in X.ap          # assignment + patching order (often invalid: check with bin/main X.ap < X.in)
python tools/strip.py                       # main.cpp -> submit.cpp, the file to submit (IM-52); check it compiles before submitting
```

The shell is Windows (Git Bash / PowerShell). Binaries may need `.exe`.

## Hard rules for the solution

- **Stdout must be exactly N integers** and nothing else, because any extra token scores 0. Debug output goes to stderr only (e.g. under `#ifdef LOCAL`).
- **Never output an order you haven't checked.** Check it with `fullEval` against precedence, intervals and `Cost ≤ B` (exact `long long`) before printing. If the check fails, print the best previously valid order.
- **Time:** stop the search at about 4.7 s (U-12; was 4.5 s, IM-11) using `std::chrono::steady_clock`. Codeforces judges on Windows, so leave margin.
- The template's `cin >> t` must stay removed: there is one instance per input.
- Read input with a fast buffered reader. There are up to 500k real tokens.
- **Source size:** Codeforces rejects a submission over 65,535 characters (F-32). Submit `submit.cpp` from `python tools/strip.py` (no `LOCAL` blocks, comments, indentation or spaces around operators, settings replaced by their values, so it takes no `-D` flags; it fails at ≥ 64,000 characters), not `main.cpp` (U-18). It also adds common CP macros and vector aliases (`forn`, `fore`, `all`, `pb`, `sz`, `vi`, `vd`, ...) and joins code lines up to 200 characters (U-37, IM-67): 13s s1 strips from 130,889 to 57,266 characters. Short names and other macros are out (U-33); Codeforces forbids obfuscated code (F-56), so ask the user first. Park rejected experiments on a branch, not in `main.cpp` behind a macro (U-14).

## Model and effort estimates

Whenever you create a plan, add a plan step, or start implementing something, state the recommended model and effort level for it, with a one-line reason. Put it in PLAN.md's milestones table (§7) or in your reply. It is a recommendation; the user decides whether to switch.

| Work type | Model / effort |
| --- | --- |
| Doc and log upkeep, renames, lint fixes, ticking milestones | Haiku / low |
| Well-specified code (parsers, plumbing, scripts), parameter sweeps, running and reading the bench | Sonnet / medium |
| Correctness-critical algorithm code (feasibility, incremental deltas, validity checks), debugging wrong scores | Opus / high |
| Open-ended ideation, redesigning the search, diagnosing why a test family scores low | Opus / xhigh |

### Delegating to project subagents (U-9)

`.claude/agents/` defines one subagent per rubric row, with its model and effort fixed in the frontmatter:

| Agent | Model / effort | Delegate |
| --- | --- | --- |
| `doc-keeper` | Haiku / low | Mechanical doc edits whose content is already decided |
| `bench-runner` | Sonnet / medium | Generator, bench, scripts, parameter sweeps, running and reading the bench |
| `solver-dev` | Opus / high | Self-contained, well-specified solver changes and debugging in `main.cpp` |

- When a task matches a row and is **self-contained** (it can be fully specified in the prompt), delegate it to that agent instead of doing it in the main session. Give the agent a complete spec: it starts without this conversation's context.
- Keep in the main session: discussion with the user, open-ended ideation and redesign (Opus / xhigh), and small edits in the middle of a discussion, where re-reading the context would cost more than it saves.
- The main session checks the agent's report, relays what matters to the user, and handles commits (agents never commit).
- `scripts/cost.py` counts subagent transcripts, so a `mark` / `since` pair around the delegation captures the agent's cost.

Track what each milestone or task actually used with `scripts/cost.py`:

- Run `python scripts/cost.py mark <name>` when starting.
- When done, run `python scripts/cost.py since <name> --row "<task>"`.
- Record the result in COST.md: the "Milestones" table or "Other tasks".
- Note when the actual model or effort differed from the estimate.
- **After every COST.md entry** (Milestones or Other tasks), refresh the "Total" section yourself: run `python scripts/cost.py --all` and update the dollar figure, the Opus/Sonnet/Haiku split, the request count and the date/milestone in that paragraph. Don't leave it for the user.

The script reads the transcripts itself, so don't ask the user for `/cost` readings.

Move up a level if a step fails twice or touches the "Hard rules" above. Only suggest max effort or a costlier model when there's a clear reason, and say why.

## Working conventions

- Judge a change by comparing totals and per-family numbers, never a single test. Screen variants with `tools/sweep.py` (deterministic, load-independent, all threads); confirm the winner with a pinned timed A/B (`bench.py --ab ... --pin 0,2,4,6`). Unpinned timed runs vary up to 3.5× in compute per test because of the two core classes (F-18). Log the result in DECISIONS.md → Experiments, whether you keep or revert the change.
- Keep the incremental Δ computations consistent with `fullEval`. After changing a move, run a debug check that compares the incremental state to a full recomputation.
- Ask the user before major direction changes, such as replacing SA or changing the objective formulation.

## Contest rules (must follow)

- This is an individual competition. **Don't share code.** Pushing to the user's **private** GitHub remote is OK. Never make the repo public or push it anywhere else before the contest ends.
- Codeforces blocks automated fetches (HTTP 403). Ask the user for any problem materials.
- Only commit or push when the user asks.
