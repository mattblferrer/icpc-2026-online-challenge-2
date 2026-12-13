// github.com/mattblferrer/competitive-programming
// CF 2291A "Multi-Agent Collaboration Routing" — see PLAN.md.

#include <bits/stdc++.h>
#include <immintrin.h>
using namespace std;
using ll = long long;
using ld = long double;

#ifdef LOCAL
#define dbg(x) cerr << #x << " = " << (x) << '\n'
#else
#define dbg(x)
#endif

// ----
// Fast input: read all of stdin at once.
// ----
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
    // Real with ≤ 3 decimals (statement) -> exact thousandths.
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

// ----
// Instance (0-indexed agents). Reals as exact integer thousandths: G and E sums are exact.
int N;
ll L0, B;
vector<ll> Qm;               // Q_i * 1000
vector<ll> O, pin, pout;     // output length, input price, output price
vector<int> SRm;             // N*N packed (S_ij*1000) << 13 | (R_ij*1000), row-major i*N + j (M7)
ll QsumM;                    // sum Q * 1000
double dLog;                 // SD over agents of ln((O+1)(pin+1)): the guard of q2 (24c, F-83)
int M;
vector<int> eu, ev;          // precedence edges eu[k] -> ev[k]
vector<vector<int>> preds, succs;
vector<int> lo, hi;          // original intervals, 1-based positions as in the input

// S ≤ 100000 (17 bits) and R ≤ 1000 (10 bits) share one int32: one load per edge lookup.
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
    double s1 = 0, s2 = 0;
    for (int i = 0; i < N; ++i) {
        Qm[i] = in.readMilli();
        O[i] = in.readInt();
        pin[i] = in.readInt();
        pout[i] = in.readInt();
        QsumM += Qm[i];
        const double x = log((O[i] + 1.0) * (pin[i] + 1.0));
        s1 += x, s2 += x * x;
    }
    dLog = sqrt(max(0.0, s2 / N - s1 / N * (s1 / N)));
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

// ----
// Full evaluation, mirroring files/local_scorer.cpp (check order, exact cost, points formula).
struct Eval {
    bool valid = false;
    const char *reason = "";
    ll cost = 0;
    ll Gm = 0, Em = 0;  // gain and risk in thousandths
    ld points = 0;
};

// f = ln(Q+G) - Cost/B - 0.002*E (PLAN §1, IM-1), monotone in points if Q+G > 0.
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

// ----
// Time control (IM-11).
// ----
const auto T_START = chrono::steady_clock::now();
inline double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T_START).count(); }
#ifndef TLIM
#define TLIM 4.7
#endif
const double TIME_LIMIT = TLIM;  // search stop (4.7 s, U-12)
mt19937_64 rng(20261210);  // fixed seed: runs are reproducible

ll costOf(const vector<int> &perm) {
    ll context = L0, cost = 0;
    for (int a : perm) cost += pin[a] * context + pout[a] * O[a], context += O[a];
    return cost;
}

// ----
// Interval tightening (PLAN §2), 1-based; every valid order satisfies tl/tr.
vector<int> tl, tr, topo;
vector<bitset<500>> anc, desc_;  // ancestors / descendants (kept for the construction, M11e)
bool tightOk = false;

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
    anc.assign(N, {}), desc_.assign(N, {});
    for (int v : topo)
        for (int u : preds[v]) anc[v] |= anc[u], anc[v].set(u);
    for (int h = N - 1; h >= 0; --h) {
        int v = topo[h];
        for (int s : succs[v]) desc_[v] |= desc_[s], desc_[v].set(s);
    }
    for (int v = 0; v < N; ++v) {
        tl[v] = max(tl[v], 1 + (int)anc[v].count());
        tr[v] = min(tr[v], N - (int)desc_[v].count());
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

// ----
// EDF with modified windows (IM-5): smallest tr (exact for unit jobs), then Smith key, then id.
vector<double> skey;  // Smith key O/pin, optionally perturbed for restarts

inline bool edfBefore(int a, int b) {  // true if a has higher EDF priority than b
    if (tr[a] != tr[b]) return tr[a] < tr[b];
    if (skey[a] != skey[b]) return skey[a] < skey[b];
    return a < b;
}

// EDF completion from position k0 (1-based); rem[v] = unplaced predecessors. False: infeasible.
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

// Greedy (PLAN §3): the best Smith key if EDF can still complete the rest, else the EDF pick.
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

// ----
// Cost-only local search (IM-10): exchange A = perm[i..j], B = perm[j+1..k];
// ΔCost = ΣO(B)·Σpin(A) − ΣO(A)·Σpin(B). Valid iff windows hold and no edge A → B.
// Heat-bath block sweeps in the SA (12e(b), E-101): HB 1 turns block proposals into sweeps.
#ifndef HB
#define HB 1
#endif
#if HB
vector<int> SRt;  // transposed SRm: SRt[b*N + a] = SRm[a*N + b]
#endif
struct CostLS {
    vector<int> perm, pos;
    vector<ll> PO, PP;  // PO[p] = Σ O over positions < p; PP likewise for pin
    // Interval slack by position (M9a): perm[p] may move at most slR[p] positions right and
    // slL[p] left, so valid() scans contiguous arrays instead of gathering hi/lo via perm.
    vector<int> slR, slL;
#if HB
    vector<int> ed;  // ed[p] = SRv(perm[p], perm[p+1]), p ≤ N−2
#endif
    ll cost = 0;

    void init(const vector<int> &p) {
        perm = p;
        pos.assign(N, 0);
        PO.assign(N + 1, 0), PP.assign(N + 1, 0);
        slR.assign(N, 0), slL.assign(N, 0);
#if HB
        ed.assign(N, 0);
#endif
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
#if HB
        for (int p = max(0, from - 1), e = min(N - 2, to); p <= e; ++p) ed[p] = SRv(perm[p], perm[p + 1]);
#endif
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

    // Swap of x = perm[p], y = perm[q], p < q; the middle stays put (crosses pinned agents):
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

    // First-improvement descent: one block of length ≤ L, the other any length (validity
    // checked incrementally as it grows).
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
// Debug check: incremental state = full recomputation; precedence and intervals hold.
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

// Valid start: tightening, greedy Smith/EDF, cost descent, ILS while Cost > B (lowest cost).
vector<int> buildInitial() {
    if (!(tightOk = tightenIntervals())) {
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

// ----
// SA on f (PLAN §4), always valid: block exchange (i, j, k), position swap (p, q), q − p ≥ 2.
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
    // ΔG, ΔE of the swap x = π[p], y = π[q]: the edges around x and y exchange ends (outer
    // ones only if they exist); for q − p = 2 the same four terms still hold.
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

// ln(Q+G), with Q+G = 0 (0 points) mapped to a large negative constant, never -inf/NaN.
const double LN_ZERO = -1e6;
inline double lnQG(ll qgM) { return qgM > 0 ? log((double)qgM * 1e-3) : LN_ZERO; }
inline double fOf(ll Gm, ll Em, ll cost) {
    return lnQG(QsumM + Gm) - (double)cost / (double)B - 0.002e-3 * (double)Em;
}
// Exact Δf from the integer state (log1p; Q+G reaching or leaving 0 without ln(0)).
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
// exp(−z), z in [0, 30], linear interpolation in a 4096-entry table (rel. error < 3e-5, M7).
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

#if HB
#ifndef HB_U
#define HB_U 50  // % of uniform block exchanges that become sweeps (E-101)
#endif
#ifndef HB_2
#define HB_2 0  // 1: uniform sweeps move X both ways in one heat-bath; 0: one way at random
#endif
#ifndef HB_T
#define HB_T 1  // candidate-edge block moves with pb > pa+1 become sweeps
#endif
#ifndef HB_W
#define HB_W 64  // displacements per direction
#endif
#ifndef HB_C0
#define HB_C0 2.25  // counted iterations per sweep: HB_C0 + n·HB_C1 (n evaluated candidates)
#endif
#ifndef HB_C1
#define HB_C1 0.25  // calibrated (12e(b)): Metropolis ≈ 37 ns, sweep ≈ 80 ns + 9 ns/candidate at N = 500
#endif
long long hbMis = 0;  // HB_CHECK mismatches (LOCAL)
struct HBF {          // deltaF with the per-state constants hoisted
    ll qg;
    double iq, ib;
    explicit HBF(ll q): qg(q), iq(q > 0 ? 1.0 / (double)q : 0), ib(1.0 / (double)B) {}
    inline double operator()(ll dG, ll dE, ll dC) const {
        double dg = 0;
        if (dG != 0) {
            if (qg > 0 && qg + dG > 0) {
                const double x = (double)dG * iq;
#ifndef EXACTMATH
                dg = fabs(x) < 0.02 ? x * (1 - x * (0.5 - x * (1.0 / 3 - x * 0.25))) : log1p(x);
#else
                dg = log1p(x);
#endif
            }
            else dg = lnQG(qg + dG) - lnQG(qg);
        }
        return dg - (double)dC * ib - 0.002e-3 * (double)dE;
    }
};
// Sweeps over the displacements of X = [i..j]. sweepR: X = A moves right past B = [j+1..k],
// k = j+1 .. j+HB_W. sweepL: X = B = [j+1..k] moves left past A = [i..j], i = j .. j+1−HB_W.
// The valid k (i) form a prefix: stop at the first that breaks a window or a precedence.
// Appends Δf and k (i) of valid within-budget candidates; returns the evaluated count.
// CHK (LOCAL, HB_CHECK): whole window, compared with valid / delta / deltaGE.
template <bool CHK>
int sweepR(const SAState &s, int i, int j, const HBF &F, double *df, int *ix, int &cnt) {
    if (j >= N - 1) return 0;
    const int lenA = j - i + 1, kc = min(N - 1, j + HB_W);
    int msl = INT_MAX;
    for (int p = i; p <= j; ++p)
        if ((msl = min(msl, s.slR[p])) <= 0) return 0;
    const int kv = (int)min<ll>(kc, (ll)j + msl);  // A moves right by k − j ≤ min slR
    const ll SOA = s.PO[j + 1] - s.PO[i], SPA = s.PP[j + 1] - s.PP[i], O1 = s.PO[j + 1], P1 = s.PP[j + 1];
    const int *rI = &SRt[(size_t)s.perm[i] * N], *rJ = &SRm[(size_t)s.perm[j] * N];
    ll cG = -(ll)(s.ed[j] >> SR_SHIFT), cE = -(ll)(s.ed[j] & SR_MASK);  // edge π[j]→π[j+1] goes
    if (i > 0) {  // π[i−1]→π[i] becomes π[i−1]→π[j+1]
        const int p = SRv(s.perm[i - 1], s.perm[j + 1]), m = s.ed[i - 1];
        cG += (ll)(p >> SR_SHIFT) - (m >> SR_SHIFT), cE += (ll)(p & SR_MASK) - (m & SR_MASK);
    }
    int n = 0, c = cnt;  // locals: no aliasing with the df/ix stores
    bool ok = true;
    const int NN = N;
    for (int k = j + 1; k <= (CHK ? kc : kv); ++k) {
        const int b = s.perm[k];
        if (ok) {  // B's left slack; no predecessor of b in A
            bool bad = k > kv || s.slL[k] < lenA;
            for (int u : preds[b])
                if ((unsigned)(s.pos[u] - i) <= (unsigned)(j - i)) { bad = true; break; }
            if (bad) {
                if (!CHK) break;
                ok = false;
            }
        }
        ++n;
        const ll dC = (s.PO[k + 1] - O1) * SPA - SOA * (s.PP[k + 1] - P1);
        const int pn = rI[b];  // π[k]→π[i]
        ll dG = cG + (pn >> SR_SHIFT), dE = cE + (pn & SR_MASK);
        if (k + 1 < NN) {  // π[k]→π[k+1] becomes π[j]→π[k+1]
            const int q = rJ[s.perm[k + 1]], m = s.ed[k];
            dG += (ll)(q >> SR_SHIFT) - (m >> SR_SHIFT), dE += (ll)(q & SR_MASK) - (m & SR_MASK);
        }
        if (CHK) {
            ll eG, eE;
            s.deltaGE(i, j, k, eG, eE);
            hbMis += (ok != s.valid(i, j, k)) + (dC != s.delta(i, j, k)) + (dG != eG) + (dE != eE);
        }
        if (CHK && !ok) continue;
        df[c] = F(dG, dE, dC), ix[c] = k, c += s.cost + dC <= B;
    }
    cnt = c;
    return n;
}
template <bool CHK>
int sweepL(const SAState &s, int j, int k, const HBF &F, double *df, int *ix, int &cnt) {
    if (j < 0) return 0;
    const int lenB = k - j, ic = max(0, j + 1 - HB_W);
    int msl = INT_MAX;
    for (int p = j + 1; p <= k; ++p)
        if ((msl = min(msl, s.slL[p])) <= 0) return 0;
    const int iv = (int)max<ll>(ic, (ll)j + 1 - msl);  // B moves left by j − i + 1 ≤ min slL
    const ll SOB = s.PO[k + 1] - s.PO[j + 1], SPB = s.PP[k + 1] - s.PP[j + 1], O1 = s.PO[j + 1], P1 = s.PP[j + 1];
    const int *rK = &SRm[(size_t)s.perm[k] * N], *rB = &SRt[(size_t)s.perm[j + 1] * N];
    ll cG = -(ll)(s.ed[j] >> SR_SHIFT), cE = -(ll)(s.ed[j] & SR_MASK);  // edge π[j]→π[j+1] goes
    if (k + 1 < N) {  // π[k]→π[k+1] becomes π[j]→π[k+1]
        const int p = SRv(s.perm[j], s.perm[k + 1]), m = s.ed[k];
        cG += (ll)(p >> SR_SHIFT) - (m >> SR_SHIFT), cE += (ll)(p & SR_MASK) - (m & SR_MASK);
    }
    int n = 0, c = cnt;
    bool ok = true;
    for (int i = j; i >= (CHK ? ic : iv); --i) {
        const int a = s.perm[i];
        if (ok) {  // A's right slack; no successor of a in B
            bool bad = i < iv || s.slR[i] < lenB;
            for (int v : succs[a])
                if ((unsigned)(s.pos[v] - j - 1) < (unsigned)lenB) { bad = true; break; }
            if (bad) {
                if (!CHK) break;
                ok = false;
            }
        }
        ++n;
        const ll dC = SOB * (P1 - s.PP[i]) - (O1 - s.PO[i]) * SPB;
        const int pn = rK[a];  // π[k]→π[i]
        ll dG = cG + (pn >> SR_SHIFT), dE = cE + (pn & SR_MASK);
        if (i > 0) {  // π[i−1]→π[i] becomes π[i−1]→π[j+1]
            const int q = rB[s.perm[i - 1]], m = s.ed[i - 1];
            dG += (ll)(q >> SR_SHIFT) - (m >> SR_SHIFT), dE += (ll)(q & SR_MASK) - (m & SR_MASK);
        }
        if (CHK) {
            ll eG, eE;
            s.deltaGE(i, j, k, eG, eE);
            hbMis += (ok != s.valid(i, j, k)) + (dC != s.delta(i, j, k)) + (dG != eG) + (dE != eE);
        }
        if (CHK && !ok) continue;
        df[c] = F(dG, dE, dC), ix[c] = i, c += s.cost + dC <= B;
    }
    cnt = c;
    return n;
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

// 16-bit fields of a 64-bit draw (M9a); scale16(u, n) in [0, n); P(u < pct16(p)) = p%.
inline uint32_t fld(uint64_t w, int f) { return (uint32_t)(w >> (16 * f)) & 0xFFFFu; }
inline int scale16(uint32_t u, uint32_t n) { return (int)((u * n) >> 16); }
constexpr uint32_t pct16(uint32_t p) { return (p << 16) / 100; }

// Block length: 1 (15%), 2..4 (20%), 5..12 (30%), 13..LMAX (35%) (E-13/E-16).
inline int lenOf(uint32_t u, uint32_t v) {
    if (u < pct16(L1)) return 1;
    if (u < pct16(L2)) return 2 + scale16(v, 3);   // 2..4
    if (u < pct16(L3)) return 5 + scale16(v, 8);   // 5..12
    return 13 + scale16(v, LMAX - 12);             // 13..LMAX
}

// Swap distance d = q − p ≥ 2: short-biased, sometimes long to cross pinned stretches (F-10).
inline int distOf(uint32_t u, uint32_t v) {
    if (u < pct16(D1)) return 2 + scale16(v, 3);    // 2..4
    if (u < pct16(D2)) return 5 + scale16(v, 12);   // 5..16
    if (u < pct16(D3)) return 17 + scale16(v, 48);  // 17..64
    return 65 + scale16(v, 436);                    // 65..500
}

// SA move: block exchange (i, j, k) or swap (i, k); ru = 32 bits for the Metropolis test.
struct Move {
    bool isSwap;
    int i, j, k;
    uint32_t ru;
#if HB
    int hb, xi, xe;  // sweep of X = [xi..xe]: bit 0 right, bit 1 left (0: Metropolis)
#endif
};
// ----
// Candidate-edge moves (M6): exchange or swap creating a top-K edge by w = S − λR.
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

// Samples a move that makes b follow a, (a, b) a candidate edge; false if none fits.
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
#if HB && HB_T
        m.hb = side ? 1 : 2, m.xi = pa + 1, m.xe = pb - 1;  // sweep the stretch between a and b
#endif
    }
    else {  // pb < pa: exchange [pb..j] and [j+1..pa] so a ends B and b starts A
        m.i = pb, m.k = pa;
        if (side) m.j = min(pa - 1, pb + len - 1);  // b-block of length len moves after a
        else m.j = max(pb, pa - len);                // a-block of length len moves before b
    }
    return true;
}

// Move type: u < thTgt candidate edge, < thSwap swap, else block (fallback: u < thSwapFb).
uint32_t thTgt = 0, thSwap = 0, thSwapFb = 0;
void setMoveMix() {
    thTgt = (candK > 0 && N >= 4) ? pct16(TGT_PCT) : 0;
    thSwapFb = N >= 3 ? pct16(SWAP_PCT) : 0;
    thSwap = thTgt + (uint32_t)(((uint64_t)(65536 - thTgt) * thSwapFb) >> 16);
}

inline void sampleAny(FastRng &r, Move &m, const CostLS &st) {
    uint64_t w = r.next();
    bool isSwap;
#if HB
    m.hb = 0;
#endif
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
#if HB
    if (HB_U >= 100 && HB_2) m.hb = 3;
    else {
        const uint64_t w3 = r.next();
        if (fld(w3, 0) < pct16(HB_U)) m.hb = HB_2 ? 3 : 1 + (int)(fld(w3, 1) & 1);
    }
    m.xi = scale16(fld(w2, 1), (uint32_t)(N - lenA + 1)), m.xe = m.xi + lenA - 1;
#endif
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

// Restart on stagnation (M9c, IM-36): from SA start (0) or best + RS_KICK moves (1).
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

// Up to `moves` random valid moves (restart kick).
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

// ----
// End-game polish (M10b, IM-40): descent with exchanges and swaps creating candidate edges.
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

// ----
// AP-guided beam construction (M11e, IM-48; M12e fast exact rewrite, IM-51). AP reduced costs
// rc on arcs S − λR; children: forced agent, else the K smallest rc(last, ·) plus the EDF pick;
// score = (Σrc + orphan bound × CONS_OP%)/(1000(Q+G)) + κ·LB/B (LB: prefix cost + Smith bound, pruned > B).
#ifndef CONS
#define CONS 1
#endif
#ifndef CONS_W
#define CONS_W 4096  // width at N = 500, ×(500/N)², ≤ CONS_WMAX (M11e: 64, 256; M12e: 2048, 8192)
#endif
#ifndef CONS_WMAX
#define CONS_WMAX 16384
#endif
#ifndef CONS_T
#define CONS_T 0.6  // s: construction budget, sets the width (not under FIXED_ITERS)
#endif
#ifndef CONS_K
#define CONS_K 8
#endif
#ifndef CONS_KAPPA
#define CONS_KAPPA 1.4  // 12e(c), E-107 (M12e(b): 1.0)
#endif
#ifndef CONS_SW
#define CONS_SW 1  // 1: SA switches to the construction at frac CONS_SWF, T × CONS_TM (IM-48)
#endif
#ifndef CONS_SWF
#define CONS_SWF 0.8
#endif
#ifndef CONS_TM
#define CONS_TM 0.1
#endif
#ifndef CONS_OP
#define CONS_OP 300  // % weight of the orphan lower bound on future regret in the beam score (IM-54, E-107)
#endif
#ifndef TTW
#define TTW 1  // time to the winner (13a): narrow beam and short SA, then the time goes to the better one
#endif
#ifndef TTW_W
#define TTW_W 1024  // width of the first beam (at N = 500)
#endif
#ifndef TTW_T
#define TTW_T 0.3  // s: the short SA, with its polish
#endif
#ifndef TTW_HI
#define TTW_HI -0.07  // ln(construction / short SA) above it: the wide beam gets the time; else the SA (13j)
#endif
#ifndef TTW_HB
#define TTW_HB 0.005  // the same when the budget is tight (13j)
#endif
#ifndef TTW_B
#define TTW_B 0.6  // tight: the short SA's cost exceeds this share of the budget
#endif
#ifndef TTW_L
#define TTW_L 0.3  // s: low-T SA and polish after the wide beam
#endif
#ifndef TTW_TM
#define TTW_TM 0.03  // its temperature factor (13g: colder than CONS_TM)
#endif
#ifndef TTW_WMAX
#define TTW_WMAX 32768  // width cap of the wide beam (at N = 500, as CONS_W)
#endif
vector<int> consOrd;  // valid construction or empty
#if CONS
// e-maxx Hungarian: min Σ A over an n×n assignment, su = row → column; A becomes the reduced costs.
void hungarian(int n, vector<double> &A, vector<int> &su) {
    vector<double> u(n + 1), v(n + 1), mv(n + 1);
    vector<int> p(n + 1), way(n + 1);
    vector<char> used(n + 1);
    for (int i = 1; i <= n; ++i) {
        p[0] = i;
        int j0 = 0;
        fill(mv.begin(), mv.end(), 1e18), fill(used.begin(), used.end(), 0);
        do {
            used[j0] = 1;
            int i0 = p[j0], j1 = 0;
            double d = 1e18;
            const double *r = &A[(size_t)(i0 - 1) * n];
            for (int j = 1; j <= n; ++j)
                if (!used[j]) {
                    double c = r[j - 1] - u[i0] - v[j];
                    if (c < mv[j]) mv[j] = c, way[j] = j0;
                    if (mv[j] < d) d = mv[j], j1 = j;
                }
            for (int j = 0; j <= n; ++j)
                if (used[j]) u[p[j]] += d, v[j] -= d;
                else mv[j] -= d;
            j0 = j1;
        } while (p[j0]);
        do {
            int j1 = way[j0];
            p[j0] = p[j1], j0 = j1;
        } while (j0);
    }
    su.assign(n, 0);
    for (int j = 1; j <= n; ++j) su[p[j] - 1] = j - 1;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) A[(size_t)i * n + j] = A[(size_t)i * n + j] - u[i + 1] - v[j + 1];
}

// The assignment behind the beam, built once per run (node N: start row, end column).
struct Ent {
    double r;  // rc(L, v)
    int v, id; // EDF rank, agent
};
struct Assign {
    vector<char> al;          // allowed arcs
    vector<double> A;         // reduced costs
    vector<int> su;           // optimal successors
    vector<vector<Ent>> row;  // by EDF rank of L: all agents by rc(L, ·), built by the first beam
} asg;
double asgF = 0;  // 1 / (1000 (Q + G)), G the gain of the assignment

void buildAssign(double gain = -1) {  // gain ≥ 0: λ from it instead of the assignment's own
    const int n = N + 1;
    vector<char> &al = asg.al;
    vector<double> &A = asg.A;
    vector<int> &su = asg.su;
    al.assign((size_t)n * n, 0), A.resize((size_t)n * n);
    for (int u = 0; u < N; ++u)
        for (int v = 0; v < N; ++v)
            al[(size_t)u * n + v] = !(u == v || anc[u][v] || (desc_[u][v] && (anc[v] & desc_[u]).any()) ||
                max(tl[u], tl[v] - 1) > min(tr[u], tr[v] - 1));
    for (int v = 0; v < N; ++v) al[(size_t)N * n + v] = tl[v] == 1, al[(size_t)v * n + N] = tr[v] == N;
    double G = 0, mx = 0, Q = QsumM / 1000.0;  // G0 = Σ row max of S minus the largest
    for (int u = 0; u < N; ++u) {
        int r = 0;
        for (int v = 0; v < N; ++v) r = max(r, S(u, v));
        G += r / 1000.0, mx = max(mx, r / 1000.0);
    }
    G -= mx;
    if (gain >= 0) G = gain;
    double qg = 1;  // Q + G of the last λ
    for (int it = gain >= 0; it < 2; ++it) {
        if (Q + G > 0) qg = Q + G;
        const double lam = 0.002 * (Q + G);
        for (int x = 0; x < n; ++x)
            for (int y = 0; y < n; ++y)
                A[(size_t)x * n + y] = al[(size_t)x * n + y] ? -(x < N && y < N ? S(x, y) - lam * R(x, y) : 0.0) : 1e9;
        hungarian(n, A, su);
        if (gain >= 0) break;
        G = 0;
        for (int x = 0; x < N; ++x)
            if (su[x] < N) G += S(x, su[x]) / 1000.0;
    }
    asgF = 1.0 / (1000.0 * (Q + G > 0 ? Q + G : qg));  // Q + G = 0 (17b): the Q + G of its λ, else 1 (was inf, NaN scores)
}

struct Beam {  // settings of one beam
    double kappa = CONS_KAPPA, op = CONS_OP * 0.01;
    double w = CONS_W, wmax = CONS_WMAX;  // width at N = 500; cap
    double tEnd = 0;                      // deadline (not under FIXED_ITERS)
};

vector<int> construct(const Beam &bs) {
    if (asg.su.empty()) buildAssign();
    const int n = N + 1;
    const double fG = asgF;
    ll constC = 0;
    for (int v = 0; v < N; ++v) constC += L0 * pin[v] + pout[v] * O[v];
    const vector<char> &al = asg.al;
    const vector<double> &A = asg.A;
    const vector<int> &su = asg.su;
    auto rc = [&](int x, int y) { return A[(size_t)x * n + y]; };
    // Ranks: so = Smith order, eo = EDF order (by tr first). From here on an agent is its EDF rank (node N: N).
    vector<int> so(N), sr(N), eo(N), er(n), le(N), te(N);  // le, te: tl, tr by rank
    iota(so.begin(), so.end(), 0), iota(eo.begin(), eo.end(), 0);
    sort(so.begin(), so.end(), [](int a, int b) { ll x = O[a] * pin[b], y = O[b] * pin[a]; return x != y ? x < y : a < b; });
    sort(eo.begin(), eo.end(), edfBefore);
    for (int i = 0; i < N; ++i) er[eo[i]] = i, le[i] = tl[eo[i]], te[i] = tr[eo[i]];
    er[N] = N;
    vector<double> cv(N);  // the most that placing v can take off the orphan bound (in the score)
    // Orphans (12e(c)): a column y whose AP predecessor sp[y] has used its out-arc elsewhere needs a non-AP
    // in-arc, ≥ pIn[y]; a row x whose AP successor se[x] is placed needs a non-AP out-arc, ≥ pOut[x]. Node N:
    // row = start (used from k = 2), column = end (unplaced until k = N). Both sums bound the future regret.
    vector<int> sp(n), se(n);
    vector<double> pIn(n, 0), pOut(n, 0);
    for (int y = 0; y < n; ++y) {
        double a = 1e18, b = 1e18;
        for (int x = 0; x < n; ++x) {
            if (y != su[x] && al[(size_t)x * n + y]) a = min(a, rc(x, y));
            if (x != su[y] && al[(size_t)y * n + x]) b = min(b, rc(y, x));
        }
        pIn[er[y]] = a < 1e17 ? max(0.0, a) : 0, pOut[er[y]] = b < 1e17 ? max(0.0, b) : 0;
        se[er[y]] = er[su[y]], sp[er[su[y]]] = er[y];
    }
    const double op = 0.5 * bs.op;  // the bound used: the mean of the two sums
    for (int v = 0; v < N; ++v) cv[v] = op * pIn[v];
    const double cvm = *max_element(cv.begin(), cv.end());
    ll acc = 0;
    const int NW = (N + 63) >> 6;
    // Direct predecessors of v: bitset words pm[po[v] .. po[v+1]); successors: sq[qo[v] .. qo[v+1]).
    vector<int> po(N + 1), qo(N + 1), sq, os(N), ps(N);  // os, ps: O, pin by Smith rank
    vector<pair<int, uint64_t>> pm;
    vector<ll> oe(N), pe(N), dl(N);  // O, pin by rank; dl: see the level loop
    vector<vector<int>> rel(N + 2);  // agents by tl
    auto red = [](int u, int v) { return (anc[v] & desc_[u]).any(); };  // u → v follows from other arcs
    for (int i = 0; i < N; ++i) {
        const int v = eo[i];
        uint64_t m[8] = {};
        for (int u : preds[v])
            if (!red(u, v)) m[er[u] >> 6] |= 1ULL << (er[u] & 63);
        for (int w = 0; w < NW; ++w)
            if (m[w]) pm.push_back({w, m[w]});
        for (int s : succs[v])
            if (!red(v, s)) sq.push_back(er[s]);
        po[i + 1] = (int)pm.size(), qo[i + 1] = (int)sq.size(), oe[i] = O[v], pe[i] = pin[v], rel[le[i]].push_back(i);
    }
    for (int i = 0; i < N; ++i) os[i] = (int)O[so[i]], ps[i] = (int)pin[so[i]], so[i] = er[so[i]], sr[so[i]] = i;
    mt19937_64 zr(12345);
    vector<uint64_t> zb(N), zl(N);
    for (int v = 0; v < N; ++v) zb[er[v]] = zr(), zl[er[v]] = zr();
    struct St {
        uint64_t ue[8], us[8];  // unplaced: EDF rank, Smith rank
        uint64_t av[8];         // available at this level: unplaced, released, predecessors placed
        int bO[8], bP[8];       // ΣO, Σpin of the unplaced per word of us
        unsigned char nu[8];    // unplaced per word of ue
        int last;
        double reg;
        ll lb;  // cost of the prefix + Smith order of the unplaced
        uint64_t h;
        double oi, oo;  // Σ pIn over in-orphans, Σ pOut over out-orphans
    };
    struct Ch {
        double reg;
        ll lb;
        int v;
        double oi, oo;
    };
    struct Key {
        double sc;
        uint32_t t, i;  // t = parent << 9 | agent (tie-break)
    };
    struct Act {
        Ent x;
        double q, z;  // q: lower bound on the score increase by L → v; z: least q from here to the row's end
    };
    vector<Key> ks, k2;
    vector<int> kb, kc;
    St s0{};
    s0.last = N, s0.lb = constC;
    for (int i = 0; i < N; ++i) {
        const uint64_t b = 1ULL << (i & 63);
        s0.ue[i >> 6] |= b, s0.us[i >> 6] |= b, s0.bO[i >> 6] += os[i], s0.bP[i >> 6] += ps[i], ++s0.nu[i >> 6];
        if (po[i] == po[i + 1] && le[i] == 1) s0.av[i >> 6] |= b;
    }
    for (int v : so) s0.lb += acc * pe[v], acc += oe[v];
    {
        vector<int> rem(N);
        for (int v = 0; v < N; ++v) rem[v] = (int)preds[v].size();
        if (!edfComplete(1, vector<char>(N, 0), rem, nullptr)) return {};
    }
    const int W0 = (int)min({bs.wmax, 2.4e7 / N, max(1.0, bs.w * 250000.0 / ((double)N * N))});
    // Perm tree: nodes (index in the previous level) << 9 | agent; level k starts at lv[k].
    vector<uint32_t> tree;
    vector<size_t> lv(N + 2, 0);
    tree.reserve((size_t)W0 * N);
    auto &row0 = asg.row;
    if (row0.empty()) {
        row0.resize(n);
        for (int L = 0; L < n; ++L) {
            for (int i = 0; i < N; ++i) row0[L].push_back({rc(L < N ? eo[L] : N, eo[i]), i, eo[i]});
            sort(row0[L].begin(), row0[L].end(), [](const Ent &a, const Ent &b) { return a.r != b.r ? a.r < b.r : a.id < b.id; });
        }
    }
    vector<vector<Ent>> row = row0;  // row[L]: the unplaced agents and some placed ones, compacted over time
    vector<Act> act;             // at [ra[L], rb[L]), if rk[L] = k: row[L] up to rx[L], available in some state
    vector<int> ra(n), rb(n), rx(n), rk(n, 0);
    int Wb = W0;
    vector<St> beam{s0}, nb;
    vector<Ch> ch;
    const double tb = elapsed();
    [[maybe_unused]] double done = 0, rT = 0, rP = 0, lastP = 0, tl0 = tb;  // parents expanded; decayed time and parents
    double use = 1;   // keys read per state admitted (decaying max)
    const double kB = bs.kappa / (double)B * (1 - 1e-12);  // rounded down, for lower bounds
    [[maybe_unused]] int wmin = W0, redos = 0;
    int HBITS = 4;
    while ((1 << HBITS) < 4 * W0) ++HBITS;
    vector<uint64_t> hk(1 << HBITS);
    vector<int> hs(1 << HBITS, 0);
    int stamp = 0;
#ifdef LOCAL
#ifdef CONS_OPCHK
    long long opChk = 0, opMis = 0;
#endif
#endif
    for (int k = 1; k <= N; ++k) {
#ifndef FIXED_ITERS
        // Width from the time left at the time per parent of the last levels (fixed under FIXED_ITERS). Not in
        // the first levels: their time per parent says little, and a narrow start loses the best orders for good.
        const double t = elapsed();
        rT = 0.95 * rT + t - tl0, rP = 0.95 * rP + lastP, tl0 = t;
        if (done >= 8.0 * W0 || t - tb > 0.05 * (bs.tEnd - tb))
            Wb = (int)max(128.0, min((double)W0, (bs.tEnd - t) * rP / (rT * (N - k + 1))));
#ifdef LOCAL
        wmin = min(wmin, Wb);
#endif
#endif
        const int nP = (int)beam.size();
        done += nP, lastP = nP;
        uint64_t un[8] = {}, aa[8] = {}, is[8];  // over the beam: ∪ ue, ∪ av, ∩ us
        fill(is, is + 8, ~0ULL);
        for (const St &s : beam)
            for (int w = 0; w < 8; ++w) un[w] |= s.ue[w], aa[w] |= s.av[w], is[w] &= s.us[w];
        int iO[8], iP[8], nU = 0;  // ΣO, Σpin of `is` before word w; |un|
        for (int w = 0; w < NW; ++w) nU += __builtin_popcountll(un[w]);
        // Placing v raises lb by Σ O[v]·pin[a] − pin[v]·O[a] ≥ 0 over the unplaced a before v in Smith order.
        for (int i = 0, aO = 0, aP = 0; i < N; ++i) {  // dl[v]: the part from `is`, common to all states
            if (!(i & 63)) iO[i >> 6] = aO, iP[i >> 6] = aP;
            dl[so[i]] = (ll)os[i] * aP - (ll)ps[i] * aO;
            if (is[i >> 6] >> (i & 63) & 1) aO += os[i], aP += ps[i];
        }
        act.clear();
        lv[k] = tree.size();
        // Children scoring ≥ cut are dropped. Phase 0 expands every step-th parent and sets the cut from their
        // children so that ≈ mg times the keys needed remain; phase 1 expands the rest.
        const int step = k < N ? max(1, nP / 64) : 1;
        double mg = 1.3, cut;
    again:
        cut = 1e300, ch.clear(), ks.clear();
        for (int ph = 0; ph < 2; ++ph) {
            for (int pi = 0; pi < nP; pi += ph ? 1 : step) {
                if (ph && pi % step == 0) continue;
                const St &s = beam[pi];
                // A feasible state (all are, see ts) has no dead or doubly forced agent: e = EDF pick.
                int e = -1;
                for (int w = 0; w < NW && e < 0; ++w)
                    if (s.av[w]) e = w * 64 + __builtin_ctzll(s.av[w]);
                if (e < 0) continue;
                const int L = s.last;
                const double *rL = &A[(size_t)(L < N ? eo[L] : N) * n];
                // Arc L → v: column v and row L become used.
                auto pl = [&](int a) { return !(s.ue[a >> 6] >> (a & 63) & 1); };  // agent placed
                const int y = se[L];
                const bool yu = y == N || !pl(y);             // L's AP successor is unplaced: loses its in-arc
                const double ooL = yu ? s.oo : s.oo - pOut[L];  // else L was an out-orphan
                const double sb = (s.reg + op * ((yu ? s.oi + pIn[y] : s.oi) + ooL)) * fG + kB * (double)s.lb;
                // Candidates: e; unless it is forced, also the CONS_K smallest rc(L, ·), less those with q > lim.
                const double lim = cut - sb + 1e-9 * (1 + fabs(sb));
                Ent cd[CONS_K + 2];
                int m = 1, ts = -1;  // ts: T*, see below
                cd[0] = {rL[eo[e]], e, eo[e]};
                if (te[e] > k) {
                    auto &rw = row[L];
                    if (rk[L] != k) {
                        rk[L] = k;
                        auto out = [&](const Ent &x) { return !(un[x.v >> 6] >> (x.v & 63) & 1); };
                        if ((int)rw.size() * 4 > nU * 5) rw.erase(remove_if(rw.begin(), rw.end(), out), rw.end());
                        ra[L] = (int)act.size();
                        int i = 0;
                        for (; i < (int)rw.size() && (int)act.size() < ra[L] + 20; ++i)
                            if (aa[rw[i].v >> 6] >> (rw[i].v & 63) & 1) act.push_back({rw[i], 0, 0});
                        rx[L] = i, rb[L] = (int)act.size();
                        double z = i < (int)rw.size() ? (rw[i].r - cvm) * fG : 1e300;
                        for (int j = rb[L] - 1; j >= ra[L]; --j) {
                            Act &a = act[j];
                            a.q = (a.x.r - cv[a.x.v]) * fG + kB * (double)dl[a.x.v], a.z = z = min(z, a.q);
                        }
                    }
                    int c = 0;  // available agents seen
                    const Act *a = act.data() + ra[L], *ae = act.data() + rb[L];
                    for (; a < ae && c < CONS_K && a->z <= lim; ++a) {
                        const int b = s.av[a->x.v >> 6] >> (a->x.v & 63) & 1;
                        cd[m] = a->x, m += b & (a->q <= lim) & (a->x.v != e), c += b;
                    }
                    if (a == ae)
                        for (int i = rx[L]; i < (int)rw.size() && c < CONS_K; ++i)
                            if (s.av[rw[i].v >> 6] >> (rw[i].v & 63) & 1) {
                                ++c;
                                if (rw[i].v != e) cd[m++] = rw[i];
                            }
                }
                for (int j = 0; j < m; ++j) {
                    const int v = cd[j].v;
                    Ch c;
                    c.v = v, c.reg = s.reg + cd[j].r + (k == N ? rc(cd[j].id, N) : 0.0);
                    double oi = s.oi, oo = ooL;
                    const int x = sp[v];
                    if (x != L) {
                        if (x == N || pl(x)) oi -= pIn[v];  // v was an in-orphan
                        else if (x != v) oo += pOut[x];     // v's AP predecessor loses its out-arc
                    }
                    if (y != v && yu) oi += pIn[y];
                    if (k == N) oi = oo = 0;
                    c.oi = oi, c.oo = oo;
                    const double g = (c.reg + op * (oi + oo)) * fG;
                    c.lb = s.lb + dl[v];
                    if (g + kB * (double)c.lb >= cut) continue;
                    if (v != e) {
                        // Exact feasibility (Hall, unit jobs): placing v at k keeps s completable iff
                        // tr[v] ≤ T*, the first deadline b ≥ k with #{unplaced: tr ≤ b} = b − k + 1.
                        for (int w = 0, q = k; ts < 0; ++w) {
                            if (w == NW) ts = N;
                            else if (te[w * 64] >= q + s.nu[w]) q += s.nu[w];  // none in this word
                            else
                                for (uint64_t x = s.ue[w]; x; x &= x - 1, ++q) {
                                    const int b = te[w * 64 + __builtin_ctzll(x)];
                                    if (b == q || b == N) { ts = b; break; }
                                }
                        }
                        if (te[v] > ts) continue;
                    }
                    const int q = sr[v], qw = q >> 6;
                    ll aO = -iO[qw], aP = -iP[qw];
                    for (int w = 0; w < qw; ++w) aO += s.bO[w], aP += s.bP[w];
                    for (uint64_t x = s.us[qw] & ~is[qw] & ((1ULL << (q & 63)) - 1); x; x &= x - 1)
                        aO += os[qw * 64 + __builtin_ctzll(x)], aP += ps[qw * 64 + __builtin_ctzll(x)];
                    c.lb += oe[v] * aP - pe[v] * aO;
                    if (c.lb > B) continue;  // budget pruning
                    const double sc = g + bs.kappa * (double)c.lb / (double)B;
                    if (sc >= cut) continue;
                    ks.push_back({sc, (uint32_t)pi << 9 | cd[j].id, (uint32_t)ch.size()}), ch.push_back(c);
                }
            }
            const size_t q = (size_t)(Wb * use * mg * ((nP - 1) / step + 1) / nP);
            if (!ph && step > 1 && q < ks.size()) {
                nth_element(ks.begin(), ks.begin() + q, ks.end(), [](const Key &a, const Key &b) { return a.sc < b.sc; });
                cut = nextafter(ks[q].sc, 1e300);
                ks.erase(remove_if(ks.begin(), ks.end(), [&](const Key &x) { return x.sc >= cut; }), ks.end());
            }
        }
        // Admit in (score, parent, agent) order: bucket the keys by score, sort the bucket in use.
        const int nk = (int)ks.size(), NB = nk / 2 + 1;
        double ka = 1e300, kz = -1e300;
        for (const Key &x : ks) ka = min(ka, x.sc), kz = max(kz, x.sc);
        const double kf = kz > ka ? (NB - 1) / (kz - ka) : 0;
        kb.resize(nk), k2.resize(nk), kc.assign(NB + 1, 0);
        for (int j = 0; j < nk; ++j) ++kc[(kb[j] = max(0, min(NB - 1, (int)((ks[j].sc - ka) * kf)))) + 1];  // max: no index from a NaN (17b)
        for (int j = 1; j <= NB; ++j) kc[j] += kc[j - 1];
        for (int j = 0; j < nk; ++j) k2[kc[kb[j]]++] = ks[j];  // after it, kc[j] = end of bucket j
        nb.clear(), ++stamp;
        int i = 0;
        for (int d = 0, bk = 0; i < nk && (int)nb.size() < Wb; ++i) {
            if (i == d) {
                while (d == i) d = kc[bk++];
                if (d - i > 1)
                    sort(k2.begin() + i, k2.begin() + d, [](const Key &a, const Key &b) { return a.sc != b.sc ? a.sc < b.sc : a.t < b.t; });
            }
            const Ch &c = ch[k2[i].i];
            const St &p = beam[k2[i].t >> 9];
            const int v = c.v, r = sr[v];
            const uint64_t key = (p.h ^ zb[v]) ^ zl[v];
            size_t hi = (key * 0x9E3779B97F4A7C15ULL) >> (64 - HBITS);
            while (hs[hi] == stamp && hk[hi] != key) hi = (hi + 1) & ((1 << HBITS) - 1);
            if (hs[hi] == stamp) continue;  // duplicate (placed set, last)
            hs[hi] = stamp, hk[hi] = key;
            nb.push_back(p);
            St &t = nb.back();
            t.ue[v >> 6] &= ~(1ULL << (v & 63)), t.av[v >> 6] &= ~(1ULL << (v & 63)), --t.nu[v >> 6];
            t.us[r >> 6] &= ~(1ULL << (r & 63)), t.bO[r >> 6] -= os[r], t.bP[r >> 6] -= ps[r];
            auto ready = [&](int s) {  // all predecessors placed: s becomes available
                for (int j = po[s]; j < po[s + 1]; ++j)
                    if (pm[j].second & t.ue[pm[j].first]) return;
                t.av[s >> 6] |= 1ULL << (s & 63);
                };
            for (int j = qo[v]; j < qo[v + 1]; ++j)
                if (le[sq[j]] <= k) ready(sq[j]);
            for (int s : rel[k + 1]) ready(s);
            tree.push_back(k2[i].t);
            t.last = v, t.reg = c.reg, t.lb = c.lb, t.h ^= zb[v], t.oi = c.oi, t.oo = c.oo;
#ifdef LOCAL
#ifdef CONS_OPCHK
            if (k < N) {  // brute recomputation of both orphan sums
                auto pl = [&](int a) { return !(t.ue[a >> 6] >> (a & 63) & 1); };
                auto rowUsed = [&](int x) { return x == N ? true : pl(x) && x != t.last; };
                double bi = 0, bo = 0;
                for (int y = 0; y <= N; ++y)
                    if ((y == N || !pl(y)) && rowUsed(sp[y])) bi += pIn[y];
                for (int x = 0; x < N; ++x)
                    if ((!pl(x) || x == t.last) && se[x] < N && pl(se[x])) bo += pOut[x];
                ++opChk;
                if (fabs(bi - t.oi) > 1e-6 * (1 + fabs(bi)) || fabs(bo - t.oo) > 1e-6 * (1 + fabs(bo))) ++opMis;
            }
#endif
#endif
        }
        if ((int)nb.size() < Wb && cut < 1e300) {  // the cut was too low: redo the level
            ++redos, mg *= 2, tree.resize(lv[k]);
            goto again;
        }
        if (nb.empty()) return {};
        use = max((double)i / (double)nb.size(), use * 0.95);
        swap(beam, nb);
    }
#ifdef LOCAL
    const double tBeam = elapsed() - tb;
#endif
    // Output: the final state with the most points (at most one per last agent).
    ld bestP = -1;
    vector<int> perm(N), best;
    for (int i = 0; i < (int)beam.size(); ++i) {
        for (int j = N, q = i; j >= 1; --j) {
            const uint32_t t = tree[lv[j] + q];
            perm[j - 1] = t & 511, q = t >> 9;
        }
        Eval e = fullEval(perm);
        if (e.valid && e.points > bestP) bestP = e.points, best = perm;
#ifdef LOCAL
        if (!e.valid || e.cost != beam[i].lb) cerr << "BEAM STATE MISMATCH: " << e.reason << " cost " << e.cost << " vs " << beam[i].lb << "\n";
#endif
    }
#ifdef LOCAL
    cerr << fixed << setprecision(6) << "construct: W " << W0 << " min " << wmin << " best pts " << bestP
        << " states " << beam.size() << " redo " << redos << " beam=" << tBeam << " t=" << elapsed() << "\n";
#ifdef CONS_OPCHK
    cerr << "orphan check: " << opChk << " states, " << opMis << " mismatches\n";
#endif
#endif
    return best;
}
// ----
// Beam with position prices (13h). They come from a relaxed problem: a path over positions k0+1..N that may visit an
// agent several times. An arc costs rc(u, v) (reduced costs), v at position k costs c(pin[v]·Ts[k−1] + O[v]·Ps[k]) − pi[v]:
// the token cost linearised around a reference (Ts: ΣO up to a position, Ps: Σpin after it). pi is adjusted until, over
// paths of probability ∝ exp(−cost/t), v's expected visits are 1 (from k0 > 0: the share of the beam's states where v is
// unplaced). h(k, v) = −t·ln Σ exp(−cost/t) over the paths from v at k to the end; h + Σ pi over the unplaced agents
// estimates the cost of completing a state. Unit: 1/1000 of S.
#ifndef PRICE
#define PRICE 1
#endif
#if PRICE && !defined(__x86_64__)  // the AVX2 kernels need 16 registers
#undef PRICE
#define PRICE 0
#endif
#if PRICE
#ifndef PR_W
#define PR_W 1024  // width at N = 500 under FIXED_ITERS
#endif
#ifndef PR_WMAX
#define PR_WMAX 131072
#endif
#ifndef PR_T
#define PR_T 2.3  // final temperature, in units of S
#endif
#ifndef PR_T0
#define PR_T0 5.0  // initial temperature / final
#endif
#ifndef PR_ITS
#define PR_ITS 60  // price iterations before the beam
#endif
#ifndef PR_RP
#define PR_RP 1  // levels between two repricings (under FIXED_ITERS)
#endif
#ifndef PR_NP
#define PR_NP 2  // passes per repricing: 1: pi moves by the last visits, then a pass; 2: a pass, pi moves, half a pass
#endif
#ifndef PR_ETA
#define PR_ETA 0.2  // step size and momentum in the repricings
#endif
#ifndef PR_MU
#define PR_MU 0.6
#endif
#ifndef PR_F
#define PR_F 0.6  // share of the beam's time for repricing, at most
#endif
#ifndef PR_F2
#define PR_F2 0.4  // the same, for two passes per repricing
#endif
#ifndef PR_K
#define PR_K 8  // children per state
#endif
#ifndef PR_FULL
#define PR_FULL 4  // pruned passes after a full one
#endif
#ifndef PR_I
#define PR_I 3  // same, before the beam
#endif
#ifndef PR_EPS
#define PR_EPS 1e-5  // share of the visits under which a node is pruned
#endif
#ifndef PR_G
#define PR_G 2  // ancestors that share a score update
#endif
#ifndef PR_TREE
#define PR_TREE 5000000  // nodes of the tree before a clean-up
#endif
#ifndef PR_AI
#define PR_AI 3  // weights of the in- and out-orphan terms, units of t (0, 0: off; 13q, E-156)
#endif
#ifndef PR_AO
#define PR_AO 1
#endif
#ifndef PR_P
#define PR_P 8  // partners per agent in those terms
#endif
#ifndef PR_PM
#define PR_PM 2  // precedence multipliers (13s, IM-68): 0 off, 1 steps before the beam only, 2 also every PR_PR-th repricing
#endif
#ifndef PR_PE
#define PR_PE 0.0005  // their step: mu += PR_PE·t·g
#endif
#ifndef PR_PMU
#define PR_PMU 0.5  // their momentum
#endif
#ifndef PR_PR
#define PR_PR 2
#endif
#ifndef PR_PCW
#define PR_PCW 1  // weight of the state term
#endif
#ifndef PR_P1
#define PR_P1 1  // one-pass repricings: 1 a step after the pass, from its visits; 0 none
#endif
#ifndef PR_Q2
#define PR_Q2 1.71  // weight of the second-order cost term q2 (24c, IM-73; 0 off)
#endif
#ifndef PR_Q2G
#define PR_Q2G 2.5  // q2 only if dLog is at least this (F-83)
#endif
#define AVX __attribute__((target("avx2,fma")))
// Vectors come in blocks of 8 floats. B[0 .. nb): offsets of the blocks in use; "packed": only those, back to back.
// out[i] = rows[i] · z, z packed
AVX void gemv(const float *const *rows, int nr, const float *z, const int *B, int nb, float *out) {
    int i = 0;
    for (; i + 8 <= nr; i += 8) {
        const float *const *r = rows + i;
        __m256 a0 = _mm256_setzero_ps(), a1 = a0, a2 = a0, a3 = a0, a4 = a0, a5 = a0, a6 = a0, a7 = a0;
        for (int l = 0; l < nb; ++l) {
            const int j = B[l];
            const __m256 x = _mm256_loadu_ps(z + l * 8);
            a0 = _mm256_fmadd_ps(x, _mm256_loadu_ps(r[0] + j), a0), a1 = _mm256_fmadd_ps(x, _mm256_loadu_ps(r[1] + j), a1);
            a2 = _mm256_fmadd_ps(x, _mm256_loadu_ps(r[2] + j), a2), a3 = _mm256_fmadd_ps(x, _mm256_loadu_ps(r[3] + j), a3);
            a4 = _mm256_fmadd_ps(x, _mm256_loadu_ps(r[4] + j), a4), a5 = _mm256_fmadd_ps(x, _mm256_loadu_ps(r[5] + j), a5);
            a6 = _mm256_fmadd_ps(x, _mm256_loadu_ps(r[6] + j), a6), a7 = _mm256_fmadd_ps(x, _mm256_loadu_ps(r[7] + j), a7);
        }
        a0 = _mm256_hadd_ps(_mm256_hadd_ps(a0, a1), _mm256_hadd_ps(a2, a3));
        a4 = _mm256_hadd_ps(_mm256_hadd_ps(a4, a5), _mm256_hadd_ps(a6, a7));
        _mm256_storeu_ps(out + i, _mm256_add_ps(_mm256_permute2f128_ps(a0, a4, 0x20), _mm256_permute2f128_ps(a0, a4, 0x31)));
    }
    for (; i < nr; ++i) {
        __m256 a = _mm256_setzero_ps();
        for (int l = 0; l < nb; ++l) a = _mm256_fmadd_ps(_mm256_loadu_ps(z + l * 8), _mm256_loadu_ps(rows[i] + B[l]), a);
        float t[8];
        _mm256_storeu_ps(t, a);
        out[i] = t[0] + t[1] + t[2] + t[3] + t[4] + t[5] + t[6] + t[7];
    }
}

// out (packed) = Σ y[i] · rows[i]
AVX void gemvT(const float *const *rows, const float *y, int nr, const int *B, int nb, float *out) {
    for (int l = 0; l < nb; ++l) _mm256_storeu_ps(out + l * 8, _mm256_setzero_ps());
    int i = 0;
    for (; i + 8 <= nr; i += 8) {
        const float *const *r = rows + i;
        const __m256 y0 = _mm256_set1_ps(y[i]), y1 = _mm256_set1_ps(y[i + 1]), y2 = _mm256_set1_ps(y[i + 2]), y3 = _mm256_set1_ps(y[i + 3]);
        const __m256 y4 = _mm256_set1_ps(y[i + 4]), y5 = _mm256_set1_ps(y[i + 5]), y6 = _mm256_set1_ps(y[i + 6]), y7 = _mm256_set1_ps(y[i + 7]);
        for (int l = 0; l < nb; ++l) {
            const int j = B[l];
            __m256 a = _mm256_fmadd_ps(y0, _mm256_loadu_ps(r[0] + j), _mm256_loadu_ps(out + l * 8));
            a = _mm256_fmadd_ps(y1, _mm256_loadu_ps(r[1] + j), a);
            a = _mm256_fmadd_ps(y2, _mm256_loadu_ps(r[2] + j), a);
            a = _mm256_fmadd_ps(y3, _mm256_loadu_ps(r[3] + j), a);
            a = _mm256_fmadd_ps(y4, _mm256_loadu_ps(r[4] + j), a);
            a = _mm256_fmadd_ps(y5, _mm256_loadu_ps(r[5] + j), a);
            a = _mm256_fmadd_ps(y6, _mm256_loadu_ps(r[6] + j), a);
            _mm256_storeu_ps(out + l * 8, _mm256_fmadd_ps(y7, _mm256_loadu_ps(r[7] + j), a));
        }
    }
    for (; i < nr; ++i) {
        const __m256 x = _mm256_set1_ps(y[i]);
        for (int l = 0; l < nb; ++l) _mm256_storeu_ps(out + l * 8, _mm256_fmadd_ps(x, _mm256_loadu_ps(rows[i] + B[l]), _mm256_loadu_ps(out + l * 8)));
    }
}

// Packed a = u·w / its maximum; returns the maximum.
AVX float mulMax(float *a, const float *u, const float *w, const int *B, int nb) {
    __m256 x = _mm256_setzero_ps();
    for (int l = 0; l < nb; ++l) {
        const __m256 y = _mm256_mul_ps(_mm256_loadu_ps(u + B[l]), _mm256_loadu_ps(w + B[l]));
        _mm256_storeu_ps(a + l * 8, y), x = _mm256_max_ps(x, y);
    }
    float t[8];
    _mm256_storeu_ps(t, x);
    const float m = *max_element(t, t + 8);
    const __m256 s = _mm256_set1_ps(1 / max(m, 1e-37f));
    for (int l = 0; l < nb; ++l) _mm256_storeu_ps(a + l * 8, _mm256_mul_ps(_mm256_loadu_ps(a + l * 8), s));
    return m;
}

// p = exp(w − max w), at least e^−69, with w = add + c0 − c1·T − c2·P where lo ≤ k ≤ hi; 0 elsewhere.
AVX void nodeRow(const float *add, const float *c0, const float *c1, const float *c2, const int *lo, const int *hi, int k, float T, float P,
    const int *B, int nb, float *p) {
    const __m256 none = _mm256_set1_ps(-1e30f);
    __m256 mx = none;
    {
        const __m256 t = _mm256_set1_ps(T), q = _mm256_set1_ps(P);
        const __m256i kk = _mm256_set1_epi32(k);
        for (int l = 0; l < nb; ++l) {
            const int j = B[l];
            __m256 w = _mm256_fnmadd_ps(_mm256_loadu_ps(c2 + j), q, _mm256_fnmadd_ps(_mm256_loadu_ps(c1 + j), t, _mm256_loadu_ps(c0 + j)));
            w = _mm256_add_ps(w, _mm256_loadu_ps(add + j));
            const __m256i bad = _mm256_or_si256(_mm256_cmpgt_epi32(_mm256_loadu_si256((const __m256i *)(lo + j)), kk),
                _mm256_cmpgt_epi32(kk, _mm256_loadu_si256((const __m256i *)(hi + j))));
            w = _mm256_blendv_ps(w, none, _mm256_castsi256_ps(bad));
            _mm256_storeu_ps(p + j, w), mx = _mm256_max_ps(mx, w);
        }
    }
    float mt[8];
    _mm256_storeu_ps(mt, mx), mx = _mm256_set1_ps(*max_element(mt, mt + 8));
    for (int l = 0; l < nb; ++l) {
        const int j = B[l];
        const __m256 w = _mm256_loadu_ps(p + j);
        const __m256 x = _mm256_max_ps(_mm256_sub_ps(w, mx), _mm256_set1_ps(-69.f));
        const __m256 n = _mm256_round_ps(_mm256_mul_ps(x, _mm256_set1_ps(1.44269504f)), 8);
        const __m256 r = _mm256_fnmadd_ps(n, _mm256_set1_ps(0.69314718f), x);
        __m256 y = _mm256_fmadd_ps(r, _mm256_set1_ps(0.0416667f), _mm256_set1_ps(0.1666667f));
        y = _mm256_fmadd_ps(y, r, _mm256_set1_ps(0.5f));
        y = _mm256_fmadd_ps(y, r, _mm256_set1_ps(1.f));
        y = _mm256_fmadd_ps(y, r, _mm256_set1_ps(1.f));
        const __m256i e = _mm256_slli_epi32(_mm256_add_epi32(_mm256_cvtps_epi32(n), _mm256_set1_epi32(127)), 23);
        y = _mm256_mul_ps(y, _mm256_castsi256_ps(e));
        _mm256_storeu_ps(p + j, _mm256_and_ps(y, _mm256_cmp_ps(w, _mm256_set1_ps(-1e29f), _CMP_GT_OQ)));
    }
}

// x += f·b / Σ f·b, f packed; returns Σ f·b · 1e30.
AVX float addVisits(const float *f, const float *b, const int *B, int nb, float *x) {
    const __m256 g = _mm256_set1_ps(1e15f);  // against underflow
    __m256 a = _mm256_setzero_ps();
    for (int l = 0; l < nb; ++l)
        a = _mm256_fmadd_ps(_mm256_mul_ps(_mm256_loadu_ps(f + l * 8), g), _mm256_mul_ps(_mm256_loadu_ps(b + B[l]), g), a);
    float t[8];
    _mm256_storeu_ps(t, a);
    const float s = t[0] + t[1] + t[2] + t[3] + t[4] + t[5] + t[6] + t[7];
    const __m256 q = _mm256_set1_ps(1e15f / max(s, 1e-30f));
    for (int l = 0; l < nb; ++l) {
        const __m256 y = _mm256_mul_ps(_mm256_mul_ps(_mm256_loadu_ps(f + l * 8), g), _mm256_mul_ps(_mm256_loadu_ps(b + B[l]), q));
        _mm256_storeu_ps(x + B[l], _mm256_add_ps(_mm256_loadu_ps(x + B[l]), y));
    }
    return s;
}

struct Cd {
    float q;  // score of the arc and its node
    int v;
};
// The agents v with a[v] + b[v] within g of the least; returns their number.
AVX int pick(const float *a, const float *b, int m, float g, Cd *o) {
    __m256 x = _mm256_set1_ps(1e30f);
    for (int j = 0; j < m; j += 8) x = _mm256_min_ps(x, _mm256_add_ps(_mm256_loadu_ps(a + j), _mm256_loadu_ps(b + j)));
    float t[8];
    _mm256_storeu_ps(t, x), x = _mm256_set1_ps(min(*min_element(t, t + 8) + g, 1e29f));
    int n = 0;
    for (int j = 0; j < m; j += 8) {
        const __m256 y = _mm256_add_ps(_mm256_loadu_ps(a + j), _mm256_loadu_ps(b + j));
        int k = _mm256_movemask_ps(_mm256_cmp_ps(y, x, _CMP_LT_OQ));
        if (k) _mm256_storeu_ps(t, y);
        for (; k; k &= k - 1) o[n++] = {t[__builtin_ctz(k)], j + __builtin_ctz(k)};
    }
    return n;
}

// out[B] += c · g, g packed
AVX void axpyP(float *out, float c, const float *g, const int *B, int nb) {
    const __m256 x = _mm256_set1_ps(c);
    for (int l = 0; l < nb; ++l) _mm256_storeu_ps(out + B[l], _mm256_fmadd_ps(x, _mm256_loadu_ps(g + l * 8), _mm256_loadu_ps(out + B[l])));
}

struct Pricer {  // agents are EDF ranks
    int k0 = 0, m = 0, ld = 0;  // start position; number of open agents, rounded up to 16
    double t = 0, c = 0;        // temperature; unit of S per unit of token cost
    vector<float> rc;           // rc(u, v), N rounded up to 8 per row
    vector<double> rs, re;      // rc(start, v), rc(v, end)
    vector<int> lo, hi;         // position windows
    vector<double> O, pin, pi, Ts, Ps;
    vector<double> q, x, vis;   // share of states with last agent u; wanted visits (0: closed); visits
    vector<int> id;             // open agents
    float *Ks;                  // K over id, rows aligned to 64 bytes
    vector<float> K, Kb, nu, b, f;  // exp(−rc/t), Ks's storage; node weights; backward, forward sums
    double all = 0, sec = 0, unit = 0;   // time in pass(); the recent part of it and its work (decaying)
    // Nodes (k, i) used: [0] those in the windows (full pass), [1] those with ≥ PR_EPS of i's visits after the next
    // full pass, by the last one (an agent still unplaced by then needs its late nodes). Per position k: the agents, and the blocks of 8 they are in.
    vector<vector<int>> row[2], blk[2];
    bool few = false;  // use [1]; id must not change then
    int lastA = 0;     // the node set of the last pass
    int left = 0;      // calls of open() until the next full pass
    // 13s: node terms A_a(j) (rank a, stride N + 2) as add rows, filled over the windows' blocks when A, id or t changed (addSet < 0),
    // else only the columns of dirtyAg; keepP: keep the forward pass's visits p(j, i) in pmg.
    bool useA = false, keepP = false;
    int addSet = -1;
    vector<double> Am;
    vector<float> addM, pmg;
    vector<int> dirtyAg, pos;  // pos: index in id per rank
#ifdef LOCAL
#ifdef PR_CHK
    ll ckN = 0, ckB = 0;
#endif
#endif

    void setT(double nt) {
        t = nt, left = 0, addSet = -1, K.resize(rc.size());
        for (size_t i = 0; i < K.size(); ++i) K[i] = rc[i] > 1e8 ? 0.f : max(1e-30f, expf((float)(-rc[i] / t)));
    }

    void open(int k) {  // from q, x
        k0 = k;
        if (left-- > 0) return;
        few = false, id.clear();
        for (int v = 0; v < N; ++v)
            if (x[v] > 0 || q[v] > 0) id.push_back(v);
        m = (int)id.size(), ld = (m + 15) & ~15, addSet = -1, pos.assign(N, -1);
        for (int i = 0; i < m; ++i) pos[id[i]] = i;
        Kb.assign((size_t)m * ld + 16, 0), Ks = Kb.data();
        while ((size_t)Ks & 63) ++Ks;
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < m; ++j) Ks[(size_t)i * ld + j] = K[(size_t)id[i] * ((N + 7) & ~7) + id[j]];
    }

    // The next one will be rp positions later; b is wanted for all agents up to there. fwd: visits too.
    bool pass(int rp = 1, bool fwd = true) {
        const double t0 = elapsed();
        const size_t sz = (size_t)(N + 1) * ld;
        const int a = few;
        lastA = a;
        nu.resize(sz), b.resize(sz), f.resize(sz);
        vector<float> c0(ld), c1(ld), c2(ld), none(ld), as(ld), ae(ld), z(ld), out(ld + 8), xn(ld), xs(ld), one(ld, 1);  // xn, xs: visits up to the next full pass, after it
        vector<double> s(N + 1);
        vector<int> l(ld, 1 << 20), h(ld, -1), act;
        vector<const float *> rows;
        for (int i = 0; i < m; ++i) {
            const int v = id[i];
            if (x[v] > 0) l[i] = lo[v], h[i] = hi[v];
            c0[i] = (float)((pi[v] - c * pin[v] * Ts[k0]) / t), c1[i] = (float)(c * pin[v] / t), c2[i] = (float)(c * O[v] / t);
            as[i] = (float)(-rs[v] / t), ae[i] = (float)(-re[v] / t);
        }
        auto add = [&](int a, int k, int i) {
            row[a][k].push_back(i);
            if (blk[a][k].empty() || blk[a][k].back() != (i & ~7)) blk[a][k].push_back(i & ~7);
        };
        if (!a) {
            for (int y = 0; y < 2; ++y) {
                row[y].resize(N + 1), blk[y].resize(N + 1);
                for (int k = 0; k <= N; ++k) row[y][k].clear(), blk[y][k].clear();
            }
            for (int i = 0; i < m; ++i)
                for (int k = max(k0 + 1, l[i]); k <= min(N, h[i]); ++k) add(0, k, i);
        }
        auto bad = [&]() { return a && (few = false, pass(rp, fwd)); };
        const float nit = (float)(-1 / t);
        auto val = [&](int i, int k) { return (float)Am[(size_t)id[i] * (N + 2) + k] * nit + (k == 1 ? as[i] : k == N ? ae[i] : 0.f); };
        if (useA) {  // the windows only shrink while id stays
            addM.resize(sz);
            if (addSet < 0) {
                for (int B0 = 0; B0 < m; B0 += 8) {
                    int k1 = 1 << 20, k2 = -1;
                    for (int i = B0; i < B0 + 8 && i < m; ++i) k1 = min(k1, l[i]), k2 = max(k2, h[i]);
                    for (int k = max(k1, k0 + 1); k <= min(k2, N); ++k)
                        for (int y = 0; y < 8; ++y) addM[(size_t)k * ld + B0 + y] = B0 + y < m ? val(B0 + y, k) : 0.f;
                }
                addSet = 0;
            } else
                for (int v : dirtyAg) {
                    const int i = pos[v];
                    if (i >= 0 && x[v] > 0)
                        for (int k = max(k0 + 1, l[i]); k <= min(N, h[i]); ++k) addM[(size_t)k * ld + i] = val(i, k);
                }
            dirtyAg.clear();
#ifdef LOCAL
#ifdef PR_CHK
            for (int k = k0 + 1; k <= N; ++k)
                for (int B0 : blk[a][k])
                    for (int i = B0; i < B0 + 8 && i < m; ++i)
                        if (l[i] <= k && k <= h[i]) ++ckN, ckB += val(i, k) != addM[(size_t)k * ld + i];  // stale rows
#endif
#endif
        }
        if (keepP && fwd) pmg.resize(sz);
        for (int k = k0 + 1; k <= N; ++k)
            nodeRow(useA ? &addM[(size_t)k * ld] : k == 1 ? as.data() : k == N ? ae.data() : none.data(), c0.data(), c1.data(), c2.data(), l.data(), h.data(), k,
                (float)(Ts[k - 1] - Ts[k0]), (float)Ps[k], blk[a][k].data(), (int)blk[a][k].size(), &nu[(size_t)k * ld]);
        fill(&b[(size_t)N * ld], &b[(size_t)N * ld] + ld, 1.f);
        auto from = [&](int k) {  // the agents used at k
            act.clear(), rows.clear();
            if (k > k0 + rp + 3 || (k > k0 && !a)) act = row[a][k];
            else
                for (int i = 0; i < m; ++i)
                    if (k == k0 ? q[id[i]] > 0 : l[i] <= k && k <= h[i]) act.push_back(i);
            for (int i : act) rows.push_back(&Ks[(size_t)i * ld]);
        };
        for (int k = N - 1; k >= max(1, k0); --k) {
            float *bk = &b[(size_t)k * ld];
            const vector<int> &B = blk[a][k + 1];
            const int nb = (int)B.size();
            if (!(mulMax(z.data(), bk + ld, &nu[(size_t)(k + 1) * ld], B.data(), nb) > 0)) return bad();
            from(k);
            gemv(rows.data(), (int)rows.size(), z.data(), B.data(), nb, out.data());
            float mx = 0;
            for (size_t i = 0; i < act.size(); ++i) mx = max(mx, out[i]);
            if (!(mx > 0)) return bad();
            fill(bk, bk + ld, 0.f);
            for (size_t i = 0; i < act.size(); ++i) bk[act[i]] = out[i] / mx;
        }
        if (fwd) {
            if (k0) {
                float mx = 0, *fk = &f[(size_t)k0 * ld];
                for (int i = 0; i < m; ++i) mx = max(mx, fk[i] = (float)q[id[i]] / max(b[(size_t)k0 * ld + i], 1e-30f));
                for (int i = 0; i < m; ++i) fk[i] /= mx;
            }
            for (int k = k0 + 1; k <= N; ++k) {
                float *fk = &f[(size_t)k * ld];
                const vector<int> &B = blk[a][k];
                const int nb = (int)B.size();
                const float *u = one.data();
                if (k > 1) {
                    from(k - 1);
                    for (size_t i = 0; i < act.size(); ++i) out[i] = fk[act[i] - ld];
                    gemvT(rows.data(), out.data(), (int)rows.size(), B.data(), nb, z.data());
                    for (int y = 0; y < nb; ++y) copy(&z[y * 8], &z[y * 8] + 8, fk + B[y]);
                    u = fk;
                }
                if (!(mulMax(z.data(), u, &nu[(size_t)k * ld], B.data(), nb) > 0)) return bad();
                for (int y = 0; y < nb; ++y) copy(&z[y * 8], &z[y * 8] + 8, fk + B[y]);
                s[k] = addVisits(z.data(), &b[(size_t)k * ld], B.data(), nb, k > k0 + PR_FULL * rp ? xs.data() : xn.data());
                if (keepP) {
                    float *pr = &pmg[(size_t)k * ld];
                    fill(pr, pr + ld, 0.f);
                    const double sc = 1e30 / max(s[k], 1e-30);
                    for (int l = 0; l < nb; ++l)
                        for (int y = 0; y < 8; ++y) pr[B[l] + y] = (float)((double)z[l * 8 + y] * b[(size_t)k * ld + B[l] + y] * sc);
                }
            }
            if (!a)
                for (int k = k0 + 1; k <= N; ++k)
                    for (int i : row[0][k])
                        if (1e30 * f[(size_t)k * ld + i] * b[(size_t)k * ld + i] >= s[k] * PR_EPS * min((double)xs[i], x[id[i]])) add(1, k, i);
            for (int i = 0; i < m; ++i) vis[id[i]] = xn[i] + xs[i];
            if (!a) few = true, left = PR_FULL;
        }
        const double dt = elapsed() - t0;
        all += dt, sec = 0.95 * sec + dt, unit = 0.95 * unit + (fwd + 1) * (N - k0);
        return true;
    }

    double step(vector<double> &d, double eta, double mu) {  // one update of pi (with momentum d); returns Σ |vis − x|
        double e = 0;
        for (int v = 0; v < N; ++v)
            if (x[v] > 0) {
                e += fabs(vis[v] - x[v]);
                d[v] = mu * d[v] - eta * t * max(-30.0, min(30.0, log(max(vis[v], 1e-30) / x[v])));
                pi[v] += d[v];
            }
        return e;
    }
};

// q2 (24c, IM-73): per state, the unplaced agents by Smith rank (sb) and, per 64-block, the unplaced O before it (lo), pin after it (hi).
struct X24 {
    uint64_t sb[8];
    double lo[8], hi[8];
};
alignas(32) uint64_t q2M[16][4];          // lanes of a 4-bit mask
alignas(32) double q2O[520], q2P[520];   // O, pin by Smith rank (0 past N)
// sO = Σ q2O over the bits of l, sP = Σ q2P over those of h, in one 64-block (exact: integers)
AVX void q2blk(const double *O, const double *P, uint64_t l, uint64_t h, double &sO, double &sP) {
    __m256d a0 = _mm256_setzero_pd(), a1 = a0, b0 = a0, b1 = a0;
    for (int i = 0; i < 64; i += 8) {
        a0 = _mm256_add_pd(a0, _mm256_and_pd(_mm256_load_pd(O + i), _mm256_load_pd((double *)q2M[l >> i & 15])));
        a1 = _mm256_add_pd(a1, _mm256_and_pd(_mm256_load_pd(O + i + 4), _mm256_load_pd((double *)q2M[l >> (i + 4) & 15])));
        b0 = _mm256_add_pd(b0, _mm256_and_pd(_mm256_load_pd(P + i), _mm256_load_pd((double *)q2M[h >> i & 15])));
        b1 = _mm256_add_pd(b1, _mm256_and_pd(_mm256_load_pd(P + i + 4), _mm256_load_pd((double *)q2M[h >> (i + 4) & 15])));
    }
    double t[4], u[4];
    _mm256_storeu_pd(t, _mm256_add_pd(a0, a1)), _mm256_storeu_pd(u, _mm256_add_pd(b0, b1));
    sO = (t[0] + t[1]) + (t[2] + t[3]), sP = (u[0] + u[1]) + (u[2] + u[3]);
}

// A beam guided by position prices; G: gain around which the score is linearised; tEnd: deadline.
vector<int> priced(double G, double w, double tEnd) {
    [[maybe_unused]] const double t00 = elapsed();
    buildAssign(G);
    const int n = N + 1, NW = (N + 63) >> 6;
    Pricer P;
    vector<int> so(N), eo(N), er(N), le(N), te(N);
    iota(so.begin(), so.end(), 0), iota(eo.begin(), eo.end(), 0);
    sort(eo.begin(), eo.end(), edfBefore);
    for (int i = 0; i < N; ++i) er[eo[i]] = i, le[i] = tl[eo[i]], te[i] = tr[eo[i]];
    sort(so.begin(), so.end(), [&](int a, int b) { ll x = O[eo[a]] * pin[eo[b]], y = O[eo[b]] * pin[eo[a]]; return x != y ? x < y : a < b; });
    P.lo = le, P.hi = te, P.rc.resize((size_t)N * ((N + 7) & ~7), 1e9f), P.rs.resize(N), P.re.resize(N), P.O.resize(N), P.pin.resize(N);
    P.pi.assign(N, 0), P.Ts.assign(N + 1, 0), P.Ps.assign(N + 1, 0), P.q.assign(N, 0), P.x.assign(N, 1), P.vis.assign(N, 0);
    P.c = 1 / (asgF * (double)B);
    for (int i = 0; i < N; ++i) {
        const int u = eo[i];
        P.rs[i] = max(0.0, asg.A[(size_t)N * n + u]), P.re[i] = max(0.0, asg.A[(size_t)u * n + N]), P.O[i] = (double)O[u], P.pin[i] = (double)pin[u];
        for (int j = 0; j < N; ++j) P.rc[(size_t)i * ((N + 7) & ~7) + j] = (float)max(0.0, asg.A[(size_t)u * n + eo[j]]);
    }
    auto reference = [&](int k) {  // Ts, Ps from position k on: the agents by share x, in Smith order
        double a = 0;
        vector<double> xo(N + 2, 0), yo(N + 2, 0);
        for (int v = 0; v < N; ++v) a += P.O[v] * (1 - P.x[v]);
        double pos = k;
        for (int v : so)
            for (double r = P.x[v]; r > 1e-9;) {
                const int j = min(N, (int)floor(pos + 1e-9) + 1);
                const double y = j == N ? r : min(r, max(1e-9, j - pos));
                xo[j] += y * P.O[v], yo[j] += y * P.pin[v], pos += y, r -= y;
            }
        P.Ts[k] = a, P.Ps[N] = 0;
        for (int j = k + 1; j <= N; ++j) P.Ts[j] = P.Ts[j - 1] + xo[j];
        for (int j = N; j > k; --j) P.Ps[j - 1] = P.Ps[j] + yo[j];
    };
    reference(0);
    for (int v = 0; v < N; ++v) {  // initial prices: the least node costs
        double x = 1e300;
        for (int k = le[v]; k <= te[v]; ++k) x = min(x, P.c * (P.pin[v] * P.Ts[k - 1] + P.O[v] * P.Ps[k]));
        P.pi[v] = x;
    }
    // Direct predecessors of v: bitset words pm[po[v] .. po[v+1]); successors: sq[qo[v] .. qo[v+1]).
    vector<int> po(N + 1), qo(N + 1), sq;
    vector<pair<int, uint64_t>> pm;
    vector<vector<int>> rel(N + 2), inc(N);  // agents by tl; arcs at each agent
    auto red = [](int u, int v) { return (anc[v] & desc_[u]).any(); };  // u → v follows from other arcs
    // Precedence multipliers (13s, IM-68) mu_uv(k') ≥ 0, k' in [r0, r1] = [max(lo_v, 1), hi_u], on the reduced arcs u → v whose range
    // is not empty. Constraint C_v(k') ≤ C_u(k' − 1), C_a(k) = 1 − x_a + the visits of a at k0 < j ≤ k in the last forward pass.
    // The node (j, a) costs A_a(j) more: Σ over in-arcs of Σ_{k' ≥ j} mu − Σ over out-arcs of Σ_{k' > j} mu. A state at level k pays
    // pe = pi + PR_PCW·δ(k) per unplaced agent, δ_a(k) = Σ_out T(k) − Σ_in T(k), T(k) = Σ_{k' > k} mu (suf: per-arc suffix sums).
    struct Arc {
        int u, v, r0, r1, off;
    };
    vector<Arc> arcs;
    ll sumR = 0;
    for (int i = 0; i < N; ++i) {
        const int v = eo[i];
        uint64_t mk[8] = {};
        for (int u : preds[v])
            if (!red(u, v)) mk[er[u] >> 6] |= 1ULL << (er[u] & 63);
        for (int a = 0; a < NW; ++a)
            if (mk[a]) pm.push_back({a, mk[a]});
        for (int s : succs[v])
            if (!red(v, s)) {
                const int w = er[s], r0 = max(le[w], 1);
                sq.push_back(w);
                if (r0 <= te[i]) inc[i].push_back((int)arcs.size()), inc[w].push_back((int)arcs.size()), arcs.push_back({i, w, r0, te[i], (int)sumR}), sumR += te[i] - r0 + 1;
            }
        po[i + 1] = (int)pm.size(), qo[i + 1] = (int)sq.size(), rel[le[i]].push_back(i);
    }
    const bool pmOn = PR_PM > 0;  // M ≤ 5000: sumR ≤ 2.5M, 30 MB
    const int S = N + 2;
    vector<float> mu, dmu, suf;  // multipliers, momentum, suffix sums
    vector<double> Ca, pe;
    vector<char> xd(N, 0), nd;  // x reached 0; ends of open arcs
    if (pmOn) mu.assign(sumR, 0), dmu = suf = mu, Ca.assign((size_t)N * S, 0), P.Am = Ca, P.useA = P.keepP = true;
    [[maybe_unused]] int nPre = 0, nMu = 0, nR2 = 0, nR1 = 0;
    [[maybe_unused]] double muT = 0;
    auto rowA = [&](int b, double *A) {  // A_b, from its open arcs in arc order
        fill(A, A + S, 0.0);
        for (int j : inc[b]) {
            const Arc &e = arcs[j];
            if (P.x[e.u] > 0 && P.x[e.v] > 0)
                for (int kk = max(e.r0, P.k0 + 1); kk <= e.r1; ++kk) {
                    const double m = mu[e.off + kk - e.r0];
                    if (e.v == b) A[kk] += m;
                    else A[kk - 1] -= m;
                }
        }
        for (int j = N; j >= 0; --j) A[j] += A[j + 1];
    };
    auto timed = [&](auto f) {  // counted as pricing time
        const double t0 = elapsed();
        f();
        const double dt = elapsed() - t0;
        P.all += dt, P.sec += dt, muT += dt;
    };
    auto muStep = [&]() {  // from the last forward pass's visits; then A
        timed([&]() {
            const int k0 = P.k0, L = P.ld;
            nd.assign(N, 0);
            for (const Arc &e : arcs)
                if (P.x[e.u] > 0 && P.x[e.v] > 0 && max(e.r0, k0 + 1) <= e.r1) nd[e.u] = nd[e.v] = 1;
            for (int i = 0; i < P.m; ++i)
                if (nd[P.id[i]]) {
                    double c = 1 - P.x[P.id[i]], *C = &Ca[(size_t)P.id[i] * S];
                    C[k0] = c;
                    for (int j = k0 + 1; j <= N; ++j) c += P.pmg[(size_t)j * L + i], C[j] = c;
                }
            const double ce = PR_PE * P.t;
            for (const Arc &e : arcs)
                if (P.x[e.u] > 0 && P.x[e.v] > 0) {
                    const double *Cv = &Ca[(size_t)e.v * S], *Cu = &Ca[(size_t)e.u * S];
                    double sa = 0;
                    for (int kk = e.r1, b0 = e.off - e.r0; kk >= max(e.r0, k0 + 1); --kk) {
                        float &m = mu[b0 + kk], &dd = dmu[b0 + kk];
                        const float o = m;
                        dd = (float)(PR_PMU * dd + ce * (Cv[kk] - Cu[kk - 1])), m = max(0.f, (float)(m + dd)), dd = m - o;
                        sa += m, suf[b0 + kk] = (float)sa;
                    }
                }
            for (int b = 0; b < N; ++b) rowA(b, &P.Am[(size_t)b * S]);
            P.addSet = -1, ++nMu;
        });
    };
    auto drop = [&]() {  // arcs with an end whose x reached 0: redo the rows of their other ends
        timed([&]() {
            vector<int> af;
            for (int a = 0; a < N; ++a)
                if (!xd[a] && !(P.x[a] > 0)) {
                    xd[a] = 1;
                    for (int j : inc[a]) af.push_back(arcs[j].u ^ arcs[j].v ^ a);
                }
            sort(af.begin(), af.end()), af.erase(unique(af.begin(), af.end()), af.end());
            for (int b : af)
                if (!xd[b]) rowA(b, &P.Am[(size_t)b * S]), P.dirtyAg.push_back(b);
        });
    };
    auto effP = [&](int k) {
        pe = P.pi;
        if (pmOn)
            for (const Arc &e : arcs) {
                const int lo = max(e.r0, k + 1);
                if (P.x[e.u] > 0 && P.x[e.v] > 0 && lo <= e.r1) pe[e.u] += PR_PCW * (double)suf[e.off + lo - e.r0], pe[e.v] -= PR_PCW * (double)suf[e.off + lo - e.r0];
            }
    };
#ifdef LOCAL
#ifdef PR_CHK
    ll ckA = 0, ckAB = 0, ckE = 0, ckEB = 0;
    auto chkA = [&]() {  // A from scratch, over all arcs in order (buildA of the lab)
        if (!pmOn) return;
        vector<double> A2((size_t)N * S, 0.0);
        for (const Arc &e : arcs)
            if (P.x[e.u] > 0 && P.x[e.v] > 0)
                for (int kk = max(e.r0, P.k0 + 1); kk <= e.r1; ++kk) A2[(size_t)e.v * S + kk] += mu[e.off + kk - e.r0], A2[(size_t)e.u * S + kk - 1] -= mu[e.off + kk - e.r0];
        for (int a = 0; a < N; ++a)
            if (P.x[a] > 0)
                for (int j = N; j > P.k0; --j) A2[(size_t)a * S + j] += A2[(size_t)a * S + j + 1], ++ckA, ckAB += A2[(size_t)a * S + j] != P.Am[(size_t)a * S + j];
    };
    auto chkE = [&](int k) {  // pe from direct sums of mu
        vector<double> p2 = P.pi, ab(N, 0);
        if (pmOn)
            for (const Arc &e : arcs)
                if (P.x[e.u] > 0 && P.x[e.v] > 0) {
                    double T = 0;
                    for (int kk = max(e.r0, k + 1); kk <= e.r1; ++kk) T += mu[e.off + kk - e.r0];
                    p2[e.u] += PR_PCW * T, p2[e.v] -= PR_PCW * T, ab[e.u] += fabs(T), ab[e.v] += fabs(T);
                }
        for (int v = 0; v < N; ++v) ++ckE, ckEB += fabs(p2[v] - pe[v]) > 1e-6 * (1 + ab[v]);
    };
#else
    auto chkA = []() {};
    auto chkE = [](int) {};
#endif
#endif
    vector<double> d(N, 0);
    [[maybe_unused]] double err = 0;
    int its = PR_ITS;
    for (int it = 0;; ++it) {  // cooling in 8 stages over the first 60%
        const double t = PR_T * 1000 * pow(PR_T0, 1 - min(1.0, floor(8 * it / (0.6 * its)) / 8));
        if (t != P.t) P.setT(t), P.open(0);
        if (!(it % PR_I)) P.few = false;
        if (!P.pass()) return {};
        if (it >= its) break;
#ifndef FIXED_ITERS
        if (!it) its = max(10, min(its, (int)(0.25 * (tEnd - elapsed()) / P.sec)));
#endif
        err = P.step(d, 0.1, 0.8);
        if (pmOn) {
            muStep(), ++nPre;
#ifdef LOCAL
            chkA();
#endif
        }
    }
    effP(0);
#ifdef LOCAL
    chkE(0);
#endif
    mt19937_64 zr(12345);
    vector<uint64_t> zb(N), zl(N);
    for (int v = 0; v < N; ++v) zb[v] = zr(), zl[v] = zr();
    struct St {
        uint64_t ue[8], av[8];  // unplaced; available at this level
        unsigned char nu[8];    // unplaced per word
        int last;
        uint64_t h;
        double g, pu;  // Σ rc + c·(token cost with all unplaced agents after the prefix) + Σ pi of the unplaced; Σ pin of the unplaced
        ll ph;         // orphan terms, 1/256 of the score
    };
    struct Key {
        double sc;
        uint64_t h;  // hash of (placed set, last)
        uint32_t t;  // parent << 9 | agent
        int dq;      // change of ph
    };
    // Orphan terms (13q, IM-66): from the arc flows Fl(u, v) of the relaxed model in the last pass before the beam, each agent's PR_P
    // in-partners (largest share of its in-flow) and out-partners. ph = t·(PR_AI·Σ over the unplaced v of the shares of v's in-partners
    // that are placed and not last + PR_AO·Σ of the shares of v's out-partners that are placed): flow they can no longer use.
    // A function of (placed set, last), so the dedup stays exact. Child v of a state with last L: ph += A(L) + cv[v] − (placed weight of mq[v]),
    // A(L) = unplaced weight of rq[L]. Weights in 1/256 of the score.
    const bool qOn = PR_AI > 0 || PR_AO > 0;
    struct QE {
        int u, w;
    };
    vector<vector<QE>> oi(N), oo(N), mq(N), rq(N);  // in-, out-partners; v's in-, out-partners and the u that have v as an out-partner; the w that have L as an in-partner
    vector<ll> cv(N, 0), cl(N, 0), sv(N, 0);        // weight of the out-reverse part of mq; of rq; of oi + oo
    ll svx = 0;
    if (qOn) {
        const int m = P.m, L = P.ld, A = P.lastA;  // P's f, nu, b agree: the loop ended on a forward pass
        vector<float> M((size_t)m * L, 0.f), g(L + 8), out(L + 8);
        vector<const float *> rows;
        vector<int> us;
        for (int k = 2; k <= N; ++k) {  // M(u, v) = Σ_k f_{k−1}(u)·ν_k(v)·b_k(v) / (the flow at k), over the nodes the pass computed
            const vector<int> &B = P.blk[A][k];
            const int nb = (int)B.size();
            const float *fk = &P.f[(size_t)(k - 1) * L], *nk = &P.nu[(size_t)k * L], *bk = &P.b[(size_t)k * L];
            for (int l = 0; l < nb; ++l)
                for (int y = 0; y < 8; ++y) g[l * 8 + y] = nk[B[l] + y] * 1e15f * bk[B[l] + y];
            us.clear(), rows.clear();
            for (int i : P.row[A][k - 1])
                if (fk[i] > 0) us.push_back(i), rows.push_back(&P.Ks[(size_t)i * L]);
            if (us.empty() || !nb) continue;
            gemv(rows.data(), (int)rows.size(), g.data(), B.data(), nb, out.data());
            double tot = 0;
            for (size_t i = 0; i < us.size(); ++i) tot += (double)fk[us[i]] * out[i];
            if (!(tot > 0)) continue;
            for (size_t i = 0; i < us.size(); ++i) axpyP(&M[(size_t)us[i] * L], (float)(fk[us[i]] / tot), g.data(), B.data(), nb);
        }
        vector<double> xi(m, 0), xo(m, 0);
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < m; ++j) {
                float &w = M[(size_t)i * L + j];
                w *= P.Ks[(size_t)i * L + j];  // Fl
                xo[i] += w, xi[j] += w;
            }
        vector<pair<float, int>> c;
        for (int j = 0; j < m; ++j)
            for (int y = 0; y < 2; ++y) {  // y 0: in-partners of id[j], 1: out-partners
                const double a = y ? PR_AO : PR_AI, x = y ? xo[j] : xi[j];
                if (!(a > 0 && x > 0)) continue;
                c.clear();
                for (int i = 0; i < m; ++i) {
                    const float w = y ? M[(size_t)j * L + i] : M[(size_t)i * L + j];
                    if (w > 0 && i != j) c.push_back({w, i});
                }
                const int p = min((int)c.size(), PR_P);
                partial_sort(c.begin(), c.begin() + p, c.end(), [](const pair<float, int> &a, const pair<float, int> &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
                for (int z = 0; z < p; ++z) {
                    const int w = (int)llround(P.t * a * c[z].first / x * 256.0);
                    if (w > 0) (y ? oo : oi)[P.id[j]].push_back({P.id[c[z].second], w});
                }
            }
        for (int v = 0; v < N; ++v) {
            for (const QE &e : oi[v]) mq[v].push_back(e), rq[e.u].push_back({v, e.w}), cl[e.u] += e.w, sv[v] += e.w;
            for (const QE &e : oo[v]) mq[v].push_back(e), mq[e.u].push_back({v, e.w}), cv[e.u] += e.w, sv[v] += e.w;
        }
        for (int v = 0; v < N; ++v) svx = max(svx, sv[v]);
    }
    auto plw = [](const St &s, const QE *x, const QE *e) {  // weight of the entries whose agent is placed
        ll a = 0;
        for (; x != e; ++x) a += x->w & -(int)(~s.ue[x->u >> 6] >> (x->u & 63) & 1);
        return a;
    };
    auto aOf = [&](const St &s) { return s.last < N ? cl[s.last] - plw(s, rq[s.last].data(), rq[s.last].data() + rq[s.last].size()) : 0LL; };
#ifdef LOCAL
#ifdef PR_CHK
    auto phiOf = [&](const St &s) {  // from scratch
        ll r = 0;
        auto pl = [&](int u) { return !(s.ue[u >> 6] >> (u & 63) & 1); };
        for (int v = 0; v < N; ++v)
            if (!pl(v)) {
                for (const QE &e : oi[v]) r += pl(e.u) && e.u != s.last ? e.w : 0;
                for (const QE &e : oo[v]) r += pl(e.u) ? e.w : 0;
            }
        return r;
    };
    mt19937_64 chkR(777);
    ll nChk = 0, nBad = 0;
#endif
#endif
    St s0{};
    s0.last = N;
    for (int i = 0; i < N; ++i) {
        s0.ue[i >> 6] |= 1ULL << (i & 63), ++s0.nu[i >> 6], s0.g += pe[i], s0.pu += P.pin[i];
        if (po[i] == po[i + 1] && le[i] == 1) s0.av[i >> 6] |= 1ULL << (i & 63);
    }
    // Second-order cost term (24c, IM-73; lab E-200): q2 = W2·(SC(U) − Σ_{v ∈ U} g_v), U the unplaced set, SC(U) = Σ over a before b in
    // Smith order of O_a·pin_b, g_v = pin_v·Σ_{a before v} x_a·O_a + O_v·Σ_{b after v} x_b·pin_b at the x of the prices that score the
    // children (F-82). Folded into g: a child placing v adds W2·(ΔSC + g_v); a repricing moves g by −W2·(g_new − g_old) through dv.
    // Only if dLog ≥ PR_Q2G (F-83); else no extra state at all.
    const bool q2on = PR_Q2 > 0 && dLog >= PR_Q2G;
    const double W2 = PR_Q2 * P.c;
    vector<int> q2R(N);  // Smith rank of EDF rank v
    vector<double> q2g(N), q2n(N);
    vector<X24> bx, nbx;
    auto q2G = [&](vector<double> &g) {  // g_v at x = P.x
        double A = 0, Bp = 0;
        for (int v = 0; v < N; ++v) Bp += P.x[v] * P.pin[v];
        for (int v : so) Bp -= P.x[v] * P.pin[v], g[v] = P.pin[v] * A + P.O[v] * Bp, A += P.x[v] * P.O[v];
    };
    auto q2B = [&](const uint64_t *ue, X24 &X) {  // from scratch
        X = {};
        for (int v = 0; v < N; ++v)
            if (ue[v >> 6] >> (v & 63) & 1) {
                const int r = q2R[v];
                X.sb[r >> 6] |= 1ULL << (r & 63);
                for (int a = (r >> 6) + 1; a < 8; ++a) X.lo[a] += q2O[r];
                for (int a = 0; a < (r >> 6); ++a) X.hi[a] += q2P[r];
            }
    };
    auto q2D = [&](const X24 &X, int v) {  // SC(U \ v) − SC(U), v in U
        const int r = q2R[v], w = r >> 6, b = r & 63;
        const uint64_t z = X.sb[w];
        double sO, sP;
        q2blk(q2O + w * 64, q2P + w * 64, z & ((1ULL << b) - 1), z & ~((2ULL << b) - 1), sO, sP);
        return -(q2P[r] * (X.lo[w] + sO) + q2O[r] * (X.hi[w] + sP));
    };
    auto q2SC = [&](const X24 &X) {  // SC by a scan of the bitset
        double a = 0, c = 0;
        for (int w = 0; w < 8; ++w)
            for (uint64_t z = X.sb[w]; z; z &= z - 1) {
                const int r = w * 64 + __builtin_ctzll(z);
                c += a * q2P[r], a += q2O[r];
            }
        return c;
    };
#ifdef LOCAL
#ifdef PR_CHK
    vector<array<double, 2>> cq, ncq;  // SC and W2·q2, tracked
#endif
#endif
    if (q2on) {
        for (int i = 0; i < N; ++i) q2R[so[i]] = i;
        for (int i = 0; i < 520; ++i) q2O[i] = i < N ? P.O[so[i]] : 0, q2P[i] = i < N ? P.pin[so[i]] : 0;
        for (int i = 0; i < 64; ++i) q2M[i >> 2][i & 3] = -(uint64_t)(i >> 2 >> (i & 3) & 1);
        X24 x0;
        q2G(q2g), q2B(s0.ue, x0);
        const double sc = q2SC(x0);
        double sg = 0;
        for (int v = 0; v < N; ++v) sg += q2g[v];
        s0.g += W2 * (sc - sg), bx.push_back(x0);
#ifdef LOCAL
#ifdef PR_CHK
        cq.push_back({sc, W2 * (sc - sg)});
#endif
#endif
    }
#ifdef LOCAL
#ifdef PR_CHK
    // From scratch on 50 random states per level, after admission and after a repricing: the extra state against a rebuild, SC against
    // its own exact sort, the tracked W2·q2 against W2·(SC − Σ g) with g recomputed naively.
    mt19937_64 q2r(2424);
    ll q2N = 0, q2X = 0;
    double q2Se = 0, q2Qe = 0, q2Qr = 0;
    vector<int> q2s(N);
    vector<double> q2gs(N);
    auto q2Chk = [&](const auto &bm) {
        iota(q2s.begin(), q2s.end(), 0);
        sort(q2s.begin(), q2s.end(), [&](int a, int b) { const __int128 x = (__int128)(ll)P.O[a] * (ll)P.pin[b], y = (__int128)(ll)P.O[b] * (ll)P.pin[a]; return x != y ? x < y : a < b; });
        for (int i = 0; i < N; ++i) {
            const int v = q2s[i];
            double A = 0, Bp = 0;
            for (int j = 0; j < i; ++j) A += P.x[q2s[j]] * P.O[q2s[j]];
            for (int j = i + 1; j < N; ++j) Bp += P.x[q2s[j]] * P.pin[q2s[j]];
            q2gs[v] = P.pin[v] * A + P.O[v] * Bp;
        }
        for (int y = 0; y < 50; ++y) {
            const int j = (int)(q2r() % bm.size());
            X24 X;
            q2B(bm[j].ue, X);
            bool bad = false;
            for (int w = 0; w < 8; ++w) bad |= X.sb[w] != bx[j].sb[w] || X.lo[w] != bx[j].lo[w] || X.hi[w] != bx[j].hi[w];
            __int128 acc = 0, sc = 0;
            double sg = 0;
            for (int v : q2s)
                if (bm[j].ue[v >> 6] >> (v & 63) & 1) sc += acc * (ll)P.pin[v], acc += (ll)P.O[v], sg += q2gs[v];
            const double q = W2 * ((double)sc - sg);
            q2X += bad || cq[j][0] != (double)sc, q2Se = max(q2Se, fabs(cq[j][0] - (double)sc)), q2Qe = max(q2Qe, fabs(cq[j][1] - q)), q2Qr = max(q2Qr, fabs(q)), ++q2N;
        }
    };
#endif
#endif
#ifdef FIXED_ITERS
    const int W0 = (int)min((double)PR_WMAX, max(1.0, w * 250000.0 / ((double)N * N)));
#else
    const int W0 = PR_WMAX;
    (void)w;
#endif
    vector<uint32_t> tree;
    vector<size_t> lv(N + 2, 0);
    tree.reserve(min((size_t)W0 * N, (size_t)PR_TREE));
    int Wb = W0, stamp = 0, rp = PR_RP, np = PR_NP, nRep = 0;
    vector<uint64_t> hk(4 * W0 + 64, 0);  // hash, its low 12 bits replaced by the stamp
    vector<int> kb, kc, ra(n), rk(n, 0);
    vector<char> ok;
    vector<St> beam{s0}, nb;
    beam.reserve(W0), nb.reserve(W0);
    vector<Key> ks;
    vector<pair<uint64_t, int>> k2;
    vector<Cd> act;
    const vector<float> zero(N + 8, 0);
    const int NS = (N + 7) & ~7;
    vector<float> node(NS), avail(NS), gap(n, 8000.f);
    vector<double> co(N), dv(N), sum(W0 + 1);
    vector<int> lc(n), sm(W0 + 1, 0);  // states by last agent; sm: level at which sum was set
    uint64_t un[8] = {}, aa[8] = {}, ia[8];  // over the beam: ∪ ue, ∪ av, ∩ ue
    double p0 = s0.pu;                       // least pu
    for (int a = 0; a < 8; ++a) aa[a] = s0.av[a], un[a] = ia[a] = s0.ue[a];
    // Orphan sums per level (13t): of mq[v], the entries whose agent is placed in every state of the beam add mb[v] to plw; those
    // unplaced in every state add 0; the others, mc[mo[v] .. mo[v + 1]), are tested per state.
    vector<QE> mc;
    vector<int> mo(N + 1, 0);
    vector<ll> mb(N, 0);
    static const auto pc8 = [] {  // bits set per byte
        array<unsigned char, 256> c{};
        for (int y = 1; y < 256; ++y) c[y] = (unsigned char)(c[y >> 1] + (y & 1));
        return c;
    }();
    const double tb = elapsed();
#ifndef FIXED_ITERS
    if (tb > tEnd - 0.2) return {};
#endif
    [[maybe_unused]] auto priceTime = [&](int k, int r) {  // predicted time of the repricings after level k, every r levels
        double s = 0;
        for (int j = (k / r + 1) * r; j < N - 2; j += r) s += (np + 1) * P.sec / P.unit * (N - j);
        return s;
    };
    [[maybe_unused]] double done = 0, rT = 0, rP = 0, lastP = 0, tl0 = tb, sec0 = P.all;
    [[maybe_unused]] int wmin = W0, redos = 0;
    double use = 1;
    for (int k = 1; k <= N; ++k) {
#ifndef FIXED_ITERS
        // Width: as in construct(), without the pricing time.
        const double t = elapsed() - P.all + sec0;
        rT = 0.95 * rT + t - tl0, rP = 0.95 * rP + lastP, tl0 = t;
        rp = PR_RP, np = PR_NP;
        if (priceTime(k, rp) > PR_F2 * (tEnd - elapsed())) np = 1;
        while (rp < 4 && priceTime(k, rp) > PR_F * (tEnd - elapsed())) ++rp;
        const double left = max((1 - PR_F) * (tEnd - elapsed()), tEnd - elapsed() - priceTime(k, rp));
        if (done >= 8.0 * W0 || elapsed() - tb > 0.05 * (tEnd - tb)) Wb = (int)max(128.0, min((double)W0, left * rP / (rT * (N - k + 1))));
        wmin = min(wmin, Wb);
#endif
        if (tree.size() + Wb > PR_TREE) {  // drop the nodes without descendants
            vector<char> al(tree.size(), 0);
            vector<uint32_t> id(tree.size());  // new index in its level
            fill(al.begin() + lv[k - 1], al.end(), 1);
            for (int l = k - 1; l > 1; --l)
                for (size_t i = lv[l], e = l < k - 1 ? lv[l + 1] : tree.size(); i < e; ++i)
                    if (al[i]) al[lv[l - 1] + (tree[i] >> 9)] = 1;
            size_t w = 0, p = 0;
            for (int l = 1; l < k; ++l) {
                const size_t b = lv[l], e = l < k - 1 ? lv[l + 1] : tree.size(), o = w;
                for (size_t i = b; i < e; ++i)
                    if (al[i]) id[i] = (uint32_t)(w - o), tree[w++] = (l > 1 ? id[p + (tree[i] >> 9)] << 9 : 0) | (tree[i] & 511);
                p = b, lv[l] = o;
            }
            tree.resize(w);
        }
        int HB_ = 4;
        while ((1 << HB_) < 2 * Wb) ++HB_;
        const int nP = (int)beam.size();
        done += nP, lastP = nP;
        p0 -= 1e-9;
        const double cT = P.c * P.Ts[k];
        for (int v = 0; v < NS; ++v) node[v] = 0, avail[v] = v < N && (aa[v >> 6] >> (v & 63) & 1) ? 0 : 1e30f;
        for (int i = 0; i < P.m; ++i) {
            const int v = P.id[i];
            const double h = k < N ? -P.t * log(max(1e-37f, P.b[(size_t)k * P.ld + i])) : P.re[v];
            co[v] = P.c * P.O[v], node[v] = (float)(h - pe[v] + cT * P.pin[v] + co[v] * (p0 - P.pin[v]) + (k == 1 ? P.rs[v] : 0)), avail[v] += node[v];
        }
        act.clear(), lv[k] = tree.size();
        if (qOn) {
            mc.clear();
            for (int v = 0; v < N; ++v) {
                mb[v] = 0;
                if (un[v >> 6] >> (v & 63) & 1)
                    for (const QE &x : mq[v]) {
                        const int w = x.u >> 6, b = x.u & 63;
                        if (!(un[w] >> b & 1)) mb[v] += x.w;
                        else if (!(ia[w] >> b & 1)) mc.push_back(x);
                    }
                mo[v + 1] = (int)mc.size();
            }
        }
        // As in construct(): phase 0 expands a sample of the parents to set the cut on the children's scores.
        const int step = k < N ? max(1, nP / 64) : 1;
        double mg = 1.3, cut;
        const int TOP = 24;
    again:
        cut = 1e300, ks.clear();
        for (int ph = 0; ph < 2; ++ph) {
            for (int pi = 0; pi < nP; pi += ph ? 1 : step) {
                if (ph && pi % step == 0) continue;
                const St &s = beam[pi];
                int e = -1;  // EDF pick
                for (int a = 0; a < NW && e < 0; ++a)
                    if (s.av[a]) e = a * 64 + __builtin_ctzll(s.av[a]);
                if (e < 0) continue;
                const int L = s.last;
                const float *rL = L < N ? &P.rc[(size_t)L * NS] : zero.data();
                const ll AL = qOn ? aOf(s) : 0;
                const double base = s.g - cT * s.pu + (double)s.ph * (1 / 256.0), dlo = (double)(AL - svx) * (1 / 256.0);
                const double lim = cut - base - dlo, dp = s.pu - p0;
                auto add = [&](double q, int v) {
                    double sc = base + q + co[v] * dp;
                    if (q2on) sc += W2 * (q2g[v] + q2D(bx[pi], v));
                    ll dq = 0;
                    if (qOn) {
                        if (sc + (double)(AL - sv[v]) * (1 / 256.0) >= cut) return;  // the change is at least AL − sv[v]
                        dq = AL + cv[v] - mb[v] - plw(s, mc.data() + mo[v], mc.data() + mo[v + 1]), sc += (double)dq * (1 / 256.0);
                    }
                    if (sc < cut) ks.push_back({sc, s.h ^ zb[v] ^ zl[v], (uint32_t)pi << 9 | v, (int)dq});
                };
                add(rL[e] + node[e], e);
                if (te[e] <= k) continue;
                if (rk[L] != k) {  // the best candidates after L at this level
                    rk[L] = k, ra[L] = (int)act.size();
                    act.resize(ra[L] + NS + 1);
                    Cd *p = &act[ra[L]];
                    int m;
                    for (float &g = gap[L];; g *= 2) {  // those within g of the best, if enough
                        m = pick(rL, avail.data(), NS, g, p);
                        if (m > 3 * TOP) g *= 0.8f;
                        if (m >= TOP || g > 1e9) break;
                    }
                    auto lt = [](const Cd &a, const Cd &b) { return a.q != b.q ? a.q < b.q : a.v < b.v; };
                    if (m > TOP) nth_element(p, p + TOP, p + m, lt), m = TOP;
                    sort(p, p + m, lt);
                    p[m] = {1e30f, -1}, act.resize(ra[L] + m + 1);
                }
                // Feasible iff tr[v] ≤ T*, the first deadline b ≥ k with #{unplaced: tr ≤ b} = b − k + 1 (construct()). The scan is
                // lazy (13t): no agent before position sp is tight, so T* ≥ te[sp] (te rises with the EDF rank); it stops there once
                // te[sp] ≥ te[v]. sq = k + the unplaced agents before sp; ts = T* once known. Whole words, then bytes, are skipped
                // when their least deadline is past every position they could take.
                int ts = -1, sp = 0, sq = k;
                auto feas = [&](int v) {
                    const int tv = te[v];
                    while (ts < 0) {
                        if (sp >= N) { ts = N; break; }
                        if (te[sp] >= tv) return true;
                        const int y = sp >> 6;
                        if (!(sp & 63) && te[sp] >= sq + s.nu[y]) { sq += s.nu[y], sp += 64; continue; }
                        const unsigned z0 = (unsigned)(s.ue[y] >> (sp & 63)) & 255;
                        if (te[sp] >= sq + pc8[z0]) { sq += pc8[z0], sp += 8; continue; }
                        for (unsigned z = z0; z; z &= z - 1, ++sq) {
                            const int b = te[sp + __builtin_ctz(z)];
                            if (b == sq || b == N) { ts = b; break; }
                        }
                        sp += 8;
                    }
                    return tv <= ts;
                };
                const Cd *a = &act[ra[L]];
                for (int c = 0; c < PR_K && a->q < lim && a->v >= 0; ++a) {
                    const int v = a->v;
                    if (!(s.av[v >> 6] >> (v & 63) & 1)) continue;
                    ++c;
                    if (v == e) continue;
                    if (feas(v)) add(a->q, v);
                }
            }
            const size_t q = (size_t)(Wb * use * mg * ((nP - 1) / step + 1) / nP);
            if (!ph && step > 1 && q < ks.size()) {
                nth_element(ks.begin(), ks.begin() + q, ks.end(), [](const Key &a, const Key &b) { return a.sc < b.sc; });
                cut = nextafter(ks[q].sc, 1e300);
                ks.erase(remove_if(ks.begin(), ks.end(), [&](const Key &x) { return x.sc >= cut; }), ks.end());
            }
        }
        // Admit in (score, parent, agent) order.
        const int nk = (int)ks.size(), NB = nk / 2 + 1;
        double ka = 1e300, kz = -1e300;
        for (const Key &x : ks) ka = min(ka, x.sc), kz = max(kz, x.sc);
        const double kf = kz > ka ? (NB - 1) / (kz - ka) : 0;
        kb.resize(nk), k2.resize(nk), ok.assign(nk, 0), kc.assign(NB + 1, 0);
        for (int j = 0; j < nk; ++j) ++kc[(kb[j] = max(0, min(NB - 1, (int)((ks[j].sc - ka) * kf)))) + 1];  // max: no index from a NaN (17b)
        for (int j = 1; j <= NB; ++j) kc[j] += kc[j - 1];
        for (int j = 0; j < nk; ++j) k2[kc[kb[j]]++] = {ks[j].h, j};
        ++stamp;
        int i = 0, nn = 0;
        auto slot = [&](int j) { return (k2[j].first * 0x9E3779B97F4A7C15ULL) >> (64 - HB_); };
        for (; i < nk && nn < Wb; ++i) {
            if (i + 16 < nk) __builtin_prefetch(&hk[slot(i + 16)]);
            const uint64_t key = (k2[i].first & ~4095ULL) | stamp;
            size_t hi = slot(i);
            while ((hk[hi] & 4095) == (unsigned)stamp && hk[hi] != key) hi = (hi + 1) & ((1 << HB_) - 1);
            if (hk[hi] == key) continue;  // duplicate (placed set, last)
            hk[hi] = key, ok[k2[i].second] = 1, ++nn;
        }
        if (nn < Wb && cut < 1e300) {  // the cut was too low: redo the level
            ++redos, mg *= 2;
            goto again;
        }
        // The new beam, in the order of its parents.
        nb.clear(), fill(un, un + 8, 0), fill(aa, aa + 8, 0), fill(ia, ia + 8, ~0ULL), fill(lc.begin(), lc.end(), 0), p0 = 1e300;
        for (int j = 0; j < nk; ++j) {
            if (!ok[j]) continue;
            const St &p = beam[ks[j].t >> 9];
            const int v = ks[j].t & 511;
            nb.push_back(p);
            St &t = nb.back();
            t.ue[v >> 6] &= ~(1ULL << (v & 63)), t.av[v >> 6] &= ~(1ULL << (v & 63)), --t.nu[v >> 6];
            auto ready = [&](int s) {  // all predecessors placed: s becomes available
                for (int j = po[s]; j < po[s + 1]; ++j)
                    if (pm[j].second & t.ue[pm[j].first]) return;
                t.av[s >> 6] |= 1ULL << (s & 63);
            };
            for (int j = qo[v]; j < qo[v + 1]; ++j)
                if (le[sq[j]] <= k) ready(sq[j]);
            for (int s : rel[k + 1]) ready(s);
            t.ph += ks[j].dq, t.pu -= P.pin[v], t.h ^= zb[v], t.last = v;
            t.g += (p.last < N ? P.rc[(size_t)p.last * NS + v] : P.rs[v]) + P.c * P.O[v] * t.pu - pe[v] + (k == N ? P.re[v] : 0);
            if (q2on) {
                const int pj = (int)(ks[j].t >> 9), r = q2R[v], w = r >> 6;
                const double dsc = q2D(bx[pj], v), d = W2 * (q2g[v] + dsc);
                t.g += d, nbx.push_back(bx[pj]);
                X24 &X = nbx.back();
                X.sb[w] &= ~(1ULL << (r & 63));
                for (int a = 0; a < 8; ++a) X.lo[a] -= a > w ? q2O[r] : 0, X.hi[a] -= a < w ? q2P[r] : 0;
#ifdef LOCAL
#ifdef PR_CHK
                ncq.push_back({cq[pj][0] + dsc, cq[pj][1] + d});
#endif
#endif
            }
            tree.push_back((ks[j].t >> 9) << 9 | eo[v]);
            for (int a = 0; a < NW; ++a) un[a] |= t.ue[a], aa[a] |= t.av[a], ia[a] &= t.ue[a];
            ++lc[v], p0 = min(p0, t.pu);
        }
        if (nb.empty()) return {};
        use = max((double)i / (double)nb.size(), use * 0.95);
        swap(beam, nb), swap(bx, nbx), nbx.clear();
#ifdef LOCAL
#ifdef PR_CHK
        if (q2on) swap(cq, ncq), ncq.clear(), q2Chk(beam);
        for (int y = 0; y < 50 && qOn; ++y) {
            const St &s = beam[chkR() % beam.size()];
            ++nChk, nBad += phiOf(s) != s.ph;
        }
        if (k == N) cerr << "PR_CHK states " << nChk << " mismatches " << nBad << "\n";
#endif
#endif
        if (k % rp || k >= N - 2) continue;
        // New prices for the agents still unplaced, from (a sample of) the beam.
        const int z = (int)beam.size(), st = (z + 2047) / 2048;
        const vector<double> old = pe;
        if (np == 1) P.step(d, PR_ETA, PR_MU);
        uint64_t cn[12][8] = {};  // bit-sliced counters: states with v unplaced
        int ns = 0;
        for (int j = 0; j < z; j += st, ++ns) {
            uint64_t y[8];
            copy(beam[j].ue, beam[j].ue + 8, y);
            for (int l = 0, go = 1; l < 12 && go; ++l) {
                uint64_t o = 0;
                for (int a = 0; a < 8; ++a) {
                    const uint64_t c = cn[l][a] & y[a];
                    cn[l][a] ^= y[a], y[a] = c, o |= c;
                }
                go = o != 0;
            }
        }
        for (int v = 0; v < N; ++v) {
            int c = 0;
            for (int l = 0; l < 12; ++l) c |= (int)(cn[l][v >> 6] >> (v & 63) & 1) << l;
            P.q[v] = lc[v] / (double)z, P.x[v] = un[v >> 6] >> (v & 63) & 1 ? max((double)c, 0.5) / ns : 0;
        }
        reference(k);
        P.open(k);
        // A mu step every PR_PR-th repricing: two passes, between them; one pass (PR_P1), after it and after effP.
        const bool stp = pmOn && PR_PM > 1 && (np > 1 || PR_P1) && nRep++ % PR_PR == 0;
        if (pmOn) drop();
#ifdef LOCAL
        chkA(), ++(np > 1 ? nR2 : nR1);
#endif
        P.keepP = stp;
        if (!P.pass(rp)) return {};
        if (np > 1) {
            P.step(d, PR_ETA, PR_MU);
            if (stp) muStep();
            if (!P.pass(rp, false)) return {};
        }
        effP(k);
#ifdef LOCAL
        chkE(k);  // before a one-pass mu step: pe stays on the old mu (as the pass's b) until the next repricing (17b)
#endif
        if (stp && np == 1) muStep();
#ifdef LOCAL
        if (stp) chkA();
#endif
        for (int v = 0; v < N; ++v) dv[v] = pe[v] - old[v];
        if (q2on) {
            q2G(q2n);
            for (int v = 0; v < N; ++v) dv[v] -= W2 * (q2n[v] - q2g[v]);
#ifdef LOCAL
#ifdef PR_CHK
            for (int j = 0; j < z; ++j) {
                double a = 0;
                for (int v = 0; v < N; ++v)
                    if (beam[j].ue[v >> 6] >> (v & 63) & 1) a += q2n[v] - q2g[v];
                cq[j][1] -= W2 * a;
            }
#endif
#endif
            swap(q2g, q2n);
#ifdef LOCAL
#ifdef PR_CHK
            q2Chk(beam);
#endif
#endif
        }
        float tab[64][256];  // Σ of the changes of pi by byte of ue
        for (int a = 0; a < NW * 8; ++a) {
            tab[a][0] = 0;
            for (int y = 1; y < 256; ++y) {
                const int v = a * 8 + __builtin_ctz(y);
                tab[a][y] = tab[a][y & (y - 1)] + (v < N ? dv[v] : 0);
            }
        }
        // Σ over a state = Σ over its ancestor PR_G levels up (shared, so computed once) − Σ over the path between.
        const int G = min(k, PR_G);
        for (int j = 0; j < z; ++j) {
            St &s = beam[j];
            double p = 0;
            uint32_t a = j;
            for (int l = 0; l < G; ++l) {
                const uint32_t y = tree[lv[k - l] + a];
                p += dv[er[y & 511]], a = y >> 9;
            }
            if (sm[a] != k) {
                double u = p;
                for (int w = 0; w < NW; ++w) {
                    const uint64_t y = s.ue[w];
                    const auto *T = tab + w * 8;
                    u += ((T[0][y & 255] + T[1][y >> 8 & 255]) + (T[2][y >> 16 & 255] + T[3][y >> 24 & 255])) +
                        ((T[4][y >> 32 & 255] + T[5][y >> 40 & 255]) + (T[6][y >> 48 & 255] + T[7][y >> 56]));
                }
                sm[a] = k, sum[a] = u;
            }
            s.g += sum[a] - p;
        }
    }
    ld bestP = -1;
    vector<int> perm(N), best;
    for (int i = 0; i < (int)beam.size(); ++i) {
        for (int j = N, q = i; j >= 1; --j) {
            const uint32_t t = tree[lv[j] + q];
            perm[j - 1] = t & 511, q = t >> 9;
        }
        const Eval e = fullEval(perm);
        if (e.valid && e.points > bestP) bestP = e.points, best = perm;
#ifdef LOCAL
        double g = asg.A[(size_t)N * n + perm[0]] + asg.A[(size_t)perm[N - 1] * n + N];
        for (int j = 0; j + 1 < N; ++j) g += asg.A[(size_t)perm[j] * n + perm[j + 1]];
        ll cc = 0, ctx = 0;
        for (int a : perm) cc += ctx * pin[a], ctx += O[a];
        g += P.c * (double)cc;
        if (fabs(g - beam[i].g) > 1e-6 * (1 + fabs(g)) + 1) cerr << "PRICED STATE MISMATCH " << g << " vs " << beam[i].g << "\n";
#endif
    }
#ifdef LOCAL
    cerr << "S13 arcs " << arcs.size() << " sumR " << sumR << " on " << pmOn << " its " << its << " mu steps pre " << nPre << " beam " << nMu - nPre << " repricings 2-pass " << nR2 << " 1-pass " << nR1
         << " mu time " << muT << "\n";
#ifdef PR_CHK
    cerr << "PR_CHK13 A " << ckA << " effP " << ckE << " add " << P.ckN << " mismatches " << ckAB + ckEB + P.ckB << "\n";
    if (q2on) cerr << "PR_CHK24 states " << q2N << " scmax " << q2Se << " qmax " << q2Qe << " of " << q2Qr << " mismatches " << q2X + (q2Qe > 1e-9 * (1 + q2Qr)) << "\n";
#endif
    cerr << fixed << setprecision(6) << "priced: W " << W0 << " min " << wmin << " mean " << (int)(done / N) << " best pts " << bestP << " states " << beam.size() << " redo " << redos << " T " << P.t / 1000
        << " err " << err / N << " rp " << rp << " pricing " << sec0 << " + " << P.all - sec0 << " beam=" << elapsed() - t00 << " t=" << elapsed() << "\n";
#endif
    return best;
}
#endif
#endif

struct Anneal {  // settings of one SA run
    double stop = TLIM;  // end of the run, polish included
    double tm = 1;       // temperature factor
    bool restarts = true;
    ll iters = 0;        // under FIXED_ITERS
};

// SA from a valid start; returns the best-f order (the caller checks it with fullEval).
vector<int> anneal(const vector<int> &start, const Anneal &as) {
    if (N < 2 || elapsed() >= as.stop) return start;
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
#if HB
    SRt.resize((size_t)N * N);
    for (int a = 0; a < N; ++a)
        for (int b = 0; b < N; ++b) SRt[(size_t)b * N + a] = SRm[(size_t)a * N + b];
    vector<double> hdf(2 * HB_W + 2);
    vector<int> hix(2 * HB_W + 2);
    double hbAcc = 0;  // fractional counted iterations of sweeps
    HBF F(QsumM + cur.Gm);
    long long nextChk = 0;
#ifdef LOCAL
    long long hbChk = 0, hbSw[2] = {0, 0}, hbStay[2] = {0, 0}, hbCand = 0, hbOpt = 0, hbLen = 0;
    if (const char *ev = getenv("HB_CHECK")) hbChk = atoll(ev);
    vector<double> cdf(2 * HB_W + 2);
    vector<int> cix(2 * HB_W + 2);
#endif
#endif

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
    T0 *= as.tm;
    const double T_END = T0 * TENDR;
    checkSA(cur, "calibration");

    double curF = fOf(cur.Gm, cur.Em, cur.cost);
    double bestF = curF;
    [[maybe_unused]] const double startF = curF;
    vector<int> best = cur.perm;

    const double tStart = elapsed();
#if POLISH
    const double saStop = as.stop - POLISH_RES;  // reserve for the end-game polish (M10b, M11e)
#else
    const double saStop = as.stop;
#endif
    [[maybe_unused]] const double span = max(1e-9, saStop - tStart);
    double T = T0, Tend = T_END;
#if CONS_SW
    bool sw = false;
    double consF = -1e18;
    if (!consOrd.empty()) {
        SAState c;
        c.initSA(consOrd);
        consF = fOf(c.Gm, c.Em, c.cost);
    }
#else
    const bool sw = false;
#endif
    long long iters = 0, accepted = 0, improvedBest = 0, budgetRej = 0, validRej = 0;
#ifdef LOCAL
    long long swapAccepted = 0, swapValidRej = 0;
#endif
    const long long RESYNC = 1 << 20;  // accepted moves between full recomputations
    long long nextResync = RESYNC;
    double frac = 0, runStart = 0, runBestF = curF, lastImp = 0, Trun0 = T0;
    [[maybe_unused]] int restarts = 0;
    auto accept = [&]() {  // bookkeeping after an applied move
        ++accepted;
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
    };
    while (true) {
#if HB
        if (iters >= nextChk) {
            nextChk = iters + 256;
#else
        if ((iters & 255) == 0) {
#endif
#ifdef FIXED_ITERS  // deterministic mode (M7)
            if (iters >= as.iters) break;
            frac = (double)iters / (double)as.iters;
#else
            double now = elapsed();
            if (now >= saStop) break;
            frac = (now - tStart) / span;
#endif
#if CONS_SW
            if (!sw && frac >= CONS_SWF && consF > bestF) {  // switch to the construction, low T, no restarts
                cur.initSA(consOrd), sw = true;
                checkSA(cur, "switch");
                curF = bestF = runBestF = consF, best = cur.perm, ++improvedBest;
                runStart = lastImp = frac, Trun0 = T0 * CONS_TM, Tend = T_END * CONS_TM;
            }
#endif
            if (!sw && as.restarts && RS_STAG > 0 && frac - lastImp > RS_STAG && 1 - frac > RS_MINLEFT) {  // M9c restart
                if (RS_MODE == 0) cur.initSA(start);
                else cur.initSA(best), randomWalk(cur, R, RS_KICK);
                checkSA(cur, "restart");
                curF = fOf(cur.Gm, cur.Em, cur.cost);
                if (curF > bestF) bestF = curF, best = cur.perm, ++improvedBest;
                runBestF = curF, runStart = lastImp = frac, Trun0 = T0 * RS_T;
                ++restarts;
            }
            T = Trun0 * pow(Tend / Trun0, (frac - runStart) / (1 - runStart));
        }
        ++iters;
        Move m;
        sampleAny(R, m, cur);
#if HB
        if (m.hb) {  // heat-bath over stay + every displacement of X (12e(b))
            if (F.qg != QsumM + cur.Gm) F = HBF(QsumM + cur.Gm);
            int c = 0, n = 0;
#ifdef LOCAL
            if (hbChk > 0 && (hbSw[0] + hbSw[1]) % hbChk == 0) {
                int cc = 0;
                if (m.hb & 1) sweepR<true>(cur, m.xi, m.xe, F, cdf.data(), cix.data(), cc);
                if (m.hb & 2) sweepL<true>(cur, m.xi - 1, m.xe, F, cdf.data(), cix.data(), cc);
            }
#endif
            if (m.hb & 1) n += sweepR<false>(cur, m.xi, m.xe, F, hdf.data(), hix.data(), c);
            if (m.hb & 2) n += sweepL<false>(cur, m.xi - 1, m.xe, F, hdf.data(), hix.data(), c);
            hbAcc += HB_C0 + n * HB_C1 - 1;
            const long long add = (long long)hbAcc;
            iters += add, hbAcc -= (double)add;
            double mx = 0;
            for (int t = 0; t < c; ++t) mx = max(mx, hdf[t]);
#ifndef EXACTMATH
            const double iS = ExpTable::SCALE / T;  // weight exp(−min(z, 30)), z = (mx − Δf)/T
            auto wt = [&](double z) {
                const double v = min(z * iS, (double)ExpTable::SZ);
                const int q = (int)v;
                return EXPT.t[q] + (v - q) * (EXPT.t[q + 1] - EXPT.t[q]);
            };
#else
            auto wt = [&](double z) { return exp(-min(z / T, 30.0)); };
#endif
            double tot = wt(mx);
            for (int t = 0; t < c; ++t) tot += hdf[t] = wt(mx - hdf[t]);
            double u = (double)m.ru * 0x1p-32 * tot;
            int pick = 0;
            for (; pick < c; ++pick)  // stay takes [tot − w_stay, tot)
                if ((u -= hdf[pick]) < 0) break;
#ifdef LOCAL
            ++hbSw[frac >= 0.5], hbCand += n, hbOpt += c, hbLen += m.xe - m.xi + 1;
#endif
            if (pick == c) {  // stay
#ifdef LOCAL
                ++hbStay[frac >= 0.5];
#endif
                continue;
            }
            const int v = hix[pick];
            const int i = v > m.xe ? m.xi : v, j = v > m.xe ? m.xe : m.xi - 1, k = v > m.xe ? v : m.xe;
            const ll dC = cur.delta(i, j, k);
            ll dG, dE;
            cur.deltaGE(i, j, k, dG, dE);
#ifdef LOCAL
            if (cur.cost + dC > B || !cur.valid(i, j, k)) {
                ++hbMis;
                continue;
            }
#endif
            cur.apply(i, j, k, dC);
            cur.Gm += dG, cur.Em += dE;
            accept();
            continue;
        }
#endif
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
#ifdef LOCAL
        if (m.isSwap) ++swapAccepted;
#endif
        accept();
    }
#ifdef LOCAL
    const double tLoop = elapsed();
#endif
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
        best = polishOrder(best, as.stop);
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
            << " it/s)  checkFailures " << saCheckFailures << "  restarts " << restarts << "  loop " << tLoop - tStart << "\n";
#if HB
        cerr << "HB: sweeps " << hbSw[0] << " + " << hbSw[1] << " stay " << hbStay[0] << " + " << hbStay[1]
            << " cand " << hbCand << " opts " << hbOpt << " xlen " << hbLen << " mismatches " << hbMis << "\n";
#endif
    }
#endif
    return best;
}

int main(int argc, char **argv) {
    readInput();

    // `main ORDER_FILE < instance`: fullEval of the order, to stderr (the judge passes no args).
    if (argc >= 2) {
        ifstream f(argv[1]);
        vector<int> perm;
        ll x;
        while (f >> x) perm.push_back((int)x - 1);
        printEval(fullEval(perm), cerr);
        return 0;
    }

    vector<int> init = buildInitial(), out = init;
    Eval eInit = fullEval(init), eOut = eInit;
    // Hard rule (IM-7): only valid checked orders replace the initial one.
    auto take = [&](const vector<int> &p, [[maybe_unused]] const char *name) {
        Eval e = fullEval(p);
        const bool better = e.valid && (!eOut.valid || e.points > eOut.points);
        if (better) out = p, eOut = e;
#ifdef LOCAL
        cerr << name << (better ? " (new best): " : ": ") << (double)e.points << (e.valid ? "" : " INVALID") << "  t=" << elapsed() << "\n";
#endif
        return e;
    };
    Anneal full;
#ifdef FIXED_ITERS
    full.iters = FIXED_ITERS;
#endif
#if CONS  // M11e (U-16): construct first on constrained instances
    auto polished = [&](const vector<int> &p, double stop) {
#if POLISH
        if (p.empty()) return p;
        if (!candK) buildCandidates((double)(QsumM + fullEval(p).Gm) * 1e-3);
#ifdef FIXED_ITERS
        return polishOrder(p, elapsed() + TIME_LIMIT);
#else
        return polishOrder(p, stop);
#endif
#else
        return p;
#endif
    };
    bool con = M > 0;
    for (int v = 0; v < N; ++v) con |= lo[v] != 1 || hi[v] != N;
    if (N >= 3 && con && tightOk && elapsed() < TIME_LIMIT / 2) {
        setSmithKeys(0);
        Beam bs;
        auto build = [&](double w, double t) {  // a beam; keeps the better construction
            bs.w = w, bs.tEnd = t;
            vector<int> p = construct(bs);
            const Eval e = fullEval(p);
            if (e.valid && (consOrd.empty() || e.points > fullEval(consOrd).points)) consOrd = p;
        };
        build(TTW ? TTW_W : CONS_W, elapsed() + (TTW ? 0.25 : CONS_T));
        if (TTW && consOrd.empty()) build(CONS_W, elapsed() + CONS_T);  // the narrow beam died
#ifdef LOCAL
#ifdef PR_ONLY  // screening: the priced beam alone
        {
            const Eval e = fullEval(consOrd.empty() ? init : consOrd), e2 = fullEval(priced((double)e.Gm / 1000.0, PR_W, 1e9));
            printf("%.6f %.3f\n", e2.valid ? (double)e2.points : 0.0, elapsed());
            return 0;
        }
#endif
#endif
        if (TTW && eInit.valid && !consOrd.empty()) {
            const Eval eC = take(polished(consOrd, elapsed() + POLISH_RES), "narrow beam");
            Anneal sh;
#ifdef FIXED_ITERS
            sh.iters = (ll)(FIXED_ITERS * TTW_T / 4.0) / 256 * 256, full.iters -= sh.iters;
#endif
            sh.stop = elapsed() + TTW_T, sh.restarts = false;
            vector<int> keep;
            swap(keep, consOrd);  // no switch to the construction in the short SA
            const Eval eS = take(anneal(init, sh), "short SA");
            swap(keep, consOrd);
            const double lead = (double)(logl(eC.points) - logl(eS.points));
#ifdef LOCAL
            cerr << "lead " << lead << " cost/B " << (double)eS.cost / (double)B << "\n";
#endif
            if (lead > ((double)eS.cost > TTW_B * (double)B ? TTW_HB : TTW_HI)) {
                bs.wmax = max(bs.wmax, 65536.0);
                bool ok = false;
#if PRICE
                if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma")) {
                    const Assign a = asg;
                    const double g = asgF;
                    vector<int> p = priced((double)eOut.Gm / 1000.0, PR_W, TIME_LIMIT - TTW_L);
                    const Eval e = fullEval(p);
                    if (e.valid && e.points > fullEval(consOrd).points) consOrd = p, ok = true;
                    asg = a, asgF = g;  // for construct()
                }
#endif
                if (!ok) build(TTW_WMAX, TIME_LIMIT - TTW_L);
                full.tm = TTW_TM, full.restarts = false, init = fullEval(consOrd).points > eOut.points ? consOrd : out;
#ifdef FIXED_ITERS
                full.iters = (ll)(FIXED_ITERS * TTW_L / 4.0) / 256 * 256;
#endif
            }
        }
        if (!consOrd.empty()) full.stop -= POLISH_RES;
    }
#endif
    if (fullEval(init).valid) take(anneal(init, full), "SA");
#if CONS
    if (!consOrd.empty()) take(polished(consOrd, TIME_LIMIT), "construction");
#endif
    printOrder(out);
}
