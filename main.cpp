// github.com/mattblferrer/competitive-programming
// CF 2291A "Multi-Agent Collaboration Routing" — see PLAN.md.

#include <bits/stdc++.h>
using namespace std;
using ll = long long;
using ld = long double;

#ifdef LOCAL
#define dbg(x) cerr << #x << " = " << (x) << '\n'
#else
#define dbg(x)
#endif

// ---------------------------------------------------------------------------
// Fast input: read all of stdin at once.
// ---------------------------------------------------------------------------
struct Reader {
    vector<char> buf;
    size_t p = 0;
    explicit Reader(FILE *f) {
        size_t cap = 1 << 22, len = 0;
        buf.resize(cap);
        while (true) {
            size_t got = fread(buf.data() + len, 1, cap - len, f);
            len += got;
            if (len < cap) break;
            cap *= 2;
            buf.resize(cap);
        }
        buf.resize(len);
        buf.push_back('\0');
    }
    void skip() {
        while (p < buf.size() && (buf[p] == ' ' || buf[p] == '\n' || buf[p] == '\r' || buf[p] == '\t' ||
            buf[p] == '\v' || buf[p] == '\f'))
            ++p;
    }
    ll readInt() {
        skip();
        bool neg = false;
        if (buf[p] == '-' || buf[p] == '+') neg = buf[p++] == '-';
        ll v = 0;
        while (buf[p] >= '0' && buf[p] <= '9') v = v * 10 + (buf[p++] - '0');
        return neg ? -v : v;
    }
    // Real with at most 3 decimals (statement guarantee) -> exact value in thousandths.
    // Digits past the third decimal are ignored (they cannot occur in valid input).
    ll readMilli() {
        skip();
        ll ip = 0;
        while (buf[p] >= '0' && buf[p] <= '9') ip = ip * 10 + (buf[p++] - '0');
        ll fp = 0;
        int nd = 0;
        if (buf[p] == '.') {
            ++p;
            while (buf[p] >= '0' && buf[p] <= '9') {
                if (nd < 3) fp = fp * 10 + (buf[p] - '0'), ++nd;
                ++p;
            }
        }
        while (nd < 3) fp *= 10, ++nd;
        return ip * 1000 + fp;
    }
};

// ---------------------------------------------------------------------------
// Instance (0-indexed agents). Reals are stored exactly as integer thousandths,
// so G and E sums are exact integers (no floating drift in incremental deltas).
// ---------------------------------------------------------------------------
int N;
ll L0, B;
vector<ll> Qm;               // Q_i * 1000
vector<ll> O, pin, pout;     // output length, input price, output price
vector<int> SRm;             // N*N packed (S_ij*1000) << 13 | (R_ij*1000), row-major i*N + j (M7)
ll QsumM;                    // sum Q * 1000
int M;
vector<int> eu, ev;          // precedence edges eu[k] -> ev[k]
vector<vector<int>> preds, succs;
vector<int> lo, hi;          // original intervals, 1-based positions as in the input

// S <= 100000 thousandths needs 17 bits and R <= 1000 needs 10, so both fit in one int32
// (max 100000·8192 + 1000 < 2^31): one load per edge lookup and half the cache footprint.
const int SR_SHIFT = 13, SR_MASK = (1 << SR_SHIFT) - 1;
inline int SRv(int a, int b) { return SRm[a * N + b]; }
inline int S(int a, int b) { return SRv(a, b) >> SR_SHIFT; }
inline int R(int a, int b) { return SRv(a, b) & SR_MASK; }

void readInput() {
    Reader in(stdin);
    N = (int)in.readInt();
    L0 = in.readInt();
    B = in.readInt();
    Qm.resize(N), O.resize(N), pin.resize(N), pout.resize(N);
    QsumM = 0;
    for (int i = 0; i < N; ++i) {
        Qm[i] = in.readMilli();
        O[i] = in.readInt();
        pin[i] = in.readInt();
        pout[i] = in.readInt();
        QsumM += Qm[i];
    }
    SRm.assign((size_t)N * N, 0);
    for (int i = 0; i < N * N; ++i) SRm[i] = (int)in.readMilli() << SR_SHIFT;
    for (int i = 0; i < N * N; ++i) SRm[i] |= (int)in.readMilli();
    M = (int)in.readInt();
    eu.resize(M), ev.resize(M);
    preds.assign(N, {}), succs.assign(N, {});
    for (int k = 0; k < M; ++k) {
        eu[k] = (int)in.readInt() - 1;
        ev[k] = (int)in.readInt() - 1;
        succs[eu[k]].push_back(ev[k]);
        preds[ev[k]].push_back(eu[k]);
    }
    lo.resize(N), hi.resize(N);
    for (int i = 0; i < N; ++i) lo[i] = (int)in.readInt(), hi[i] = (int)in.readInt();
}

// ---------------------------------------------------------------------------
// Full evaluation, mirroring files/local_scorer.cpp (same check order, exact
// long long cost, `cost > B` is invalid, same points formula in long double).
// ---------------------------------------------------------------------------
struct Eval {
    bool valid = false;
    const char *reason = "";
    ll cost = 0;
    ll Gm = 0, Em = 0;  // gain and risk in thousandths
    ld points = 0;
};

// Log-objective f = ln(Q+G) - Cost/B - 0.002*E (PLAN §1, IM-1). Monotone in points
// whenever Q+G > 0.
inline double logObjective(ll Gm, ll Em, ll cost) {
    return log((double)(QsumM + Gm) * 1e-3) - (double)cost / (double)B - 0.002 * 1e-3 * (double)Em;
}

Eval fullEval(const vector<int> &perm) {
    Eval e;
    if ((int)perm.size() != N) return e.reason = "wrong length", e;
    vector<int> pos(N, -1);
    for (int k = 0; k < N; ++k) {
        int a = perm[k];
        if (a < 0 || a >= N) return e.reason = "agent identifier outside [1,N]", e;
        if (pos[a] >= 0) return e.reason = "duplicate agent", e;
        if (k + 1 < lo[a] || k + 1 > hi[a]) return e.reason = "position interval violated", e;
        pos[a] = k;
    }
    for (int k = 0; k < M; ++k)
        if (pos[eu[k]] >= pos[ev[k]]) return e.reason = "precedence constraint violated", e;
    ll context = L0, cost = 0, Gm = 0, Em = 0;
    for (int k = 0; k < N; ++k) {
        int a = perm[k];
        cost += pin[a] * context + pout[a] * O[a];
        context += O[a];
        if (k + 1 < N) Gm += S(a, perm[k + 1]), Em += R(a, perm[k + 1]);
    }
    e.cost = cost, e.Gm = Gm, e.Em = Em;
    if (cost > B) return e.reason = "token-cost budget exceeded", e;
    e.valid = true;
    const ld q = (ld)QsumM / 1000;
    const ld upper = q + 100.0L * (N - 1);
    const ld quality = upper == 0 ? 1 : (q + (ld)Gm / 1000) / upper;
    e.points = 100.0L * quality * expl(-(ld)cost / B) * expl(-0.002L * ((ld)Em / 1000));
    return e;
}

void printEval(const Eval &e, ostream &os) {
    if (!e.valid) {
        os << "valid: no\nreason: " << e.reason << "\npoints: 0.0000000000\n";
        return;
    }
    os << "valid: yes\ncost: " << e.cost << " / " << B << "\n"
        << fixed << setprecision(6) << "gain: " << (ld)e.Gm / 1000 << "\nrisk: " << (ld)e.Em / 1000 << "\n"
        << setprecision(10) << "points: " << e.points << "\n";
}

void printOrder(const vector<int> &perm) {
    string s;
    s.reserve(N * 4);
    for (int k = 0; k < N; ++k) {
        if (k) s += ' ';
        s += to_string(perm[k] + 1);
    }
    s += '\n';
    fwrite(s.data(), 1, s.size(), stdout);
}

// ---------------------------------------------------------------------------
// Time control (IM-11).
// ---------------------------------------------------------------------------
const auto T_START = chrono::steady_clock::now();
inline double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T_START).count(); }
#ifndef TLIM
#define TLIM 4.7
#endif
const double TIME_LIMIT = TLIM;  // search stop (IM-11, 4.7 s since U-12); -DTLIM=... only for local long-run references
mt19937_64 rng(20261210);  // fixed seed: runs are reproducible

ll costOf(const vector<int> &perm) {
    ll context = L0, cost = 0;
    for (int a : perm) cost += pin[a] * context + pout[a] * O[a], context += O[a];
    return cost;
}

// ---------------------------------------------------------------------------
// Interval tightening (PLAN §2). tl/tr are 1-based like the input. Every valid
// order satisfies them, so they never remove a valid order.
// ---------------------------------------------------------------------------
vector<int> tl, tr, topo;

bool tightenIntervals() {
    tl = lo, tr = hi;
    vector<int> indeg(N);
    for (int v = 0; v < N; ++v) indeg[v] = (int)preds[v].size();
    topo.clear();
    for (int v = 0; v < N; ++v)
        if (!indeg[v]) topo.push_back(v);
    for (size_t h = 0; h < topo.size(); ++h)
        for (int s : succs[topo[h]])
            if (--indeg[s] == 0) topo.push_back(s);
    if ((int)topo.size() != N) return false;  // cycle: cannot happen in valid input

    // Counting bounds: all ancestors precede v, all descendants follow u.
    vector<bitset<500>> anc(N), desc(N);
    for (int v : topo)
        for (int u : preds[v]) anc[v] |= anc[u], anc[v].set(u);
    for (int h = N - 1; h >= 0; --h) {
        int v = topo[h];
        for (int s : succs[v]) desc[v] |= desc[s], desc[v].set(s);
    }
    for (int v = 0; v < N; ++v) {
        tl[v] = max(tl[v], 1 + (int)anc[v].count());
        tr[v] = min(tr[v], N - (int)desc[v].count());
    }
    // Chain propagation. Forward uses only tl, backward only tr, so one pass each is a fixpoint.
    for (int v : topo)
        for (int u : preds[v]) tl[v] = max(tl[v], tl[u] + 1);
    for (int h = N - 1; h >= 0; --h) {
        int v = topo[h];
        for (int s : succs[v]) tr[v] = min(tr[v], tr[s] - 1);
    }
    for (int v = 0; v < N; ++v)
        if (tl[v] > tr[v]) return false;
    return true;
}

// ---------------------------------------------------------------------------
// EDF with modified release dates/deadlines (IM-5): among available agents
// (all predecessors placed, tl <= position) pick the smallest tr. For unit jobs
// this finds a position/precedence-feasible order whenever one exists.
// Ties are broken by the Smith key O/pin (cheaper cost), then by id.
// ---------------------------------------------------------------------------
vector<double> skey;  // Smith key O/pin, optionally perturbed for restarts

inline bool edfBefore(int a, int b) {  // true if a has higher EDF priority than b
    if (tr[a] != tr[b]) return tr[a] < tr[b];
    if (skey[a] != skey[b]) return skey[a] < skey[b];
    return a < b;
}

// Completes a partial order whose next free position is k0 (1-based). placed[v]
// marks agents already placed; rem[v] is v's number of unplaced predecessors.
// Returns false if EDF gets stuck, i.e. no feasible completion exists.
bool edfComplete(int k0, const vector<char> &placed, const vector<int> &rem, vector<int> *out) {
    static vector<int> cnt;
    cnt = rem;
    auto rcmp = [](int a, int b) { return edfBefore(b, a); };
    priority_queue<int, vector<int>, decltype(rcmp)> ready(rcmp);
    priority_queue<pair<int, int>, vector<pair<int, int>>, greater<>> waiting;  // (tl, v)
    for (int v = 0; v < N; ++v)
        if (!placed[v] && cnt[v] == 0) waiting.push({tl[v], v});
    for (int t = k0; t <= N; ++t) {
        while (!waiting.empty() && waiting.top().first <= t) ready.push(waiting.top().second), waiting.pop();
        if (ready.empty()) return false;
        int v = ready.top();
        ready.pop();
        if (tr[v] < t) return false;
        if (out) out->push_back(v);
        for (int s : succs[v])
            if (--cnt[s] == 0) waiting.push({tl[s], s});
    }
    return true;
}

void setSmithKeys(double noise) {
    skey.assign(N, 0);
    normal_distribution<double> nd(0.0, 1.0);
    for (int a = 0; a < N; ++a) {
        skey[a] = (double)O[a] / (double)pin[a];
        if (noise > 0) skey[a] *= exp(noise * nd(rng));
    }
}

// Greedy construction (PLAN §3): at each position prefer the available agent with
// the best Smith key, but only if EDF can still complete the rest; otherwise take
// the EDF choice, which always keeps a feasible state feasible.
vector<int> greedyConstruct() {
    const int CAP = 8;  // Smith candidates tried per position before falling back to EDF
    vector<char> placed(N, 0);
    vector<int> rem(N), avail, cand, perm;
    for (int v = 0; v < N; ++v) {
        rem[v] = (int)preds[v].size();
        if (!rem[v]) avail.push_back(v);
    }
    auto place = [&](int v) {
        placed[v] = 1;
        for (int s : succs[v]) --rem[s];
        };
    auto unplace = [&](int v) {
        placed[v] = 0;
        for (int s : succs[v]) ++rem[s];
        };
    for (int k = 1; k <= N; ++k) {
        cand.clear();
        for (int v : avail)
            if (tl[v] <= k) cand.push_back(v);
        if (cand.empty()) return {};
        int e = cand[0];
        for (int v : cand)
            if (edfBefore(v, e)) e = v;
        if (tr[e] < k) return {};
        int pick = e;
        if (tr[e] > k) {
            sort(cand.begin(), cand.end(), [](int a, int b) { return skey[a] != skey[b] ? skey[a] < skey[b] : a < b; });
            int tries = 0;
            for (int c : cand) {
                if (c == e || ++tries > CAP) break;
                if (tr[c] < k) continue;
                place(c);
                bool ok = edfComplete(k + 1, placed, rem, nullptr);
                unplace(c);
                if (ok) {
                    pick = c;
                    break;
                }
            }
        }
        place(pick);
        perm.push_back(pick);
        avail.erase(find(avail.begin(), avail.end(), pick));
        for (int s : succs[pick])
            if (rem[s] == 0) avail.push_back(s);
    }
    return perm;
}

// ---------------------------------------------------------------------------
// Cost-only local search with block exchange (IM-10): swap adjacent blocks
// A = perm[i..j] and B = perm[j+1..k] (0-based positions).
//   ΔCost = ΣO(B)·Σpin(A) − ΣO(A)·Σpin(B), O(1) with prefix sums.
// Valid iff every a in A still fits hi after shifting +|B|, every b in B fits lo
// after shifting −|A|, and there is no precedence edge from A into B.
// ---------------------------------------------------------------------------
struct CostLS {
    vector<int> perm, pos;
    vector<ll> PO, PP;  // PO[p] = Σ O over positions < p; PP likewise for pin
    // Interval slack by position (M9a): perm[p] may move at most slR[p] positions right and
    // slL[p] left, so valid() scans contiguous arrays instead of gathering hi/lo via perm.
    vector<int> slR, slL;
    ll cost = 0;

    void init(const vector<int> &p) {
        perm = p;
        pos.assign(N, 0);
        PO.assign(N + 1, 0), PP.assign(N + 1, 0);
        slR.assign(N, 0), slL.assign(N, 0);
        refresh(0, N - 1);
        cost = costOf(perm);
    }
    void refresh(int from, int to) {
        for (int p = from; p <= to; ++p) {
            const int a = perm[p];
            pos[a] = p;
            PO[p + 1] = PO[p] + O[a];
            PP[p + 1] = PP[p] + pin[a];
            slR[p] = hi[a] - 1 - p;
            slL[p] = p - (lo[a] - 1);
        }
    }
    ll delta(int i, int j, int k) const {
        ll SOA = PO[j + 1] - PO[i], SPA = PP[j + 1] - PP[i];
        ll SOB = PO[k + 1] - PO[j + 1], SPB = PP[k + 1] - PP[j + 1];
        return SOB * SPA - SOA * SPB;
    }
    bool valid(int i, int j, int k) const {
        int lenA = j - i + 1, lenB = k - j;
        for (int p = i; p <= j; ++p)
            if (slR[p] < lenB) return false;
        for (int p = j + 1; p <= k; ++p)
            if (slL[p] < lenA) return false;
        if (lenA <= lenB) {
            for (int p = i; p <= j; ++p)
                for (int s : succs[perm[p]])
                    if (pos[s] > j && pos[s] <= k) return false;
        }
        else {
            for (int p = j + 1; p <= k; ++p)
                for (int u : preds[perm[p]])
                    if (pos[u] >= i && pos[u] <= j) return false;
        }
        return true;
    }
    void apply(int i, int j, int k, ll d) {
        rotate(perm.begin() + i, perm.begin() + j + 1, perm.begin() + k + 1);
        refresh(i, k);
        cost += d;
    }

    // Position swap of x = perm[p] and y = perm[q], p < q; the middle stays put, so
    // agents can cross elements pinned by narrow intervals. Pairs (x,m), (m,y) and
    // (x,y) flip, giving an O(1) delta:
    //   ΔCost = (pin_x − pin_y)·ΣO(mid) + (O_y − O_x)·Σpin(mid) + O_y·pin_x − O_x·pin_y
    ll swapDelta(int p, int q) const {
        int x = perm[p], y = perm[q];
        ll SOM = PO[q] - PO[p + 1], SPM = PP[q] - PP[p + 1];
        return (pin[x] - pin[y]) * SOM + (O[y] - O[x]) * SPM + O[y] * pin[x] - O[x] * pin[y];
    }
    bool swapValid(int p, int q) const {
        int x = perm[p], y = perm[q];
        if (q + 1 > hi[x] || p + 1 < lo[y]) return false;  // x moves later, y earlier
        for (int s : succs[x])
            if (pos[s] <= q) return false;  // any successor in (p, q]
        for (int u : preds[y])
            if (pos[u] >= p) return false;  // any predecessor in [p, q)
        return true;
    }
    void applySwap(int p, int q, ll d) {
        swap(perm[p], perm[q]);
        refresh(p, q);
        cost += d;
    }

    // First-improvement descent over moves where one block has length <= L and the
    // other is any length. Validity is checked incrementally while the long block
    // grows, breaking as soon as it can no longer become valid.
    bool descend(int L, double deadline) {
        bool any = false, improved = true;
        while (improved && elapsed() < deadline) {
            improved = false;
            // Family 1: A = [i..j] short, B = [j+1..k] grows to the right.
            for (int i = 0; i + 1 < N; ++i) {
                bool moved = false;
                for (int j = i; j < min(i + L, N - 1) && !moved; ++j) {
                    int lenA = j - i + 1, maxB = INT_MAX;
                    for (int p = i; p <= j; ++p) maxB = min(maxB, hi[perm[p]] - 1 - p);
                    if (maxB <= 0) break;  // a larger A keeps this element, so stays stuck
                    for (int k = j + 1; k < N && k - j <= maxB; ++k) {
                        int b = perm[k];
                        if (k - lenA < lo[b] - 1) break;
                        bool bad = false;
                        for (int u : preds[b])
                            if (pos[u] >= i && pos[u] <= j) { bad = true; break; }
                        if (bad) break;
                        ll d = delta(i, j, k);
                        if (d < 0) {
                            apply(i, j, k, d);
                            moved = improved = any = true;
                            break;
                        }
                    }
                }
            }
            // Family 2: B = [j+1..k] short, A = [i..j] grows to the left.
            for (int k = 1; k < N; ++k) {
                bool moved = false;
                for (int j = k - 1; j >= max(0, k - L) && !moved; --j) {
                    int lenB = k - j, maxA = INT_MAX;
                    for (int p = j + 1; p <= k; ++p) maxA = min(maxA, p - (lo[perm[p]] - 1));
                    if (maxA <= 0) break;
                    for (int i = j; i >= 0 && j - i + 1 <= maxA; --i) {
                        int a = perm[i];
                        if (i + lenB > hi[a] - 1) break;
                        bool bad = false;
                        for (int s : succs[a])
                            if (pos[s] > j && pos[s] <= k) { bad = true; break; }
                        if (bad) break;
                        ll d = delta(i, j, k);
                        if (d < 0) {
                            apply(i, j, k, d);
                            moved = improved = any = true;
                            break;
                        }
                    }
                }
            }
            // Family 3: position swap of two non-adjacent agents (adjacent = family 1).
            for (int p = 0; p + 2 < N; ++p) {
                int x = perm[p];
                if (p + 1 < lo[x]) continue;  // unreachable: valid state keeps x in its window
                for (int q = p + 2; q < N && q + 1 <= hi[x]; ++q) {
                    ll d = swapDelta(p, q);
                    if (d < 0 && swapValid(p, q)) {
                        applySwap(p, q, d);
                        improved = any = true;
                        x = perm[p];
                    }
                }
            }
        }
        return any;
    }

    // Random valid block exchanges regardless of Δ (ILS perturbation).
    void kick(int moves) {
        if (N < 2) return;
        for (int m = 0, tries = 0; m < moves && tries < 50 * moves; ++tries) {
            if (rng() % 3 == 0) {  // position swap
                int p = (int)(rng() % N), q = (int)(rng() % N);
                if (p > q) swap(p, q);
                if (q - p < 2 || !swapValid(p, q)) continue;
                applySwap(p, q, swapDelta(p, q));
                ++m;
                continue;
            }
            int lenA = 1 + (int)(rng() % 3), lenB = 1 + (int)(rng() % 8);
            if (rng() & 1) swap(lenA, lenB);  // also kick the mirrored shape
            if (lenA + lenB > N) continue;
            int i = (int)(rng() % (N - lenA - lenB + 1));
            int j = i + lenA - 1, k = j + lenB;
            if (!valid(i, j, k)) continue;
            apply(i, j, k, delta(i, j, k));
            ++m;
        }
    }
};

#ifdef LOCAL
// Debug check (CLAUDE.md): incremental state must match a full recomputation, and the
// order must satisfy precedence and intervals (only the budget may still fail).
void checkState(const CostLS &s, const char *where) {
    Eval e = fullEval(s.perm);
    bool okStruct = e.valid || string(e.reason) == "token-cost budget exceeded";
    bool okPos = true;
    for (int p = 0; p < N; ++p)
        okPos &= s.pos[s.perm[p]] == p && s.PO[p + 1] == s.PO[p] + O[s.perm[p]] &&
        s.slR[p] == hi[s.perm[p]] - 1 - p && s.slL[p] == p - (lo[s.perm[p]] - 1);
    if (!okStruct || !okPos || e.cost != s.cost)
        cerr << "STATE CHECK FAILED at " << where << ": " << e.reason << " cost " << s.cost << " vs " << e.cost
        << (okPos ? "" : " pos/prefix mismatch") << "\n";
}
#else
inline void checkState(const CostLS &, const char *) {}
#endif

// Builds a valid order: tightened intervals, greedy Smith/EDF construction, then
// cost descent; if Cost > B, iterated local search with randomized restarts until
// Cost <= B or time runs out. Returns the lowest-cost order found (checked by caller).
vector<int> buildInitial() {
    if (!tightenIntervals()) {
#ifdef LOCAL
        cerr << "interval tightening found an empty interval\n";
#endif
    }
    setSmithKeys(0);
    vector<int> start = greedyConstruct();
    if (start.empty()) {  // should not happen; fall back to plain EDF
        vector<char> placed(N, 0);
        vector<int> rem(N);
        for (int v = 0; v < N; ++v) rem[v] = (int)preds[v].size();
        edfComplete(1, placed, rem, &start);
        if ((int)start.size() != N) {
            start.resize(N);
            iota(start.begin(), start.end(), 0);
        }
    }
    const int L = 8;
    CostLS cur;
    cur.init(start);
#ifdef LOCAL
    cerr << "greedy cost " << cur.cost << " / " << B << "  t=" << elapsed() << "\n";
#endif
    checkState(cur, "greedy");
    cur.descend(L, TIME_LIMIT);
    checkState(cur, "descent");
    CostLS best = cur;
#ifdef LOCAL
    cerr << "descent cost " << cur.cost << " / " << B << "  t=" << elapsed() << "\n";
#endif
    int ils = 0;
    for (int it = 0; best.cost > B && elapsed() < TIME_LIMIT; ++it, ++ils) {
        if (it % 20 == 19) {  // randomized restart
            setSmithKeys(0.3);
            vector<int> p = greedyConstruct();
            if (p.empty()) continue;
            cur.init(p);
        }
        else {
            cur = best;
            cur.kick(2 + (int)(rng() % 6));
            checkState(cur, "kick");
        }
        cur.descend(L, TIME_LIMIT);
        checkState(cur, "ils descent");
        if (cur.cost <= best.cost) best = cur;
    }
#ifdef LOCAL
    cerr << "repair iterations " << ils << "\n";
    cerr << "repair cost " << best.cost << " / " << B << "  t=" << elapsed()
        << (costOf(best.perm) == best.cost ? "" : "  COST DRIFT!") << "\n";
#endif
    return best.perm;
}

// ---------------------------------------------------------------------------
// Simulated annealing on f = ln(Q+G) − Cost/B − 0.002·E (PLAN §4, IM-1, IM-2, IM-10).
// The state is always valid (precedence, original intervals, Cost ≤ B). Moves: block
// exchange A = perm[i..j], B = perm[j+1..k] (0-based), and the non-adjacent position swap
// of perm[p], perm[q] (q − p ≥ 2), which lets agents cross pinned elements (F-10).
// Gm/Em are exact integer thousandths, so the incremental values can never drift from fullEval.
// ---------------------------------------------------------------------------
struct SAState: CostLS {
    ll Gm = 0, Em = 0;

    void initSA(const vector<int> &p) {
        init(p);
        recomputeGE();
    }
    void recomputeGE() {
        Gm = Em = 0;
        for (int k = 0; k + 1 < N; ++k) Gm += S(perm[k], perm[k + 1]), Em += R(perm[k], perm[k + 1]);
    }
    // ΔG and ΔE of the block exchange: edges (π[i−1],π[i]), (π[j],π[j+1]), (π[k],π[k+1])
    // become (π[i−1],π[j+1]), (π[k],π[i]), (π[j],π[k+1]); the outer ones only if they exist.
    void deltaGE(int i, int j, int k, ll &dG, ll &dE) const {
        const int a0 = perm[i], a1 = perm[j], b0 = perm[j + 1], b1 = perm[k];
        int p = SRv(b1, a0), m = SRv(a1, b0);  // one packed load per edge
        dG = (ll)(p >> SR_SHIFT) - (m >> SR_SHIFT);
        dE = (ll)(p & SR_MASK) - (m & SR_MASK);
        if (i > 0) {
            const int x = perm[i - 1];
            p = SRv(x, b0), m = SRv(x, a0);
            dG += (ll)(p >> SR_SHIFT) - (m >> SR_SHIFT);
            dE += (ll)(p & SR_MASK) - (m & SR_MASK);
        }
        if (k + 1 < N) {
            const int y = perm[k + 1];
            p = SRv(a1, y), m = SRv(b1, y);
            dG += (ll)(p >> SR_SHIFT) - (m >> SR_SHIFT);
            dE += (ll)(p & SR_MASK) - (m & SR_MASK);
        }
    }
    // ΔG and ΔE of the position swap x = π[p], y = π[q], q − p ≥ 2: edges (π[p−1],x),
    // (x,π[p+1]), (π[q−1],y), (y,π[q+1]) become (π[p−1],y), (y,π[p+1]), (π[q−1],x),
    // (x,π[q+1]); the outer ones only if they exist. For q − p = 2, π[p+1] = π[q−1] = m and
    // the inner edges (x,m), (m,y) become (y,m), (m,x): still the same four terms.
    void swapDeltaGE(int p, int q, ll &dG, ll &dE) const {
        const int x = perm[p], y = perm[q], u = perm[p + 1], v = perm[q - 1];
        int p1 = SRv(y, u), p2 = SRv(v, x), m1 = SRv(x, u), m2 = SRv(v, y);  // one load per edge
        dG = (ll)(p1 >> SR_SHIFT) + (p2 >> SR_SHIFT) - (m1 >> SR_SHIFT) - (m2 >> SR_SHIFT);
        dE = (ll)(p1 & SR_MASK) + (p2 & SR_MASK) - (m1 & SR_MASK) - (m2 & SR_MASK);
        if (p > 0) {
            const int a = perm[p - 1];
            p1 = SRv(a, y), m1 = SRv(a, x);
            dG += (ll)(p1 >> SR_SHIFT) - (m1 >> SR_SHIFT);
            dE += (ll)(p1 & SR_MASK) - (m1 & SR_MASK);
        }
        if (q + 1 < N) {
            const int w = perm[q + 1];
            p1 = SRv(x, w), m1 = SRv(y, w);
            dG += (ll)(p1 >> SR_SHIFT) - (m1 >> SR_SHIFT);
            dE += (ll)(p1 & SR_MASK) - (m1 & SR_MASK);
        }
    }
};

// ln(Q+G) with Q+G = 0 (possible only if Q = 0 and G = 0, i.e. 0 points) mapped to a
// large negative constant, so f is never -inf or NaN and any Q+G > 0 beats it.
const double LN_ZERO = -1e6;
inline double lnQG(ll qgM) { return qgM > 0 ? log((double)qgM * 1e-3) : LN_ZERO; }
inline double fOf(ll Gm, ll Em, ll cost) {
    return lnQG(QsumM + Gm) - (double)cost / (double)B - 0.002e-3 * (double)Em;
}
// Exact Δf of a move from the current integer state. The gain term uses log1p for
// precision; Q+G hitting or leaving 0 is handled without ln(0).
inline double deltaF(ll qgM, ll dG, ll dE, ll dC) {
    double dg;
    if (dG == 0) dg = 0;
    else if (qgM > 0 && qgM + dG > 0) {
#ifndef EXACTMATH
        const double x = (double)dG / (double)qgM;
        // ln(1+x) series to x^4: error <= |x|^5/5 < 1e-9 for |x| < 0.02 (M7); else exact.
        dg = fabs(x) < 0.02 ? x * (1 - x * (0.5 - x * (1.0 / 3 - x * 0.25))) : log1p(x);
#else
        dg = log1p((double)dG / (double)qgM);
#endif
    }
    else dg = lnQG(qgM + dG) - lnQG(qgM);
    return dg - (double)dC / (double)B - 0.002e-3 * (double)dE;
}

#ifndef EXACTMATH
// exp(−z) for z in [0, 30] by linear interpolation in a 4096-entry table (relative error
// < 3e-5): only used for the Metropolis test, where it just shifts acceptance slightly (M7).
struct ExpTable {
    static constexpr int SZ = 4096;
    static constexpr double ZMAX = 30.0, SCALE = SZ / ZMAX;
    double t[SZ + 2];
    ExpTable() {
        for (int i = 0; i <= SZ + 1; ++i) t[i] = exp(-(double)i / SCALE);
    }
};
const ExpTable EXPT;
inline double fastExpNeg(double z) {
    const double u = z * ExpTable::SCALE;
    const int i = (int)u;
    if (i >= ExpTable::SZ) return 0.0;
    return EXPT.t[i] + (u - i) * (EXPT.t[i + 1] - EXPT.t[i]);
}
#endif

struct FastRng {  // xorshift64*: much cheaper than mt19937_64 in the SA inner loop
    uint64_t s;
    explicit FastRng(uint64_t seed): s(seed ? seed : 88172645463325252ULL) {}
    inline uint64_t next() {
        s ^= s >> 12, s ^= s << 25, s ^= s >> 27;
        return s * 2685821657736338717ULL;
    }
};

#ifndef SWAP_PCT_V
#define SWAP_PCT_V 25
#endif
#ifndef L1
#define L1 15
#endif
#ifndef L2
#define L2 35
#endif
#ifndef L3
#define L3 65
#endif
#ifndef LMAX
#define LMAX 100
#endif
#ifndef D1
#define D1 50
#endif
#ifndef D2
#define D2 80
#endif
#ifndef D3
#define D3 95
#endif
#ifndef T0MUL
#define T0MUL 1.0
#endif
#ifndef TENDR
#define TENDR 3e-2  // T_end / T0 (E-32: 1e-3 froze the last ~half of the run)
#endif
const uint32_t SWAP_PCT = SWAP_PCT_V;  // % of SA moves that are position swaps (E-8)

// The SA sampler carves each 64-bit draw into 16-bit fields (M9a: one or two FastRng::next()
// calls per iteration instead of up to eight). fld(w, f) is field f (bits 16f..16f+15);
// scale16(u, n) maps a field to [0, n) with relative bias ≤ n/65536 (≤ 0.8% for n ≤ 500);
// pct16(p) is the threshold with P(u < pct16(p)) = p% (±1/65536).
inline uint32_t fld(uint64_t w, int f) { return (uint32_t)(w >> (16 * f)) & 0xFFFFu; }
inline int scale16(uint32_t u, uint32_t n) { return (int)((u * n) >> 16); }
constexpr uint32_t pct16(uint32_t p) { return (p << 16) / 100; }

// Block length from fields u (tier) and v (offset): 1 (15%), 2..4 (20%), 5..12 (30%),
// 13..LMAX (35%); mix tuned in E-13/E-16.
inline int lenOf(uint32_t u, uint32_t v) {
    if (u < pct16(L1)) return 1;
    if (u < pct16(L2)) return 2 + scale16(v, 3);   // 2..4
    if (u < pct16(L3)) return 5 + scale16(v, 8);   // 5..12
    return 13 + scale16(v, LMAX - 12);             // 13..LMAX
}

// Swap distance d = q − p ≥ 2 from fields u (tier) and v (offset): short-biased (apply
// costs O(d)), occasionally long so agents can cross long pinned stretches (F-10).
inline int distOf(uint32_t u, uint32_t v) {
    if (u < pct16(D1)) return 2 + scale16(v, 3);    // 2..4
    if (u < pct16(D2)) return 5 + scale16(v, 12);   // 5..16
    if (u < pct16(D3)) return 17 + scale16(v, 48);  // 17..64
    return 65 + scale16(v, 436);                    // 65..500
}

// One SA move: a block exchange (i, j, k), or a position swap (p, q) = (i, k) with
// k − i ≥ 2 when isSwap. Requires N ≥ 2 (swaps only when N ≥ 3). ru is a uniform 32-bit
// number drawn with the move, for the Metropolis test.
struct Move {
    bool isSwap;
    int i, j, k;
    uint32_t ru;
};
// ---------------------------------------------------------------------------
// Candidate-edge moves (M6): build a block exchange or swap that creates a chosen edge
// (a, b) taken from a top-K list. Edge weight in f units times (Q+G):
//   w(a, b) = S(a, b) − λ·R(a, b), λ = 0.002·(Q+G) (reals), from Δf = ΔG/(Q+G) − 0.002·ΔE.
// The move itself is an ordinary block exchange / swap: deltas, validity and apply are
// the shared ones, so only the sampler is new.
// ---------------------------------------------------------------------------
#ifndef TGT_PCT_V
#define TGT_PCT_V 50
#endif
#ifndef TGT_K
#define TGT_K 10
#endif
#ifndef TGT_SWAP
#define TGT_SWAP 25
#endif
const uint32_t TGT_PCT = TGT_PCT_V;  // % of SA moves that are candidate-edge moves
vector<int> candSucc, candPred;      // N × K: best successors of a / best predecessors of b
int candK = 0;

void buildCandidates(double qgReal) {
    candK = min(TGT_K, N - 1);
    candSucc.assign((size_t)N * max(candK, 1), 0);
    candPred.assign((size_t)N * max(candK, 1), 0);
    if (candK <= 0) return;
    const double lam = 0.002 * qgReal;
    vector<pair<double, int>> v(N);
    for (int a = 0; a < N; ++a) {  // successors of a
        int c = 0;
        for (int b = 0; b < N; ++b)
            if (b != a) v[c++] = {-(S(a, b) - lam * R(a, b)), b};
        partial_sort(v.begin(), v.begin() + candK, v.begin() + c);
        for (int t = 0; t < candK; ++t) candSucc[(size_t)a * candK + t] = v[t].second;
    }
    for (int b = 0; b < N; ++b) {  // predecessors of b
        int c = 0;
        for (int a = 0; a < N; ++a)
            if (a != b) v[c++] = {-(S(a, b) - lam * R(a, b)), a};
        partial_sort(v.begin(), v.begin() + candK, v.begin() + c);
        for (int t = 0; t < candK; ++t) candPred[(size_t)b * candK + t] = v[t].second;
    }
}

// Samples a move that makes b directly follow a, for (a, b) from the candidate lists.
// Returns false if the pair is already adjacent or no index triple fits.
// Random bits: fields 1-3 of w (field 0 chose this move type), then a second draw w2.
// Field 3 of w: bit 15 = successor or predecessor list, bit 14 = the side chosen below,
// bits 0..13 = swap or block decision.
inline bool sampleTargeted(FastRng &r, uint64_t w, const CostLS &st, Move &m) {
    int a, b;
    const int x = scale16(fld(w, 1), (uint32_t)N), t = scale16(fld(w, 2), (uint32_t)candK);
    const uint32_t g = fld(w, 3);
    if (g & 0x8000u) a = x, b = candSucc[(size_t)x * candK + t];
    else b = x, a = candPred[(size_t)x * candK + t];
    const int pa = st.pos[a], pb = st.pos[b];
    if (pb == pa + 1) return false;
    const bool side = g & 0x4000u;
    if ((g & 0x3FFFu) < (TGT_SWAP << 14) / 100) {  // swap: put b at pa+1, or a at pb−1
        int p, q;
        if (side) p = pa + 1, q = pb;
        else p = pb - 1, q = pa;
        if (p > q) swap(p, q);
        if (p < 0 || q >= N || q - p < 2) return false;
        m.isSwap = true, m.i = p, m.k = q;
        m.ru = (uint32_t)(r.next() >> 32);
        return true;
    }
    m.isSwap = false;
    const uint64_t w2 = r.next();
    m.ru = (uint32_t)(w2 >> 32);
    const int len = lenOf(fld(w2, 0), fld(w2, 1));
    if (pb > pa + 1) {
        if (side) {  // move the block starting at b to right after a
            m.i = pa + 1, m.j = pb - 1, m.k = min(N - 1, pb + len - 1);
        }
        else {     // move the block ending at a to right before b
            m.j = pa, m.k = pb - 1, m.i = max(0, pa - len + 1);
        }
    }
    else {  // pb < pa: exchange [pb..j] and [j+1..pa] so a ends B and b starts A
        m.i = pb, m.k = pa;
        if (side) m.j = min(pa - 1, pb + len - 1);  // b-block of length len moves after a
        else m.j = max(pb, pa - len);                // a-block of length len moves before b
    }
    return true;
}

// Move-type thresholds on field 0 of the first draw (set by setMoveMix): u < thTgt is a
// candidate-edge move, u < thSwap a uniform swap, else a uniform block exchange. After a
// failed candidate move, a fresh draw picks a swap if u < thSwapFb.
uint32_t thTgt = 0, thSwap = 0, thSwapFb = 0;
void setMoveMix() {
    thTgt = (candK > 0 && N >= 4) ? pct16(TGT_PCT) : 0;
    thSwapFb = N >= 3 ? pct16(SWAP_PCT) : 0;
    thSwap = thTgt + (uint32_t)(((uint64_t)(65536 - thTgt) * thSwapFb) >> 16);
}

inline void sampleAny(FastRng &r, Move &m, const CostLS &st) {
    uint64_t w = r.next();
    bool isSwap;
    if (fld(w, 0) < thTgt) {
        if (sampleTargeted(r, w, st, m)) return;
        w = r.next();
        isSwap = fld(w, 0) < thSwapFb;
    }
    else {
        isSwap = fld(w, 0) < thSwap;
    }
    const uint64_t w2 = r.next();
    m.ru = (uint32_t)(w2 >> 32);
    m.isSwap = isSwap;
    if (isSwap) {
        const int d = min(distOf(fld(w, 1), fld(w, 2)), N - 1);
        m.i = scale16(fld(w, 3), (uint32_t)(N - d));
        m.k = m.i + d;
        return;
    }
    const int lenA = min(lenOf(fld(w, 1), fld(w, 2)), N - 1);
    const int lenB = min(lenOf(fld(w, 3), fld(w2, 0)), N - lenA);
    m.i = scale16(fld(w2, 1), (uint32_t)(N - lenA - lenB + 1));
    m.j = m.i + lenA - 1;
    m.k = m.j + lenB;
}

#ifdef LOCAL
long long saCheckFailures = 0;
// Debug check: the SA state must be fully valid and match a full recomputation.
void checkSA(const SAState &s, const char *where) {
    Eval e = fullEval(s.perm);
    bool okPos = (int)s.perm.size() == N && s.PO[0] == 0 && s.PP[0] == 0;
    for (int p = 0; p < N && okPos; ++p)
        okPos &= s.pos[s.perm[p]] == p && s.PO[p + 1] == s.PO[p] + O[s.perm[p]] &&
        s.PP[p + 1] == s.PP[p] + pin[s.perm[p]] && s.slR[p] == hi[s.perm[p]] - 1 - p &&
        s.slL[p] == p - (lo[s.perm[p]] - 1);
    bool okEval = e.valid && e.cost == s.cost && e.Gm == s.Gm && e.Em == s.Em;
    if (!okPos || !okEval) {
        ++saCheckFailures;
        cerr << "SA CHECK FAILED at " << where << ": " << (e.valid ? "valid" : e.reason) << " cost " << s.cost
            << " vs " << e.cost << " G " << s.Gm << " vs " << e.Gm << " E " << s.Em << " vs " << e.Em
            << (okPos ? "" : " pos/prefix mismatch") << "\n";
    }
}
#else
inline void checkSA(const SAState &, const char *) {}
#endif

// Restart on stagnation (M9c): when the current run's best f has not improved for RS_STAG
// of the whole run and more than RS_MINLEFT of it is left, start a new run (mode 0: from
// the SA start order; mode 1: from the best order after RS_KICK random valid within-budget
// moves) with its own geometric schedule T0·RS_T → T_END over the remaining time. The
// global best is kept. Time-limited instances keep improving, so they never restart.
#ifndef RS_STAG
#define RS_STAG 0.25  // 0 = off (M9c, E-47)
#endif
#ifndef RS_MINLEFT
#define RS_MINLEFT 0.2
#endif
#ifndef RS_MODE
#define RS_MODE 1
#endif
#ifndef RS_KICK
#define RS_KICK 200
#endif
#ifndef RS_T
#define RS_T 1.0
#endif

// Applies up to `moves` random valid, within-budget moves regardless of Δf (restart kick).
void randomWalk(SAState &s, FastRng &r, int moves) {
    for (int m = 0, tries = 0; m < moves && tries < 200 * moves; ++tries) {
        Move mv;
        sampleAny(r, mv, s);
        ll dC, dG, dE;
        if (mv.isSwap) {
            dC = s.swapDelta(mv.i, mv.k);
            if (s.cost + dC > B || !s.swapValid(mv.i, mv.k)) continue;
            s.swapDeltaGE(mv.i, mv.k, dG, dE);
            s.applySwap(mv.i, mv.k, dC);
        }
        else {
            dC = s.delta(mv.i, mv.j, mv.k);
            if (s.cost + dC > B || !s.valid(mv.i, mv.j, mv.k)) continue;
            s.deltaGE(mv.i, mv.j, mv.k, dG, dE);
            s.apply(mv.i, mv.j, mv.k, dC);
        }
        s.Gm += dG, s.Em += dE;
        ++m;
    }
}

// ---------------------------------------------------------------------------
// Soft intervals and precedence (M11d, U-13; replaces IM-2 for these two constraints during
// the soft phase). For frac ∈ [0, SOFT_F) the SA maximizes g = f − μ·(IV + SOFT_PW·PV) with
//   IV = Σ_a iv(a, pos a), iv(a, p) = max(0, (lo_a − 1) − p) + max(0, p − (hi_a − 1))  (original lo/hi)
//   PV = Σ over precedence edges u→v of max(0, pos u − pos v) (SOFT_PD 1), or their count (SOFT_PD 0),
// and μ growing geometrically from SOFT_M0·T0 to SOFT_M1·T0 at SOFT_F (and on, past SOFT_F,
// until the state is feasible, at most SOFT_GRACE more; then the soft order repaired by
// greedyConstruct (SOFT_REPAIR) or else the best feasible order). The budget stays hard. The
// hard loop then continues unchanged from the feasible state. Off by default (E-72 to E-75).
// ---------------------------------------------------------------------------
#ifndef SOFT
#define SOFT 0  // off by default: plant gap unchanged, 95-test set −0.9 to −6 (M11d, E-72 to E-75)
#endif
#ifndef SOFT_F
#define SOFT_F 0.5  // soft phase end, as a fraction of the SA run
#endif
#ifndef SOFT_M0
#define SOFT_M0 0.3  // μ at the soft-phase start, in units of T0
#endif
#ifndef SOFT_M1
#define SOFT_M1 30  // μ at SOFT_F, in units of T0
#endif
#ifndef SOFT_PW
#define SOFT_PW 1.0  // penalty per violated precedence edge, in positions of interval violation
#endif
#ifndef SOFT_GRACE
#define SOFT_GRACE 0.1  // extra run fraction to reach feasibility before falling back to the best
#endif
#ifndef SOFT_PD
#define SOFT_PD 1  // 0: PV = number of violated edges (stuck on far-apart edges, E-73); 1: PV = Σ max(0, pos u − pos v)
#endif
#ifndef SOFT_MT
#define SOFT_MT 0  // 1: SOFT_M0 / SOFT_M1 are in units of the current T instead of T0 (μ = c(frac)·T)
#endif
#ifndef SOFT_REPAIR
#define SOFT_REPAIR 1  // grace fallback: 1 = start the hard phase from the soft order repaired by greedyConstruct
#endif

#if SOFT
vector<char> conAgent;  // 1 if the agent's original interval is not [1, N]

inline ll ivAt(int a, int p) { return max(0, lo[a] - 1 - p) + max(0, p - (hi[a] - 1)); }

struct SoftState: SAState {
    vector<int> PC;  // PC[p] = number of constrained agents (conAgent) at positions < p
    ll IV = 0, PV = 0;

    void initSoft(const vector<int> &p) {
        initSA(p);
        PC.assign(N + 1, 0);
        refreshPC(0, N - 1);
        recomputePen();
    }
    void refreshPC(int from, int to) {
        for (int p = from; p <= to; ++p) PC[p + 1] = PC[p] + conAgent[perm[p]];
    }
    void recomputePen() {
        IV = 0, PV = 0;
        for (int p = 0; p < N; ++p) IV += ivAt(perm[p], p);
        for (int e = 0; e < M; ++e) PV += SOFT_PD ? max(0, pos[eu[e]] - pos[ev[e]]) : pos[eu[e]] > pos[ev[e]];
    }
    // iv of the agent now at a position with slacks (r, l) = (slR, slL) after a shift by s.
    static inline int ivShift(int r, int l, int s) { return max(0, s - r) + max(0, -l - s); }
    // Block exchange (i, j, k): A = [i..j] shifts +lenB, B = [j+1..k] shifts −lenA.
    ll blockDIV(int i, int j, int k) const {
        const int lenA = j - i + 1, lenB = k - j;
        int d = 0;
        if (PC[j + 1] != PC[i])
            for (int p = i; p <= j; ++p) d += ivShift(slR[p], slL[p], lenB) - ivShift(slR[p], slL[p], 0);
        if (PC[k + 1] != PC[j + 1])
            for (int p = j + 1; p <= k; ++p) d += ivShift(slR[p], slL[p], -lenA) - ivShift(slR[p], slL[p], 0);
        return d;
    }
    // Only A×B pairs flip: a→b becomes violated (+1), b→a becomes satisfied (−1).
    ll blockDPV(int i, int j, int k) const {
        if (M == 0) return 0;
        int d = 0;
#if SOFT_PD
        // Every edge with an endpoint in [i..k]: new minus old max(0, pos u − pos v). Edges with
        // both ends in the range are counted once, from the source's successor list.
        const int lenA = j - i + 1, lenB = k - j;
        auto np = [&](int r) { return r < i || r > k ? r : r <= j ? r + lenB : r - lenA; };
        for (int p = i; p <= k; ++p) {
            const int a = perm[p], q = np(p);
            for (int v : succs[a]) {
                const int pv = pos[v];
                d += max(0, q - np(pv)) - max(0, p - pv);
            }
            for (int u : preds[a]) {
                const int pu = pos[u];
                if (pu >= i && pu <= k) continue;
                d += max(0, pu - q) - max(0, pu - p);
            }
        }
        return d;
#endif
        if (j - i + 1 <= k - j) {
            for (int p = i; p <= j; ++p) {
                const int a = perm[p];
                for (int s : succs[a]) d += pos[s] > j && pos[s] <= k;
                for (int u : preds[a]) d -= pos[u] > j && pos[u] <= k;
            }
        }
        else {
            for (int p = j + 1; p <= k; ++p) {
                const int b = perm[p];
                for (int u : preds[b]) d += pos[u] >= i && pos[u] <= j;
                for (int s : succs[b]) d -= pos[s] >= i && pos[s] <= j;
            }
        }
        return d;
    }
    // Position swap x = perm[p] → q, y = perm[q] → p (p < q), middle m unchanged.
    ll swapDIV(int p, int q) const {
        const int s = q - p;
        return ivShift(slR[p], slL[p], s) - ivShift(slR[p], slL[p], 0) + ivShift(slR[q], slL[q], -s) -
            ivShift(slR[q], slL[q], 0);
    }
    // Flipped pairs: (x, m), (m, y), (x, y). x→m, m→y, x→y become violated (+1);
    // m→x, y→m, y→x become satisfied (−1). The x–y pair is counted once, via x's lists.
    ll swapDPV(int p, int q) const {
        if (M == 0) return 0;
        const int x = perm[p], y = perm[q];
        int d = 0;
#if SOFT_PD
        // Edges of x (p → q) and y (q → p); an x–y edge is counted once, from the source's successors.
        auto np = [&](int r) { return r == p ? q : r == q ? p : r; };
        for (int v : succs[x]) d += max(0, q - np(pos[v])) - max(0, p - pos[v]);
        for (int u : preds[x])
            if (pos[u] != q) d += max(0, pos[u] - q) - max(0, pos[u] - p);
        for (int v : succs[y]) d += max(0, p - np(pos[v])) - max(0, q - pos[v]);
        for (int u : preds[y])
            if (pos[u] != p) d += max(0, pos[u] - p) - max(0, pos[u] - q);
        return d;
#endif
        for (int s : succs[x]) d += pos[s] > p && pos[s] <= q;  // x→m, x→y
        for (int u : preds[x]) d -= pos[u] > p && pos[u] <= q;  // m→x, y→x
        for (int u : preds[y]) d += pos[u] > p && pos[u] < q;   // m→y
        for (int s : succs[y]) d -= pos[s] > p && pos[s] < q;   // y→m
        return d;
    }
    void applySoft(int i, int j, int k, ll dC) {
        apply(i, j, k, dC);
        refreshPC(i, k);
    }
    void applySwapSoft(int p, int q, ll dC) {
        applySwap(p, q, dC);
        refreshPC(p, q);
    }
};

#ifdef LOCAL
// Penalty (IV, PV) of an order, from scratch.
void penaltyOf(const vector<int> &perm, ll &IV, ll &PV) {
    vector<int> pos(N);
    IV = 0, PV = 0;
    for (int p = 0; p < N; ++p) pos[perm[p]] = p, IV += ivAt(perm[p], p);
    for (int e = 0; e < M; ++e) PV += SOFT_PD ? max(0, pos[eu[e]] - pos[ev[e]]) : pos[eu[e]] > pos[ev[e]];
}
// Debug check of the soft state: a permutation within budget whose incremental arrays and
// cost/G/E/IV/PV match a full recomputation. Validity (intervals, precedence) not required.
void checkSoft(const SoftState &s, const char *where) {
    bool ok = (int)s.perm.size() == N && s.PO[0] == 0 && s.PP[0] == 0 && s.PC[0] == 0;
    vector<char> seen(N, 0);
    for (int p = 0; p < N && ok; ++p) {
        const int a = s.perm[p];
        ok &= a >= 0 && a < N && !seen[a];
        if (!ok) break;
        seen[a] = 1;
        ok &= s.pos[a] == p && s.PO[p + 1] == s.PO[p] + O[a] && s.PP[p + 1] == s.PP[p] + pin[a] &&
            s.slR[p] == hi[a] - 1 - p && s.slL[p] == p - (lo[a] - 1) && s.PC[p + 1] == s.PC[p] + conAgent[a];
    }
    ll cost = -1, Gm = 0, Em = 0, IV = -1, PV = -1;
    if (ok) {
        cost = costOf(s.perm);
        for (int k = 0; k + 1 < N; ++k) Gm += S(s.perm[k], s.perm[k + 1]), Em += R(s.perm[k], s.perm[k + 1]);
        penaltyOf(s.perm, IV, PV);
    }
    const bool okVal = ok && cost == s.cost && cost <= B && Gm == s.Gm && Em == s.Em && IV == s.IV && PV == s.PV;
    if (!okVal) {
        ++saCheckFailures;
        cerr << "SOFT CHECK FAILED at " << where << ": " << (ok ? "" : "perm/pos/prefix mismatch ") << "cost "
            << s.cost << " vs " << cost << " (B " << B << ") G " << s.Gm << " vs " << Gm << " E " << s.Em << " vs "
            << Em << " IV " << s.IV << " vs " << IV << " PV " << s.PV << " vs " << PV << "\n";
    }
}
#else
inline void checkSoft(const SoftState &, const char *) {}
#endif
#endif

// ---------------------------------------------------------------------------
// End-game polish (M10b): descent on the SA's best order that applies only valid,
// within-budget moves with exact Δf > 1e-12. Neighbourhood (E-54, tools/polish_check.py):
// block exchange A = perm[i..j], B = perm[j+1..k] with a = perm[i−1], x1 = perm[i],
// xe = perm[j], y1 = perm[j+1], ye = perm[k], c = perm[k+1]; new edges a→y1, ye→x1, xe→c;
// every triple where two of the three new edges are candidate edges:
//   G1 y1 ∈ succ(a), ye ∈ pred(x1); G2 y1 ∈ succ(a), c ∈ succ(xe); G3 ye ∈ pred(x1), xe ∈ pred(c)
// plus the position swaps that make a candidate edge (a, b) adjacent (as sampleTargeted).
// POLISH_STRAT 0: first improvement, re-scanning the same row after a move; 1: the best
// move among those generated for the row. Sweeps over rows i = 0..N−1 until one applies nothing.
// ---------------------------------------------------------------------------
#ifndef POLISH
#define POLISH 1
#endif
#ifndef POLISH_RES
#define POLISH_RES 0.03  // s reserved for the polish at the end of the timed SA (M10b)
#endif
#ifndef POLISH_STRAT
#define POLISH_STRAT 0
#endif
#ifndef POLISH_REBUILD
#define POLISH_REBUILD 0  // 1: rebuild the candidate lists with λ from the best order's Q+G
#endif

#if POLISH
// Exact Δf (libm log1p; the polish is not hot code).
inline double deltaFExact(ll qgM, ll dG, ll dE, ll dC) {
    double dg = 0;
    if (dG != 0) dg = (qgM > 0 && qgM + dG > 0) ? log1p((double)dG / (double)qgM) : lnQG(qgM + dG) - lnQG(qgM);
    return dg - (double)dC / (double)B - 0.002e-3 * (double)dE;
}

vector<int> polishOrder(const vector<int> &start, double deadline) {
    SAState s;
    s.initSA(start);
    const int K = candK;
    long long moves = 0, sweeps = 0, evals = 0, swapMoves = 0;
    [[maybe_unused]] const double t0 = elapsed(), f0 = fOf(s.Gm, s.Em, s.cost);
#ifdef LOCAL
    long long checkEvery = 0;
    if (const char *ev = getenv("SA_CHECK_EVERY")) checkEvery = atoll(ev);
#endif
    // Best move of the current row (POLISH_STRAT 1); bt = 0 none, 1 block, 2 swap.
    int bt = 0, bi = 0, bj = 0, bk = 0;
    ll bdC = 0, bdG = 0, bdE = 0;
    double bdf = 1e-12;
    auto commit = [&](int type, int i, int j, int k, ll dC, ll dG, ll dE) {
        if (type == 1) s.apply(i, j, k, dC);
        else s.applySwap(i, k, dC), ++swapMoves;
        s.Gm += dG, s.Em += dE;
        ++moves;
#ifdef LOCAL
        if (checkEvery > 0) checkSA(s, "polish");
#endif
        };
    // Returns true if the move was applied (strategy 0); strategy 1 only records the best.
    auto tryBlock = [&](int i, int j, int k) -> bool {
        ++evals;
        const ll dC = s.delta(i, j, k);
        if (s.cost + dC > B) return false;
        ll dG, dE;
        s.deltaGE(i, j, k, dG, dE);
        const double df = deltaFExact(QsumM + s.Gm, dG, dE, dC);
        if (df <= bdf || !s.valid(i, j, k)) return false;
        if (POLISH_STRAT == 0) return commit(1, i, j, k, dC, dG, dE), true;
        bt = 1, bi = i, bj = j, bk = k, bdC = dC, bdG = dG, bdE = dE, bdf = df;
        return false;
        };
    auto trySwap = [&](int p, int q) -> bool {
        if (p > q) swap(p, q);
        if (p < 0 || q >= N || q - p < 2) return false;
        ++evals;
        const ll dC = s.swapDelta(p, q);
        if (s.cost + dC > B) return false;
        ll dG, dE;
        s.swapDeltaGE(p, q, dG, dE);
        const double df = deltaFExact(QsumM + s.Gm, dG, dE, dC);
        if (df <= bdf || !s.swapValid(p, q)) return false;
        if (POLISH_STRAT == 0) return commit(2, p, 0, q, dC, dG, dE), true;
        bt = 2, bi = p, bk = q, bdC = dC, bdG = dG, bdE = dE, bdf = df;
        return false;
        };
    // Scans the moves of row i; true if one was applied.
    auto scanRow = [&](int i) -> bool {
        bt = 0, bdf = 1e-12;
        const int x1 = s.perm[i];
        const int *px1 = &candPred[(size_t)x1 * K];
        if (i >= 1) {
            const int a = s.perm[i - 1];
            const int *sa = &candSucc[(size_t)a * K];
            for (int t = 0; t < K; ++t) {
                const int j = s.pos[sa[t]] - 1;  // y1 = sa[t] starts B
                if (j < i) continue;
                for (int u = 0; u < K; ++u) {  // G1: ye ∈ pred(x1) ends B
                    const int k = s.pos[px1[u]];
                    if (k > j && tryBlock(i, j, k)) return true;
                }
                const int *sxe = &candSucc[(size_t)s.perm[j] * K];
                for (int u = 0; u < K; ++u) {  // G2: c ∈ succ(xe) follows B
                    const int k = s.pos[sxe[u]] - 1;
                    if (k > j && tryBlock(i, j, k)) return true;
                }
            }
        }
        for (int u = 0; u < K; ++u) {  // G3: ye ∈ pred(x1) ends B, xe ∈ pred(c) ends A
            const int k = s.pos[px1[u]];
            if (k < i + 1 || k > N - 2) continue;
            const int *pc = &candPred[(size_t)s.perm[k + 1] * K];
            for (int v = 0; v < K; ++v) {
                const int j = s.pos[pc[v]];
                if (j >= i && j < k && tryBlock(i, j, k)) return true;
            }
        }
        // Swaps making a candidate edge adjacent: (a = perm[i], b ∈ succ(a)) and (a ∈ pred(b), b = perm[i]).
        const int *sx = &candSucc[(size_t)x1 * K];
        for (int t = 0; t < K; ++t) {
            const int pb = s.pos[sx[t]];
            if (trySwap(i + 1, pb) || trySwap(i, pb - 1)) return true;
        }
        for (int t = 0; t < K; ++t) {
            const int pa = s.pos[px1[t]];
            if (trySwap(pa + 1, i) || trySwap(i - 1, pa)) return true;
        }
        if (bt) {
            commit(bt, bi, bj, bk, bdC, bdG, bdE);
            return true;
        }
        return false;
        };
    bool timeUp = false, improved = true;
    while (improved && !timeUp) {
        improved = false;
        ++sweeps;
        for (int i = 0; i < N; ++i) {
            if (elapsed() >= deadline) {
                timeUp = true;
                break;
            }
            while (scanRow(i)) {
                improved = true;
                if (elapsed() >= deadline) break;
            }
        }
    }
    checkSA(s, "polish end");
#ifdef LOCAL
    cerr << fixed << setprecision(6) << "polish: moves " << moves << " (swaps " << swapMoves << ") sweeps " << sweeps
        << " evals " << evals << " f " << f0 << " -> " << fOf(s.Gm, s.Em, s.cost) << " time "
        << (elapsed() - t0) * 1e3 << " ms" << (timeUp ? " TIME UP" : "") << "\n";
#endif
    return s.perm;
}
#endif

// Anneals from a valid start until TIME_LIMIT. Returns the best-f order seen (the start
// itself if SA cannot run). The caller re-checks the result with fullEval.
vector<int> anneal(const vector<int> &start) {
    if (N < 2 || elapsed() >= TIME_LIMIT) return start;
    SAState cur;
    cur.initSA(start);
    if (cur.cost > B || !fullEval(start).valid) return start;  // SA keeps Cost ≤ B: needs a valid start
    checkSA(cur, "start");
#ifndef SA_SEED
#define SA_SEED 0x9E3779B97F4A7C15ULL
#endif
    FastRng R(SA_SEED);  // -DSA_SEED=... for seed-averaged screening (tools/sweep.py)
    if (TGT_PCT > 0) buildCandidates((double)(QsumM + cur.Gm) * 1e-3);
    setMoveMix();

#ifdef LOCAL
    long long checkEvery = 0;  // SA_CHECK_EVERY=K: full state check every K iterations (stress)
    if (const char *ev = getenv("SA_CHECK_EVERY")) checkEvery = atoll(ev);
#endif

    // Temperature calibration: median |Δf| over sampled valid, within-budget moves.
    vector<double> samp;
    samp.reserve(4000);
    long long calValid = 0;  // valid within-budget moves seen (including Δf = 0)
    for (int t = 0; t < 40000 && (int)samp.size() < 4000; ++t) {
        Move m;
        sampleAny(R, m, cur);
        ll dC, dG, dE;
        if (m.isSwap) {
            dC = cur.swapDelta(m.i, m.k);
            if (cur.cost + dC > B || !cur.swapValid(m.i, m.k)) continue;
            cur.swapDeltaGE(m.i, m.k, dG, dE);
        }
        else {
            dC = cur.delta(m.i, m.j, m.k);
            if (cur.cost + dC > B || !cur.valid(m.i, m.j, m.k)) continue;
            cur.deltaGE(m.i, m.j, m.k, dG, dE);
        }
        ++calValid;
        double df = fabs(deltaF(QsumM + cur.Gm, dG, dE, dC));
        if (df > 0 && df < 1e3) samp.push_back(df);
    }
    // No valid move in 40000 samples (e.g. a fully pinned order): SA cannot move.
    if (calValid == 0) return start;
    double T0 = 1e-3;
    if (!samp.empty()) {
        nth_element(samp.begin(), samp.begin() + samp.size() / 2, samp.end());
        T0 = samp[samp.size() / 2] * T0MUL;
    }
    const double T_END = T0 * TENDR;
    checkSA(cur, "calibration");

    double curF = fOf(cur.Gm, cur.Em, cur.cost);
    double bestF = curF;
    [[maybe_unused]] const double startF = curF;
    vector<int> best = cur.perm;

    const double tStart = elapsed();
#if POLISH
    const double saStop = TIME_LIMIT - POLISH_RES;  // reserve for the end-game polish (M10b)
#else
    const double saStop = TIME_LIMIT;
#endif
    const double span = max(1e-9, saStop - tStart);
    double T = T0;
    long long iters = 0, accepted = 0, improvedBest = 0, budgetRej = 0, validRej = 0;
#ifdef LOCAL
    long long swapAccepted = 0, swapValidRej = 0;
#endif
    const long long RESYNC = 1 << 20;  // accepted moves between full recomputations
    long long nextResync = RESYNC;
    double frac = 0, runStart = 0, runBestF = curF, lastImp = 0, Trun0 = T0;
    [[maybe_unused]] int restarts = 0;
#if SOFT
    // Soft phase (M11d): skipped when the instance has no interval or precedence constraint.
    [[maybe_unused]] long long softIters = 0, softAcc = 0, softFeasAcc = 0, softFeasEnter = 0, softBudRej = 0;
    [[maybe_unused]] double softEndFrac = -1, softBestAtEnd = 0, softTime = 0;
    [[maybe_unused]] ll softIVatF = -1, softPVatF = -1;
    [[maybe_unused]] int softEnd = 0;  // 0 not run, 1 feasible switch, 2 grace fallback, 3 time up
    [[maybe_unused]] int softRepaired = 0;  // grace fallback: 1 repaired soft order used, −1 repair failed
    {
        bool anyCon = M > 0;
        conAgent.assign(N, 0);
        for (int a = 0; a < N; ++a)
            if (lo[a] > 1 || hi[a] < N) conAgent[a] = 1, anyCon = true;
        if (anyCon && SOFT_F > 0) {
            SoftState sc;
            sc.initSoft(cur.perm);
            checkSoft(sc, "soft start");
#ifdef LOCAL
            long long bruteEvery = 0, bruteCnt = 0;  // SOFT_BRUTE=K: brute-force ΔIV/ΔPV of every K-th proposal
            if (const char *ev = getenv("SOFT_BRUTE")) bruteEvery = atoll(ev);
#endif
            const double mu0 = SOFT_M0 * T0, lmu = log((double)SOFT_M1 / (double)SOFT_M0) / SOFT_F;
            double mu = mu0;
            [[maybe_unused]] const double tSoft0 = elapsed();
            const long long it0 = iters, acc0 = accepted;
            bool feasible = sc.IV == 0 && sc.PV == 0;  // the start is valid
            while (true) {
                if ((iters & 255) == 0) {
#ifdef FIXED_ITERS
                    if (iters >= (long long)FIXED_ITERS) {
                        softEnd = 3;
                        break;
                    }
                    frac = (double)iters / (double)FIXED_ITERS;
#else
                    const double now = elapsed();
                    if (now >= saStop) {
                        softEnd = 3;
                        break;
                    }
                    frac = (now - tStart) / span;
#endif
                    T = T0 * pow(T_END / T0, frac);  // the global schedule (runStart = 0)
                    mu = mu0 * exp(lmu * frac);       // keeps growing past SOFT_F
                    if (SOFT_MT) mu *= T / T0;
                    if (frac >= SOFT_F) {
                        if (softIVatF < 0) softIVatF = sc.IV, softPVatF = sc.PV;
                        if (feasible) {
                            softEnd = 1;
                            break;
                        }
                        if (frac >= SOFT_F + SOFT_GRACE) {
                            softEnd = 2;
                            break;
                        }
                    }
                }
                ++iters;
                Move m;
                sampleAny(R, m, sc);
                const ll dC = m.isSwap ? sc.swapDelta(m.i, m.k) : sc.delta(m.i, m.j, m.k);
                if (sc.cost + dC > B) {
                    ++softBudRej;
                    continue;
                }
                ll dG, dE;
                if (m.isSwap) sc.swapDeltaGE(m.i, m.k, dG, dE);
                else sc.deltaGE(m.i, m.j, m.k, dG, dE);
                const double df = deltaF(QsumM + sc.Gm, dG, dE, dC);
                // Metropolis on dg = df − μ·(ΔIV + SOFT_PW·ΔPV). Exact pre-filters: ΔIV ≥ −IV and
                // ΔPV ≥ −PV bound dg from above, and the acceptance test is monotone in dg, so
                // rejecting on a bound gives the same decision as on dg itself.
                const double u = (double)m.ru * 0x1p-32;
                auto rejects = [&](double g) {
#ifndef EXACTMATH
                    return g < 0 && (g < -30 * T || u >= fastExpNeg(-g / T));
#else
                    return g < 0 && (g < -30 * T || u >= exp(g / T));
#endif
                    };
                const double pvBound = SOFT_PW * (double)sc.PV;
#ifdef LOCAL
                const bool brute = bruteEvery > 0 && ++bruteCnt % bruteEvery == 0;
#else
                const bool brute = false;
#endif
                if (!brute && rejects(df + mu * ((double)sc.IV + pvBound))) continue;
                const ll dIV = m.isSwap ? sc.swapDIV(m.i, m.k) : sc.blockDIV(m.i, m.j, m.k);
                if (!brute && rejects(df - mu * ((double)dIV - pvBound))) continue;
                const ll dPV = m.isSwap ? sc.swapDPV(m.i, m.k) : sc.blockDPV(m.i, m.j, m.k);
#ifdef LOCAL
                if (brute) {
                    vector<int> q = sc.perm;
                    if (m.isSwap) swap(q[m.i], q[m.k]);
                    else rotate(q.begin() + m.i, q.begin() + m.j + 1, q.begin() + m.k + 1);
                    ll iv0, pv0, iv1, pv1;
                    penaltyOf(sc.perm, iv0, pv0), penaltyOf(q, iv1, pv1);
                    if (iv1 - iv0 != dIV || pv1 - pv0 != dPV) {
                        ++saCheckFailures;
                        cerr << "SOFT BRUTE FAILED " << (m.isSwap ? "swap" : "block") << " i " << m.i << " j " << m.j
                            << " k " << m.k << " dIV " << dIV << " vs " << iv1 - iv0 << " dPV " << dPV << " vs "
                            << pv1 - pv0 << "\n";
                    }
                    // The pre-filters must never reject a move that dg accepts.
                    const double g = df - mu * ((double)dIV + SOFT_PW * (double)dPV);
                    if (!rejects(g) && (rejects(df + mu * ((double)sc.IV + pvBound)) ||
                        rejects(df - mu * ((double)dIV - pvBound)))) {
                        ++saCheckFailures;
                        cerr << "SOFT PREFILTER FAILED dg " << g << "\n";
                    }
                }
#endif
                if (rejects(df - mu * ((double)dIV + SOFT_PW * (double)dPV))) continue;
                if (m.isSwap) sc.applySwapSoft(m.i, m.k, dC);
                else sc.applySoft(m.i, m.j, m.k, dC);
                sc.Gm += dG, sc.Em += dE, sc.IV += dIV, sc.PV += dPV;
                ++accepted;
                const bool nowFeas = sc.IV == 0 && sc.PV == 0;
                if (nowFeas) {  // a valid order (Cost ≤ B always holds): candidate for the global best
                    softFeasEnter += !feasible;
                    ++softFeasAcc;
                    const double f = fOf(sc.Gm, sc.Em, sc.cost);
                    if (f > bestF) bestF = f, best = sc.perm, ++improvedBest;
                }
                feasible = nowFeas;
#ifdef LOCAL
                if (checkEvery > 0 && (accepted - acc0) % checkEvery == 0) checkSoft(sc, "soft stress");
#endif
                if (accepted >= nextResync) {
                    nextResync += RESYNC;
                    checkSoft(sc, "soft resync");
                    sc.cost = costOf(sc.perm);
                    sc.recomputeGE();
                    sc.recomputePen();
                    feasible = sc.IV == 0 && sc.PV == 0;
                }
                if (feasible && frac >= SOFT_F) {
                    softEnd = 1;
                    break;
                }
            }
            checkSoft(sc, "soft end");
#ifdef LOCAL
            cerr << fixed << setprecision(6) << "SOFT state at end: f " << fOf(sc.Gm, sc.Em, sc.cost) << " IV " << sc.IV
                << " PV " << sc.PV << " mu/T " << mu / T << "\n";
#endif
            softIters = iters - it0, softAcc = accepted - acc0, softEndFrac = frac, softBestAtEnd = bestF;
            softTime = elapsed() - tSoft0;
            // Hard phase from the feasible soft state, else (grace fallback / time up) from the best order.
            if (softEnd == 1) cur.initSA(sc.perm);
            else {
                bool repaired = false;
                if (SOFT_REPAIR && softEnd == 2) {
                    // Repair the soft order: greedy EDF-safe construction preferring soft positions.
                    for (int p = 0; p < N; ++p) skey[sc.perm[p]] = p;
                    const vector<int> rep = greedyConstruct();
                    const Eval er = rep.empty() ? Eval() : fullEval(rep);
                    if (er.valid) {
                        cur.initSA(rep), repaired = true, softRepaired = 1;
                        const double f = fOf(cur.Gm, cur.Em, cur.cost);
                        if (f > bestF) bestF = f, best = cur.perm, ++improvedBest;
                    }
                    else softRepaired = -1;
                }
                if (!repaired) cur.initSA(best);
            }
            checkSA(cur, "soft switch");
            curF = fOf(cur.Gm, cur.Em, cur.cost);
            runBestF = curF, lastImp = frac;
        }
    }
#endif
    while (true) {
        if ((iters & 255) == 0) {
#ifdef FIXED_ITERS  // deterministic mode (M7): fixed iteration budget, output independent of speed
            if (iters >= (long long)FIXED_ITERS) break;
            frac = (double)iters / (double)FIXED_ITERS;
#else
            double now = elapsed();
            if (now >= saStop) break;
            frac = (now - tStart) / span;
#endif
            if (RS_STAG > 0 && frac - lastImp > RS_STAG && 1 - frac > RS_MINLEFT) {  // M9c restart
                if (RS_MODE == 0) cur.initSA(start);
                else cur.initSA(best), randomWalk(cur, R, RS_KICK);
                checkSA(cur, "restart");
                curF = fOf(cur.Gm, cur.Em, cur.cost);
                if (curF > bestF) bestF = curF, best = cur.perm, ++improvedBest;
                runBestF = curF, runStart = lastImp = frac, Trun0 = T0 * RS_T;
                ++restarts;
            }
            T = Trun0 * pow(T_END / Trun0, (frac - runStart) / (1 - runStart));
        }
        ++iters;
        Move m;
        sampleAny(R, m, cur);
        const ll dC = m.isSwap ? cur.swapDelta(m.i, m.k) : cur.delta(m.i, m.j, m.k);
        if (cur.cost + dC > B) {
            ++budgetRej;
            continue;
        }
        ll dG, dE;
        if (m.isSwap) cur.swapDeltaGE(m.i, m.k, dG, dE);
        else cur.deltaGE(m.i, m.j, m.k, dG, dE);
        double df = deltaF(QsumM + cur.Gm, dG, dE, dC);
        if (df < 0) {
            if (df < -30 * T) continue;
#ifndef EXACTMATH
            if ((double)m.ru * 0x1p-32 >= fastExpNeg(-df / T)) continue;
#else
            if ((double)m.ru * 0x1p-32 >= exp(df / T)) continue;
#endif
        }
        if (m.isSwap ? !cur.swapValid(m.i, m.k) : !cur.valid(m.i, m.j, m.k)) {
            ++validRej;
#ifdef LOCAL
            if (m.isSwap) ++swapValidRej;
#endif
            continue;
        }
        if (m.isSwap) cur.applySwap(m.i, m.k, dC);
        else cur.apply(m.i, m.j, m.k, dC);
        cur.Gm += dG, cur.Em += dE;
        ++accepted;
#ifdef LOCAL
        if (m.isSwap) ++swapAccepted;
#endif
        curF = fOf(cur.Gm, cur.Em, cur.cost);
        if (curF > runBestF) runBestF = curF, lastImp = frac;
        if (curF > bestF) {
            bestF = curF;
            best = cur.perm;
            ++improvedBest;
        }
#ifdef LOCAL
        if (checkEvery > 0 && iters % checkEvery == 0) checkSA(cur, "stress");
#endif
        if (accepted >= nextResync) {
            nextResync += RESYNC;
#ifdef LOCAL
            checkSA(cur, "resync");
#endif
            cur.cost = costOf(cur.perm);
            cur.recomputeGE();
            curF = fOf(cur.Gm, cur.Em, cur.cost);
        }
    }
    checkSA(cur, "end");
#if POLISH
    if (N >= 3 && candK > 0) {
        if (POLISH_REBUILD) {
            SAState b;
            b.initSA(best);
            buildCandidates((double)(QsumM + b.Gm) * 1e-3);
        }
#ifdef FIXED_ITERS
        best = polishOrder(best, elapsed() + TIME_LIMIT);  // to a local optimum (safety deadline only)
#else
        best = polishOrder(best, TIME_LIMIT);
#endif
    }
#endif
#ifdef LOCAL
    {
        SAState b;
        b.initSA(best);
        checkSA(b, "best");
        cerr << fixed << setprecision(6) << "SA: T0 " << T0 << " (samples " << samp.size() << ") iters " << iters
            << " accepted " << accepted << " (" << 100.0 * accepted / max(1LL, iters) << "%) budgetRej "
            << budgetRej << " validRej " << validRej << " newBest " << improvedBest << " | swaps: accepted "
            << swapAccepted << " validRej " << swapValidRej << " | calValid " << calValid << "\n"
            << "SA: start f " << startF << " best f " << bestF << " final f "
            << curF << " time " << tStart << " -> " << elapsed() << " (" << iters / max(1e-9, elapsed() - tStart)
            << " it/s)  checkFailures " << saCheckFailures << "  restarts " << restarts << "\n";
#if SOFT
        if (softEnd) {
            const double hardTime = max(1e-9, elapsed() - tStart - softTime);
            cerr << "SOFT: end " << (softEnd == 1 ? "feasible" : softEnd == 2 ? "GRACE-FALLBACK" : "time-up")
                << " at frac " << softEndFrac << " iters " << softIters << " accepted " << softAcc << " ("
                << 100.0 * softAcc / max(1LL, softIters) << "%) budgetRej " << softBudRej << " feasibleAcc "
                << softFeasAcc << " feasEnter " << softFeasEnter << " IV/PV at SOFT_F " << softIVatF << "/"
                << softPVatF << " | best f at soft end " << softBestAtEnd << " final best " << bestF
                << " repaired " << softRepaired << " | soft " << softIters / max(1e-9, softTime) << " it/s, hard "
                << (iters - softIters) / hardTime << " it/s\n";
        }
        else cerr << "SOFT: skipped (no constraints)\n";
#endif
    }
#endif
    return best;
}

int main(int argc, char **argv) {
    readInput();

    // Local check mode: `main ORDER_FILE < instance` evaluates the given order
    // (1-based ids) with fullEval and prints scorer-style lines to stderr.
    // The judge never passes arguments.
    if (argc >= 2) {
        ifstream f(argv[1]);
        vector<int> perm;
        ll x;
        while (f >> x) perm.push_back((int)x - 1);
        printEval(fullEval(perm), cerr);
        return 0;
    }

    vector<int> init = buildInitial();
    Eval eInit = fullEval(init);
    vector<int> sa = eInit.valid ? anneal(init) : init;
    Eval eSA = fullEval(sa);
    // Hard rule (IM-7): print only an order checked by fullEval. Take the valid one with
    // more points; if neither is valid, the initial (lowest-cost) order is the best we have.
    const vector<int> &out = (eSA.valid && (!eInit.valid || eSA.points >= eInit.points)) ? sa : init;
#ifdef LOCAL
    cerr << "initial: ";
    printEval(eInit, cerr);
    cerr << "SA best: ";
    printEval(eSA, cerr);
    cerr << "printed " << (&out == &sa ? "SA" : "initial") << "  time " << elapsed() << "\n";
#endif
    printOrder(out);
}
