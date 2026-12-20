// Headset feedback 3: the boulder footprints (items N and O), the ground
// line of a model with roots (L) and the impostor switch's scale (M).
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

#include "terrain/boulders.hpp"
#include "terrain/cover.hpp"
#include "terrain/detail.hpp"
#include "terrain/perf.hpp"
#include "terrain/rock_footprint.hpp"
#include "terrain/species.hpp"
#include "terrain/vegetation.hpp"

using namespace unmapped::terrain;

namespace {

constexpr int N = 512;

std::size_t at(int x, int y) { return static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x); }

// A rough ridge at x = 384 (boulders) with woods and grass on its flanks.
struct Fixture {
    Layout layout;
    std::vector<std::int16_t> e;
    std::vector<std::uint16_t> depth;
    std::vector<std::uint8_t> water;
    std::vector<float> heights;
    GroundCells cells;
    std::vector<std::uint32_t> control;
    std::vector<std::uint8_t> colour;
    DetailPlan plan;
    GroundField field;
    std::vector<std::uint32_t> fine_control;
    BoulderInputs boulders;
    RockShapes shapes;
    RockExclusion ex;
    VegetationInputs veg;
    CoverInputs cover;

    Fixture() {
        std::string problem;
        layout = *layout_for(N, N, problem);
        const std::size_t t = static_cast<std::size_t>(N) * N;
        e.assign(t, 500);
        depth.assign(t, 0);
        water.assign(t, 0);
        cells.type.assign(t, 2);
        cells.painted.assign(t, 0);
        cells.rock.assign(t, 0);
        cells.snow.assign(t, 0);
        cells.rock_variant.assign(t, 11);
        cells.snow_line.assign(t, 0);
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int d = std::abs(x - 384);
                if (d < 60) {
                    e[at(x, y)] = static_cast<std::int16_t>(500 + (60 - d) * 60);
                    cells.type[at(x, y)] = d < 12 ? 9 : d < 36 ? 7 : 2;
                    cells.rock[at(x, y)] = d < 12 ? 255 : 0;
                }
                if (y < 20) {
                    water[at(x, y)] = 3;
                    e[at(x, y)] = -100;
                    cells.type[at(x, y)] = 14;
                }
            }
        }
        heights.resize(t);
        for (std::size_t i = 0; i < t; ++i) {
            heights[i] = static_cast<float>(e[i]) / 10.0f;
        }
        control = build_control(layout, cells);
        colour.assign(4 * t, 128);
        plan = make_detail_plan(layout, 4, 42, e, depth, cells, water, std::vector<PadPlace>{}, control, colour, true, Look{});
        const DetailBuffers b = build_detail_buffers(plan, 4, true);
        field.layout = fine_layout(layout, 4);
        field.heights = b.heights;
        field.f = 4;
        fine_control = b.control;
        boulders.layout = &layout;
        boulders.elevation = e;
        boulders.water = water;
        boulders.cells = &cells;
        boulders.plan = &plan;
        boulders.field = &field;
        boulders.seed = 42;
        for (int shape = 0; shape < BOULDER_SHAPES; ++shape) {
            const MeshData m = build_boulder_mesh(shape, 0);
            std::vector<RockPoint> v;
            for (std::size_t i = 0; i + 3 <= m.positions.size(); i += 3) {
                v.push_back({m.positions[i], m.positions[i + 1], m.positions[i + 2]});
            }
            shapes.samples[static_cast<std::size_t>(shape)] = rock_samples(v);
        }
        ex = RockExclusion{&boulders, &shapes};
        veg.layout = &layout;
        veg.heights = heights;
        veg.elevation = e;
        veg.water = water;
        veg.cells = &cells;
        veg.seed = 42;
        veg.ground = &field;
        cover.layout = &layout;
        cover.elevation = e;
        cover.water = water;
        cover.cells = &cells;
        cover.field = &field;
        cover.control = fine_control;
        cover.plan = &plan;
        cover.seed = 42;
    }
};

const Fixture& fixture() {
    static const Fixture f;
    return f;
}

GroundField flat_field(float h) {
    std::string problem;
    const Layout l = *layout_for(N, N, problem);
    return coarse_field(l, std::vector<float>(static_cast<std::size_t>(N) * N, h));
}

// A trunk of radius r from y0 to y1 as 16-sided rings every `step` metres,
// triangulated, appended to v and idx; the radius at each ring by rad(y).
template <class Radius>
void add_tube(std::vector<std::array<float, 3>>& v, std::vector<std::int32_t>& idx, float y0, float y1, float step, Radius rad) {
    const int rings = static_cast<int>(std::lround((y1 - y0) / step)) + 1;
    const auto base = static_cast<std::int32_t>(v.size());
    for (int r = 0; r < rings; ++r) {
        const float y = y0 + step * static_cast<float>(r);
        for (int k = 0; k < 16; ++k) {
            const float a = 6.2831853f * static_cast<float>(k) / 16.0f;
            v.push_back({rad(y) * std::cos(a), y, rad(y) * std::sin(a)});
        }
    }
    for (int r = 0; r + 1 < rings; ++r) {
        for (int k = 0; k < 16; ++k) {
            const std::int32_t a = base + r * 16 + k;
            const std::int32_t b = base + r * 16 + (k + 1) % 16;
            idx.insert(idx.end(), {a, b, a + 16, b, b + 16, a + 16});
        }
    }
}

}  // namespace

TEST_CASE("U146 rock_samples: the farthest vertex per direction and height band") {
    CHECK(rock_samples({}).empty());
    const MeshData m = build_boulder_mesh(0, 0);
    std::vector<RockPoint> v;
    for (std::size_t i = 0; i + 3 <= m.positions.size(); i += 3) {
        v.push_back({m.positions[i], m.positions[i + 1], m.positions[i + 2]});
    }
    const std::vector<RockPoint> s = rock_samples(v);
    CHECK(!s.empty());
    CHECK(s.size() <= static_cast<std::size_t>(FOOTPRINT_DIRS * FOOTPRINT_LAYERS));
    float far = 0.0f;
    float far_s = 0.0f;
    for (const RockPoint& p : v) {
        far = std::max(far, std::hypot(p[0], p[2]));
    }
    for (const RockPoint& p : s) {
        far_s = std::max(far_s, std::hypot(p[0], p[2]));
        CHECK(std::find(v.begin(), v.end(), p) != v.end());
    }
    CHECK(far_s == far);
}

TEST_CASE("U147 boulder_footprint: the outline above the ground, as placed") {
    const GroundField g = flat_field(10.0f);
    const MeshData m = build_boulder_mesh(1, 0);
    std::vector<RockPoint> v;
    for (std::size_t i = 0; i + 3 <= m.positions.size(); i += 3) {
        v.push_back({m.positions[i], m.positions[i + 1], m.positions[i + 2]});
    }
    const std::vector<RockPoint> s = rock_samples(v);
    Boulder b;
    b.x = 40.0f;
    b.z = -24.0f;
    b.d = 2.0f;
    b.shape = 1;
    b.y = 10.0f - 0.3f * boulder_height(1) * b.d;
    const BoulderFootprint f = boulder_footprint(b, s, g);
    CHECK(f.reach > 0.5f);
    CHECK(f.reach <= 0.5f * b.d * 1.5f);
    for (const float r : f.r) {
        CHECK(r > 0.2f);
    }
    CHECK(footprint_covers(f, b.x, b.z, 0.0f));
    CHECK(footprint_covers(f, b.x + 0.2f, b.z - 0.1f, 0.0f));
    CHECK_FALSE(footprint_covers(f, b.x + f.reach + 0.05f, b.z, 0.0f));
    CHECK(footprint_covers(f, b.x + f.reach + 0.05f, b.z, 0.1f));
    // Yaw turns the outline with the boulder: the same point relative to the
    // boulder's own axes stays inside.
    Boulder t = b;
    t.yaw1024 = 256;  // a quarter turn
    const BoulderFootprint ft = boulder_footprint(t, s, g);
    CHECK(std::abs(ft.reach - f.reach) < 0.05f);
    // Buried whole: no footprint.
    Boulder deep = b;
    deep.y = -50.0f;
    const BoulderFootprint fd = boulder_footprint(deep, s, g);
    CHECK(fd.reach == 0.0f);
    CHECK_FALSE(footprint_covers(fd, b.x, b.z, 0.5f));
}

TEST_CASE("U148 trees and cover give way to boulders; the rest keep their draws") {
    const Fixture& f = fixture();
    // The ridge's flank: woods (2), mountain grass (7) and rock (9).
    const int x0 = 340;
    const int x1 = 430;
    const int y0 = 200;
    const int y1 = 240;
    const RockIndex rocks(f.ex, x0 - 1, y0 - 1, x1 + 1, y1 + 1);
    REQUIRE(rocks.size() > 50);
    const std::vector<Candidate> all = place_candidates(f.veg, x0, y0, x1, y1);
    VegetationInputs with = f.veg;
    with.rocks = &f.ex;
    const std::vector<Candidate> kept = place_candidates(with, x0, y0, x1, y1);
    const std::vector<Candidate> again = place_candidates(with, x0, y0, x1, y1);
    REQUIRE(kept.size() == again.size());
    for (std::size_t i = 0; i < kept.size(); ++i) {
        CHECK(kept[i].instance.hash == again[i].instance.hash);
    }
    std::set<std::uint64_t> all_h;
    for (const Candidate& c : all) {
        all_h.insert(c.instance.hash);
    }
    std::uint64_t dropped_trees = 0;
    for (const Candidate& c : kept) {
        CHECK(all_h.count(c.instance.hash) == 1);  // the same draws: a subset
        if (c.kind != 3) {
            const float m = TREE_ROCK_MARGIN_M[c.kind] * static_cast<float>(c.instance.scale_pm) / 1000.0f;
            CHECK_FALSE(rocks.covers(c.instance.x, c.instance.z, m));
        }
    }
    for (const Candidate& c : all) {
        if (c.kind != 3) {
            const float m = TREE_ROCK_MARGIN_M[c.kind] * static_cast<float>(c.instance.scale_pm) / 1000.0f;
            dropped_trees += rocks.covers(c.instance.x, c.instance.z, m) ? 1u : 0u;
        }
    }
    CHECK(dropped_trees > 0);
    CHECK(all.size() - kept.size() == dropped_trees);
    // Cover: cover cells over the same flank.
    CoverInputs cw = f.cover;
    cw.rocks = &f.ex;
    std::uint64_t dropped = 0;
    std::uint64_t left = 0;
    for (int j = 101; j < 119; j += 3) {
        for (int i = 172; i < 212; i += 3) {
            const auto a = cover_candidates_v9(f.cover, i, j, CoverV9{});
            const auto b = cover_candidates_v9(cw, i, j, CoverV9{});
            const RockIndex r(f.ex, 2 * i - 2, 2 * j - 2, 2 * i + 5, 2 * j + 5);
            for (std::size_t k = 0; k < a.size(); ++k) {
                std::uint64_t in_rock = 0;
                for (const CoverInstance& c : a[k]) {
                    in_rock += r.covers(c.x, c.z, COVER_ROCK_MARGIN_M) ? 1u : 0u;
                }
                for (const CoverInstance& c : b[k]) {
                    left += r.covers(c.x, c.z, COVER_ROCK_MARGIN_M) ? 1u : 0u;
                }
                CHECK(a[k].size() - b[k].size() == in_rock);
                dropped += in_rock;
            }
        }
    }
    CHECK(dropped > 0);
    CHECK(left == 0);
}

TEST_CASE("U149 model_ground_line: where the roots meet the trunk") {
    // A 12 m trunk of radius 0.3 m with a root flare from 1.2 m at the
    // bottom to the trunk at 0.4 m, rings every 0.5 m above it.
    std::vector<std::array<float, 3>> v;
    std::vector<std::int32_t> idx;
    add_tube(v, idx, 0.0f, 0.4f, 0.1f, [](float y) { return 0.3f + 0.9f * (1.0f - y / 0.4f) * (1.0f - y / 0.4f); });
    add_tube(v, idx, 0.4f, 12.4f, 0.5f, [](float) { return 0.3f; });
    const GroundLine g = model_ground_line(lower_surface_points(v, idx), v);
    CHECK(g.lift > 0.15f);
    CHECK(g.lift < 0.35f);
    CHECK(std::abs(g.trunk_r - 0.3f) < 0.03f);
    CHECK(g.base_r > 1.0f);
    CHECK(g.detail >= ROOT_DETAIL_MIN);
    REQUIRE(!g.ring.empty());
    for (const auto& p : g.ring) {
        CHECK(std::abs(p[1] - g.lift) <= 0.5f * ROOT_SLICE_M + 1e-4f);
        CHECK(std::hypot(p[0], p[2]) < 0.55f);
    }
    // The same flare as a coarse taper (rings 0.5 m apart, as the LOLIPOP
    // oaks): no more vertices under the line than in the trunk, no roots.
    std::vector<std::array<float, 3>> tv;
    std::vector<std::int32_t> ti;
    add_tube(tv, ti, 0.0f, 12.0f, 0.5f, [](float y) { return y < 0.4f ? 0.3f + 0.9f * (1.0f - y / 0.4f) * (1.0f - y / 0.4f) : 0.3f; });
    const GroundLine taper = model_ground_line(lower_surface_points(tv, ti), tv);
    CHECK(taper.lift == 0.0f);
    CHECK(taper.ring.empty());
    // A plain trunk: no line, so the model stands as before.
    std::vector<std::array<float, 3>> c;
    std::vector<std::int32_t> ci;
    add_tube(c, ci, 0.0f, 12.0f, 0.5f, [](float) { return 0.3f; });
    const GroundLine none = model_ground_line(lower_surface_points(c, ci));
    CHECK(none.lift == 0.0f);
    CHECK(none.ring.empty());
    // The override.
    const GroundLine o = ground_line_at(lower_surface_points(v, idx), 0.25f);
    CHECK(o.lift == 0.25f);
    CHECK(!o.ring.empty());
    CHECK(ground_line_at(lower_surface_points(v, idx), 0.0f).ring.empty());
    // Edge points: a coarse mesh gains points between its rings.
    CHECK(lower_surface_points(c, ci).size() > c.size() * 4);
}

TEST_CASE("U150 settle_foot: the ground line's ring at the drawn ground") {
    const GroundField g = flat_field(20.0f);
    Instance in;
    in.x = 8.0f;
    in.z = 8.0f;
    in.drawn = 20.0f;
    in.scale_pm = 1000;
    float f[16];
    instance_floats(in, 0, 0, 1.0f, f);
    const std::vector<std::array<float, 3>> foot = {{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    const std::vector<std::array<float, 3>> ring = {{0.3f, 0.3f, 0.0f}, {-0.3f, 0.3f, 0.0f}, {0.0f, 0.3f, 0.3f}};
    CHECK(std::abs(settle_foot(g, f, foot, {}, 1.0f, 20.0f) - 20.0f) < 1e-4f);  // no roots: as before
    CHECK(std::abs(settle_foot(g, f, foot, {}, 1.0f, 20.0f, ring, 0.3f) - 19.7f) < 1e-4f);
    in.scale_pm = 1500;
    instance_floats(in, 0, 0, 1.0f, f);
    CHECK(std::abs(settle_foot(g, f, foot, {}, 1.0f, 20.0f, ring, 0.3f) - (20.0f - 0.45f)) < 1e-4f);
}

TEST_CASE("U151 quality: the impostor switch's own scale") {
    CHECK(quality_settings(Quality::flat).impostor_scale == 1000);
    CHECK(quality_settings(Quality::vr).impostor_scale == 800);
    CHECK(quality_settings(Quality::vr).lod_scale == 500);
    QualityOverrides o;
    o.impostor_scale = 1300;
    const ResolvedQuality r = resolve_quality(Quality::vr, o);
    CHECK(r.settings.impostor_scale == 1300);
    REQUIRE(r.overrides.size() == 1);
    CHECK(r.overrides[0] == "impostor-scale");
}

TEST_CASE("U341 (V3D-14 r9 6.13) settle_boulder: the underside under the ground for the tilt, never raised, bounded") {
    // A wide, flat model (like the namaqualand slab): a disc of radius 0.8 at
    // the bottom, a dome above, unit size.
    std::vector<RockPoint> v;
    for (int k = 0; k < 32; ++k) {
        const float a = 6.2831853f * static_cast<float>(k) / 32.0f;
        v.push_back({0.8f * std::cos(a), 0.0f, 0.8f * std::sin(a)});
        v.push_back({0.75f * std::cos(a), 0.05f, 0.75f * std::sin(a)});
        v.push_back({0.6f * std::cos(a), 0.3f, 0.6f * std::sin(a)});
        v.push_back({0.3f * std::cos(a), 0.5f, 0.3f * std::sin(a)});
    }
    v.push_back({0.0f, 0.55f, 0.0f});
    const std::vector<RockPoint> s = rock_samples(v);
    REQUIRE(!s.empty());
    std::string problem;
    const Layout l = *layout_for(N, N, problem);
    // Ground rising 0.25 m per m along x.
    std::vector<float> h(static_cast<std::size_t>(N) * N);
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            h[at(x, y)] = 100.0f + 0.25f * 16.0f * static_cast<float>(x - N / 2);
        }
    }
    const GroundField slope = coarse_field(l, h);
    const GroundField flat = flat_field(10.0f);
    auto lowest_band_above = [&](const Boulder& b, const GroundField& g) {
        // The largest height of a band sample over the drawn ground.
        const std::vector<float> m = boulder_buffer(std::span<const Boulder>(&b, 1));
        float lo = 1e9f, hi = -1e9f;
        for (const RockPoint& q : s) {
            lo = std::min(lo, q[1]);
            hi = std::max(hi, q[1]);
        }
        float worst = -1e9f;
        for (const RockPoint& q : s) {
            if (q[1] > lo + BOULDER_UNDERSIDE_SHARE * (hi - lo)) {
                continue;
            }
            const float px = m[0] * q[0] + m[1] * q[1] + m[2] * q[2] + m[3];
            const float py = m[4] * q[0] + m[5] * q[1] + m[6] * q[2] + m[7];
            const float pz = m[8] * q[0] + m[9] * q[1] + m[10] * q[2] + m[11];
            worst = std::max(worst, py - ground_drawn(g, px, pz));
        }
        return worst;
    };
    int reduced = 0;
    int kept = 0;
    for (int k = 0; k < 64; ++k) {
        Boulder b;
        b.x = 8.0f * static_cast<float>(k % 8) - 30.0f;
        b.z = 8.0f * static_cast<float>(k / 8) - 30.0f;
        b.d = 0.5f + 0.1f * static_cast<float>(k);
        b.yaw1024 = static_cast<std::uint16_t>((k * 97) % 1024);
        b.tilt_x = -20.0f + 40.0f * static_cast<float>((k * 37) % 64) / 63.0f;
        b.tilt_z = -20.0f + 40.0f * static_cast<float>((k * 23) % 64) / 63.0f;
        for (const GroundField* g : {&flat, &slope}) {
            Boulder p = b;
            p.y = ground_height(*g, p.x, p.z) - 0.3f * boulder_height(1) * p.d;
            Boulder q = p;
            settle_boulder(q, s, *g);
            // Never raised, never sunk past the bound; the tilt only shrinks, by a listed step.
            CHECK(q.y <= p.y);
            CHECK(q.y >= p.y - BOULDER_TILT_SINK_MAX * p.d - 1e-4f);
            CHECK(std::abs(q.tilt_x) <= std::abs(p.tilt_x));
            CHECK(std::abs(q.tilt_z) <= std::abs(p.tilt_z));
            bool listed = false;
            for (const int st : BOULDER_TILT_STEPS) {
                listed = listed || (std::abs(q.tilt_x - p.tilt_x * static_cast<float>(st) / 1000.0f) < 1e-4f &&
                                    std::abs(q.tilt_z - p.tilt_z * static_cast<float>(st) / 1000.0f) < 1e-4f);
            }
            CHECK(listed);
            (q.tilt_x == p.tilt_x && q.tilt_z == p.tilt_z ? kept : reduced) += 1;
            // Whenever the bound is not reached, the underside lies under the ground.
            if (q.y > p.y - BOULDER_TILT_SINK_MAX * p.d + 1e-4f) {
                CHECK(lowest_band_above(q, *g) <= -BOULDER_UNDERSIDE_BURY_M + 1e-3f);
            }
            // Deterministic.
            Boulder r = p;
            settle_boulder(r, s, *g);
            CHECK(r.y == q.y);
            CHECK(r.tilt_x == q.tilt_x);
        }
    }
    // Some keep their tilt; the steepest tilts of this wide piece are reduced.
    CHECK(kept > 0);
    CHECK(reduced > 0);
    // An untilted boulder on flat ground keeps its height (its band is already buried).
    Boulder f;
    f.x = 4.0f;
    f.z = 4.0f;
    f.d = 2.0f;
    f.y = 10.0f - 0.3f * boulder_height(1) * f.d;
    Boulder g = f;
    settle_boulder(g, s, flat);
    CHECK(g.y == f.y);
    // No samples: unchanged.
    Boulder e = f;
    e.tilt_x = 15.0f;
    settle_boulder(e, std::span<const RockPoint>{}, flat);
    CHECK(e.y == f.y);
    CHECK(e.tilt_x == 15.0f);
}
