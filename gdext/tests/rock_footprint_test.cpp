// Headset feedback 3: the boulder footprints (items N and O), the ground
// line of a model with roots (L) and the impostor switch's scale (M).
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "terrain/perf.hpp"
#include "terrain/species.hpp"
#include "terrain/vegetation.hpp"

using namespace unmapped::terrain;

namespace {

constexpr int N = 512;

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
