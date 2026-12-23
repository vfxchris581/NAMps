// Small numerical toolbox for offline analysis: FFT, Toeplitz least squares, synthetic guitar probes.
#pragma once
#include <complex>
#include <cstdint>
#include <functional>
#include <vector>
namespace gcl::recon {
using Signal = std::vector<double>;
using Cx = std::complex<double>;
void fft(std::vector<Cx>&, bool inverse = false);              // power-of-two length
// The causal FIR h that minimises |y - h * x|^2, with a little ridge. Exact normal equations, solved by Levinson.
Signal fitFir(const Signal& x, const Signal& y, int taps, double ridge = 1e-6);
Signal convolve(const Signal& x, const Signal& h);             // same length as x
Signal delayed(const Signal& x, int samples);
double energy(const Signal&, size_t from = 0, size_t to = SIZE_MAX);
double firDb(const Signal& h, double hz, double rate);

// A probe is a run of short passages at different levels. Errors are weighed per passage, so a quiet clean
// phrase counts as much as a loud one.
struct Probe { Signal x; std::vector<std::pair<int, int>> parts; double rate = 48000; };
Probe fittingProbe(double rate);
Probe quickProbe(double rate);                                 // a shorter one for the first rounds
Probe checkingProbe(double rate);                              // other notes and levels: never used while fitting
}
