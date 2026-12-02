// Headset feedback 2 (item H, trees above the ground): what stands on the
// ground against the surface Terrain3D draws. foot_stats measures, round a
// point, every tree, snag and shrub candidate drawn with a model (its
// origin, and the lowest point of its LOD 0 and LOD 1 foot in each of 16
// directions), a sample of cover and every boulder (their origins), each
// against ground_drawn (Terrain3D's LOD 0 surface, T109), both as placed now
// (foot_y) and as placed before (ground_height). --foot-report prints it
// at the start and quits (test only); T111 checks it.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/boulders.hpp"
#include "terrain/cover.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size()));
}

std::string cm(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", v * 100.0);
    return b;
}

}  // namespace

FootSummary FootSummary::of(std::vector<float> v) {
    FootSummary s;
    s.n = v.size();
    if (v.empty()) {
        return s;
    }
    std::sort(v.begin(), v.end());
    s.max = v.back();
    s.p95 = v[std::min(v.size() - 1, (v.size() * 95) / 100)];
    s.above5 = static_cast<double>(std::count_if(v.begin(), v.end(), [](float g) { return g > 0.05f; })) / static_cast<double>(v.size());
    return s;
}

std::string FootSummary::text() const {
    char b[96];
    std::snprintf(b, sizeof b, " (max %s cm, p95 %s cm, above 5 cm %.1f %%)", cm(max).c_str(), cm(p95).c_str(), above5 * 100.0);
    return std::to_string(n) + b;
}

FootStats TerrainPreview::foot_stats(float cx, float cz, float radius) const {
    FootStats st;
    if (!scene_.layout || !scene_.v9) {
        return st;
    }
    const terrain::GroundField& field = scene_.field;
    const terrain::Layout& layout = *scene_.layout;
    const int n = layout.n;
    const auto in_r = [&](float X, float Z) { return (X - cx) * (X - cx) + (Z - cz) * (Z - cz) <= radius * radius; };
    const terrain::CellHit a = terrain::world_to_cell(layout, cx - radius, cz - radius);
    const terrain::CellHit b = terrain::world_to_cell(layout, cx + radius, cz + radius);
    const int x0 = std::clamp(a.x - 1, 0, n), y0 = std::clamp(a.y - 1, 0, n);
    const int x1 = std::clamp(b.x + 2, 0, n), y1 = std::clamp(b.y + 2, 0, n);
    std::vector<float> o_old, o_new, f0_old, f0_new, f1_new, s_old, s_new, sink;
    std::vector<float> ratio_k[terrain::VEGETATION_KINDS];
    float f[16];
    for (const terrain::Candidate& c : terrain::place_candidates(veg_inputs_, x0, y0, x1, y1)) {
        const float X = c.instance.x, Z = c.instance.z;
        if (c.kind == 3 || !in_r(X, Z)) {
            continue;
        }
        const terrain::SpeciesPick p = v9_pick(c);
        if (!p.drawn) {
            continue;
        }
        const VariantModel* vm = models_.variant(p.slot, p.variant);
        if (vm == nullptr || vm->foot[0].empty()) {
            continue;
        }
        terrain::instance_floats(c.instance, p.slot, 0, 1.0f, f);
        f[7] = terrain::settle_foot(field, f, vm->foot[0], vm->foot[1], vm->foot_radius, c.instance.drawn);
        const float drawn = terrain::ground_drawn(field, X, Z);
        const float y_old = terrain::ground_height(field, X, Z);
        const float y_new = f[7];
        // The foot's worst point above the drawn ground for an origin at y.
        auto gap = [&](const std::vector<std::array<float, 3>>& foot, float y) {
            float g = -1e30f;
            for (const auto& q : foot) {
                const float px = f[0] * q[0] + f[1] * q[1] + f[2] * q[2] + X;
                const float py = f[4] * q[0] + f[5] * q[1] + f[6] * q[2] + y;
                const float pz = f[8] * q[0] + f[9] * q[1] + f[10] * q[2] + Z;
                g = std::max(g, py - terrain::ground_drawn(field, px, pz));
            }
            return g;
        };
        const bool shrub = c.kind == 2;
        (shrub ? s_old : o_old).push_back(y_old - drawn);
        (shrub ? s_new : o_new).push_back(y_new - drawn);
        if (shrub) {
            continue;
        }
        f0_old.push_back(gap(vm->foot[0], y_old));
        f0_new.push_back(gap(vm->foot[0], y_new));
        if (!vm->foot[1].empty()) {
            f1_new.push_back(gap(vm->foot[1], y_new));
        }
        sink.push_back(drawn - y_new);
        const float slope = terrain::ground_drawn_slope(field, X, Z);
        if (slope > 0.05f) {
            ratio_k[c.kind].push_back(gap(vm->foot[0], drawn) / (slope * static_cast<float>(c.instance.scale_pm) / 1000.0f));
        }
    }
    st.origin_old = FootSummary::of(o_old);
    st.origin_new = FootSummary::of(o_new);
    st.foot0_old = FootSummary::of(f0_old);
    st.foot0_new = FootSummary::of(f0_new);
    st.foot1_new = FootSummary::of(f1_new);
    st.shrub_old = FootSummary::of(s_old);
    st.shrub_new = FootSummary::of(s_new);
    st.sink = FootSummary::of(sink);
    for (int k = 0; k < terrain::VEGETATION_KINDS; ++k) {
        std::vector<float>& r = ratio_k[k];
        if (!r.empty()) {
            std::sort(r.begin(), r.end());
            st.radius_p50[static_cast<std::size_t>(k)] = r[r.size() / 2];
            st.radius_p90[static_cast<std::size_t>(k)] = r[std::min(r.size() - 1, r.size() * 9 / 10)];
        }
    }
    // Cover: every eighth instance of the 32 m cells round the point.
    if (cover_ != nullptr) {
        std::vector<float> cv;
        const float lo = -8.0f * static_cast<float>(n);
        const int i0 = static_cast<int>(std::floor((cx - radius - lo) / 32.0f));
        const int i1 = static_cast<int>(std::floor((cx + radius - lo) / 32.0f));
        const int j0 = static_cast<int>(std::floor((cz - radius - lo) / 32.0f));
        const int j1 = static_cast<int>(std::floor((cz + radius - lo) / 32.0f));
        const int m = n / 2;
        std::uint64_t k = 0;
        for (int j = std::max(j0, 0); j <= std::min(j1, m - 1); ++j) {
            for (int i = std::max(i0, 0); i <= std::min(i1, m - 1); ++i) {
                for (const auto& list : terrain::cover_candidates_v9(cover_inputs_, i, j, cover9_)) {
                    for (const terrain::CoverInstance& ci : list) {
                        if ((k++ & 7u) == 0 && in_r(ci.x, ci.z)) {
                            cv.push_back(ci.y - terrain::ground_drawn(field, ci.x, ci.z));
                        }
                    }
                }
            }
        }
        st.cover = FootSummary::of(cv);
    }
    if (boulders_on_) {
        std::vector<float> bv;
        for (const terrain::Boulder& bo : terrain::place_boulders(boulder_inputs_, x0, y0, x1, y1)) {
            if (in_r(bo.x, bo.z)) {
                bv.push_back(bo.y - terrain::ground_drawn(field, bo.x, bo.z));
            }
        }
        st.rocks = FootSummary::of(bv);
    }
    return st;
}

void TerrainPreview::print_foot_report() {
    const FootStats s = foot_stats(start_.x, start_.z, FOOT_REPORT_RADIUS_M);
    auto line = [](const std::string& t) { godot::UtilityFunctions::print(to_godot("UNMAPPED-FOOT: " + t)); };
    char head[128];
    std::snprintf(head, sizeof head, "at (%.0f, %.0f), radius %.0f m, relief %s", static_cast<double>(start_.x),
                  static_cast<double>(start_.z), static_cast<double>(FOOT_REPORT_RADIUS_M), terrain::relief_label(relief_.k).c_str());
    line(head);
    line("tree origin - drawn, before " + s.origin_old.text() + "; now " + s.origin_new.text());
    line("tree foot LOD 0 above drawn, before " + s.foot0_old.text() + "; now " + s.foot0_new.text());
    line("tree foot LOD 1 above drawn, now " + s.foot1_new.text());
    line("tree sink below drawn, now " + s.sink.text());
    line("shrub origin - drawn, before " + s.shrub_old.text() + "; now " + s.shrub_new.text());
    line("cover origin - drawn (every 8th) " + s.cover.text());
    line("boulder origin - drawn " + s.rocks.text());
    std::string r = "foot radius needed per unit scale and slope, by kind (p50/p90 m):";
    for (int k = 0; k < terrain::VEGETATION_KINDS; ++k) {
        char b[64];
        std::snprintf(b, sizeof b, " %d %.2f/%.2f", k, static_cast<double>(s.radius_p50[static_cast<std::size_t>(k)]),
                      static_cast<double>(s.radius_p90[static_cast<std::size_t>(k)]));
        r += b;
    }
    line(r);
}

}  // namespace unmapped
