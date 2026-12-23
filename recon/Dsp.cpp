#include "Dsp.h"
#include <algorithm>
#include <cmath>
#include <random>
namespace gcl::recon {
static constexpr double kPi = 3.14159265358979323846;
void fft(std::vector<Cx>& a, bool inv) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
    // Twiddles are kept per thread and size; the products are written out because std::complex checks every one for NaN.
    thread_local std::vector<std::vector<Cx>> cache(40); int lg = 0; while ((size_t(1) << lg) < n) ++lg;
    auto* d = reinterpret_cast<double*>(a.data()); const double sg = inv ? -1 : 1;
    for (int q = 1; q <= lg; ++q) { const size_t len = size_t(1) << q, half = len / 2; auto& w = cache[(size_t) q]; if (w.size() != half) { w.resize(half); for (size_t k = 0; k < half; ++k) w[k] = std::polar(1.0, -2 * kPi * (double) k / (double) len); }
        const auto* t = reinterpret_cast<const double*>(w.data());
        for (size_t i = 0; i < n; i += len) { double *u = d + 2 * i, *v = u + len; for (size_t k = 0; k < half; ++k) { const double wr = t[2 * k], wi = sg * t[2 * k + 1], xr = v[2 * k] * wr - v[2 * k + 1] * wi, xi = v[2 * k] * wi + v[2 * k + 1] * wr; v[2 * k] = u[2 * k] - xr; v[2 * k + 1] = u[2 * k + 1] - xi; u[2 * k] += xr; u[2 * k + 1] += xi; } } }
    if (inv) for (auto& v : a) v /= (double) n;
}
double energy(const Signal& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < std::min(b, x.size()); ++i) e += x[i] * x[i]; return e; }
Signal delayed(const Signal& x, int d) { Signal y(x.size(), 0.0); for (size_t i = (size_t) d; i < x.size(); ++i) y[i] = x[i - (size_t) d]; return y; }
Signal fitFir(const Signal& x, const Signal& y, int taps, double ridge) {
    size_t n = 1; while (n < x.size() + (size_t) taps) n <<= 1;
    // One complex transform carries both real signals.
    std::vector<Cx> z(n); for (size_t i = 0; i < x.size(); ++i) z[i] = { x[i], y[i] }; fft(z);
    std::vector<Cx> r(n);
    for (size_t k = 0; k < n; ++k) { const Cx a = z[k], b = std::conj(z[(n - k) & (n - 1)]); const Cx X = (a + b) * .5, Y = (a - b) * Cx(0, -.5); const Cx C = std::conj(X) * Y; r[k] = Cx(std::norm(X), 0) + Cx(0, 1) * C; }
    fft(r, true);
    Signal R((size_t) taps), p((size_t) taps); for (int k = 0; k < taps; ++k) { R[(size_t) k] = r[(size_t) k].real(); p[(size_t) k] = r[(size_t) k].imag(); }
    Signal h((size_t) taps, 0.0); if (R[0] <= 0) return h; R[0] *= 1 + ridge;
    Signal a((size_t) taps, 0.0), t; a[0] = 1; double e = R[0]; h[0] = p[0] / R[0];
    for (int m = 1; m < taps; ++m) {
        double k = 0; for (int i = 0; i < m; ++i) k += a[(size_t) i] * R[(size_t) (m - i)]; k = -k / e;
        t = a; for (int i = 1; i <= m; ++i) a[(size_t) i] = t[(size_t) i] + k * t[(size_t) (m - i)];
        e *= 1 - k * k; if (e <= 0) break;
        double q = p[(size_t) m]; for (int i = 0; i < m; ++i) q -= h[(size_t) i] * R[(size_t) (m - i)]; q /= e;
        for (int i = 0; i <= m; ++i) h[(size_t) i] += q * a[(size_t) (m - i)]; }
    return h;
}
Signal convolve(const Signal& x, const Signal& h) {
    size_t n = 1; while (n < x.size() + h.size()) n <<= 1; std::vector<Cx> z(n), a(n);
    for (size_t i = 0; i < x.size(); ++i) z[i] = { x[i], i < h.size() ? h[i] : 0 };
    fft(z); for (size_t k = 0; k < n; ++k) { const Cx u = z[k], v = std::conj(z[(n - k) & (n - 1)]); a[k] = (u + v) * (u - v) * Cx(0, -.25); } fft(a, true); Signal y(x.size()); for (size_t i = 0; i < y.size(); ++i) y[i] = a[i].real(); return y;
}
double firDb(const Signal& h, double hz, double rate) { Cx s = 0; for (size_t k = 0; k < h.size(); ++k) s += h[k] * std::polar(1.0, -2 * kPi * hz * (double) k / rate); return 20 * std::log10(std::abs(s) + 1e-12); }

// ---- probes: plucked strings from a damped delay line, a sweep and shaped noise
namespace {
struct Maker {
    Probe p; std::mt19937 rng; double rate;
    Maker(double r, unsigned seed) : rng(seed), rate(r) { p.rate = r; p.x.assign((size_t) (r * .05), 0.0); }
    double rnd() { return std::uniform_real_distribution<double>(-1, 1)(rng); }
    Signal pluck(double hz, int n) {
        const double len = rate / hz; const int m = (int) len; const double frac = len - m - .5 < 0 ? len - m + .5 : len - m - .5; const int d = len - m - .5 < 0 ? m - 1 : m;
        Signal b((size_t) d + 2, 0.0), y((size_t) n); double lp = 0; for (int i = 0; i < d; ++i) { lp += .45 * (rnd() - lp); b[(size_t) i] = lp; }
        const int pick = std::max(1, (int) (d * .18)); Signal c = b; for (int i = 0; i < d; ++i) c[(size_t) i] = b[(size_t) i] - b[(size_t) ((i + d - pick) % d)];
        const double loss = std::pow(.001, 1 / (hz * 2.5)); double z = 0, ap = 0, apx = 0; const double g = (1 - frac) / (1 + frac); int at = 0;
        for (int i = 0; i < n; ++i) { const double s = c[(size_t) at]; y[(size_t) i] = s; const double f = loss * (.5 * s + .5 * z); z = s; const double o = g * f + apx - g * ap; apx = f; ap = o; c[(size_t) at] = o; at = (at + 1) % d; }
        return y; }
    void add(Signal s, double peak) { double m = 1e-9; for (double v : s) m = std::max(m, std::abs(v)); const int n = (int) s.size(), f = (int) (rate * .003); for (int i = 0; i < n; ++i) s[(size_t) i] *= peak / m * std::min({ 1.0, (i + 1) / (double) f, (n - i) / (double) f }); p.parts.push_back({ (int) p.x.size(), (int) p.x.size() + n }); p.x.insert(p.x.end(), s.begin(), s.end()); }
    void notes(std::vector<double> midi, double secs, double peak) { Signal s((size_t) (secs * rate), 0.0); for (double m : midi) { auto y = pluck(440 * std::pow(2, (m - 69) / 12), (int) s.size()); for (size_t i = 0; i < s.size(); ++i) s[i] += y[i]; } add(s, peak); }
    void sweep(double a, double b, double secs, double peak) { Signal s((size_t) (secs * rate)); double ph = 0; for (size_t i = 0; i < s.size(); ++i) { s[i] = std::sin(ph); ph += 2 * kPi * a * std::pow(b / a, (double) i / (double) s.size()) / rate; } add(s, peak); }
    void noise(double secs, double peak) { Signal s((size_t) (secs * rate)); double lp = 0, hp = 0; for (auto& v : s) { lp += .25 * (rnd() - lp); hp += .01 * (lp - hp); v = lp - hp; } add(s, peak); }
};
}
Probe fittingProbe(double r) {
    Maker m(r, 11);
    m.notes({ 40 }, .22, .5); m.notes({ 40, 47, 52 }, .24, .8); m.notes({ 64 }, .16, .3); m.notes({ 45, 52, 57, 61 }, .22, .08); m.sweep(70, 9000, .2, .2); m.noise(.14, .15); m.noise(.14, .02); m.notes({ 57 }, .16, .02); m.sweep(70, 9000, .14, .004); m.notes({ 38, 45 }, .2, 1.0); m.notes({ 69 }, .14, .1);
    return m.p;
}
Probe quickProbe(double r) {
    Maker m(r, 23);
    m.notes({ 40, 47, 52 }, .2, .7); m.notes({ 57 }, .12, .25); m.sweep(80, 8000, .16, .15); m.noise(.12, .1); m.notes({ 45, 52 }, .14, .06); m.noise(.12, .012); m.sweep(80, 8000, .12, .004); return m.p;
}
Probe checkingProbe(double r) {
    Maker m(r, 97);
    m.notes({ 43, 50, 55 }, .5, .6); m.notes({ 59 }, .35, .4); m.notes({ 41, 48, 53, 57, 60 }, .5, .12); m.notes({ 36, 43 }, .45, .9); m.notes({ 72, 76 }, .3, .25); m.notes({ 50 }, .35, .03); m.notes({ 47, 52, 55, 59 }, .5, .3); m.notes({ 66 }, .3, .008);
    return m.p;
}
}
