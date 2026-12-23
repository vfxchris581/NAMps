#include "Capture.h"
#include "Resampler.h"
#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include <mutex>
namespace gcl::recon {
BlackBox openCapture(const std::string& text, std::string& error) {
    try {
        auto j = nlohmann::json::parse(text); nam::DspLoadOptions o; o.prewarm = false; std::shared_ptr<nam::DSP> d = nam::get_dsp(j, o);
        if (! d) { error = "That is not a NAM capture this version can play."; return {}; }
        if (d->NumInputChannels() != 1 || d->NumOutputChannels() != 1) { error = "Only mono NAM captures are supported."; return {}; }
        auto lock = std::make_shared<std::mutex>();
        return [d, lock](const Signal& x, double rate) { const std::lock_guard l(*lock); double own = d->GetExpectedSampleRate(); if (own <= 0) own = 48000; const int B = 512;
            d->Reset(own, B * 8); d->prewarm(); Signal y(x.size(), 0.0);
            if (std::abs(own - rate) < 1) { std::vector<double> in = x; for (size_t i = 0; i < x.size(); i += (size_t) B) { double *a[1] { &in[i] }, *b[1] { &y[i] }; d->process(a, b, (int) std::min<size_t>((size_t) B, x.size() - i)); } return y; }
            RateBridge r; r.prepare(rate, own, B); const size_t lat = (size_t) r.latency(); Signal in = x; in.resize(x.size() + lat + (size_t) B, 0.0); Signal z(in.size(), 0.0);
            for (size_t i = 0; i + (size_t) B <= in.size(); i += (size_t) B) r.process(&in[i], &z[i], B, [&](double* a, double* b, int m) { double *p[1] { a }, *q[1] { b }; d->process(p, q, m); });
            std::copy(z.begin() + (long) lat, z.begin() + (long) (lat + x.size()), y.begin()); return y; };
    } catch (const std::exception& e) { error = std::string("That NAM file could not be loaded: ") + e.what(); return {}; }
}
}
