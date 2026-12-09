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

    // Milestone 1 placeholder: identity order (not yet guaranteed valid).
    // Milestone 2 replaces this with interval tightening + EDF + budget repair.
    vector<int> perm(N);
    iota(perm.begin(), perm.end(), 0);
    Eval e = fullEval(perm);
#ifdef LOCAL
    printEval(e, cerr);
#endif
    (void)e;
    printOrder(perm);
}
