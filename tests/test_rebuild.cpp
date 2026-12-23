// The capture-to-circuit engine against amplifiers whose circuit is known.
#include "Rebuild.h"
#include "Library.h"
#include <cmath>
#include <iostream>
#include <random>
using namespace gcl; using namespace gcl::recon;
static int bad = 0;
#define CHECK(c, m) do { if (! (c)) { ++bad; std::cout << "FAIL " << __LINE__ << ": " << m << std::endl; } } while (0)
static Circuit lib(const char* n) { for (auto& l : library()) if (l.name.find(n) != l.name.npos) return l.make(); std::abort(); }
int main() {
    { std::mt19937 g(1); std::normal_distribution<double> d; Signal x(20000), h(64); for (auto& v : x) v = d(g); for (size_t i = 0; i < 64; ++i) h[i] = d(g) * std::exp(-.1 * (double) i); const auto k = fitFir(x, convolve(x, h), 64, 1e-12); double e = 0; for (size_t i = 0; i < 64; ++i) e = std::max(e, std::abs(k[i] - h[i])); CHECK(e < 2e-3, "filter recovery " << e); /* the record ends abruptly, which costs a little evidence */ }
    { const auto P = quickProbe(48000); Signal y = P.x; for (auto& v : y) v *= -.3; const auto m = compare(P.x, y, P, 128); CHECK(m.esr < 1e-4 && m.plain < 1e-3 && m.colourDb < .1, "a polarity flip and a level change are not errors: " << m.esr << " " << m.plain << " " << m.colourDb); for (auto& v : y) v = std::tanh(20 * v); CHECK(compare(P.x, y, P, 128).esr > .05, "distortion is an error"); }
    { const auto p = measure([](const Signal& x, double) { Signal y = x; for (auto& v : y) v = std::tanh(10 * v); return y; }, 48000); CHECK(std::abs(p.smallGainDb - 20) < .3, "small-signal gain " << p.smallGainDb); CHECK(p.evenOddDb < -60, "a symmetrical clipper has odd harmonics only"); CHECK(! p.cabinet, "no cabinet"); CHECK(p.cleanInDb > -25 && p.cleanInDb < -15, "5 % distortion at " << p.cleanInDb); }
    for (auto s : { CascadeSpec { 2, 0, false, 1 }, { 3, 3, true, 2 }, { 4, 2, true, 2 } }) { const auto c = cascadePreamp(s); const auto P = quickProbe(48000); const auto y = play({ c }, P.x, 48000, 1); CHECK(energy(y) > 1e-3, c.name); }
    // A pedal with its knobs turned, hidden behind the same interface a capture has
    auto c = lib("MXR"); for (auto& p : c.parts) if (p.kind == Kind::Pot) p.params["pos"] = p.name == "Distortion" || p.name == "Drive" ? .35 : .6; const BlackBox box = [c](const Signal& x, double r) { return play({ c }, x, r, 2); };
    Options o; o.amps = false; o.pedals = true; o.effort = .2; Progress g; const auto r = rebuild(box, o, g); std::cout << report(r); CHECK(r.error.empty() && ! r.designs.empty(), r.error); if (! r.designs.empty()) { CHECK(r.designs[0].name.find("MXR") != std::string::npos, "found " << r.designs[0].name); CHECK(r.designs[0].check.esr < .05, "error " << r.designs[0].check.esr); }
    { Progress s; s.cancel = true; CHECK(! rebuild(box, o, s).error.empty(), "stops when asked"); }
    std::cout << (bad ? "rebuild tests FAILED" : "rebuild tests passed") << std::endl; return bad != 0;
}
