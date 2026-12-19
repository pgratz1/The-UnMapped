// The frame trace (frame_trace.hpp): the file's round trip, the writer, the
// incidents, the histogram, the pose at a time and the census kinds.

#include <doctest/doctest.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "terrain/frame_trace.hpp"

using namespace unmapped::terrain;

namespace {

TraceRecord rec(std::uint32_t frame, double t_s, std::uint32_t interval_us, float heading = 0.0f, float x = 0.0f) {
    TraceRecord r;
    r.frame = frame;
    r.t_us = static_cast<std::uint64_t>(std::llround(t_s * 1.0e6));
    r.interval_us = interval_us;
    r.main_us = 2000;
    r.render_cpu_us = 1000;
    r.gpu_us = 5000;
    r.heading_deg = heading;
    r.x = x;
    r.flags = TRACE_SETTLED | TRACE_FOCUSED | TRACE_DRAWN;
    r.mode = TraceMode::foot;
    return r;
}

// 90 Hz frames for `seconds`, all at 11.1 ms.
std::vector<TraceRecord> steady(double seconds) {
    std::vector<TraceRecord> v;
    const auto n = static_cast<std::uint32_t>(seconds * 90.0);
    for (std::uint32_t i = 0; i < n; ++i) {
        v.push_back(rec(i, i / 90.0, 11111));
    }
    return v;
}

std::filesystem::path scratch(const char* name) {
    const auto dir = std::filesystem::temp_directory_path() / ("unmapped-trace-test-" + std::to_string(std::rand()));
    std::filesystem::create_directories(dir);
    return dir / name;
}

}  // namespace

TEST_CASE("trace: a record survives encode and decode, field by field") {
    TraceRecord r = rec(123456, 61.25, 22300, 359.5f, -1234.5f);
    r.y = 401.25f;
    r.z = 7.0f;
    r.pitch_deg = -12.5f;
    r.roll_deg = 3.0f;
    r.above = 1.7f;
    r.cell_x = 521;
    r.cell_y = -3;
    r.origin_x = 1.0f;
    r.origin_y = 2.0f;
    r.origin_z = 3.0f;
    r.origin_yaw_deg = -90.0f;
    r.mode = TraceMode::fly;
    r.tour = 4;
    r.flags = TRACE_SETTLED | TRACE_EXCUSED;
    unsigned char buf[TRACE_RECORD_BYTES];
    encode_trace_record(r, buf);
    const TraceRecord d = decode_trace_record(buf);
    CHECK(d.frame == r.frame);
    CHECK(d.t_us == r.t_us);
    CHECK(d.x == r.x);
    CHECK(d.y == r.y);
    CHECK(d.z == r.z);
    CHECK(d.heading_deg == r.heading_deg);
    CHECK(d.pitch_deg == r.pitch_deg);
    CHECK(d.roll_deg == r.roll_deg);
    CHECK(d.above == r.above);
    CHECK(d.cell_x == 521);
    CHECK(d.cell_y == -3);
    CHECK(d.interval_us == r.interval_us);
    CHECK(d.main_us == r.main_us);
    CHECK(d.render_cpu_us == r.render_cpu_us);
    CHECK(d.gpu_us == r.gpu_us);
    CHECK(d.origin_yaw_deg == r.origin_yaw_deg);
    CHECK(d.mode == TraceMode::fly);
    CHECK(d.tour == 4);
    CHECK(d.flags == r.flags);
    CHECK_FALSE(d.counted());
    // Little-endian on every platform: the frame's low byte first.
    CHECK(buf[0] == (123456u & 0xffu));
}

TEST_CASE("trace: the writer's file reads back whole, across chunk hand-overs, with its header") {
    const auto path = scratch("w.trace");
    TraceHeader h;
    h.world = "/tmp/a world.db";
    h.map = 1024;
    h.relief = 0.4;
    h.quality = "vr";
    h.view = "vr proxy";
    h.refresh = 90;
    h.options = "--at 521 428\n--vr";
    const std::size_t n = TraceWriter::CHUNK * 2 + 77;
    {
        TraceWriter w;
        std::string error;
        REQUIRE(w.open(path.string(), h, error));
        for (std::size_t i = 0; i < n; ++i) {
            w.add(rec(static_cast<std::uint32_t>(i), static_cast<double>(i) / 90.0, 11111, static_cast<float>(i % 360)));
        }
        const TraceWriter::Result r = w.finish();
        CHECK(r.written == n);
        CHECK(r.dropped == 0);
        CHECK_FALSE(r.write_error);
    }
    const TraceFile f = read_trace_file(path.string());
    REQUIRE(f.error.empty());
    CHECK(f.header.world == "/tmp/a world.db");
    CHECK(f.header.map == 1024);
    CHECK(f.header.relief == doctest::Approx(0.4));
    CHECK(f.header.view == "vr proxy");
    CHECK(f.header.options == "--at 521 428 --vr");
    REQUIRE(f.records.size() == n);
    for (std::size_t i = 0; i < n; ++i) {
        REQUIRE(f.records[i].frame == i);
    }
    CHECK(f.trailing_bytes == 0);
    std::filesystem::remove_all(path.parent_path());
}

TEST_CASE("trace: the watchdog's flush writes what was added, and a cut record is reported") {
    const auto path = scratch("e.trace");
    TraceWriter w;
    std::string error;
    REQUIRE(w.open(path.string(), TraceHeader{}, error));
    for (std::uint32_t i = 0; i < 100; ++i) {
        w.add(rec(i, i / 90.0, 11111));
    }
    w.emergency_flush(500);
    {
        const TraceFile f = read_trace_file(path.string());
        REQUIRE(f.error.empty());
        CHECK(f.records.size() == 100);
    }
    (void)w.finish();
    // A file cut inside a record: the whole records, and the rest counted.
    {
        std::ofstream fp(path, std::ios::binary | std::ios::app);
        REQUIRE(fp.good());
        fp << "abc";
    }
    const TraceFile f = read_trace_file(path.string());
    CHECK(f.records.size() == 100);
    CHECK(f.trailing_bytes == 3);
    CHECK(parse_trace("not a trace\n").error.find("not a frame trace") == 0);
    std::filesystem::remove_all(path.parent_path());
}

TEST_CASE("trace: late frames close in time are one incident with their count and duration") {
    std::vector<TraceRecord> v = steady(20.0);
    // An incident of three late frames within 0.3 s at 5 s, one at 12 s, and
    // a lone slow frame at 18 s that is the worst of all.
    v[450].interval_us = 25000;
    v[460].interval_us = 30000;
    v[475].interval_us = 20000;
    v[1080].interval_us = 18000;
    v[1620].interval_us = 40000;
    v[1621].flags = TRACE_FOCUSED;  // not settled: not counted
    v[1621].interval_us = 90000;
    const std::vector<TraceIncident> inc = trace_incidents(v, TraceMetric::interval, 10);
    REQUIRE(inc.size() == 10);  // three incidents, then filled with single worst frames
    CHECK(inc[0].worst == 1620);
    CHECK(inc[0].count == 1);
    CHECK(inc[1].worst == 460);
    CHECK(inc[1].count == 3);
    CHECK(inc[1].t_start_s == doctest::Approx(450 / 90.0 - 0.025));
    CHECK(inc[1].t_end_s == doctest::Approx(475 / 90.0));
    CHECK(inc[2].worst == 1080);
    for (std::size_t k = 3; k < inc.size(); ++k) {
        CHECK(inc[k].count == 0);  // fillers: under the threshold
    }
    // A cap of two: the third incident is left out.
    CHECK(trace_incidents(v, TraceMetric::interval, 2).size() == 2);
    // By own time: none over 11.1, so fillers only.
    for (const TraceIncident& i : trace_incidents(v, TraceMetric::own, 3)) {
        CHECK(i.count == 0);
    }
}

TEST_CASE("trace: head motion and the late frames by turn-rate and speed band") {
    std::vector<TraceRecord> v = steady(10.0);
    // From 2 s to 4 s the head turns at 100 deg/s (late every 10th frame);
    // from 6 s to 8 s it walks at 3 m/s.
    for (std::size_t i = 0; i < v.size(); ++i) {
        const double t = v[i].t_s();
        double heading = 0.0;
        if (t >= 2.0) {
            heading = 100.0 * (std::min(t, 4.0) - 2.0);
        }
        v[i].heading_deg = static_cast<float>(std::fmod(heading, 360.0));
        double x = 0.0;
        if (t >= 6.0) {
            x = 3.0 * (std::min(t, 8.0) - 6.0);
        }
        v[i].x = static_cast<float>(x);
        if (t > 2.2 && t < 3.8 && i % 10 == 0) {
            v[i].interval_us = 20000;
        }
    }
    CHECK(head_motion(v, 270).turn_deg_s == doctest::Approx(100.0).epsilon(0.02));
    CHECK(head_motion(v, 630).speed_m_s == doctest::Approx(3.0).epsilon(0.02));
    CHECK(head_motion(v, 90).turn_deg_s == doctest::Approx(0.0));
    const TraceHistogram h = trace_histogram(v);
    CHECK(band_of(TURN_BANDS, 90.0) == 3);
    CHECK(band_of(TURN_BANDS, 89.9) == 2);
    CHECK(band_of(SPEED_BANDS, 0.1) == 0);
    std::uint64_t late = 0;
    for (const std::uint64_t n : h.turn_late) {
        late += n;
    }
    CHECK(h.turn_late[3] == late);  // every late frame while turning at 100 deg/s
    CHECK(h.turn_late[0] == 0);
    CHECK(h.speed_late[0] == late);
    CHECK(h.speed_frames[2] > 150);  // the walk at 3 m/s
    const std::string text = trace_summary_text(TraceFile{TraceHeader{}, v, 0, {}, {}});
    CHECK(text.find("UNMAPPED-VR-TRACE: by turn rate (deg/s): 0-15 late 0/") != std::string::npos);
    CHECK(text.find("90-180 late " + std::to_string(late) + "/") != std::string::npos);
    CHECK(text.find("worst interval 1 at ") != std::string::npos);
    CHECK(text.find("return --at 0 0 --heading ") != std::string::npos);
}

TEST_CASE("U262 trace: the summary names the user's --relief, not the drawn scale k (V3D-13 r17)") {
    TraceHeader h;
    h.map = 2048;
    h.relief = 0.4;  // k at --relief 1, as every trace since P1-07 records it
    const std::string one = trace_summary_text(TraceFile{h, {}, 0, {}, {}});
    CHECK(one.find("map 2048, relief 1, quality") != std::string::npos);
    CHECK(one.find("relief 0.4") == std::string::npos);
    h.relief = 0.6;
    CHECK(trace_summary_text(TraceFile{h, {}, 0, {}, {}}).find(", relief 1.5, ") != std::string::npos);
    CHECK(trace_relief_label(0.16) == "0.4");
}

TEST_CASE("trace: the pose at a time interpolates, the heading the short way") {
    std::vector<TraceRecord> v = {rec(0, 0.0, 0, 350.0f, 0.0f), rec(1, 1.0, 0, 10.0f, 10.0f), rec(2, 2.0, 0, 20.0f, 20.0f)};
    std::size_t hint = 0;
    TraceRecord p = trace_pose_at(v, 0.5, hint);
    CHECK(p.x == doctest::Approx(5.0));
    CHECK(p.heading_deg == doctest::Approx(0.0).epsilon(1e-4));
    p = trace_pose_at(v, 1.75, hint);
    CHECK(p.x == doctest::Approx(17.5));
    CHECK(p.heading_deg == doctest::Approx(17.5));
    p = trace_pose_at(v, 9.0, hint);
    CHECK(p.frame == 2);
    CHECK(angle_diff_deg(10.0, 350.0) == doctest::Approx(20.0));
    CHECK(angle_diff_deg(350.0, 10.0) == doctest::Approx(-20.0));
}

TEST_CASE("trace: the census kind of a node by its root and name") {
    CHECK(census_kind(CensusRoot::cover, "c12k10l0") == CensusKind::reeds_l0);
    CHECK(census_kind(CensusRoot::cover, "c12k10l1") == CensusKind::reeds_l1);
    CHECK(census_kind(CensusRoot::cover, "c3k7l1") == CensusKind::tall_grass);
    CHECK(census_kind(CensusRoot::cover, "c3k0l0") == CensusKind::cover_l0);
    CHECK(census_kind(CensusRoot::near, "n77i2") == CensusKind::impostor);
    CHECK(census_kind(CensusRoot::near, "n77h2") == CensusKind::shadow);
    CHECK(census_kind(CensusRoot::near, "n77s0v1l0t3") == CensusKind::tree_l0);
    CHECK(census_kind(CensusRoot::near, "n77s0v1l1t0") == CensusKind::tree_l1);
    CHECK(census_kind(CensusRoot::near, "x") == CensusKind::other);
    CHECK(census_kind(CensusRoot::water, "Stones_4") == CensusKind::water_stones);
    CHECK(census_kind(CensusRoot::water, "t12") == CensusKind::water_tiles);
    CHECK(census_kind(CensusRoot::boulders, "b1s0l0") == CensusKind::rocks);
}
