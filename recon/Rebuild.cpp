#include "Rebuild.h"
#include "Engine.h"
#include "Library.h"
#include "Live.h"
#include "Models.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <random>
#include <thread>
namespace gcl::recon {
static constexpr double kPi = 3.14159265358979323846;

Signal play(const Stages& st, const Signal& x, double rate, int os) {
    std::vector<std::unique_ptr<Engine>> e; std::string err; const double hi = rate * (1 << os);
    for (auto& c : st) { e.push_back(Engine::build(c, hi, err)); if (! e.back()) return {}; if (os == 0) { e.back()->tolAbs = 5e-3; e.back()->tolRel = 1e-3; } }
    Oversampler o; const int B = 512; o.prepare(os, B); Signal y(x.size() + B, 0.0); std::vector<double> in((size_t) B);
    for (size_t i = 0; i < x.size(); i += (size_t) B) {
        for (int k = 0; k < B; ++k) in[(size_t) k] = i + (size_t) k < x.size() ? x[i + (size_t) k] : 0;
        const int m = o.up(in.data(), B); double* d = o.data(); for (auto& q : e) for (int k = 0; k < m; ++k) d[k] = q->tick(d[k]); o.down(&y[i], B); }
    long bad = 0; for (auto& q : e) bad += q->failures(); if (bad > (long) x.size() / 50) return {};
    const int lag = (int) std::lround(o.latency()); y.erase(y.begin(), y.begin() + std::min<long>(lag, B)); y.resize(x.size());
    for (double v : y) if (! std::isfinite(v)) return {}; return y;
}

// ---------------------------------------------------------------- measurement
static Signal sine(double hz, double peak, double secs, double rate) { Signal s((size_t) (secs * rate)); for (size_t i = 0; i < s.size(); ++i) s[i] = peak * std::sin(2 * kPi * hz * (double) i / rate) * std::min(1.0, (double) i / (rate * .01)); return s; }
static Cx bin(const Signal& y, size_t a, size_t n, double hz, double rate) { Cx s = 0; double w = 0; for (size_t i = 0; i < n; ++i) { const double h = .5 - .5 * std::cos(2 * kPi * (double) i / (double) n); s += y[a + i] * h * std::polar(1.0, -2 * kPi * hz * (double) i / rate); w += h; } return 2.0 * s / w; }
static double dbOf(double v) { return 20 * std::log10(v + 1e-12); }
Profile measure(const BlackBox& f, double rate) {
    Profile p; const double secs = .5; const size_t n = (size_t) (.3 * rate), a = (size_t) (secs * rate) - n;
    { // small-signal response from a very quiet log sweep, divided out in the frequency domain
        const double peak = 1e-3; const size_t m = (size_t) (rate * 1.4); Signal x(m + (size_t) (rate * .3), 0.0); double ph = 0; for (size_t i = 0; i < m; ++i) { const double t = (double) i / (double) m; x[i] = peak * std::sin(ph) * std::min({ 1.0, t * 40, (1 - t) * 40 }); ph += 2 * kPi * 20 * std::pow(1000, t) / rate; }
        const auto y = f(x, rate); const auto idle = f(Signal(x.size(), 0.0), rate); size_t N = 1; while (N < x.size() * 2) N <<= 1; std::vector<Cx> X(N), Y(N); for (size_t i = 0; i < x.size(); ++i) { X[i] = x[i]; Y[i] = y[i] - idle[i]; } fft(X); fft(Y);
        for (double hz = 30; hz < std::min(18000.0, rate * .45); hz *= std::pow(2, 1 / 6.)) { Cx s = 0; double e = 0, ey = 0; const size_t k0 = (size_t) (hz * std::pow(2, -1 / 12.) * (double) N / rate), k1 = (size_t) (hz * std::pow(2, 1 / 12.) * (double) N / rate); for (size_t k = k0; k <= k1; ++k) { e += std::norm(X[k]); ey += std::norm(Y[k]); } p.hz.push_back(hz); p.smallDb.push_back(10 * std::log10(ey / (e + 1e-30) + 1e-14)); } }
    auto band = [&](double lo, double hi) { double s = 0; int c = 0; for (size_t i = 0; i < p.hz.size(); ++i) if (p.hz[i] >= lo && p.hz[i] <= hi) { s += p.smallDb[i]; ++c; } return c ? s / c : 0; };
    p.smallGainDb = band(200, 2000); { double pk = -200; for (size_t i = 0; i < p.hz.size(); ++i) if (p.hz[i] >= 2000 && p.hz[i] <= 5000) pk = std::max(pk, p.smallDb[i]); p.topRollDb = band(6500, 12000) - pk; } p.cabinet = p.topRollDb < -23.8;   // a guitar speaker falls off a cliff above 5 kHz; checked against 97 labelled captures
    auto tone = [&](double hz, double peak) { const auto y = f(sine(hz, peak, secs, rate), rate); Tone t { hz, peak, {}, 0 }; double e = 0; for (int k = 1; k <= 10 && k * hz < rate * .47; ++k) { const double m = std::abs(bin(y, a, n, k * hz, rate)); t.db.push_back(dbOf(m)); if (k > 1) e += m * m; } t.thd = 100 * std::sqrt(e) / (std::pow(10, t.db[0] / 20) + 1e-12); double r = 0; for (size_t i = a; i < a + n; ++i) r += y[i] * y[i]; return std::pair(t, 10 * std::log10(r / (double) n + 1e-14)); };
    bool found = false; double prev = 0; for (double in = -60; in <= 0.1; in += 6) { auto [t, out] = tone(220, std::pow(10, in / 20)); p.inDb.push_back(in); p.outDb.push_back(out); if (! found && t.thd > 5) { p.cleanInDb = in == -60 || t.thd <= prev ? in : in - 6 * std::log(t.thd / 5) / std::log(t.thd / std::max(prev, 1e-3)); found = true; } prev = t.thd; if (in == -36 || in == -24 || in == -12 || in == 0) p.tones.push_back(t); }
    if (! found) p.cleanInDb = 6;
    for (double hz : { 82.4, 880., 2500. }) p.tones.push_back(tone(hz, .25).first);
    { double ev = 0, od = 0; for (auto& t : p.tones) if (t.hz == 220 && t.peak > .2) for (size_t k = 1; k < t.db.size(); ++k) (k % 2 ? ev : od) += std::pow(10, t.db[k] / 10); p.evenOddDb = 10 * std::log10((ev + 1e-12) / (od + 1e-12)); }
    { const size_t i = p.inDb.size(); p.squash = (p.outDb[i - 2] - p.outDb[i - 5]) / (p.inDb[i - 2] - p.inDb[i - 5]); }
    { auto x = sine(110, .15, secs, rate); const auto z = sine(165, .15, secs, rate); for (size_t i = 0; i < x.size(); ++i) x[i] += z[i]; const auto y = f(x, rate); double e = 0, h = 0; for (int k = 1; k < 60; ++k) { const double m = std::norm(bin(y, a, n, 55. * k, rate)); const bool pure = k % 2 == 0 || k % 3 == 0; (pure ? h : e) += m; } p.imdPercent = 100 * std::sqrt(e / (h + 1e-20)); }
    { // a quiet tone, a hard hit, the quiet tone again: how long until it sounds as before?
        const size_t q = (size_t) (rate * .4), h = (size_t) (rate * .15), m = q * 2 + h; Signal x(m); for (size_t i = 0; i < m; ++i) x[i] = (i >= q && i < q + h ? 1.0 : .02) * std::sin(2 * kPi * 440 * (double) i / rate);
        const auto y = f(x, rate); const size_t w = (size_t) (rate / 110); auto level = [&](size_t at) { return std::abs(bin(y, at, w, 440, rate)); }; const double ref = level(q - 2 * w); size_t last = 0; for (size_t at = q + h; at + w < m; at += w / 2) if (std::abs(dbOf(level(at) / ref)) > 1) last = at + w - q - h; p.recoveryMs = 1000 * (double) last / rate;
        double on = 0; for (size_t i = q; i < q + (size_t) (rate * .01); ++i) on += y[i] * y[i]; double su = 0; for (size_t i = q + h - (size_t) (rate * .05); i < q + h; ++i) su += y[i] * y[i]; p.attackDb = 10 * std::log10((on * 5 + 1e-12) / (su + 1e-12)); }
    return p;
}

// ---------------------------------------------------------------- comparison
static Signal bright(const Signal& x) { Signal y(x.size()); double z = 0; for (size_t i = 0; i < x.size(); ++i) { y[i] = x[i] - .85 * z; z = x[i]; } return y; }   // level the spectrum, as the ear does roughly
constexpr int kLead = 32;                                                // lets the filter look slightly ahead: the capture may be earlier than the model
Match compare(const Signal& mdl, const Signal& tgt, const Probe& p, int taps, bool withPlain, std::vector<float>* residual) {
    Match m; if (mdl.size() != tgt.size() || energy(mdl) < 1e-20) return m;
    const Signal x = bright(mdl), y = delayed(bright(tgt), kLead); Signal xs(x.size(), 0.0), ys = xs;
    auto weight = [&](const std::pair<int, int>& s) { return 1 / std::sqrt(energy(y, (size_t) s.first, (size_t) s.second) + 1e-12); };
    for (auto& s : p.parts) { const double w = weight(s); for (int i = s.first; i < s.second; ++i) { xs[(size_t) i] = x[(size_t) i] * w; ys[(size_t) i] = y[(size_t) i] * w; } }
    m.fir = fitFir(xs, ys, taps, 1e-5); const auto z = convolve(x, m.fir); m.esr = 0;
    for (auto& s : p.parts) { double e = 0; for (int i = s.first; i < s.second; ++i) { const double d = y[(size_t) i] - z[(size_t) i]; e += d * d; } const double w = weight(s); m.parts.push_back(std::min(2.0, e * w * w)); m.esr += m.parts.back() / (double) p.parts.size(); if (residual) { const double g = w / std::sqrt((double) p.parts.size()); for (int i = s.first; i < s.second; ++i) residual->push_back((float) ((y[(size_t) i] - z[(size_t) i]) * g)); } }
    // How much colour the filter had to add, 100 Hz to 6 kHz, level ignored
    double a = 0, b = 0; int c = 0; for (double hz = 100; hz < 6001; hz *= 1.1) { const double d = firDb(m.fir, hz, p.rate); a += d; b += d * d; ++c; } m.colourDb = std::sqrt(std::max(0.0, b / c - a * a / c / c));
    // Level and delay only
    if (withPlain) { size_t N = 1; while (N < x.size() * 2) N <<= 1; std::vector<Cx> A(N), B(N); for (size_t i = 0; i < x.size(); ++i) { A[i] = xs[i]; B[i] = ys[i]; } fft(A); fft(B); for (size_t k = 0; k < N; ++k) A[k] = std::conj(A[k]) * B[k]; fft(A, true); double best = 0; int at = 0; for (int d = 0; d < 256; ++d) if (std::abs(A[(size_t) d].real()) > best) { best = std::abs(A[(size_t) d].real()); at = d; } const double e = energy(xs), t = energy(ys); m.plain = 1 - best * best / (e * t + 1e-30); m.delay = at - kLead; }
    return m;
}

// ---------------------------------------------------------------- search space
namespace {
struct Free { int stage, uid; std::string key; double lo, hi; bool log; int kind; double ref; };       // kind 0 input level, 1 knob, 2 part value
struct Cand {
    std::string name, basis; Stages st; std::vector<Free> free;
    std::vector<double> best; double loss = 1e9; Match match; double flip = 1;       // flip -1: the recording rig inverted the guitar signal, which matters when clipping is lopsided
};
double* slot(Stages& s, const Free& f) { return &s[(size_t) f.stage].find(f.uid)->params[f.key]; }
double toUnit(const Free& f, double v) { return f.log ? std::log(v / f.lo) / std::log(f.hi / f.lo) : (v - f.lo) / (f.hi - f.lo); }
double fromUnit(const Free& f, double u) { u = std::clamp(u, 0.0, 1.0); return f.log ? f.lo * std::pow(f.hi / f.lo, u) : f.lo + u * (f.hi - f.lo); }
void addFree(Cand& c) {       // the input level and every knob
    c.free.clear(); for (auto& p : c.st[0].parts) if (p.kind == Kind::Input) { c.free.push_back({ 0, p.uid, "cal", .05, 25, true, 0, 1 }); break; }
    for (int s = 0; s < (int) c.st.size(); ++s) for (auto& p : c.st[(size_t) s].parts) if (p.kind == Kind::Pot) c.free.push_back({ s, p.uid, "pos", 0.02, 1, false, 1, p.get("pos") });
    c.best.clear(); for (auto& f : c.free) c.best.push_back(toUnit(f, std::abs(c.st[(size_t) f.stage].find(f.uid)->get(f.key))));
}
Stages realise(const Cand& c, const std::vector<double>& u) { auto s = c.st; for (size_t i = 0; i < c.free.size(); ++i) *slot(s, c.free[i]) = fromUnit(c.free[i], u[i]) * (c.free[i].kind == 0 ? c.flip : 1); return s; }

// Covariance matrix adaptation: a population search that learns which parameters trade off against each other.
struct Cma {
    int n, lam, mu; double sig, cc, cs, c1, cm, ds, chi; std::vector<double> m, C, B, D, ps, pc, w; double mueff; int gen = 0; std::mt19937 rng;
    Cma(std::vector<double> start, double sigma, int pop, unsigned seed) : n((int) start.size()), lam(pop), mu(pop / 2), sig(sigma), m(std::move(start)), rng(seed) {
        double s = 0, s2 = 0; for (int i = 0; i < mu; ++i) { w.push_back(std::log(lam / 2. + .5) - std::log(i + 1.)); s += w.back(); } for (auto& x : w) { x /= s; s2 += x * x; } mueff = 1 / s2;
        cc = (4 + mueff / n) / (n + 4 + 2 * mueff / n); cs = (mueff + 2) / (n + mueff + 5); c1 = 2 / ((n + 1.3) * (n + 1.3) + mueff); cm = std::min(1 - c1, 2 * (mueff - 2 + 1 / mueff) / ((n + 2.) * (n + 2.) + mueff)); ds = 1 + 2 * std::max(0., std::sqrt((mueff - 1) / (n + 1)) - 1) + cs; chi = std::sqrt((double) n) * (1 - 1 / (4. * n) + 1 / (21. * n * n));
        C.assign((size_t) (n * n), 0); for (int i = 0; i < n; ++i) C[(size_t) (i * n + i)] = 1; ps.assign((size_t) n, 0); pc = ps; eigen(); }
    void eigen() {            // Jacobi rotations: small matrices only
        auto A = C; B.assign((size_t) (n * n), 0); for (int i = 0; i < n; ++i) B[(size_t) (i * n + i)] = 1; auto a = [&](int i, int j) -> double& { return A[(size_t) (i * n + j)]; };
        for (int sweep = 0; sweep < 30; ++sweep) { double off = 0; for (int i = 0; i < n; ++i) for (int j = 0; j < i; ++j) off += a(i, j) * a(i, j); if (off < 1e-18) break;
            for (int p = 0; p < n; ++p) for (int q = p + 1; q < n; ++q) { if (std::abs(a(p, q)) < 1e-15) continue; const double th = (a(q, q) - a(p, p)) / (2 * a(p, q)), t = (th >= 0 ? 1 : -1) / (std::abs(th) + std::sqrt(th * th + 1)), c = 1 / std::sqrt(t * t + 1), s = t * c;
                for (int k = 0; k < n; ++k) { const double x = a(k, p), y = a(k, q); a(k, p) = c * x - s * y; a(k, q) = s * x + c * y; } for (int k = 0; k < n; ++k) { const double x = a(p, k), y = a(q, k); a(p, k) = c * x - s * y; a(q, k) = s * x + c * y; }
                for (int k = 0; k < n; ++k) { double &x = B[(size_t) (k * n + p)], &y = B[(size_t) (k * n + q)]; const double u = x; x = c * u - s * y; y = s * u + c * y; } } }
        D.resize((size_t) n); for (int i = 0; i < n; ++i) D[(size_t) i] = std::sqrt(std::max(1e-14, a(i, i))); }
    std::vector<std::vector<double>> ask() { std::normal_distribution<double> g; std::vector<std::vector<double>> out; for (int k = 0; k < lam; ++k) { std::vector<double> z((size_t) n), x = m; for (int i = 0; i < n; ++i) z[(size_t) i] = g(rng) * D[(size_t) i]; for (int i = 0; i < n; ++i) { double s = 0; for (int j = 0; j < n; ++j) s += B[(size_t) (i * n + j)] * z[(size_t) j]; double v = m[(size_t) i] + sig * s; while (v < 0 || v > 1) v = v < 0 ? -v : 2 - v; x[(size_t) i] = v; } out.push_back(x); } return out; }
    void tell(const std::vector<std::vector<double>>& xs, const std::vector<double>& f) {
        std::vector<int> o((size_t) lam); for (int i = 0; i < lam; ++i) o[(size_t) i] = i; std::sort(o.begin(), o.end(), [&](int a, int b) { return f[(size_t) a] < f[(size_t) b]; });
        const auto old = m; for (int i = 0; i < n; ++i) { double s = 0; for (int k = 0; k < mu; ++k) s += w[(size_t) k] * xs[(size_t) o[(size_t) k]][(size_t) i]; m[(size_t) i] = s; }
        std::vector<double> y((size_t) n), t((size_t) n); for (int i = 0; i < n; ++i) y[(size_t) i] = (m[(size_t) i] - old[(size_t) i]) / sig; for (int j = 0; j < n; ++j) { double s = 0; for (int i = 0; i < n; ++i) s += B[(size_t) (i * n + j)] * y[(size_t) i]; t[(size_t) j] = s / D[(size_t) j]; }
        double nrm = 0; for (int i = 0; i < n; ++i) { double s = 0; for (int j = 0; j < n; ++j) s += B[(size_t) (i * n + j)] * t[(size_t) j]; ps[(size_t) i] = (1 - cs) * ps[(size_t) i] + std::sqrt(cs * (2 - cs) * mueff) * s; nrm += ps[(size_t) i] * ps[(size_t) i]; } nrm = std::sqrt(nrm); ++gen;
        const bool h = nrm / std::sqrt(1 - std::pow(1 - cs, 2. * gen)) < (1.4 + 2. / (n + 1)) * chi; for (int i = 0; i < n; ++i) pc[(size_t) i] = (1 - cc) * pc[(size_t) i] + (h ? std::sqrt(cc * (2 - cc) * mueff) * y[(size_t) i] : 0);
        for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) { double r = 0; for (int k = 0; k < mu; ++k) r += w[(size_t) k] * (xs[(size_t) o[(size_t) k]][(size_t) i] - old[(size_t) i]) * (xs[(size_t) o[(size_t) k]][(size_t) j] - old[(size_t) j]) / (sig * sig); double& q = C[(size_t) (i * n + j)]; q = (1 - c1 - cm) * q + c1 * (pc[(size_t) i] * pc[(size_t) j] + (h ? 0 : cc * (2 - cc) * q)) + cm * r; }
        sig = std::min(.5, sig * std::exp(cs / ds * (nrm / chi - 1))); eigen(); }
};
double e24(double v) { static const double t[] { 1, 1.1, 1.2, 1.3, 1.5, 1.6, 1.8, 2, 2.2, 2.4, 2.7, 3, 3.3, 3.6, 3.9, 4.3, 4.7, 5.1, 5.6, 6.2, 6.8, 7.5, 8.2, 9.1, 10 }; const double d = std::pow(10, std::floor(std::log10(v))); double best = v, e = 9; for (double x : t) if (const double q = std::abs(std::log(v / (x * d))); q < e) { e = q; best = x * d; } return best; }
}

// ---------------------------------------------------------------- the search
// Clipping makes harmonics far above the audio band. Solved at 48 kHz a high-gain preamp is 17 % away from its own
// converged result, at 96 kHz 2.5 %, at 192 kHz 0.35 %. Searching at 48 kHz would mean fitting numerical error.
constexpr int kSearch = 1, kFinal = 2;
Outcome rebuild(const BlackBox& box, const Options& opt, Progress& pg) {
    Outcome out; const auto t0 = std::chrono::steady_clock::now(); const double rate = 48000; auto say = [&](const std::string& s) { if (pg.say) pg.say(s); };
    say("Measuring the capture"); out.profile = measure(box, rate); Probe probe = quickProbe(rate); const Probe full = fittingProbe(rate), chk = checkingProbe(rate); Signal target = box(probe.x, rate); const Signal fullTarget = box(full.x, rate), chkTarget = box(chk.x, rate);
    for (double v : target) if (! std::isfinite(v)) { out.error = "The capture produced invalid audio."; return out; } if (energy(target) < 1e-9) { out.error = "The capture is silent."; return out; }
    const bool cab = out.profile.cabinet; const int taps = cab ? 1024 : 384; const int threads = opt.threads > 0 ? opt.threads : std::max(1, (int) std::thread::hardware_concurrency() - (std::thread::hardware_concurrency() > 3 ? 1 : 0));
    std::atomic<long> evals { 0 }; pg.done = .02f;
    // With a cabinet in the capture the leftover filter is expected to be large, so its size says little.
    auto lossOf = [&](const Match& m) { return m.esr + (cab ? .0004 : .004) * m.colourDb; };
    auto prior = [&](const Cand& c, const std::vector<double>& u) { double s = 0; for (size_t i = 0; i < c.free.size(); ++i) if (c.free[i].kind == 2) { const double r = std::log2(fromUnit(c.free[i], u[i]) / c.free[i].ref); s += r * r; } return .0008 * s; };
    auto parallel = [&](int n, const std::function<void(int)>& f) { std::atomic<int> next { 0 }; std::vector<std::thread> t; for (int k = 0; k < std::min(threads, n); ++k) t.emplace_back([&] { for (int i; (i = next++) < n && ! pg.cancel;) f(i); }); for (auto& q : t) q.join(); };
    auto evaluate = [&](Cand& c, const std::vector<std::vector<double>>& xs, int os) { std::vector<double> f(xs.size(), 9.0); std::vector<Match> ms(xs.size());
        parallel((int) xs.size(), [&](int i) { const auto y = play(realise(c, xs[(size_t) i]), probe.x, rate, os); ++evals; if (y.empty()) return; ms[(size_t) i] = compare(y, target, probe, taps, false); f[(size_t) i] = lossOf(ms[(size_t) i]) + prior(c, xs[(size_t) i]); });
        for (size_t i = 0; i < f.size(); ++i) if (f[i] < c.loss) { c.loss = f[i]; c.best = xs[i]; c.match = ms[i]; } return f; };
    // Levenberg-Marquardt: near a good match the error is smooth in every knob and part, and least squares closes in
    // far faster than a random search. The leftover filter is solved again at every trial, so it never fights the circuit.
    auto polish = [&](Cand& c, int rounds, int os) {
        const int n = (int) c.free.size(); double lam = .01; auto run = [&](const std::vector<double>& u, std::vector<float>& r, Match& m) { const auto y = play(realise(c, u), probe.x, rate, os); ++evals; r.clear(); if (y.empty()) return 9.; m = compare(y, target, probe, taps, false, &r); 
            const double w = cab ? .0004 : .004; r.push_back((float) std::sqrt(w * m.colourDb)); for (size_t i = 0; i < c.free.size(); ++i) r.push_back(c.free[i].kind == 2 ? (float) (std::sqrt(.0008) * std::log2(fromUnit(c.free[i], u[i]) / c.free[i].ref)) : 0.f); double e = 0; for (float v : r) e += (double) v * v; return e; };
        std::vector<float> r0; Match m0; double e0 = run(c.best, r0, m0); if (e0 >= 9) return; auto u0 = c.best;
        for (int it = 0; it < rounds && ! pg.cancel; ++it) {
            std::vector<std::vector<float>> J((size_t) n); std::vector<double> h((size_t) n); parallel(n, [&](int k) { auto u = u0; const double d = c.free[(size_t) k].kind == 2 ? .012 : .008; h[(size_t) k] = u[(size_t) k] + d > 1 ? -d : d; u[(size_t) k] += h[(size_t) k]; Match m; if (run(u, J[(size_t) k], m) >= 9) J[(size_t) k] = r0; }); if (pg.cancel) return;
            std::vector<double> A((size_t) (n * n)), g((size_t) n); parallel(n, [&](int a) { auto& x = J[(size_t) a]; for (size_t i = 0; i < r0.size(); ++i) x[i] = (float) ((x[i] - r0[i]) / h[(size_t) a]); });
            parallel(n, [&](int a) { auto& x = J[(size_t) a]; for (int b = 0; b <= a; ++b) { double s = 0; auto& y = J[(size_t) b]; for (size_t i = 0; i < r0.size(); ++i) s += (double) x[i] * y[i]; A[(size_t) (a * n + b)] = A[(size_t) (b * n + a)] = s; } double s = 0; for (size_t i = 0; i < r0.size(); ++i) s += (double) x[i] * r0[i]; g[(size_t) a] = s; });
            double mx = 0; for (int i = 0; i < n; ++i) mx = std::max(mx, A[(size_t) (i * n + i)]);
            // Four damping levels at once: the best one wins.
            const std::array<double, 4> tries { lam * .03, lam * .4, lam * 5, lam * 60 }; std::array<std::vector<double>, 4> us; std::array<std::vector<float>, 4> rs; std::array<Match, 4> ms; std::array<double, 4> es; es.fill(9);
            parallel(4, [&](int t) { auto M = A; std::vector<double> d((size_t) n); std::vector<bool> fixed((size_t) n); for (int pass = 0; pass < 3; ++pass) { M = A; for (int i = 0; i < n; ++i) { M[(size_t) (i * n + i)] += tries[(size_t) t] * (A[(size_t) (i * n + i)] + 1e-3 * mx); d[(size_t) i] = -g[(size_t) i]; } for (int i = 0; i < n; ++i) if (fixed[(size_t) i]) { for (int j = 0; j < n; ++j) M[(size_t) (i * n + j)] = M[(size_t) (j * n + i)] = 0; M[(size_t) (i * n + i)] = 1; d[(size_t) i] = 0; }
                    for (int k = 0; k < n; ++k) { const double q = M[(size_t) (k * n + k)]; for (int i = k + 1; i < n; ++i) { const double f = M[(size_t) (i * n + k)] / q; for (int j = k; j < n; ++j) M[(size_t) (i * n + j)] -= f * M[(size_t) (k * n + j)]; d[(size_t) i] -= f * d[(size_t) k]; } } for (int i = n - 1; i >= 0; --i) { for (int j = i + 1; j < n; ++j) d[(size_t) i] -= M[(size_t) (i * n + j)] * d[(size_t) j]; d[(size_t) i] /= M[(size_t) (i * n + i)]; }
                    bool more = false; for (int i = 0; i < n; ++i) if (! fixed[(size_t) i] && ((u0[(size_t) i] <= 0 && d[(size_t) i] < 0) || (u0[(size_t) i] >= 1 && d[(size_t) i] > 0))) { fixed[(size_t) i] = true; more = true; } if (! more) break; }
                us[(size_t) t] = u0; for (int i = 0; i < n; ++i) us[(size_t) t][(size_t) i] = std::clamp(u0[(size_t) i] + std::clamp(d[(size_t) i], -.25, .25), 0., 1.); es[(size_t) t] = run(us[(size_t) t], rs[(size_t) t], ms[(size_t) t]); });
            const size_t b = (size_t) (std::min_element(es.begin(), es.end()) - es.begin()); if (es[b] >= e0) { lam *= 30; if (lam > 1e4) break; continue; }
            const double was = e0; e0 = es[b]; u0 = us[b]; r0 = rs[b]; m0 = ms[b]; lam = std::max(1e-6, tries[b]); if (e0 > was * .997) break; }
        if (e0 < c.loss) { c.loss = e0; c.best = u0; c.match = m0; } };
    struct Runner { Cand c; std::unique_ptr<Cma> s; };
    auto advance = [&](Runner& r, int gens, int os) { for (int g = 0; g < gens && ! pg.cancel; ++g) { auto xs = r.s->ask(); if (r.s->gen == 0) xs[0] = r.c.best; r.s->tell(xs, evaluate(r.c, xs, os)); } };
    auto seat = [&](Cand c, double sigma, unsigned seed) { Runner r; const int n = (int) c.free.size(); r.s = std::make_unique<Cma>(c.best, sigma, std::max(8, 6 + (int) (2 * std::log(n))), seed); r.c = std::move(c); return r; };
    // An extra block must earn its place: it always fits a little better, simply by having more to adjust.
    auto worth = [](double loss, size_t blocks) { return (loss + .004 * (double) (blocks - 1)) * std::pow(1.15, (double) (blocks - 1)); };
    auto rank = [&](std::vector<Runner>& v) { std::sort(v.begin(), v.end(), [&](auto& a, auto& b) { return worth(a.c.loss, a.c.st.size()) < worth(b.c.loss, b.c.st.size()); }); };
    const double ef = std::max(.2, opt.effort); auto G = [ef](double g) { return std::max(2, (int) std::lround(g * ef)); };

    // Round 1: every design, knobs and level only
    std::vector<Runner> pool; unsigned seed = 1; auto enter = [&](Circuit c, const std::string& basis) { Cand k; k.name = c.name; k.basis = basis; k.st = { std::move(c) }; addFree(k); if (! k.free.empty()) pool.push_back(seat(std::move(k), .3, seed++)); };
    std::vector<Circuit> power, boost;
    for (auto& l : library()) { for (const char* n : { "(2x EL34)", "(4x 6L6)", "(2x 6V6)", "(4x EL84)", "without feedback" }) if (l.category == "Power amps" && l.name.find(n) != l.name.npos) power.push_back(l.make()); if (l.name.find("808") != l.name.npos) boost.push_back(l.make());
        if (opt.amps && (l.category.find("reamps") != std::string::npos || (l.category == "Complete amps" && l.name.find("mains") == l.name.npos))) enter(l.make(), "reference circuit");
        if (opt.pedals && l.category == "Pedals: drive and fuzz") enter(l.make(), "reference circuit"); }
    if (opt.amps && opt.generated) for (auto s : { CascadeSpec { 2, 0, false, 1 }, { 2, 0, true, 0 }, { 3, 0, true, 0 }, { 3, 3, true, 2 }, { 4, 2, true, 2 }, { 4, 0, true, 1 } }) enter(cascadePreamp(s), "general design rules");
    if (! opt.only.empty()) std::erase_if(pool, [&](auto& r) { return r.c.name.find(opt.only) == std::string::npos; });
    if (pool.empty()) { out.error = "Nothing to compare with."; return out; }
    // High-gain circuits have many false valleys, so every design first gets a spread of random settings, in both input
    // polarities. The best of them decides who goes on, and where each search starts.
    { say("First look at " + std::to_string(pool.size()) + " designs"); std::mt19937 rng(5); std::uniform_real_distribution<double> uni(0, 1); int k = 0; const int looks = std::max(12, (int) std::lround(24 * ef));
      for (auto& r : pool) { if (pg.cancel) break; for (int side = 0; side < 2; ++side) { Cand t = r.c; t.flip = side ? -1 : 1; std::vector<std::vector<double>> xs; for (int i = 0; i < looks / 2; ++i) { auto u = t.best; for (size_t q = 0; q < u.size(); ++q) u[q] = t.free[q].kind == 0 ? .25 + .7 * uni(rng) : .08 + .88 * uni(rng); xs.push_back(u); } t.loss = 1e9; evaluate(t, xs, kSearch); if (t.loss < r.c.loss) r.c = t; }
          r.s = std::make_unique<Cma>(r.c.best, .18, r.s->lam, seed++); pg.done = .02f + .1f * (float) ++k / (float) pool.size(); }
      rank(pool); const size_t go = (size_t) std::max(7, (int) std::lround(9 * ef)); if (pool.size() > go) pool.resize(go); }
    int step = 0; const int start = (int) pool.size(); for (auto& r : pool) { if (pg.cancel) break; say("Trying " + r.c.name); advance(r, G(5), kSearch); polish(r.c, G(2), kSearch); pg.done = .12f + .15f * (float) ++step / (float) start; }
    rank(pool); auto keep = [&](size_t n) { if (pool.size() > n) pool.resize(n); }; { const double lim = 3 * pool[0].c.loss + .02; while (pool.size() > 2 && pool.back().c.loss > lim) pool.pop_back(); } keep(5);
    say("Best designs so far: " + pool[0].c.name); for (auto& r : pool) { r.s = std::make_unique<Cma>(r.c.best, .15, r.s->lam, seed++); advance(r, G(3), kSearch); polish(r.c, G(3), kSearch); } rank(pool); pg.done = .42f;

    // Round 2: does a power amp or a boost in front explain it better?
    auto extend = [&](const std::vector<Circuit>& extra, bool front, int gens, size_t bases) { std::vector<Runner> add; const size_t nb = std::min(bases, pool.size()); size_t k = 0;
        for (size_t b = 0; b < nb; ++b) { if (b > 0 && pool[b].c.loss > 1.6 * pool[0].c.loss) break; const auto& base = pool[b].c; if (base.basis.empty()) continue; bool speaker = false; for (auto& s : base.st) for (auto& p : s.parts) speaker |= p.kind == Kind::Speaker; if (speaker && ! front) continue;
            for (auto& e : extra) { if (pg.cancel) return; Cand c; c.basis = base.basis; c.flip = base.flip; c.name = front ? e.name + " + " + base.name : base.name + " + " + e.name; c.st = realise(base, base.best); double cal = 1; if (front) { for (auto& p : c.st[0].parts) if (p.kind == Kind::Input) { cal = std::abs(p.get("cal")); p.params["cal"] = 1; } c.st.insert(c.st.begin(), e); for (auto& p : c.st[0].parts) { if (p.kind == Kind::Input) p.params["cal"] = std::clamp(cal, .1, 3.); if (p.name == "Drive") p.params["pos"] = .15; } } else c.st.push_back(e);
                addFree(c); say("Trying " + c.name); auto r = seat(std::move(c), .15, seed++); if (front) advance(r, gens, kSearch); polish(r.c, G(2), kSearch); add.push_back(std::move(r)); ++k; } }
        for (auto& r : add) pool.push_back(std::move(r)); rank(pool); };
    if (opt.amps && opt.powerAmps) { extend(power, false, G(2), 2); } pg.done = .6f; if (opt.boosts && opt.amps) extend(boost, true, G(3), 1); keep(4);
    for (auto& r : pool) polish(r.c, G(4), kSearch); rank(pool); keep(3); pg.done = .72f;
    probe = full; target = fullTarget;

    // Round 3: free the part values the sound actually depends on
    for (size_t k = 0; k < pool.size() && ! pg.cancel; ++k) { auto& c = pool[k].c; say("Adjusting parts in " + c.name); c.st = realise(c, c.best); auto base = c; base.free.clear(); std::vector<Free> parts;
        for (int s = 0; s < (int) c.st.size(); ++s) for (auto& p : c.st[(size_t) s].parts) if (p.kind == Kind::Resistor || p.kind == Kind::Capacitor) { const double v = p.get("value"); parts.push_back({ s, p.uid, "value", v / 4, v * 4, true, 2, v }); }
        std::vector<double> gain(parts.size(), 0.0); { const auto y = play(c.st, probe.x, rate, kSearch); if (! y.empty()) c.loss = lossOf(compare(y, target, probe, taps, false)); } const double now = c.loss; parallel((int) parts.size(), [&](int i) { double g = 0; for (double f : { 1.4 }) { auto st = c.st; *slot(st, parts[(size_t) i]) = parts[(size_t) i].ref * f; const auto y = play(st, probe.x, rate, kSearch); ++evals; if (! y.empty()) g = std::max(g, std::abs(lossOf(compare(y, target, probe, taps, false)) - now)); } gain[(size_t) i] = g; });
        std::vector<int> o(parts.size()); for (size_t i = 0; i < o.size(); ++i) o[i] = (int) i; std::sort(o.begin(), o.end(), [&](int a, int b) { return gain[(size_t) a] > gain[(size_t) b]; });
        addFree(c); for (size_t i = 0; i < std::min<size_t>(16, o.size()); ++i) if (gain[(size_t) o[i]] > .0005 && (k == 0 || i < 8)) { c.free.push_back(parts[(size_t) o[i]]); c.best.push_back(.5); }
        polish(pool[k].c, G(k == 0 ? 8 : 4), kSearch); pg.done = .72f + .18f * (float) (k + 1) / (float) pool.size(); }
    rank(pool); if (pg.cancel) { out.error = "Stopped."; return out; }

    // Final: standard part values, full-quality oversampling, unheard passages, and a confidence for every part
    for (size_t k = 0; k < pool.size() && ! pg.cancel; ++k) { auto& c = pool[k].c; say("Checking " + c.name); Design d; d.name = c.name; d.basis = c.basis; for (size_t i = 0; i < c.free.size(); ++i) if (c.free[i].kind == 2) c.best[i] = toUnit(c.free[i], e24(fromUnit(c.free[i], c.best[i])));
        // Re-trim level and knobs at the quality the player uses
        { c.st = realise(c, c.best); Cand t = c; addFree(t); t.loss = 1e9; polish(t, G(k == 0 ? 6 : 4), kFinal); d.stages = realise(t, t.best); }
        const auto y = play(d.stages, probe.x, rate, kFinal); if (y.empty()) continue; d.fit = compare(y, target, probe, taps); const auto z = play(d.stages, chk.x, rate, kFinal); if (z.empty()) continue;
        { Match m = d.fit; const auto a = convolve(bright(z), m.fir), b = delayed(bright(chkTarget), kLead); m.esr = 0; m.parts.clear(); for (auto& s : chk.parts) { double e = 0; for (int i = s.first; i < s.second; ++i) { const double q = a[(size_t) i] - b[(size_t) i]; e += q * q; } m.parts.push_back(e / (energy(b, (size_t) s.first, (size_t) s.second) + 1e-12)); m.esr += m.parts.back() / (double) chk.parts.size(); } m.plain = compare(z, chkTarget, chk, taps).plain; d.check = m;
          // A loose match loses level, because the filter only keeps what agrees. Play it as loud as the capture.
          { const auto loud = convolve(z, m.fir); const double g = std::sqrt(energy(chkTarget) / (energy(loud) + 1e-30)); if (g > .25 && g < 4) for (auto& v : d.fit.fir) v *= g; }
          const size_t at = (size_t) chk.parts[0].first + 9600, len = 2880; const auto w = convolve(z, m.fir); d.wave.assign(w.begin() + (long) at, w.begin() + (long) (at + len)); out.wave.clear(); for (size_t i = at; i < at + len; ++i) out.wave.push_back((float) chkTarget[i - (size_t) kLead]); }
        for (auto& p : d.stages[0].parts) if (p.kind == Kind::Input) d.inputVolts = p.get("cal");
        for (auto& f : c.free) if (f.kind == 2) d.parts.push_back({ f.stage, f.uid, "", "", 0, f.ref, 0, 0 });
        out.designs.push_back(std::move(d)); }
    std::stable_sort(out.designs.begin(), out.designs.end(), [&](auto& a, auto& b) { return worth(a.check.esr, a.stages.size()) < worth(b.check.esr, b.stages.size()); });
    if (out.designs.empty()) { out.error = pg.cancel ? "Stopped." : "No circuit could be solved for this capture."; return out; }
    say("Measuring the rebuilt amp"); parallel((int) out.designs.size(), [&](int i) { auto& d = out.designs[(size_t) i]; d.profile = measure([&](const Signal& x, double r) { auto y = play(d.stages, x, r, kSearch); if (y.empty()) return Signal(x.size(), 0.0); y.insert(y.end(), (size_t) kLead, 0.0); y = convolve(y, d.fit.fir); return Signal(y.begin() + kLead, y.end()); }, rate); });
    say("Testing how sure each part is");
    { auto& d = out.designs[0]; std::vector<PartReport> ps; for (int s = 0; s < (int) d.stages.size(); ++s) for (auto& p : d.stages[(size_t) s].parts) if (p.kind == Kind::Resistor || p.kind == Kind::Capacitor || p.kind == Kind::Pot) { double ref = p.get(p.kind == Kind::Pot ? "pos" : "value"); for (auto& f : d.parts) if (f.stage == s && f.uid == p.uid) ref = f.reference; ps.push_back({ s, p.uid, p.name, p.kind == Kind::Pot ? "knob" : p.kind == Kind::Resistor ? "resistor" : "capacitor", p.get(p.kind == Kind::Pot ? "pos" : "value"), ref, 0, 0 }); }
        const int n = (int) ps.size(); auto run = [&](const Stages& st, std::vector<float>& r) { const auto y = play(st, probe.x, rate, kSearch); ++evals; r.clear(); if (y.empty()) return false; const auto m = compare(y, target, probe, taps, false, &r); r.push_back((float) std::sqrt((cab ? .0004 : .004) * m.colourDb)); return true; };
        std::vector<float> r0; if (run(d.stages, r0)) { std::vector<std::vector<float>> J((size_t) n); std::vector<double> H((size_t) (n * n)); 
            parallel(n, [&](int i) { auto& p = ps[(size_t) i]; auto st = d.stages; auto* q = st[(size_t) p.stage].find(p.uid); double h; if (p.what == "knob") { h = p.value > .95 ? -.03 : .03; q->params["pos"] = p.value + h; } else { h = .1; q->params["value"] = p.value * std::pow(2, h); } auto& r = J[(size_t) i]; if (! run(st, r)) r.assign(r0.size(), 0.f); else for (size_t k = 0; k < r.size(); ++k) r[k] = (float) ((r[k] - r0[k]) / h); });
            // Curvature of the error, plus a very wide prior (a factor of 8 either way, the whole knob) so that hidden parts stay finite
            const double slack = std::max(.0008, .1 * lossOf(d.fit)); parallel(n, [&](int a) { for (int b = 0; b <= a; ++b) { double t = 0; for (size_t k = 0; k < r0.size(); ++k) t += (double) J[(size_t) a][k] * J[(size_t) b][k]; if (a == b) t += slack / (ps[(size_t) a].what == "knob" ? 1. : 9.); H[(size_t) (a * n + b)] = H[(size_t) (b * n + a)] = t; } });
            std::vector<double> I((size_t) (n * n), 0.0); for (int i = 0; i < n; ++i) I[(size_t) (i * n + i)] = 1; for (int k = 0; k < n; ++k) { const double q = H[(size_t) (k * n + k)]; for (int j = 0; j < n; ++j) { H[(size_t) (k * n + j)] /= q; I[(size_t) (k * n + j)] /= q; } for (int i = 0; i < n; ++i) if (i != k) { const double f = H[(size_t) (i * n + k)]; if (f != 0) for (int j = 0; j < n; ++j) { H[(size_t) (i * n + j)] -= f * H[(size_t) (k * n + j)]; I[(size_t) (i * n + j)] -= f * I[(size_t) (k * n + j)]; } } }
            for (int i = 0; i < n; ++i) { auto& p = ps[(size_t) i]; const double dev = std::sqrt(std::max(0., slack * I[(size_t) (i * n + i)])); if (p.what == "knob") { p.range = dev; p.grade = dev < .07 ? 2 : dev < .2 ? 1 : 0; } else { p.range = std::pow(2, dev); p.grade = p.range < 1.25 ? 2 : p.range < 2 ? 1 : 0; } } }
            d.parts = ps; }
    for (size_t i = 1; i < out.designs.size(); ++i) out.designs[i].parts.clear();
    const double b = out.designs[0].check.esr; out.lead = out.designs.size() > 1 ? 1 - worth(b, out.designs[0].stages.size()) / worth(out.designs[1].check.esr, out.designs[1].stages.size()) : 1;
    out.verdict = b > .25 ? "No close match: treat this circuit as a starting point only" : b > .1 ? "The closest design found, but you will hear a difference" : out.lead > .3 ? "This design fits clearly better than the alternatives" : out.lead > .1 ? "This design fits somewhat better than the alternatives" : "The alternatives fit about as well: the sound does not settle which circuit it was";
    out.evaluations = evals; out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); pg.done = 1; say("Done"); return out;
}

std::string report(const Outcome& o) {
    std::string s; char b[512]; auto f = [&](const char* fmt, auto... a) { std::snprintf(b, sizeof b, fmt, a...); s += b; }; if (! o.error.empty()) return o.error + "\n";
    auto& p = o.profile; f("Small-signal gain %.1f dB | 5 %% distortion from %.1f dBFS | even/odd %.1f dB | intermodulation %.0f %%\nLevel curve %.2f dB per dB | recovery after a hard hit %.0f ms | attack %.1f dB | %s\n\n", p.smallGainDb, p.cleanInDb, p.evenOddDb, p.imdPercent, p.squash, p.recoveryMs, p.attackDb, p.cabinet ? "speaker cabinet included in the capture" : "no speaker cabinet in the capture");
    for (size_t i = 0; i < o.designs.size(); ++i) { auto& d = o.designs[i]; f("%zu. %s (%s)\n   error %.2f %% while fitting, %.2f %% on unheard passages (null %.1f dB); without the leftover filter %.0f %%; filter colour %.1f dB; input %.2f V at full scale\n", i + 1, d.name.c_str(), d.basis.c_str(), 100 * d.fit.esr, 100 * d.check.esr, 10 * std::log10(d.check.esr), 100 * d.check.plain, d.fit.colourDb, d.inputVolts); }
    s += "\n" + o.verdict + "\n\n"; static const char* g[] { "not determined by the sound", "roughly", "pinned down" };
    for (auto& d : o.designs) for (auto& q : d.parts) f("%-12s %-9s %-10s was %-10s %s (%s%.2f)\n", q.name.c_str(), q.what.c_str(), q.what == "knob" ? formatValue(q.value * 10).c_str() : formatValue(q.value).c_str(), q.what == "knob" ? "" : formatValue(q.reference).c_str(), g[q.grade], q.what == "knob" ? "+/-" : "x or / ", q.range);
    f("\n%ld circuit simulations in %.0f s\n", o.evaluations, o.seconds); return s;
}
}
