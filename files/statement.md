# Statement — CF 2291A (copied from the problem page, 2026-12-10)

Pasted by the user in session 1. The Codeforces formatting puts math on separate lines; the content is verbatim.

```text
A. Multi-Agent Collaboration Routing
time limit per test5 seconds
memory limit per test256 megabytes
This is an optimization problem. Any valid execution order is accepted; approximate solutions are expected, and no proof of optimality is required.

Background.

openJiuwen is a large language model (LLM) agent platform that can combine several specialized agents, such as planners, retrievers, coders, reasoners, reviewers, and judges. For one user request, the platform must execute every available agent exactly once. Different execution orders change the information flow, token cost, collaboration gain, and risk. Your task is to choose an execution order that maximizes the score while satisfying all constraints.

Problem description.

There are N
 agents, indexed from 1
 to N
. For each agent i
, the input gives its capability score Qi
, output length Oi
, input-token price pini
, and output-token price pouti
.

An execution order is a permutation π=(π1,π2,…,πN)
, where πk
 is the agent executed at position k
. Let pos(i)
 denote the unique position of agent i
 in this permutation.

For each ordered pair of distinct agents (i,j)
, Si,j
 is the collaboration gain and Ri,j
 is the error-propagation risk when agent j
 is executed immediately after agent i
. Only consecutive agents in π
 contribute these values.

The execution order is evaluated as follows.

Token propagation. The original request contains L0
 tokens. The agent at position k
 receives the original request and the outputs of all earlier agents, so
Tk=L0+∑h=1k−1Oπh.
Token cost. Executing agent πk
 costs
Costk=pinπkTk+poutπkOπk.
The total token cost is Cost=∑Nk=1Costk
.
Precedence constraints. Each given constraint u→v
 requires pos(u)<pos(v)
.
Position intervals. Every agent i
 has an allowed interval [li,ri]
 and must satisfy li≤pos(i)≤ri
.
Token-cost budget. A valid execution order must satisfy Cost≤B
.
Every agent must appear exactly once. An output that violates the permutation, precedence, position-interval, or budget requirement is invalid.

Input
The input contains one problem instance.

The first line contains three integers N
, L0
, and B
 (1≤N≤500
, 1≤L0≤200000
, 1≤B≤1015
): the number of agents, the original request length, and the token-cost budget.

The next N
 lines describe agents 1,2,…,N
. The i
-th line contains Qi
, Oi
, pini
, and pouti
:

Qi
 is a real number (0≤Qi≤100
), the capability score;
Oi
 is an integer (0≤Oi≤50000
), the output length;
pini
 is an integer (1≤pini≤10000
), the cost per input token;
pouti
 is an integer (1≤pouti≤10000
), the cost per output token.
The next N
 lines contain the collaboration matrix S
. The i
-th line contains Si,1,Si,2,…,Si,N
 (0≤Si,j≤100
). It is guaranteed that Si,i=0
.

The next N
 lines contain the risk matrix R
. The i
-th line contains Ri,1,Ri,2,…,Ri,N
 (0≤Ri,j≤1
). It is guaranteed that Ri,i=0
. Both matrices are directed and need not be symmetric.

Every real number in the input, including every Qi
, Si,j
, and Ri,j
, follows this exact format:

one to three digits before an optional decimal point;
if the decimal point is present, one to three digits after it.
There is no leading sign or exponent. Thus 0, 12.5, and 100.000 are valid tokens, while .5, 5., +5, 1e-3, NaN, and inf are not. The numerical value must also lie in its stated range.
The next line contains an integer M
 (0≤M≤5000
), the number of precedence constraints. Each of the next M
 lines contains two integers u
 and v
 (1≤u,v≤N
, u≠v
), representing the constraint u→v
: agent u
 must execute before agent v
. The precedence graph is acyclic, and all directed edges are distinct.

The final N
 lines contain the position intervals. The i
-th line contains two integers li
 and ri
 (1≤li≤ri≤N
), meaning that agent i
 must execute at a position in [li,ri]
.

Input tokens are separated by ASCII whitespace (spaces, tabs, or line breaks); parsers must not rely on the displayed line breaks. At the maximum size the two matrices contain 500000
 real-valued entries, so buffered input is recommended. It is guaranteed that at least one execution order satisfies all precedence constraints, all position intervals, and the token-cost budget.

Output
Print exactly N
 conventional decimal integers π1,π2,…,πN
, separated by spaces or line breaks, where πk
 is the agent executed at position k
. Every integer from 1
 to N
 must appear exactly once, and the resulting execution order must satisfy every constraint from the statement.

Leading zeros are permitted, but each identifier token must contain at most 10 digits and no sign. Output tokens may be separated by ASCII whitespace (spaces, tabs, or line breaks). Do not print the score or any other information.

Your goal is to output a valid execution order with as large a score as possible. The problem materials include the source file files/local_scorer.cpp. For example, on a Unix-like system, compile it with g++ -O2 -std=c++17 files/local_scorer.cpp -o local_scorer, then run it as ./local_scorer INSTANCE OUTPUT. Your output does not have to match the sample output or a jury solution.

Scoring
For a valid execution order π
, define

Q=∑Ni=1Qi
;
G=∑N−1k=1Sπk,πk+1
;
E=∑N−1k=1Rπk,πk+1
;
Cost=∑Nk=1(pinπkTk+poutπkOπk)
.
Only consecutive pairs contribute to G
 and E
. Because every agent appears exactly once, Q
 is constant; the order affects G
, E
, and Cost
.
Let
U=Q+100(N−1).
Since every collaboration gain is at most 100
, U
 is an upper bound on Q+G
. If U>0
, the test contributes
Points=100⋅Q+GUe−Cost/Be−0.002E.
Thus every valid output receives a score in [0,100]
, computed directly from the instance and the submitted order, not normalized against a jury solution. If U=0
 (equivalently, N=1
 and Q1=0
), the quality factor is defined to be 1
. An order with Cost=B
 receives a cost factor of e−1
 rather than zero.

The cumulative risk E
 grows with the route length; on the largest tests, the risk factor can be as small as e−0.002⋅499≈e−1
, so risk can be comparable to collaboration gain and token cost. The final tests include controlled families in which each of these three order-dependent terms matters. An invalid output, including an order with Cost>B
, receives 0
 points for that test. Per-test points are recorded to ten digits after the decimal point.

Each test is judged independently. An invalid output, time-limit exceeded, runtime error, or memory-limit exceeded on one test contributes 0
 for that test; judging continues on the remaining tests. The contestant's total score is the sum of the per-test points over the tests used by the contest phase. The preliminary testset contains 25
 tests and the final testset contains 100
 tests. Every preliminary test has exactly four final siblings with the same agent count and generator family but fresh, disjoint seeds. The final testset therefore preserves the preliminary scenario weights and size distribution. Only the last submission with a positive score (> 0 points) is used for system testing; all other submissions are ignored. Submission selection, tie-breaking, and rejudging otherwise follow the contest announcement and host configuration.

Examples
InputCopy
4 10 150
20.0 4 1 2
18.0 2 3 1
25.0 6 2 1
15.0 1 1 1
0 3 15 2
8 0 7 1
4 5 0 12
1 1 1 0
0 0.08 0.04 0.10
0.03 0 0.06 0.09
0.07 0.05 0 0.02
0.10 0.10 0.10 0
2
1 3
3 4
1 3
1 2
2 3
4 4
OutputCopy
2 1 3 4
InputCopy
3 1 302
1 100 1 1
0 0 100 1
0 0 100 1
0 0 0
0 0 0
0 0 0
0 0 0
0 0 0
0 0 0
0
1 3
1 3
1 3
OutputCopy
2 3 1
Note
In the first example, the agents execute in the order 2,1,3,4
. Their positions satisfy every interval, and the precedence constraints 1→3
 and 3→4
 both hold.

The input-token counts are 10
, 12
, 16
, and 22
. The individual costs are

agent 2
: 3⋅10+1⋅2=32
;
agent 1
: 1⋅12+2⋅4=20
;
agent 3
: 2⋅16+1⋅6=38
;
agent 4
: 1⋅22+1⋅1=23
.
Thus Cost=113≤150
.
Also, Q=78
, and only consecutive pairs contribute:
G=S2,1+S1,3+S3,4=35,E=R2,1+R1,3+R3,4=0.09.
Here U=Q+100(N−1)=378
, so the points for this order are
100⋅78+35378e−113/150e−0.002⋅0.09≈14.07149.

In the second example, agents 2
 and 3
 must run before agent 1
 to satisfy the budget. For the shown order 2,3,1
, the three invocation costs are 100
, 100
, and 101
, for a total of 301≤B=302
. Unless agent 1
 is last, its 100
 output tokens make the total cost exceed the budget: putting it in the middle costs 100+101+10100=10301>302
, and putting it first is also over budget. The resulting score is approximately 0.18363
 points.
```
