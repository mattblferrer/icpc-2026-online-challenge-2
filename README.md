# ICPC 2026 Online Challenge 2

My C++ solution to [Multi-Agent Collaboration Routing](https://codeforces.com/contest/2291/problem/A), the optimization problem in the two-week 2026 ICPC Online Challenge 2 powered by Huawei. My final submission scored **911.137** on the 25 preliminary tests, up from 497.302 for my first one.

## The problem

Choose the order in which up to 500 AI agents run. Each agent reads the output of every agent before it, so the order changes the total token cost. Every pair of neighbors also adds a collaboration gain and a risk.

```
score = 100 × (quality + gain) / upper bound × e^(−cost / budget) × e^(−0.002 × risk)
```

The order must also respect "A before B" rules, a range of allowed positions for each agent and the token budget. Breaking any of them scores 0. Each test has a 5-second limit and is worth up to 100 points, but the best possible score is usually well below that.

## How it works

1. **Find a valid order.** A greedy pass puts agents with short outputs and high input prices first, as long as the rest can still meet their position limits. A local search then lowers the cost until it fits the budget.
2. **Try two methods briefly.** A narrow beam search builds an order from left to right, and a short simulated annealing run improves the valid order with small moves.
3. **Give the remaining time to the better one.** If the beam search is ahead, a much wider one runs, guided by estimates of what each agent would cost at each later position. Otherwise, simulated annealing continues.
4. **Polish and check.** The result gets a final local search. Every order is checked against all the rules before it can be printed.

The search stops at 4.7 seconds.

## Progress

| Version | Main change | Preliminary score |
|---|---|---:|
| M2 | First valid solution | 497.302 |
| M5a | Simulated annealing | 867.980 |
| M8a | Better cooling schedule | 889.814 |
| M12e | Faster, wider beam search | 895.702 |
| M13h | Beam search guided by position prices | 907.067 |
| M28 | Final submission | 911.137 |

An earlier version scored slightly higher, 911.395, but the difference is within the variation between runs. [RESULTS.md](RESULTS.md) lists every submission.

## Run it

You need g++ and an x86-64 processor. From this folder:

```
g++ -O2 -std=c++17 submit.cpp -o solver
g++ -O2 -std=c++17 files/local_scorer.cpp -o scorer
./solver < files/samples/1.in > 1.out
./scorer files/samples/1.in 1.out
```

The scorer is the official one from the contest.

## Files

| File | Contents |
|---|---|
| `main.cpp` | The solver, with comments and debug checks |
| `submit.cpp` | The version sent to Codeforces, shortened by `tools/strip.py` to fit the source size limit |
| `files/` | Problem statement, contest announcement, samples and official scorer |
| `tools/` | Test generators, benchmarks and timed comparisons |
| [PLAN.md](PLAN.md) | The algorithm in detail, and the milestones |
| [DECISIONS.md](DECISIONS.md) | Every experiment and decision, including the ideas that failed |
| [RESEARCH.md](RESEARCH.md) | Notes on related problems and methods |

I worked on this with Claude Code, which the contest rules allowed. [COST.md](COST.md) records what each step used.
