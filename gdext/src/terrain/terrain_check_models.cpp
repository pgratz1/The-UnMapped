// The terrain check's V3D-08 part (spec 12.2, as built: T63 to T65, T67,
// T68, T70 to T74; README "Real models and ground cover"): run in a detail
// run whose real models or ground cover are on, over frames: it waits for
// the near tier and the cover cells to settle at the start, compares every
// filled cell's buffers with its own copy, climbs 300 m (T71), presses C
// twice (T73) and ends with PASS or FAIL.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include "terrain/fly_state.hpp"
#include "terrain/pick.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/vegetation.hpp"
#include "worldgen/core/sha256.hpp"

namespace unmapped {

namespace {

godot::String num(std::uint64_t v) { return godot::String::num_int64(static_cast<int64_t>(v)); }

godot::MultiMeshInstance3D* node_named(godot::Node3D* root, const godot::String& name) {
    if (root == nullptr) {
        return nullptr;
    }
    return godot::Object::cast_to<godot::MultiMeshInstance3D>(root->get_node_or_null(godot::NodePath(name)));
}

bool buffer_equal(godot::MultiMeshInstance3D* node, const std::vector<float>& want) {
    if (node == nullptr || node->get_multimesh().is_null()) {
        return false;
    }
    const godot::PackedFloat32Array got = node->get_multimesh()->get_buffer();
    return static_cast<std::size_t>(got.size()) == want.size() &&
           (want.empty() || std::memcmp(got.ptr(), want.data(), want.size() * sizeof(float)) == 0);
}

// T64: Terrain3D's far instances per mesh id.
std::array<std::uint64_t, 8> far_counts(const TerrainPreview& preview) {
    std::array<std::uint64_t, 8> totals{};
    if (preview.terrain_node() == nullptr) {
        return totals;
    }
    godot::Object* data = preview.terrain_node()->call("get_data");
    if (data == nullptr) {
        return totals;
    }
    const godot::TypedArray<godot::Vector2i> locations = data->call("get_region_locations");
    for (int64_t r = 0; r < locations.size(); ++r) {
        godot::Object* region = data->call("get_region", locations[r]);
        if (region == nullptr) {
            continue;
        }
        const godot::Dictionary instances = region->call("get_instances");
        for (int id = 0; id < 8; ++id) {
            if (!instances.has(id)) {
                continue;
            }
            const godot::Dictionary cells = instances[id];
            const godot::Array keys = cells.keys();
            for (int64_t k = 0; k < keys.size(); ++k) {
                const godot::Array triple = cells[keys[k]];
                if (triple.size() >= 1) {
                    totals[static_cast<std::size_t>(id)] += static_cast<std::uint64_t>(godot::Array(triple[0]).size());
                }
            }
        }
    }
    return totals;
}

}  // namespace

// terrain_check_species.cpp (V3D-09).
void run_v9_checks(TerrainPreview& preview, TerrainChecker& c);
void run_meadow_shrub_check(TerrainPreview& preview, TerrainChecker& c);  // V3D-14 r14 T300
// terrain_check_perf.cpp (V3D-10).
void run_perf_checks(TerrainPreview& preview, TerrainChecker& c);
void run_quality_key_check(TerrainPreview& preview, TerrainChecker& c);

namespace {

class ModelRun final : public TerrainCheckRun {
public:
    explicit ModelRun(TerrainChecker checker) : c_(checker) {}

    void before_frame(TerrainPreview&) override {}

    bool after_frame(TerrainPreview& preview) override {
        ++frames_;
        const bool near_ok = preview.near_settled();
        const bool cover_ok = preview.cover_settled();
        switch (step_) {
            case 0:
                if ((near_ok && cover_ok && frames_ > 3) || frames_ > 1500) {
                    c_.check(near_ok && cover_ok, "T68 near and cover cells settled at the start (" + num(static_cast<std::uint64_t>(frames_)) + " frames)");
                    compare(preview);
                    terrain::FlyState s = preview.fly_state();
                    start_ = s;
                    s.y += 300.0f;
                    preview.set_fly_state(s);
                    step_ = 1;
                    frames_ = 0;
                }
                return true;
            case 1:
                if (frames_ > 20) {
                    if (preview.cover_cells() != nullptr) {
                        const terrain::NearCounts k = preview.cover_cells()->counts();
                        c_.check(k.queued == 0 && k.computing == 0, "T71 300 m up: no cover cell queued or computing (" +
                                                                         num(k.queued) + ", " + num(k.computing) + ")");
                    }
                    preview.set_fly_state(start_);
                    // T73: key C twice.
                    const bool had = preview.cover_root() != nullptr;
                    if (had) {
                        const bool v0 = preview.cover_root()->is_visible();
                        preview.toggle_cover();
                        const bool v1 = preview.cover_root()->is_visible();
                        preview.toggle_cover();
                        c_.check(v0 && !v1 && preview.cover_root()->is_visible() && preview.cover_cells() != nullptr,
                                 "T73 key C hides and shows GroundCover; the cells are kept");
                    }
                    step_ = 2;
                    frames_ = 0;
                }
                return true;
            case 2:
                if (frames_ < 1) {
                    return true;
                }
                if (preview.v9_on() && !preview.look_v3d09_option()) {
                    run_quality_key_check(preview, c_);  // V3D-10 T101: key P
                }
                [[fallthrough]];
            default:
                godot::UtilityFunctions::print(c_.all ? "UNMAPPED-TERRAIN-CHECK: PASS" : "UNMAPPED-TERRAIN-CHECK: FAIL");
                return false;
        }
    }

    [[nodiscard]] int exit_code() const override { return c_.all ? 0 : 1; }

private:
    void compare(TerrainPreview& preview) {
        if (preview.v9_on()) {
            run_v9_checks(preview, c_);  // V3D-09: T86 to T88, T90, T91, T93, T94
            run_meadow_shrub_check(preview, c_);  // V3D-14 r14: T300
        }
        run_perf_checks(preview, c_);  // V3D-10: T99 and T102 (default), T100 (--look-v3d09 all)
        // T113 (headset feedback 2, K): every model within 10 m of the camera
        // is drawn by a LOD 0 tile node that Godot draws (the distance to its
        // box's centre in its range) and that casts, at the start and 30 m on.
        if (preview.models_real() && preview.v9_on() && preview.veg_shadows_on()) {
            const terrain::FlyState& fs = preview.fly_state();
            const float h = fs.heading_deg * 0.0174532925f;
            const float x2 = fs.x + 30.0f * std::sin(h);
            const float z2 = fs.z - 30.0f * std::cos(h);
            const float y2 = terrain::ground_drawn(preview.scene().field, x2, z2) + (fs.y - terrain::ground_drawn(preview.scene().field, fs.x, fs.z));
            const CasterCount a = preview.count_casters(fs.x, fs.y, fs.z, K_CASTER_RADIUS_M);
            const CasterCount b = preview.count_casters(x2, y2, z2, K_CASTER_RADIUS_M);
            c_.check(a.near_out_of_range == 0 && b.near_out_of_range == 0 && a.near_in_range + b.near_in_range > 0,
                     "T113 models within 10 m cast from LOD 0: at the start " + num(a.near_in_range) + " (missing " + num(a.near_out_of_range) +
                         "), 30 m on " + num(b.near_in_range) + " (missing " + num(b.near_out_of_range) + ")");
        }
        // T65: every filled near cell's sets against the check's own split
        // (V3D-09: T97 with --look-v3d08 all).
        if (preview.models_real() && !preview.v9_on() && preview.near_cells() != nullptr) {
            const terrain::NearCells& near = *preview.near_cells();
            const RealModelSet& models = preview.real_models();
            std::uint64_t cells = 0;
            std::uint64_t bad = 0;
            std::uint64_t nodes = 0;
            std::uint64_t bad_shadow = 0;
            for (const int q : near.active()) {
                if (near.state(q) != terrain::NearState::filled) {
                    continue;
                }
                ++cells;
                const int m = near.grid().m;
                const auto inst = terrain::near_instances(preview.vegetation_inputs(), q % m, q / m, preview.scene().far_threshold);
                std::array<std::vector<terrain::Instance>, terrain::DRAW_SETS> split;
                for (std::size_t k = 0; k < inst.size(); ++k) {
                    for (const terrain::Instance& in : inst[k]) {
                        const int d = terrain::species_draw_at(static_cast<int>(k), in, preview.species_mask());
                        split[static_cast<std::size_t>(d >= 0 ? d : terrain::PLACEHOLDER_SET + (-1 - d))].push_back(in);
                    }
                }
                for (int set = 0; set < terrain::SPECIES_SLOTS; ++set) {
                    const auto& list = split[static_cast<std::size_t>(set)];
                    const godot::String base = godot::String("n") + num(static_cast<std::uint64_t>(q)) + "s" + num(static_cast<std::uint64_t>(set)) + "l";
                    if (list.empty()) {
                        bad += node_named(preview.near_root(), base + godot::String("2")) != nullptr ? 1u : 0u;
                        continue;
                    }
                    const std::vector<float> want = terrain::instance_buffer(list, 0);
                    const terrain::SpeciesInfo& sp = terrain::SPECIES[static_cast<std::size_t>(set)];
                    for (int l = 0; l < static_cast<int>(models.slot_lods[static_cast<std::size_t>(set)].size()); ++l) {
                        const godot::String lname = base + num(static_cast<std::uint64_t>(l));
                        godot::MultiMeshInstance3D* node = nullptr;
                        ++nodes;
                        if (l <= 1) {
                            // LOD 0 in 32 m and LOD 1 in 64 m tiles: every instance once.
                            std::uint64_t got = 0;
                            const int tn_count = terrain::lod_tiles_per_side(l) * terrain::lod_tiles_per_side(l);
                            for (int t = 0; t < tn_count; ++t) {
                                godot::MultiMeshInstance3D* tn =
                                    node_named(preview.near_root(), lname + godot::String("t") + godot::String::num_int64(t));
                                if (tn != nullptr && tn->get_multimesh().is_valid()) {
                                    got += static_cast<std::uint64_t>(tn->get_multimesh()->get_instance_count());
                                    node = tn;
                                }
                            }
                            bad += got == list.size() ? 0u : 1u;
                        } else {
                            node = node_named(preview.near_root(), lname);
                            bad += buffer_equal(node, want) ? 0u : 1u;
                        }
                        if (node != nullptr) {
                            const bool tree = sp.kind == 0 || sp.kind == 1 || sp.kind == 4;
                            const bool cast = preview.veg_shadows_on() && (tree ? l <= 2 : l == 0);
                            const bool is_on = node->get_cast_shadows_setting() == godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON;
                            bad_shadow += cast == is_on ? 0u : 1u;
                            // Second tuning round: the nominal switch widened by the
                            // dither's spread and band and half the node's box.
                            // Headset feedback 2 (K): tile nodes widened at every distance.
                            const std::array<float, 2> sw = terrain::lod_switch(set, l);
                            const std::array<float, 2> nr = l < terrain::LOD_TILES
                                                                ? terrain::lod_tile_node_range(sw[0], sw[1], preview.tile_slack(node->get_custom_aabb()))
                                                                : terrain::lod_node_range(sw[0], sw[1], 0.5f * node->get_custom_aabb().size.length());
                            bad += node->get_visibility_range_begin() == nr[0] && node->get_visibility_range_end() == nr[1] &&
                                           node->get_visibility_range_fade_mode() == godot::GeometryInstance3D::VISIBILITY_RANGE_FADE_DISABLED
                                       ? 0u
                                       : 1u;
                        }
                    }
                }
            }
            c_.check(cells > 0 && bad == 0, "T65 near cells " + num(cells) + ", species nodes " + num(nodes) +
                                                ": buffers and ranges equal the check's own split (" + num(bad) + " differ)");
            c_.check(bad_shadow == 0, "T67 cast_shadow per LOD as 6.4 (" + num(bad_shadow) + " differ)");
        }
        // T63: the models as loaded against the manifest.
        if (preview.models_real() && !preview.v9_on()) {
            const RealModelSet& models = preview.real_models();
            int bad = 0;
            int species = 0;
            std::uint32_t seen = 0;
            for (const terrain::ModelAsset& a : models.manifest.assets) {
                // V3D-09: the first asset of each slot is its V3D-08 set.
                if (a.slot >= 0 && (seen & (1u << static_cast<unsigned>(a.slot))) != 0) {
                    continue;
                }
                seen |= a.slot >= 0 ? 1u << static_cast<unsigned>(a.slot) : 0u;
                const auto& lods = a.slot >= 0 ? models.slot_lods[static_cast<std::size_t>(a.slot)]
                                               : models.cover_lods[static_cast<std::size_t>(a.cover)];
                species += a.slot >= 0 ? 1 : 0;
                // Headset feedback 5 (T): stones drawn with a boulder carry
                // its LOD 2 near and the clustered copy (stone_tris) beyond.
                const bool stone = a.slot < 0 && a.cover == 5 && models.stone_slot >= 0;
                for (std::size_t l = 0; l < lods.size() && l < a.tris.size(); ++l) {
                    int64_t tris = 0;
                    for (int32_t s = 0; s < lods[l]->get_surface_count(); ++s) {
                        tris += lods[l]->surface_get_array_index_len(s) / 3;
                    }
                    const int64_t want = stone ? static_cast<int64_t>(models.stone_tris[l]) : static_cast<int64_t>(a.tris[l]);
                    bad += tris == want ? 0 : 1;
                }
                if (stone) {
                    const terrain::ModelAsset* rock = nullptr;
                    for (const terrain::ModelAsset& r : models.manifest.assets) {
                        if (r.slot == models.stone_slot) {
                            rock = &r;
                            break;
                        }
                    }
                    bad += rock != nullptr && rock->tris.size() >= 3 && models.stone_tris[0] == static_cast<std::uint64_t>(rock->tris[2]) &&
                                   models.stone_tris[1] >= 4 && models.stone_tris[1] <= terrain::STONE_FAR_TRIS
                               ? 0
                               : 1;
                }
                if (a.slot >= 0 && static_cast<int>(lods.size()) != terrain::SPECIES[static_cast<std::size_t>(a.slot)].lods) {
                    ++bad;
                }
            }
            c_.check(bad == 0 && species == models.species, "T63 " + num(static_cast<std::uint64_t>(species)) +
                                                                " species loaded; triangles per LOD equal the manifest");
            // T67: leaf materials; second tuning round: bark and rocks in the
            // model shader, and every LOD's materials carry its switch.
            int leaf_bad = 0;
            int leaves = 0;
            int opaque = 0;
            int switch_bad = 0;
            // V3D-14 r12: leaves and bark carry the sway block when the wind is built.
            const bool sw8 = preview.wind_built();
            const godot::String leaf_code(foliage_shader_code(false, sw8).c_str());
            const godot::String impostor_code(foliage_shader_code(true).c_str());
            const godot::String bark_code(model_shader_code(false, false, sw8).c_str());
            const godot::String bark_code2(model_shader_code(true, false, sw8).c_str());
            const godot::String model_code(model_shader_code().c_str());
            const godot::String model_code2(model_shader_code(true).c_str());
            const godot::String model_code3(model_shader_code(false, true).c_str());  // V3D-13 13x: rocks with snow
            for (std::size_t slot = 0; slot < models.slot_lods.size(); ++slot) {
                const auto& lods = models.slot_lods[slot];
                for (std::size_t l = 0; l < lods.size(); ++l) {
                    const auto& mesh = lods[l];
                    const std::array<float, 2> sw = terrain::lod_tile_switch(static_cast<int>(slot), static_cast<int>(l));
                    for (int32_t s = 0; s < mesh->get_surface_count(); ++s) {
                        const godot::Ref<godot::ShaderMaterial> mat = mesh->surface_get_material(s);
                        if (mat.is_null() || mat->get_shader().is_null()) {
                            ++switch_bad;
                            continue;
                        }
                        const godot::String code = mat->get_shader()->get_code();
                        if (code == model_code || code == model_code2 || code == model_code3 || code == bark_code || code == bark_code2) {
                            ++opaque;
                            leaf_bad += code.contains("cull_back") || code == model_code2 || code == bark_code2 ? 0 : 1;
                        } else {
                            ++leaves;
                            const bool ok = (code == leaf_code || code == impostor_code) && code.contains("ALPHA_SCISSOR_THRESHOLD = 0.5;") &&
                                            code.contains("cull_disabled");
                            leaf_bad += ok ? 0 : 1;
                        }
                        const float in_m = mat->get_shader_parameter("lod_in");
                        const float out_m = mat->get_shader_parameter("lod_out");
                        switch_bad += in_m == sw[0] && out_m == sw[1] ? 0 : 1;
                    }
                }
            }
            c_.check(leaves > 0 && opaque > 0 && leaf_bad == 0, "T67 " + num(static_cast<std::uint64_t>(leaves)) +
                                                                    " leaf and impostor surfaces: alpha scissor 0.5, cull disabled; " +
                                                                    num(static_cast<std::uint64_t>(opaque)) + " bark and rock surfaces in the model shader");
            c_.check(switch_bad == 0, "T67 every LOD's materials carry its switch distances (" + num(static_cast<std::uint64_t>(switch_bad)) + " differ)");
            // T64: Terrain3D's far ids.
            std::array<std::uint64_t, 8> want{};
            const terrain::Placement& p = preview.scene().placement;
            for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
                for (const terrain::Instance& in : p.kinds[static_cast<std::size_t>(kind)]) {
                    const int d = terrain::species_draw_at(kind, in, preview.species_mask());
                    const int id = terrain::far_id_of_slot(d >= 0 ? d : terrain::species_of(kind, in.ground, in.hash));
                    if (id >= 0) {
                        ++want[static_cast<std::size_t>(id)];
                    }
                }
            }
            const std::array<std::uint64_t, 8> got = far_counts(preview);
            godot::String text;
            for (std::size_t id = 0; id < 8; ++id) {
                text += (id == 0 ? "" : ", ") + num(got[id]);
            }
            c_.check(got == want && p.kept() > 0, "T64 far instances per mesh id equal the check's own species: " + text);
        }
        // T68 and T70: every filled cover cell against the check's own 4.3.
        if (preview.cover_cells() != nullptr) {
            const terrain::NearCells& cover = *preview.cover_cells();
            std::uint64_t cells = 0;
            std::uint64_t bad = 0;
            std::uint64_t instances = 0;
            worldgen::Sha256 hash;
            // T98 (the fern pass): c8 to c11 per kind and their ground rules.
            std::array<std::uint64_t, 4> scan{};
            std::uint64_t scan_bad = 0;
            for (const int q : cover.active()) {
                if (cover.state(q) != terrain::NearState::filled) {
                    continue;
                }
                ++cells;
                const int m = cover.grid().m;
                const auto old = terrain::cover_candidates(preview.cover_inputs(), q % m, q / m);
                // T70 compares runs with and without boulders: the placement
                // before headset feedback 3's boulder exclusion (N).
                terrain::CoverInputs bare = preview.cover_inputs();
                bare.rocks = nullptr;
                const auto t70 = terrain::cover_candidates(bare, q % m, q / m);
                // V3D-09 (T89): kinds c6, c7, atlas cells and corruption.
                std::array<std::vector<terrain::CoverInstance>, terrain::COVER_KIND_COUNT_V9> list;
                if (preview.cover_v9()) {
                    list = terrain::cover_candidates_v9(preview.cover_inputs(), q % m, q / m, preview.cover9());
                } else {
                    for (std::size_t k = 0; k < old.size(); ++k) {
                        list[k] = old[k];
                    }
                }
                for (std::size_t k = 8; k < static_cast<std::size_t>(terrain::COVER_KIND_COUNT_V9); ++k) {
                    for (const terrain::CoverInstance& ci : list[k]) {
                        ++scan[k - 8];
                        const int g = ci.ground;
                        bool ok = ci.cell < static_cast<std::uint8_t>(std::max(1, preview.cover9().cells[k]));
                        if (k == 8) {
                            ok = ok && (g == 1 || g == 2 || g == 3 || g == 7 || g == 8);
                        } else if (k == 9) {
                            ok = ok && (g == 2 || g == 3);
                        } else if (k == 11) {
                            ok = ok && (g == 1 || g == 6 || g == 7 || g == 8);
                        } else {
                            const float lo = -8.0f * static_cast<float>(preview.cover_inputs().layout->n);
                            const float Xc = 2.0f * std::floor((ci.x - lo) / 2.0f) + 1.0f + lo;
                            const float Zc = 2.0f * std::floor((ci.z - lo) / 2.0f) + 1.0f + lo;
                            const terrain::FreshWater w = terrain::fresh_water_near(preview.cover_inputs(), static_cast<double>(Xc), static_cast<double>(Zc));
                            ok = ok && (g == 3 || g == 4 || g == 5 || (w.ring > 0 && g <= 8));
                        }
                        scan_bad += ok ? 0u : 1u;
                    }
                }
                for (int k = 0; k < terrain::COVER_KIND_COUNT_V9; ++k) {
                    const auto& l = list[static_cast<std::size_t>(k)];
                    const godot::String name = godot::String("c") + num(static_cast<std::uint64_t>(q)) + "k" + num(static_cast<std::uint64_t>(k)) + "l0";
                    godot::MultiMeshInstance3D* node = node_named(preview.cover_root(), name);
                    if (l.empty() || preview.real_models().cover_lods[static_cast<std::size_t>(k)].empty()) {
                        bad += node != nullptr ? 1u : 0u;
                        continue;
                    }
                    instances += l.size();
                    const std::vector<float> want = terrain::cover_buffer(l, preview.cover_tints()[static_cast<std::size_t>(k)]);
                    bad += buffer_equal(node, want) && node->get_multimesh()->is_using_custom_data() ? 0u : 1u;
                    if (node != nullptr) {
                        bad += node->get_cast_shadows_setting() == godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF ? 0u : 1u;
                    }
                }
                // T70: V3D-08's placement alone (no tints, no boulders), in
                // cell order, every kind of every filled cell. (Until
                // 2026-12-20 a kind was hashed only when the run's own list of
                // it was not empty and it had a model, so the hash depended on
                // the run's look: run a's V3D-09 lists (corruption's bare
                // patches, its own densities) and boulders can empty a kind
                // that V3D-08's placement fills, and seed 42 at 512 gave a and
                // b different hashes with the same placement.)
                for (std::size_t k = 0; k < static_cast<std::size_t>(terrain::COVER_KIND_COUNT); ++k) {
                    for (const terrain::CoverInstance& ci : t70[k]) {
                        hash.update(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(&ci.x), 3 * sizeof(float)));
                        const std::uint8_t b[5] = {static_cast<std::uint8_t>(ci.yaw1024 & 0xFF), static_cast<std::uint8_t>(ci.scale_pm & 0xFF),
                                                   ci.tint, ci.fade, ci.ground};
                        hash.update(std::span<const std::uint8_t>(b, 5));
                    }
                }
            }
            c_.check(cells > 0 && instances > 0 && bad == 0, godot::String(preview.cover_v9() ? "T68 T89" : "T68") + " cover cells " + num(cells) + ", instances " + num(instances) +
                                                                 ": buffers, custom data and shadows as the check's own 4.3 (" +
                                                                 num(bad) + " differ)");
            TerrainChecker::info("cover hash " + godot::String(worldgen::to_hex(hash.final()).c_str()));
            if (preview.cover_v9()) {
                std::uint64_t assets = 0;
                for (std::size_t k = 8; k < static_cast<std::size_t>(terrain::COVER_KIND_COUNT_V9); ++k) {
                    assets += preview.real_models().cover_lods[k].empty() ? 0u : 1u;
                }
                c_.check(assets == 4 && scan[0] > 0 && scan_bad == 0,
                         "T98 fern pass: " + num(assets) + " of 4 scan cover assets; bracken " + num(scan[0]) + ", ferns " + num(scan[1]) +
                             ", reeds " + num(scan[2]) + ", silver grass " + num(scan[3]) + " in the filled cells; " + num(scan_bad) +
                             " break their ground or water rule");
            }
        }
    }

    TerrainChecker c_;
    int frames_ = 0;
    int step_ = 0;
    terrain::FlyState start_;
};

}  // namespace

bool models_run(const TerrainPreview& preview) { return preview.models_real() || preview.cover_on(); }

std::unique_ptr<TerrainCheckRun> start_model_check(TerrainPreview& preview, const TerrainCheckOptions&, TerrainChecker& c) {
    run_wind_model_checks(preview, c);  // V3D-14 T188 (r11)
    // T111 (headset feedback 2): trees stand on the drawn ground, sunk on
    // slopes so that no foot hangs in the air; every tier reads the same Y.
    if (preview.models_real() && preview.scene().v9) {
        const terrain::FlyState fs = preview.forest_start();
        const FootStats st = preview.foot_stats(fs.x, fs.z, FOOT_REPORT_RADIUS_M);
        TerrainChecker::info(godot::String::utf8(("T111 trees within 300 m of the forest start: origin - drawn " + st.origin_new.text() +
                                                  "; LOD 0 foot above drawn " + st.foot0_new.text() + " (before " + st.foot0_old.text() +
                                                  "); LOD 1 " + st.foot1_new.text())
                                                     .c_str()));
        c.check(st.foot0_new.n > 100 && st.origin_new.max <= 0.001f && st.foot0_new.above5 <= 0.01 && st.foot1_new.above5 <= 0.01 && st.foot0_new.p95 <= 0.01f,
                "T111 no tree origin above the drawn ground; at most 1 % of LOD 0 and LOD 1 feet over 5 cm above it (slopes over 35 degrees), the 95th percentile within 1 cm");
        const terrain::GroundField& field = preview.scene().field;
        std::size_t bad = 0, seen = 0;
        for (std::size_t k = 0; k < preview.scene().placement.kinds.size(); ++k) {
            for (const terrain::Instance& in : preview.scene().placement.kinds[k]) {
                if ((++seen & 63u) == 0) {
                    bad += in.y == terrain::foot_y(field, static_cast<int>(k), in.scale_pm, in.x, in.z) ? 0u : 1u;
                }
            }
        }
        c.check(seen > 0 && bad == 0, "T111 placeholders and the V3D-08 far tier stand on foot_y (the models of every tier: settle_foot) (" +
                                          godot::String::num_int64(static_cast<int64_t>(bad)) + " of every 64th differ)");
    }
    // T114 (headset feedback 3): models with roots stand on their ground
    // line (the trunk's ring at or under the drawn ground, the line not above
    // it at the origin); no tree and no cover inside a boulder's footprint.
    if (preview.models_real() && preview.scene().v9) {
        const terrain::FlyState fs = preview.forest_start();
        const FootStats st = preview.foot_stats(fs.x, fs.z, FOOT_REPORT_RADIUS_M);
        TerrainChecker::info(godot::String::utf8(("T114 " + std::to_string(st.rooted_models) + " model variants with roots; within 300 m of the forest start: ring above drawn " +
                                                  st.ring_new.text() + "; line - drawn " + st.line_new.text() + "; " + std::to_string(st.rocks_seen) +
                                                  " boulders, trees inside one " + std::to_string(st.trees_in_rock) + ", cover inside one " +
                                                  std::to_string(st.cover_in_rock))
                                                     .c_str()));
        c.check(st.rooted_models > 0 && st.ring_new.above5 <= 0.01 && st.line_new.p95 <= 0.01f,
                "T114 models with roots: at most 1 % of trunk rings over 5 cm above the drawn ground, the ground line's 95th percentile within 1 cm of it");
        c.check(st.trees_in_rock == 0 && st.cover_in_rock == 0, "T114 no tree and no cover inside a boulder's footprint");
    }
    // T74: the status lines of 9.2.
    const godot::String status = preview.status_text();
    if (preview.models_real()) {
        c.check(status.contains("models: real, "), "T74 status names the real models");
    } else {
        c.check(status.contains("models: placeholder (as V3D-07)") || status.contains("models: real assets missing"),
                "T74 status names the placeholders");
    }
    c.check(preview.cover_on() == status.contains("ground cover: within "), "T74 status names the ground cover");
    // Controls (Paul, 2026-11-29). T81: mouse look by default when
    // interactive; a check run is not, so it never captures the mouse.
    {
        const terrain::MouseState start = terrain::mouse_start(true, true);
        c.check(start.captured && !start.pointing && !preview.interactive() && !preview.mouse_state().captured,
                "T81 mouse: captured by default when interactive; not in a check run");
        // T82: Ctrl is fast flight, Shift is not.
        terrain::FlyKeys k;
        k.w = true;
        k.shift = true;
        const bool shift_slow = !terrain::fly_input(k).boost;
        k.ctrl = true;
        const bool ctrl_fast = terrain::fly_input(k).boost;
        c.check(shift_slow && ctrl_fast && std::string(terrain::HUD_KEYS_V3D14).find("Ctrl fast") != std::string::npos &&
                    std::string(terrain::HUD_KEYS_V3D14).find("Shift fast") == std::string::npos,
                "T82 keys: Ctrl boosts, Shift does not; the key line says so");
        // T83: a ray straight down onto the first marker picks it.
        const auto& markers = preview.markers();
        if (!markers.empty()) {
            const terrain::Marker3D& m = markers[0];
            terrain::PickRay ray;
            ray.origin = {double(m.X), double(m.top) + 200.0, double(m.Z)};
            const std::string text = preview.pick_text(ray, TerrainPreview::PICK_MARKERS | TerrainPreview::PICK_GROUND);
            c.check(text == "pick: marker, " + m.rec.text, godot::String("T83 pick of marker '") + m.rec.name.c_str() + "': " + text.c_str());
        }
        // T84: the ground at a known cell (the map's centre cell).
        const terrain::Layout& layout = *preview.scene().layout;
        const int cx = layout.n / 2;
        const int cy = layout.n / 2 + 3;
        const float X = layout.origin + 16.0f * static_cast<float>(cx);
        const float Z = layout.origin + 16.0f * static_cast<float>(cy);
        terrain::PickRay down;
        down.origin = {double(X), 5000.0, double(Z)};
        const std::string g = preview.pick_text(down, TerrainPreview::PICK_GROUND);
        const std::string want = "pick: ground, cell (" + std::to_string(cx) + ", " + std::to_string(cy) + ")";
        c.check(g.rfind(want, 0) == 0 && g.find(", height ") != std::string::npos, godot::String("T84 pick of the ground: ") + g.c_str());
        // T85: a tree of the far tier with no other within 8 m, from straight above.
        const terrain::Placement& p = preview.scene().placement;
        bool found = false;
        // Instances per 8 m bucket; a tree is alone when the 3 x 3 buckets around it hold only it.
        const int nb = layout.n * 2;
        std::vector<std::uint16_t> bucket(static_cast<std::size_t>(nb) * static_cast<std::size_t>(nb), 0);
        auto bucket_of = [&](float x, float z) {
            const int bx = std::clamp(static_cast<int>(std::floor((x + 8.0f * static_cast<float>(layout.n)) / 8.0f)), 0, nb - 1);
            const int bz = std::clamp(static_cast<int>(std::floor((z + 8.0f * static_cast<float>(layout.n)) / 8.0f)), 0, nb - 1);
            return std::pair<int, int>(bx, bz);
        };
        for (const auto& list : p.kinds) {
            for (const terrain::Instance& o : list) {
                const auto [bx, bz] = bucket_of(o.x, o.z);
                auto& v = bucket[static_cast<std::size_t>(bz) * static_cast<std::size_t>(nb) + static_cast<std::size_t>(bx)];
                v = static_cast<std::uint16_t>(std::min(65535, v + 1));
            }
        }
        for (int kind = 0; kind <= 1 && !found; ++kind) {
            const auto& list = p.kinds[static_cast<std::size_t>(kind)];
            for (std::size_t i = 0; i < list.size() && !found; ++i) {
                const terrain::Instance& in = list[i];
                const auto [bx, bz] = bucket_of(in.x, in.z);
                int around = 0;
                for (int z = std::max(bz - 1, 0); z <= std::min(bz + 1, nb - 1); ++z) {
                    for (int x = std::max(bx - 1, 0); x <= std::min(bx + 1, nb - 1); ++x) {
                        around += bucket[static_cast<std::size_t>(z) * static_cast<std::size_t>(nb) + static_cast<std::size_t>(x)];
                    }
                }
                const bool alone = around == 1;
                if (!alone) {
                    continue;
                }
                found = true;
                terrain::PickRay above;
                above.origin = {double(in.x), double(in.y) + 200.0, double(in.z)};
                const std::string t = preview.pick_text(above, TerrainPreview::PICK_MODELS | TerrainPreview::PICK_GROUND);
                std::string expect = std::string("pick: ") + terrain::VEGETATION_KINDS_INFO[static_cast<std::size_t>(kind)].name;
                terrain::Candidate cand;
                cand.instance = in;
                cand.kind = static_cast<std::uint8_t>(kind);
                const terrain::SpeciesPick pk = preview.v9_on() ? preview.v9_pick(cand) : terrain::SpeciesPick{};
                const VariantModel* vm = preview.v9_on() ? preview.real_models().variant(pk.slot, pk.variant) : nullptr;
                const int d = preview.v9_on() ? -1 : preview.models_real() ? terrain::species_draw_at(kind, in, preview.species_mask()) : -1;
                if (vm != nullptr) {
                    // V3D-09 9: species (variant), asset, then the licence form.
                    const terrain::ModelAsset& a = preview.real_models().manifest.assets[vm->asset];
                    expect += ", " + std::string(terrain::SPECIES[static_cast<std::size_t>(pk.slot)].name) + " (" + a.variant + "), asset " + a.name + "; ";
                } else if (d >= 0) {
                    expect += ", " + std::string(terrain::SPECIES[static_cast<std::size_t>(d)].name) + " (slot " + std::to_string(d) + ")";
                    if (const terrain::ModelAsset* a = preview.real_models().manifest.slot_asset(d); a != nullptr) {
                        expect += ", asset " + a->name;
                    }
                }
                c.check(t.rfind(expect, 0) == 0 && (!preview.v9_on() || t.find("; corruption ") != std::string::npos),
                        godot::String(preview.v9_on() ? "T85 T94 pick of a tree: " : "T85 pick of a tree: ") + t.c_str());
            }
        }
        c.check(found, "T85 a lone tree to pick was found");
    }
    // T72: the cover shader compiled with its uniforms.
    if (preview.cover_root() != nullptr) {
        c.check(preview.cover_root()->get_name() == godot::StringName("GroundCover"), "T72 GroundCover node present");
    }
    return std::make_unique<ModelRun>(c);
}

}  // namespace unmapped
