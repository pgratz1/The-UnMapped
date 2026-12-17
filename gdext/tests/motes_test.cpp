// V3D-14 6.14 (r9): fairy motes (motes.hpp). U350 anchoring, U351 the time
// of day, U352 placement and weight, U353 the stage clock and options, U354
// the shader, U355 the lighter fairy haze.

#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "terrain/atmosphere.hpp"
#include "terrain/look.hpp"
#include "terrain/moods.hpp"
#include "terrain/motes.hpp"

using namespace unmapped::terrain;

namespace {

// A field of n x n cells, all region 1; faerie land as asked.
struct FaeField {
    std::vector<std::uint16_t> region;
    MoodField f;
    explicit FaeField(int n, bool region_fae, std::vector<FairyFacts::Place> places = {}) : region(static_cast<std::size_t>(n * n), 1) {
        f.n = n;
        f.region = region;
        FairyFacts facts;
        facts.faeries = region_fae || !places.empty();
        if (region_fae) {
            facts.regions = {1};
        }
        facts.settlements = std::move(places);
        f.set_fairy(facts);
    }
};

std::int64_t centre_mm(int i, int n) { return 16000LL * i - 8000LL * n; }

using Key = std::tuple<int, int, std::uint32_t, int>;
std::set<Key> keys_of(const std::vector<Mote>& v) {
    std::set<Key> s;
    for (const Mote& m : v) {
        s.insert({m.cell.x, m.cell.y, m.id, static_cast<int>(m.kind)});
    }
    return s;
}

}  // namespace

TEST_CASE("V3D-14 U350: world anchoring") {
    const int n = 64;
    // The nearest cell centre, clamped to the map.
    CHECK(anchor_head_cell(centre_mm(10, n), centre_mm(20, n), n) == AnchorCell{10, 20});
    CHECK(anchor_head_cell(centre_mm(10, n) + 7999, centre_mm(20, n) - 8000, n) == AnchorCell{10, 20});
    CHECK(anchor_head_cell(centre_mm(10, n) + 8000, centre_mm(20, n) - 8001, n) == AnchorCell{11, 19});
    CHECK(anchor_head_cell(-10000000, 10000000, n) == AnchorCell{0, n - 1});
    CHECK(anchor_corner_mm(10, n) == centre_mm(10, n) - 8000);
    // 5 x 5 cells, row-major; fewer at the edge.
    const std::vector<AnchorCell> c = anchor_cells(AnchorCell{10, 20}, 2, n);
    REQUIRE(c.size() == 25);
    CHECK(c.front() == AnchorCell{8, 18});
    CHECK(c[1] == AnchorCell{9, 18});
    CHECK(c.back() == AnchorCell{12, 22});
    CHECK(anchor_cells(AnchorCell{0, 1}, 2, n).size() == 3 * 4);
    // Keys: deterministic, distinct by kind, cell and id; offsets inside the cell.
    std::set<std::uint64_t> seen;
    for (const std::uint64_t kind : {FIREFLY_KEY, SPARKLE_KEY}) {
        for (int x = 0; x < 6; ++x) {
            for (std::uint32_t id = 0; id < 20; ++id) {
                const std::uint64_t k = anchor_key(kind, AnchorCell{x, 3}, id);
                CHECK(k == anchor_key(kind, AnchorCell{x, 3}, id));
                seen.insert(k);
                const auto off = anchor_offset_mm(k);
                CHECK(off[0] >= 0);
                CHECK(off[0] < 16000);
                CHECK(off[1] >= 0);
                CHECK(off[1] < 16000);
            }
        }
    }
    CHECK(seen.size() == 2 * 6 * 20);
    CHECK(anchor_key(FIREFLY_KEY, AnchorCell{3, 4}, 0) != anchor_key(FIREFLY_KEY, AnchorCell{4, 3}, 0));
}

TEST_CASE("V3D-14 U351: the time of day") {
    const auto elev = [](const char* preset) {
        return sun_angles_shown(*parse_time(preset)).elevation_deg;
    };
    // The presets (sun_angles_shown).
    CHECK(firefly_time_permille(elev("night")) == 1000);
    CHECK(sparkle_time_permille(elev("night")) == 0);
    CHECK(firefly_time_permille(elev("twilight")) > 600);
    CHECK(firefly_time_permille(elev("twilight")) < 1000);
    CHECK(sparkle_time_permille(elev("twilight")) == 0);
    for (const char* p : {"dusk", "dawn"}) {
        CHECK(firefly_time_permille(elev(p)) > 100);
        CHECK(firefly_time_permille(elev(p)) < 300);
        CHECK(sparkle_time_permille(elev(p)) > 50);
        CHECK(sparkle_time_permille(elev(p)) < 300);
    }
    for (const char* p : {"morning", "noon", "afternoon"}) {
        CHECK(firefly_time_permille(elev(p)) == 0);
        CHECK(sparkle_time_permille(elev(p)) == 1000);
    }
    // The ramps at their ends and between (centidegrees, truncating).
    CHECK(firefly_time_permille(6.0) == 0);
    CHECK(firefly_time_permille(-8.0) == 1000);
    CHECK(firefly_time_permille(-1.0) == 500);
    CHECK(firefly_time_permille(3.6) == 171);
    CHECK(sparkle_time_permille(2.0) == 0);
    CHECK(sparkle_time_permille(14.0) == 1000);
    CHECK(sparkle_time_permille(8.0) == 500);
    CHECK(sparkle_time_permille(3.6) == 133);
    int last_f = 1001;
    int last_s = -1;
    for (int e = -3000; e <= 6000; e += 25) {
        const int f = firefly_time_permille(e / 100.0);
        const int s = sparkle_time_permille(e / 100.0);
        CHECK(f <= last_f);
        CHECK(s >= last_s);
        last_f = f;
        last_s = s;
    }
    // Caps: night 12 fireflies a cell, day 10 sparkles, dusk a few of each.
    CHECK(mote_caps(elev("night")) == MoteCaps{FIREFLY_PER_CELL, 0});
    CHECK(mote_caps(elev("noon")) == MoteCaps{0, SPARKLE_PER_CELL});
    const MoteCaps dusk = mote_caps(elev("dusk"));
    CHECK(dusk.firefly == FIREFLY_PER_CELL * 171 / 1000);
    CHECK(dusk.sparkle == SPARKLE_PER_CELL * 133 / 1000);
    CHECK(mote_caps(elev("twilight")).firefly > dusk.firefly);
    CHECK(mote_caps(elev("twilight")).firefly < FIREFLY_PER_CELL);
}

TEST_CASE("V3D-14 U352: placement and the fairy weight") {
    const int n = 64;
    const MoteCaps night = mote_caps(-30.0);
    const MoteCaps noon = mote_caps(40.0);
    const AnchorCell head{30, 30};
    const auto fixed = [](int w) { return WeightAt([w](std::int64_t, std::int64_t) { return w; }); };
    // Weight 0: nothing; 1000: every id of every cell; between: a share, nested.
    CHECK(motes_near(head, n, night, fixed(0)).empty());
    CHECK(motes_near(head, n, noon, fixed(0)).empty());
    CHECK(motes_near(head, n, night, fixed(1000)).size() == 25u * static_cast<unsigned>(FIREFLY_PER_CELL));
    CHECK(motes_near(head, n, noon, fixed(1000)).size() == 25u * static_cast<unsigned>(SPARKLE_PER_CELL));
    std::set<Key> prev;
    std::size_t last = 0;
    for (const int w : {100, 350, 600, 900, 1000}) {
        const std::vector<Mote> v = motes_near(head, n, night, fixed(w));
        const std::set<Key> s = keys_of(v);
        CHECK(std::includes(s.begin(), s.end(), prev.begin(), prev.end()));
        CHECK(v.size() >= last);
        prev = s;
        last = v.size();
        if (w == 350) {
            MESSAGE("U352 at weight 350: ", v.size(), " of ", 25 * FIREFLY_PER_CELL, " fireflies");
            CHECK(v.size() > 25u * FIREFLY_PER_CELL * 2 / 10);
            CHECK(v.size() < 25u * FIREFLY_PER_CELL * 5 / 10);
        }
    }
    // Deterministic, and a mote is the same whichever head cell holds it.
    const std::vector<Mote> a = motes_near(head, n, night, fixed(700));
    const std::vector<Mote> b = motes_near(head, n, night, fixed(700));
    REQUIRE(a.size() == b.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        CHECK(a[i].x_mm == b[i].x_mm);
        CHECK(a[i].z_mm == b[i].z_mm);
        CHECK(a[i].height_mm == b[i].height_mm);
        CHECK(a[i].phase == b[i].phase);
    }
    const std::vector<Mote> moved = motes_near(AnchorCell{31, 30}, n, night, fixed(700));
    int shared = 0;
    int want_shared = 0;
    for (const Mote& o : a) {
        want_shared += o.cell.x >= 29 ? 1 : 0;
    }
    for (const Mote& m : moved) {
        for (const Mote& o : a) {
            if (o.cell == m.cell && o.id == m.id && o.kind == m.kind) {
                CHECK(o.x_mm == m.x_mm);
                CHECK(o.height_mm == m.height_mm);
                ++shared;
            }
        }
    }
    CHECK(shared == want_shared);
    CHECK(shared > 0);
    // Places inside their cell, heights in the kind's band, phases in [0, 1).
    for (const Mote& m : motes_near(head, n, MoteCaps{FIREFLY_PER_CELL, SPARKLE_PER_CELL}, fixed(1000))) {
        CHECK(m.x_mm >= anchor_corner_mm(m.cell.x, n));
        CHECK(m.x_mm < anchor_corner_mm(m.cell.x, n) + 16000);
        CHECK(m.z_mm >= anchor_corner_mm(m.cell.y, n));
        CHECK(m.z_mm < anchor_corner_mm(m.cell.y, n) + 16000);
        const bool fly = m.kind == MoteKind::firefly;
        CHECK(m.height_mm >= (fly ? FIREFLY_LOW_MM : SPARKLE_LOW_MM));
        CHECK(m.height_mm < (fly ? FIREFLY_LOW_MM + FIREFLY_SPAN_MM : SPARKLE_LOW_MM + SPARKLE_SPAN_MM));
        for (const float p : m.phase) {
            CHECK(p >= 0.0f);
            CHECK(p < 1.0f);
        }
    }
    // The fairy weight from the field: none without faeries; the region's
    // 350 inside faerie land; a settlement's place near 1000, fading with
    // distance; equal to the bilinear of the kernel at a cell centre.
    FaeField none(n, false);
    FairyKernelCache cache;
    CHECK(fairy_weight_at(none.f, cache, centre_mm(30, n), centre_mm(30, n), MOOD_RADIUS_DEFAULT) == 0);
    FaeField land(n, true);
    cache.clear();
    CHECK(fairy_weight_at(land.f, cache, centre_mm(30, n) + 3456, centre_mm(30, n) - 777, MOOD_RADIUS_DEFAULT) == FAIRY_REGION_INDICATOR);
    CHECK(motes_near(head, n, night, [&](std::int64_t x, std::int64_t z) { return fairy_weight_at(none.f, cache, x, z, MOOD_RADIUS_DEFAULT); }).empty());
    const int n2 = 128;
    FaeField town(n2, false, {FairyFacts::Place{30, 30, 5}});
    cache.clear();
    const int at = fairy_weight_at(town.f, cache, centre_mm(30, n2), centre_mm(30, n2), MOOD_RADIUS_DEFAULT);
    CHECK(at == mood_kernel(town.f, 30, 30, MOOD_RADIUS_DEFAULT)[mi(Mood::fairy_standin)]);
    CHECK(at > 900);
    const int mid = fairy_weight_at(town.f, cache, centre_mm(30, n2) + 400000, centre_mm(30, n2), MOOD_RADIUS_DEFAULT);
    const int far = fairy_weight_at(town.f, cache, centre_mm(30, n2) + 1000000, centre_mm(30, n2), 160);
    CHECK(mid < at);
    CHECK(mid > 0);
    CHECK(far == 0);
    // Continuous: at most 1000 x 16 / R per 16 m, so no step at a cell edge.
    int worst = 0;
    int prev_w = fairy_weight_at(town.f, cache, centre_mm(30, n2), centre_mm(30, n2), 160);
    for (int s = 1; s <= 4000; ++s) {
        const int w = fairy_weight_at(town.f, cache, centre_mm(30, n2) + 250LL * s, centre_mm(30, n2), 160);
        worst = std::max(worst, std::abs(w - prev_w));
        prev_w = w;
    }
    CHECK(worst <= 1000 * 16 / 160 / 64 + 2);
}

TEST_CASE("V3D-14 U353: the stage clock and the options") {
    CHECK(stage_clock(ClockRun::interactive, std::nullopt, 12.5, 900) == 12.5);
    CHECK(stage_clock(ClockRun::frames, std::nullopt, 12.5, 900) == 10.0);
    CHECK(stage_clock(ClockRun::frozen, std::nullopt, 12.5, 900) == 0.0);
    CHECK(stage_clock(ClockRun::interactive, 3.0, 12.5, 900) == 3.0);
    CHECK(stage_clock(ClockRun::frozen, 1.0, 12.5, 900) == 1.0);
    CHECK(parse_wind_time("0") == 0.0);
    CHECK(parse_wind_time("1.5") == 1.5);
    CHECK(parse_wind_time("3600") == 3600.0);
    CHECK_FALSE(parse_wind_time("3601"));
    CHECK_FALSE(parse_wind_time("-1"));
    CHECK_FALSE(parse_wind_time("x"));
    CHECK_FALSE(parse_wind_time(""));
    CHECK(std::string(WIND_TIME_REFUSAL) == ": 0 to 3600");
}

TEST_CASE("V3D-14 U354: the motes' shader") {
    const std::string code = motes_shader_code();
    CHECK(code.find("TIME") == std::string::npos);  // R4: the stage clock only
    CHECK(code.find("global uniform float unmapped_wind_time") != std::string::npos);
    CHECK(code.find("global uniform vec3 unmapped_camera") != std::string::npos);  // R5: one head centre for both eyes
    CHECK(code.find("blend_add") != std::string::npos);
    CHECK(code.find("unshaded") != std::string::npos);
    CHECK(code.find("depth_draw_never") != std::string::npos);
    CHECK(code.find("depth_test_disabled") == std::string::npos);  // hidden by trees and ground
    CHECK(code.find("SCREEN_UV") == std::string::npos);            // no screen-space trick
    CHECK(code.find("INSTANCE_CUSTOM") != std::string::npos);
    CHECK(MOTE_NEAR_M >= 0.5);
    CHECK(MOTE_RADIUS_M - MOTE_FADE_M > MOTE_NEAR_FULL_M);
    CHECK(MOTE_HIDE_ABOVE_M > MOTE_RADIUS_M);
}

TEST_CASE("V3D-14 U355: the lighter fairy haze") {
    MoodBase b;
    b.fog_end = static_cast<double>(FOG8_END);
    b.fog_begin = static_cast<double>(FOG8_BEGIN);
    b.fog = {0.7, 0.75, 0.8};
    b.ambient_energy = 0.8;
    b.light = 1.0;
    MoodValues w{};
    w[mi(Mood::fairy_standin)] = 1000;
    const MoodLook l = mood_combine(b, w);
    const MoodLook none = mood_combine(b, MoodValues{});
    CHECK(l.fog_end == doctest::Approx(7000.0));
    CHECK(l.fog_begin == doctest::Approx(250.0));
    CHECK(l.sun_scatter == doctest::Approx(0.15));
    CHECK(l.ambient_energy == doctest::Approx(0.8 * 1.06));
    // Still a little haze (r8's 3,000 m gave 0.31), and well under the old.
    CHECK(l.sky_haze > 0.03);
    CHECK(l.sky_haze < 0.12);
    CHECK(none.sky_haze == 0.0);
    const double r8_500 = depth_fog_share(500.0, 100.0, 3000.0);
    const double r9_500 = depth_fog_share(500.0, 250.0, 7000.0);
    const double r8_1500 = depth_fog_share(1500.0, 100.0, 3000.0);
    const double r9_1500 = depth_fog_share(1500.0, 250.0, 7000.0);
    MESSAGE("U355 fairy fog share at 500 m: r8 ", r8_500, ", r9 ", r9_500, "; at 1500 m: r8 ", r8_1500, ", r9 ", r9_1500, "; sky haze r9 ", l.sky_haze);
    CHECK(r9_500 < 0.5 * r8_500);
    CHECK(r9_1500 < 0.5 * r8_1500);
}

TEST_CASE("V3D-14 U360: r10 fireflies about 35 % more at night, twilight and dusk; sparkles unchanged") {
    const auto elev = [](const char* preset) { return sun_angles_shown(*parse_time(preset)).elevation_deg; };
    // r9's caps per cell: night 18, twilight 12, dusk 3; sparkles 14 by day, 1 at dusk.
    CHECK(FIREFLY_PER_CELL == 24);
    CHECK(SPARKLE_PER_CELL == 14);
    const int before[3] = {18, 12, 3};
    const char* when[3] = {"night", "twilight", "dusk"};
    for (int i = 0; i < 3; ++i) {
        const int now = mote_caps(elev(when[i])).firefly;
        const std::string w(when[i]);
        MESSAGE("U360 ", w, ": ", before[i], " -> ", now, " fireflies a cell");
        CHECK(now * 100 >= before[i] * 130);
        CHECK(now * 100 <= before[i] * 145);
    }
    CHECK(mote_caps(elev("noon")).sparkle == 14);
    CHECK(mote_caps(elev("dusk")).sparkle == 1);
    CHECK(mote_caps(elev("dawn")).firefly == mote_caps(elev("dusk")).firefly);
}
