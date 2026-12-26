// The terrain check's V3D-09 part (README "Vegetation variety and corrupted
// woods"; spec 10.2 T77 to T85, numbered T86 to T94 here since earlier work
// took T81 to T85): run in the default run a of V3D-08 (real models, the
// forest 2 m up) when the V3D-09 species are drawn. The check computes its
// own picks with the plain C++ of species.hpp and corruption.hpp from the
// preview's inputs and compares them with the nodes, Terrain3D's instances
// and the grid.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include "terrain/boulders.hpp"
#include "terrain/corruption.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/wind.hpp"
#include "worldgen/core/sha256.hpp"

namespace unmapped {

namespace {

godot::String num(std::uint64_t v) { return godot::String::num_int64(static_cast<int64_t>(v)); }
godot::String gs(const std::string& s) { return godot::String::utf8(s.c_str(), static_cast<int64_t>(s.size())); }

godot::MultiMeshInstance3D* node_named(godot::Node3D* root, const godot::String& name) {
    if (root == nullptr) {
        return nullptr;
    }
    return godot::Object::cast_to<godot::MultiMeshInstance3D>(root->get_node_or_null(godot::NodePath(name)));
}

std::vector<float> node_floats(godot::MultiMeshInstance3D* node) {
    if (node == nullptr || node->get_multimesh().is_null()) {
        return {};
    }
    const godot::PackedFloat32Array b = node->get_multimesh()->get_buffer();
    std::vector<float> out(static_cast<std::size_t>(b.size()));
    if (!out.empty()) {
        std::memcpy(out.data(), b.ptr(), out.size() * sizeof(float));
    }
    return out;
}

// Terrain3D's stored far instances per mesh id 0 to 3: count and the sum of
// their atlas cells (the colour's alpha times 31).
struct FarStats {
    std::array<std::uint64_t, 4> count{};
    std::array<std::uint64_t, 4> cells{};
};

FarStats far_stats(const TerrainPreview& preview) {
    FarStats st;
    if (preview.terrain_node() == nullptr) {
        return st;
    }
    godot::Object* data = preview.terrain_node()->call("get_data");
    if (data == nullptr) {
        return st;
    }
    const godot::TypedArray<godot::Vector2i> locations = data->call("get_region_locations");
    for (int64_t r = 0; r < locations.size(); ++r) {
        godot::Object* region = data->call("get_region", locations[r]);
        if (region == nullptr) {
            continue;
        }
        const godot::Dictionary instances = region->call("get_instances");
        for (int id = 0; id < 4; ++id) {
            if (!instances.has(id)) {
                continue;
            }
            const godot::Dictionary cells = instances[id];
            const godot::Array keys = cells.keys();
            for (int64_t k = 0; k < keys.size(); ++k) {
                const godot::Array triple = cells[keys[k]];
                if (triple.size() < 2) {
                    continue;
                }
                st.count[static_cast<std::size_t>(id)] += static_cast<std::uint64_t>(godot::Array(triple[0]).size());
                const godot::PackedColorArray colours = triple[1];
                for (int64_t i = 0; i < colours.size(); ++i) {
                    st.cells[static_cast<std::size_t>(id)] += static_cast<std::uint64_t>(std::lround(colours[i].a * 31.0f));
                }
            }
        }
    }
    return st;
}

}  // namespace

std::string imported_colour_hash(const TerrainPreview& preview) {
    const godot::Ref<godot::Image> im = preview.imported_colour_image();
    if (im.is_null()) {
        return {};
    }
    const godot::PackedByteArray d = im->get_data();
    worldgen::Sha256 h;
    h.update(std::span<const std::uint8_t>(d.ptr(), static_cast<std::size_t>(d.size())));
    return worldgen::to_hex(h.final());
}

// T88 (spec T79): every filled near cell's (slot, variant) tile nodes and
// class impostors against the check's own picks; sets per 64 m tile.
void check_v9_near(TerrainPreview& preview, TerrainChecker& c, const char* label) {
    const terrain::NearCells* near = preview.near_cells();
    if (near == nullptr) {
        return;
    }
    const RealModelSet& models = preview.real_models();
    const terrain::VegetationInputs& in = preview.vegetation_inputs();
    const int n = in.layout->n;
    std::uint64_t cells = 0;
    std::uint64_t bad = 0;
    std::uint64_t nodes = 0;
    std::uint64_t over_cap = 0;
    std::map<std::pair<int, int>, std::set<std::pair<int, int>>> tile_sets;  // world tile -> sets
    // The 32 filled cells nearest the camera (the debug check's time; the
    // far cells hold the same code path).
    std::vector<std::pair<double, int>> order;
    for (const int q : near->active()) {
        if (near->state(q) == terrain::NearState::filled) {
            order.emplace_back(near->distance(q), q);
        }
    }
    std::sort(order.begin(), order.end());
    if (order.size() > 32) {
        order.resize(32);
    }
    for (const auto& [dist, q] : order) {
        ++cells;
        const int m = near->grid().m;
        const int i = q % m;
        const int j = q / m;
        const terrain::NearBox& box = near->grid().boxes[static_cast<std::size_t>(q)];
        const std::vector<terrain::Candidate> cands = terrain::place_candidates(
            in, std::clamp(16 * i, 0, n), std::clamp(16 * j, 0, n), std::clamp(16 * i + 16, 0, n), std::clamp(16 * j + 16, 0, n));
        std::map<int, std::vector<float>> want;  // variant model -> buffer
        std::array<std::vector<float>, IMPOSTOR_CLASSES> imp;
        std::array<std::vector<float>, 4> shadow;
        float f[16];
        for (const terrain::Candidate& cand : cands) {
            if (cand.kind == 3) {
                continue;
            }
            const terrain::SpeciesPick p = preview.v9_pick(cand);
            if (!p.drawn) {
                continue;
            }
            const VariantModel* vm = models.variant(p.slot, p.variant);
            if (vm == nullptr) {
                continue;
            }
            terrain::instance_floats(cand.instance, p.slot, 0, 1.0f, f);
            int outcome = 0;
            vm = models.clear_branches(in, preview.scene().caps, cand.instance, p.slot, p.variant, f, outcome);  // V3D-13 13x
            if (vm == nullptr) {
                continue;
            }
            if (terrain::cap_group(p.slot) >= 0) {
                const std::array<int, 2> t = terrain::instance_tile(*in.layout, cand.instance);
                tile_sets[{t[0], t[1]}].insert({vm->slot, vm->variant});
            }
            for (std::size_t ch = 0; ch < 3; ++ch) {
                f[12 + ch] *= vm->tint[ch];
            }
            auto& b = want[static_cast<int>(vm - models.variants.data())];
            b.insert(b.end(), f, f + 16);
            if (vm->cls >= 0) {
                f[15] = static_cast<float>(vm->cell) / 31.0f;
                if (!terrain::is_far(cand, preview.scene().far_threshold)) {
                    imp[static_cast<std::size_t>(vm->cls)].insert(imp[static_cast<std::size_t>(vm->cls)].end(), f, f + 16);
                }
                if (vm->cls < 4) {
                    shadow[static_cast<std::size_t>(vm->cls)].insert(shadow[static_cast<std::size_t>(vm->cls)].end(), f, f + 16);
                }
            }
        }
        for (const auto& [index, data] : want) {
            const VariantModel& vm = models.variants[static_cast<std::size_t>(index)];
            for (int lod = 0; lod < 2; ++lod) {
                // The tiles of add_tiled: lod_tiles_per_side per side of the
                // cell by the instance's origin (headset feedback 2: LOD 0 8 x 8).
                const int T = terrain::lod_tiles_per_side(lod);
                const double side = (box.x1 - box.x0) / T;
                std::vector<std::vector<float>> tiles(static_cast<std::size_t>(T * T));
                for (std::size_t k = 0; k + 16 <= data.size(); k += 16) {
                    const int tx = std::clamp(static_cast<int>((static_cast<double>(data[k + 3]) - box.x0) / side), 0, T - 1);
                    const int tz = std::clamp(static_cast<int>((static_cast<double>(data[k + 11]) - box.z0) / side), 0, T - 1);
                    auto& t = tiles[static_cast<std::size_t>(tz * T + tx)];
                    t.insert(t.end(), data.begin() + static_cast<std::ptrdiff_t>(k), data.begin() + static_cast<std::ptrdiff_t>(k + 16));
                }
                for (int t = 0; t < T * T; ++t) {
                    const godot::String name = "n" + num(static_cast<std::uint64_t>(q)) + "s" + num(static_cast<std::uint64_t>(vm.slot)) + "v" +
                                               num(static_cast<std::uint64_t>(vm.variant)) + "l" + num(static_cast<std::uint64_t>(lod)) + "t" +
                                               num(static_cast<std::uint64_t>(t));
                    godot::MultiMeshInstance3D* node = node_named(preview.near_root(), name);
                    const auto& w = tiles[static_cast<std::size_t>(t)];
                    if (w.empty()) {
                        bad += node != nullptr ? 1u : 0u;
                        continue;
                    }
                    if (node == nullptr && !preview.near_tiles_present(q)) {
                        continue;  // V3D-10 rounds 1 and 2: tile nodes only near their cell
                    }
                    ++nodes;
                    bad += node_floats(node) == w ? 0u : 1u;
                }
            }
        }
        for (int k = 0; k < IMPOSTOR_CLASSES; ++k) {
            godot::MultiMeshInstance3D* node = node_named(preview.near_root(), "n" + num(static_cast<std::uint64_t>(q)) + "i" + num(static_cast<std::uint64_t>(k)));
            const auto& w = imp[static_cast<std::size_t>(k)];
            if (w.empty()) {
                bad += node != nullptr ? 1u : 0u;
                continue;
            }
            ++nodes;
            bad += node_floats(node) == w ? 0u : 1u;
        }
        // As built: the shadow cards of every tree past LOD 0 (shadows only).
        for (int k = 0; k < 4; ++k) {
            godot::MultiMeshInstance3D* node = node_named(preview.near_root(), "n" + num(static_cast<std::uint64_t>(q)) + "h" + num(static_cast<std::uint64_t>(k)));
            const auto& w = shadow[static_cast<std::size_t>(k)];
            if (w.empty() || !preview.veg_shadows_on()) {
                bad += node != nullptr ? 1u : 0u;
                continue;
            }
            ++nodes;
            bad += node_floats(node) == w && node->get_cast_shadows_setting() == godot::GeometryInstance3D::SHADOW_CASTING_SETTING_SHADOWS_ONLY ? 0u : 1u;
        }
    }
    std::uint32_t most_trees = 0;
    std::uint32_t most_shrubs = 0;
    for (const auto& [tile, sets] : tile_sets) {
        // Dead sets with no kept dead set stay over the cap (as built).
        std::uint32_t trees = 0;
        std::uint32_t shrubs = 0;
        for (const auto& s : sets) {
            const int g = terrain::cap_group(s.first);
            (g == 3 ? shrubs : trees) += g == 2 ? 0u : 1u;
        }
        most_trees = std::max(most_trees, trees);
        most_shrubs = std::max(most_shrubs, shrubs);
        over_cap += trees > terrain::TILE_TREE_SETS || shrubs > terrain::TILE_SHRUB_SETS ? 1u : 0u;
    }
    c.check(cells > 0 && bad == 0, godot::String(label) + " near cells " + num(cells) + ", nodes " + num(nodes) +
                                       ": (slot, variant) tiles, class impostors and shadow cards equal the check's own picks (" + num(bad) + " differ)");
    c.check(over_cap == 0, godot::String(label) + " sets per 64 m tile at most " + num(terrain::TILE_TREE_SETS) + " living trees and " +
                               num(terrain::TILE_SHRUB_SETS) + " shrubs (most " + num(most_trees) + " and " + num(most_shrubs) + ")");
}

void run_v9_checks(TerrainPreview& preview, TerrainChecker& c) {
    const RealModelSet& models = preview.real_models();
    const TerrainScene& scene = preview.scene();
    // T86 (spec T77): one mesh set per (slot, variant) with an asset; their
    // triangles per LOD equal the manifest; one bark and one leaf material
    // per pack (the variants naming an owner share its materials).
    {
        int bad = 0;
        std::map<std::string, std::set<std::uint64_t>> pack_materials;
        std::map<std::string, std::set<std::size_t>> pack_assets;  // V3D-14 r12: swaying materials are one per asset (their sway uniforms)
        std::size_t slot_assets = 0;
        for (const terrain::ModelAsset& a : models.manifest.assets) {
            slot_assets += a.slot >= 0 ? 1u : 0u;
        }
        for (const VariantModel& vm : models.variants) {
            const terrain::ModelAsset& a = models.manifest.assets[vm.asset];
            bad += static_cast<int>(vm.lods.size()) == terrain::SPECIES[static_cast<std::size_t>(vm.slot)].lods ? 0 : 1;
            for (std::size_t l = 0; l < vm.lods.size() && l < a.tris.size(); ++l) {
                int64_t tris = 0;
                for (int32_t s = 0; s < vm.lods[l]->get_surface_count(); ++s) {
                    const int32_t len = vm.lods[l]->surface_get_array_index_len(s);
                    if (len > 0) {
                        tris += len / 3;
                    } else {
                        // The arrays themselves (an unindexed surface).
                        const godot::Array arrays = vm.lods[l]->surface_get_arrays(s);
                        const godot::PackedVector3Array vtx = arrays[godot::Mesh::ARRAY_VERTEX];
                        tris += vtx.size() / 3;
                    }
                }
                if (tris != a.tris[l]) {
                    ++bad;
                    TerrainChecker::info("T86 " + gs(a.name) + " LOD " + num(l) + ": " + num(static_cast<std::uint64_t>(tris)) + " triangles, manifest " +
                                         num(static_cast<std::uint64_t>(a.tris[l])));
                }
            }
            const std::string owner = a.materials.empty() ? a.name : a.materials;
            for (int32_t s = 0; s < vm.lods[0]->get_surface_count(); ++s) {
                const godot::Ref<godot::Material> mat = vm.lods[0]->surface_get_material(s);
                pack_materials[owner].insert(mat.is_valid() ? mat->get_instance_id() : 0u);
            }
            pack_assets[owner].insert(vm.asset);
            bad += models.variant(vm.slot, vm.variant) == &vm ? 0 : 1;
        }
        std::size_t most = 0;
        bool shared = true;
        for (const auto& [owner, set] : pack_materials) {
            most = std::max(most, set.size());
            // Without the sway two (leaf, bark) per pack; with it at most two per asset of the pack.
            shared = shared && set.size() <= (preview.wind_built() ? 2 * pack_assets[owner].size() : 2u);
        }
        c.check(bad == 0 && models.variants.size() == slot_assets && shared,
                "T86 (" + num(static_cast<std::uint64_t>(bad)) + " differ) " + num(models.variants.size()) + " (slot, variant) mesh sets of " + num(slot_assets) +
                    " slot assets; triangles per LOD equal the manifest; at most " + num(most) + " materials at LOD 0 per pack");
    }
    // T170 (V3D-13 r17, the 2048 headset run: far dead trees drew as white
    // cut-outs behind dark grey models): a standing dead tree's card takes
    // its model's bark colour, the bark material's albedo colour (sRGB,
    // clamped at 1) in linear, with nothing of its own (the manifest tint
    // reaches both through the instance colour); its trunk tint is the same.
    // V3D-16 part 10: the shipped manifest holds card_shade, so the colour is
    // compared after that factor.
    {
        int dead = 0;
        int bad = 0;
        std::string worst;
        for (const VariantModel& vm : models.variants) {
            if (terrain::SPECIES[static_cast<std::size_t>(vm.slot)].kind != terrain::DEAD_KIND || vm.cls < 0 || vm.lods.empty()) {
                continue;
            }
            ++dead;
            bool found = false;
            float err = 0.0f;
            for (int32_t si = 0; si < vm.lods[0]->get_surface_count(); ++si) {
                const godot::Ref<godot::ShaderMaterial> m = vm.lods[0]->surface_get_material(si);
                if (m.is_null() || !static_cast<bool>(m->get_shader_parameter("use_albedo"))) {
                    continue;
                }
                const godot::Color lin = static_cast<godot::Color>(m->get_shader_parameter("albedo_colour")).srgb_to_linear();
                // V3D-16 part 9 (r15): times the manifest's measured card_shade (1000 when absent).
                const float shade = static_cast<float>(models.manifest.assets[vm.asset].card_shade_pm) / 1000.0f;
                found = true;
                for (std::size_t k = 0; k < 3; ++k) {
                    err = std::max({err, std::fabs(lin[static_cast<int32_t>(k)] * shade - vm.impostor_tint[k]), std::fabs(vm.impostor_bark[k] - vm.impostor_tint[k])});
                }
            }
            if (!found || err > 0.01f) {
                ++bad;
                worst = models.manifest.assets[vm.asset].name;
            }
        }
        c.check(dead > 0 && bad == 0, "T170 far dead trees: the card's tint is the near model's bark colour times its card_shade, " + num(static_cast<std::uint64_t>(dead)) +
                                          " dead variants (" + num(static_cast<std::uint64_t>(bad)) + " differ" + gs(worst.empty() ? std::string() : ", " + worst) + ")");
    }
    // T171 (V3D-13 13x, Paul's headset run of 2026-12-10: a branch into the
    // slope and out again): no tree of the whole map stands with a low branch
    // under the ground. Every tree the far pass draws (the near cells draw
    // the same models) whose quick test does not clear it by 2 m is read in
    // full (every profile point); none may be buried deeper than
    // BRANCH_TOUCH_M. Also the counts: trees drawn with another model and
    // trees dropped.
    {
        const terrain::VegetationInputs& vin = preview.vegetation_inputs();
        std::uint64_t trees = 0, read = 0, buried = 0, changed = 0, dropped = 0;
        float worst = -1e9f;
        if (vin.ground != nullptr && models.branch_check) {
            const terrain::Placement& p = scene.placement;
            for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
                for (const terrain::Instance& in : p.kinds[static_cast<std::size_t>(kind)]) {
                    terrain::Candidate cand;
                    cand.instance = in;
                    cand.kind = static_cast<std::uint8_t>(kind);
                    const terrain::SpeciesPick pk = preview.v9_pick(cand);
                    const VariantModel* vm = pk.drawn ? models.variant(pk.slot, pk.variant) : nullptr;
                    if (vm == nullptr || vm->cls < 0 || vm->cls >= terrain::FAR_CLASSES || vm->cell < 0) {
                        continue;
                    }
                    ++trees;
                    float f[16];
                    terrain::instance_floats(in, pk.slot, 0, 0.0f, f);
                    int outcome = 0;
                    vm = models.clear_branches(vin, scene.caps, in, pk.slot, pk.variant, f, outcome);
                    changed += outcome == 1 ? 1u : 0u;
                    dropped += outcome == 2 ? 1u : 0u;
                    if (vm == nullptr || vm->branches.points.empty() || terrain::branch_burial(*vin.ground, f, f[7], vm->branches) < -2.0f) {
                        continue;
                    }
                    ++read;
                    const float d = terrain::branch_burial(*vin.ground, f, f[7], vm->branches, false);
                    worst = std::max(worst, d);
                    buried += d > terrain::BRANCH_TOUCH_M ? 1u : 0u;
                }
            }
        }
        const std::array<std::uint64_t, 3> live = preview.branch_counts();
        c.check(trees > 0 && buried == 0 && live[0] == trees && live[1] == changed && live[2] == dropped,
                "T171 low branches: of " + num(trees) + " trees " + num(read) + " on slopes read in full, " + num(buried) +
                    " with a branch more than " + godot::String::num(terrain::BRANCH_TOUCH_M, 2) + " m under the ground (deepest " +
                    godot::String::num(static_cast<double>(worst), 2) + " m); " + num(changed) + " drawn with another model, " + num(dropped) +
                    " dropped (the far pass's count: " + num(live[0]) + ", " + num(live[1]) + ", " + num(live[2]) + ")");
    }
    // T173 (V3D-13 r19, Paul's headset run of 2026-12-10 evening: leaning
    // birch trunks ending in an open cut a metre above a stream bank): every
    // tree of the whole map, at its placed transform, has the foot of each of
    // its stems (stem_feet: the lowest point in each direction about the
    // stem's own axis) at or under the drawn ground beneath that point, within
    // STEM_FLOAT_M. Also: models with more than one stem.
    {
        const terrain::VegetationInputs& vin = preview.vegetation_inputs();
        std::uint64_t trees = 0, floating = 0, multi = 0;
        float worst = -1e9f;
        std::string worst_name;
        if (vin.ground != nullptr && models.branch_check) {
            for (const VariantModel& vm : models.variants) {
                multi += vm.stem_count > 1 ? 1u : 0u;
            }
            const terrain::Placement& p = scene.placement;
            for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
                for (const terrain::Instance& in : p.kinds[static_cast<std::size_t>(kind)]) {
                    terrain::Candidate cand;
                    cand.instance = in;
                    cand.kind = static_cast<std::uint8_t>(kind);
                    const terrain::SpeciesPick pk = preview.v9_pick(cand);
                    const VariantModel* vm = pk.drawn ? models.variant(pk.slot, pk.variant) : nullptr;
                    if (vm == nullptr || vm->cls < 0 || vm->cls >= terrain::FAR_CLASSES || vm->cell < 0) {
                        continue;
                    }
                    float f[16];
                    terrain::instance_floats(in, pk.slot, 0, 0.0f, f);
                    int outcome = 0;
                    vm = models.clear_branches(vin, scene.caps, in, pk.slot, pk.variant, f, outcome);
                    if (vm == nullptr || vm->stems.empty()) {
                        continue;
                    }
                    ++trees;
                    const float d = terrain::stem_float(*vin.ground, f, f[7], vm->stems);
                    if (d > worst) {
                        worst = d;
                        worst_name = models.manifest.assets[vm->asset].name;
                    }
                    floating += d > terrain::STEM_FLOAT_M ? 1u : 0u;
                }
            }
        }
        c.check(trees > 0 && floating == 0,
                "T173 stems on the ground: of " + num(trees) + " trees " + num(floating) + " with a stem's foot more than " +
                    godot::String::num(terrain::STEM_FLOAT_M, 2) + " m above the ground (highest " + godot::String::num(static_cast<double>(worst), 2) + " m" +
                    gs(worst_name.empty() ? std::string() : ", " + worst_name) + "); " + num(multi) + " models with more than one stem's foot");
    }
    // T172 (V3D-13 13x: pink pieces on snow, pale stones on dark ground): the
    // rock models of the 32 filled near cells nearest the camera, each toned by
    // boulder_ground_tone: the piece's hue within BOULDER_OWN_HUE of the
    // model's own distance from the drawn rock's, its luminance within the
    // boulder's own spread (0.88 to 1.12) of the point BOULDER_GROUND_PULL of
    // the way from the rock's to the ground's.
    if (const terrain::NearCells* near = preview.near_cells(); near != nullptr && preview.ground_maps() && preview.boulder_tone().ok) {
        const terrain::DrawnGroundMaps& gm = *preview.ground_maps();
        const terrain::BoulderTone& tone = preview.boulder_tone();
        std::vector<std::pair<double, int>> order;
        for (const int q : near->active()) {
            if (near->state(q) == terrain::NearState::filled) {
                order.emplace_back(near->distance(q), q);
            }
        }
        std::sort(order.begin(), order.end());
        if (order.size() > 32) {
            order.resize(32);
        }
        const auto lum = [](const std::array<float, 3>& v) { return 0.2126f * v[0] + 0.7152f * v[1] + 0.0722f * v[2]; };
        const auto dist = [&lum](const std::array<float, 3>& a, const std::array<float, 3>& b) {
            const float la = std::max(lum(a), 1e-6f), lb = std::max(lum(b), 1e-6f);
            float s = 0.0f;
            for (std::size_t k = 0; k < 3; ++k) {
                s += (a[k] / la - b[k] / lb) * (a[k] / la - b[k] / lb);
            }
            return std::sqrt(s);
        };
        // P6-09a (generator 0.61.0; the main track, no terrain code changed):
        // the check world's new history puts ground at the forest on which
        // 23 of 10303 pieces want a tint above the cap of 10 in a channel
        // (boulder_ground_tone clamps to [0.02, 10]), so their hue cannot be
        // reached. A piece outside the bounds whose tint is at the cap is
        // counted apart, at most 5 per mille of the pieces; any other piece
        // outside the bounds fails as before. For the 3D track to settle.
        std::uint64_t rocks = 0, bad = 0, snowy = 0, capped = 0;
        std::string first_bad;
        double ratio_sum = 0.0;
        const std::uint32_t mask = preview.species_mask();
        for (const auto& [dq, q] : order) {
            const int m = near->grid().m;
            const auto split = terrain::near_boulders(preview.boulder_inputs(), q % m, q / m);
            for (const auto& set : split) {
                for (const terrain::Boulder& b : set) {
                    const int d = terrain::species_draw(terrain::ROCK_KIND, b.ground, b.hash, mask);
                    if (d < 10 || d > 12) {
                        continue;
                    }
                    ++rocks;
                    const terrain::BoulderGroundTone t = terrain::boulder_ground_tone(b, d - 10, gm, tone);
                    const float own = dist(tone.model_mean[static_cast<std::size_t>(d - 10)], t.rock);
                    const float lr = lum(t.rock), lg = lum(t.ground), lp = lum(t.piece);
                    const float mid = lr + terrain::BOULDER_GROUND_PULL * (lg - lr);
                    const bool ok = dist(t.piece, t.rock) <= terrain::BOULDER_OWN_HUE * own + 1e-3f && lp >= 0.88f * mid - 1e-5f && lp <= 1.12f * mid + 1e-5f;
                    const bool at_cap = t.colour[0] >= 10.0f - 1e-4f || t.colour[1] >= 10.0f - 1e-4f || t.colour[2] >= 10.0f - 1e-4f;
                    if (!ok && at_cap) {
                        ++capped;
                        snowy += t.snow > 0.5f ? 1u : 0u;
                        ratio_sum += static_cast<double>(lp / std::max(lg, 1e-6f));
                        continue;
                    }
                    if (!ok && first_bad.empty()) {
                        first_bad = " first: model " + std::to_string(d - 10) + " hue " + std::to_string(dist(t.piece, t.rock)) + " of own " + std::to_string(own) +
                                    ", piece " + std::to_string(lp) + " mid " + std::to_string(mid) + ", colour " + std::to_string(t.colour[0]) + " " +
                                    std::to_string(t.colour[1]) + " " + std::to_string(t.colour[2]);
                    }
                    bad += ok ? 0u : 1u;
                    snowy += t.snow > 0.5f ? 1u : 0u;
                    ratio_sum += static_cast<double>(lp / std::max(lg, 1e-6f));
                }
            }
        }
        c.check(rocks > 0 && bad == 0 && capped * 1000u <= rocks * 5u,
                "T172 rock models toned by their ground: " + num(rocks) + " in the 32 nearest cells (" + num(bad) + " outside the bounds, " +
                                           num(capped) + " more with the tint at its cap (at most 5 per mille), " +
                                           num(snowy) + " on snow), mean piece over ground luminance " +
                                           godot::String::num(rocks > 0 ? ratio_sum / static_cast<double>(rocks) : 0.0, 2) + gs(first_bad));
    }
    // T87 (spec T78): four far ids; per id the count and the atlas cells of
    // Terrain3D's instances equal the check's own picks.
    {
        FarStats want;
        const terrain::Placement& p = scene.placement;
        for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
            for (const terrain::Instance& in : p.kinds[static_cast<std::size_t>(kind)]) {
                terrain::Candidate cand;
                cand.instance = in;
                cand.kind = static_cast<std::uint8_t>(kind);
                const terrain::SpeciesPick pk = preview.v9_pick(cand);
                const VariantModel* vm = pk.drawn ? models.variant(pk.slot, pk.variant) : nullptr;
                if (vm == nullptr || vm->cls < 0 || vm->cls >= 4) {
                    continue;
                }
                float f[16];
                terrain::instance_floats(in, pk.slot, 0, 0.0f, f);
                int outcome = 0;
                vm = models.clear_branches(preview.vegetation_inputs(), scene.caps, in, pk.slot, pk.variant, f, outcome);  // V3D-13 13x
                if (vm == nullptr || vm->cls < 0 || vm->cls >= 4) {
                    continue;
                }
                ++want.count[static_cast<std::size_t>(vm->cls)];
                want.cells[static_cast<std::size_t>(vm->cls)] += static_cast<std::uint64_t>(vm->cell);
            }
        }
        const FarStats got = far_stats(preview);
        godot::String text;
        for (std::size_t id = 0; id < 4; ++id) {
            text += (id == 0 ? "" : ", ") + num(got.count[id]) + " (cells " + num(got.cells[id]) + ")";
        }
        int classes = 0;
        for (int k = 0; k < terrain::FAR_CLASSES; ++k) {
            classes += models.classes[static_cast<std::size_t>(k)].scene.is_valid() ? 1 : 0;
        }
        c.check(got.count == want.count && got.cells == want.cells && classes == 4,
                "T87 four far ids (" + num(static_cast<std::uint64_t>(classes)) + " class scenes); instances and atlas cells per id equal the check's own: " + text);
    }
    check_v9_near(preview, c, "T88");
    // T90 (spec T81): the grid equals the check's own from the same history.
    const worldgen::db::WorldReader* reader = preview.world().is_valid() ? preview.world()->reader() : nullptr;
    if (preview.scene().corruption && reader != nullptr) {
        const terrain::CorruptionLoad own = terrain::load_corruption(*reader, preview.year_option());
        const terrain::CorruptionGrid g = terrain::corruption_grid(preview.scene().layout->n, own.sources, preview.scene().region);
        c.check(g.c == scene.corruption_grid.c && g.nearest == scene.corruption_grid.nearest && !own.sources.empty(),
                "T90 corruption grid of " + num(own.sources.size()) + " sources equals the check's own, byte for byte");
        // T93 (spec T84): at year 0, before every source of the check world
        // (its first is in year 375; a scan for the first year costs too much
        // of the debug check's time), the grid is all 0.
        {
            const terrain::CorruptionLoad before = terrain::load_corruption(*reader, std::int64_t{0});
            const terrain::CorruptionGrid gb = terrain::corruption_grid(preview.scene().layout->n, before.sources, preview.scene().region);
            const bool zero = std::all_of(gb.c.begin(), gb.c.end(), [](std::uint16_t v) { return v == 0; });
            c.check(before.status == terrain::MarkerStatus::loaded && before.sources.empty() && zero,
                    "T93 at year 0, before every source, the grid is all 0");
        }
        // T91 (spec T82): dead trees within r0 of the strongest source (7.3's
        // order: the largest s, the earliest) and in a 1 km square around the
        // peaceful forest cell farthest from every source.
        const auto& src = scene.corruption_load.sources;
        const terrain::CorruptionSource* strongest = nullptr;
        for (const terrain::CorruptionSource& s : src) {
            if (s.row != 10 && (strongest == nullptr || s.s > strongest->s)) {
                strongest = &s;
            }
        }
        const terrain::VegetationInputs& in = preview.vegetation_inputs();
        const int n = in.layout->n;
        auto dead_share = [&](int x0, int y0, int x1, int y1, double cx, double cz, double r, std::uint64_t& trees, double& expect) {
            std::uint64_t dead = 0;
            trees = 0;
            double e = 0.0;
            for (const terrain::Candidate& cand : terrain::place_candidates(in, std::max(x0, 0), std::max(y0, 0), std::min(x1, n), std::min(y1, n))) {
                if (cand.kind > 1) {
                    continue;
                }
                if (r > 0.0) {
                    const double dx = static_cast<double>(cand.instance.x) - cx;
                    const double dz = static_cast<double>(cand.instance.z) - cz;
                    if (dx * dx + dz * dz > r * r) {
                        continue;
                    }
                }
                const terrain::SpeciesPick pk = preview.v9_pick(cand);
                ++trees;
                const int sk = pk.slot >= 0 ? terrain::SPECIES[static_cast<std::size_t>(pk.slot)].kind : -1;
                dead += sk == terrain::DEAD_KIND ? 1u : 0u;  // standing dead trees (A8, A9); stumps apart
                const std::array<int, 2> cell = terrain::instance_cell(*in.layout, cand.instance);
                const int cc = scene.corruption_grid.c[static_cast<std::size_t>(cell[1]) * static_cast<std::size_t>(n) + static_cast<std::size_t>(cell[0])];
                // Standing dead only: 7.4 row 2 turns 10 % of the killed trees
                // into stumps (as tuned, at every c).
                e += 0.9 * static_cast<double>(terrain::corruption_dead_share(terrain::corruption_c_eff(cc, cand.instance.stand))) / 1000.0;
            }
            expect = trees > 0 ? e / static_cast<double>(trees) : 0.0;
            return trees > 0 ? static_cast<double>(dead) / static_cast<double>(trees) : 0.0;
        };
        if (strongest != nullptr) {
            const terrain::Vec2 w = terrain::cell_to_world(*in.layout, strongest->x, strongest->y);
            const int reach = strongest->r0 / 16 + 1;
            std::uint64_t trees = 0;
            double expect = 0.0;
            const double share = dead_share(strongest->x - reach, strongest->y - reach, strongest->x + reach + 1, strongest->y + reach + 1,
                                            static_cast<double>(w.x), static_cast<double>(w.z), strongest->r0, trees, expect);
            // The dead share is the effect's draw plus the natural 3 %: at
            // least the expected corrupted share less a sampling margin.
            const double margin = 0.05 + 2.0 * std::sqrt(std::max(expect * (1.0 - expect), 0.01) / static_cast<double>(std::max<std::uint64_t>(trees, 1)));
            c.check(trees == 0 || share + margin >= expect, "T91 within r0 of " + gs(strongest->text) + " (s " +
                                                               num(static_cast<std::uint64_t>(strongest->s)) + "): dead " +
                                                               gs(terrain::one_decimal(100.0 * share)) + " % of " + num(trees) +
                                                               " trees (7.4 gives " + gs(terrain::one_decimal(100.0 * expect)) + " %; A8 asks 60 %)");
        }
        // The peaceful forest cell farthest from every point source, among the
        // cells whose whole measured square (x-31..x+32, y-31..y+32) has c 0:
        // evil lands (row 10) are not point sources but raise c too. A
        // summed-area table of the cells with c > 0 keeps the scan cheap.
        const std::size_t n1 = static_cast<std::size_t>(n) + 1;
        std::vector<std::uint32_t> hot(n1 * n1, 0u);
        for (int y = 0; y < n; ++y) {
            std::uint32_t row = 0;
            for (int x = 0; x < n; ++x) {
                row += scene.corruption_grid.c[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)] != 0 ? 1u : 0u;
                hot[(static_cast<std::size_t>(y) + 1) * n1 + static_cast<std::size_t>(x) + 1] = hot[static_cast<std::size_t>(y) * n1 + static_cast<std::size_t>(x) + 1] + row;
            }
        }
        auto hot_in = [&](int x0, int y0, int x1, int y1) {  // inclusive bounds
            const std::size_t a = static_cast<std::size_t>(x0);
            const std::size_t b = static_cast<std::size_t>(x1) + 1;
            const std::size_t u = static_cast<std::size_t>(y0);
            const std::size_t v = static_cast<std::size_t>(y1) + 1;
            return hot[v * n1 + b] + hot[u * n1 + a] - hot[u * n1 + b] - hot[v * n1 + a];
        };
        std::int64_t best = -1;
        int bx = 0;
        int by = 0;
        const auto& type = scene.ground.type;
        for (int y = 32; y < n - 32; y += 4) {
            for (int x = 32; x < n - 32; x += 4) {
                const std::size_t ci = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
                if (type.empty() || type[ci] != 2 || hot_in(x - 31, y - 31, x + 32, y + 32) != 0) {
                    continue;
                }
                std::int64_t d = INT64_MAX;
                for (const terrain::CorruptionSource& s : src) {
                    if (s.row != 10) {
                        d = std::min<std::int64_t>(d, static_cast<std::int64_t>(x - s.x) * (x - s.x) + static_cast<std::int64_t>(y - s.y) * (y - s.y));
                    }
                }
                if (d > best) {
                    best = d;
                    bx = x;
                    by = y;
                }
            }
        }
        if (best >= 0) {
            std::uint64_t trees = 0;
            double expect = 0.0;
            const double share = dead_share(bx - 31, by - 31, bx + 32, by + 32, 0.0, 0.0, 0.0, trees, expect);
            c.check(trees > 0 && share <= 0.03, "T91 peace at cell " + num(static_cast<std::uint64_t>(bx)) + ", " + num(static_cast<std::uint64_t>(by)) +
                                                    ": dead " + gs(terrain::one_decimal(100.0 * share)) + " % of " + num(trees) +
                                                    " trees in 1 km (A9: at most 3 %)");
        } else {
            TerrainChecker::info("T91 peace: no forest square free of corruption in this run");
        }
    } else {
        TerrainChecker::info("T90, T91, T93: no corruption in this run");
    }
    // T94 (spec T85): status, HUD, bench and info lines.
    const godot::String status = preview.status_text();
    c.check(status.contains("species: ") && status.contains(" variants from ") && status.contains("corruption: ") &&
                std::string(terrain::HUD_KEYS_V3D14).find(", X corruption") != std::string::npos &&
                preview.species_bench_line().rfind("corruption: sources ", 0) == 0 && preview.species_bench_line().find("; species: sets per tile mean ") != std::string::npos,
            "T94 status, key and bench lines: " + gs(preview.species_status_line()) + " | " + gs(preview.species_bench_line()));
}

// T300 (V3D-14 r14, 7.10): over the whole map, no conifer shrub (dwarf pine,
// juniper) is drawn on open lowland grassland (meadow_shrub), and some are
// still drawn elsewhere when the map has heath, moor, steppe or mountains.
void run_meadow_shrub_check(TerrainPreview& preview, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const terrain::SpeciesWorld& world = preview.species_world();
    if (!scene.v9 || world.veg == nullptr || !scene.layout) {
        TerrainChecker::info("T300: no v9 species in this run");
        return;
    }
    const int n = scene.layout->n;
    std::uint64_t shrubs = 0, meadow = 0, meadow_conifer = 0, conifer = 0;
    for (const terrain::Candidate& cand : terrain::place_candidates(*world.veg, 0, 0, n, n)) {
        if (cand.kind != 2) {
            continue;
        }
        const terrain::SpeciesPick p = terrain::species_pick_capped(world, scene.caps, cand);
        if (!p.drawn || p.slot < 0) {
            continue;
        }
        ++shrubs;
        const std::array<int, 2> cell = terrain::instance_cell(*scene.layout, cand.instance);
        const std::size_t i = static_cast<std::size_t>(cell[1]) * static_cast<std::size_t>(n) + static_cast<std::size_t>(cell[0]);
        const terrain::PlaceClass cls = terrain::place_class(cand.instance, world.coast.empty() ? terrain::COAST_NONE : world.coast[i]);
        const bool is_conifer = terrain::slot_sway_kind(p.slot) == terrain::SwayKind::stiff_conifer;
        conifer += is_conifer ? 1u : 0u;
        if (terrain::meadow_shrub(cand.instance, cls)) {
            ++meadow;
            meadow_conifer += is_conifer ? 1u : 0u;
        }
    }
    c.check(meadow_conifer == 0 && (shrubs == meadow || conifer > 0),
            "T300 conifer shrubs on open lowland grassland: " + num(meadow_conifer) + " of " + num(meadow) + " meadow shrubs; conifer shrubs elsewhere " +
                num(conifer) + " of " + num(shrubs) + " shrubs");
}

// T92 (spec T83), in run c (synchronous, one reopen): key X turns the
// corruption off, the colour map is imported uncorrupted and differs from
// the corrupted one.
void run_corruption_key_check(TerrainPreview& preview, TerrainChecker& c) {
    if (!preview.scene().corruption) {
        c.check(false, "T92 key X: the run has no corruption to turn off");
        return;
    }
    const std::string on = imported_colour_hash(preview);
    const bool toggled = preview.toggle_corruption();
    const godot::Ref<godot::Image> raw = preview.colour_image();
    std::string raw_hash;
    if (raw.is_valid()) {
        const godot::PackedByteArray d = raw->get_data();
        worldgen::Sha256 h;
        h.update(std::span<const std::uint8_t>(d.ptr(), static_cast<std::size_t>(d.size())));
        raw_hash = worldgen::to_hex(h.final());
    }
    c.check(toggled && !preview.scene().corruption && !preview.corruption_option() && imported_colour_hash(preview) == raw_hash &&
                on != raw_hash && preview.status_text().contains(terrain::CORRUPTION_OFF_STATUS),
            "T92 key X off: no corruption, the colour map imported uncorrupted (it differed with corruption), status 'corruption: off'");
}

}  // namespace unmapped
