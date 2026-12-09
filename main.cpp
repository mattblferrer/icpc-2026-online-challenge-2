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
vector<int> Sm, Rm;          // N*N, S_ij*1000 and R_ij*1000 (row-major: i*N + j)
ll QsumM;                    // sum Q * 1000
int M;
vector<int> eu, ev;          // precedence edges eu[k] -> ev[k]
vector<vector<int>> preds, succs;
vector<int> lo, hi;          // original intervals, 1-based positions as in the input

inline int S(int a, int b) { return Sm[a * N + b]; }
inline int R(int a, int b) { return Rm[a * N + b]; }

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
    Sm.assign((size_t)N * N, 0);
    Rm.assign((size_t)N * N, 0);
    for (int i = 0; i < N * N; ++i) Sm[i] = (int)in.readMilli();
    for (int i = 0; i < N * N; ++i) Rm[i] = (int)in.readMilli();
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
const double TIME_LIMIT = 4.5;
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

    vector<int> perm = buildInitial();
    // Hard rule: check with fullEval before printing (IM-7). buildInitial returns the
    // lowest-cost order it found; if even that is invalid there is nothing better to print.
    Eval e = fullEval(perm);
#ifdef LOCAL
    printEval(e, cerr);
    cerr << "time " << elapsed() << "\n";
#endif
    (void)e;
    printOrder(perm);
}
