// V3D-12 part 2 (terrain_check_water.cpp): the water checks of spec 9.2,
// numbered from T115 (the spec's T114 to T122 are names only; T114 was taken
// by V3D-11 feedback 3). A run with this stage's water and ground detail
// checks these alone (run_water_checks); every run with --look-v3d11 water
// checks T120 (run_water_v3d11_check). The spec's T118 (the two eyes of the
// stereo proxy) needs a drawn frame, which a headless check has not: it is
// measured by the engineer's Xvfb screenshots (gdext/README.md).
//
//   T115 (spec T114) the material of the sea, the inland meshes and the ribbons
//   T116 (spec T115) channel ground at the centre line and the bank; levels
//   T117 (spec T116) lake beds and surfaces (also at --relief 0.6)
//   T118 (spec T117) trees, shrubs and reeds pass 4.3's filter
//   T120 (spec T119) --look-v3d11 water
//   T121 (spec T120) --at-water places
//   T122 (spec T121) headwater ribbons: widths and heights
//   T123 (spec T122) entry nodes: ribbon and channel meet

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/detail.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/water.hpp"

namespace unmapped {

namespace {

godot::String num(std::int64_t v) { return godot::String::num_int64(v); }
godot::String m3(double v) { return godot::String::num(v, 3); }

bool is_water_shader(const godot::Ref<godot::Material>& m) {
    const godot::Ref<godot::ShaderMaterial> sm = m;
    if (!sm.is_valid() || !sm->get_shader().is_valid()) {
        return false;
    }
    const godot::String code = sm->get_shader()->get_code();
    return !code.contains("hint_depth_texture") && code.contains("sea_tex") && !code.contains("hint_screen_texture") && !code.contains("SCREEN_TEXTURE") &&
           code.contains("blend_mix") && code.contains("depth_draw_never");
}

float t3d_height(godot::Object* data, float X, float Z) {
    return static_cast<float>(static_cast<double>(data->call("get_height", godot::Vector3(X, 0.0f, Z))));
}

godot::Object* terrain_data(TerrainPreview& preview) {
    godot::Node3D* t = preview.terrain_node();
    return t != nullptr ? static_cast<godot::Object*>(t->call("get_data")) : nullptr;
}

// The drawn height between vertices: ground_drawn, the plane of the LOD 0
// triangle Terrain3D draws (V3D-11; W82). Terrain3D's get_height is
// bilinear between the vertices, so on steep ground it differs from the
// drawn triangles by up to a metre and more (measured 1.3 m on a 4 m grid);
// at a vertex (T117's cell centres) the two agree (T42).
float ground_at(TerrainPreview& preview, godot::Object* data, float X, float Z) {
    (void)data;
    return terrain::ground_drawn(preview.scene().field, X, Z);
}

}  // namespace

bool water_run(const TerrainPreview& preview) { return preview.water_new() && preview.scene().detail_spacing != 0; }

void run_water_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const terrain::WaterModel& m = preview.water_model();
    const terrain::Relief& rel = m.relief;
    godot::Object* data = options.expect_terrain3d == "present" ? terrain_data(preview) : nullptr;
    const std::string status = terrain::water_status_text(m);
    TerrainChecker::info(godot::String::utf8(status.c_str()));

    // T115 (spec T114): the shader of 5.1 everywhere; SSR off; node counts.
    {
        godot::MeshInstance3D* sea = preview.sea_node();
        // r4 (finding 6): the sea is a fixed grid (an ArrayMesh), its one
        // surface with the water shader.
        const godot::Ref<godot::Mesh> sm = sea != nullptr ? sea->get_mesh() : godot::Ref<godot::Mesh>();
        const auto& wc0 = preview.water_counts();
        c.check(sm.is_valid() && sm->get_surface_count() == 1 && is_water_shader(sm->surface_get_material(0)) && wc0.sea_triangles > 1000,
                "T115 the sea grid's material is the water shader (the sea texture, no depth or screen texture, blend_mix, depth_draw_never); " +
                    num(static_cast<std::int64_t>(wc0.sea_triangles)) + " sea triangles");
        godot::Node3D* inland = preview.inland_water_node();
        std::int64_t nodes = 0;
        std::int64_t bad = 0;
        std::int64_t ribbons = 0;
        if (inland != nullptr) {
            for (int64_t i = 0; i < inland->get_child_count(); ++i) {
                if (godot::String(inland->get_child(static_cast<int32_t>(i))->get_name()).begins_with("Springs_") || godot::String(inland->get_child(static_cast<int32_t>(i))->get_name()).begins_with("Stones_")) {
                    continue;  // r4: the spring stones; r6.4: the stones along water
                }
                auto* mi = godot::Object::cast_to<godot::MeshInstance3D>(inland->get_child(static_cast<int32_t>(i)));
                if (mi == nullptr || !mi->get_mesh().is_valid()) {
                    ++bad;
                    continue;
                }
                ++nodes;
                ribbons += godot::String(mi->get_name()).begins_with("Ribbons") ? 1 : 0;
                bad += is_water_shader(mi->get_mesh()->surface_get_material(0)) &&
                               mi->get_cast_shadows_setting() == godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF
                           ? 0
                           : 1;
            }
        }
        const auto& wc = preview.water_counts();
        c.check(inland != nullptr && bad == 0 && nodes == static_cast<std::int64_t>(wc.inland_nodes + wc.ribbon_nodes + wc.sheet_nodes) &&
                    ribbons == static_cast<std::int64_t>(wc.ribbon_nodes),
                "T115 " + num(nodes) + " water nodes (" + num(static_cast<std::int64_t>(wc.inland_nodes)) + " inland, " +
                    num(ribbons) + " ribbon tiles, " + num(static_cast<std::int64_t>(wc.sheet_nodes)) + " white sheet tiles), each with the water shader and no shadow; " + num(bad) + " not");
        bool ssr_off = true;
        if (auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(preview.get_node_or_null("WorldEnvironment"))) {
            const godot::Ref<godot::Environment> env = env_node->get_environment();
            ssr_off = !env.is_valid() || !env->is_ssr_enabled();
        }
        c.check(ssr_off, "T115 screen-space reflection off");
        const std::string want = "water: sea, " + std::to_string(m.lakes.lakes.size()) + " lakes, " + std::to_string(m.net.pieces.size()) +
                                 " river pieces";
        c.check(status.rfind(want, 0) == 0, "T115 the status line counts the lakes and pieces of the model");
    }

    // T116 (spec T115): channel ground and levels.
    {
        std::vector<std::size_t> channels;
        for (std::size_t i = 0; i < m.net.pieces.size(); ++i) {
            if (m.net.pieces[i].is_channel()) {
                channels.push_back(i);
            }
        }
        std::int64_t tested = 0;
        std::int64_t bad_centre = 0;
        std::int64_t bad_bank = 0;
        float worst_centre = -1e9f;
        const std::size_t step = std::max<std::size_t>(1, channels.size() / 48);
        for (std::size_t k = 0; k < channels.size() && tested < 48; k += step) {
            const terrain::Piece& p = m.net.pieces[channels[k]];
            // The centre point: P_2 (past P_2 on an entry piece: P_3).
            const terrain::PointMm q = p.kind == terrain::PieceKind::entry ? p.p[3] : p.p[2];
            const terrain::PieceHit h = terrain::piece_hit(p, q);
            const float level = rel.map(static_cast<float>(terrain::level_at(p, h)) / 1000.0f);
            const float de = static_cast<float>(p.depth_mm) / 1000.0f *
                             (p.kind == terrain::PieceKind::entry ? std::clamp(static_cast<float>(h.j * h.b + h.a) / static_cast<float>(4 * h.b), 0.0f, 1.0f) : 1.0f) *
                             (rel.identity() ? 1.0f : rel.k);
            const float X = static_cast<float>(q.x) / 1000.0f;
            const float Z = static_cast<float>(q.z) / 1000.0f;
            const float g = ground_at(preview, data, X, Z);
            worst_centre = std::max(worst_centre, g - (level - de / 2.0f));
            bad_centre += g <= level - de / 2.0f + 0.01f ? 0 : 1;
            // The bank: hc + 2 m to the left of the segment through q.
            const terrain::PointMm a = p.p[static_cast<std::size_t>(std::min(h.j, 3))];
            const terrain::PointMm b = p.p[static_cast<std::size_t>(std::min(h.j, 3) + 1)];
            const double dx = static_cast<double>(b.x - a.x);
            const double dz = static_cast<double>(b.z - a.z);
            const double l = std::max(std::sqrt(dx * dx + dz * dz), 1.0);
            const double r = static_cast<double>(terrain::width_at(p, h)) / 2000.0 + 2.0;
            for (const double side : {1.0, -1.0}) {
                const float bx = X + static_cast<float>(side * dz / l * r);
                const float bz = Z - static_cast<float>(side * dx / l * r);
                const float gb = ground_at(preview, data, bx, bz);
                if (gb < level - 0.01f && bad_bank < 4) {
                    TerrainChecker::info("T116 bank below: piece " + num(static_cast<std::int64_t>(channels[k])) + " kind " + num(static_cast<int>(p.kind)) +
                                         " at (" + m3(bx) + ", " + m3(bz) + ") ground " + m3(gb) + " drawn " +
                                         m3(terrain::ground_drawn(scene.field, bx, bz)) + " level " + m3(level) + " r " + m3(r) +
                                         " level there " + godot::String(preview.water_level_at(bx, bz) ? m3(*preview.water_level_at(bx, bz)) : godot::String("none")));
                }
                bad_bank += gb >= level - 0.01f ? 0 : 1;
            }
            ++tested;
        }
        c.check(tested > 0 && bad_centre == 0,
                "T116 at " + num(tested) + " channel points the ground at the centre line lies at least D/2 below the level (worst " +
                    m3(static_cast<double>(worst_centre)) + " m above that); " + num(bad_centre) + " not");
        // A bank cut by a confluence or a lake shore can lie below the level;
        // most must not.
        c.check(tested > 0 && bad_bank * 10 <= 2 * tested,
                "T116 the ground at hc + 2 m on both banks is at or above the level at " + num(2 * tested - bad_bank) + " of " +
                    num(2 * tested) + " (at most a tenth below: confluences and shores)");
        std::int64_t rising = 0;
        for (const std::size_t i : channels) {
            const terrain::Piece& p = m.net.pieces[i];
            rising += p.s_out <= p.s_in ? 0 : 1;
            if (p.from >= 0 && m.net.has_channel[static_cast<std::size_t>(p.from)] != 0) {
                rising += p.s_in <= m.net.s_out[static_cast<std::size_t>(p.from)] ? 0 : 1;
            }
        }
        c.check(rising == 0, "T116 levels never rise downstream over all " + num(static_cast<std::int64_t>(channels.size())) +
                                 " channel pieces; " + num(rising) + " rise");
    }

    // T117 (spec T116): each lake's deepest cell.
    {
        const terrain::WaterInputs& in = preview.water_inputs();
        std::int64_t bad = 0;
        std::int64_t lakes = 0;
        float worst = 0.0f;
        for (std::size_t li = 0; li < m.lakes.lakes.size(); ++li) {
            std::size_t deepest = SIZE_MAX;
            for (std::size_t k = 0; k < m.lakes.of_cell.size(); ++k) {
                if (m.lakes.of_cell[k] == static_cast<std::int32_t>(li) &&
                    (deepest == SIZE_MAX || in.water_depth[k] > in.water_depth[deepest])) {
                    deepest = k;
                }
            }
            if (deepest == SIZE_MAX) {
                continue;
            }
            ++lakes;
            const terrain::Vec2 w = terrain::cell_to_world(*scene.layout, static_cast<int>(deepest % static_cast<std::size_t>(m.n)),
                                                           static_cast<int>(deepest / static_cast<std::size_t>(m.n)));
            const float bed = rel.map(static_cast<float>(in.elevation[deepest]) / 10.0f);
            const float g = data != nullptr ? t3d_height(data, w.x, w.z) : terrain::ground_drawn(scene.field, w.x, w.z);
            const std::optional<float> level = preview.water_level_at(w.x, w.z);
            const float want = rel.map(static_cast<float>(m.lakes.lakes[li].level_mm) / 1000.0f);
            worst = std::max(worst, std::fabs(g - bed));
            bad += std::fabs(g - bed) <= 0.02f && level && std::fabs(*level - want) <= 0.01f ? 0 : 1;
        }
        c.check(bad == 0, "T117 " + num(lakes) + " lakes: the deepest cell's ground is its mapped bed within 2 cm (worst " +
                              m3(static_cast<double>(worst)) + " m) and the surface its mapped level; " + num(bad) + " not");
    }

    // T118 (spec T117): trees and snags of the far tier, and the shrubs and
    // reeds of the near cells around the start, pass 4.3.
    if (scene.vegetation && scene.tiers) {
        const terrain::WaterFilter filter{&m, &scene.field};
        std::int64_t seen = 0;
        std::int64_t bad = 0;
        for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
            for (const terrain::Instance& ins : scene.placement.kinds[static_cast<std::size_t>(kind)]) {
                ++seen;
                bad += filter.keep(kind == 3 ? terrain::FilterKind::reed : terrain::FilterKind::tree, ins.x, ins.z) ? 0 : 1;
            }
        }
        const terrain::CellHit at = terrain::world_to_cell(*scene.layout, preview.start_state().x, preview.start_state().z);
        const int i0 = at.x / terrain::NEAR_CELL_CELLS;
        const int j0 = at.y / terrain::NEAR_CELL_CELLS;
        const int cells = scene.layout->n / terrain::NEAR_CELL_CELLS;
        for (int j = std::max(0, j0 - 1); j <= std::min(cells - 1, j0 + 1); ++j) {
            for (int i = std::max(0, i0 - 1); i <= std::min(cells - 1, i0 + 1); ++i) {
                const auto near = terrain::near_instances(preview.vegetation_inputs(), i, j, scene.far_threshold);
                for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
                    for (const terrain::Instance& ins : near[static_cast<std::size_t>(kind)]) {
                        ++seen;
                        bad += filter.keep(kind == 3 ? terrain::FilterKind::reed : terrain::FilterKind::tree, ins.x, ins.z) ? 0 : 1;
                    }
                }
            }
        }
        c.check(seen > 0 && bad == 0, "T118 " + num(seen) + " trees, snags, shrubs and reeds (far tier, near cells at the start) pass 4.3; " +
                                          num(bad) + " not");
    }

    // T121 (spec T120): every --at-water place of this world.
    {
        std::int64_t found = 0;
        for (const terrain::AtWater a : {terrain::AtWater::beach, terrain::AtWater::river, terrain::AtWater::lake, terrain::AtWater::mouth,
                                         terrain::AtWater::stream, terrain::AtWater::join}) {
            const std::optional<terrain::WaterPlace> p = terrain::at_water_place(a, preview.water_inputs(), m);
            TerrainChecker::info(godot::String::utf8(terrain::at_water_line(a, p).c_str()));
            found += p ? 1 : 0;
        }
        c.check(found == 6, "T121 every --at-water place exists in this world (" + num(found) + " of 6)");
    }

    // T122 (spec T121): ribbons. Sources 0.4 m wide, widths never fall, the
    // LOD 0 strips on the ground Terrain3D draws, nothing under other water.
    {
        std::int64_t sources = 0;
        std::int64_t bad_source = 0;
        std::int64_t falling = 0;
        for (const terrain::Piece& p : m.net.pieces) {
            if (p.is_channel() && p.kind != terrain::PieceKind::entry) {
                continue;
            }
            if (p.in == terrain::InKind::source) {
                ++sources;
                bad_source += p.w_in == 400 ? 0 : 1;
            }
            falling += p.w_out >= p.w_in ? 0 : 1;
        }
        c.check(sources > 0 && bad_source == 0 && falling == 0,
                "T122 " + num(sources) + " sources start 0.4 m wide (" + num(bad_source) + " not); no ribbon narrows downstream (" +
                    num(falling) + " do)");
        // Centroids of LOD 0 ribbon triangles, spread over the map.
        const std::vector<std::vector<std::uint32_t>> buckets = terrain::ribbon_buckets(m);
        std::vector<std::uint32_t> ids;
        for (const auto& b : buckets) {
            ids.insert(ids.end(), b.begin(), b.end());
        }
        std::sort(ids.begin(), ids.end());
        std::int64_t tested = 0;
        std::int64_t bad_h = 0;
        std::int64_t under = 0;
        std::int64_t centres = 0;
        float lo = 1e9f;
        float hi = -1e9f;
        const std::size_t step = std::max<std::size_t>(1, ids.size() / 500);
        for (std::size_t k = 0; k < ids.size() && tested < 500; k += step) {
            const terrain::Piece& p = m.net.pieces[ids[k]];
            terrain::WaterMeshData d;
            terrain::ribbon_mesh(m, scene.field, std::span<const std::uint32_t>(&ids[k], 1), 0, d);
            if (d.indices.size() < 3) {
                continue;
            }
            // r4: the centre of the middle section (the sides may now lie
            // under a bank by design: the shader cuts them per pixel). It
            // lies at max(level, ground) + ribbon_depth_m(w), so above the
            // drawn ground by 0.06 to 0.25 m where no pool holds it.
            const std::size_t sm = d.section_first.size() / 2;
            if (d.section_first.empty()) {
                continue;
            }
            const std::size_t m0 = d.section_first[sm];
            const std::size_t cn = d.section_count[sm];
            const std::size_t ma = cn == 4 ? m0 + 1 : m0 + cn / 2;
            const std::size_t mb = cn == 4 ? m0 + 2 : ma;
            const float cx = 0.5f * (d.positions[3 * ma] + d.positions[3 * mb]);
            const float cy = 0.5f * (d.positions[3 * ma + 1] + d.positions[3 * mb + 1]);
            const float cz = 0.5f * (d.positions[3 * ma + 2] + d.positions[3 * mb + 2]);
            // Over a pool on the stream (r3 C) the centre stands on the
            // level: measure from max(level, ground).
            const terrain::PointMm cq{static_cast<std::int64_t>(std::llround(static_cast<double>(cx) * 1000.0)),
                                      static_cast<std::int64_t>(std::llround(static_cast<double>(cz) * 1000.0))};
            const terrain::PieceHit ph = terrain::piece_hit(p, cq);
            const std::int64_t rl = m.ribbon_level_mm(ids[k], ph);
            const float gnd = ground_at(preview, data, cx, cz);
            // r5 (finding 6): a narrow stream's centre may lie off its line,
            // keeping the water's thickness over the ground at the line.
            const terrain::PointMm& pa = p.p[static_cast<std::size_t>(ph.j)];
            const terrain::PointMm& pb = p.p[static_cast<std::size_t>(ph.j + 1)];
            const double fr = static_cast<double>(ph.a) / static_cast<double>(ph.b);
            const float lx = static_cast<float>((static_cast<double>(pa.x) + fr * static_cast<double>(pb.x - pa.x)) / 1000.0);
            const float lz = static_cast<float>((static_cast<double>(pa.z) + fr * static_cast<double>(pb.z - pa.z)) / 1000.0);
            const float g0 = ground_at(preview, data, lx, lz);
            // r6 (feedback 4, B and D): the drawn surface less the depth is the level the strip is drawn at.
            const std::optional<float> sf = m.ribbon_surface_m(ids[k], ph);
            const float lvl = sf ? *sf - terrain::ribbon_depth_m(terrain::width_at(p, ph)) : rel.map(static_cast<float>(rl) / 1000.0f);
            const float base = rl != terrain::NO_LEVEL ? std::max(g0, lvl) - g0 + gnd : gnd;
            const float dy = cy - base;
            lo = std::min(lo, dy);
            hi = std::max(hi, dy);
            if ((dy < -0.10f || dy > 0.27f) && bad_h < 4) {
                TerrainChecker::info("T122 off: piece " + num(static_cast<std::int64_t>(ids[k])) + " at (" + m3(cx) + ", " + m3(cz) + ") Y " + m3(cy) +
                                     " drawn " + m3(terrain::ground_drawn(scene.field, cx, cz)) +
                                     (data != nullptr ? " terrain3d get_height " + m3(t3d_height(data, cx, cz)) : godot::String()));
            }
            bad_h += dy >= -0.10f && dy <= 0.27f ? 0 : 1;
            ++tested;
            if (p.kind == terrain::PieceKind::entry) {
                continue;  // rule 5's drop does not apply on the entry piece
            }
            for (std::size_t sct = 0; sct < d.section_first.size(); ++sct) {
                // The section's centre: its middle vertex, or the middle of the inner pair.
                const std::size_t f0 = d.section_first[sct];
                const std::size_t cnt = d.section_count[sct];
                const std::size_t va = cnt == 4 ? f0 + 1 : f0 + cnt / 2;
                const std::size_t vb = cnt == 4 ? f0 + 2 : va;
                if (d.alpha[va] <= 0.0f) {
                    continue;
                }
                ++centres;
                const float X = 0.5f * (d.positions[3 * va] + d.positions[3 * vb]);
                // (the centre's Y is not needed: r5 measures the water under it)
                const float Z = 0.5f * (d.positions[3 * va + 2] + d.positions[3 * vb + 2]);
                // r3 E: over an entry's fade-in (before its P_1) the strip runs on by design.
                const terrain::PointMm q{static_cast<std::int64_t>(std::llround(static_cast<double>(X) * 1000.0)),
                                         static_cast<std::int64_t>(std::llround(static_cast<double>(Z) * 1000.0))};
                const terrain::NearPiece np = m.nearest(q, true, false);
                if (np.piece >= 0 && m.net.pieces[static_cast<std::size_t>(np.piece)].kind == terrain::PieceKind::entry &&
                    np.hit.j * np.hit.b + np.hit.a < np.hit.b) {
                    continue;
                }
                // r5 (finding 2): the strip fades out over other water as it
                // deepens; none is drawn where that water is fully there.
                const terrain::WaterModel::Cover wc = m.water_cover(scene.field, X, Z);
                const float g = terrain::ground_drawn(scene.field, X, Z);
                const float cov = wc.level ? wc.vis * std::clamp((*wc.level - g) / terrain::RIBBON_XFADE_M, 0.0f, 1.0f) : 0.0f;
                under += cov >= 0.999f ? 1 : 0;
            }
        }
        // r3: at most 1 % outside [-0.02, 0.25] m (lift 0.03, a bridged dip
        // of at most 0.15, and the lift of a triangle over a fold).
        c.check(tested > 0 && bad_h * 100 <= tested,
                "T122 at " + num(tested) + " ribbon section centres Y less max(level, drawn ground) is in [-0.10, 0.27] m (" +
                    m3(static_cast<double>(lo)) + " to " + m3(static_cast<double>(hi)) + "); " + num(bad_h) + " not (at most 1 %)");
        // r3 C: along every ribbon the level never rises downstream, within a
        // piece and into its successor; pools are still water at their level.
        std::int64_t rising = 0;
        std::int64_t pieces_l = 0;
        for (std::size_t i = 0; i + 1 < m.rl_first.size(); ++i) {
            const std::uint32_t a = m.rl_first[i];
            const std::uint32_t b = m.rl_first[i + 1];
            if (a == b) {
                continue;
            }
            ++pieces_l;
            for (std::uint32_t k = a + 1; k < b; ++k) {
                rising += m.rl_level[k] > m.rl_level[k - 1] ? 1 : 0;
            }
        }
        c.check(pieces_l > 0 && rising == 0, "T122 ribbon levels never rise downstream (" + num(pieces_l) + " pieces; " + num(rising) +
                                                  " rises); pools " + num(m.pools) + ", hollows cut " + num(m.hollows_cut));
        c.check(under == 0, "T122 no drawn ribbon centre vertex where a lake, the sea, a pool or a channel is fully there (" + num(centres) +
                                " tested; " + num(under) + " under)");
    }

    // T127 (r5, finding 4): a pool's surface is one flat level: every inland
    // triangle with a pool vertex has its three vertices at one height, and
    // no pool vertex is lowered to its ground.
    {
        std::int64_t pool_tris = 0;
        std::int64_t tilted = 0;
        float worst = 0.0f;
        const int tiles = terrain::surface_tiles(m);
        const terrain::DetailPlan* plan = scene.plan.get();
        const terrain::FieldMm uncarved = [plan](int x, int y) { return terrain::field_mm(*plan, x, y); };
        const double s_m = static_cast<double>(m.grid.s_mm) / 1000.0;
        const double o_m = static_cast<double>(m.grid.origin_mm) / 1000.0;
        auto pool_at = [&](float X, float Z) {
            const int xf = static_cast<int>(std::lround((static_cast<double>(X) - o_m) / s_m));
            const int zf = static_cast<int>(std::lround((static_cast<double>(Z) - o_m) / s_m));
            return m.pool_at_vertex(xf, zf);
        };
        for (int tz = 0; tz < tiles; ++tz) {
            for (int tx = 0; tx < tiles; ++tx) {
                const terrain::WaterMeshData d = terrain::inland_tile(m, uncarved, tx, tz, 0);
                for (std::size_t t = 0; t + 2 < d.indices.size(); t += 3) {
                    const std::uint32_t a = d.indices[t], b = d.indices[t + 1], e = d.indices[t + 2];
                    if (!pool_at(d.positions[3 * a], d.positions[3 * a + 2]) && !pool_at(d.positions[3 * b], d.positions[3 * b + 2]) &&
                        !pool_at(d.positions[3 * e], d.positions[3 * e + 2])) {
                        continue;
                    }
                    ++pool_tris;
                    const float ya = d.positions[3 * a + 1], yb = d.positions[3 * b + 1], ye = d.positions[3 * e + 1];
                    const float spread = std::max({ya, yb, ye}) - std::min({ya, yb, ye});
                    worst = std::max(worst, spread);
                    tilted += spread > 0.001f ? 1 : 0;
                }
            }
        }
        c.check(m.pools == 0 || (pool_tris > 0 && tilted == 0),
                "T127 " + num(m.pools) + " pools, " + num(pool_tris) + " pool triangles: every one flat (" + num(tilted) + " not; worst " +
                    m3(static_cast<double>(worst)) + " m)");
    }

    // T128 (r5, finding 2; r6 everywhere, not only next to other water): a
    // stream is continuous from its source to other water: along every
    // ribbon piece, sampled every 0.5 m, a stretch where neither
    // the strip (its drawn centre's alpha over the piece's own) nor the water
    // (drawn and at least 5 cm deep) shows is at most 1 m long.
    // T129 (r5, finding 3; r6 1 cm): the drawn centre of every stream 1 m or wider
    // never rises downstream by more than 1 cm, within a piece and into its
    // successor (where it does not meet other water).
    {
        const std::vector<std::vector<std::uint32_t>> buckets = terrain::ribbon_buckets(m);
        std::vector<std::uint32_t> ids;
        for (const auto& b : buckets) {
            ids.insert(ids.end(), b.begin(), b.end());
        }
        std::sort(ids.begin(), ids.end());
        terrain::WaterMeshData d;
        terrain::ribbon_mesh(m, scene.field, ids, 0, d);
        // Per piece: (u along the piece, centre Y, alpha) of each drawn section.
        struct Sec {
            float u;
            float y;
            float a;
            bool wet;  // over other water (a pool, channel, lake or the sea): the strip meets its level
            float x;
            float z;
            bool joined;  // r6: triangles join it to the next section (the strip is not broken there)
        };
        // r6: which sections the strip's triangles join to the next one (a
        // dropped section breaks the strip; the kept ones may lie far apart).
        std::vector<char> joined(d.section_first.size(), 0);
        for (std::size_t t = 0; t + 2 < d.indices.size(); t += 3) {
            std::size_t lo = SIZE_MAX;
            std::size_t hi = 0;
            for (std::size_t e = 0; e < 3; ++e) {
                const auto it = std::upper_bound(d.section_first.begin(), d.section_first.end(), d.indices[t + e]);
                const auto sec = static_cast<std::size_t>(it - d.section_first.begin()) - 1;
                lo = std::min(lo, sec);
                hi = std::max(hi, sec);
            }
            if (hi == lo + 1) {
                joined[lo] = 1;
            }
        }
        std::vector<std::vector<Sec>> secs(m.net.pieces.size());
        for (std::size_t k = 0; k < d.section_first.size(); ++k) {
            const std::size_t f0 = d.section_first[k];
            const std::size_t cnt = d.section_count[k];
            const std::size_t va = cnt == 4 ? f0 + 1 : f0 + cnt / 2;
            const std::size_t vb = cnt == 4 ? f0 + 2 : va;
            const float sx = 0.5f * (d.positions[3 * va] + d.positions[3 * vb]);
            const float sz = 0.5f * (d.positions[3 * va + 2] + d.positions[3 * vb + 2]);
            const terrain::WaterModel::Cover wc = m.water_cover(scene.field, sx, sz);
            const bool wet = wc.level && wc.vis > 0.0f && *wc.level + 0.30f > terrain::ground_drawn(scene.field, sx, sz);
            secs[d.section_piece[k]].push_back(Sec{d.section_u[k], 0.5f * (d.positions[3 * va + 1] + d.positions[3 * vb + 1]),
                                                   std::max(d.alpha[va], d.alpha[vb]), wet, sx, sz, joined[k] != 0});
        }
        // r9: the white sheet's segments per piece (it draws the fully white sections).
        std::vector<std::vector<std::uint32_t>> sheet_segs(m.net.pieces.size());
        for (std::size_t k = 0; k + 1 < d.white_secs.size(); ++k) {
            if (!d.white_secs[k + 1].brk && d.white_secs[k].piece == d.white_secs[k + 1].piece) {
                sheet_segs[d.white_secs[k].piece].push_back(static_cast<std::uint32_t>(k));
            }
        }
        std::int64_t joins = 0;
        std::int64_t gaps = 0;
        float worst_gap = 0.0f;
        std::int64_t wide = 0;
        std::int64_t rises = 0;
        float worst_rise = 0.0f;
        godot::String gap_at;
        godot::String rise_at;
        for (const std::uint32_t pi : ids) {
            const terrain::Piece& p = m.net.pieces[pi];
            if (p.kind != terrain::PieceKind::ribbon) {
                continue;
            }
            const std::vector<Sec>& sv = secs[pi];
            float peak = 0.0f;
            for (const Sec& q : sv) {
                peak = std::max(peak, q.a);
            }
            // Samples along P_0 to P_4.
            std::vector<float> len(5, 0.0f);
            for (int j = 0; j < 4; ++j) {
                len[static_cast<std::size_t>(j + 1)] =
                    len[static_cast<std::size_t>(j)] +
                    static_cast<float>(std::hypot(static_cast<double>(p.p[static_cast<std::size_t>(j + 1)].x - p.p[static_cast<std::size_t>(j)].x),
                                                  static_cast<double>(p.p[static_cast<std::size_t>(j + 1)].z - p.p[static_cast<std::size_t>(j)].z)) /
                                       1000.0);
            }
            const float total = len[4];
            float run = 0.0f;
            int prev = 0;  // the last sample that showed: 0 none yet, 1 the strip, 2 water
            bool any_join = false;
            // r6: a tributary's strip ends on its main strip at P_2.
            const bool trib = terrain::ribbon_main_piece(m.net, p.cell) != static_cast<std::int32_t>(pi);
            const float upto = trib ? len[2] : total;
            for (float x = 0.0f; x <= upto + 1e-3f; x += 0.5f) {
                int j = 0;
                while (j < 3 && len[static_cast<std::size_t>(j + 1)] < x) {
                    ++j;
                }
                const float seg = std::max(1e-6f, len[static_cast<std::size_t>(j + 1)] - len[static_cast<std::size_t>(j)]);
                const float fr = std::clamp((x - len[static_cast<std::size_t>(j)]) / seg, 0.0f, 1.0f);
                const float u = static_cast<float>(j) + fr;
                const terrain::PointMm& pa = p.p[static_cast<std::size_t>(j)];
                const terrain::PointMm& pb = p.p[static_cast<std::size_t>(j + 1)];
                const float X = static_cast<float>((static_cast<double>(pa.x) + static_cast<double>(fr) * static_cast<double>(pb.x - pa.x)) / 1000.0);
                const float Z = static_cast<float>((static_cast<double>(pa.z) + static_cast<double>(fr) * static_cast<double>(pb.z - pa.z)) / 1000.0);
                // The strip: its alpha interpolated between drawn sections (0 in a gap).
                float ra = 0.0f;
                for (std::size_t k = 0; k + 1 < sv.size(); ++k) {
                    if (sv[k].u <= u && u <= sv[k + 1].u && sv[k].joined) {
                        const float f = sv[k + 1].u > sv[k].u ? (u - sv[k].u) / (sv[k + 1].u - sv[k].u) : 0.0f;
                        ra = sv[k].a + f * (sv[k + 1].a - sv[k].a);
                    }
                }
                const terrain::WaterModel::Cover wc = m.water_cover(scene.field, X, Z);
                const float g = terrain::ground_drawn(scene.field, X, Z);
                const bool water = wc.level && *wc.level - g >= 0.05f && wc.vis >= 0.5f;
                bool shows = water || (peak > 0.0f && ra >= 0.3f * peak);
                if (!shows && !sheet_segs[pi].empty()) {
                    const terrain::SheetSample sm = terrain::sheet_best(d.white_secs, sheet_segs[pi], X, Z);
                    shows = sm.hit && sm.cov * sm.w >= 0.3f;
                }
                const int kind = water ? 2 : shows ? 1 : 0;
                any_join = any_join || water;
                if (kind == 0) {
                    run += 0.5f;
                    continue;
                }
                if (run > 1.0f && prev != 0) {
                    ++gaps;
                    if (run > worst_gap) {
                        worst_gap = run;
                        gap_at = " at X " + m3(static_cast<double>(X)) + " Z " + m3(static_cast<double>(Z));
                    }
                }
                run = 0.0f;
                prev = kind;
            }
            joins += any_join ? 1 : 0;
            if (terrain::ribbon_band(p) >= 1) {
                ++wide;
                for (std::size_t k = 1; k < sv.size(); ++k) {
                    if (sv[k].wet || sv[k - 1].wet) {
                        continue;  // the join: the strip meets the other water's level
                    }
                    const float r = sv[k].y - sv[k - 1].y;
                    if (r > 0.01f) {
                        ++rises;
                    }
                    if (r > worst_rise) {
                        worst_rise = r;
                        rise_at = " at X " + m3(static_cast<double>(sv[k].x)) + " Z " + m3(static_cast<double>(sv[k].z));
                    }
                }
                const std::int32_t sp = terrain::ribbon_successor(m.net, p);
                if (sp >= 0 && !sv.empty() && !secs[static_cast<std::size_t>(sp)].empty() &&
                    m.net.pieces[static_cast<std::size_t>(sp)].kind == terrain::PieceKind::ribbon && sv.back().u > 3.99f &&
                    secs[static_cast<std::size_t>(sp)].front().u < 0.01f && !sv.back().wet && !secs[static_cast<std::size_t>(sp)].front().wet) {
                    const float r = secs[static_cast<std::size_t>(sp)].front().y - sv.back().y;
                    rises += r > 0.01f ? 1 : 0;
                    worst_rise = std::max(worst_rise, r);
                }
            }
        }
        // r6 (headset feedback 4, B and D): no gap over 1 m anywhere along a
        // stream (r5 counted only gaps next to other water, bound 7 of at most
        // 5 m), and the drawn centre never rises by more than 1 cm (r5: 3 cm,
        // bound 7 rises of at most 0.15 m).
        c.check(joins > 0 && gaps == 0, "T128 " + num(joins) + " ribbon pieces meet other water; gaps over 1 m along any stream: " + num(gaps) +
                                             " (longest " + m3(static_cast<double>(worst_gap)) + " m" + gap_at + ")");
        // r6: a channel's level never rises downstream either (within it and into its successor).
        std::int64_t ch_rises = 0;
        for (const terrain::Piece& p : m.net.pieces) {
            if (p.kind != terrain::PieceKind::channel) {
                continue;
            }
            ch_rises += p.s_out > p.s_in + 10 ? 1 : 0;
            const std::int32_t sp = terrain::ribbon_successor(m.net, p);
            if (sp >= 0 && m.net.pieces[static_cast<std::size_t>(sp)].is_channel()) {
                ch_rises += m.net.pieces[static_cast<std::size_t>(sp)].s_in > p.s_out + 10 ? 1 : 0;
            }
        }
        c.check(ch_rises == 0, "T129 channel levels never rise by more than 0.01 m downstream (" + num(ch_rises) + " rises)");
        c.check(wide > 0 && rises == 0, "T129 " + num(wide) + " ribbon pieces 1 m or wider: the drawn centre rises by more than 0.01 m " +
                                            num(rises) + " times (largest rise " + m3(static_cast<double>(worst_rise)) + " m" + rise_at + ")");

        // T130 (spec r6.6, r6.2): no ribbon section with q >= 0.5 is level or
        // carved. Carved: no such rl section has the bed cut of r5 A (the cut
        // of r3 C where the ground rises above the never-rising level stays;
        // counted). Level: in the drawn strips every fully draped section's
        // sides lie on their own ground + lift (+ the fill where the surface
        // stands above it), at most 1:2 above the centre, within 1 cm.
        std::int64_t white_secs = 0;
        std::int64_t bed_cut = 0;
        for (std::size_t i = 0; i < m.rl_white.size(); ++i) {
            if (m.rl_white[i] >= terrain::DRAPE_FULL_Q) {
                ++white_secs;
                bed_cut += m.rl_cut[i] == 2 ? 1 : 0;
            }
        }
        // r9 (headset feedback 5, item 1): the fully white sections are drawn
        // by the sheet, which lies on the drawn ground: no vertex more than
        // the lift above its ground, every vertex past the meeting point
        // (edge value 0.75 or more) under it, and no fully white section left
        // in the LOD 0 strips.
        std::int64_t strip_white = 0;
        for (std::size_t k = 0; k < d.section_first.size(); ++k) {
            strip_white += d.section_drape[k] >= terrain::SHEET_FULL_WD + 0.01f && d.section_count[k] == 5 ? 1 : 0;
        }
        const int tiles = terrain::surface_tiles(m);
        const float origin = static_cast<float>(m.grid.origin_mm) / 1000.0f;
        const auto sb = terrain::white_sheet_buckets(d.white_secs, origin, tiles);
        std::int64_t sheet_v = 0;
        std::int64_t above = 0;
        std::int64_t edge_out = 0;
        std::int64_t edge_up = 0;
        float worst_above = 0.0f;
        godot::String above_at;
        for (int t = 0; t < tiles * tiles; ++t) {
            const terrain::WaterMeshData sh =
                terrain::white_sheet_tile(scene.field, d.white_secs, sb[static_cast<std::size_t>(t)], {}, t % tiles, t / tiles, origin);
            for (std::size_t v = 0; v < sh.vertex_count(); ++v) {
                ++sheet_v;
                const float X = sh.positions[3 * v];
                const float Z = sh.positions[3 * v + 2];
                const float up = sh.positions[3 * v + 1] - terrain::ground_drawn(scene.field, X, Z);
                if (up > terrain::SHEET_LIFT_M + 0.001f) {
                    ++above;
                }
                if (up - terrain::SHEET_LIFT_M > worst_above) {
                    worst_above = up - terrain::SHEET_LIFT_M;
                    above_at = " at X " + m3(static_cast<double>(X)) + " Z " + m3(static_cast<double>(Z));
                }
                if (sh.edge[v] >= 0.75f) {
                    ++edge_out;
                    edge_up += up >= 0.0f ? 1 : 0;
                }
            }
        }
        c.check(white_secs > 0 && bed_cut == 0 && sheet_v > 0 && above == 0 && edge_out > 0 && edge_up == 0,
                "T130 " + num(white_secs) + " stream sections with q >= 0.5: " + num(bed_cut) + " with a bed cut (" + num(m.drape_cut) +
                    " cut where the ground rises along the path); white sheet " + num(sheet_v) + " vertices from " +
                    num(static_cast<std::int64_t>(d.white_secs.size())) + " sections: above their ground by more than the lift " + num(above) +
                    " (worst " + m3(static_cast<double>(worst_above)) + " m" + above_at + "), edge vertices " + num(edge_out) + " of which not under the ground " +
                    num(edge_up) + "; fully white sections still in the strips " + num(strip_white));
        // T134 (r9, headset feedback 5, item 3): a clear stretch beside a
        // rapid lies flat: no vertex of an undraped LOD 0 section stands
        // more than 5 cm above the section's centre (the drawn strip only).
        std::int64_t clear_secs = 0;
        std::int64_t peaked = 0;
        float worst_peak = 0.0f;
        godot::String peak_at;
        for (std::size_t k = 0; k < d.section_first.size(); ++k) {
            if (d.section_drape[k] > 0.0f || d.section_count[k] < 3) {
                continue;
            }
            ++clear_secs;
            const std::uint32_t f = d.section_first[k];
            const std::uint32_t n = d.section_count[k];
            const float yc = d.positions[3 * (f + n / 2) + 1];
            float hi = 0.0f;
            for (std::uint32_t v = f; v < f + n; ++v) {
                hi = std::max(hi, d.positions[3 * v + 1] - yc);
            }
            if (hi > 0.05f) {
                ++peaked;
            }
            if (hi > worst_peak) {
                worst_peak = hi;
                peak_at = " at X " + m3(static_cast<double>(d.positions[3 * (f + n / 2)])) + " Z " + m3(static_cast<double>(d.positions[3 * (f + n / 2) + 2]));
            }
        }
        c.check(clear_secs > 0 && peaked == 0, "T134 " + num(clear_secs) + " undraped ribbon sections: a vertex more than 0.05 m above the centre in " +
                                                   num(peaked) + " (worst " + m3(static_cast<double>(worst_peak)) + " m" + peak_at + ")");
    }

    // T131 to T133 (spec r6.6, r6.4): the stones along water.
    {
        const std::vector<terrain::WaterStone>& st = preview.water_stones();
        const auto& wc = preview.water_counts();
        std::int64_t floating = 0;
        float worst = 0.0f;
        godot::String worst_at;
        for (const terrain::WaterStone& s : st) {
            // The base plane (it follows the slope) against the drawn ground
            // at the centre and eight points at 0.4 d.
            float above = s.y - terrain::ground_drawn(scene.field, s.x, s.z);
            for (int k = 0; k < 8; ++k) {
                const float a = 0.7853982f * static_cast<float>(k);
                const float dx = 0.4f * s.d * std::cos(a);
                const float dz = 0.4f * s.d * std::sin(a);
                above = std::max(above, s.y + s.gx * dx + s.gz * dz - terrain::ground_drawn(scene.field, s.x + dx, s.z + dz));
            }
            floating += above > 0.005f ? 1 : 0;
            if (above > worst) {
                worst = above;
                worst_at = " at X " + m3(static_cast<double>(s.x)) + " Z " + m3(static_cast<double>(s.z));
            }
        }
        c.check(!st.empty() && floating == 0, "T131 " + num(static_cast<std::int64_t>(st.size())) + " stones: lowest point above the drawn ground under it: " +
                                                  num(floating) + " (worst " + m3(static_cast<double>(worst)) + " m" + worst_at + ")");
        c.check(st.size() <= terrain::STONE_CAP && st.size() == wc.stones && (wc.stones_wanted <= terrain::STONE_CAP) == (preview.water_stone_scale() >= 1.0f),
                "T132 stones " + num(static_cast<std::int64_t>(st.size())) + " of " + num(static_cast<std::int64_t>(wc.stones_wanted)) + " wanted, cap " +
                    num(static_cast<std::int64_t>(terrain::STONE_CAP)) + " (bank " + num(static_cast<std::int64_t>(wc.stone_kinds[0])) + ", stream " +
                    num(static_cast<std::int64_t>(wc.stone_kinds[1])) + ", pool " + num(static_cast<std::int64_t>(wc.stone_kinds[2])) + ", spring " +
                    num(static_cast<std::int64_t>(wc.stone_kinds[3])) + ", scatter " + num(static_cast<std::int64_t>(wc.stone_kinds[4])) + ")");
        const terrain::PoolShore shore = terrain::pool_shore(m, scene.field);
        std::map<std::pair<std::int64_t, std::int64_t>, std::vector<std::size_t>> pool_at;  // 2 m buckets
        for (std::size_t i = 0; i < st.size(); ++i) {
            if (st[i].kind == terrain::StoneKind::pool) {
                pool_at[{static_cast<std::int64_t>(std::floor(st[i].x / 2.0f)), static_cast<std::int64_t>(std::floor(st[i].z / 2.0f))}].push_back(i);
            }
        }
        std::int64_t corners = 0;
        std::int64_t bare = 0;
        godot::String bare_at;
        for (const terrain::ShoreCorner& k : shore.points) {
            if (k.stream || k.turn_deg <= terrain::POOL_CORNER_DEG) {
                continue;
            }
            ++corners;
            bool near = false;
            const auto bx = static_cast<std::int64_t>(std::floor(k.x / 2.0f));
            const auto bz = static_cast<std::int64_t>(std::floor(k.z / 2.0f));
            for (std::int64_t dz = -1; dz <= 1 && !near; ++dz) {
                for (std::int64_t dx = -1; dx <= 1 && !near; ++dx) {
                    const auto it = pool_at.find({bx + dx, bz + dz});
                    if (it == pool_at.end()) {
                        continue;
                    }
                    for (const std::size_t i : it->second) {
                        if ((st[i].x - k.x) * (st[i].x - k.x) + (st[i].z - k.z) * (st[i].z - k.z) <= 1.0f) {
                            near = true;
                            break;
                        }
                    }
                }
            }
            if (!near) {
                ++bare;
                bare_at = " at X " + m3(static_cast<double>(k.x)) + " Z " + m3(static_cast<double>(k.z));
            }
        }
        // Under the cap a corner's stone may be thinned out with the others.
        const bool capped = preview.water_stone_scale() < 1.0f;
        c.check(m.pools == 0 || (corners > 0 && (bare == 0 || capped)),
                "T133 " + num(m.pools) + " pools, " + num(corners) + " shore corners over 20 degrees: without a stone within 1 m " + num(bare) +
                    (capped ? godot::String(" (thinned by the cap)") : godot::String()) + bare_at);
    }

    // T123 (spec T122): every entry node: widths, heights and the cross-fade.
    {
        std::int64_t entries = 0;
        std::int64_t bad_w = 0;
        std::int64_t bad_y = 0;
        std::int64_t bad_a = 0;
        float worst_y = 0.0f;
        for (std::size_t i = 0; i < m.net.pieces.size(); ++i) {
            const terrain::Piece& p = m.net.pieces[i];
            if (p.kind != terrain::PieceKind::entry) {
                continue;
            }
            ++entries;
            const terrain::PieceHit h0 = terrain::piece_hit(p, p.p[0]);
            bad_w += std::llabs(2 * (terrain::width_at(p, h0) / 2) - p.w_in) <= 1 ? 0 : 1;
            const float X = static_cast<float>(p.p[0].x) / 1000.0f;
            const float Z = static_cast<float>(p.p[0].z) / 1000.0f;
            // r4: the ribbon's water stands ribbon_depth_m(w) over its ground.
            const float ribbon_y = terrain::ground_drawn(scene.field, X, Z) + terrain::ribbon_depth_m(p.w_in);
            const float channel_y = rel.map(static_cast<float>(terrain::level_at(p, h0)) / 1000.0f);
            worst_y = std::max(worst_y, std::fabs(ribbon_y - channel_y) - terrain::ribbon_depth_m(p.w_in));
            bad_y += std::fabs(ribbon_y - channel_y) <= 0.05f + terrain::ribbon_depth_m(p.w_in) ? 0 : 1;
            terrain::WaterMeshData d;
            const auto id = static_cast<std::uint32_t>(i);
            terrain::ribbon_mesh(m, scene.field, std::span<const std::uint32_t>(&id, 1), 0, d);
            const float p2x = static_cast<float>(p.p[2].x) / 1000.0f;
            const float p2z = static_cast<float>(p.p[2].z) / 1000.0f;
            bool zero = false;
            for (std::size_t v = 2; v < d.vertex_count(); v += 5) {
                if (std::fabs(d.positions[3 * v] - p2x) < 0.002f && std::fabs(d.positions[3 * v + 2] - p2z) < 0.002f) {
                    zero = d.alpha[v] == 0.0f;
                }
            }
            // r9: a white entry's last section is the sheet's: its weight there is 0.
            for (const terrain::WhiteSec& w : d.white_secs) {
                if (std::fabs(w.x - p2x) < 0.002f && std::fabs(w.z - p2z) < 0.002f) {
                    zero = w.w == 0.0f;
                }
            }
            bad_a += zero ? 0 : 1;
        }
        c.check(entries > 0 && bad_w == 0 && bad_y == 0 && bad_a == 0,
                "T123 " + num(entries) + " entry nodes: ribbon and channel widths within 1 mm (" + num(bad_w) + " not), ribbon and channel Y within 0.05 m plus the ribbon's depth (worst " +
                    m3(static_cast<double>(worst_y)) + "; " + num(bad_y) + " not), ribbon COLOR.a 0 at P_2 (" + num(bad_a) + " not)");
    }
}

void run_water_v3d11_check(TerrainPreview& preview, TerrainChecker& c) {
    // T120 (spec T119): --look-v3d11 water: V3D-11's sea material, no surfaces, no carving.
    if (!preview.look_v3d11_water()) {
        return;
    }
    godot::MeshInstance3D* sea = preview.sea_node();
    const godot::Ref<godot::PlaneMesh> plane = sea != nullptr ? godot::Ref<godot::PlaneMesh>(sea->get_mesh()) : godot::Ref<godot::PlaneMesh>();
    const godot::Ref<godot::StandardMaterial3D> sm = plane.is_valid() ? godot::Ref<godot::StandardMaterial3D>(plane->get_material())
                                                                       : godot::Ref<godot::StandardMaterial3D>();
    const bool unshaded_ok = sm.is_valid() && (!preview.look().sea || sm->get_shading_mode() == godot::BaseMaterial3D::SHADING_MODE_UNSHADED);
    c.check(sm.is_valid() && sm->get_transparency() == godot::BaseMaterial3D::TRANSPARENCY_DISABLED && unshaded_ok,
            "T120 --look-v3d11 water: the sea is V3D-11's opaque StandardMaterial3D (unshaded with V3D-04's sea)");
    c.check(preview.inland_water_node() == nullptr && preview.get_node_or_null("InlandWater") == nullptr,
            "T120 --look-v3d11 water: no inland or ribbon surface");
    c.check(!preview.water_new() && (preview.scene().plan == nullptr || preview.scene().plan->water == nullptr),
            "T120 --look-v3d11 water: the bands neither carve nor paint");
}

}  // namespace unmapped
