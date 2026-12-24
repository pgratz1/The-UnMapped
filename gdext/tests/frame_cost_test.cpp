// V3D-16 8.1: U478 to U484 (frame_cost.hpp, and frame_trace.hpp's version 3
// and stops). U485 and U486 belong to parts 2 and 7 (not built).

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "terrain/atmosphere.hpp"
#include "terrain/frame_cost.hpp"
#include "terrain/frame_trace.hpp"
#include "terrain/species.hpp"
#include "terrain/vr_move.hpp"
#include "terrain/weather.hpp"
#include "terrain/wind.hpp"

using namespace unmapped::terrain;

namespace {

TourRunPlan hand_plan() {
    TourRunPlan plan;
    TourRunPlace a;
    a.x = 100.0;
    a.z = -50.0;
    a.above = 1.7;
    a.heading_deg = 90.0;
    a.pitch_deg = -10.0;
    TourRunPlace b = a;
    b.x = 400.0;
    b.heading_deg = 350.0;
    b.fly = TourFly{90.0, 40.0, 12.0};
    b.above = 15.0;
    plan.places = {a, b};
    return plan;
}

double ground_hand(double x, double z) { return 0.01 * x + 0.02 * z + 3.0; }

TraceRecord rec(std::uint32_t frame, double t_s, std::uint32_t interval, std::int16_t tour) {
    TraceRecord r;
    r.frame = frame;
    r.t_us = static_cast<std::uint64_t>(std::llround(t_s * 1.0e6));
    r.interval_us = interval;
    r.gpu_us = 5000;
    r.flags = TRACE_SETTLED | TRACE_FOCUSED;
    r.tour = tour;
    return r;
}

}  // namespace

TEST_CASE("U478 tour run: phases, poses by frame index, counted frames and the options") {
    const TourRunPlan plan = hand_plan();
    CHECK(plan.frames(0, TourPhase::settle) == TOUR_SETTLE_MAX_FRAMES);
    CHECK(plan.frames(0, TourPhase::still) == 2700);
    CHECK(plan.frames(0, TourPhase::look) == 2700);
    CHECK(plan.frames(0, TourPhase::fly) == 0);
    CHECK(plan.frames(1, TourPhase::fly) == 1080);  // 12 s at 90 steps a second
    CHECK(plan.step_frame() == 1800);               // 20 s into the still dwell
    CHECK(tour_next_phase(plan, 0, TourPhase::settle) == TourPhase::still);
    CHECK(tour_next_phase(plan, 0, TourPhase::still) == TourPhase::look);
    CHECK(tour_next_phase(plan, 0, TourPhase::look) == TourPhase::done);
    CHECK(tour_next_phase(plan, 1, TourPhase::look) == TourPhase::fly);
    CHECK(tour_next_phase(plan, 1, TourPhase::fly) == TourPhase::done);
    // --perf-frames caps the still, look and fly phases, not the settle.
    TourRunPlan capped = plan;
    capped.cap = 300;
    CHECK(capped.frames(0, TourPhase::still) == 300);
    CHECK(capped.frames(1, TourPhase::fly) == 300);
    CHECK(capped.frames(0, TourPhase::settle) == TOUR_SETTLE_MAX_FRAMES);
    CHECK(capped.step_frame() == 200);

    // Settle and still: the still pose; the same frame index gives the same pose.
    const PerfPose s0 = tour_run_pose(plan, 0, TourPhase::settle, 37, ground_hand);
    const PerfPose s1 = tour_run_pose(plan, 0, TourPhase::still, 2000, ground_hand);
    CHECK(s0.x == doctest::Approx(100.0));
    CHECK(s0.z == doctest::Approx(-50.0));
    CHECK(s0.y == doctest::Approx(ground_hand(100.0, -50.0) + 1.7));
    CHECK(s0.heading_deg == doctest::Approx(90.0));
    CHECK(s0.pitch_deg == doctest::Approx(-10.0));
    CHECK(s1.heading_deg == s0.heading_deg);
    // Look: yaw = h + 60 sin(2 pi t / 10), pitch = p + 15 sin(2 pi t / 6), t = k / 90.
    const PerfPose l = tour_run_pose(plan, 0, TourPhase::look, 225, ground_hand);  // t = 2.5 s
    CHECK(l.heading_deg == doctest::Approx(150.0).epsilon(1e-4));
    CHECK(l.pitch_deg == doctest::Approx(-10.0 + 15.0 * std::sin(2.0 * 3.14159265358979323846 * 2.5 / 6.0)).epsilon(1e-4));
    const PerfPose l2 = tour_run_pose(plan, 0, TourPhase::look, 225, ground_hand);
    CHECK(l2.heading_deg == l.heading_deg);
    CHECK(l2.pitch_deg == l.pitch_deg);
    // Wrapping: 350 + 60 sin(...) at t = 2.5 s is 410 -> 50.
    const PerfPose w = tour_run_pose(plan, 1, TourPhase::look, 225, ground_hand);
    CHECK(w.heading_deg == doctest::Approx(50.0).epsilon(1e-4));
    // Fly: east at 40 m/s; after 90 frames 40 m east at 15 m over the ground there.
    const PerfPose f = tour_run_pose(plan, 1, TourPhase::fly, 90, ground_hand);
    CHECK(f.x == doctest::Approx(440.0).epsilon(1e-4));
    CHECK(f.z == doctest::Approx(-50.0).epsilon(1e-4));
    CHECK(f.y == doctest::Approx(ground_hand(440.0, -50.0) + 15.0).epsilon(1e-4));
    CHECK(f.heading_deg == doctest::Approx(90.0));

    // Counted: not in the settle, not in the 90 frames after the jump.
    CHECK_FALSE(tour_run_counted(TourPhase::settle, 5000));
    CHECK_FALSE(tour_run_counted(TourPhase::still, 89));
    CHECK(tour_run_counted(TourPhase::still, 90));
    CHECK(tour_run_counted(TourPhase::look, 4000));
    CHECK(tour_run_counted(TourPhase::fly, 6000));

    // The per-place options.
    const auto p = parse_tour_pitch("3", "-33", 10);
    REQUIRE(p);
    CHECK(p->first == 3);
    CHECK(p->second == doctest::Approx(-33.0));
    CHECK(parse_tour_pitch("3", "12.5", 10));
    CHECK_FALSE(parse_tour_pitch("0", "10", 10));
    CHECK_FALSE(parse_tour_pitch("11", "10", 10));
    CHECK_FALSE(parse_tour_pitch("2", "90", 10));
    CHECK_FALSE(parse_tour_pitch("2", "-90", 10));
    CHECK_FALSE(parse_tour_pitch("2", "x", 10));
    CHECK_FALSE(parse_tour_pitch("2", "", 10));
    const auto fl = parse_tour_fly("8", "90", "40", "12", 10);
    REQUIRE(fl);
    CHECK(fl->first == 8);
    CHECK(fl->second.speed == doctest::Approx(40.0));
    CHECK(fl->second.seconds == doctest::Approx(12.0));
    CHECK_FALSE(parse_tour_fly("8", "361", "40", "12", 10));
    CHECK_FALSE(parse_tour_fly("8", "90", "0.5", "12", 10));
    CHECK_FALSE(parse_tour_fly("8", "90", "201", "12", 10));
    CHECK_FALSE(parse_tour_fly("8", "90", "40", "121", 10));
    const auto st = parse_tour_step("10", "storm", 10);
    REQUIRE(st);
    CHECK(st->second == static_cast<int>(Weather::storm));
    CHECK_FALSE(parse_tour_step("10", "auto", 10));
    CHECK_FALSE(parse_tour_step("10", "hail", 10));
    CHECK(std::string(TOUR_PITCH_REFUSAL) == ": a place of the tour (from 1) and degrees from -89 to 89");
    CHECK(std::string(TOUR_FLY_REFUSAL) == ": a place of the tour (from 1), a heading from 0 to 360, a speed from 1 to 200 m/s and 1 to 120 s");
    CHECK(std::string(TOUR_STEP_REFUSAL) ==
          ": a place of the tour (from 1) and a weather (clear, light-clouds, overcast, rain, storm, snow, snowstorm)");
    const std::vector<std::string> given = {"--quality", "--gpu-view", "--at"};
    CHECK(tour_run_conflict_refusal(given) == "--tour-run cannot be combined with --at");
    const std::vector<std::string> fine = {"--quality", "--stereo-proxy", "--hide", "--trace", "--perf-frames"};
    CHECK(tour_run_conflict_refusal(fine).empty());
}

TEST_CASE("U479 trace v3: the round trip, v1 and v2 files, and the summary's added fields") {
    TraceRecord r = rec(77, 1.5, 12000, 2);
    r.calls = 2210;
    r.primitives = 3420000;
    r.pipelines = 3;
    r.nodes = 128;
    r.main_cells = 1;
    r.cells_attached = 4;
    r.span1 = static_cast<std::uint16_t>(Span::near);
    r.span2 = static_cast<std::uint16_t>(Span::mist);
    r.span1_us = 2100;
    r.span2_us = 400;
    unsigned char buf[TRACE_RECORD_BYTES];
    CHECK(TRACE_RECORD_BYTES == 116);
    CHECK(TRACE_VERSION == 3);
    encode_trace_record(r, buf);
    const TraceRecord d = decode_trace_record(buf, 3);
    CHECK(d.frame == 77);
    CHECK(d.calls == 2210);
    CHECK(d.pipelines == 3);
    CHECK(d.nodes == 128);
    CHECK(d.main_cells == 1);
    CHECK(d.cells_attached == 4);
    CHECK(d.span1 == static_cast<std::uint16_t>(Span::near));
    CHECK(d.span2 == static_cast<std::uint16_t>(Span::mist));
    CHECK(d.span1_us == 2100);
    CHECK(d.span2_us == 400);
    // A v2 reading of the same bytes leaves the v3 fields 0; a v1 reading the v2 ones too.
    const TraceRecord d2 = decode_trace_record(buf, 2);
    CHECK(d2.calls == 2210);
    CHECK(d2.pipelines == 0);
    CHECK(d2.span1_us == 0);
    const TraceRecord d1 = decode_trace_record(buf, 1);
    CHECK(d1.calls == 0);
    CHECK(d1.nodes == 0);
    CHECK(trace_record_bytes(1) == 80);
    CHECK(trace_record_bytes(2) == 100);
    CHECK(trace_record_bytes(3) == 116);

    // Files of version 2 and 1 still read, record by record.
    for (const int version : {1, 2, 3}) {
        TraceHeader h;
        h.version = version;
        std::string text = trace_header_text(h);
        const std::string want = "record " + std::to_string(trace_record_bytes(version)) + "\n";
        const std::size_t at = text.find("record ");
        text.replace(at, text.find('\n', at) - at + 1, want);
        for (int i = 0; i < 3; ++i) {
            unsigned char b[TRACE_RECORD_BYTES];
            encode_trace_record(rec(static_cast<std::uint32_t>(i), i / 90.0, 11000, -1), b);
            text.append(reinterpret_cast<const char*>(b), trace_record_bytes(version));
        }
        const TraceFile f = parse_trace(text);
        REQUIRE(f.error.empty());
        CHECK(f.header.version == version);
        REQUIRE(f.records.size() == 3);
        CHECK(f.records[2].frame == 2);
        CHECK(f.trailing_bytes == 0);
    }
    TraceHeader h4;
    h4.version = 4;
    CHECK_FALSE(parse_trace(trace_header_text(h4)).error.empty());

    // The summary's worst lines gain the v3 fields (and only for version 3).
    TraceFile f;
    f.header.version = 3;
    f.header.map = 1024;
    f.records.push_back(rec(0, 0.0, 11000, -1));
    f.records.push_back(r);
    f.records.push_back(rec(2, 3.0, 11000, -1));
    const std::string s = trace_summary_text(f);
    CHECK(s.find("; pipelines 3, nodes 128, main cells 1, spans near 2100, mist-window 400") != std::string::npos);
    f.header.version = 2;
    CHECK(trace_summary_text(f).find("; pipelines ") == std::string::npos);
}

TEST_CASE("U480 UNMAPPED-FLAT v1: every field in order, the budget and the excused rule") {
    const FlatBudget b60 = flat_budget(60, false);
    CHECK(b60.b_text == "16.6");
    CHECK(b60.b15_text == "25.0");
    CHECK(b60.b2_text == "33.3");
    CHECK(b60.b_us == 16667);
    const FlatBudget b144 = flat_budget(144, false);
    CHECK(b144.b_text == "6.9");
    CHECK(b144.b15_text == "10.4");
    CHECK(b144.b2_text == "13.9");
    const FlatBudget bp = flat_budget(90, true);
    CHECK(bp.b_text == "11.1");
    CHECK(bp.b15_text == "16.7");
    CHECK(bp.b2_text == "22.2");
    CHECK(flat_budget(0, true).b15_text == "16.7");  // unknown refresh: VR's
    const FlatBudget bp60 = flat_budget(60, true);    // r4: intervals at the run's own refresh
    CHECK(bp60.b_text == "11.1");
    CHECK(bp60.b15_text == "25.0");
    CHECK(bp60.b2_text == "33.3");
    CHECK(flat_budget(0, false).b_text == "16.6");  // unknown refresh: 60

    FlatSummary s;
    s.map = 1024;
    s.quality = "flat";
    s.width = 3440;
    s.height = 1440;
    s.refresh_hz = 60;
    s.vsync = true;
    s.adapter = "NVIDIA GeForce RTX 2080 Ti";
    // interval, main, render, gpu, settled, focused
    s.frames = {
        {16000, 2000, 3000, 9000, true, true},  {17000, 2000, 3000, 9000, true, true},  {26000, 2000, 3000, 18000, true, true},
        {40000, 2000, 3000, 9000, true, true},  // over 2 B, own under B: excused
        {50000, 9000, 9000, 9000, true, true},  // over 2 B, own over B: not excused
        {99000, 0, 0, 0, false, true},          // not counted
    };
    const std::string line = flat_summary_line(s);
    CHECK(line ==
          "UNMAPPED-FLAT v1: map 1024 quality flat view 3440x1440 refresh 60 vsync on gpu \"NVIDIA GeForce RTX 2080 Ti\" display real: "
          "frames 5, seconds 0.1; interval median 26.0, p95 50.0, p99 50.0, max 50.0 ms; own median 9.0, p95 18.0, p99 18.0 ms; "
          "gpu median 9.0, p95 18.0 ms; main median 2.0, p95 9.0 ms; render cpu median 3.0, p95 9.0 ms; own over 16.6 2; "
          "interval over 25.0 3, over 33.3 2 (excused 1)");
    s.eye_width = 2368;
    s.eye_height = 2536;
    s.width = 640;
    s.height = 360;
    s.quality = "vr";
    s.vsync = false;
    s.virtual_display = true;
    const std::string proxy = flat_summary_line(s);
    CHECK(proxy.rfind("UNMAPPED-FLAT v1: map 1024 quality vr view 640x360 stereo 2368x2536 refresh 60 vsync off gpu \"NVIDIA GeForce RTX 2080 Ti\" "
                      "display virtual: frames 5",
                      0) == 0);
    CHECK(proxy.find("; own over 11.1 2; interval over 25.0 3, over 33.3 2 (excused 1)") != std::string::npos);
    s.refresh_hz = 90;
    CHECK(flat_summary_line(s).find("; own over 11.1 2; interval over 16.7 4, over 22.2 3 (excused 1)") != std::string::npos);
}

TEST_CASE("U481 gdext-trace stops: the still window, its mean and p95, and the jump window") {
    TraceFile f;
    f.header.version = 3;
    // Place 0 from t = 10 s (a headset trace: no dwell flag): 40 s of frames at
    // 10 a second; gpu 4 ms, except 20 ms in the first second (not in the still
    // window) and 8 ms in the last 5 s (after the window's 30 s).
    std::uint32_t frame = 0;
    for (int i = 0; i < 400; ++i) {
        const double t = 10.0 + i * 0.1;
        TraceRecord r = rec(frame++, t, i < 3 ? 30000 : 11000, 0);
        r.gpu_us = t - 10.0 < 1.0 ? 20000 : t - 10.0 > 35.0 ? 8000 : 4000;
        r.primitives = 2000000;
        if (i == 1) {
            r.pipelines = 2;
            r.nodes = 50;
            r.main_cells = 1;
        }
        f.records.push_back(r);
    }
    // Place 1 (a tour run): 2 s of settle, then dwell frames with gpu 6 ms.
    for (int i = 0; i < 100; ++i) {
        const double t = 60.0 + i * 0.1;
        TraceRecord r = rec(frame++, t, 11000, 1);
        r.gpu_us = i < 20 ? 30000 : 6000;
        if (i >= 20) {
            r.flags |= TRACE_DWELL;
        }
        f.records.push_back(r);
    }
    const std::string s = trace_stops_text(f);
    CHECK(s.find("UNMAPPED-VR-TRACE: stop 1: frames 400; still 1.0 to 30.0 s after the jump: gpu mean 4.00, p95 4.0 ms") != std::string::npos);
    CHECK(s.find("jump window 3 s: interval p95 30.0, max 30.0 ms, over 16.7 3, over 22.2 3; pipelines 2, nodes 50, main cells 1") != std::string::npos);
    CHECK(s.find("UNMAPPED-VR-TRACE: stop 2: frames 100; still 3.0 to 32.0 s after the jump: gpu mean 6.00, p95 6.0 ms") != std::string::npos);
    CHECK(s.find("primitives mean 2.00 M (290 frames)") != std::string::npos);
    // r7: a stop with under 300 still frames gets a second line.
    CHECK(s.find("UNMAPPED-VR-TRACE: stop 1: short: 290 still frames (under 300); its figures are no measure\n") != std::string::npos);
    CHECK(s.find("UNMAPPED-VR-TRACE: stop 2: short: ") != std::string::npos);  // about 70 frames in the window
}

TEST_CASE("U482 --hide: the class list, the refusal, duplicates, combinations and a node's class") {
    const auto all = parse_hide("water,terrain,casters-near");
    REQUIRE(all);
    REQUIRE(all->size() == 3);
    CHECK((*all)[0] == CostClass::terrain);  // the table's order
    CHECK((*all)[1] == CostClass::water);
    CHECK((*all)[2] == CostClass::casters_near);
    for (const char* name : COST_CLASS_NAMES) {
        CHECK(parse_hide(name));
    }
    CHECK_FALSE(parse_hide(""));
    CHECK_FALSE(parse_hide("water,"));
    CHECK_FALSE(parse_hide("water,water"));
    CHECK_FALSE(parse_hide("trees"));
    CHECK(std::string("--hide x") + HIDE_REFUSAL ==
          "--hide x: a comma list of terrain, water, whitewater, rocks, near, cover, bog, impostors, markers, casters-near, casters-rocks, "
          "casters-terrain, shadows, lowfog, sky, precip, motes, sway");
    const CostMask m = cost_mask_of(*all);
    CHECK(cost_has(m, CostClass::water));
    CHECK_FALSE(cost_has(m, CostClass::near));
    // Accepted with the stereo proxy, --gpu-view, --attribute, --tour-run and --vr; refused with these.
    const std::vector<std::string> ok = {"--stereo-proxy", "--gpu-view", "--attribute", "--tour-run", "--vr"};
    CHECK(hide_conflict_refusal(ok).empty());
    const std::vector<std::string> bad = {"--vr", "--perf"};
    CHECK(hide_conflict_refusal(bad) == "--hide cannot be combined with --perf");
    // --attribute measures every class but those --hide keeps hidden.
    CHECK(attribute_classes(0).size() == static_cast<std::size_t>(COST_CLASS_COUNT));
    const std::vector<CostClass> rest = attribute_classes(m);
    CHECK(rest.size() == static_cast<std::size_t>(COST_CLASS_COUNT - 3));
    CHECK(rest.front() == CostClass::whitewater);
    // A node's class by its root and name.
    CHECK(cost_node_class(CostRoot::near, "n12s3v0l0t1", false).cls == CostClass::near);
    CHECK(cost_node_class(CostRoot::near, "n12s3v0l0t1", false).caster == CostClass::casters_near);
    CHECK(cost_node_class(CostRoot::near, "n7i2", false).cls == CostClass::impostors);
    CHECK_FALSE(cost_node_class(CostRoot::near, "n7i2", false).caster);
    const CostNodeClass card = cost_node_class(CostRoot::near, "n7h2", true);
    CHECK(card.shadow_only);
    CHECK(cost_node_hidden(card, cost_bit(CostClass::casters_near)));   // a shadow card goes with casters-near
    CHECK_FALSE(cost_node_hidden(card, cost_bit(CostClass::near)));
    CHECK_FALSE(cost_node_uncast(card, cost_bit(CostClass::casters_near)));
    const CostNodeClass tree = cost_node_class(CostRoot::near, "n7s1v0l1t0", false);
    CHECK(cost_node_uncast(tree, cost_bit(CostClass::casters_near)));
    CHECK_FALSE(cost_node_hidden(tree, cost_bit(CostClass::casters_near)));
    CHECK(cost_node_class(CostRoot::cover, "c40k10l0", false).cls == CostClass::bog);
    CHECK(cost_node_class(CostRoot::cover, "c40k7l1", false).cls == CostClass::bog);
    CHECK(cost_node_class(CostRoot::cover, "c40k3l0", false).cls == CostClass::cover);
    CHECK(cost_node_class(CostRoot::water, "Inland0_12", false).cls == CostClass::water);
    CHECK(cost_node_class(CostRoot::water, "Ribbons_12_1", false).cls == CostClass::whitewater);
    CHECK(cost_node_class(CostRoot::water, "Sheet_3", false).cls == CostClass::whitewater);
    CHECK(cost_node_class(CostRoot::water, "Stones_7", false).cls == CostClass::whitewater);
    CHECK(cost_node_class(CostRoot::boulders, "b3k1", false).caster == CostClass::casters_rocks);
    CHECK(cost_node_class(CostRoot::crags, "MeshLOD0", false).cls == CostClass::rocks);
    CHECK(cost_node_class(CostRoot::markers, "Beacons", false).cls == CostClass::markers);
}

TEST_CASE("U483 UNMAPPED-ATTRIB v1: the plan, the text and the arithmetic") {
    // The plan: per round and class wait, base, wait, hidden; every second round reversed.
    const std::vector<AttribStep> plan = attribute_plan(3, 300, 4, 30);
    REQUIRE(plan.size() == 4u * 3u * 4u);
    CHECK(plan[0].slot == 0);
    CHECK_FALSE(plan[0].measure);
    CHECK(plan[0].frames == 30);
    CHECK(plan[1].measure);
    CHECK_FALSE(plan[1].hidden);
    CHECK(plan[1].frames == 300);
    CHECK(plan[2].hidden);
    CHECK_FALSE(plan[2].measure);
    CHECK(plan[3].hidden);
    CHECK(plan[3].measure);
    CHECK(plan[4].slot == 1);
    CHECK(plan[8].slot == 2);
    CHECK(plan[12].round == 1);
    CHECK(plan[12].slot == 2);  // reversed
    CHECK(plan[20].slot == 0);
    CHECK(plan[24].round == 2);
    CHECK(plan[24].slot == 0);
    CHECK(plan[36].slot == 2);

    // p10 (nearest rank) and the mean of a measure.
    std::vector<AttribFrame> frames;
    for (int i = 1; i <= 300; ++i) {
        AttribFrame f;
        f.gpu_us = static_cast<std::uint64_t>(5000 + i * 10);  // 5.01 .. 8.00 ms
        f.calls = 2000 + static_cast<std::uint64_t>(i % 3);
        f.primitives = 3500000;
        f.opaque_us = 2000;
        f.transparent_us = 1000;
        f.shadow_us = 600;
        frames.push_back(f);
    }
    const AttribMeasure m = attrib_measure(frames);
    CHECK(m.p10_us == 5300);  // the 30th of 300
    CHECK(m.mean_us == 6505);
    CHECK(m.calls == 2001);
    CHECK(m.primitives == 3500000);

    // Median of four rounds.
    AttribClassResult r;
    r.cls = CostClass::water;
    const std::uint64_t base[4] = {8000, 8400, 8100, 9000};
    const std::uint64_t without[4] = {6000, 6200, 6100, 7000};
    for (int k = 0; k < 4; ++k) {
        AttribMeasure b;
        b.p10_us = base[k];
        b.mean_us = base[k] + 501;
        b.calls = 2200;
        b.primitives = 3420000;
        b.opaque_us = 2500;
        b.transparent_us = 3300;
        b.shadow_us = 700;
        AttribMeasure w = b;
        w.p10_us = without[k];
        w.mean_us = without[k] + 400;
        w.calls = 1900;
        w.primitives = 3100000;
        w.transparent_us = 1300;
        r.base.push_back(b);
        r.without.push_back(w);
    }
    const AttribFigures f = attrib_figures(r);
    CHECK(f.base_us == 8100);  // the lower median of 8000, 8100, 8400, 9000
    CHECK(f.without_us == 6100);
    CHECK(f.saves_us == 2000);
    CHECK(f.base_mean_us == 8876);
    CHECK(f.without_mean_us == 6725);
    CHECK(attrib_line("fen", r) ==
          "UNMAPPED-ATTRIB v1: fen class water: gpu base 8.10, without 6.10, saves 2.00 ms (p10, median of 4 rounds; means 8.88, 6.72); "
          "calls 2200 -> 1900, primitives 3.42 -> 3.10 M; passes opaque 2.50 -> 2.50, transparent 3.30 -> 1.30, shadow 0.70 -> 0.70 ms");
    AttribClassResult r2 = r;
    r2.cls = CostClass::bog;
    const std::vector<AttribClassResult> both = {r, r2};
    CHECK(attrib_close_line("fen", both) ==
          "UNMAPPED-ATTRIB v1: fen total: base 8.10 ms (median of every base measure), sum of savings 4.00 ms over 2 classes (classes overlap)");
    CHECK(ms2(-50) == "-0.05");
}

TEST_CASE("U484 main-thread spans: nesting refused, every microsecond in one span, the two largest") {
    MainSpans s;
    CHECK(s.begin(Span::near, 100));
    CHECK_FALSE(s.begin(Span::cover, 150));  // nested: refused, not timed
    CHECK(s.refused() == 1);
    CHECK(s.end(Span::near, 400));
    CHECK_FALSE(s.end(Span::near, 500));     // not open
    CHECK(s.refused() == 2);
    CHECK(s.begin(Span::cover, 500));
    CHECK(s.end(Span::cover, 700));
    CHECK(s.begin(Span::near, 800));
    CHECK(s.end(Span::near, 900));
    CHECK_FALSE(s.begin(Span::other, 900));  // other is what is left
    s.add(Span::trace, 4);
    s.finish(1000);
    CHECK(s.us(Span::near) == 400);
    CHECK(s.us(Span::cover) == 200);
    CHECK(s.us(Span::trace) == 4);
    CHECK(s.us(Span::other) == 396);
    std::uint64_t sum = 0;
    for (int k = 0; k < SPAN_COUNT; ++k) {
        sum += s.us(static_cast<Span>(k));
    }
    CHECK(sum == 1000);
    auto top = s.top2();
    CHECK(top[0].first == Span::near);
    CHECK(top[0].second == 400);
    CHECK(top[1].first == Span::other);
    // Ties: the earlier span of the fixed order.
    MainSpans t;
    t.add(Span::precip, 300);
    t.add(Span::cover, 300);
    t.add(Span::moods, 300);
    t.finish(900);
    top = t.top2();
    CHECK(top[0].first == Span::cover);
    CHECK(top[1].first == Span::precip);
    // A total smaller than the spans leaves other at 0.
    MainSpans u;
    u.add(Span::near, 500);
    u.finish(300);
    CHECK(u.us(Span::other) == 0);
    // Nothing timed: the first two by order, at 0.
    MainSpans z;
    z.finish(0);
    top = z.top2();
    CHECK(top[0].first == Span::near);
    CHECK(top[1].first == Span::cover);
    CHECK(std::string(span_token(Span::mist)) == "mist-window");
    CHECK(std::string(SPAN_NAMES[static_cast<std::size_t>(Span::mist)]) == "mist window");
}

TEST_CASE("U487 r5 --attribute-only and the pass tally") {
    const CostMask only = cost_bit(CostClass::terrain) | cost_bit(CostClass::lowfog) | cost_bit(CostClass::sky);
    const std::vector<CostClass> c = attribute_classes(0, only);
    REQUIRE(c.size() == 3);
    CHECK(c[0] == CostClass::terrain);
    CHECK(c[1] == CostClass::lowfog);
    CHECK(c[2] == CostClass::sky);
    // --hide wins over --attribute-only; a mask of 0 is every class.
    CHECK(attribute_classes(cost_bit(CostClass::sky), only).size() == 2);
    CHECK(attribute_classes(0, 0).size() == static_cast<std::size_t>(COST_CLASS_COUNT));
    PassTally t;
    CHECK(t.line("x") == "UNMAPPED-ATTRIB v1: x passes (mean of 0 base frames, ms): none; sum 0.00");
    t.add_frame({});  // a frame without stamps is not counted
    const std::vector<std::pair<std::string, std::uint64_t>> a = {{"Setup", 100}, {"Opaque", 2000}, {"Setup", 50}};
    const std::vector<std::pair<std::string, std::uint64_t>> b = {{"Opaque", 3000}, {"Tonemap", 400}};
    t.add_frame(a);
    t.add_frame(b);
    CHECK(t.frames() == 2);
    // Setup (100 + 50) / 2 = 75; Opaque 2500; Tonemap 200 (first seen in frame 2).
    CHECK(t.line("stop1") == "UNMAPPED-ATTRIB v1: stop1 passes (mean of 2 base frames, ms): Setup 0.07; Opaque 2.50; Tonemap 0.20; sum 2.77");
}

TEST_CASE("U488 r5 --look-v3d15") {
    CHECK(parse_look_v3d15("all") == std::optional<unsigned>(LOOK15_ALL));
    CHECK(parse_look_v3d15("whitewater") == std::optional<unsigned>(LOOK15_WHITEWATER));
    CHECK_FALSE(parse_look_v3d15(""));
    CHECK_FALSE(parse_look_v3d15("whitewater,"));
    CHECK_FALSE(parse_look_v3d15("whitewater,whitewater"));
    CHECK_FALSE(parse_look_v3d15("lowfog"));
    CHECK(std::string("--look-v3d15 x") + LOOK_V3D15_REFUSAL == "--look-v3d15 x: all, or a comma list of whitewater");
}

TEST_CASE("U489 r5 the stones' node range") {
    // vr: 150 m, LOD scale 1, spread 0.4, soft 0.06: 150 * 1.2 * 1.06 = 190.8, + reach + 50.
    CHECK(stone_node_range(150.0f, 1.0f, 0.4f, 0.06f, 40.0f) == doctest::Approx(static_cast<double>(190.8f + 40.0f + 50.0f)));
    // The shader's lod_out is range / max(0.05, scale), times the global scale.
    CHECK(stone_node_range(150.0f, 2.0f, 0.4f, 0.06f, 0.0f) == doctest::Approx(static_cast<double>(190.8f + 50.0f)));
    CHECK(stone_node_range(150.0f, 0.01f, 0.4f, 0.06f, 0.0f) == doctest::Approx(static_cast<double>(150.0f / 0.05f * 0.01f * 1.2f * 1.06f + 50.0f)));
    // A 64 m tile's reach is at most its half diagonal plus a stone's lift: the
    // node ends well short of the 512 m tile's 150 + 362 m.
    CHECK(stone_node_range(150.0f, 1.0f, 0.4f, 0.06f, 0.7072f * STONE_TILE_M + 5.0f) < 150.0f + 0.7072f * 512.0f);
}

TEST_CASE("U490 r6 --cost-ground and --attribute-ground: the parts") {
    const auto one = parse_cost_ground("steep");
    REQUIRE(one);
    REQUIRE(one->size() == 1);
    CHECK((*one)[0] == GroundPart::steep);
    const auto two = parse_cost_ground("mesh,flat");
    REQUIRE(two);
    CHECK((*two)[0] == GroundPart::mesh);  // the given order
    CHECK((*two)[1] == GroundPart::flat);
    CHECK(ground_mask_of(*two) == (ground_bit(GroundPart::mesh) | ground_bit(GroundPart::flat)));
    const auto all = parse_cost_ground("all");
    REQUIRE(all);
    REQUIRE(all->size() == static_cast<std::size_t>(GROUND_PART_COUNT));
    CHECK(all->front() == GroundPart::steep);  // flat and mesh last
    CHECK((*all)[all->size() - 2] == GroundPart::flat);
    CHECK(all->back() == GroundPart::mesh);
    CHECK_FALSE(parse_cost_ground(""));
    CHECK_FALSE(parse_cost_ground("steep,"));
    CHECK_FALSE(parse_cost_ground("steep,steep"));
    CHECK_FALSE(parse_cost_ground("snow"));
    for (int k = 0; k < GROUND_PART_COUNT; ++k) {
        const auto p = static_cast<GroundPart>(k);
        const auto v = parse_cost_ground(ground_part_name(p));
        REQUIRE(v);
        CHECK((*v)[0] == p);
        CHECK(std::string(COST_GROUND_REFUSAL).find(ground_part_name(p)) != std::string::npos);
        CHECK(ground_part_subs(p).empty() == (p == GroundPart::mesh));
    }
}

TEST_CASE("U491 r6 --cost-ground: the shader text") {
    // Every anchor of every part, in one text (the order of the real shader).
    std::string code = "#define FILTER_METHOD filter_linear_mipmap_anisotropic\n";
    for (int k = 0; k < GROUND_PART_COUNT; ++k) {
        for (const GroundSub& s : ground_part_subs(static_cast<GroundPart>(k))) {
            code += std::string(s.from) + "\n";
        }
    }
    // No part: the text unchanged, nothing replaced or missing.
    const GroundPatch none = patch_cost_ground(code, 0);
    CHECK(none.code == code);
    CHECK(none.replaced == 0);
    CHECK(none.missing.empty());
    // mesh has no text.
    CHECK(patch_cost_ground(code, ground_bit(GroundPart::mesh)).code == code);
    // One part: its anchors gone, the others kept.
    const GroundPatch steep = patch_cost_ground(code, ground_bit(GroundPart::steep));
    CHECK(steep.replaced == 1);
    CHECK(steep.missing.empty());
    CHECK(steep.code.find("vec4 unm_p = vec4(0.0);") != std::string::npos);
    CHECK(steep.code.find("unm_projections(unm_pn") == std::string::npos);
    CHECK(steep.code.find("bool bilerp = region_mip < 4.0 &&") != std::string::npos);
    // Every occurrence is replaced (the two texture reads of a control cell).
    const GroundPatch nrm = patch_cost_ground(code + code, ground_bit(GroundPart::normal_tex));
    CHECK(nrm.replaced == 2);
    CHECK(nrm.code.find("_texture_array_normal, vec3(id_uv") == std::string::npos);
    // The aniso anchor appears twice in the text above (header and table).
    CHECK(patch_cost_ground(code, ground_bit(GroundPart::aniso)).replaced == 2);
    // flat keeps the function's head and returns before the rest.
    const GroundPatch flat = patch_cost_ground(code, ground_bit(GroundPart::flat));
    CHECK(flat.code.find("void fragment() {\n\tALBEDO = vec3(0.18, 0.2, 0.12);") != std::string::npos);
    CHECK(flat.code.find("if (false) {") != std::string::npos);
    const GroundPatch flat_fn = patch_cost_ground("void a() {\n}\nvoid fragment() {\n\tALBEDO = x;\n}\n", ground_bit(GroundPart::flat));
    CHECK(flat_fn.code ==
          "void a() {\n}\nvoid fragment() {\n\tALBEDO = vec3(0.18, 0.2, 0.12);\n\tROUGHNESS = 1.0;\n\tif (false) { // UNMAPPED --cost-ground flat (Godot "
          "refuses a return in fragment())\n\tALBEDO = x;\n} // UNMAPPED --cost-ground flat\n}\n");
    // Every part at once: every anchor found.
    GroundMask every = 0;
    for (int k = 0; k < GROUND_PART_COUNT; ++k) {
        every |= ground_bit(static_cast<GroundPart>(k));
    }
    CHECK(patch_cost_ground(code, every).missing.empty());
    // A part whose anchor is absent is named, the others still applied.
    const GroundPatch miss = patch_cost_ground("if (ugr_fa + ugr_fb > 0.0) {", ground_bit(GroundPart::relief) | ground_bit(GroundPart::crest) |
                                                                                   ground_bit(GroundPart::sharpness));
    CHECK(miss.code == "if (false) {");
    CHECK(miss.missing == "sharpness, crest");
    // The line of a ground part names it.
    AttribClassResult r;
    r.name = "ground:steep";
    CHECK(attrib_line("s6", r).rfind("UNMAPPED-ATTRIB v1: s6 class ground:steep: gpu base ", 0) == 0);
}

TEST_CASE("U492 r7 --ground-blend-far and --attribute-ground-far: the values") {
    CHECK(parse_ground_blend_far("0") == 0.0f);
    CHECK(parse_ground_blend_far("80") == 80.0f);
    CHECK(parse_ground_blend_far("10") == 10.0f);
    CHECK(parse_ground_blend_far("2000") == 2000.0f);
    CHECK(parse_ground_blend_far("62.5") == 62.5f);
    CHECK_FALSE(parse_ground_blend_far(""));
    CHECK_FALSE(parse_ground_blend_far("9"));
    CHECK_FALSE(parse_ground_blend_far("2001"));
    CHECK_FALSE(parse_ground_blend_far("-80"));
    CHECK_FALSE(parse_ground_blend_far("80m"));
    const auto list = parse_attribute_ground_far("40,80,160");
    REQUIRE(list);
    REQUIRE(list->size() == 3);
    CHECK((*list)[0] == 40.0f);
    CHECK((*list)[2] == 160.0f);
    // r11: 0 (off) is a class now, since the default is on: it measures the default against off.
    const auto off = parse_attribute_ground_far("0,80");
    REQUIRE(off);
    CHECK((*off)[0] == 0.0f);
    CHECK_FALSE(parse_attribute_ground_far("0,0"));
    CHECK_FALSE(parse_attribute_ground_far("-1"));
    CHECK_FALSE(parse_attribute_ground_far("40,40"));
    CHECK_FALSE(parse_attribute_ground_far("40,"));
    CHECK_FALSE(parse_attribute_ground_far("10,20,30,40,50,60,70,80,90"));
    CHECK(parse_attribute_ground_far("10,20,30,40,50,60,70,80"));
    // r11: on at 80 m by default (Paul, 2026-12-22); 0 still turns it off.
    CHECK(GROUND_BLEND_FAR_DEFAULT_M == 80.0f);
    CHECK(parse_ground_blend_far(std::to_string(static_cast<int>(GROUND_BLEND_FAR_DEFAULT_M))) == GROUND_BLEND_FAR_DEFAULT_M);
    CHECK(std::string(GROUND_BLEND_FAR_REFUSAL).find("0 (off)") != std::string::npos);
    CHECK(parse_ground_far_pick("floor") == GroundFarPick::floor);
    CHECK(parse_ground_far_pick("dither") == GroundFarPick::dither);
    CHECK_FALSE(parse_ground_far_pick("nearest"));
}

TEST_CASE("U493 r7 --ground-blend-far: the shader text") {
    // The anchors in the order of the real fragment() (Terrain3D 1.1.0 with the V3D-13 insertions).
    const std::string code =
        "\tbool bilerp = region_mip < 4.0 && any(greaterThan(ivec4(index[0].z, index[1].z, index[2].z, index[3].z), ivec4(-1)));\n"
        "\tif (bilerp) {\n\t\tvec4 col_map[4];\n\t}\n"
        "\tuvec4 control = uvec4(floatBitsToUint(texelFetch(_control_maps, index[3], 0).r));\n"
        "\tif (bilerp) {\n\t\tcontrol = uvec4(\n\t\tcontrol[3]);\n\t}\n"
        "\tif (bilerp) {\n\t\tt_weights = {vec2(0), vec2(0), vec2(0), vec2(0)};\n\t\tweights_id_0 *= weights;\n\t\tweights_id_1 *= weights;\n\t}\n"
        "\tmaterial mat = material(vec4(0.0), vec4(0.0), 0., 0., 0., 0., fma(60., mix(blend_sharpness, 0.100, unm_kind_share(control, weights)), 4.));\n"
        "\taccumulate_material(base_ddx, base_ddy, TNB, weights[3], index[3], control[3]);\n"
        "\tif (bilerp) {\n\t\taccumulate_material(base_ddx, base_ddy, TNB, weights[2], index[2], control[2]);\n"
        "\t\taccumulate_material(base_ddx, base_ddy, TNB, weights[1], index[1], control[1]);\n"
        "\t\taccumulate_material(base_ddx, base_ddy, TNB, weights[0], index[0], control[0]);\n\t}\n"
        "\tugr_s = ugr_s * unm_gr_strength(control, weights);\n";
    // Off: the text untouched (today's look, pixel for pixel).
    const GroundFarPatch off = patch_ground_blend_far(code, 0.0f);
    CHECK(off.code == code);
    CHECK(off.missing.empty());
    const GroundFarPatch on = patch_ground_blend_far(code, 80.0f);
    REQUIRE(on.missing.empty());
    const std::string& c = on.code;
    CHECK(c.find("const float UNM_BLEND_FAR = 80.0;") != std::string::npos);
    CHECK(c.find("float unm_bf = bilerp ? smoothstep(0.75 * UNM_BLEND_FAR, UNM_BLEND_FAR, length(VERTEX)) : 0.0;") != std::string::npos);
    CHECK(c.find("bool unm_bt = bilerp && unm_bf < 1.0;") != std::string::npos);
    CHECK(c.find("vec4 unm_tw = mix(weights, vec4(0.0, 0.0, 0.0, 1.0), unm_bf);") != std::string::npos);
    // The colour map's and the normals' branch keeps Terrain3D's choice; the
    // control, weight and texture branches take the far blend's.
    CHECK(c.find("\tif (bilerp) {\n\t\tvec4 col_map[4];") != std::string::npos);
    auto count = [&c](const std::string& t) {
        int n = 0;
        for (std::size_t at = c.find(t); at != std::string::npos; at = c.find(t, at + 1)) {
            ++n;
        }
        return n;
    };
    CHECK(count("if (bilerp) {") == 1);
    CHECK(count("if (unm_bt) { // UNMAPPED V3D-16 r7 ground blend far") == 3);
    CHECK(count("TNB, weights[") == 0);
    CHECK(count("TNB, unm_tw[") == 4);
    CHECK(count("(control, unm_tw)") == 2);
    CHECK(count("weights_id_0 *= unm_tw;") == 1);
    // The insertion comes straight after Terrain3D's choice, before any use.
    CHECK(c.find("bool unm_bt") > c.find("bool bilerp"));
    CHECK(c.find("bool unm_bt") < c.find("if (bilerp) {"));
    // --cost-ground still finds its anchors in the patched text (bilerp, second, ...).
    CHECK(patch_cost_ground(c, ground_bit(GroundPart::bilerp)).missing.empty());
    // A missing anchor: nothing changed, the anchor named.
    std::string broken = code;
    broken.erase(broken.find("any(greaterThan"), 4);  // a Terrain3D upgrade that changed the line
    const GroundFarPatch miss = patch_ground_blend_far(broken, 80.0f);
    CHECK(miss.code == broken);
    CHECK(miss.missing == "bool bilerp = region_mip");
    // dither: the cell drawn by a hash, swapped into slot 3 past D before the control read.
    const GroundFarPatch dz = patch_ground_blend_far(code, 80.0f, GroundFarPick::dither);
    REQUIRE(dz.missing.empty());
    CHECK(dz.code.find("int unm_fc = 3;") != std::string::npos);
    CHECK(dz.code.find("floor(v_vertex.xz * 4.0)") != std::string::npos);
    CHECK(dz.code.find("vec4 unm_tw = mix(weights, vec4(equal(ivec4(0, 1, 2, 3), ivec4(unm_fc))), unm_bf);") != std::string::npos);
    const std::size_t sw = dz.code.find("if (!unm_bt && unm_fc != 3) {");
    REQUIRE(sw != std::string::npos);
    CHECK(sw < dz.code.find("uvec4 control = uvec4(floatBitsToUint(texelFetch(_control_maps, index[3], 0).r));"));
    CHECK(dz.code.find("index[3] = index[unm_fc];") != std::string::npos);
    CHECK(c.find("unm_fc") == std::string::npos);  // floor has none of it
    CHECK(dz.code.find("int unm_k") == std::string::npos);  // unm_k is the steep projection's loop variable
    CHECK(patch_ground_blend_far(code, 0.0f, GroundFarPick::dither).code == code);
    // A distance with a fraction is written with one decimal.
    CHECK(patch_ground_blend_far(code, 62.5f).code.find("UNM_BLEND_FAR = 62.5;") != std::string::npos);
}

TEST_CASE("U494 r8 --ground-equal-cells: the values") {
    CHECK(parse_ground_equal_cells("on") == GroundEqualMode::on);
    CHECK(parse_ground_equal_cells("off") == GroundEqualMode::off);
    CHECK(parse_ground_equal_cells("show") == GroundEqualMode::show);
    CHECK_FALSE(parse_ground_equal_cells("").has_value());
    CHECK_FALSE(parse_ground_equal_cells("1").has_value());
    CHECK_FALSE(parse_ground_equal_cells("On").has_value());
    CHECK(GROUND_EQUAL_CELLS_DEFAULT == GroundEqualMode::off);  // r8: identical but no gain
}

TEST_CASE("U495 r8 --ground-equal-cells: the shader text") {
    // unm_accumulate_projected and fragment() cut to the anchors (Terrain3D 1.1.0 with the V3D-13 insertions).
    const std::string acc =
        "\t\tmat.albedo_height = fma(alb, vec4(id_weight), mat.albedo_height);\n"
        "\t\tmat.normal_rough = fma(nrm, vec4(id_weight), mat.normal_rough);\n"
        "\t\tmat.normal_map_depth = fma(_texture_normal_depth_array[id], id_weight, mat.normal_map_depth);\n"
        "\t\tmat.ao = fma(ao, id_weight, mat.ao);\n"
        "\t\tmat.ao_affect = fma(_texture_ao_affect_array[id], id_weight, mat.ao_affect);\n"
        "\t\tmat.total_weight += id_weight;\n";
    const std::string fn =
        "void unm_accumulate_projected(vec3 base_ddx, vec3 base_ddy, const mat3 TNB, const float weight, const ivec3 index,\n"
        "\t\t\tconst uint control, const vec2 texture_weight, const ivec2 texture_id, const vec3 i_normal,\n"
        "\t\t\tfloat h, inout material mat, const bool unm_side, const float unm_pw) {\n"
        "\tvec3 i_vertex = v_vertex;\n"
        "\t#define FAST_WORLD_NORMAL(n) fma(TNB[0], vec3(n.x), TNB[1] * vec3(n.y))\n"
        "\tfloat control_scale = DECODE_SCALE(control);\n"
        "\th *= control_scale;\n"
        "\tvec2 i_pos = fma(_region_locations[index.z], vec2(_region_size), vec2(index.xy));\n"
        "\ti_pos *= _vertex_spacing * control_scale;\n"
        "\tif (unm_side) { // UNMAPPED V3D-13 r20 steep projection // sqrt(0.5)\n"
        "\t\tvec2 xz = round(normalize(-i_normal.xz) * 1.3065629648763765); // sqrt(1.0 + sqrt(0.5))\n"
        "\t\txz *= abs(xz.x) + abs(xz.y) > 1.5 ? 0.7071067811865475 : 1.0; // sqrt(0.5)\n"
        "\t\txz = vec2(-xz.y, xz.x);\n"
        "\t\ti_pos = floor(vec2(dot(i_pos, xz), -h));\n"
        "\t}\n"
        "\tfloat c_angle = DECODE_ANGLE(control);\n\tvec2 c_cs_angle = vec2(cos(c_angle), sin(c_angle));\n"
        "\ti_pos = rotate_vec2(i_pos, c_cs_angle);\n"
        "\tfloat sharpness = mat.unm_sharp; // UNMAPPED V3D-13 r7 kind sharpness\n"
        "\tif (blend < 1.0) {\n"
        "\t\tvec2 uv_center = floor(fma(i_pos, vec2(id_scale), vec2(0.5)));\n"
        "\t\tvec4 alb = textureGrad(_texture_array_albedo, vec3(id_uv, float(id)), id_dd.xy, id_dd.zw);\n"
        "\t\tfloat id_weight = exp2(sharpness * log2(weight + id_w + alb.a)) * weight * unm_pw;\n" +
        acc +
        "\t}\n"
        "\tif (blend > 0.0 && texture_id[1] != texture_id[0]) {\n"
        "\t\tvec2 uv_center = floor(fma(i_pos, vec2(id_scale), vec2(0.5)));\n"
        "\t\tfloat id_weight = exp2(sharpness * log2(weight + id_w + alb.a * clamp(world_normal, 0., 1.))) * weight * unm_pw;\n" +
        acc + "\t}\n}\n";
    const std::string frag =
        "void fragment() {\n"
        "\tbool bilerp = region_mip < 4.0 && any(greaterThan(ivec4(index[0].z, index[1].z, index[2].z, index[3].z), ivec4(-1)));\n"
        "\tuvec4 control = uvec4(floatBitsToUint(texelFetch(_control_maps, index[3], 0).r));\n"
        "\tif (bilerp) {\n\t\tcontrol = uvec4(\n\t\tcontrol[3]);\n\t}\n"
        "\tif (bilerp) {\n\t\tt_weights = {vec2(0), vec2(0), vec2(0), vec2(0)};\n\t\tweights_id_0 *= weights;\n\t\tweights_id_1 *= weights;\n\t}\n"
        "\tmaterial mat = material(vec4(0.0), vec4(0.0), 0., 0., 0., 0., fma(60., mix(blend_sharpness, 0.100, unm_kind_share(control, weights)), 4.));\n"
        "\tvec4 unm_p = unm_projections(unm_pn, v_vertex, length(VERTEX));\n"
        "\tfor (int unm_k = int(unm_p.z); unm_k <= int(unm_p.w); unm_k++) {\n"
        "\t// 2 - 4 lookups, 2 - 6 if dual scale texture\n"
        "\taccumulate_material(base_ddx, base_ddy, TNB, weights[3], index[3], control[3], t_weights[3],\n"
        "\t\ttexture_ids[3], unm_v, h[3], mat, unm_k > 0, unm_w); // UNMAPPED V3D-13 r20 steep projection\n"
        "\tif (bilerp) {\n"
        "\t\taccumulate_material(base_ddx, base_ddy, TNB, weights[2], index[2], control[2], t_weights[2],\n"
        "\t\t\ttexture_ids[2], unm_v, h[2], mat, unm_k > 0, unm_w); // UNMAPPED V3D-13 r20 steep projection\n"
        "\t\taccumulate_material(base_ddx, base_ddy, TNB, weights[1], index[1], control[1], t_weights[1],\n"
        "\t\t\ttexture_ids[1], unm_v, h[1], mat, unm_k > 0, unm_w); // UNMAPPED V3D-13 r20 steep projection\n"
        "\t\taccumulate_material(base_ddx, base_ddy, TNB, weights[0], index[0], control[0], t_weights[0],\n"
        "\t\t\ttexture_ids[0], unm_v, h[0], mat, unm_k > 0, unm_w); // UNMAPPED V3D-13 r20 steep projection\n"
        "\t}\n"
        "\t\t}\n"
        "\tugr_s = ugr_s * unm_gr_strength(control, weights);\n"
        "}\n";
    const std::string code = fn + "\n" + frag;
    auto count = [](const std::string& s, const std::string& t) {
        int n = 0;
        for (std::size_t at = s.find(t); at != std::string::npos; at = s.find(t, at + 1)) {
            ++n;
        }
        return n;
    };
    // Off: the text untouched.
    const GroundEqualPatch off = patch_ground_equal_cells(code, GroundEqualMode::off);
    CHECK(off.code == code);
    CHECK(off.missing.empty());
    const GroundEqualPatch on = patch_ground_equal_cells(code, GroundEqualMode::on);
    REQUIRE(on.missing.empty());
    const std::string& c = on.code;
    // The original function is kept as it is, the copy and the centres follow it, before fragment().
    CHECK(c.find(fn) == 0);
    CHECK(c.find("void unm_accumulate_equal4(") == fn.size());
    CHECK(c.find("const vec4 unm_w4,") != std::string::npos);
    CHECK(count(c, "#define FAST_WORLD_NORMAL") == 1);  // the copy keeps no #define of its own (Godot refuses one defined twice)
    CHECK(c.find("vec4 unm_cell_centres(") < c.find("void fragment() {"));
    // The copy stores each texture's reads, then accumulates them once per weight with the original lines.
    CHECK(count(c, "unm_e0 = true;") == 1);
    CHECK(count(c, "unm_e1 = true;") == 1);
    CHECK(count(c, "float id_weight = exp2(sharpness * log2(weight + id_w + alb.a)) * weight * unm_pw;") == 2);
    CHECK(count(c, "float id_weight = exp2(sharpness * log2(weight + id_w + alb.a * clamp(world_normal, 0., 1.))) * weight * unm_pw;") == 2);
    CHECK(count(c, "mat.total_weight += id_weight;") == 4);
    CHECK(c.find("float weight = unm_w4[unm_j];") != std::string::npos);
    // The test: the whole packed value of the four cells and their detiling centres.
    CHECK(c.find("bool unm_eq4 = bilerp && all(equal(control.xyz, control.www));") != std::string::npos);
    CHECK(c.find("bool unm_eq4") < c.find("vec4 unm_p = unm_projections"));
    CHECK(count(c, "unm_cell_centres(index[") == 4);
    // Cells 3, 2, 1, 0 in Terrain3D's order; the four calls kept in the else branch.
    CHECK(c.find("unm_accumulate_equal4(base_ddx, base_ddy, TNB, vec4(weights[3], weights[2], weights[1], weights[0]), index[3]") != std::string::npos);
    CHECK(count(c, "accumulate_material(base_ddx, base_ddy, TNB, weights[") == 4);
    CHECK(c.find("} else {") < c.find("accumulate_material(base_ddx, base_ddy, TNB, weights[3]"));
    CHECK(c.find("EMISSION") == std::string::npos);
    // --cost-ground still finds its anchors (the sharpness lines in both functions).
    const GroundPatch sp = patch_cost_ground(c, ground_bit(GroundPart::sharpness));
    CHECK(sp.missing.empty());
    CHECK(sp.code.find("exp2(") == std::string::npos);
    // With --ground-blend-far: the far blend's branch and weights.
    const GroundFarPatch fp = patch_ground_blend_far(code, 80.0f);
    REQUIRE(fp.missing.empty());
    const GroundEqualPatch both = patch_ground_equal_cells(fp.code, GroundEqualMode::on);
    REQUIRE(both.missing.empty());
    CHECK(both.code.find("bool unm_eq4 = unm_bt && all(equal(control.xyz, control.www));") != std::string::npos);
    CHECK(both.code.find("vec4(unm_tw[3], unm_tw[2], unm_tw[1], unm_tw[0])") != std::string::npos);
    // show: the key colours at the end of fragment().
    const GroundEqualPatch sh = patch_ground_equal_cells(code, GroundEqualMode::show);
    REQUIRE(sh.missing.empty());
    CHECK(sh.code.find("unm_eq_n++;") != std::string::npos);
    CHECK(sh.code.rfind("EMISSION = unm_eq_m > 0") > sh.code.find("ugr_s = ugr_s"));
    // A missing anchor: nothing changed, the anchor named.
    std::string broken = code;
    broken.replace(broken.find("-h));"), 5, "h));");  // a Terrain3D upgrade that changed a line the centres repeat
    const GroundEqualPatch miss = patch_ground_equal_cells(broken, GroundEqualMode::on);
    CHECK(miss.code == broken);
    CHECK_FALSE(miss.missing.empty());
}

TEST_CASE("U496 r9 --sky-haze: the values and the fade") {
    CHECK(parse_sky_haze("pass") == SkyHazeMode::pass);
    CHECK(parse_sky_haze("sky") == SkyHazeMode::sky);
    CHECK_FALSE(parse_sky_haze("").has_value());
    CHECK_FALSE(parse_sky_haze("Sky").has_value());
    CHECK_FALSE(parse_sky_haze("on").has_value());
    CHECK(SKY_HAZE_DEFAULT == SkyHazeMode::sky);  // r11: the default since Paul's decision of 2026-12-22 (pass switches back)
    CHECK(std::string(SKY_HAZE_REFUSAL) == ": pass or sky");
    // The fade: from 0 to 1 over SKY_HAZE_FADE_S, at once 0 when not wanted.
    CHECK(sky_haze_fade_step(0.0, 0.0, true) == 0.0);
    CHECK(sky_haze_fade_step(0.0, SKY_HAZE_FADE_S / 2.0, true) == doctest::Approx(0.5));
    CHECK(sky_haze_fade_step(0.9, 1.0, true) == 1.0);
    CHECK(sky_haze_fade_step(0.5, -1.0, true) == 0.5);
    CHECK(sky_haze_fade_step(1.0, 0.016, false) == 0.0);
    double f = 0.0;
    int frames = 0;
    while (f < 1.0 && frames < 1000) {
        const double before = f;
        f = sky_haze_fade_step(f, 1.0 / 90.0, true);
        CHECK(f - before <= 1.0 / 90.0 / SKY_HAZE_FADE_S + 1e-12);  // no step larger than one frame's share
        ++frames;
    }
    CHECK(frames == doctest::Approx(SKY_HAZE_FADE_S * 90.0).epsilon(0.02));
}

TEST_CASE("U497 r9 --sky-haze: the shader text") {
    const std::string sky = atmosphere_sky_shader_code();
    const ShaderPatch sp = patch_sky_haze_sky(sky);
    REQUIRE(sp.ok);
    CHECK(sp.code.find("global uniform vec4 unmapped_sky_haze;") != std::string::npos);
    CHECK(sp.code.find(SKY_HAZE_MARK) != std::string::npos);
    // Only additions: the original text with the two insertions taken out.
    std::string back = sp.code;
    back.erase(back.find("global uniform vec4 unmapped_sky_haze;\n"), std::string("global uniform vec4 unmapped_sky_haze;\n").size());
    const std::size_t b0 = back.find(std::string("\t") + std::string(SKY_HAZE_MARK));
    const std::size_t b1 = back.find("\t}\n", b0) + 3;
    back.erase(b0, b1 - b0);
    CHECK(back == sky);
    // The haze is the last thing sky() does, outside the radiance pass, with the pass's profile and cap.
    const std::size_t at = sp.code.find("if (!AT_CUBEMAP_PASS && unmapped_sky_haze.a > 0.0)");
    REQUIRE(at != std::string::npos);
    CHECK(sp.code.find("mix(0.6000, 1.0, exp(-max(EYEDIR.y, 0.0) / 0.25))", at) != std::string::npos);
    CHECK(sp.code.find("min(hz, 0.9200)", at) != std::string::npos);
    CHECK(sp.code.find("COLOR", sp.code.find("\t}\n", at) + 3) == std::string::npos);
    CHECK_FALSE(patch_sky_haze_sky(sp.code).ok);           // twice: refused, unchanged
    CHECK(patch_sky_haze_sky(sp.code).code == sp.code);
    CHECK_FALSE(patch_sky_haze_sky("shader_type sky;\n").ok);
    // The pass, with and without the march: its alpha times pass_fade, nothing else.
    for (const bool mist : {false, true}) {
        const std::string pass = low_fog_mist_shader_code(mist);
        const ShaderPatch pp = patch_sky_haze_pass(pass);
        REQUIRE(pp.ok);
        CHECK(pp.code.find("uniform float pass_fade = 1.0;") != std::string::npos);
        CHECK(pp.code.find("\tALPHA = min(a, max_alpha) * pass_fade;\n") != std::string::npos);
        CHECK(pp.code.find("\tALPHA = min(a, max_alpha);\n") == std::string::npos);
        CHECK(pp.code.size() == pass.size() + std::string(SKY_HAZE_MARK).size() + 1 + std::string("uniform float pass_fade = 1.0;\n").size() +
                                    std::string(" * pass_fade").size());
        CHECK_FALSE(patch_sky_haze_pass(pp.code).ok);
    }
}

TEST_CASE("U498 r10 --low-fog-lite: the values and mist_clear") {
    CHECK(parse_low_fog_lite("on") == LowFogLite::on);
    CHECK(parse_low_fog_lite("off") == LowFogLite::off);
    CHECK_FALSE(parse_low_fog_lite("").has_value());
    CHECK_FALSE(parse_low_fog_lite("On").has_value());
    CHECK_FALSE(parse_low_fog_lite("pass").has_value());
    CHECK(LOW_FOG_LITE_DEFAULT == LowFogLite::on);  // r10: on by default, the same pixels
    CHECK(std::string(LOW_FOG_LITE_REFUSAL) == ": on or off");
    // Which material: lite only with the option on, the march built, and the march off or clear.
    CHECK(low_fog_lite_drawn(LowFogLite::on, true, false, false));
    CHECK(low_fog_lite_drawn(LowFogLite::on, true, true, true));
    CHECK_FALSE(low_fog_lite_drawn(LowFogLite::on, true, true, false));
    CHECK_FALSE(low_fog_lite_drawn(LowFogLite::on, false, false, true));
    CHECK_FALSE(low_fog_lite_drawn(LowFogLite::off, true, false, true));
    // The reach: the march samples within MIST_RANGE_M plus half a coarse
    // interval (|dir.x| or |dir.z| at least 0.6 where the x or z planes
    // weigh), the linear filter one 16 m cell further, the head up to half a
    // cell from its cell's centre; all inside MIST_CLEAR_CELLS.
    CHECK((MIST_RANGE_M + 0.5 * MIST_COARSE_M / 0.6 + 16.0 + 8.0) / 16.0 < static_cast<double>(MIST_CLEAR_CELLS));
    CHECK((MIST_SPLIT_M + 0.5 * MIST_FINE_M / 0.6) < MIST_RANGE_M);
    CHECK(MIST_SLICE_Y_M / MIST_Y_FROM < MIST_COARSE_M / 0.6);
    // The limit: m at most 1 per mille, half of what the march skips.
    CHECK(static_cast<double>(MIST_CLEAR_LIMIT) / 1.0e12 <= 0.001);
    CHECK(low_fog_mist_shader_code(true).find("if (m <= 0.002 ||") != std::string::npos);
    MistWindow w;
    w.cx = 100;
    w.cy = 100;
    w.n = 300;
    w.cells.assign(static_cast<std::size_t>(MIST_WINDOW) * MIST_WINDOW, MistCell{});
    const auto cell = [&w](int x, int y) -> MistCell& {
        return w.cells[static_cast<std::size_t>((y - w.y0()) * MIST_WINDOW + (x - w.x0()))];
    };
    const MistTime f{1000, 1000, 1000};
    CHECK(mist_clear(w, 100, 100, f, 1000));
    cell(105, 95).bog = 1;  // m = 1 per mille: clear
    CHECK(mist_clear(w, 100, 100, f, 1000));
    cell(105, 95).bog = 2;  // 2 per mille, inside the box: not clear
    CHECK_FALSE(mist_clear(w, 100, 100, f, 1000));
    CHECK(mist_clear(w, 99, 100, f, 1000));   // six cells away: outside the box
    CHECK(mist_clear(w, 100, 100, f, 0));     // no weather: none
    CHECK(mist_clear(w, 100, 100, MistTime{0, 1000, 1000}, 1000));  // bog's time factor 0
    cell(105, 95).fairy = 1000;               // cleared by the fairies (the texture holds 0)
    CHECK(mist_clear(w, 100, 100, f, 1000));
    cell(105, 95) = MistCell{};
    cell(100, 100).evil = 3;
    CHECK_FALSE(mist_clear(w, 100, 100, MistTime{0, 1000, 0}, 1000));
    CHECK(mist_clear(w, 100, 100, MistTime{1000, 300, 1000}, 1000));  // 3 x 300 = 0.9 per mille
    cell(100, 100) = MistCell{};
    cell(97, 104).water = 1000;
    CHECK_FALSE(mist_clear(w, 100, 100, MistTime{0, 0, 1000}, 1000));
    // Cells outside the map count as clear (the window holds 0 there).
    cell(97, 104) = MistCell{};
    cell(103, 100).bog = 1000;
    CHECK_FALSE(mist_clear(w, 100, 100, f, 1000));
    MistWindow edge = w;
    edge.n = 101;  // cell 103 is off the map
    CHECK(mist_clear(edge, 100, 100, f, 1000));
    CHECK(mist_clear(MistWindow{}, 100, 100, f, 1000));
}

TEST_CASE("U499 r10 --low-fog-lite: the lite text is the full text without the march") {
    const std::string plain = low_fog_shader_code();
    CHECK(low_fog_mist_shader_code(false) == plain);
    const std::string full = low_fog_mist_shader_code(true);
    // Take out what the march adds; the rest is the plain text, so with the
    // march adding nothing (tw = 0 or mist_on false) both draw the same.
    std::string back = full;
    const auto erase_span = [&back](const std::string& from, const std::string& to, bool keep_to) {
        const std::size_t a = back.find(from);
        REQUIRE(a != std::string::npos);
        const std::size_t b = back.find(to, a);
        REQUIRE(b != std::string::npos);
        back.erase(a, b - a + (keep_to ? 0 : to.size()));
    };
    const auto swap_once = [&back](const std::string& from, const std::string& to) {
        const std::size_t a = back.find(from);
        REQUIRE(a != std::string::npos);
        CHECK(back.find(from, a + 1) == std::string::npos);
        back.replace(a, from.size(), to);
    };
    {
        // The uniforms, through the end of the mist_gate line.
        const std::size_t a = back.find("global uniform float unmapped_wind_time;\n");
        REQUIRE(a != std::string::npos);
        const std::size_t g = back.find("uniform vec3 mist_gate = vec3(", a);
        REQUIRE(g != std::string::npos);
        back.erase(a, back.find('\n', g) + 1 - a);
    }
    erase_span("const int MIST_XZ_MAX", "void fragment() {\n", true);
    swap_once("\tfloat a = 0.0;\n\tfloat tl = 0.0;\n", "\tfloat a = 0.0;\n");
    swap_once("\t\ttl = density * p;\n\t\ta = 1.0 - exp(-tl);\n", "\t\ta = 1.0 - exp(-density * p);\n");
    erase_span("\tvec3 col = fog_colour;\n\tif (mist_on) {\n", "\t\t}\n\t}\n", false);
    swap_once("\tALBEDO = col;\n", "\tALBEDO = fog_colour;\n");
    CHECK(back == plain);
    // The march's block changes the colour and alpha only where its optical depth is above 0.
    const std::size_t blk = full.find("\tif (mist_on) {\n\t\tfloat tw = mist_tau(eye, dir, dist);\n\t\tif (tw > 0.0) {\n");
    CHECK(blk != std::string::npos);
    // Both texts take --sky-haze's patch the same way.
    const ShaderPatch pl = patch_sky_haze_pass(plain);
    const ShaderPatch pf = patch_sky_haze_pass(full);
    CHECK(pl.ok);
    CHECK(pf.ok);
    CHECK(pf.code.size() - full.size() == pl.code.size() - plain.size());
}

TEST_CASE("U501 r12 --attribute-names: globs, the list and the census key") {
    CHECK(name_glob_match("n#s3v#l0*", "n12s3v1l0t4"));
    CHECK(name_glob_match("n#s3v#l0*", "n12s3v1l0"));
    CHECK_FALSE(name_glob_match("n#s3v#l0*", "n12s13v1l0t4"));  // # is digits only
    CHECK_FALSE(name_glob_match("n#s3v#l0*", "n12s3v1l1t4"));
    CHECK_FALSE(name_glob_match("n#s3v#l0*", "ns3v1l0"));        // # needs one digit
    CHECK(name_glob_match("Sheet_*", "Sheet_17"));
    CHECK_FALSE(name_glob_match("Sheet_*", "Ribbons_17_0"));
    CHECK(name_glob_match("Ribbons_#_2", "Ribbons_17_2"));
    CHECK_FALSE(name_glob_match("Ribbons_#_2", "Ribbons_17_1"));
    CHECK(name_glob_match("*", ""));
    CHECK(name_glob_match("", ""));
    CHECK_FALSE(name_glob_match("", "a"));
    CHECK(name_glob_match("*l0*", "n1s2l0t3"));

    const auto v = parse_attribute_names("lod0=near:n#s#l0*+near:n#s#v#l0*,sheet=water:Sheet_*,reeds=cover:c#k10l*");
    REQUIRE(v);
    REQUIRE(v->size() == 3);
    CHECK((*v)[0].label == "lod0");
    REQUIRE((*v)[0].globs.size() == 2);
    CHECK((*v)[0].globs[1].glob == "n#s#v#l0*");
    CHECK((*v)[1].globs[0].root == CostRoot::water);
    CHECK(name_class_matches((*v)[0], CostRoot::near, "n4s7v2l0t1"));
    CHECK(name_class_matches((*v)[0], CostRoot::near, "n4s7l0t1"));
    CHECK_FALSE(name_class_matches((*v)[0], CostRoot::near, "n4s7l1t1"));
    CHECK_FALSE(name_class_matches((*v)[0], CostRoot::cover, "n4s7l0t1"));  // another root
    CHECK(name_class_matches((*v)[2], CostRoot::cover, "c9k10l1"));
    CHECK_FALSE(name_class_matches((*v)[2], CostRoot::cover, "c9k1l1"));
    for (const char* bad : {"", "a", "a=", "a=near", "a=near:", "a=sky:x", "=near:x", "A=near:x", "a=near:x,a=near:y", "a=near:x,"}) {
        CAPTURE(bad);
        CHECK_FALSE(parse_attribute_names(bad));
    }

    CHECK(name_kind_key(CostRoot::near, "n12s3v1l0t4") == "ns3v1l0");
    CHECK(name_kind_key(CostRoot::near, "n12s3l2") == "ns3l2");
    CHECK(name_kind_key(CostRoot::near, "n12i3") == "ni3");
    CHECK(name_kind_key(CostRoot::cover, "c7k10l1") == "ck10l1");
    CHECK(name_kind_key(CostRoot::water, "Ribbons_12_0") == "Ribbons");
    CHECK(name_kind_key(CostRoot::water, "Inland0_3") == "Inland0");
}

TEST_CASE("U502 r13 --small-plant-shadows: the small plants, the tile's distance and the switch") {
    // Shrubs and stumps under 2 m; the large bushes, every tree and rock not.
    std::vector<int> small;
    for (int slot = 0; slot < SPECIES_SLOTS; ++slot) {
        if (small_plant_slot(slot, SMALL_PLANT_MAX_HEIGHT_M)) {
            small.push_back(slot);
        }
    }
    CHECK(small == std::vector<int>{6, 7, 14, 15, 22});
    CHECK_FALSE(small_plant_slot(5, SMALL_PLANT_MAX_HEIGHT_M));   // broadleaf bush, 2.5 m
    CHECK_FALSE(small_plant_slot(23, SMALL_PLANT_MAX_HEIGHT_M));  // lilac, 3 m
    CHECK_FALSE(small_plant_slot(4, SMALL_PLANT_MAX_HEIGHT_M));   // young spruce: a tree
    CHECK_FALSE(small_plant_slot(-1, SMALL_PLANT_MAX_HEIGHT_M));
    CHECK_FALSE(small_plant_slot(SPECIES_SLOTS, SMALL_PLANT_MAX_HEIGHT_M));
    CHECK(small_plant_slot(5, 3.0f));

    CHECK(plan_distance_to_box(5.0, 5.0, 0.0, 0.0, 32.0, 32.0) == 0.0);
    CHECK(plan_distance_to_box(-3.0, 10.0, 0.0, 0.0, 32.0, 32.0) == 3.0);
    CHECK(plan_distance_to_box(10.0, 40.0, 0.0, 0.0, 32.0, 32.0) == 8.0);
    CHECK(plan_distance_to_box(35.0, 36.0, 0.0, 0.0, 32.0, 32.0) == 5.0);  // a corner: 3, 4, 5

    // 0: every tile casts, as before.
    CHECK(small_plant_tile_casts(false, 1.0e9, 0));
    CHECK(small_plant_tile_casts(true, 1.0e9, 0));
    // On within the range; off only beyond the range and the hysteresis.
    CHECK(small_plant_tile_casts(false, 20.0, 20));
    CHECK_FALSE(small_plant_tile_casts(false, 20.5, 20));
    CHECK(small_plant_tile_casts(true, 21.9, 20));
    CHECK_FALSE(small_plant_tile_casts(true, 22.1, 20));
    // Walking out and back across the edge switches once each way.
    bool c = true;
    int switches = 0;
    for (const double d : {19.0, 20.5, 21.5, 20.5, 22.5, 21.0, 20.2, 19.9, 20.4}) {
        const bool n = small_plant_tile_casts(c, d, 20);
        switches += n != c ? 1 : 0;
        c = n;
    }
    CHECK(switches == 2);
    CHECK(c);

    CHECK(parse_small_plant_shadows("0") == 0);
    CHECK(parse_small_plant_shadows("20") == 20);
    CHECK(parse_small_plant_shadows("500") == 500);
    for (const char* bad : {"", "-1", "501", "2.5", "on"}) {
        CAPTURE(bad);
        CHECK_FALSE(parse_small_plant_shadows(bad));
    }
}

TEST_CASE("U503 r13 --vr-lean: the set, the first split kept in metres, the toggle's two sets") {
    const LeanSet d = lean_default();
    CHECK(d.lod_scale == 350);
    CHECK(d.impostor_scale == 600);
    CHECK(d.shadow_distance == 250);
    CHECK(d.small_plant_shadows == 20);

    // The vr level's first split ends at 20 m of 400; at 250 m it still does.
    CHECK(shadow_split1_keep(50, 400, 250) == 80);
    CHECK(shadow_split1_keep(50, 400, 400) == 50);
    CHECK(shadow_split1_keep(100, 1500, 800) == 188);
    CHECK(shadow_split1_keep(50, 400, 10) == 900);  // capped
    CHECK(shadow_split1_keep(50, 400, 0) == 50);

    // Without --vr-lean nothing changes: the default resolves as before,
    // and --shadow-distance alone still scales the split with the distance.
    const QualitySettings vr = quality_settings(Quality::vr);
    CHECK(resolve_quality(Quality::vr, QualityOverrides{}).settings == vr);
    QualityOverrides plain;
    plain.shadow_distance = 250;
    CHECK(resolve_quality(Quality::vr, plain).settings.shadow_split1 == 50);

    // --vr-lean, then an option after it.
    QualityOverrides q;
    int small = 0;
    const LeanSet off = lean_of(q, small);
    lean_into(q, small, lean_default(), true);
    q.lod_scale = 400;  // --lod-scale 400 after --vr-lean
    const LeanSet on = lean_of(q, small);
    const ResolvedQuality r = resolve_quality(Quality::vr, q);
    CHECK(r.settings.lod_scale == 400);
    CHECK(r.settings.impostor_scale == 600);
    CHECK(r.settings.shadow_distance == 250);
    CHECK(r.settings.shadow_split1 == 80);
    CHECK(r.settings.shadow_distance * r.settings.shadow_split1 == vr.shadow_distance * vr.shadow_split1);  // 20 m both
    CHECK(r.settings.shadow_splits == vr.shadow_splits);
    CHECK(r.settings.shadow_atlas == vr.shadow_atlas);
    CHECK(small == 20);
    CHECK(r.overrides == std::vector<std::string>{"shadow-distance", "lod-scale", "impostor-scale"});
    // Off: the level's values to the last field; on again: the same set.
    lean_into(q, small, off, false);
    CHECK(small == 0);
    CHECK(resolve_quality(Quality::vr, q).settings == vr);
    CHECK(resolve_quality(Quality::vr, q).overrides.empty());
    lean_into(q, small, on, true);
    CHECK(resolve_quality(Quality::vr, q).settings == r.settings);
    // Options not in the set are kept through the toggle.
    q.far_end = 2000;
    lean_into(q, small, off, false);
    CHECK(resolve_quality(Quality::vr, q).settings.far_end == 2000);

    // Shrinking scales move the shaders first, growing ones the nodes first.
    CHECK_FALSE(lean_scale_grows(500, 800, 350, 600));
    CHECK(lean_scale_grows(350, 600, 500, 800));
    CHECK(lean_scale_grows(500, 800, 350, 900));
    CHECK_FALSE(lean_scale_grows(500, 800, 500, 800));
}

TEST_CASE("U504 r13 the right trigger switches --vr-lean: once a pull, focused only, the other inputs unchanged") {
    VrState s;
    VrInput in;
    in.focused = true;
    const VrGround g = [](double, double) { return 0.0; };
    const VrConfig cfg;
    const VrStart start;
    in.trigger_right = 0.9;
    VrEvents e = vr_step(s, in, 0.01, g, cfg, start);
    CHECK(e.lean_step);
    CHECK_FALSE(e.weather_step);
    CHECK_FALSE(e.time_step);
    CHECK_FALSE(vr_step(s, in, 0.01, g, cfg, start).lean_step);  // held: no second step
    in.trigger_right = 0.1;
    CHECK_FALSE(vr_step(s, in, 0.01, g, cfg, start).lean_step);
    in.trigger_right = 0.95;
    CHECK(vr_step(s, in, 0.01, g, cfg, start).lean_step);
    // The left trigger still steps the weather alone.
    in.trigger_right = 0.0;
    in.trigger_left = 0.9;
    e = vr_step(s, in, 0.01, g, cfg, start);
    CHECK(e.weather_step);
    CHECK_FALSE(e.lean_step);
    // Not focused: nothing.
    VrState u;
    VrInput out;
    out.trigger_right = 1.0;
    CHECK_FALSE(vr_step(u, out, 0.01, g, cfg, start).lean_step);
}
