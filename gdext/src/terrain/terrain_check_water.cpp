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
//   T176 (r20) streams on their valley's low line
//   T178 (r21) wide streams in a carved bed: the white sheet under the land at its banks

#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <array>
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
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/bog.hpp"
#include "terrain/cover.hpp"
#include "terrain/detail.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/water.hpp"
#include "terrain/water_edges.hpp"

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
                                         " at (" + m3(static_cast<double>(bx)) + ", " + m3(static_cast<double>(bz)) + ") ground " + m3(static_cast<double>(gb)) + " drawn " +
                                         m3(static_cast<double>(terrain::ground_drawn(scene.field, bx, bz))) + " level " + m3(static_cast<double>(level)) + " r " + m3(r) +
                                         " level there " + godot::String(preview.water_level_at(bx, bz) ? m3(static_cast<double>(*preview.water_level_at(bx, bz))) : godot::String("none")));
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
            const float bed = rel.map(static_cast<float>(terrain::relief_mm(in.elevation[deepest])) / 1000.0f);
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
            const float lvl = sf ? *sf - terrain::ribbon_depth_m(terrain::width_at(p, ph))
                                 : rel.map((static_cast<float>(rl) - m.ribbon_sink_mm(ids[k], ph)) / 1000.0f);
            const float base = rl != terrain::NO_LEVEL ? std::max(g0, lvl) - g0 + gnd : gnd;
            // r10 (feedback 6, item 1): a strip's end section over other water
            // that is fully there is drawn on that water's level at alpha 0.
            {
                const terrain::WaterModel::Cover wc0 = m.water_cover(scene.field, cx, cz);
                const float gc0 = terrain::ground_drawn(scene.field, cx, cz);
                if (wc0.level && wc0.vis * std::clamp((*wc0.level - gc0) / terrain::RIBBON_XFADE_M, 0.0f, 1.0f) >= 0.999f) {
                    continue;
                }
            }
            // r10 (feedback 6, item 3): a sunk stream lies up to its sink depth deeper in its carved bed.
            const float sunk = m.ribbon_sink(ids[k], ph) * terrain::sink_depth_m(terrain::width_at(p, ph));
            float dy = cy - base;
            if (dy > 0.27f && sunk > 0.0f) {
                dy = std::max(0.27f, dy - sunk);
            }
            lo = std::min(lo, dy);
            hi = std::max(hi, dy);
            if ((dy < -0.10f || dy > 0.27f) && bad_h < 4) {
                TerrainChecker::info("T122 off: piece " + num(static_cast<std::int64_t>(ids[k])) + " sink " + m3(static_cast<double>(sunk)) + " sf " +
                                     (sf ? m3(static_cast<double>(*sf)) : godot::String("-")) + " lvl " + m3(static_cast<double>(lvl)) + " g0 " +
                                     m3(static_cast<double>(g0)) + " dy " + m3(static_cast<double>(dy)) + " at (" + m3(static_cast<double>(cx)) + ", " + m3(static_cast<double>(cz)) + ") Y " + m3(static_cast<double>(cy)) +
                                     " drawn " + m3(static_cast<double>(terrain::ground_drawn(scene.field, cx, cz))) +
                                     (data != nullptr ? " terrain3d get_height " + m3(static_cast<double>(t3d_height(data, cx, cz))) : godot::String()));
                godot::String vs = "T122 off section: count " + num(static_cast<std::int64_t>(cn)) + " sections " + num(static_cast<std::int64_t>(d.section_first.size())) + " u " +
                                   m3(static_cast<double>(d.section_u[sm])) + " white " + m3(static_cast<double>(d.section_white[sm])) + " drape " + m3(static_cast<double>(d.section_drape[sm]));
                for (std::size_t q = 0; q < cn; ++q) {
                    vs += " [" + m3(static_cast<double>(d.positions[3 * (m0 + q)])) + " " + m3(static_cast<double>(d.positions[3 * (m0 + q) + 1])) + " " +
                          m3(static_cast<double>(d.positions[3 * (m0 + q) + 2])) + " a " + m3(static_cast<double>(d.alpha[m0 + q])) + "]";
                }
                TerrainChecker::info(vs);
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
        // T174 (r19, V3D-13 water round: Paul's 2048 run, slabs with straight
        // edges and a step): a pool's drawn surface ends where its level
        // meets the drawn ground. Every pool vertex with a neighbour outside
        // its level (not beside one of its outlets) stands at most 0.10 m
        // over its drawn (carved) ground, but for at most 6 % of them (a
        // pool against a lake, channel or other pool, which r5 fades out
        // over its last triangle). r18 left pools flooded before the
        // canyons and cuts: this world 74 of 629 edges (11.8 %), seed 42
        // at 2048 1,249 of 4,708 (26.5 %); r19 28 of 668 and 83 of 3,796.
        const terrain::WaterModel::PoolEdgeStats pe = m.pool_edge_stats(uncarved);
        c.check(pe.over10 * 100 <= 6 * pe.edge, "T174 pool edges " + num(pe.edge) + ": over the drawn ground by more than 0.10 m " + num(pe.over10) + ", by more than 0.30 m " +
                                    num(pe.over30) + " in " + num(pe.pools_over30) + " pools (bound: over 0.10 m at most 6 % of the edges; deepest " + m3(static_cast<double>(pe.worst_m)) + " m at " +
                                    m3(static_cast<double>(pe.worst_x)) + " " + m3(static_cast<double>(pe.worst_z)) + "); pools lowered to their rim " +
                                    num(m.pools_rimmed) + ", dried " + num(m.pools_dried) + ", shore vertices added " + num(m.pool_shore_added));
    }

    // T174 (r19, second part): a canyon ends in a funnel. At every canyon
    // section that is the first or last of its run, the floor's half width
    // is the stream's half width + CANYON_FLOOR_MM (r18: + 1.5 s, a square
    // cross wall where the floor ended).
    {
        std::int64_t ends = 0;
        std::int64_t wide = 0;
        for (std::size_t pi = 0; pi + 1 < m.rl_first.size() && pi < m.net.pieces.size(); ++pi) {
            const terrain::Piece& p = m.net.pieces[pi];
            if (p.kind != terrain::PieceKind::ribbon || m.rl_canyon_mm.size() != m.rl_u.size()) {
                continue;
            }
            const std::size_t a = m.rl_first[pi];
            const std::size_t e = m.rl_first[pi + 1];
            for (std::size_t i = a; i < e; ++i) {
                if (m.rl_canyon_mm[i] == terrain::NO_LEVEL || i >= m.rl_canyon_end_m.size() || m.rl_canyon_end_m[i] > 0.01f) {
                    continue;
                }
                ++ends;
                // The section's place on the piece (rl_u = j + a / b).
                terrain::PieceHit h;
                h.j = std::clamp(static_cast<int>(m.rl_u[i]), 0, 3);
                h.b = 10000;
                h.a = std::clamp<std::int64_t>(std::llround(static_cast<double>(m.rl_u[i] - static_cast<float>(h.j)) * 10000.0), 0, 10000);
                const std::int64_t half = m.canyon_half_mm(static_cast<std::uint32_t>(pi), h);
                wide += half > terrain::width_at(p, h) / 2 + terrain::CANYON_FLOOR_MM + 1 ? 1 : 0;
            }
        }
        c.check(m.canyon_runs == 0 || (ends > 0 && wide == 0), "T174 canyons " + num(m.canyon_runs) + " (" + num(m.canyon_sections) + " sections): run ends " + num(ends) +
                                                                   ", with a floor wider than the stream's half width + " +
                                                                   num(terrain::CANYON_FLOOR_MM) + " mm " + num(wide) + " (bound 0)");
    }

    // T176 (r20, V3D-13 stream round: Paul's gully at 2048, a stream on the
    // side wall a metre over the gully's floor): a stream runs on its
    // valley's low line. Of the ribbon sections not under other water, those
    // whose drawn valley low (across the flow, within VALLEY_SEEK_MM, the
    // ground rising past it) lies outside the strip with the centre more
    // than STREAM_LOW_TOL_M over it are at most T176_BOUND_PM per mille
    // at --relief 1.
    {
        const terrain::StreamLowStats ls = terrain::stream_low_stats(m, preview.scene().field);
        // Bound at the true surface (--relief 1): 4.2 per mille there before
        // r20, 2.0 with it. At another relief the measure is shown, not
        // bounded (an exaggerated ground reads its small dips as lows).
        constexpr std::int64_t T176_BOUND_PM = 3;
        const bool bounded = std::abs(terrain::relief_option(m.relief) - 1.0f) < 0.01f;
        c.check(!bounded || (ls.sections > 0 && ls.off_low * 1000 <= T176_BOUND_PM * ls.sections),
                "T176 ribbon sections " + num(ls.sections) + ": off the valley's low line by more than " + m3(static_cast<double>(terrain::STREAM_LOW_TOL_M)) + " m " +
                    num(ls.off_low) + " (1 m or wider " + num(ls.off_low_wide) + "), by more than 0.5 m " + num(ls.over_50) + (bounded ? " (bound " + num(T176_BOUND_PM) + " per mille" : godot::String(" (not bounded at this relief")) +
                    "; worst " + m3(static_cast<double>(ls.worst_m)) + " m at " + m3(static_cast<double>(ls.worst_x)) + " " + m3(static_cast<double>(ls.worst_z)) +
                    "); centres moved " + num(m.valley_moved) + ", sections on a valley floor " + num(m.floor_sections) + " (capped " + num(m.floor_capped) + ")");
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
        terrain::white_sheet_levels(scene.field, d.white_secs);  // r12: as the scene does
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
        std::int64_t higher = 0;  // r14: rises on a run into higher water (reported)
        float worst_higher = 0.0f;
        const auto into_higher = [&](std::size_t q) { return q < m.piece_into_higher.size() && m.piece_into_higher[q] != 0; };
        godot::String gap_at;
        godot::String rise_at;
        godot::Ref<godot::FileAccess> t129_out;
        if (!options.reference_dir.is_empty()) {
            t129_out = godot::FileAccess::open(options.reference_dir.path_join("t129-rises.txt"), godot::FileAccess::WRITE);
        }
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
                    if (into_higher(pi)) {
                        higher += r > 0.01f ? 1 : 0;
                        worst_higher = std::max(worst_higher, r);
                        continue;
                    }
                    if (r > 0.01f) {
                        ++rises;
                        if (t129_out.is_valid()) {
                            t129_out->store_line("rise piece " + num(pi) + " u " + m3(static_cast<double>(sv[k - 1].u)) + " " + m3(static_cast<double>(sv[k].u)) + " y " +
                                                 m3(static_cast<double>(sv[k - 1].y)) + " " + m3(static_cast<double>(sv[k].y)) + " at " + m3(static_cast<double>(sv[k].x)) +
                                                 " " + m3(static_cast<double>(sv[k].z)) + " g " + m3(static_cast<double>(terrain::ground_drawn(scene.field, sv[k].x, sv[k].z))) +
                                                 " sf " + m3(static_cast<double>(m.ribbon_surface_m(pi, terrain::piece_hit(p, terrain::PointMm{std::llround(static_cast<double>(sv[k - 1].x) * 1000.0), std::llround(static_cast<double>(sv[k - 1].z) * 1000.0)})).value_or(-1.0f))) +
                                                 " " + m3(static_cast<double>(m.ribbon_surface_m(pi, terrain::piece_hit(p, terrain::PointMm{std::llround(static_cast<double>(sv[k].x) * 1000.0), std::llround(static_cast<double>(sv[k].z) * 1000.0)})).value_or(-1.0f))) +
                                                 (trib ? " trib" : "") + " a " + m3(static_cast<double>(sv[k - 1].a)) + " " + m3(static_cast<double>(sv[k].a)));
                        }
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
                    if (into_higher(pi) || into_higher(static_cast<std::size_t>(sp))) {
                        higher += r > 0.01f ? 1 : 0;
                        worst_higher = std::max(worst_higher, r);
                        continue;
                    }
                    rises += r > 0.01f ? 1 : 0;
                    if (r > worst_rise) {
                        worst_rise = r;
                        rise_at = " at X " + m3(static_cast<double>(secs[static_cast<std::size_t>(sp)].front().x)) + " Z " +
                                  m3(static_cast<double>(secs[static_cast<std::size_t>(sp)].front().z));
                    }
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
                                            num(rises) + " times (largest rise " + m3(static_cast<double>(worst_rise)) + " m" + rise_at +
                                            "); r15: tributaries dropped " + num(m.drops) + " (" + num(m.surf_dropped) + " sections), settled " + num(m.surf_settled) + "; r14: no sill class, held surfaces " + num(m.surf_held) + ", canyons " + num(m.canyon_runs) +
                                            " (" + num(m.canyon_sections) + " sections, deepest " +
                                            m3(static_cast<double>(m.canyon_depth_max_mm) / 1000.0) + " m world" +
                                            (m.canyon_deepest ? " at X " + m3(static_cast<double>(m.canyon_deepest->x) / 1000.0) + " Z " + m3(static_cast<double>(m.canyon_deepest->z) / 1000.0) : godot::String()) +
                                            "), perched pools lowered " +
                                            num(m.pools_lowered) + ", rises kept into other water " + num(m.rises_kept) +
                                            "; into higher water (reported: the stream coming in lies under the channel, lake or sea it ends in) " +
                                            num(higher) + " on " + num(m.rises_into_higher) + " sections, largest " + m3(static_cast<double>(worst_higher)) + " m; drowned by it (backwater) " + num(m.surf_backed) + " sections)");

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
        std::int64_t fill_v = 0;
        float fill_max = 0.0f;
        godot::String above_at;
        std::vector<terrain::WaterMeshData> sheets(static_cast<std::size_t>(tiles) * static_cast<std::size_t>(tiles));
        for (int t = 0; t < tiles * tiles; ++t) {
            sheets[static_cast<std::size_t>(t)] =
                terrain::white_sheet_tile(scene.field, d.white_secs, sb[static_cast<std::size_t>(t)], {}, t % tiles, t / tiles, origin);
            const terrain::WaterMeshData& sh = sheets[static_cast<std::size_t>(t)];
            for (std::size_t v = 0; v < sh.vertex_count(); ++v) {
                ++sheet_v;
                const float X = sh.positions[3 * v];
                const float Z = sh.positions[3 * v + 2];
                const float up = sh.positions[3 * v + 1] - terrain::ground_drawn(scene.field, X, Z);
                // r11 (item 2): inside the stream's width the white water fills
                // the V of its bed: a vertex may stand over its ground by the
                // lift and the fill allowed there (at most the fill depth of
                // its cross line, which is at most 0.3 of the width and 1 m).
                const float allow = terrain::SHEET_LIFT_M + (v < sh.fill.size() ? sh.fill[v] : 0.0f);
                fill_v += v < sh.fill.size() && sh.fill[v] > 0.0f ? 1 : 0;
                fill_max = std::max(fill_max, v < sh.fill.size() ? sh.fill[v] : 0.0f);
                if (up > allow + 0.001f) {
                    ++above;
                }
                if (up - allow > worst_above) {
                    worst_above = up - allow;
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
                    num(static_cast<std::int64_t>(d.white_secs.size())) + " sections (" + num(fill_v) + " filling a V, deepest fill " + m3(static_cast<double>(fill_max)) +
                    " m): above their ground by more than the lift and the fill " + num(above) +
                    " (worst " + m3(static_cast<double>(worst_above)) + " m" + above_at + "), edge vertices " + num(edge_out) + " of which not under the ground " +
                    num(edge_up) + "; fully white sections still in the strips " + num(strip_white));
        // T136 (r12, headset feedback 8): the white sheet is one sheet along
        // each run: no hole and no step along the centre line, and no ground
        // of the middle half of the width above the surface.
        const terrain::SheetJoinReport jr = terrain::sheet_join_report(scene.field, d.white_secs, sheets);
        // Gated: holes and bare ground (bound 0). The steps (the surface's
        // depth changing by more than SHEET_STEP_TOL_M over 0.5 m, a water
        // lip or ramp rather than a gap) are reported, not gated.
        c.check(jr.points > 0 && jr.holes == 0 && jr.bare == 0,
                "T136 white sheet along its runs: " + num(jr.points) + " centre points, holes " + num(jr.holes) +
                    (jr.holes > 0 ? " (first at X " + m3(static_cast<double>(jr.hole_x)) + " Z " + m3(static_cast<double>(jr.hole_z)) + ")" : godot::String()) +
                    ", (reported) steps over the ground's change + " + m3(static_cast<double>(terrain::SHEET_STEP_TOL_M)) + " m " + num(jr.steps) + " (worst " +
                    m3(static_cast<double>(jr.worst_step)) + " at X " + m3(static_cast<double>(jr.step_x)) + " Z " + m3(static_cast<double>(jr.step_z)) +
                    "); middle-half points " + num(jr.mid_points) + " with the ground above the surface " + num(jr.bare) + " (worst " +
                    m3(static_cast<double>(jr.worst_bare)) + " m at X " + m3(static_cast<double>(jr.bare_x)) + " Z " + m3(static_cast<double>(jr.bare_z)) + ")");
        // T178 (r21, r18 B decided: carve a bed): a wide white stream lies in
        // a carved bed, so its water stands at or under the land at its
        // banks: wide beds under white water exist, and the white sheet's
        // level stands more than 0.2 m over the land just past its soft edge
        // (0.5 m out) on at most T178_BOUND_PM per mille of its sides. The
        // ribbon strips' measure (r18 B's and the same past the soft edge)
        // is reported. The bound is a guard against water standing over its
        // land, not what tells r21 from r20 (that is wide beds > 0): on the
        // check world r21 measured 65 to 82 per mille (pads on and off,
        // --relief 1 and 1.5, generator 0.42.0 and 0.44.0), r20 73 to 103;
        // 100 leaves about a fifth over the worst r21 measure.
        {
            constexpr std::int64_t T178_BOUND_PM = 100;
            const terrain::RibbonSideStats st = terrain::sheet_stand_stats(scene.field, d.white_secs);
            terrain::RibbonSideStats rs;
            terrain::ribbon_side_stats(d, scene.field, rs);
            c.check(m.wide_beds > 0 && st.sides > 0 && st.stand20 * 1000 <= T178_BOUND_PM * st.sides,
                    "T178 white sections in a wide carved bed " + num(m.wide_beds) + " (shallower on a steep fall " + num(m.wide_beds_shallow) + "); white sheet sides " +
                        num(st.sides) + ": the level over the land past the soft edge by more than 0.2 m " + num(st.stand20) + " (bound " + num(T178_BOUND_PM) +
                        " per mille), 0.4 m " + num(st.stand40) + "; (reported) ribbon sides with the soft edge 2 m out " + num(rs.sides) + ": the +-hw vertex over its ground by more than 0.2 m " +
                        num(rs.over20) + ", 0.4 m " + num(rs.over40) + "; over the land past the soft edge by more than 0.2 m " + num(rs.stand20) + ", 0.4 m " + num(rs.stand40));
        }
        // Engineer's aid (r12): UNMAPPED_SHEET_RANK=N prints the N white
        // places with the steepest fall times the roughest ground across the
        // width (at least 150 m apart), with a side view at eye height.
        if (const godot::String rank = godot::OS::get_singleton()->get_environment("UNMAPPED_SHEET_RANK"); !rank.is_empty()) {
            const auto& ws = d.white_secs;
            struct Cand {
                float score, fall, rough, x, z, heading, cam_x, cam_z, cam_h;
            };
            std::vector<Cand> cands;
            for (std::size_t k = 5; k + 5 < ws.size(); ++k) {
                bool run = ws[k].w >= 0.5f;
                for (std::size_t j = k - 4; j <= k + 5 && run; ++j) {
                    run = !ws[j].brk;
                }
                if (!run) {
                    continue;
                }
                const struct { const terrain::WhiteSec& s; } a{ws[k - 5]}, b{ws[k + 5]};
                const float dist = std::hypot(b.s.x - a.s.x, b.s.z - a.s.z);
                if (dist < 2.0f) {
                    continue;
                }
                const float fall = (terrain::ground_drawn(scene.field, a.s.x, a.s.z) - terrain::ground_drawn(scene.field, b.s.x, b.s.z)) / dist;
                float lo = 1e30f, hi = -1e30f;
                const terrain::WhiteSec& S = ws[k];
                for (int i = 0; i <= 16; ++i) {
                    const float o = -S.hl + (S.hl + S.hr) * static_cast<float>(i) / 16.0f;
                    const float g = terrain::ground_drawn(scene.field, S.x + S.lx * o, S.z + S.lz * o);
                    lo = std::min(lo, g);
                    hi = std::max(hi, g);
                }
                const float rough = hi - lo;
                const float dx = b.s.x - a.s.x, dz = b.s.z - a.s.z;
                float hd = std::atan2(dx, -dz) * 57.29578f;
                // From the lower side, 18 m off (a hillside would hide the stream).
                const float sd = terrain::ground_drawn(scene.field, S.x + S.lx * 18.0f, S.z + S.lz * 18.0f) <=
                                         terrain::ground_drawn(scene.field, S.x - S.lx * 18.0f, S.z - S.lz * 18.0f)
                                     ? 18.0f
                                     : -18.0f;
                const float cx = S.x + S.lx * sd, cz = S.z + S.lz * sd;
                float ch = std::atan2(S.x - cx, -(S.z - cz)) * 57.29578f;
                cands.push_back(Cand{fall * rough, fall, rough, S.x, S.z, hd < 0.0f ? hd + 360.0f : hd, cx, cz, ch < 0.0f ? ch + 360.0f : ch});
            }
            std::sort(cands.begin(), cands.end(), [](const Cand& p, const Cand& q) { return p.score > q.score; });
            std::vector<Cand> pick;
            const int want = static_cast<int>(rank.to_int());
            for (const Cand& cd : cands) {
                bool far = true;
                for (const Cand& p : pick) {
                    far = far && std::hypot(p.x - cd.x, p.z - cd.z) >= 150.0f;
                }
                if (far) {
                    pick.push_back(cd);
                }
                if (static_cast<int>(pick.size()) >= want) {
                    break;
                }
            }
            for (const Cand& p : pick) {
                TerrainChecker::info("SHEETRANK fall " + m3(static_cast<double>(p.fall)) + " rough " + m3(static_cast<double>(p.rough)) + " at " +
                                     m3(static_cast<double>(p.x)) + " " + m3(static_cast<double>(p.z)) + " flow " + m3(static_cast<double>(p.heading)) +
                                     " side --at-m " + m3(static_cast<double>(p.cam_x)) + " " + m3(static_cast<double>(p.cam_z)) + " --heading " +
                                     m3(static_cast<double>(p.cam_h)));
            }
        }
        // T134 (r9, headset feedback 5, item 3; r13, headset feedback 9): a
        // slow stream lies level across its width. In every undraped LOD 0
        // section 1 m or wider (q under 0.2; trickles are reported), sampled every eighth of the way between its
        // vertices, no point that shows (alpha over 0.05 and over the drawn
        // ground by more than 1 cm) lies more than 0.05 m above or below the
        // centre (below: more than the water's depth + 0.05 m, see below).
        // r9 counted vertices above the centre only, so a strip
        // lifted over its bed, its soft edges running down to the ground on
        // both sides (a ridge of water, Paul's shot 9), passed. Draped
        // sections (q 0.2 to 0.5, on their ground by design) are reported.
        // A point under another stream's water (a tributary's edge in the
        // main stream, a strip beside the white sheet) does not show.
        auto covered = [&m](std::uint32_t own, float X, float Y, float Z) {
            const terrain::PointMm q{static_cast<std::int64_t>(std::llround(static_cast<double>(X) * 1000.0)),
                                     static_cast<std::int64_t>(std::llround(static_cast<double>(Z) * 1000.0))};
            for (const std::uint32_t pi : m.pieces_near(q)) {
                const terrain::Piece& p = m.net.pieces[pi];
                // Not the strip itself nor the pieces it runs on from or into.
                if (pi == own || p.kind != terrain::PieceKind::ribbon || terrain::ribbon_successor(m.net, p) == static_cast<std::int32_t>(own) ||
                    terrain::ribbon_successor(m.net, m.net.pieces[own]) == static_cast<std::int32_t>(pi)) {
                    continue;
                }
                const terrain::PieceHit h = terrain::piece_hit(p, q);
                const std::optional<float> sf = m.ribbon_surface_m(pi, h);
                if (sf && h.r <= terrain::width_at(p, h) / 2 + 500 && *sf >= Y - 0.02f) {
                    return true;
                }
            }
            return false;
        };
        // Engineer's aid (r14 round 10b): places to look at: canyons (deepest
        // section of each run), white joints, and mud-to-clear changes.
        if (!options.reference_dir.is_empty()) {
            godot::Ref<godot::FileAccess> pf = godot::FileAccess::open(options.reference_dir.path_join("r14-places.txt"), godot::FileAccess::WRITE);
            if (pf.is_valid()) {
                for (const auto& cs : m.canyon_spots) {
                    pf->store_line("canyon " + m3(static_cast<double>(cs[0])) + " " + m3(static_cast<double>(cs[1])) + " " + m3(static_cast<double>(cs[2])));
                }
                for (const auto& wj : m.white_joints) {
                    pf->store_line("joint " + m3(static_cast<double>(wj.x)) + " " + m3(static_cast<double>(wj.z)) + " " + m3(static_cast<double>(wj.q)) + " " + m3(static_cast<double>(wj.half)));
                }
                for (std::size_t pi = 0; pi + 1 < m.rl_first.size() && m.rl_mud.size() == m.rl_level.size(); ++pi) {
                    const terrain::Piece& p = m.net.pieces[pi];
                    if (p.kind != terrain::PieceKind::ribbon || std::max(p.w_in, p.w_out) < 1500) {
                        continue;
                    }
                    for (std::uint32_t i = m.rl_first[pi] + 1; i < m.rl_first[pi + 1]; ++i) {
                        if ((m.rl_mud[i - 1] >= 0.5f) != (m.rl_mud[i] >= 0.5f)) {
                            const float u = m.rl_u[i];
                            const auto j = static_cast<std::size_t>(std::clamp(static_cast<int>(u), 0, 3));
                            const float f = std::clamp(u - static_cast<float>(j), 0.0f, 1.0f);
                            const double X = (static_cast<double>(p.p[j].x) + static_cast<double>(f) * static_cast<double>(p.p[j + 1].x - p.p[j].x)) / 1000.0;
                            const double Z = (static_cast<double>(p.p[j].z) + static_cast<double>(f) * static_cast<double>(p.p[j + 1].z - p.p[j].z)) / 1000.0;
                            pf->store_line("mud " + m3(X) + " " + m3(Z) + " " + m3(static_cast<double>(m.rl_mud[i - 1])) + " " + m3(static_cast<double>(m.rl_mud[i])) +
                                           " piece " + num(static_cast<std::int64_t>(pi)) + " w " + num(p.w_in));
                        }
                    }
                }
            }
        }
        // Every section off level, for the engineer (x z worst kind).
        godot::Ref<godot::FileAccess> t134_out;
        if (!options.reference_dir.is_empty()) {
            t134_out = godot::FileAccess::open(options.reference_dir.path_join("t134-off-level.txt"), godot::FileAccess::WRITE);
        }
        std::int64_t clear_secs = 0;
        std::int64_t off_level = 0;
        std::int64_t draped_secs = 0;
        std::int64_t draped_off = 0;
        std::int64_t narrow_secs = 0;
        std::int64_t narrow_off = 0;
        float worst_off = 0.0f;
        godot::String off_at;
        for (std::size_t k = 0; k < d.section_first.size(); ++k) {
            if (d.section_count[k] < 3 || d.section_white[k] >= terrain::DRAPE_FULL_Q) {
                continue;
            }
            const bool draped = d.section_drape[k] > 0.0f;
            const std::uint32_t f = d.section_first[k];
            const std::uint32_t n = d.section_count[k];
            const bool narrow = n != 5;  // a trickle: no bed, accepted as it is
            const float yc = n == 5 ? d.positions[3 * (f + 2) + 1] : 0.5f * (d.positions[3 * (f + 1) + 1] + d.positions[3 * (f + 2) + 1]);
            // A soft edge thins to the ground where no bank rises: on flat
            // ground it runs down by about the water's depth, which is not
            // a hump; below the centre counts past that depth + 0.05 m.
            const std::uint32_t va = f + 1;
            const std::uint32_t vb = f + 2;
            const float hw = std::hypot(d.positions[3 * vb] - d.positions[3 * va], d.positions[3 * vb + 2] - d.positions[3 * va + 2]) * (n == 5 ? 1.0f : 0.5f);
            const float below = terrain::ribbon_depth_m(static_cast<std::int64_t>(std::lround(2000.0f * hw)));
            float hi = 0.0f;
            godot::String diag;
            for (std::uint32_t v = f; v + 1 < f + n; ++v) {
                // A narrow strip's fifth slot is unused (count 4); n = 5 runs
                // edge, hw, centre, hw, edge.
                for (int t = 0; t <= 8; ++t) {
                    const float ft = static_cast<float>(t) / 8.0f;
                    const float al = d.alpha[v] + ft * (d.alpha[v + 1] - d.alpha[v]);
                    const float X = d.positions[3 * v] + ft * (d.positions[3 * (v + 1)] - d.positions[3 * v]);
                    const float Y = d.positions[3 * v + 1] + ft * (d.positions[3 * (v + 1) + 1] - d.positions[3 * v + 1]);
                    const float Z = d.positions[3 * v + 2] + ft * (d.positions[3 * (v + 1) + 2] - d.positions[3 * v + 2]);
                    if (al <= 0.05f || Y <= terrain::ground_drawn(scene.field, X, Z) + 0.01f) {
                        continue;
                    }
                    const float off = std::max(Y - yc, yc - Y - below);
                    if (off <= hi || off <= 0.05f || covered(d.section_piece[k], X, Y, Z)) {
                        continue;
                    }
                    hi = off;
                    // Diagnostics for the dump: where the worst point lies.
                    diag = " w " + godot::String::num(static_cast<double>(v - f) + static_cast<double>(ft), 3) + (Y > yc ? " up" : " down") + " a " + m3(static_cast<double>(al)) +
                           " y " + m3(static_cast<double>(Y - yc)) + " g " + m3(static_cast<double>(terrain::ground_drawn(scene.field, X, Z) - yc)) +
                           " ea " + m3(static_cast<double>(d.alpha[v + 1])) + " eg " +
                           m3(static_cast<double>(terrain::ground_drawn(scene.field, d.positions[3 * (v + 1)], d.positions[3 * (v + 1) + 2]) - yc)) +
                           " ey " + m3(static_cast<double>(d.positions[3 * (v + 1) + 1] - yc));
                }
            }
            if (hi > 0.05f && t134_out.is_valid()) {
                const std::uint32_t own = d.section_piece[k];
                const float cX = d.positions[3 * (f + n / 2)];
                const float cZ = d.positions[3 * (f + n / 2) + 2];
                const terrain::PointMm cq{static_cast<std::int64_t>(std::llround(static_cast<double>(cX) * 1000.0)),
                                          static_cast<std::int64_t>(std::llround(static_cast<double>(cZ) * 1000.0))};
                const terrain::PieceHit ch = terrain::piece_hit(m.net.pieces[own], cq);
                const std::int32_t cf = m.canyon_floor_mm(own, ch);
                const terrain::WaterModel::SunkBed csb = m.sunk_bed(own, ch);
                const bool hl = own < m.piece_into_higher.size() && m.piece_into_higher[own] != 0;
                t134_out->store_line(m3(static_cast<double>(cX)) + " " + m3(static_cast<double>(cZ)) + " " +
                                     m3(static_cast<double>(hi)) + (draped ? " draped" : narrow ? " narrow" : " clear") + diag + " gc " +
                                     m3(static_cast<double>(terrain::ground_drawn(scene.field, cX, cZ) - yc)) + " piece " + num(own) + " canyon " +
                                     (cf == terrain::NO_LEVEL ? godot::String("-") : m3(static_cast<double>(m.relief.map(static_cast<float>(cf) / 1000.0f) - yc))) +
                                     " sink " + m3(static_cast<double>(csb.sigma)) + (hl ? " higher" : ""));
            }
            if (draped) {
                ++draped_secs;
                draped_off += hi > 0.05f ? 1 : 0;
                continue;
            }
            if (narrow) {
                ++narrow_secs;
                narrow_off += hi > 0.05f ? 1 : 0;
                continue;
            }
            ++clear_secs;
            if (hi > 0.05f) {
                ++off_level;
            }
            if (hi > worst_off) {
                worst_off = hi;
                off_at = " at X " + m3(static_cast<double>(d.positions[3 * (f + n / 2)])) + " Z " + m3(static_cast<double>(d.positions[3 * (f + n / 2) + 2]));
            }
        }
        // The aim is 0. As built (r13) a residue stays (the spec's r13,
        // Open): bound at most 1 in 20 such sections (seed 42 at 1024: 1.5 %;
        // the check world: 4.5 %).
        c.check(clear_secs > 0 && off_level * 20 <= clear_secs, "T134 " + num(clear_secs) + " undraped slow ribbon sections 1 m or wider: a visible point more than 0.05 m above or below (past the depth) the centre in " +
                                                      num(off_level) + " (worst " + m3(static_cast<double>(worst_off)) + " m" + off_at + "); draped (reported) " +
                                                      num(draped_off) + " of " + num(draped_secs) + ", narrow (reported) " + num(narrow_off) + " of " + num(narrow_secs) + "; at most 1 in 20");
    }

    // T240 (V3D-14 r10, 6.15): an in-stream stone leaves a soft wake in the
    // ribbon's COLOR.b, never q = 1 on the vertices behind it (which drew
    // hard-edged white rectangles on a riffle). On the LOD 0 mesh of the
    // ribbon pieces with white water (q >= 0.3 somewhere): the wake channel
    // has one value per vertex in [0, 1] and some wakes; every section's
    // vertices share one white share unless a white joint's foam reaches it.
    {
        std::vector<std::uint32_t> ids;
        for (std::uint32_t pi = 0; pi < m.net.pieces.size() && ids.size() < 600; ++pi) {
            if (m.net.pieces[pi].is_channel() || pi + 1 >= m.rl_first.size()) {
                continue;
            }
            float qmax = 0.0f;
            for (std::uint32_t k = m.rl_first[pi]; k < m.rl_first[pi + 1] && k < m.rl_white.size(); ++k) {
                qmax = std::max(qmax, m.rl_white[k]);
            }
            if (qmax >= 0.3f) {
                ids.push_back(pi);
            }
        }
        terrain::WaterMeshData d;
        terrain::ribbon_mesh(m, scene.field, ids, 0, d);
        std::int64_t out_range = 0, wakes = 0, uneven = 0;
        for (const float r : d.rim) {
            out_range += r < 0.0f || r > 1.0f ? 1 : 0;
            wakes += r >= 0.5f ? 1 : 0;
        }
        for (std::size_t sct = 0; sct < d.section_first.size(); ++sct) {
            const std::uint32_t f0 = d.section_first[sct];
            bool joint = false;
            float lo = 2.0f, hi = -1.0f;
            for (std::uint32_t v = f0; v < f0 + d.section_count[sct] && v < d.white.size(); ++v) {
                lo = std::min(lo, d.white[v]);
                hi = std::max(hi, d.white[v]);
                joint = joint || m.joint_foam(d.positions[3 * v], d.positions[3 * v + 2]) > 0.0f;
            }
            uneven += !joint && hi - lo > 1e-4f ? 1 : 0;
        }
        c.check(!ids.empty() && d.rim.size() == d.vertex_count() && out_range == 0 && wakes > 0 && uneven == 0,
                "T240 stone wakes on " + num(static_cast<std::int64_t>(ids.size())) + " white ribbon pieces: " + num(static_cast<std::int64_t>(d.vertex_count())) +
                    " vertices, " + num(static_cast<std::int64_t>(d.rim.size())) + " wake values, " + num(out_range) + " out of [0, 1], " + num(wakes) +
                    " at 0.5 or more; sections whose white share varies across without a joint: " + num(uneven) + " of " +
                    num(static_cast<std::int64_t>(d.section_first.size())));
    }
    // T241 (V3D-14 r10, 6.12): one reed belt at a lake's shore, densest at
    // the waterline and thinning up the bank, with no bare strip behind the
    // line (before: the coarse rings' edge reeds started only at the first
    // land cell past the lake's coarse cell, a dense second belt behind a
    // bare strip). Over the cover cells of up to 40 shore cells of lakes:
    // reeds per dry 2 m tile by the distance past the drawn waterline
    // (BogPoint::still) in 2 m bands to 10 m; each band at most 1.15 times
    // the one before it, the first above the last.
    if (preview.cover_inputs().bog && preview.cover_inputs().layout != nullptr && !preview.cover_inputs().water.empty()) {
        const terrain::CoverInputs& ci = preview.cover_inputs();
        const int n = ci.layout->n;
        std::vector<std::array<int, 2>> shore;
        for (int y = 1; y + 1 < n; ++y) {
            for (int x = 1; x + 1 < n; ++x) {
                if (ci.water[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)] != 2) {
                    continue;
                }
                bool land = false;
                for (const auto& o : {std::array<int, 2>{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                    land = land || ci.water[static_cast<std::size_t>(y + o[1]) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x + o[0])] == 0;
                }
                if (land) {
                    shore.push_back({x, y});
                }
            }
        }
        std::vector<std::array<int, 2>> cells;
        const std::size_t every = std::max<std::size_t>(1, shore.size() / 40);
        for (std::size_t k = 0; k < shore.size(); k += every) {
            const float X = ci.layout->origin + 16.0f * static_cast<float>(shore[k][0]);
            const float Z = ci.layout->origin + 16.0f * static_cast<float>(shore[k][1]);
            const std::array<int, 2> cc{static_cast<int>(std::floor((X + 8.0f * static_cast<float>(n)) / 32.0f)),
                                        static_cast<int>(std::floor((Z + 8.0f * static_cast<float>(n)) / 32.0f))};
            if (std::find(cells.begin(), cells.end(), cc) == cells.end()) {
                cells.push_back(cc);
            }
        }
        constexpr int BANDS = 5;
        std::array<std::int64_t, BANDS> tiles{}, reeds{};
        for (const auto& cc : cells) {
            const std::vector<terrain::BogPoint> pts = terrain::bog_points(ci, cc[0], cc[1]);
            if (pts.empty()) {
                continue;
            }
            const auto list = terrain::cover_candidates_v9(ci, cc[0], cc[1], preview.cover9());
            std::vector<int> per(pts.size(), 0);
            const float lo = -8.0f * static_cast<float>(n);
            for (const terrain::CoverInstance& r : list[10]) {
                const int u = static_cast<int>(std::floor((r.x - lo) / 2.0f)) - terrain::COVER_CELL_TILES * cc[0];
                const int v = static_cast<int>(std::floor((r.z - lo) / 2.0f)) - terrain::COVER_CELL_TILES * cc[1];
                if (u >= 0 && v >= 0 && u < terrain::COVER_CELL_TILES && v < terrain::COVER_CELL_TILES) {
                    ++per[static_cast<std::size_t>(v * terrain::COVER_CELL_TILES + u)];
                }
            }
            for (std::size_t t = 0; t < pts.size(); ++t) {
                const terrain::BogPoint& p = pts[t];
                if (!p.land || p.painted || !p.still || *p.still <= 0.0f || (p.depth && *p.depth > 0.0f) || p.ribbon || p.channel) {
                    continue;
                }
                const int b = static_cast<int>(*p.still / 2.0f);
                if (b < BANDS) {
                    ++tiles[static_cast<std::size_t>(b)];
                    reeds[static_cast<std::size_t>(b)] += per[t];
                }
            }
        }
        // The distances come in the level grid's steps, so some bands hold
        // no tile: each non-empty band is compared with the one before it.
        bool rising = false;
        godot::String txt;
        int first = -1, prev = -1;
        for (int b = 0; b < BANDS; ++b) {
            const auto bi = static_cast<std::size_t>(b);
            txt += (b > 0 ? ", " : "") + num(2 * b) + " to " + num(2 * b + 2) + " m " + num(reeds[bi]) + " in " + num(tiles[bi]);
            if (tiles[bi] == 0) {
                continue;
            }
            if (prev >= 0) {
                const auto pi = static_cast<std::size_t>(prev);
                rising = rising || reeds[bi] * tiles[pi] * 100 > 115 * reeds[pi] * tiles[bi] + 10 * tiles[pi] * tiles[bi];
            }
            first = first < 0 ? b : first;
            prev = b;
        }
        const bool first_most = first >= 0 && prev > first &&
                                reeds[static_cast<std::size_t>(first)] * tiles[static_cast<std::size_t>(prev)] > reeds[static_cast<std::size_t>(prev)] * tiles[static_cast<std::size_t>(first)];
        c.check(!cells.empty() && first_most && !rising,
                "T241 reeds at " + num(static_cast<std::int64_t>(cells.size())) + " lake shore cover cells, by distance past the waterline (reeds in dry tiles): " + txt);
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
            // r15 (headset feedback 11, item 2): no exception for the white
            // water's fill any more (r11 raised stones with it; they floated).
            floating += above > 0.005f ? 1 : 0;
            if (above > worst) {
                worst = above;
                worst_at = " at X " + m3(static_cast<double>(s.x)) + " Z " + m3(static_cast<double>(s.z));
            }
        }
        c.check(!st.empty() && floating == 0, "T131 " + num(static_cast<std::int64_t>(st.size())) + " stones: lowest point above the drawn ground under it: " +
                                                  num(floating) + " (worst " + m3(static_cast<double>(worst)) + " m" + worst_at + ")");
        // V3D-12 r18: the cap is per area (stone_cap_for the map).
        const std::size_t cap = terrain::stone_cap_for(scene.layout ? scene.layout->n : 0);
        c.check(st.size() <= cap && wc.stone_cap == cap && st.size() == wc.stones && (wc.stones_wanted <= cap) == (preview.water_stone_scale() >= 1.0f),
                "T132 stones " + num(static_cast<std::int64_t>(st.size())) + " of " + num(static_cast<std::int64_t>(wc.stones_wanted)) + " wanted, cap " +
                    num(static_cast<std::int64_t>(cap)) + " (bank " + num(static_cast<std::int64_t>(wc.stone_kinds[0])) + ", stream " +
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
        godot::Ref<godot::FileAccess> t123_out;
        if (!options.reference_dir.is_empty()) {
            t123_out = godot::FileAccess::open(options.reference_dir.path_join("t123-entries.txt"), godot::FileAccess::WRITE);
        }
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
            const bool off_y = std::fabs(ribbon_y - channel_y) > 0.05f + terrain::ribbon_depth_m(p.w_in);
            bad_y += off_y ? 1 : 0;
            if (off_y && t123_out.is_valid()) {
                // Engineer's aid: what stands at an entry node off the channel's level.
                const terrain::NearPiece nr = m.nearest(p.p[0], false, true);
                godot::String up = " no ribbon";
                if (nr.piece >= 0) {
                    const auto np = static_cast<std::uint32_t>(nr.piece);
                    const terrain::WaterModel::SunkBed sb = m.sunk_bed(np, nr.hit);
                    up = " ribbon " + num(nr.piece) + " r " + m3(static_cast<double>(nr.hit.r) / 1000.0) + " surf " +
                         m3(static_cast<double>(m.ribbon_surface_m(np, nr.hit).value_or(-1.0f))) + " canyon " + num(m.canyon_floor_mm(np, nr.hit)) +
                         " sink " + m3(static_cast<double>(sb.sigma)) + " bed " + num(sb.bed_mm);
                }
                t123_out->store_line("entry " + num(static_cast<std::int64_t>(i)) + " at " + m3(static_cast<double>(X)) + " " + m3(static_cast<double>(Z)) + " g " +
                                     m3(static_cast<double>(terrain::ground_drawn(scene.field, X, Z))) + " ch " + m3(static_cast<double>(channel_y)) + " depth " +
                                     m3(static_cast<double>(terrain::ribbon_depth_m(p.w_in))) + " w " + num(p.w_in) + " from " + num(p.from) + up);
            }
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

    // T135 (r10, headset feedback 6): no water mesh boundary edge is visible.
    run_water_edge_check(preview, options, c);
}

void run_water_edge_check(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const terrain::WaterModel& m = preview.water_model();
    godot::Node3D* inland = preview.inland_water_node();
    if (inland == nullptr) {
        c.check(false, "T135 no water node");
        return;
    }
    // The LOD 0 meshes as drawn: Inland0_ tiles, the LOD 0 part of each
    // Ribbons_ tile (UV2.x 0) and the white sheet.
    std::vector<terrain::EdgeMesh> meshes;
    const double s_m = static_cast<double>(m.grid.s_mm) / 1000.0;
    const double o_m = static_cast<double>(m.grid.origin_mm) / 1000.0;
    for (int64_t i = 0; i < inland->get_child_count(); ++i) {
        auto* mi = godot::Object::cast_to<godot::MeshInstance3D>(inland->get_child(static_cast<int32_t>(i)));
        if (mi == nullptr || !mi->get_mesh().is_valid() || mi->get_mesh()->get_surface_count() < 1) {
            continue;
        }
        const godot::String name = mi->get_name();
        const bool in0 = name.begins_with("Inland0_");
        const bool rib = name.begins_with("Ribbons_");
        const bool sh = name.begins_with("Sheet_");
        if (!in0 && !rib && !sh) {
            continue;
        }
        const godot::Array arr = mi->get_mesh()->surface_get_arrays(0);
        const godot::PackedVector3Array vp = arr[godot::Mesh::ARRAY_VERTEX];
        const godot::PackedColorArray cp = arr[godot::Mesh::ARRAY_COLOR];
        const godot::PackedInt32Array ip = arr[godot::Mesh::ARRAY_INDEX];
        godot::PackedVector2Array uv2;
        if (rib) {
            uv2 = arr[godot::Mesh::ARRAY_TEX_UV2];
        }
        terrain::EdgeMesh em;
        em.kind = sh ? terrain::EdgeMeshKind::sheet : (rib ? terrain::EdgeMeshKind::ribbon : terrain::EdgeMeshKind::inland);
        em.positions.reserve(static_cast<std::size_t>(vp.size()) * 3);
        for (int64_t k = 0; k < vp.size(); ++k) {
            em.positions.insert(em.positions.end(), {vp[k].x, vp[k].y, vp[k].z});
            em.alpha.push_back(cp[k].a);
        }
        for (int64_t t = 0; t + 2 < ip.size(); t += 3) {
            const auto a = static_cast<std::uint32_t>(ip[t]), b = static_cast<std::uint32_t>(ip[t + 1]), e = static_cast<std::uint32_t>(ip[t + 2]);
            if (rib && (uv2[a].x > 0.5f || uv2[b].x > 0.5f || uv2[e].x > 0.5f)) {  // r14: LOD 1 (the fraction is the mud weight)
                continue;
            }
            em.indices.insert(em.indices.end(), {a, b, e});
        }
        if (in0) {
            // Split a tile's inland mesh into pools and lakes (kind lake) and channels.
            terrain::EdgeMesh still;
            still.kind = terrain::EdgeMeshKind::pool;
            still.positions = em.positions;
            still.alpha = em.alpha;
            terrain::EdgeMesh run;
            run.kind = terrain::EdgeMeshKind::inland;
            run.positions = em.positions;
            run.alpha = em.alpha;
            for (std::size_t t = 0; t + 2 < em.indices.size(); t += 3) {
                bool lake = false;
                for (int k = 0; k < 3; ++k) {
                    const std::uint32_t v = em.indices[t + static_cast<std::size_t>(k)];
                    const int xf = static_cast<int>(std::lround((static_cast<double>(em.positions[3 * v]) - o_m) / s_m));
                    const int zf = static_cast<int>(std::lround((static_cast<double>(em.positions[3 * v + 2]) - o_m) / s_m));
                    lake = lake || m.pool_at_vertex(xf, zf) || m.lake_of_vertex(xf, zf) >= 0;
                }
                auto& dst = lake ? still.indices : run.indices;
                dst.insert(dst.end(), {em.indices[t], em.indices[t + 1], em.indices[t + 2]});
            }
            meshes.push_back(std::move(still));
            meshes.push_back(std::move(run));
        } else {
            meshes.push_back(std::move(em));
        }
    }
    // Engineer's aid: UNMAPPED_WATER_PLACES=1 writes water-places.txt, one
    // line per white ribbon section (q 0.5 or more) within two grid steps
    // of a pool ("junction") and per sunk section ("sunk",
    // sink 0.9 or more, 1.5 m wide or more): kind x z heading-downstream.
    if (godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_PLACES") == "1") {
        godot::Ref<godot::FileAccess> f = godot::FileAccess::open(options.reference_dir.path_join("water-places.txt"), godot::FileAccess::WRITE);
        for (std::size_t pi = 0; f.is_valid() && pi + 1 < m.rl_first.size() && pi < m.net.pieces.size(); ++pi) {
            const terrain::Piece& p = m.net.pieces[pi];
            const std::size_t a = m.rl_first[pi];
            const std::size_t b = m.rl_first[pi + 1];
            if (p.kind != terrain::PieceKind::ribbon || p.p.size() < 2 || m.rl_white.size() != m.rl_level.size() || m.rl_sink.size() != m.rl_level.size()) {
                continue;
            }
            auto at = [&](std::size_t i, double& x, double& z, double& hd) {
                const float u = m.rl_u[i];
                auto j = static_cast<std::size_t>(std::clamp(static_cast<int>(u), 0, static_cast<int>(p.p.size()) - 2));
                const double fr = std::clamp(static_cast<double>(u) - static_cast<double>(j), 0.0, 1.0);
                const terrain::PointMm& pa = p.p[j];
                const terrain::PointMm& pb = p.p[j + 1];
                x = (static_cast<double>(pa.x) + fr * static_cast<double>(pb.x - pa.x)) / 1000.0;
                z = (static_cast<double>(pa.z) + fr * static_cast<double>(pb.z - pa.z)) / 1000.0;
                hd = std::atan2(static_cast<double>(pb.x - pa.x), -static_cast<double>(pb.z - pa.z)) * 180.0 / 3.14159265358979;
                if (hd < 0.0) {
                    hd += 360.0;
                }
            };
            for (std::size_t i = a + 1; i < b; ++i) {
                double x = 0.0, z = 0.0, hd = 0.0;
                if (m.rl_white[i] >= 0.5f && (i - a) % 4 == 0) {
                    at(i, x, z, hd);
                    const double fx = (x * 1000.0 - static_cast<double>(m.grid.origin_mm)) / static_cast<double>(m.grid.s_mm);
                    const double fz = (z * 1000.0 - static_cast<double>(m.grid.origin_mm)) / static_cast<double>(m.grid.s_mm);
                    bool near_pool = false;
                    for (int dz = -2; dz <= 2 && !near_pool; ++dz) {
                        for (int dx = -2; dx <= 2 && !near_pool; ++dx) {
                            near_pool = m.pool_at_vertex(static_cast<int>(std::lround(fx)) + dx, static_cast<int>(std::lround(fz)) + dz);
                        }
                    }
                    if (!near_pool) {
                        continue;
                    }
                    f->store_line("junction " + m3(x) + " " + m3(z) + " " + m3(hd));
                }
                if (m.rl_sink[i] >= 0.9f && std::max(p.w_in, p.w_out) >= 1500 && (i - a) % 8 == 0) {
                    at(i, x, z, hd);
                    f->store_line("sunk " + m3(x) + " " + m3(z) + " " + m3(hd) + " ground " + num(static_cast<std::int64_t>(p.ground)) + " w " +
                                  num(std::max(p.w_in, p.w_out)));
                }
            }
        }
    }
    // Engineer's aid: UNMAPPED_WATER_DUMP="x z r[;x z r...]" writes the LOD 0
    // triangles and the drawn ground round each point to water-dump-<i>.txt.
    const godot::String dump = godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_DUMP");
    if (!dump.is_empty() && !options.reference_dir.is_empty()) {
        const godot::PackedStringArray spots = dump.split(";");
        for (int64_t si = 0; si < spots.size(); ++si) {
            const godot::PackedStringArray w = spots[si].strip_edges().split(" ");
            if (w.size() < 3) {
                continue;
            }
            const float px = static_cast<float>(w[0].to_float()), pz = static_cast<float>(w[1].to_float()), pr = static_cast<float>(w[2].to_float());
            godot::Ref<godot::FileAccess> f = godot::FileAccess::open(options.reference_dir.path_join("water-dump-" + num(si) + ".txt"), godot::FileAccess::WRITE);
            if (!f.is_valid()) {
                continue;
            }
            for (const terrain::EdgeMesh& em : meshes) {
                for (std::size_t t = 0; t + 2 < em.indices.size(); t += 3) {
                    const std::uint32_t a = em.indices[t];
                    if (std::hypot(em.positions[3 * a] - px, em.positions[3 * a + 2] - pz) > pr) {
                        continue;
                    }
                    godot::String line = godot::String("T ") + terrain::edge_mesh_kind_word(em.kind);
                    for (int k = 0; k < 3; ++k) {
                        const std::uint32_t v = em.indices[t + static_cast<std::size_t>(k)];
                        line += " " + m3(static_cast<double>(em.positions[3 * v])) + " " + m3(static_cast<double>(em.positions[3 * v + 1])) + " " +
                                m3(static_cast<double>(em.positions[3 * v + 2])) + " " + m3(static_cast<double>(em.alpha[v]));
                    }
                    f->store_line(line);
                }
            }
            // r12: the white sections there (centre, normal, half widths, soft edge, q, weight, s, piece, break).
            for (const terrain::WhiteSec& ws : preview.water_white_secs()) {
                if (std::hypot(ws.x - px, ws.z - pz) <= pr) {
                    f->store_line("W " + m3(static_cast<double>(ws.x)) + " " + m3(static_cast<double>(ws.z)) + " " + m3(static_cast<double>(ws.lx)) + " " +
                                  m3(static_cast<double>(ws.lz)) + " " + m3(static_cast<double>(ws.hl)) + " " + m3(static_cast<double>(ws.hr)) + " " +
                                  m3(static_cast<double>(ws.extra)) + " " + m3(static_cast<double>(ws.q)) + " " + m3(static_cast<double>(ws.w)) + " " +
                                  m3(static_cast<double>(ws.s)) + " " + num(static_cast<std::int64_t>(ws.piece)) + " " + num(ws.brk ? 1 : 0) + " " + m3(static_cast<double>(ws.lv)) + " " +
                                  m3(static_cast<double>(ws.hgl)) + " " + m3(static_cast<double>(ws.hgr)) + " " +
                                  m3(static_cast<double>(terrain::ground_drawn(scene.field, ws.x, ws.z))));
                }
            }
            for (float gz = pz - pr; gz <= pz + pr; gz += 0.5f) {
                for (float gx = px - pr; gx <= px + pr; gx += 0.5f) {
                    f->store_line("G " + m3(static_cast<double>(gx)) + " " + m3(static_cast<double>(gz)) + " " + m3(static_cast<double>(terrain::ground_drawn(scene.field, gx, gz))));
                }
            }
        }
    }
    const terrain::EdgeReport rep = terrain::water_edge_report(meshes, [&scene](float X, float Z) { return terrain::ground_drawn(scene.field, X, Z); });
    std::array<std::int64_t, terrain::EDGE_MESH_KINDS> per{};
    for (const terrain::EdgeViolation& v : rep.bad) {
        ++per[static_cast<std::size_t>(v.kind)];
    }
    godot::String kinds;
    for (int k = 0; k < terrain::EDGE_MESH_KINDS; ++k) {
        kinds += godot::String(k == 0 ? "" : ", ") + terrain::edge_mesh_kind_word(static_cast<terrain::EdgeMeshKind>(k)) + " " + num(per[static_cast<std::size_t>(k)]);
    }
    if (!options.reference_dir.is_empty()) {
        // Every violation, for the engineer's pictures (x z y alpha above kind).
        godot::Ref<godot::FileAccess> f = godot::FileAccess::open(options.reference_dir.path_join("water-edges.txt"), godot::FileAccess::WRITE);
        if (f.is_valid()) {
            for (const terrain::EdgeViolation& v : rep.bad) {
                f->store_line(m3(static_cast<double>(v.x)) + " " + m3(static_cast<double>(v.z)) + " " + m3(static_cast<double>(v.y)) + " " +
                              m3(static_cast<double>(v.alpha)) + " " + m3(static_cast<double>(v.above)) + " " + terrain::edge_mesh_kind_word(v.kind) + " " +
                              m3(static_cast<double>(v.length)) + " " + m3(static_cast<double>(v.end_alpha[0])) + " " + m3(static_cast<double>(v.end_alpha[1])) + " " +
                              m3(static_cast<double>(v.end_above[0])) + " " + m3(static_cast<double>(v.end_above[1])));
            }
        }
    }
    // The aim is 0. As built (r10) a residue stays: the fades of pool
    // outlets and sheet ends over a bank that rises within one 4 m cell,
    // and soft ribbon edges whose two ends lie under a convex bank. Bound:
    // at most 1 in 200 boundary edges (0.41 % on Paul's world).
    const auto nbad = static_cast<std::int64_t>(rep.bad.size());
    c.check(rep.triangles > 0 && nbad * 200 <= rep.boundary, "T135 " + num(rep.triangles) + " LOD 0 water triangles, " + num(rep.boundary) +
                                                                  " boundary edges: visible (above the ground, alpha over 0.02, no other surface within 3 cm) " +
                                                                  num(nbad) + " (" + kinds + "; at most 1 in 200)");
    // T137 (r12, headset feedback 8): no boundary edge of the white sheet
    // stands in the open (its sides, ends and corners go under the ground).
    // Under other water (a pool, lake or the sea over it) is not in the open.
    std::int64_t nsheet = 0;
    std::int64_t sheet_under = 0;
    godot::String sheet_at;
    for (const terrain::EdgeViolation& v : rep.bad) {
        if (v.kind != terrain::EdgeMeshKind::sheet) {
            continue;
        }
        const terrain::WaterModel::Cover wc = m.water_cover(scene.field, v.x, v.z);
        if (wc.level && *wc.level > v.y && wc.vis > 0.0f) {
            ++sheet_under;
            continue;
        }
        if (nsheet++ < 6) {
            sheet_at += " (" + m3(static_cast<double>(v.x)) + " " + m3(static_cast<double>(v.z)) + " " + m3(static_cast<double>(v.above)) + ")";
        }
    }
    c.check(nsheet == 0, "T137 white sheet boundary edges visible in the open: " + num(nsheet) + sheet_at + " (bound 0; under other water " + num(sheet_under) + ")");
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
