// V3D-10 13.1: U124 to U131 (perf.hpp, stereo_proxy.hpp); U132 is in
// cover_test.cpp (it uses that file's fixture). U133 is not built: neither
// R4 nor R5 is built in this part.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "terrain/perf.hpp"
#include "terrain/stereo_proxy.hpp"
#include "terrain/terrain_data.hpp"

using namespace unmapped::terrain;

namespace {

constexpr double PI = 3.14159265358979323846;

Layout layout_of(int n) {
    std::string problem;
    const auto l = layout_for(n, n, problem);
    REQUIRE(l.has_value());
    return *l;
}

// A sloped hand-made ground: 100 m plus 1 m per 100 m east.
float ground(float X, float /*Z*/) { return 100.0f + X / 100.0f; }

PerfWorld world_of(const Layout& layout) {
    PerfWorld w;
    w.layout = &layout;
    w.forest_x = 275 * layout.n / 1024;
    w.forest_y = 865 * layout.n / 1024;
    w.forest_north = true;
    w.forest_found = true;
    w.forest_column = 275 * layout.n / 1024;
    w.peak_x = 600 * layout.n / 1024;
    w.peak_y = 300 * layout.n / 1024;
    w.peak_found = true;
    w.ground = ground;
    return w;
}

double wrap(double h) {
    double v = std::fmod(h, 360.0);
    return v < 0.0 ? v + 360.0 : v;
}

std::array<double, 2> cell_xz(const Layout& l, int x, int y) {
    // The test's own copy of cell_to_world: 16 m a cell about the centre.
    return {16.0 * (x - l.n / 2), 16.0 * (y - l.n / 2)};
}

double ground_d(double X) { return static_cast<double>(ground(static_cast<float>(X), 0.0f)); }

}  // namespace

TEST_CASE("U124 the camera paths: poses at frames 0, 1, 900 and the last, at 1024 and 2048") {
    for (const int n : {1024, 2048}) {
        const Layout l = layout_of(n);
        const PerfWorld w = world_of(l);
        for (int p = 0; p < PERF_PATH_COUNT; ++p) {
            const PerfPlan plan = plan_path(static_cast<PerfPath>(p), w);
            for (const int k : {0, 1, 900, plan.frames - 1}) {
                const PerfPose pose = path_pose(plan, k, w);
                const double t = k / 90.0;
                double x = 0, z = 0, y = 0, h = 0, pitch = 0;
                switch (static_cast<PerfPath>(p)) {
                    case PerfPath::walk:
                    case PerfPath::rough: {
                        const bool walk = p == 0;
                        const int cx = walk ? w.forest_x : 664 * n / 1024;
                        const int cy = walk ? w.forest_y : 440 * n / 1024;
                        const double h0 = walk ? 0.0 : 300.0;
                        const auto c = cell_xz(l, cx, cy);
                        x = c[0] + std::sin(h0 * PI / 180.0) * 2.0 * t;
                        z = c[1] - std::cos(h0 * PI / 180.0) * 2.0 * t;
                        y = ground_d(x) + 1.7;
                        h = wrap(h0 + 60.0 * std::sin(2.0 * PI * t / 8.0));
                        pitch = -5.0 + 10.0 * std::sin(2.0 * PI * t / 5.0);
                        CHECK(plan.frames == 3600);
                        break;
                    }
                    case PerfPath::mountain: {
                        const auto c = cell_xz(l, 568 * n / 1024, 392 * n / 1024);
                        const auto pk = cell_xz(l, w.peak_x, w.peak_y);
                        const double h0 = wrap(std::atan2(pk[0] - c[0], -(pk[1] - c[1])) * 180.0 / PI);
                        x = c[0];
                        z = c[1];
                        y = ground_d(c[0]) + 20.0;
                        h = wrap(h0 + 90.0 * std::sin(2.0 * PI * t / 20.0));
                        pitch = 15.0 - 10.0 * std::cos(2.0 * PI * t / 20.0);
                        CHECK(pitch >= 5.0 - 1e-9);
                        CHECK(pitch <= 25.0 + 1e-9);
                        CHECK(plan.frames == 1800);
                        break;
                    }
                    case PerfPath::far: {
                        const auto c = cell_xz(l, 512 * n / 1024, 700 * n / 1024);
                        x = c[0];
                        z = c[1];
                        y = 2500.0;
                        h = wrap(360.0 * t / 30.0);
                        pitch = -35.0;
                        CHECK(plan.frames == 2700);
                        break;
                    }
                    case PerfPath::fly: {
                        const auto c = cell_xz(l, w.forest_column, n - 1);
                        const double d = k <= 5400 ? 200.0 * t : 12000.0 + 800.0 * (t - 60.0);
                        x = c[0];
                        z = c[1] - std::min(d, 16.0 * (n - 1));
                        y = std::max(ground_d(x) + 60.0, 60.0);
                        h = 0.0;
                        pitch = -8.0;
                        break;
                    }
                    case PerfPath::shore:
                    case PerfPath::river:
                    case PerfPath::stream: {
                        // V3D-12 6.4 without the world's places: the map centre, heading 0.
                        const auto c = cell_xz(l, n / 2, n / 2);
                        x = c[0];
                        z = c[1];
                        y = ground_d(x) + 1.7;
                        h = wrap(70.0 * std::sin(2.0 * PI * t / 12.0));
                        pitch = (p == 7 ? -15.0 : -8.0) + 6.0 * std::sin(2.0 * PI * t / 7.0);
                        CHECK(plan.frames == 1800);
                        break;
                    }
                }
                CAPTURE(n);
                CAPTURE(p);
                CAPTURE(k);
                CHECK(static_cast<double>(pose.x) == doctest::Approx(x).epsilon(1e-5));
                CHECK(static_cast<double>(pose.z) == doctest::Approx(z).epsilon(1e-5));
                CHECK(static_cast<double>(pose.y) == doctest::Approx(y).epsilon(1e-5));
                CHECK(std::abs(wrap(static_cast<double>(pose.heading_deg) - h + 180.0) - 180.0) < 1e-3);
                CHECK(static_cast<double>(pose.pitch_deg) == doctest::Approx(pitch).epsilon(1e-5));
            }
            // Poses depend on the frame only: the same twice.
            const PerfPose a = path_pose(plan, 123, w);
            const PerfPose b = path_pose(plan, 123, w);
            CHECK(a.x == b.x);
            CHECK(a.heading_deg == b.heading_deg);
        }
    }
}

TEST_CASE("U125 P-fly's frame count, its end at the north edge, and the moves off sea and rock") {
    // 1024: 16,368 m; 12,000 m in 5,400 frames, then 4,368 m at 800/90 m a frame.
    CHECK(fly_frames(16.0f * 1023.0f) == 5400 + 492);
    CHECK(fly_frames(16.0f * 2047.0f) == 5400 + 2335);
    CHECK(fly_frames(16.0f * 511.0f) == 3680);
    CHECK(fly_frames(100000.0f) == 5400 + 2700);  // the 30 s cap
    for (const int n : {512, 1024, 2048}) {
        const Layout l = layout_of(n);
        const PerfWorld w = world_of(l);
        const PerfPlan plan = plan_path(PerfPath::fly, w);
        const PerfPose last = path_pose(plan, plan.frames - 1, w);
        const auto north = cell_xz(l, 0, 0);
        CHECK(static_cast<double>(last.z) >= north[1] - 1e-3);
        CHECK(static_cast<double>(last.z) - north[1] < 800.0 / 90.0 + 1e-3);
        CHECK(plan.cell_y == n - 1);
    }
    // A hand-made map of 16 cells: sea in the west half, rock at (12, 8).
    const auto usable = [](int x, int y) { return x >= 8 && !(x == 12 && y == 8); };
    CHECK(nearest_usable(16, usable, 10, 3) == std::array<int, 2>{10, 3});
    CHECK(nearest_usable(16, usable, 5, 6) == std::array<int, 2>{8, 6});
    // (12, 8) on rock: four cells at distance 1; the smaller row wins.
    CHECK(nearest_usable(16, usable, 12, 8) == std::array<int, 2>{12, 7});
    // Ties on the same row: the smaller column.
    const auto ring = [](int x, int y) { return (x == 3 && y == 5) || (x == 7 && y == 5); };
    CHECK(nearest_usable(16, ring, 5, 5) == std::array<int, 2>{3, 5});
    // A straight cell of a later ring nearer than a diagonal one found first.
    const auto diag = [](int x, int y) { return (x == 13 && y == 13) || (x == 10 && y == 14); };
    CHECK(nearest_usable(16, diag, 10, 10) == std::array<int, 2>{10, 14});  // 16 < 18
    const auto none = [](int, int) { return false; };
    CHECK(nearest_usable(16, none, 4, 4) == std::array<int, 2>{4, 4});
    // The plan names the cell used.
    const Layout l = layout_of(1024);
    PerfWorld w = world_of(l);
    w.usable = [](int x, int) { return x >= 700; };
    const PerfPlan rough = plan_path(PerfPath::rough, w);
    CHECK(rough.moved());
    CHECK(rough.cell_x == 700);
    CHECK(rough.cell_y == 440);
    CHECK(rough.asked_x == 664);
}

TEST_CASE("U126 percentiles: nearest rank on hand lists") {
    CHECK(percentile({}, 95) == 0);
    CHECK(percentile({7}, 50) == 7);
    CHECK(percentile({7}, 99) == 7);
    CHECK(percentile({9, 3}, 50) == 3);
    CHECK(percentile({9, 3}, 51) == 9);
    std::vector<std::uint64_t> h;
    for (std::uint64_t i = 100; i >= 1; --i) {
        h.push_back(i);  // unsorted: 100 down to 1
    }
    CHECK(percentile(h, 50) == 50);
    CHECK(percentile(h, 95) == 95);
    CHECK(percentile(h, 99) == 99);
    CHECK(percentile(h, 100) == 100);
    std::vector<std::uint64_t> big(3600, 5);
    big[17] = 40;
    big[2000] = 30;
    CHECK(percentile(big, 95) == 5);
    CHECK(percentile(big, 100) == 40);
    big.assign(3600, 0);
    for (std::size_t i = 0; i < big.size(); ++i) {
        big[i] = (i * 7919) % 3600;  // a permutation of 0 to 3599
    }
    CHECK(percentile(big, 95) == 3419);  // index ceil(0.95 * 3600) - 1 = 3419
    CHECK(percentile(big, 99) == 3563);
    CHECK(percentile({4, 4, 4, 2}, 50) == 4);  // ties
}

TEST_CASE("U127 the result line: every field in order, truncation, the verdict") {
    CHECK(ms_truncated(9099) == "9.0");
    CHECK(ms_truncated(9100) == "9.1");
    CHECK(ms_truncated(0) == "0.0");
    CHECK(ms_truncated(22299) == "22.2");
    PerfResult r;
    r.path = PerfPath::walk;
    r.map = 1024;
    r.quality = "vr";
    r.view = PerfView{1600, 900, 2064, 2208, false};
    r.virtual_display = true;
    r.adapter = "GPU X";
    r.driver = "1.4.1";
    r.refresh_hz = 60;
    for (int i = 0; i < 100; ++i) {
        PerfSample s;
        s.frame_us = 8000 + static_cast<std::uint64_t>(i) * 10;  // 8.00 to 8.99 ms
        s.gpu_us = 5000;
        s.render_cpu_us = 1500;
        s.main_us = 2500;
        s.calls = 1000 + static_cast<std::uint64_t>(i);
        s.triangles = 2000;
        s.objects = 300;
        r.samples.push_back(s);
    }
    r.samples[50].frame_us = 12000;
    r.memory_static_bytes = 512ull * 1024 * 1024 + 1024 * 1024 / 2;
    r.cells_late = 2;
    r.attach_max_us = 345;
    r.cell_x = 275;
    r.cell_y = 865;
    const std::string line = perf_line(r);
    CHECK(line ==
          "UNMAPPED-PERF v1: walk map 1024 quality vr view 1600x900 stereo 2064x2208 display virtual gpu \"GPU X\" driver \"1.4.1\" "
          "refresh 60: frames 100; frame median 8.4, p95 8.9, p99 8.9, max 12.0 ms, over 11.1 1, over 13.9 0, over 22.2 0 (excused 0); "
          "gpu median 5.0, p95 5.0 ms; render cpu median 1.5, p95 1.5 ms; main median 2.5, p95 2.5 ms; calls max 1099, "
          "triangles max 2000, objects max 300; memory static 512.5 MB; cells late 2, attach max 345 us; cell (275, 865)");
    std::vector<PerfResult> rs = {r};
    CHECK(perf_verdict("vr", rs).empty());
    CHECK(perf_summary_line("vr", r.view, rs) ==
          "UNMAPPED-PERF v1: summary vr 1600x900 stereo 2064x2208: walk p95 8.9, rough p95 -, mountain p95 -, far p95 -, fly max -, "
          "over 22.2 - (excused -); verdict met");
    // V1 by p99, V4 by the main thread.
    for (int i = 0; i < 2; ++i) {
        rs[0].samples[static_cast<std::size_t>(i)].frame_us = 11200;
    }
    CHECK(perf_verdict("vr", rs) == std::vector<std::string>{"V1"});
    rs[0].samples.assign(100, rs[0].samples[10]);
    for (auto& s : rs[0].samples) {
        s.main_us = 6100;
    }
    CHECK(perf_verdict("vr", rs) == std::vector<std::string>{"V4"});
    // V2 and V3.
    PerfResult far = r;
    far.path = PerfPath::far;
    far.samples.assign(100, r.samples[10]);
    far.samples[3].frame_us = 9500;
    far.samples[4].frame_us = 9500;
    far.samples[5].frame_us = 9500;
    far.samples[6].frame_us = 9500;
    far.samples[7].frame_us = 9500;
    far.samples[8].frame_us = 9500;  // 6 of 100 over 9.0: p95 9.5
    PerfResult fly = r;
    fly.path = PerfPath::fly;
    fly.samples.assign(1000, r.samples[10]);
    fly.samples[0].frame_us = 50000;  // frame 0 is not judged
    const std::vector<PerfResult> two = {far, fly};
    CHECK(perf_verdict("vr", two) == std::vector<std::string>{"V2"});
    std::vector<PerfResult> three = {fly};
    for (int i = 1; i <= 6; ++i) {
        three[0].samples[static_cast<std::size_t>(i)].frame_us = 11200;  // 7 of 1000 over 11.1 > 0.5 %
    }
    CHECK(perf_verdict("vr", three) == std::vector<std::string>{"V3"});
    three[0].samples.assign(1000, r.samples[10]);
    three[0].samples[500].frame_us = 22300;
    // Q-V3D-10-8 (V3D-11 task): its own times are 2.5 + 1.5 and 5.0 ms, so it
    // is excused and V3 is met; with the GPU at 11.1 ms it is not.
    CHECK(perf_verdict("vr", three).empty());
    CHECK(perf_line(three[0]).find("over 22.2 1 (excused 1)") != std::string::npos);
    CHECK(perf_summary_line("vr", r.view, three).find("fly max 22.3, over 22.2 1 (excused 1); verdict met") != std::string::npos);
    three[0].samples[500].gpu_us = 11100;
    CHECK(perf_verdict("vr", three) == std::vector<std::string>{"V3"});
    CHECK(perf_summary_line("vr", r.view, three).find("over 22.2 1 (excused 0); verdict missed: V3") != std::string::npos);
    three[0].samples[500].gpu_us = 5000;
    three[0].samples[500].main_us = 9700;  // main + render cpu 11.2 ms
    CHECK(perf_verdict("vr", three) == std::vector<std::string>{"V3"});
    CHECK(excused_frame(22201, 5000, 6099, 11099));
    CHECK_FALSE(excused_frame(22200, 0, 0, 0));
    CHECK_FALSE(excused_frame(30000, 5000, 6100, 0));
    // Flat: V6 by p99 over 16.7 ms.
    PerfResult flat = r;
    flat.quality = "flat";
    CHECK(perf_verdict("flat", std::vector<PerfResult>{flat}).empty());
    flat.samples.assign(100, r.samples[10]);
    flat.samples[0].frame_us = 17000;
    flat.samples[1].frame_us = 17000;
    CHECK(perf_verdict("flat", std::vector<PerfResult>{flat}) == std::vector<std::string>{"V6"});
    // A moved start and route B.
    r.moved = true;
    r.asked_x = 100;
    r.asked_y = 200;
    r.view.route_b = true;
    const std::string moved = perf_line(r);
    CHECK(moved.find(" stereo-b 2064x2208 ") != std::string::npos);
    const std::string tail = "; cell (275, 865) moved from (100, 200)";
    CHECK(moved.size() > tail.size());
    CHECK(moved.compare(moved.size() - tail.size(), tail.size(), tail) == 0);
    CHECK(perf_view_text(PerfView{1600, 900, 0, 0, false}) == "1600x900");
}

TEST_CASE("U128 the quality table: flat and vr columns, overrides, --look-v3d09 all") {
    const QualitySettings f = quality_settings(Quality::flat);
    CHECK(f.shadow_distance == 1500);
    CHECK(f.shadow_splits == 4);
    CHECK(f.veg_shadows == VegShadows::on);
    CHECK(f.ssao);
    CHECK(f.cover_radius == 128);
    CHECK(f.cover_density == 1000);
    CHECK(f.veg_radius == 2048);
    CHECK(f.instance_cap == 2000000);
    CHECK(f.far_end == 6000);
    CHECK(f.lod_scale == 1000);
    CHECK(f.fog);
    CHECK(f.render_scale == 1000);
    CHECK(f.alpha_edge == AlphaEdge::scissor);
    const QualitySettings v = quality_settings(Quality::vr);
    CHECK(v.shadow_distance == 400);
    CHECK(v.shadow_splits == 2);
    CHECK(v.veg_shadows == VegShadows::cards);
    CHECK(!v.ssao);
    CHECK(v.cover_radius == 88);
    CHECK(v.cover_density == 500);
    CHECK(v.veg_radius == 1536);
    CHECK(v.instance_cap == 1000000);
    CHECK(v.far_end == 4000);
    CHECK(v.lod_scale == 500);
    CHECK(v.fog);
    CHECK(v.render_scale == 870);
    CHECK(v.alpha_edge == AlphaEdge::scissor);
    // An explicit option wins over the level; one equal to the level is no override.
    QualityOverrides o;
    o.ssao = true;
    o.cover_radius = 88;  // equal to vr's (headset feedback 1): no override
    o.shadow_distance = 800;
    const ResolvedQuality r = resolve_quality(Quality::vr, o);
    CHECK(r.settings.ssao);
    CHECK(r.settings.shadow_distance == 800);
    CHECK(r.settings.cover_radius == 88);
    CHECK(r.overrides == std::vector<std::string>{"shadow-distance", "ssao"});
    CHECK(quality_status(Quality::vr, r.overrides, false) == "quality: vr; overrides shadow-distance, ssao");
    CHECK(quality_status(Quality::vr, {}, true) == "quality: vr from the next open");
    CHECK(quality_status(Quality::flat, {}, false) == "quality: flat");
    // --look-v3d09 all resolves as flat with no override: V3D-09's values.
    const ResolvedQuality v9 = resolve_quality(Quality::flat, QualityOverrides{});
    CHECK(v9.settings == f);
    CHECK(v9.overrides.empty());
    CHECK(quality_needs_reopen(f, v));
    QualitySettings same_far = f;
    same_far.ssao = false;
    CHECK(!quality_needs_reopen(f, same_far));
}

TEST_CASE("U129 option parsing and refusals of 6.1, 7.1 and 8.1") {
    CHECK(parse_perf_paths("all") ==
          std::vector<PerfPath>{PerfPath::walk, PerfPath::rough, PerfPath::mountain, PerfPath::far, PerfPath::fly});
    CHECK(parse_perf_paths("fly,walk") == std::vector<PerfPath>{PerfPath::walk, PerfPath::fly});  // the order of 5
    CHECK(!parse_perf_paths("walk,walk"));
    CHECK(!parse_perf_paths("walk,"));
    CHECK(!parse_perf_paths(""));
    CHECK(!parse_perf_paths("swim"));
    CHECK(std::string(PERF_PATHS_REFUSAL) == ": all, water, or a comma list of walk, rough, mountain, far, fly, shore, river, stream");  // V3D-12 6.4
    const std::vector<std::string> fine = {"--quality", "--stereo-proxy", "--fog", "--size"};
    CHECK(perf_conflict_refusal(fine).empty());
    const std::vector<std::string> bad = {"--pitch", "--screenshot"};
    CHECK(perf_conflict_refusal(bad) == "--perf cannot be combined with --screenshot");
    for (const char* option : PERF_CONFLICTS) {
        const std::vector<std::string> one = {option};
        CHECK(perf_conflict_refusal(one) == std::string("--perf cannot be combined with ") + option);
    }
    CHECK(parse_stereo_size("2064x2208") == std::array<int, 2>{2064, 2208});
    CHECK(parse_stereo_size("512x4096") == std::array<int, 2>{512, 4096});
    CHECK(!parse_stereo_size("511x600"));
    CHECK(!parse_stereo_size("600x4097"));
    CHECK(!parse_stereo_size("600"));
    CHECK(!parse_stereo_size("x600"));
    CHECK(!parse_stereo_size("-600x600"));
    CHECK(std::string(STEREO_SIZE_REFUSAL) == ": <w>x<h>, each 512 to 4096");
    CHECK(parse_quality("flat") == Quality::flat);
    CHECK(parse_quality("vr") == Quality::vr);
    CHECK(!parse_quality("high"));
    CHECK(std::string(QUALITY_REFUSAL) == ": flat or vr");
    CHECK(parse_look_v3d09("all"));
    CHECK(!parse_look_v3d09("shadows"));
    CHECK(std::string(LOOK_V3D09_REFUSAL) == ": all or reeds");
    CHECK(std::string(LOOK_V3D09_VR_REFUSAL) == "--look-v3d09 all cannot be combined with --quality vr");
    CHECK(parse_int_range("200", 200, 3000) == 200);
    CHECK(!parse_int_range("199", 200, 3000));
    CHECK(!parse_int_range("1e3", 200, 3000));
    CHECK(!parse_int_range("", 200, 3000));
    CHECK(parse_shadow_splits("2") == 2);
    CHECK(!parse_shadow_splits("3"));
    CHECK(parse_veg_shadows("cards") == VegShadows::cards);
    CHECK(!parse_veg_shadows("some"));
    CHECK(parse_on_off("off") == false);
    CHECK(!parse_on_off("no"));
    CHECK(parse_alpha_edge("scissor") == AlphaEdge::scissor);
    CHECK(!parse_alpha_edge("a2c"));
}

TEST_CASE("U130 stereo eyes: positions, projections and the head centre") {
    CHECK(eye_offset(0) == std::array<double, 3>{-0.0315, 0.0, 0.0});
    CHECK(eye_offset(1) == std::array<double, 3>{0.0315, 0.0, 0.0});
    CHECK(head_centre() == std::array<double, 3>{0.0, 0.0, 0.0});
    const double outer = std::tan(56.0 * PI / 180.0);
    const double inner = std::tan(48.0 * PI / 180.0);
    const double v = std::tan(49.0 * PI / 180.0);
    const EyeFrustum l = eye_frustum(0);
    const EyeFrustum r = eye_frustum(1);
    CHECK(l.left == doctest::Approx(-outer));
    CHECK(l.right == doctest::Approx(inner));
    CHECK(r.left == doctest::Approx(-inner));
    CHECK(r.right == doctest::Approx(outer));
    CHECK(l.top == doctest::Approx(v));
    CHECK(l.bottom == doctest::Approx(-v));
    // Horizontal 104 and vertical 98 degrees in all.
    CHECK((std::atan(outer) + std::atan(inner)) * 180.0 / PI == doctest::Approx(104.0));
    CHECK(2.0 * std::atan(v) * 180.0 / PI == doctest::Approx(98.0));
    for (int eye = 0; eye < 2; ++eye) {
        const EyeFrustum f = eye_frustum(eye);
        const auto m = eye_projection(eye, 1.0, 450000.0);
        CHECK(m[0] == doctest::Approx(2.0 / (f.right - f.left)));
        CHECK(m[5] == doctest::Approx(2.0 / (f.top - f.bottom)));
        CHECK(m[8] == doctest::Approx((f.right + f.left) / (f.right - f.left)));
        CHECK(m[9] == doctest::Approx(0.0));
        CHECK(m[11] == -1.0);
        CHECK(m[15] == 0.0);
        // A point on the outer edge of the near plane maps to x = -1 (left
        // eye) or +1 (right eye).
        const double edge = eye == 0 ? f.left : f.right;
        const double clip_x = m[0] * edge + m[8] * -1.0;
        const double clip_w = 1.0;
        CHECK(clip_x / clip_w == doctest::Approx(eye == 0 ? -1.0 : 1.0));
    }
    // The outer side is wider: the left eye's centre is shifted right.
    CHECK(eye_projection(0, 1.0, 100.0)[8] < 0.0);
    CHECK(eye_projection(1, 1.0, 100.0)[8] > 0.0);
    const auto rects = stereo_blit_rects(1600, 900, 2064, 2208);
    CHECK(rects[0][2] == rects[1][2]);
    CHECK(rects[0][0] + rects[0][2] == rects[1][0]);
    CHECK(rects[0][2] * 2 <= 1600);
    CHECK(rects[0][3] <= 900);
    CHECK(rects[0][2] == 800);
    CHECK(rects[0][3] == 855);
}

TEST_CASE("U131 picture_diff on hand images") {
    const int w = 10;
    const int h = 10;
    std::vector<std::uint8_t> a(3 * 100, 100);
    PictureDiff d = picture_diff(a, a, w, h);
    CHECK(d.same_size);
    CHECK(d.mean_abs == 0.0);
    CHECK(d.over16 == 0);
    CHECK(d.pass);
    std::vector<std::uint8_t> b = a;
    b[3 * 42 + 1] = 117;  // one pixel's green off by 17
    d = picture_diff(a, b, w, h);
    CHECK(d.over16 == 1);
    CHECK(d.over16_share == doctest::Approx(0.01));
    CHECK(d.mean_abs == doctest::Approx(17.0 / 300.0));
    CHECK(!d.pass);  // 1 % of the image over 16
    std::vector<std::uint8_t> c(a.size(), 101);  // a uniform shift of 1
    d = picture_diff(a, c, w, h);
    CHECK(d.mean_abs == doctest::Approx(1.0));
    CHECK(d.over16 == 0);
    CHECK(d.pass);
    std::vector<std::uint8_t> e(a.size(), 102);
    CHECK(!picture_diff(a, e, w, h).pass);  // mean 2
    CHECK(!picture_diff(a, std::vector<std::uint8_t>(10, 0), w, h).same_size);
}

// The bench's watchdog (as built after the real-display hang of
// 2026-11-30): it fires once armed and starved, never before it is armed,
// and not while beats come.
TEST_CASE("perf watchdog: fires only when armed and starved") {
    using namespace std::chrono_literals;
    CHECK(perf_hang_line("rough", "settle", "draw", 7) == "UNMAPPED-PERF v1: hang path rough phase settle in draw frame 7");
    {
        std::atomic<int> calls{0};
        std::string got;
        std::mutex m;
        PerfWatchdog wd(40, [&](const std::string& line) {
            const std::lock_guard<std::mutex> lock(m);
            got = line;
            ++calls;
        });
        wd.state("walk", "settle", 0);
        wd.stage("draw");
        std::this_thread::sleep_for(150ms);  // not armed: silent
        CHECK(calls.load() == 0);
        wd.arm();
        for (int i = 0; i < 10; ++i) {  // beating: silent
            std::this_thread::sleep_for(10ms);
            wd.beat();
        }
        CHECK(calls.load() == 0);
        wd.state("rough", "run", 12);
        for (int i = 0; i < 100 && calls.load() == 0; ++i) {
            std::this_thread::sleep_for(10ms);
        }
        CHECK(calls.load() == 1);
        CHECK(wd.fired());
        const std::lock_guard<std::mutex> lock(m);
        CHECK(got == "UNMAPPED-PERF v1: hang path rough phase run in draw frame 12");
    }
    {
        PerfWatchdog wd(60000, [](const std::string&) {});  // stops and joins at once
        wd.arm();
        CHECK(!wd.fired());
    }
}

// Headset feedback 2: the VR watchdog's lines and the frame log it reads
// (the runtime itself cannot be tested here).
TEST_CASE("U145 the VR watchdog: lines, frame log, firing") {
    using namespace std::chrono_literals;
    CHECK(vr_hang_line(VR_HANG_TIMEOUT_MS) ==
          "TerrainPreview: vr: the OpenXR runtime stopped answering (no frame for 10 s); quitting");
    CHECK(vr_hang_report(10000, "UNMAPPED-VR v1: map 1024 ...", 5) ==
          "TerrainPreview: vr: the OpenXR runtime stopped answering (no frame for 10 s); quitting\nUNMAPPED-VR v1: map 1024 ...\n");
    CHECK(vr_hang_report(10000, "", 7) ==
          "TerrainPreview: vr: the OpenXR runtime stopped answering (no frame for 10 s); quitting\nUNMAPPED-VR v1: watchdog: 7 frames recorded, no summary\n");
    CHECK(vr_end_line("session loss pending") == "TerrainPreview: vr: the OpenXR runtime reports session loss pending; quitting");
    CHECK(VR_HANG_EXIT != 0);
    CHECK(VR_LOST_EXIT != 0);

    VrFrameLog log;
    VrFrame f;
    f.interval_us = 11000;
    log.add(f);
    log.add(f);
    CHECK(log.size() == 2);
    const auto copy = log.try_copy(10);
    REQUIRE(copy.has_value());
    CHECK(copy->size() == 2);
    const std::vector<VrFrame> all = log.take();
    CHECK(all.size() == 2);
    CHECK(log.size() == 0);

    // The watchdog as the viewer sets it up: armed by drawn frames, fires
    // once frames stop; the summary line built from the log on its thread.
    VrFrameLog frames;
    std::atomic<int> calls{0};
    std::string report;
    std::mutex m;
    PerfWatchdog wd(40, [&](const std::string&) {
        VrSummary s;
        s.map = 512;
        s.quality = "vr";
        if (auto c = frames.try_copy(50)) {
            s.frames = std::move(*c);
        }
        const std::lock_guard<std::mutex> lock(m);
        report = vr_hang_report(40, vr_summary_line(s), frames.size());
        ++calls;
    });
    for (int i = 0; i < 10; ++i) {
        frames.add(f);
        wd.arm();
        std::this_thread::sleep_for(10ms);
    }
    CHECK(calls.load() == 0);
    for (int i = 0; i < 100 && calls.load() == 0; ++i) {
        std::this_thread::sleep_for(10ms);
    }
    CHECK(calls.load() == 1);
    const std::lock_guard<std::mutex> lock(m);
    CHECK(report.rfind("TerrainPreview: vr: the OpenXR runtime stopped answering (no frame for 0 s); quitting\nUNMAPPED-VR v1: map 512", 0) == 0);
}

TEST_CASE("U169 V3D-12 6.4 and 6.2: the water paths, --perf water and the water rows of the quality table") {
    CHECK(parse_perf_paths("water") == std::vector<PerfPath>{PerfPath::shore, PerfPath::river, PerfPath::stream});
    CHECK(parse_perf_paths("stream,walk") == std::vector<PerfPath>{PerfPath::walk, PerfPath::stream});
    CHECK(parse_perf_paths("all") ==
          std::vector<PerfPath>{PerfPath::walk, PerfPath::rough, PerfPath::mountain, PerfPath::far, PerfPath::fly});  // unchanged
    CHECK(!parse_perf_paths("water,walk"));
    CHECK(std::string(PERF_PATHS_REFUSAL) == ": all, water, or a comma list of walk, rough, mountain, far, fly, shore, river, stream");
    const Layout l = layout_of(1024);
    PerfWorld w = world_of(l);
    w.water[0] = std::array<float, 3>{100.0f, -200.0f, 90.0f};
    w.water[2] = std::array<float, 3>{-50.0f, 30.0f, 200.0f};
    const PerfPlan shore = plan_path(PerfPath::shore, w);
    CHECK(shore.x0 == 100.0f);
    CHECK(shore.z0 == -200.0f);
    CHECK(shore.heading0 == 90.0f);
    CHECK(shore.frames == 1800);
    CHECK(!shore.moved());
    const PerfPose s0 = path_pose(shore, 0, w);
    CHECK(s0.y == doctest::Approx(static_cast<double>(ground(100.0f, -200.0f) + 1.7f)));
    CHECK(s0.pitch_deg == doctest::Approx(-8.0));
    const PerfPose s3 = path_pose(shore, 270, w);  // t = 3 s: a quarter of the yaw period
    CHECK(s3.heading_deg == doctest::Approx(160.0));
    CHECK(s3.x == 100.0f);
    const PerfPlan stream = plan_path(PerfPath::stream, w);
    CHECK(path_pose(stream, 0, w).pitch_deg == doctest::Approx(-15.0));
    CHECK(path_pose(stream, 0, w).heading_deg == doctest::Approx(200.0));
    const QualitySettings f = quality_settings(Quality::flat);
    const QualitySettings v = quality_settings(Quality::vr);
    CHECK(f.water_fade == 1500);
    CHECK(!f.water_glint_soft);
    CHECK(v.water_fade == 800);
    CHECK(v.water_glint_soft);
    QualityOverrides o;
    o.water_fade = 2000;
    o.water_glint_soft = true;  // equal to vr's: no override
    const ResolvedQuality r = resolve_quality(Quality::vr, o);
    CHECK(r.settings.water_fade == 2000);
    CHECK(r.overrides == std::vector<std::string>{"water-fade"});
    // A water path counts under V1's bounds at vr.
    PerfResult wr;
    wr.path = PerfPath::river;
    wr.samples.assign(100, PerfSample{12000, 1000, 1000, 1000, 0, 0, 0});
    const std::vector<PerfResult> rs{wr};
    CHECK(perf_verdict("vr", rs) == std::vector<std::string>{"V1"});
    CHECK(perf_summary_line("vr", PerfView{1600, 900, 0, 0, false}, rs).find(", shore p95 -, river p95 12.0, stream p95 -; verdict missed: V1") !=
          std::string::npos);
}

// Headset feedback 4 (S): the first rendered frame has its own allowance of
// 60 s, then 10 s; the line says which ran out.
TEST_CASE("U177 the VR watchdog: first-frame allowance") {
    using namespace std::chrono_literals;
    CHECK(VR_FIRST_FRAME_TIMEOUT_MS == 60000);
    CHECK(vr_watchdog_timeout_ms(false) == 60000);
    CHECK(vr_watchdog_timeout_ms(true) == 10000);
    CHECK(vr_first_frame_line(VR_FIRST_FRAME_TIMEOUT_MS) == "TerrainPreview: vr: no first frame was rendered in 60 s; quitting");
    CHECK(vr_hang_report(60000, "", 0, false) ==
          "TerrainPreview: vr: no first frame was rendered in 60 s; quitting\nUNMAPPED-VR v1: watchdog: 0 frames recorded, no summary\n");
    CHECK(vr_hang_report(10000, "", 3, true) ==
          "TerrainPreview: vr: the OpenXR runtime stopped answering (no frame for 10 s); quitting\nUNMAPPED-VR v1: watchdog: 3 frames recorded, no summary\n");

    // The long allowance holds a first frame that is late but within it; once
    // the first frame is in, the short one applies (scaled: 400 ms and 40 ms).
    std::atomic<int> calls{0};
    {
        PerfWatchdog wd(400, [&](const std::string&) { ++calls; });
        wd.arm();
        std::this_thread::sleep_for(150ms);  // a slow first frame, inside 400 ms
        CHECK(calls.load() == 0);
        wd.set_timeout_ms(40);
        CHECK(wd.timeout_ms() == 40);
        wd.beat();
        for (int i = 0; i < 100 && calls.load() == 0; ++i) {
            std::this_thread::sleep_for(10ms);
        }
        CHECK(calls.load() == 1);
    }
    // No first frame within the long allowance: it fires.
    calls = 0;
    {
        PerfWatchdog wd(60, [&](const std::string&) { ++calls; });
        wd.arm();
        for (int i = 0; i < 100 && calls.load() == 0; ++i) {
            std::this_thread::sleep_for(10ms);
        }
        CHECK(calls.load() == 1);
    }
}

TEST_CASE("U320 V3D-14 4.4 lever 3: after a jump nodes are made as walking makes them, for three seconds") {
    // Before the tiers first settle: an eighth of the backlog, at least 128, no cap (the open).
    CHECK(node_ops_make(false, false, 0, 128, 384) == 128);
    CHECK(node_ops_make(false, true, 8000, 128, 384) == 1000);
    // Settled: an eighth, from 128 up to 384 ...
    CHECK(node_ops_make(true, false, 100, 128, 384) == 128);
    CHECK(node_ops_make(true, false, 2000, 128, 384) == 250);
    CHECK(node_ops_make(true, false, 8000, 128, 384) == 384);
    // ... and 128 at most after a jump.
    CHECK(node_ops_make(true, true, 8000, 128, 384) == 128);
    CHECK(node_ops_make(true, true, 100, 128, 384) == 128);
    // The window: set by a move past 100 m in a frame, counted down, never below 0; off keeps it at 0.
    CHECK(jump_cap_frames(0, 100.0, true) == 0);
    CHECK(jump_cap_frames(0, 100.5, true) == JUMP_CAP_FRAMES);
    CHECK(jump_cap_frames(5, 3000.0, true) == JUMP_CAP_FRAMES);
    CHECK(jump_cap_frames(5, 1.0, true) == 4);
    CHECK(jump_cap_frames(0, 1.0, true) == 0);
    CHECK(jump_cap_frames(0, 3000.0, false) == 0);
    CHECK(jump_cap_frames(0, std::nan(""), true) == 0);
    int left = JUMP_CAP_FRAMES;
    for (int i = 0; i < JUMP_CAP_FRAMES; ++i) {
        left = jump_cap_frames(left, 0.5, true);
    }
    CHECK(left == 0);
    CHECK(JUMP_CAP_FRAMES == 270);
}
