// Finds a real circuit that behaves like a recorded amplifier.
//
// The capture is a black box: it can be played, not opened. Each candidate is an ordinary editable schematic run by
// the same solver as everything else in this program. Candidates from the reference library and from general design
// rules compete; the best ones get a power amp or a boost pedal tried on them, and finally their part values adjusted.
//
// What sound alone can and cannot tell: everything linear after the last distorting stage (tone stack behind the
// distortion, speaker, microphone, EQ) looks the same from outside. A single short filter absorbs that remainder, its
// size is reported, and every part gets a measured confidence instead of a claim.
#pragma once
#include "Dsp.h"
#include "Circuit.h"
#include <atomic>
#include <string>
namespace gcl::recon {
using BlackBox = std::function<Signal(const Signal&, double rate)>;      // plays a signal through the capture
using Stages = std::vector<Circuit>;                                     // in playing order, volts passed from one to the next

// Plays full-scale samples through circuits; volts at the last output jack. Empty when a circuit cannot be solved.
Signal play(const Stages&, const Signal& x, double rate, int oversampleLog2);

struct Tone { double hz, peak; std::vector<double> db; double thd; };    // db[k]: harmonic k+1, dB relative to full scale
struct Profile {
    std::vector<double> hz, smallDb;                                     // small-signal response
    std::vector<double> inDb, outDb;                                     // level curve at 220 Hz, RMS
    std::vector<Tone> tones;
    double smallGainDb = 0, cleanInDb = 0;                               // cleanInDb: input level where THD passes 5 % at 220 Hz
    double evenOddDb = 0, imdPercent = 0, squash = 0;                    // squash: output dB per input dB around playing level
    double recoveryMs = 0, attackDb = 0;                                 // blocking distortion after a hard hit; burst onset against its sustain
    bool cabinet = false; double topRollDb = 0;                          // response at 6.5-12 kHz against its peak at 2-5 kHz
};
Profile measure(const BlackBox&, double rate);

struct Match { double esr = 1, plain = 1, colourDb = 0, delay = 0; Signal fir; std::vector<double> parts; };   // esr: error with the residual filter; plain: with level and delay only
Match compare(const Signal& model, const Signal& target, const Probe&, int taps, bool withPlain = true, std::vector<float>* residual = nullptr);   // residual: weighted error signal, for least squares

struct PartReport { int stage, uid; std::string name, what; double value, reference, range; int grade; };
// range: how far the part can move while everything else re-adjusts to hide it and the match stays practically as good. A factor for
// parts, a share of the travel for knobs. grade 2 pinned down, 1 roughly, 0 not determined by the sound
struct Design {
    std::string name, basis; Stages stages; Match fit, check;            // check: on passages never used for fitting
    double inputVolts = 1; std::vector<PartReport> parts;
    Profile profile; std::vector<float> wave;                            // measured exactly like the capture; wave: 60 ms of an unheard passage
};
struct Options { bool amps = true, pedals = false, generated = true, powerAmps = true, boosts = true; double effort = 1; int threads = 0; std::string only; };      // only: consider just the designs whose name contains this
struct Progress { std::atomic<float> done { 0 }; std::atomic<bool> cancel { false }; std::function<void(const std::string&)> say; };
struct Outcome { std::vector<Design> designs; Profile profile; double lead = 0; std::string verdict, error; std::vector<float> wave; long evaluations = 0; double seconds = 0; };
Outcome rebuild(const BlackBox&, const Options&, Progress&);
std::string report(const Outcome&);                                      // plain text
}
