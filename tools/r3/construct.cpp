// M11e research prototype (IM-47): AP-guided beam construction around pins.
// Build: g++ -O2 -std=c++17 tools/r3/construct.cpp -o bin/construct.exe
// Usage: bin/construct.exe [--beam W] [--k K] [--kappa X] [--eval ORDERFILE] < X.in > X.ord
//   construction mode: writes N 1-based ids on one line; stats to stderr.
//   --eval FILE: evaluates the given order (validity, points, sum w, regret vs AP bound).
// A machine-readable summary line "RESULT key=value ..." goes to stderr.
#include <bits/stdc++.h>
using namespace std;
using ll = long long;
using ld = long double;

// ---------------------------------------------------------------- input (as main.cpp)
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

int N;
ll L0, B;
vector<ll> Qm, O, pin, pout;
vector<int> Sm, Rm;  // thousandths, row-major
ll QsumM;
int M;
vector<int> eu, ev;
vector<vector<int>> preds, succs;
vector<int> lo, hi;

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
    Sm.assign((size_t)N * N, 0), Rm.assign((size_t)N * N, 0);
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

// ---------------------------------------------------------------- fullEval (as main.cpp)
struct Eval {
    bool valid = false;
    const char *reason = "";
    ll cost = 0, Gm = 0, Em = 0;
    ld points = 0;
};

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
        if (k + 1 < N) Gm += Sm[(size_t)a * N + perm[k + 1]], Em += Rm[(size_t)a * N + perm[k + 1]];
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

// ---------------------------------------------------------------- tightening (as main.cpp)
vector<int> tl, tr, topo;
vector<bitset<500>> anc, desc_;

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
    anc.assign(N, {}), desc_.assign(N, {});
    if ((int)topo.size() != N) return false;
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

// ---------------------------------------------------------------- EDF (as main.cpp)
vector<double> skey;
inline bool edfBefore(int a, int b) {
    if (tr[a] != tr[b]) return tr[a] < tr[b];
    if (skey[a] != skey[b]) return skey[a] < skey[b];
    return a < b;
}
bool edfComplete(int k0, const vector<char> &placed, const vector<int> &rem, vector<int> *out) {
    static vector<int> cnt;
    cnt = rem;
    auto rcmp = [](int a, int b) { return edfBefore(b, a); };
    priority_queue<int, vector<int>, decltype(rcmp)> ready(rcmp);
    priority_queue<pair<int, int>, vector<pair<int, int>>, greater<>> waiting;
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

// ---------------------------------------------------------------- AP
int NN;                 // N + 1 (dummy = N)
vector<double> W;       // arc weight w(u,v), NN x NN; forbidden arcs marked by allowedM = 0
vector<char> allowedM;
vector<double> RC;      // reduced cost, NN x NN
vector<int> apSucc;
double lambdaR, apValue, QG;
const double BIG = 1e9;

double hungarian(vector<int> &succOut, vector<double> &rcOut) {
    int n = NN;
    vector<double> a((size_t)(n + 1) * (n + 1));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            a[(size_t)(i + 1) * (n + 1) + j + 1] = allowedM[(size_t)i * n + j] ? -W[(size_t)i * n + j] : BIG;
    const double INF = 1e18;
    vector<double> u(n + 1, 0), v(n + 1, 0);
    vector<int> p(n + 1, 0), way(n + 1, 0);
    vector<double> minv(n + 1);
    vector<char> used(n + 1);
    for (int i = 1; i <= n; ++i) {
        p[0] = i;
        int j0 = 0;
        fill(minv.begin(), minv.end(), INF);
        fill(used.begin(), used.end(), 0);
        do {
            used[j0] = 1;
            int i0 = p[j0], j1 = 0;
            double delta = INF;
            const double *row = &a[(size_t)i0 * (n + 1)];
            for (int j = 1; j <= n; ++j)
                if (!used[j]) {
                    double cur = row[j] - u[i0] - v[j];
                    if (cur < minv[j]) minv[j] = cur, way[j] = j0;
                    if (minv[j] < delta) delta = minv[j], j1 = j;
                }
            for (int j = 0; j <= n; ++j)
                if (used[j]) u[p[j]] += delta, v[j] -= delta;
                else minv[j] -= delta;
            j0 = j1;
        } while (p[j0] != 0);
        do {
            int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0);
    }
    succOut.assign(n, -1);
    for (int j = 1; j <= n; ++j) succOut[p[j] - 1] = j - 1;
    rcOut.assign((size_t)n * n, 0);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) rcOut[(size_t)i * n + j] = a[(size_t)(i + 1) * (n + 1) + j + 1] - u[i + 1] - v[j + 1];
    double val = 0;
    for (int i = 0; i < n; ++i) val += W[(size_t)i * n + succOut[i]];
    return val;  // max sum w
}

void buildWeights(double lam) {
    for (int x = 0; x < NN; ++x)
        for (int y = 0; y < NN; ++y) {
            size_t id = (size_t)x * NN + y;
            if (x < N && y < N) W[id] = Sm[(size_t)x * N + y] - lam * Rm[(size_t)x * N + y];
            else W[id] = 0;
        }
}

void buildAllowed() {
    allowedM.assign((size_t)NN * NN, 0);
    for (int u = 0; u < N; ++u)
        for (int v = 0; v < N; ++v) {
            if (u == v || anc[u][v]) continue;
            if (desc_[u][v] && (anc[v] & desc_[u]).any()) continue;
            if (max(tl[u], tl[v] - 1) > min(tr[u], tr[v] - 1)) continue;
            allowedM[(size_t)u * NN + v] = 1;
        }
    for (int v = 0; v < N; ++v) {
        allowedM[(size_t)N * NN + v] = tl[v] == 1;
        allowedM[(size_t)v * NN + N] = tr[v] == N;
    }
}

int apCycles, apForbidden;

void solveAP() {
    NN = N + 1;
    W.assign((size_t)NN * NN, 0);
    buildAllowed();
    // lambda0: G0 = sum of row max of S (real units) minus the largest row max (N-1 arcs)
    double G = 0, mx = 0;
    for (int u = 0; u < N; ++u) {
        int r = 0;
        for (int v = 0; v < N; ++v) r = max(r, Sm[(size_t)u * N + v]);
        G += r / 1000.0, mx = max(mx, r / 1000.0);
    }
    G -= mx;
    double Q = QsumM / 1000.0;
    for (int it = 0; it < 2; ++it) {
        lambdaR = 0.002 * (Q + G);
        buildWeights(lambdaR);
        apValue = hungarian(apSucc, RC);
        double G2 = 0;
        for (int x = 0; x < N; ++x)
            if (apSucc[x] < N) G2 += Sm[(size_t)x * N + apSucc[x]] / 1000.0;
        fprintf(stderr, "AP iter %d: lambda %.4f (G est %.1f) -> AP value %.1f, AP G %.1f\n", it, lambdaR, G, apValue / 1000.0, G2);
        G = G2;
    }
    QG = Q + G;  // used for f-unit conversion
    // stats + debug check
    apForbidden = 0;
    vector<char> seen(NN, 0);
    apCycles = 0;
    for (int s = 0; s < NN; ++s) {
        if (seen[s]) continue;
        ++apCycles;
        for (int x = s; !seen[x]; x = apSucc[x]) seen[x] = 1;
    }
    double minRc = 1e18, maxAssigned = 0;
    for (int x = 0; x < NN; ++x) {
        if (!allowedM[(size_t)x * NN + apSucc[x]]) ++apForbidden;
        maxAssigned = max(maxAssigned, fabs(RC[(size_t)x * NN + apSucc[x]]));
        for (int y = 0; y < NN; ++y)
            if (allowedM[(size_t)x * NN + y]) minRc = min(minRc, RC[(size_t)x * NN + y]);
    }
    fprintf(stderr, "AP: cycles %d, forbidden arcs used %d, min rc on allowed %.3g, max |rc| on assigned %.3g%s\n",
        apCycles, apForbidden, minRc, maxAssigned, (minRc < -1e-3 || maxAssigned > 1e-3) ? "  RC CHECK FAILED" : "");
}

inline double rc(int x, int y) { return RC[(size_t)x * NN + y]; }

// ---------------------------------------------------------------- beam
vector<int> smithOrd, smithRank;
ll constC;

struct St {
    vector<int> perm;
    vector<char> placed;
    vector<int> rem;
    int last;
    double regret;
    ll costPre, sumO, pinUn, smith;
    double score;
    uint64_t h;
};
struct Child {
    double score;
    int par, v;
    double regret;
    ll costPre, smith;
    uint64_t key;
    bool edf;
};

int beamDied = 0;
double finalBestPts = 0;

vector<int> beamSearch(int Wb, int K, double kappa) {
    mt19937_64 zr(12345);
    vector<uint64_t> zob(N), zlast(N);
    for (int i = 0; i < N; ++i) zob[i] = zr(), zlast[i] = zr();
    St s0;
    s0.placed.assign(N, 0);
    s0.rem.resize(N);
    for (int v = 0; v < N; ++v) s0.rem[v] = (int)preds[v].size();
    s0.last = N, s0.regret = 0, s0.costPre = 0, s0.sumO = 0, s0.pinUn = 0, s0.h = 0, s0.score = 0;
    for (int v = 0; v < N; ++v) s0.pinUn += pin[v];
    {
        ll sm = 0, so = 0;
        for (int v : smithOrd) sm += so * pin[v], so += O[v];
        s0.smith = sm;
    }
    if (!edfComplete(1, s0.placed, s0.rem, nullptr)) {
        fprintf(stderr, "initial state infeasible for EDF\n");
        beamDied = 2;
        return {};
    }
    vector<St> beam{s0}, nb;
    vector<Child> ch;
    vector<ll> preO(N), sufP(N);
    vector<int> avail, cand;
    const double fG = 1.0 / (1000.0 * QG);
    for (int k = 1; k <= N; ++k) {
        ch.clear();
        for (int pi = 0; pi < (int)beam.size(); ++pi) {
            St &s = beam[pi];
            avail.clear();
            int forced = -1, nforced = 0;
            bool dead = false;
            for (int v = 0; v < N; ++v)
                if (!s.placed[v] && s.rem[v] == 0 && tl[v] <= k) {
                    if (tr[v] < k) dead = true;
                    if (tr[v] == k) forced = v, ++nforced;
                    avail.push_back(v);
                }
            if (dead || nforced >= 2 || avail.empty()) continue;
            int e = avail[0];
            for (int v : avail)
                if (edfBefore(v, e)) e = v;
            cand.clear();
            if (forced >= 0) cand.push_back(forced);
            else {
                sort(avail.begin(), avail.end(), [&](int a, int b) {
                    double ra = rc(s.last, a), rb = rc(s.last, b);
                    return ra != rb ? ra < rb : a < b;
                });
                for (int i = 0; i < (int)avail.size() && i < K; ++i) cand.push_back(avail[i]);
                if (find(cand.begin(), cand.end(), e) == cand.end()) cand.push_back(e);
            }
            // Smith prefix/suffix sums over unplaced agents
            {
                ll acc = 0;
                for (int v : smithOrd)
                    if (!s.placed[v]) preO[v] = acc, acc += O[v];
                acc = 0;
                for (int h = N - 1; h >= 0; --h) {
                    int v = smithOrd[h];
                    if (!s.placed[v]) sufP[v] = acc, acc += pin[v];
                }
            }
            for (int v : cand) {
                Child c;
                c.par = pi, c.v = v;
                c.regret = s.regret + rc(s.last, v) + (k == N ? rc(v, N) : 0.0);
                c.costPre = s.costPre + s.sumO * pin[v];
                c.smith = s.smith - pin[v] * preO[v] - O[v] * sufP[v];
                ll lb = c.costPre + (s.sumO + O[v]) * (s.pinUn - pin[v]) + c.smith;
                if (constC + lb > B) continue;  // budget pruning
                c.score = c.regret * fG + kappa * (double)(constC + lb) / (double)B;
                c.key = (s.h ^ zob[v]) ^ zlast[v];
                c.edf = v == e;
                ch.push_back(c);
            }
        }
        sort(ch.begin(), ch.end(), [](const Child &a, const Child &b) {
            if (a.score != b.score) return a.score < b.score;
            if (a.par != b.par) return a.par < b.par;
            return a.v < b.v;
        });
        nb.clear();
        unordered_set<uint64_t> seen;
        for (const Child &c : ch) {
            if ((int)nb.size() >= Wb) break;
            if (seen.count(c.key)) continue;
            St &p = beam[c.par];
            if (!c.edf) {
                p.placed[c.v] = 1;
                for (int x : succs[c.v]) --p.rem[x];
                bool ok = edfComplete(k + 1, p.placed, p.rem, nullptr);
                p.placed[c.v] = 0;
                for (int x : succs[c.v]) ++p.rem[x];
                if (!ok) continue;
            }
            seen.insert(c.key);
            St t = p;
            t.perm.push_back(c.v);
            t.placed[c.v] = 1;
            for (int x : succs[c.v]) --t.rem[x];
            t.last = c.v;
            t.regret = c.regret;
            t.costPre = c.costPre;
            t.smith = c.smith;
            t.sumO = p.sumO + O[c.v];
            t.pinUn = p.pinUn - pin[c.v];
            t.h = p.h ^ zob[c.v];
            t.score = c.score;
            nb.push_back(move(t));
        }
        if (nb.empty()) {
            fprintf(stderr, "beam died at position %d\n", k);
            beamDied = 1;
            return {};
        }
        swap(beam, nb);
    }
    int bi = 0;
    for (int i = 1; i < (int)beam.size(); ++i)
        if (beam[i].score < beam[bi].score) bi = i;
    finalBestPts = 0;
    for (auto &s : beam) {
        Eval e = fullEval(s.perm);
        if (e.valid) finalBestPts = max(finalBestPts, (double)e.points);
    }
    fprintf(stderr, "beam: final states %d, chosen regret %.1f (S-units), score %.6f\n", (int)beam.size(),
        beam[bi].regret / 1000.0, beam[bi].score);
    return beam[bi].perm;
}

// sum w over path incl. dummy arcs, regret, number of rc==0 arcs
void pathStats(const vector<int> &perm, double &sw, double &reg, int &zeroArcs) {
    sw = 0, reg = 0, zeroArcs = 0;
    int last = N;
    for (int k = 0; k <= N; ++k) {
        int v = k < N ? perm[k] : N;
        sw += W[(size_t)last * NN + v];
        double r = rc(last, v);
        if (!allowedM[(size_t)last * NN + v]) r = NAN;
        reg += r;
        if (fabs(r) < 1e-4) ++zeroArcs;
        last = v;
    }
}

int main(int argc, char **argv) {
    int Wb = 8, K = 8;
    double kappa = 0;
    string evalFile;
    for (int i = 1; i < argc; ++i) {
        string a = argv[i];
        if (a == "--beam" && i + 1 < argc) Wb = atoi(argv[++i]);
        else if (a == "--k" && i + 1 < argc) K = atoi(argv[++i]);
        else if (a == "--kappa" && i + 1 < argc) kappa = atof(argv[++i]);
        else if (a == "--eval" && i + 1 < argc) evalFile = argv[++i];
        else {
            fprintf(stderr, "unknown arg %s\n", a.c_str());
            return 1;
        }
    }
    auto T0 = chrono::steady_clock::now();
    auto el = [&]() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); };
    readInput();
    if (!tightenIntervals()) fprintf(stderr, "tightening found an empty interval\n");
    skey.assign(N, 0);
    for (int a = 0; a < N; ++a) skey[a] = (double)O[a] / (double)pin[a];
    smithOrd.resize(N);
    iota(smithOrd.begin(), smithOrd.end(), 0);
    sort(smithOrd.begin(), smithOrd.end(), [](int a, int b) {
        ll x = O[a] * pin[b], y = O[b] * pin[a];
        return x != y ? x < y : a < b;
    });
    constC = 0;
    for (int v = 0; v < N; ++v) constC += L0 * pin[v] + pout[v] * O[v];
    double tRead = el();
    solveAP();
    double tAP = el() - tRead;
    fprintf(stderr, "AP: value %.3f (S-units), lambda %.4f, time %.3f s\n", apValue / 1000.0, lambdaR, tAP);

    if (!evalFile.empty()) {
        ifstream f(evalFile);
        vector<int> perm;
        ll x;
        while (f >> x) perm.push_back((int)x - 1);
        Eval e = fullEval(perm);
        double sw = 0, reg = 0;
        int za = 0;
        if (e.valid) pathStats(perm, sw, reg, za);
        fprintf(stderr, "eval: valid %s%s%s, points %.10Lf, sum w %.3f, regret %.3f (%.4f%% of AP), rc0 arcs %d/%d\n",
            e.valid ? "yes" : "no", e.valid ? "" : " reason ", e.valid ? "" : e.reason, e.points, sw / 1000.0,
            reg / 1000.0, 100.0 * reg / apValue, za, N + 1);
        fprintf(stderr, "RESULT mode=eval valid=%d points=%.10Lf sumw=%.3f regret=%.3f ap=%.3f lambda=%.5f rc0=%d cycles=%d tap=%.3f\n",
            (int)e.valid, e.points, sw / 1000.0, reg / 1000.0, apValue / 1000.0, lambdaR, za, apCycles, tAP);
        return 0;
    }

    double tb0 = el();
    vector<int> perm = beamSearch(Wb, K, kappa);
    double tBeam = el() - tb0;
    bool fallback = false;
    if ((int)perm.size() != N) {
        fallback = true;
        perm.clear();
        vector<char> placed(N, 0);
        vector<int> rem(N);
        for (int v = 0; v < N; ++v) rem[v] = (int)preds[v].size();
        edfComplete(1, placed, rem, &perm);
        fprintf(stderr, "fallback: plain EDF order (%d agents)\n", (int)perm.size());
        if ((int)perm.size() != N) {
            perm.resize(N);
            iota(perm.begin(), perm.end(), 0);
        }
    }
    Eval e = fullEval(perm);
    double sw = 0, reg = 0;
    int za = 0;
    if (e.valid) pathStats(perm, sw, reg, za);
    fprintf(stderr, "construct W=%d K=%d kappa=%g: valid %s%s%s, points %.10Lf, cost %lld / %lld, regret %.3f, rc0 arcs %d/%d, beam time %.3f s, total %.3f s, best pts in final beam %.6f\n",
        Wb, K, kappa, e.valid ? "yes" : "no", e.valid ? "" : " reason ", e.valid ? "" : e.reason, e.points, e.cost, B,
        reg / 1000.0, za, N + 1, tBeam, el(), finalBestPts);
    fprintf(stderr, "RESULT mode=construct W=%d K=%d kappa=%g valid=%d points=%.10Lf regret=%.3f ap=%.3f lambda=%.5f rc0=%d cycles=%d died=%d fallback=%d tap=%.3f tbeam=%.3f beambest=%.6f\n",
        Wb, K, kappa, (int)e.valid, e.points, reg / 1000.0, apValue / 1000.0, lambdaR, za, apCycles, beamDied,
        (int)fallback, tAP, tBeam, finalBestPts);
    // print the order (even if invalid; the runner checks validity)
    string s;
    for (int k = 0; k < N; ++k) {
        if (k) s += ' ';
        s += to_string(perm[k] + 1);
    }
    s += '\n';
    fwrite(s.data(), 1, s.size(), stdout);
}
