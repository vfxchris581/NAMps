// High-gain and crunch amplifiers. Included by Library.cpp, inside its anonymous namespace.
//
// Every circuit says in its notes where its values come from:
//   "Published values"  a public analysis or schematic gives most of them
//   "Partly published"  the structure and the parts named in the notes are published, the rest is representative
//   "Own design"        no public source was used; the circuit only aims at a style
struct Amp {        // lays a cascade out from left to right; `at` is the net the signal is on
    B b; int x = 10, n = 0; std::string at = "g1"; const char* tube = "12AX7";
    Amp(const char* name, const char* notes, double ht, double stopper = 68e3) : b(name, notes) { b.V(ht, 1000, 4, 8, "B1"); b.C(47e-6, 8, 8, 1, "B1", "0"); b.in(0, 20, "in"); b.R(1e6, 2, 20, 1, "in", "0"); b.R(stopper, 4, 20, 0, "in", "g1"); }
    std::string net(const char* k) { return k + std::to_string(++n); }
    void gain(double rp, double rk, double ck, double plateCap = 0) { const auto p = net("p"), k = net("k"); b.stage(tube, x, at, p, k, "B1", rp, rk, ck); if (plateCap > 0) b.C(plateCap, x + 5, 12, 1, "B1", p); at = p; x += 4; }
    void cap(double v) { const auto o = net("c"); b.C(v, x, 18, 0, at, o); at = o; x += 5; }
    void series(double r, double bypass = 0) { const auto o = net("s"); b.R(r, x, 18, 0, at, o); if (bypass > 0) b.C(bypass, x, 15, 0, at, o); at = o; x += 4; }
    void shunt(double r) { b.R(r, x, 22, 1, at, "0"); x += 4; }
    void shuntCap(double v) { b.C(v, x, 24, 1, at, "0"); x += 3; }
    void pot(const char* name, double v, double pos, double bright = 0) { const auto o = net("w"); x += 2; b.pot(name, v, pos, "Audio", x, 24, 3, "0", o, at); if (bright > 0) b.C(bright, x, 16, 0, at, o); at = o; x += 6; }
    void follower(double rk = 100e3) { const auto o = net("f"); x += 4; b.tri(tube, x, 16, "B1", at, o); b.R(rk, x + 2, 24, 1, o, "0"); at = o; x += 6; }
    void stack(double ct, double slope, double cb, double cm, double tr, double ba, double mid, double t, double lo, double m) { b.stack(x, at, "to", ct, slope, cb, cm, tr, ba, mid, true, t, lo, m); at = "to"; x += 18; }
    Circuit finish(const char* master, double pos, double v = 1e6) { b.pot(master, v, pos, "Audio", x + 2, 24, 3, "0", "out", at); b.out(x + 8, 22, "out", 20); return b.done(); }
};

// ---------------------------------------------------------------- high gain
Circuit rectifier(bool red) {
    Amp a(red ? "American rectifier preamp, red channel (Dual Rectifier-style)" : "American rectifier preamp, orange channel (Dual Rectifier-style)", red ? "Four gain stages with a 39k cold clipper, cathode follower and a thick, late-voiced tone stack, in the style of the red channel of the Mesa/Boogie Dual Rectifier. Presence is a treble shunt after the stack, as in the Modern mode. Published values; relay switching left out."
        : "The orange channel of the Dual Rectifier style: the same four stages with less treble into the gain control and a softer tone stack. Published values; relay switching left out.", 405);
    a.gain(220e3, 1.8e3, 1e-6); a.cap(20e-9); a.series(680e3, red ? 2e-9 : 82e-12); a.shunt(2.2e6); a.pot("Gain", 1e6, .6, 1e-9); a.series(470e3); a.shuntCap(20e-12);
    a.gain(100e3, 1.8e3, 1e-6); a.cap(20e-9); a.series(470e3); a.shunt(1e6); a.gain(100e3, 39e3, 0, 1e-9); a.cap(20e-9); a.shunt(330e3); a.series(220e3);
    a.gain(220e3, 1.8e3, 1e-6); a.follower(); a.stack(red ? 680e-12 : 500e-12, 47e3, 20e-9, 20e-9, 220e3, 1e6, 25e3, .55, .4, .5);
    a.b.R(22e3, a.x, 22, 1, "to", "pr1"); a.b.C(3e-9, a.x, 27, 1, "pr1", "pr2"); if (red) a.b.pot("Presence", 25e3, .5, "Linear", a.x + 4, 32, 3, "0", "0", "pr2"); else a.b.R(100e3, a.x, 32, 1, "pr2", "0"); a.x += 10;
    return a.finish("Master", .4);
}
Circuit sloLead() {
    Amp a("American super lead preamp (SLO-style)", "Overdrive channel in the style of the Soldano SLO-100, the ancestor of most modern lead channels: treble peaker in front of the gain control, 39k cold clipper with a 1n plate bypass, 220k grid stopper. Published values; the effects loop is left out.", 400);
    a.gain(220e3, 1.8e3, 1e-6); a.cap(20e-9); a.series(470e3, 2e-9); a.pot("Gain", 500e3, .6, 1e-9); a.series(470e3); a.gain(100e3, 1.8e3, 1e-6); a.cap(20e-9); a.series(470e3); a.shunt(1e6);
    a.gain(100e3, 39e3, 0, 1e-9); a.cap(20e-9); a.shunt(330e3); a.series(220e3); a.gain(220e3, 1.8e3, 1e-6); a.follower(); a.stack(470e-12, 47e3, 20e-9, 20e-9, 220e3, 1e6, 25e3, .55, .45, .55); return a.finish("Master", .4);
}
Circuit blockLetter(bool lead) {
    Amp a(lead ? "American block-letter lead preamp (5150-style)" : "American block-letter rhythm preamp (5150-style)", lead ? "Six triodes in a row in the style of the Peavey 5150 and 6505 lead channel: 39k cold clipper as the third stage, a 1M/100k divider behind the fourth, and a unity-gain feedback stage instead of a cathode follower driving the 47k stack. Partly published: those parts, the 470k/2.2n treble peaker and the 33k load are; the other cathode and plate resistors are representative. The 1n capacitor across the plate of the cold clipper was inferred by comparing with captures of real amps, which cannot be matched without it."
        : "The rhythm channel in the same style. It runs through every stage of the lead channel with less level into the first gain control and no treble peaker, which gives a thick crunch. Partly published, see the lead channel; the input attenuator is representative.", 390);
    a.gain(220e3, 1.8e3, 1e-6); a.cap(22e-9); if (lead) a.series(470e3, 2.2e-9); else a.series(1e6); a.pot(lead ? "Pre gain" : "Rhythm gain", lead ? 1e6 : 250e3, .55, lead ? 1e-9 : 470e-12); a.series(470e3);
    a.gain(100e3, 1.8e3, lead ? 1e-6 : 0); a.cap(22e-9); a.series(470e3); a.shunt(1e6); a.gain(100e3, 39e3, 0, 1e-9); a.cap(22e-9); a.shunt(330e3); a.series(220e3); a.gain(100e3, 1.8e3, 1e-6); a.cap(22e-9); a.series(1e6); a.shunt(100e3);
    a.gain(100e3, 1.8e3, 1e-6); a.cap(22e-9); a.shunt(1e6); a.series(1e6); { const auto g = a.at; a.gain(100e3, 1.8e3, 0); a.b.C(22e-9, a.x + 1, 9, 0, a.at, "fb"); a.b.R(1e6, a.x - 6, 9, 2, "fb", g); } a.x += 4; a.cap(100e-9); a.shunt(33e3);
    a.stack(470e-12, 47e3, 20e-9, 20e-9, 250e3, 1e6, 25e3, .6, .45, .4); return a.finish("Post gain", .5);
}
Circuit markLead() {
    Amp a("American cascading lead preamp (Mark IIC+-style)", "Lead mode in the style of the Mesa/Boogie Mark IIC+: the tone stack comes before the distortion, so Treble works as a gain control and Bass belongs low. Follow it with the five-band graphic EQ for the famous scooped sound. Partly published: 150k first plate, 82k and 274k lead stages with 1.5k/2.2u and 3.3k cathodes, 1M lead drive; the rest is representative.", 400, 33e3);
    a.gain(150e3, 1.5e3, 22e-6); a.stack(250e-12, 150e3, 100e-9, 47e-9, 250e3, 250e3, 10e3, .7, .2, .45); a.pot("Volume", 1e6, .65, 180e-12); a.gain(100e3, 1.5e3, 22e-6); a.cap(22e-9); a.series(680e3, 47e-12); a.pot("Lead drive", 1e6, .6); a.series(220e3);
    a.gain(82e3, 1.5e3, 2.2e-6); a.cap(22e-9); a.series(270e3, 250e-12); a.shunt(68e3); a.gain(274e3, 3.3e3, .22e-6); a.cap(47e-9); a.series(220e3, 250e-12); a.pot("Lead master", 250e3, .5); a.gain(100e3, 1.5e3, .47e-6); a.cap(100e-9); return a.finish("Master", .4);
}
Circuit ecstasy() {
    Amp a("European tight lead preamp (Ecstasy-style)", "Four gain stages with small 2.2n coupling caps that keep the lows tight, in the style of the red channel of the Bogner Ecstasy. Structure setting M puts a second cathode resistor and capacitor across the second stage. Partly published: plates, cathodes, plate capacitors, coupling caps and stack are; the dividers between stages are representative.", 380);
    a.gain(100e3, 820, .68e-6); a.cap(2.2e-9); a.pot("Gain", 1e6, .65, 470e-12); a.gain(100e3, 4.7e3, 0, 1e-9); { const std::string k = "k" + std::to_string(a.n); a.b.put(Kind::Switch, "Structure M", "", a.x + 5, 26, 1, { k, "km" }, { { "pos", 1 } }); a.b.R(4.7e3, a.x + 5, 31, 1, "km", "0"); a.b.C(1.5e-6, a.x + 9, 31, 1, "km", "0"); } a.cap(2.2e-9); a.x += 4; a.series(470e3, 470e-12); a.shunt(1e6);
    a.gain(100e3, 10e3, 0, 470e-12); a.cap(22e-9); a.series(470e3, 470e-12); a.shunt(470e3); a.gain(100e3, 1e3, .68e-6); a.follower(); a.stack(470e-12, 33e3, 22e-9, 22e-9, 250e3, 1e6, 25e3, .6, .5, .5); return a.finish("Master", .45);
}
Circuit hotRod() {
    Amp a("Hot-rodded British preamp, extra gain stage (BE-style)", "A 2203-type preamp with one more tube stage in front of the cold clipper and small bypass caps to keep the lows out of the distortion: the recipe behind the Friedman BE/HBE and other modified British amps. Partly published: 2.7k/0.68u and 10k cold stages, 33k stack; the added stage and the dividers are representative.", 340);
    a.gain(100e3, 2.7e3, .68e-6); a.cap(2.2e-9); a.pot("Gain", 1e6, .65, 470e-12); a.gain(100e3, 2.7e3, .68e-6); a.cap(22e-9); a.series(470e3, 470e-12); a.shunt(470e3); a.gain(100e3, 10e3, 0); a.cap(22e-9); a.series(470e3, 470e-12); a.shunt(470e3); a.gain(100e3, 820, .68e-6);
    a.follower(); a.stack(470e-12, 33e3, 22e-9, 22e-9, 220e3, 1e6, 25e3, .6, .45, .6); return a.finish("Master", .4);
}
Circuit clippedMaster() {
    Amp a("Hot-rodded British preamp, clipping master (Jose-style)", "The late-seventies Los Angeles modification: a cascaded British preamp whose signal is clipped by back-to-back 12 V zeners at the master volume, so it distorts at any level. Remove the zeners to hear the plain preamp. Own design after the well-known principle.", 330);
    a.gain(100e3, 2.7e3, .68e-6); a.cap(22e-9); a.pot("Gain", 1e6, .7, 1e-9); a.gain(100e3, 2.7e3, .68e-6); a.cap(22e-9); a.series(470e3, 470e-12); a.shunt(470e3); a.gain(100e3, 820, .68e-6); a.follower(); a.stack(470e-12, 33e3, 22e-9, 22e-9, 220e3, 1e6, 25e3, .6, .5, .6);
    a.b.D("Zener 12V", a.x + 1, 22, 1, "zz", "to"); a.b.D("Zener 12V", a.x + 1, 28, 3, "0", "zz"); a.x += 5; return a.finish("Master", .5);
}
Circuit dualLead() {
    Amp a("British two-stage lead preamp (DSL Ultra-style)", "The ultra-gain channel idea of the Marshall JCM2000 DSL: a 2203-type preamp with an additional stage that is only used for lead, five triodes including the cathode follower. The structure and the 1u bypass of the added stage are published; the other values are representative.", 330);
    a.gain(100e3, 2.7e3, .68e-6); a.cap(22e-9); a.series(470e3, 470e-12); a.shunt(470e3); a.gain(100e3, 2.2e3, 1e-6); a.cap(4.7e-9); a.pot("Gain", 1e6, .6, 470e-12); a.gain(100e3, 10e3, 0); a.cap(22e-9); a.series(470e3, 470e-12); a.shunt(470e3); a.gain(100e3, 820, .68e-6);
    a.follower(); a.stack(470e-12, 33e3, 22e-9, 22e-9, 220e3, 1e6, 25e3, .55, .5, .55); return a.finish("Volume", .4);
}
Circuit european() {
    Amp a("Modern European lead preamp", "A dry, dense and very controlled lead channel in the spirit of large German four-channel amps. Lows are trimmed before every distorting stage and put back by the tone stack. Own design: no schematic of a particular amp was used.", 400);
    a.gain(100e3, 2.7e3, .68e-6); a.cap(4.7e-9); a.pot("Gain", 1e6, .6, 680e-12); a.gain(100e3, 1.8e3, .47e-6); a.cap(4.7e-9); a.series(470e3, 330e-12); a.shunt(330e3); a.gain(150e3, 4.7e3, 0, 470e-12); a.cap(10e-9); a.series(470e3); a.shunt(330e3); a.gain(100e3, 10e3, 0, 470e-12); a.cap(22e-9); a.series(330e3); a.shunt(330e3); a.gain(100e3, 1.5e3, 1e-6);
    a.follower(); a.stack(330e-12, 39e3, 47e-9, 22e-9, 250e3, 1e6, 25e3, .55, .5, .55); return a.finish("Volume", .4);
}
Circuit tightMetal() {
    Amp a("Modern tight metal preamp", "Made for drop tunings. The Tight control thins the lows between the first and second tube, so palm mutes stay separate at any gain, and a 39k cold clipper gives the grind. Own design.", 400);
    a.gain(220e3, 1.8e3, 1e-6); a.cap(2.2e-9); { const auto o = a.net("t"); a.b.pot("Tight", 1e6, .5, "Linear", a.x + 2, 30, 3, "tr", "tr", a.at); a.b.R(47e3, a.x + 7, 32, 1, "tr", "0"); (void) o; } a.x += 8; a.series(220e3, 1e-9); a.pot("Gain", 1e6, .6, 1e-9);
    a.gain(100e3, 1.8e3, 1e-6); a.cap(10e-9); a.series(470e3, 220e-12); a.shunt(1e6); a.gain(100e3, 39e3, 0, 470e-12); a.cap(22e-9); a.series(220e3); a.shunt(470e3); a.gain(220e3, 1.8e3, 1e-6); a.follower();
    a.stack(560e-12, 47e3, 22e-9, 22e-9, 250e3, 1e6, 25e3, .55, .5, .45); return a.finish("Master", .4);
}
// ---------------------------------------------------------------- crunch
Circuit sloCrunch() {
    Amp a("American crunch preamp (SLO-style)", "The crunch side of the SLO-style amp: it skips the cold clipper and drops most of the level in front of the last stage, so the grit is open and dynamic. Published values except the second stage, which is taken to equal the first with a 100k plate.", 400);
    a.gain(220e3, 1.8e3, 1e-6); a.cap(20e-9); a.series(470e3); a.pot("Gain", 500e3, .7); a.gain(100e3, 1.8e3, 1e-6); a.cap(20e-9); a.series(2.2e6, 120e-12); a.shunt(330e3); a.series(220e3); a.gain(220e3, 1.8e3, 1e-6); a.follower(); a.stack(470e-12, 47e3, 20e-9, 20e-9, 220e3, 1e6, 25e3, .55, .45, .6); return a.finish("Master", .5);
}
Circuit jtm45() {
    Amp a("British early crunch preamp (JTM45-style)", "Warm and round, in the style of the first Marshall, itself descended from the tweed Fender Bassman: a warm-biased first stage, 270k mixing resistors, 56k slope. The shared 820 ohm cathode of the two channels appears here as its one-channel equivalent. Published values.", 300);
    a.gain(100e3, 1.64e3, 125e-6); a.cap(22e-9); a.pot("Volume", 1e6, .7, 100e-12); a.series(270e3); a.shunt(270e3); a.gain(100e3, 820, 0); a.follower(); a.stack(250e-12, 56e3, 22e-9, 22e-9, 250e3, 1e6, 25e3, .6, .4, .6); a.b.R(1e6, a.x, 22, 1, "to", "0"); a.b.out(a.x + 6, 18, "to", 20); return a.b.done();
}
Circuit plexi(bool jumpered) {
    Amp a(jumpered ? "British plexi preamp, jumpered channels (Super Lead-style)" : "British plexi preamp, bright channel (Super Lead-style)", jumpered ? "Both channels of a late-sixties Marshall Super Lead linked by a cable, each with its own volume: the bright channel cuts, the normal channel fills in. Published values."
        : "The bright channel of a late-sixties Marshall 1959 or 1987: 2.7k/0.68u first stage, 2.2n coupling, 470k mixing resistors with a treble peaker, no master volume. It distorts when the power amp does. Published values.", 320);
    if (jumpered) { a.b.R(68e3, 4, 50, 0, "in", "gn"); a.b.tri("12AX7", 10, 50, "pn", "gn", "kn"); a.b.R(100e3, 12, 42, 1, "B1", "pn"); a.b.R(820, 12, 54, 1, "kn", "0"); a.b.C(330e-6, 15, 54, 1, "kn", "0"); a.b.C(22e-9, 14, 48, 0, "pn", "cn"); a.b.pot("Normal volume", 1e6, .6, "Audio", 21, 54, 3, "0", "wn", "cn"); a.b.R(470e3, 27, 48, 0, "wn", "mix"); }
    a.gain(100e3, 2.7e3, .68e-6); a.cap(2.2e-9); a.pot(jumpered ? "Bright volume" : "Volume", 1e6, .75, 4.7e-9); a.b.R(470e3, a.x, 18, 0, a.at, "mix"); a.b.C(470e-12, a.x, 15, 0, a.at, "mix"); a.at = "mix"; a.x += 4; if (! jumpered) a.shunt(470e3); else a.x += 4;
    a.gain(100e3, 820, .68e-6); a.follower(); a.stack(500e-12, 33e3, 22e-9, 22e-9, 220e3, 1e6, 25e3, .6, .45, .65); a.b.R(1e6, a.x, 22, 1, "to", "0"); a.b.out(a.x + 6, 18, "to", 20); return a.b.done();
}
Circuit jubilee() {
    Amp a("British diode-clipped lead preamp (Silver Jubilee-style)", "Smooth, dark and singing, in the style of the Marshall 2555: LEDs in series with silicon diodes clip the signal between the second and third tube. The clipping network, 47k feed and 220k load are published; the surrounding stages follow the 2203.", 320);
    a.gain(100e3, 2.7e3, .68e-6); a.cap(22e-9); a.pot("Input gain", 1e6, .6, 470e-12); a.gain(100e3, 1.8e3, .68e-6); a.cap(22e-9); a.series(47e3); const auto c = a.at; const int x = a.x + 1; a.b.D("Red LED", x, 22, 1, c, "da"); a.b.D("1N4007", x, 28, 1, "da", "0"); a.b.D("Red LED", x + 5, 22, 3, "db", c); a.b.D("1N4007", x + 5, 28, 3, "0", "db"); a.x += 11; a.shunt(220e3);
    a.pot("Lead master", 1e6, .6); a.gain(100e3, 820, .68e-6); a.follower(); a.stack(470e-12, 33e3, 22e-9, 22e-9, 220e3, 1e6, 25e3, .6, .5, .6); return a.finish("Output master", .5);
}
Circuit tweed() {
    Amp a("American tweed crunch preamp (5E3-style)", "Raw fifties breakup in the style of the tweed Fender Deluxe 5E3: a 12AY7 first stage, large coupling caps, a volume control wired backwards and one tone control that interacts with it. The shared cathode appears as its one-channel equivalent. Published values; the original drives a cathodyne phase inverter.", 250);
    a.tube = "12AY7"; a.gain(100e3, 1.64e3, 12.5e-6); a.tube = "12AX7"; a.cap(100e-9); a.x += 2; a.b.pot("Volume", 1e6, .75, "Audio", a.x, 24, 3, "0", a.at, "gr"); a.b.C(500e-12, a.x, 14, 0, a.at, "tb"); a.b.pot("Tone", 1e6, .6, "Linear", a.x + 7, 24, 3, "tc", "gr", "tb"); a.b.C(4.7e-9, a.x + 7, 31, 1, "tc", "0"); a.at = "gr"; a.x += 15;
    a.gain(100e3, 1.5e3, 25e-6); a.cap(22e-9); a.shunt(1e6); a.b.out(a.x + 2, 18, a.at, 20); return a.b.done();
}
// ---------------------------------------------------------------- power amps
Circuit superLead100() { return pushPull("British 100 W power amp (4x EL34)", "The classic stadium output stage in the style of the 100 W Marshall heads: stiffer and louder than the pair of EL34s in the smaller one, with presence in the feedback loop. Published values.", "12AX7", "EL34", 2, 470, 41, 10e3, 470, 82e3, 100e3, 22e-9, 1700, 16, 100, 47e3, 5e3, 0, false, 10e3); }
Circuit rectModern() { return pushPull("American 100 W power amp without feedback (Rectifier Modern-style)", "Four 6L6 tubes with the global feedback disconnected, as the Modern mode of the Dual Rectifier does: loud, loose and in your face, with the speaker resonance left undamped. Published phase inverter and coupling values.", "12AX7", "6L6", 2, 460, 47, 14.7e3, 470, 82e3, 90e3, 47e-9, 1900, 8, 100, 0, 0, 0, false, 10e3); }
Circuit rectVintage() { return pushPull("American 100 W power amp with tube-rectifier sag (Rectifier Vintage-style)", "The same four 6L6 output stage with 47k feedback, presence and the soft supply of two 5U4 rectifiers, modelled as source resistance: tighter in the lows, spongier under the fingers. Published phase inverter, feedback and coupling values.", "12AX7", "6L6", 2, 450, 46, 10e3, 470, 82e3, 90e3, 47e-9, 1900, 8, 100, 47e3, 4.7e3, 0, false, 10e3, 0, 180); }
Circuit blockPower() { return pushPull("American 120 watt power amp, cold bias (5150-style)", "Four 6L6 tubes biased cold, with Presence and Resonance in the feedback loop, in the style of the Peavey 5150 and 6505. Resonance lets the speaker boom at its own frequency. Partly published: the phase inverter tail is; the feedback parts are representative.", "12AX7", "6L6", 2, 490, 55, 10e3, 470, 82e3, 100e3, 22e-9, 1900, 8, 120, 39e3, 4.7e3, 0, false, 10e3, 1e6); }
Circuit resonantBritish() { return pushPull("British 100 watt power amp with resonance (BE-style)", "Four EL34 tubes with Presence and a Resonance control across a 4.7n capacitor in the feedback loop, as fitted to many modified British amps. 47k feedback and 4.7n are published; the control replaces a fixed 220k.", "12AX7", "EL34", 2, 470, 41, 10e3, 470, 82e3, 100e3, 22e-9, 1700, 16, 100, 47e3, 5e3, 0, false, 10e3, 1e6); }
Circuit kt66() { return pushPull("British 35 watt power amp (2x KT66)", "Round and bouncy, in the style of the Marshall JTM45: a pair of KT66 tubes, a GZ34-type soft supply and 27k feedback. Representative values.", "12AX7", "KT66", 1, 430, 42, 10e3, 470, 82e3, 100e3, 100e-9, 6600, 16, 35, 27e3, 5e3, 0, false, 10e3, 0, 150); }
Circuit el84pair() { return pushPull("British 18 watt power amp (2x EL84)", "A small cathode-biased pair of EL84 tubes with no feedback, in the style of the 18 W British combos. Easy to push into sweet power-tube crunch. Representative values.", "12AX7", "EL84", 1, 320, 0, 47e3, 1.2e3, 100e3, 100e3, 22e-9, 8000, 16, 18, 0, 0, 170, false, 22e3); }
