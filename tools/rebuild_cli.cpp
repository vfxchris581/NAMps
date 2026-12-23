// Command-line reverse engineering: rebuild_cli measure|rebuild <file.nam> [effort] [amps|pedals|all] [output prefix]
#include "Capture.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace gcl::recon;
int main(int n, char** a) {
    if (n < 3) { std::puts("rebuild_cli measure <file.nam>\nrebuild_cli rebuild <file.nam> [effort 0.2-4] [amps|pedals|all] [output prefix] [design name]"); return 1; }
    std::ifstream f(a[2]); std::stringstream s; s << f.rdbuf(); std::string err; auto box = openCapture(s.str(), err); if (! box) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    if (std::string(a[1]) == "measure") { const auto p = measure(box, 48000); std::printf("gain %.1f dB, 5%% THD at %.1f dBFS, even/odd %.1f dB, IMD %.0f%%, slope %.2f, recovery %.0f ms, cabinet %d (%.0f dB)\n", p.smallGainDb, p.cleanInDb, p.evenOddDb, p.imdPercent, p.squash, p.recoveryMs, p.cabinet, p.topRollDb); for (size_t i = 0; i < p.hz.size(); ++i) std::printf("%.0f %.1f\n", p.hz[i], p.smallDb[i]); return 0; }
    Options o; if (n > 3) o.effort = std::atof(a[3]); if (n > 4) { const std::string w = a[4]; o.pedals = w != "amps"; o.amps = w != "pedals"; }
    if (n > 6) { o.only = a[6]; o.powerAmps = o.boosts = false; }
    Progress g; g.say = [&](const std::string& t) { std::fprintf(stderr, "%3.0f%% %s\n", 100 * g.done.load(), t.c_str()); }; const auto r = rebuild(box, o, g); std::cout << report(r);
    if (n > 5) for (size_t d = 0; d < r.designs.size(); ++d) for (size_t k = 0; k < r.designs[d].stages.size(); ++k) std::ofstream(std::string(a[5]) + "-" + std::to_string(d + 1) + "-" + std::to_string(k + 1) + ".gcl") << r.designs[d].stages[k].save();
    return r.error.empty() ? 0 : 2;
}
