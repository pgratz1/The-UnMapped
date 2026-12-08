// gdext-trace: reads a frame trace (a .trace file beside a VR run's log)
// without Godot.
//
//   gdext-trace summary <file.trace>   the header and the summary the run printed at exit
//   gdext-trace dump <file.trace> [<t0> <t1>]   one text line per record (optionally a time window, seconds)
//
// Exit status 0, or 2 for a usage error or an unreadable file.

#include <cstdio>
#include <cstdlib>
#include <string>

#include "terrain/frame_trace.hpp"

using namespace unmapped::terrain;

namespace {

int usage() {
    std::fputs("usage: gdext-trace summary <file.trace>\n       gdext-trace dump <file.trace> [<t0> <t1>]\n", stderr);
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        return usage();
    }
    const std::string cmd = argv[1];
    if (cmd != "summary" && cmd != "dump") {
        return usage();
    }
    const TraceFile file = read_trace_file(argv[2]);
    if (!file.error.empty()) {
        std::fprintf(stderr, "gdext-trace: %s: %s\n", argv[2], file.error.c_str());
        return 2;
    }
    if (cmd == "summary") {
        std::printf("%sfile %s: format %d, world %s, options %s\n", TRACE_PREFIX, argv[2], file.header.version, file.header.world.c_str(),
                    file.header.options.c_str());
        std::fputs(trace_summary_text(file).c_str(), stdout);
        return 0;
    }
    double t0 = -1.0e30;
    double t1 = 1.0e30;
    if (argc >= 5) {
        t0 = std::atof(argv[3]);
        t1 = std::atof(argv[4]);
    }
    std::puts("# frame t_s x y z heading pitch roll above cell_x cell_y mode tour interval_ms main_ms render_ms gpu_ms own_ms flags turn_deg_s speed_m_s");
    for (std::size_t i = 0; i < file.records.size(); ++i) {
        const TraceRecord& r = file.records[i];
        if (r.t_s() < t0 || r.t_s() > t1) {
            continue;
        }
        const HeadMotion m = head_motion(file.records, i);
        std::printf("%u %.4f %.2f %.2f %.2f %.1f %.1f %.1f %.2f %d %d %d %d %.2f %.2f %.2f %.2f %.2f %u %.0f %.2f\n", r.frame, r.t_s(),
                    static_cast<double>(r.x), static_cast<double>(r.y), static_cast<double>(r.z), static_cast<double>(r.heading_deg),
                    static_cast<double>(r.pitch_deg), static_cast<double>(r.roll_deg), static_cast<double>(r.above), r.cell_x, r.cell_y,
                    static_cast<int>(r.mode), r.tour, r.interval_us / 1000.0, r.main_us / 1000.0, r.render_cpu_us / 1000.0, r.gpu_us / 1000.0,
                    static_cast<double>(r.own_us()) / 1000.0, static_cast<unsigned>(r.flags), m.turn_deg_s, m.speed_m_s);
    }
    return 0;
}
