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
    explicit Reader(FILE* f) {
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
    const char* reason = "";
    ll cost = 0;
    ll Gm = 0, Em = 0;  // gain and risk in thousandths
    ld points = 0;
};

// Log-objective f = ln(Q+G) - Cost/B - 0.002*E (PLAN §1, IM-1). Monotone in points
// whenever Q+G > 0.
inline double logObjective(ll Gm, ll Em, ll cost) {
    return log((double)(QsumM + Gm) * 1e-3) - (double)cost / (double)B - 0.002 * 1e-3 * (double)Em;
}

Eval fullEval(const vector<int>& perm) {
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

void printEval(const Eval& e, ostream& os) {
    if (!e.valid) {
        os << "valid: no\nreason: " << e.reason << "\npoints: 0.0000000000\n";
        return;
    }
    os << "valid: yes\ncost: " << e.cost << " / " << B << "\n"
       << fixed << setprecision(6) << "gain: " << (ld)e.Gm / 1000 << "\nrisk: " << (ld)e.Em / 1000 << "\n"
       << setprecision(10) << "points: " << e.points << "\n";
}

void printOrder(const vector<int>& perm) {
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
#define TLIM 4.5
#endif
const double TIME_LIMIT = TLIM;  // search stop (IM-11); -DTLIM=... only for local long-run references
// Window DP polish after SA (M8): SA stops DP_TIME seconds early to leave it time. -DDP_OFF disables it.
#ifndef DP_TIME
#define DP_TIME 0.3
#endif
#ifdef DP_OFF
const double SA_LIMIT = TIME_LIMIT;
#else
const double SA_LIMIT = TIME_LIMIT - DP_TIME;
#endif
mt19937_64 rng(20261210);  // fixed seed: runs are reproducible

ll costOf(const vector<int>& perm) {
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
bool edfComplete(int k0, const vector<char>& placed, const vector<int>& rem, vector<int>* out) {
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
    ll cost = 0;

    void init(const vector<int>& p) {
        perm = p;
        pos.assign(N, 0);
        PO.assign(N + 1, 0), PP.assign(N + 1, 0);
        refresh(0, N - 1);
        cost = costOf(perm);
    }
    void refresh(int from, int to) {
        for (int p = from; p <= to; ++p) {
            pos[perm[p]] = p;
            PO[p + 1] = PO[p] + O[perm[p]];
            PP[p + 1] = PP[p] + pin[perm[p]];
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
            if (p + lenB > hi[perm[p]] - 1) return false;
        for (int p = j + 1; p <= k; ++p)
            if (p - lenA < lo[perm[p]] - 1) return false;
        if (lenA <= lenB) {
            for (int p = i; p <= j; ++p)
                for (int s : succs[perm[p]])
                    if (pos[s] > j && pos[s] <= k) return false;
        } else {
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
void checkState(const CostLS& s, const char* where) {
    Eval e = fullEval(s.perm);
    bool okStruct = e.valid || string(e.reason) == "token-cost budget exceeded";
    bool okPos = true;
    for (int p = 0; p < N; ++p) okPos &= s.pos[s.perm[p]] == p && s.PO[p + 1] == s.PO[p] + O[s.perm[p]];
    if (!okStruct || !okPos || e.cost != s.cost)
        cerr << "STATE CHECK FAILED at " << where << ": " << e.reason << " cost " << s.cost << " vs " << e.cost
             << (okPos ? "" : " pos/prefix mismatch") << "\n";
}
#else
inline void checkState(const CostLS&, const char*) {}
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
        } else {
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
struct SAState : CostLS {
    ll Gm = 0, Em = 0;

    void initSA(const vector<int>& p) {
        init(p);
        recomputeGE();
    }
    void recomputeGE() {
        Gm = Em = 0;
        for (int k = 0; k + 1 < N; ++k) Gm += S(perm[k], perm[k + 1]), Em += R(perm[k], perm[k + 1]);
    }
    // ΔG and ΔE of the block exchange: edges (π[i−1],π[i]), (π[j],π[j+1]), (π[k],π[k+1])
    // become (π[i−1],π[j+1]), (π[k],π[i]), (π[j],π[k+1]); the outer ones only if they exist.
    void deltaGE(int i, int j, int k, ll& dG, ll& dE) const {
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
    void swapDeltaGE(int p, int q, ll& dG, ll& dE) const {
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
    explicit FastRng(uint64_t seed) : s(seed ? seed : 88172645463325252ULL) {}
    inline uint64_t next() {
        s ^= s >> 12, s ^= s << 25, s ^= s >> 27;
        return s * 2685821657736338717ULL;
    }
    inline uint32_t below(uint32_t n) { return (uint32_t)(((next() >> 32) * (uint64_t)n) >> 32); }
    inline double unit() { return (double)(next() >> 11) * (1.0 / 9007199254740992.0); }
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
#define TENDR 1e-3
#endif
const uint32_t SWAP_PCT = SWAP_PCT_V;  // % of SA moves that are position swaps (E-8)

// Block length: 1 (15%), 2..4 (20%), 5..12 (30%), 13..LMAX (35%); mix tuned in E-13/E-16.
inline int sampleLen(FastRng& r) {
    uint32_t x = r.below(100);
    if (x < L1) return 1;
    if (x < L2) return 2 + (int)r.below(3);   // 2..4
    if (x < L3) return 5 + (int)r.below(8);   // 5..12
    return 13 + (int)r.below(LMAX - 12);      // 13..LMAX
}

// Samples a block exchange (i, j, k) with lenA + lenB ≤ N. Requires N ≥ 2.
inline void sampleMove(FastRng& r, int& i, int& j, int& k) {
    int lenA = min(sampleLen(r), N - 1);
    int lenB = min(sampleLen(r), N - lenA);
    i = (int)r.below((uint32_t)(N - lenA - lenB + 1));
    j = i + lenA - 1;
    k = j + lenB;
}

// Swap distance d = q − p ≥ 2: short-biased (apply costs O(d)), occasionally long so
// agents can cross long pinned stretches (F-10).
inline int sampleDist(FastRng& r) {
    uint32_t x = r.below(100);
    if (x < D1) return 2 + (int)r.below(3);    // 2..4
    if (x < D2) return 5 + (int)r.below(12);   // 5..16
    if (x < D3) return 17 + (int)r.below(48);  // 17..64
    return 65 + (int)r.below(436);             // 65..500
}

// One SA move: a block exchange (i, j, k), or a position swap (p, q) = (i, k) with
// k − i ≥ 2 when isSwap. Requires N ≥ 2 (swaps only when N ≥ 3).
struct Move {
    bool isSwap;
    int i, j, k;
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
inline bool sampleTargeted(FastRng& r, const CostLS& st, Move& m) {
    int a, b;
    const int x = (int)r.below((uint32_t)N), t = (int)r.below((uint32_t)candK);
    if (r.next() & 1) a = x, b = candSucc[(size_t)x * candK + t];
    else b = x, a = candPred[(size_t)x * candK + t];
    const int pa = st.pos[a], pb = st.pos[b];
    if (pb == pa + 1) return false;
    if (r.below(100) < TGT_SWAP) {  // swap: put b at pa+1, or a at pb−1
        int p, q;
        if (r.next() & 1) p = pa + 1, q = pb;
        else p = pb - 1, q = pa;
        if (p > q) swap(p, q);
        if (p < 0 || q >= N || q - p < 2) return false;
        m.isSwap = true, m.i = p, m.k = q;
        return true;
    }
    m.isSwap = false;
    const int len = sampleLen(r);
    if (pb > pa + 1) {
        if (r.next() & 1) {  // move the block starting at b to right after a
            m.i = pa + 1, m.j = pb - 1, m.k = min(N - 1, pb + len - 1);
        } else {             // move the block ending at a to right before b
            m.j = pa, m.k = pb - 1, m.i = max(0, pa - len + 1);
        }
    } else {  // pb < pa: exchange [pb..j] and [j+1..pa] so a ends B and b starts A
        m.i = pb, m.k = pa;
        if (r.next() & 1) m.j = min(pa - 1, pb + len - 1);  // b-block of length len moves after a
        else m.j = max(pb, pa - len);                        // a-block of length len moves before b
    }
    return true;
}

inline void sampleAny(FastRng& r, Move& m, const CostLS& st) {
    if (candK > 0 && N >= 4 && r.below(100) < TGT_PCT && sampleTargeted(r, st, m)) return;
    if (N >= 3 && r.below(100) < SWAP_PCT) {
        m.isSwap = true;
        int d = min(sampleDist(r), N - 1);
        m.i = (int)r.below((uint32_t)(N - d));
        m.k = m.i + d;
        return;
    }
    m.isSwap = false;
    sampleMove(r, m.i, m.j, m.k);
}

#ifdef LOCAL
long long saCheckFailures = 0;
// Debug check: the SA state must be fully valid and match a full recomputation.
void checkSA(const SAState& s, const char* where) {
    Eval e = fullEval(s.perm);
    bool okPos = (int)s.perm.size() == N && s.PO[0] == 0 && s.PP[0] == 0;
    for (int p = 0; p < N && okPos; ++p)
        okPos &= s.pos[s.perm[p]] == p && s.PO[p + 1] == s.PO[p] + O[s.perm[p]] &&
                 s.PP[p + 1] == s.PP[p] + pin[s.perm[p]];
    bool okEval = e.valid && e.cost == s.cost && e.Gm == s.Gm && e.Em == s.Em;
    if (!okPos || !okEval) {
        ++saCheckFailures;
        cerr << "SA CHECK FAILED at " << where << ": " << (e.valid ? "valid" : e.reason) << " cost " << s.cost
             << " vs " << e.cost << " G " << s.Gm << " vs " << e.Gm << " E " << s.Em << " vs " << e.Em
             << (okPos ? "" : " pos/prefix mismatch") << "\n";
    }
}
#else
inline void checkSA(const SAState&, const char*) {}
#endif

// Anneals from a valid start until TIME_LIMIT. Returns the best-f order seen (the start
// itself if SA cannot run). The caller re-checks the result with fullEval.
vector<int> anneal(const vector<int>& start) {
    if (N < 2 || elapsed() >= SA_LIMIT) return start;
    SAState cur;
    cur.initSA(start);
    if (cur.cost > B || !fullEval(start).valid) return start;  // SA keeps Cost ≤ B: needs a valid start
    checkSA(cur, "start");
#ifndef SA_SEED
#define SA_SEED 0x9E3779B97F4A7C15ULL
#endif
    FastRng R(SA_SEED);  // -DSA_SEED=... for seed-averaged screening (tools/sweep.py)
    if (TGT_PCT > 0) buildCandidates((double)(QsumM + cur.Gm) * 1e-3);

#ifdef LOCAL
    long long checkEvery = 0;  // SA_CHECK_EVERY=K: full state check every K iterations (stress)
    if (const char* ev = getenv("SA_CHECK_EVERY")) checkEvery = atoll(ev);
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
        } else {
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
    const double span = max(1e-9, SA_LIMIT - tStart);
    double T = T0;
    long long iters = 0, accepted = 0, improvedBest = 0, budgetRej = 0, validRej = 0;
#ifdef LOCAL
    long long swapAccepted = 0, swapValidRej = 0;
#endif
    const long long RESYNC = 1 << 20;  // accepted moves between full recomputations
    long long nextResync = RESYNC;
    while (true) {
        if ((iters & 255) == 0) {
#ifdef FIXED_ITERS  // deterministic mode (M7): fixed iteration budget, output independent of speed
#ifndef FI_SCALE
#define FI_SCALE 1.0  // screening only: scale the iteration budget, e.g. to model time reserved for the DP
#endif
            const long long FI_N = (long long)((double)FIXED_ITERS * FI_SCALE);
            if (iters >= FI_N) break;
            double frac = (double)iters / (double)FI_N;
#else
            double now = elapsed();
            if (now >= SA_LIMIT) break;
            double frac = (now - tStart) / span;
#endif
            T = T0 * pow(T_END / T0, frac);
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
            if (R.unit() >= fastExpNeg(-df / T)) continue;
#else
            if (R.unit() >= exp(df / T)) continue;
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
             << " it/s)  checkFailures " << saCheckFailures << "\n";
    }
#endif
    return best;
}

// ---------------------------------------------------------------------------
// Window DP polish (M8): re-optimizes windows of DP_L consecutive positions exactly with a
// subset DP over the window's agents, on f linearized at the current state:
//   maximize Σ_path [S/λ − 0.002·R] − (1/B)·Σ_i pin_{w_i}·T_i,  λ = Q+G (reals),
// path edges = prv→w_1, w_i→w_{i+1}, w_L→nxt (outer ones only if they exist), and
// T_i = T_s + ΣO of the window agents placed before. pout·O and everything outside the
// window do not depend on the window's order. Precedence (window-internal predecessors
// placed first; outer predecessors are before s in a valid order) and the original
// intervals hold by construction; the budget and the exact f are checked in integers
// before a window is accepted, so the state stays valid.
// ---------------------------------------------------------------------------
#ifndef DP_L
#define DP_L 12
#endif
#ifndef DP_PASSES
#define DP_PASSES 50
#endif

struct DPStats {
    long long windows = 0, skipped = 0, differ = 0, improved = 0, budgetRej = 0, fRej = 0;
    int passes = 0;
    double fGain = 0;
};

#ifdef LOCAL
long long dpBruteChecks = 0, dpBruteFail = 0;
#endif
vector<int> dpPolish(const vector<int>& start, [[maybe_unused]] double deadline, DPStats& stt) {
    if (N < 2) return start;
    SAState st;
    st.initSA(start);
    if (st.cost > B) return start;
    const int LW = min(DP_L, N);
    const int FULLSZ = 1 << LW;
    static vector<double> dp;
    static vector<signed char> par;
    static vector<ll> sumO;
    static vector<char> live;
    dp.assign((size_t)FULLSZ * LW, 0), par.assign((size_t)FULLSZ * LW, -1);
    sumO.assign(FULLSZ, 0), live.assign(FULLSZ, 0);
    vector<int> idx(N, -1);
    const double NEG = -1e300;
    const int stride = max(1, LW / 2);
    double curF = fOf(st.Gm, st.Em, st.cost);
    // Dirty tracking: a window's argmax depends only on its agents, prv and nxt (Σ pin·T_s is
    // order-independent; λ drift is ignored), so a window already solved is skipped until a
    // position in [s−1, s+L] changes. stamp = accept counter at the last change of a position.
    vector<long long> changed(N, 0), checkedAt(N, -1);
    long long version = 0;
    int quietPasses = 0;  // consecutive passes without improvement (offsets alternate)
    for (int pass = 0; pass < DP_PASSES; ++pass) {
#ifdef LOCAL
        const double tPass = elapsed();
#endif
        bool passImproved = false, timeUp = false;
        const int off = (pass & 1) ? stride / 2 : 0;
        // window starts: 0 (covers the head), then off + m·stride, last one clipped to end at N
        for (int s = 0;;) {
#ifndef FIXED_ITERS
            if (elapsed() >= deadline) { timeUp = true; break; }
#endif
            const int L = min(LW, N - s);
            long long lastCh = 0;
            for (int p = max(0, s - 1); p <= min(N - 1, s + L); ++p) lastCh = max(lastCh, changed[p]);
            if (L >= 2 && checkedAt[s] >= lastCh) ++stt.skipped;
            else if (L >= 2) {
                ++stt.windows;
                checkedAt[s] = version;
                int W[32];
                for (int i = 0; i < L; ++i) W[i] = st.perm[s + i], idx[W[i]] = i;
                const int prv = s > 0 ? st.perm[s - 1] : -1, nxt = s + L < N ? st.perm[s + L] : -1;
                const ll Ts = L0 + st.PO[s];
                const ll qg = QsumM + st.Gm;
                const double invLam = qg > 0 ? 1.0 / (double)qg : 1.0;  // S/λ: both in thousandths
                const double invB = 1.0 / (double)B;
                double w[32][32], wP[32], wN[32];
                int predM[32], posOK[32];
                for (int i = 0; i < L; ++i) {
                    for (int j = 0; j < L; ++j)
                        w[i][j] = i == j ? 0 : S(W[i], W[j]) * invLam - 0.002e-3 * R(W[i], W[j]);
                    wP[i] = prv >= 0 ? S(prv, W[i]) * invLam - 0.002e-3 * R(prv, W[i]) : 0;
                    wN[i] = nxt >= 0 ? S(W[i], nxt) * invLam - 0.002e-3 * R(W[i], nxt) : 0;
                    predM[i] = 0;
                    for (int u : preds[W[i]])
                        if (idx[u] >= 0) predM[i] |= 1 << idx[u];
                    posOK[i] = 0;
                    for (int p = 0; p < L; ++p)
                        if (s + p >= lo[W[i]] - 1 && s + p <= hi[W[i]] - 1) posOK[i] |= 1 << p;
                }
                const int full = (1 << L) - 1;
                for (int m = 1; m <= full; ++m) sumO[m] = sumO[m & (m - 1)] + O[W[__builtin_ctz(m)]];
                fill(live.begin(), live.begin() + full + 1, 0);
                for (int m = 0; m <= full; ++m)
                    for (int i = 0; i < L; ++i) dp[(size_t)m * L + i] = NEG;
                for (int i = 0; i < L; ++i)
                    if (!predM[i] && (posOK[i] & 1)) {
                        dp[(size_t)(1 << i) * L + i] = wP[i] - (double)pin[W[i]] * (double)Ts * invB;
                        live[1 << i] = 1;
                    }
                for (int m = 1; m < full; ++m) {
                    if (!live[m]) continue;
                    const int p = __builtin_popcount(m);
                    const double Tm = (double)(Ts + sumO[m]) * invB;
                    int cand = 0;  // agents that can be placed next at position s + p
                    for (int v = 0; v < L; ++v)
                        if (!(m >> v & 1) && !(predM[v] & ~m) && (posOK[v] >> p & 1)) cand |= 1 << v;
                    if (!cand) continue;
                    const double* dm = &dp[(size_t)m * L];
                    for (int last = 0; last < L; ++last) {
                        const double base = dm[last];
                        if (base <= NEG) continue;
                        for (int c = cand; c; c &= c - 1) {
                            const int v = __builtin_ctz(c);
                            const int m2 = m | 1 << v;
                            const double val = base + w[last][v] - (double)pin[W[v]] * Tm;
                            double& d = dp[(size_t)m2 * L + v];
                            if (val > d) d = val, par[(size_t)m2 * L + v] = (signed char)last, live[m2] = 1;
                        }
                    }
                }
                int bl = -1;
                double bv = NEG;
                for (int i = 0; i < L; ++i) {
                    const double d = dp[(size_t)full * L + i];
                    if (d > NEG && d + wN[i] > bv) bv = d + wN[i], bl = i;
                }
#ifdef LOCAL
                if (L <= 8 && getenv("DP_BRUTE")) {  // optimality check of the DP against enumeration
                    int q[32];
                    iota(q, q + L, 0);
                    double best = NEG;
                    do {
                        int m = 0;
                        bool ok = true;
                        double val = 0;
                        ll T = Ts;
                        for (int t = 0; t < L && ok; ++t) {
                            const int v = q[t];
                            if ((predM[v] & ~m) || !(posOK[v] >> t & 1)) ok = false;
                            val += (t == 0 ? wP[v] : w[q[t - 1]][v]) - (double)pin[W[v]] * (double)T * invB;
                            T += O[W[v]], m |= 1 << v;
                        }
                        if (ok) best = max(best, val + wN[q[L - 1]]);
                    } while (next_permutation(q, q + L));
                    ++dpBruteChecks;
                    if (fabs(best - bv) > 1e-9 * max(1.0, fabs(best)) && !(best <= NEG && bv <= NEG)) {
                        ++dpBruteFail;
                        cerr << "DP BRUTE MISMATCH at s " << s << ": dp " << bv << " brute " << best << "\n";
                    }
                }
#endif
                if (bl >= 0) {
                    int ord[32];
                    for (int m = full, v = bl, t = L - 1; t >= 0; --t) {
                        ord[t] = v;
                        const int pv = par[(size_t)m * L + v];
                        m ^= 1 << v, v = pv;
                    }
                    bool same = true;
                    for (int t = 0; t < L; ++t) same &= W[ord[t]] == W[t];
                    if (!same) {
                        ++stt.differ;
                        // Exact integer Δ: window cost Σ pin·T (pout·O unchanged), and the path edges.
                        ll oldC = 0, newC = 0, T1 = Ts, T2 = Ts, dG = 0, dE = 0;
                        for (int t = 0; t < L; ++t) {
                            const int a = W[t], b = W[ord[t]];
                            oldC += pin[a] * T1, T1 += O[a];
                            newC += pin[b] * T2, T2 += O[b];
                        }
                        auto edges = [&](auto get, ll& g, ll& e) {
                            g = e = 0;
                            int last = prv;
                            for (int t = 0; t < L; ++t) {
                                const int a = get(t);
                                if (last >= 0) g += S(last, a), e += R(last, a);
                                last = a;
                            }
                            if (nxt >= 0) g += S(last, nxt), e += R(last, nxt);
                        };
                        ll gO, eO, gN, eN;
                        edges([&](int t) { return W[t]; }, gO, eO);
                        edges([&](int t) { return W[ord[t]]; }, gN, eN);
                        dG = gN - gO, dE = eN - eO;
                        const ll nc = st.cost + newC - oldC;
                        if (nc > B) ++stt.budgetRej;
                        else {
                            const double nf = fOf(st.Gm + dG, st.Em + dE, nc);
                            if (nf > curF + 1e-12) {
                                for (int t = 0; t < L; ++t) st.perm[s + t] = W[ord[t]];
                                st.refresh(s, s + L - 1);
                                st.cost = nc, st.Gm += dG, st.Em += dE;
                                ++version;
                                for (int t = 0; t < L; ++t) changed[s + t] = version;
                                checkedAt[s] = version;
                                stt.fGain += nf - curF;
                                curF = nf;
                                ++stt.improved;
                                passImproved = true;
                                checkSA(st, "dp window");
                            } else {
                                ++stt.fRej;
#ifdef LOCAL
                                double cl = 0;  // linear value of the current window order
                                for (int t = 0; t < L; ++t) {
                                    if (t == 0) cl += wP[0];
                                    else cl += w[t - 1][t];
                                }
                                cl += wN[L - 1];
                                for (int t = 0, T = 0; t < L; ++t) cl -= (double)pin[W[t]] * (double)(Ts + T) * invB, T += (int)O[W[t]];
                                if (getenv("DP_VERBOSE"))
                                    cerr << "  fRej s " << s << " linGain " << bv - cl << " exactGain " << nf - curF
                                         << " dG " << dG << " dE " << dE << " dC " << newC - oldC << "\n";
#endif
                            }
                        }
                    }
                }
                for (int i = 0; i < L; ++i) idx[W[i]] = -1;
            }
            if (s + L >= N) break;
            s = s == 0 && off > 0 ? off : s + stride;
            if (s + LW > N) s = max(0, N - LW);  // last window ends exactly at N
        }
        ++stt.passes;
#ifdef LOCAL
        cerr << "DP pass " << pass << " (off " << off << "): " << 1000 * (elapsed() - tPass) << " ms, improved so far "
             << stt.improved << "\n";
#endif
        if (timeUp) break;
        quietPasses = passImproved ? 0 : quietPasses + 1;
        if (quietPasses >= 2) break;  // both offsets tried without improvement
    }
    return st.perm;
}

int main(int argc, char** argv) {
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
#ifndef DP_OFF
    DPStats dps;
    [[maybe_unused]] const double tDP = elapsed();
    if (fullEval(sa).valid) sa = dpPolish(sa, TIME_LIMIT, dps);  // needs a valid start (Cost <= B)
#ifdef LOCAL
    cerr << "DP polish: passes " << dps.passes << " windows " << dps.windows << " skipped " << dps.skipped << " differ " << dps.differ
         << " improved " << dps.improved << " budgetRej " << dps.budgetRej << " fRej " << dps.fRej << " f gain "
         << setprecision(9) << dps.fGain << " time " << 1000 * (elapsed() - tDP) << " ms  bruteChecks "
         << dpBruteChecks << " bruteFail " << dpBruteFail << " checkFailures " << saCheckFailures << "\n";
#endif
#endif
    Eval eSA = fullEval(sa);
    // Hard rule (IM-7): print only an order checked by fullEval. Take the valid one with
    // more points; if neither is valid, the initial (lowest-cost) order is the best we have.
    const vector<int>& out = (eSA.valid && (!eInit.valid || eSA.points >= eInit.points)) ? sa : init;
#ifdef LOCAL
    cerr << "initial: ";
    printEval(eInit, cerr);
    cerr << "SA best: ";
    printEval(eSA, cerr);
    cerr << "printed " << (&out == &sa ? "SA" : "initial") << "  time " << elapsed() << "\n";
#endif
    printOrder(out);
}
