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

#include <cstdlib>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/boulders.hpp"
#include "terrain/cover.hpp"
#include "terrain/rock_footprint.hpp"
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
    std::snprintf(b, sizeof b, " (max %s cm, p95 %s cm, above 5 cm %.1f %%)", cm(static_cast<double>(max)).c_str(), cm(static_cast<double>(p95)).c_str(), above5 * 100.0);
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
    std::vector<float> o_old, o_new, f0_old, f0_new, f1_new, s_old, s_new, sink, ring_new, line_new;
    // Feedback 3 (N, O): an independent index over the same square.
    const terrain::RockIndex rocks = boulders_on_ ? terrain::RockIndex(rock_exclusion_, x0 - 1, y0 - 1, x1 + 1, y1 + 1) : terrain::RockIndex();
    st.rocks_seen = rocks.size();
    for (const VariantModel& vm : models_.variants) {
        st.rooted_models += vm.lift > 0.0f ? 1u : 0u;
    }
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
        terrain::instance_floats(c.instance, p.slot, 0, 1.0f, f);
        // V3D-13 r19: the model as drawn (clear_branches: another variant, or
        // none, where a low branch or a stem's foot would not stand), settled.
        int outcome = 0;
        const VariantModel* vm = models_.clear_branches(veg_inputs_, scene_.caps, c.instance, p.slot, p.variant, f, outcome);
        if (vm == nullptr || vm->foot[0].empty()) {
            continue;
        }
        f[7] = terrain::settle_foot(field, f, vm->foot[0], vm->foot[1], vm->foot_radius, c.instance.drawn, vm->ring, vm->lift);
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
        st.trees_in_rock += rocks.covers(X, Z, 0.0f) ? 1u : 0u;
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
        if (!vm->ring.empty()) {
            ring_new.push_back(gap(vm->ring, y_new));
            line_new.push_back(y_new + vm->ring.front()[1] * f[5] - drawn);
        }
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
    st.ring_new = FootSummary::of(ring_new);
    st.line_new = FootSummary::of(line_new);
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
                        if (in_r(ci.x, ci.z) && rocks.covers(ci.x, ci.z, 0.0f)) {
                            ++st.cover_in_rock;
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
                  static_cast<double>(start_.z), static_cast<double>(FOOT_REPORT_RADIUS_M), terrain::relief_option_label(relief_).c_str());
    line(head);
    line("tree origin - drawn, before " + s.origin_old.text() + "; now " + s.origin_new.text());
    line("tree foot LOD 0 above drawn, before " + s.foot0_old.text() + "; now " + s.foot0_new.text());
    line("tree foot LOD 1 above drawn, now " + s.foot1_new.text());
    line("tree sink below drawn, now " + s.sink.text());
    line("shrub origin - drawn, before " + s.shrub_old.text() + "; now " + s.shrub_new.text());
    line("cover origin - drawn (every 8th) " + s.cover.text());
    line("boulder origin - drawn " + s.rocks.text());
    line("tree ground line ring above drawn, now " + s.ring_new.text());
    line("tree ground line - drawn at the origin, now " + s.line_new.text());
    line("boulders " + std::to_string(s.rocks_seen) + "; trees in a boulder's footprint " + std::to_string(s.trees_in_rock) +
         "; cover in a boulder's footprint " + std::to_string(s.cover_in_rock));
    for (const VariantModel& vm : models_.variants) {
        if (vm.trunk_r <= 0.0f && vm.lift <= 0.0f) {
            continue;
        }
        const std::string name = vm.asset < models_.manifest.assets.size() ? models_.manifest.assets[vm.asset].name : "?";
        char b[160];
        std::snprintf(b, sizeof b, "model %s slot %d: ground line %s cm, base %s cm, trunk %s cm, ring %zu", name.c_str(), vm.slot,
                      cm(static_cast<double>(vm.lift)).c_str(), cm(static_cast<double>(vm.root_base_r)).c_str(), cm(static_cast<double>(vm.trunk_r)).c_str(), vm.ring.size());
        line(b);
    }
    std::string r = "foot radius needed per unit scale and slope, by kind (p50/p90 m):";
    for (int k = 0; k < terrain::VEGETATION_KINDS; ++k) {
        char b[64];
        std::snprintf(b, sizeof b, " %d %.2f/%.2f", k, static_cast<double>(s.radius_p50[static_cast<std::size_t>(k)]),
                      static_cast<double>(s.radius_p90[static_cast<std::size_t>(k)]));
        r += b;
    }
    line(r);
}

// Headset feedback 2 (K, tree shadows that switch on and off): the LOD 0
// tile nodes round (X, Y, Z) (in vr the only tree shadow casters), each
// judged as Godot culls it: drawn when the distance from the point to the
// centre of its box is inside its visibility range. An instance within
// `radius` metres (horizontally) counts as drawn or missing by its node;
// radius below every LOD 0 switch's nearest per-instance distance means
// every one must be drawn (and cast where shadows are on).
CasterCount TerrainPreview::count_casters(float X, float Y, float Z, float radius) const {
    CasterCount out;
    if (near_root_ == nullptr) {
        return out;
    }
    const godot::Vector3 p(X, Y, Z);
    for (int32_t i = 0; i < near_root_->get_child_count(); ++i) {
        auto* node = godot::Object::cast_to<godot::MultiMeshInstance3D>(near_root_->get_child(i));
        if (node == nullptr || !node->get_name().contains("l0t")) {
            continue;
        }
        const godot::Ref<godot::MultiMesh> mm = node->get_multimesh();
        if (mm.is_null()) {
            continue;
        }
        const godot::AABB box = node->get_custom_aabb();
        const godot::Vector3 c = box.position + box.size * 0.5f;
        const float d = p.distance_to(c);
        const float b = node->get_visibility_range_begin();
        const float e = node->get_visibility_range_end();
        const bool drawn = d >= b && (e <= 0.0f || d <= e) && node->is_visible_in_tree();
        const bool casts = node->get_cast_shadows_setting() != godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF;
        ++out.nodes;
        out.nodes_in_range += drawn && casts ? 1u : 0u;
        const godot::PackedFloat32Array buf = mm->get_buffer();
        const int64_t n = mm->get_instance_count();
        const int64_t stride = n > 0 ? buf.size() / n : 0;
        for (int64_t k = 0; k < n; ++k) {
            const float x = buf[k * stride + 3];
            const float z = buf[k * stride + 11];
            if ((x - X) * (x - X) + (z - Z) * (z - Z) <= radius * radius) {
                (drawn && casts ? out.near_in_range : out.near_out_of_range) += 1;
            }
        }
    }
    return out;
}

void TerrainPreview::print_caster_report() const {
    const CasterCount c = count_casters(fly_.x, fly_.y, fly_.z, K_CASTER_RADIUS_M);
    godot::String light = "no sun";
    if (sun_ != nullptr) {
        light = godot::String("sun shadow ") + (sun_->has_shadow() ? "on" : "off") + ", max distance " +
                godot::String::num(static_cast<double>(sun_->get_param(godot::Light3D::PARAM_SHADOW_MAX_DISTANCE)), 0);
    }
    godot::UtilityFunctions::print("TerrainPreview: shadow casters at (", godot::String::num(static_cast<double>(fly_.x), 1), ", ",
                                   godot::String::num(static_cast<double>(fly_.z), 1), "): ", static_cast<int64_t>(c.nodes), " LOD 0 tile nodes, ",
                                   static_cast<int64_t>(c.nodes_in_range), " drawn and casting; instances within ", K_CASTER_RADIUS_M, " m: ",
                                   static_cast<int64_t>(c.near_in_range), " cast, ", static_cast<int64_t>(c.near_out_of_range), " missing; ", light);
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    const godot::RID vp = get_viewport()->get_viewport_rid();
    auto info = [&](godot::RenderingServer::ViewportRenderInfoType t, godot::RenderingServer::ViewportRenderInfo i) {
        return rs->viewport_get_render_info(vp, t, i);
    };
    godot::UtilityFunctions::print("TerrainPreview: last frame: visible objects ", info(godot::RenderingServer::VIEWPORT_RENDER_INFO_TYPE_VISIBLE, godot::RenderingServer::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME),
                                   ", primitives ", info(godot::RenderingServer::VIEWPORT_RENDER_INFO_TYPE_VISIBLE, godot::RenderingServer::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME),
                                   "; shadow objects ", info(godot::RenderingServer::VIEWPORT_RENDER_INFO_TYPE_SHADOW, godot::RenderingServer::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME),
                                   ", primitives ", info(godot::RenderingServer::VIEWPORT_RENDER_INFO_TYPE_SHADOW, godot::RenderingServer::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME),
                                   "; camera far ", get_viewport()->get_camera_3d() ? get_viewport()->get_camera_3d()->get_far() : 0.0f,
                                   " near ", get_viewport()->get_camera_3d() ? get_viewport()->get_camera_3d()->get_near() : 0.0f);
}

}  // namespace unmapped
