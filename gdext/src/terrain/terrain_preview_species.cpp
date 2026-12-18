// Species by place, variants and the far classes in the preview (spec
// V3D-09 5, 8; README "Vegetation variety and corrupted woods"): the class
// impostor atlases and meshes, the per-open world of the species draw (coast
// distance, tile caps), the far tier's four class ids, the pick of a
// candidate as both tiers draw it, and the status and bench lines.
//
// Everything that decides a species, variant or cap is plain C++
// (species.hpp); this file only turns it into Godot resources.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/packed_vector4_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/species.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

double srgb_to_linear(double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }

float srgb_encode(float c) {
    const double v = std::clamp(static_cast<double>(c), 0.0, 1.0);
    return static_cast<float>(v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055);
}

// A slot whose ranges stand for its class (near: the impostor's LODs).
constexpr std::array<int, IMPOSTOR_CLASSES> CLASS_SLOT = {0, 3, 19, 8, 5};

// One class atlas packed on a worker (plain C++, no Godot call).
struct PackJob {
    std::array<std::vector<std::uint8_t>, IMPOSTOR_CLASSES> rgb;
    std::array<std::vector<std::uint8_t>, IMPOSTOR_CLASSES> op;
    std::array<std::vector<std::uint8_t>, IMPOSTOR_CLASSES> packed;
    int w = 0;
    int h = 0;
};

void pack_task(void* user, uint32_t index) {
    auto* job = static_cast<PackJob*>(user);
    if (!job->rgb[index].empty()) {
        job->packed[index] = terrain::pack_foliage(job->rgb[index], job->op[index], job->w, job->h);
    }
}

}  // namespace

void TerrainPreview::build_impostor_classes(const std::vector<std::array<godot::Ref<godot::Image>, 2>>& impostors) {
    godot::Ref<godot::Shader> shader;
    shader.instantiate();
    const std::string code = impostor_class_shader_code();
    shader->set_code(godot::String::utf8(code.c_str(), static_cast<int64_t>(code.size())));
    constexpr int W = IMPOSTOR_ATLAS_COLS * IMPOSTOR_CELL_PX;
    constexpr int H = IMPOSTOR_ATLAS_ROWS * IMPOSTOR_CELL_PX;
    constexpr int CELLS = IMPOSTOR_ATLAS_COLS * IMPOSTOR_ATLAS_ROWS;
    PackJob job;
    job.w = W;
    job.h = H;
    std::array<std::vector<VariantModel*>, IMPOSTOR_CLASSES> all_members;
    std::array<godot::PackedVector4Array, IMPOSTOR_CLASSES> all_dims;
    std::array<godot::PackedVector3Array, IMPOSTOR_CLASSES> all_tints;
    std::array<godot::PackedVector3Array, IMPOSTOR_CLASSES> all_barks;
    std::array<std::array<float, 4>, IMPOSTOR_CLASSES> all_maxd{};
    for (int c = 0; c < IMPOSTOR_CLASSES; ++c) {
        ImpostorClass& ic = models_.classes[static_cast<std::size_t>(c)];
        ic = ImpostorClass{};
        std::vector<VariantModel*>& members = all_members[static_cast<std::size_t>(c)];
        for (VariantModel& vm : models_.variants) {
            if (vm.cls == c) {
                members.push_back(&vm);
            }
        }
        if (members.empty()) {
            continue;
        }
        if (static_cast<int>(members.size()) > CELLS) {
            models_.v9_problem = "impostor class " + std::to_string(c) + " has " + std::to_string(members.size()) + " variants, over " +
                                 std::to_string(CELLS) + " cells";
            return;
        }
        std::vector<std::uint8_t>& rgb = job.rgb[static_cast<std::size_t>(c)];
        std::vector<std::uint8_t>& op = job.op[static_cast<std::size_t>(c)];
        rgb.assign(static_cast<std::size_t>(W) * H * 3, 0);
        op.assign(static_cast<std::size_t>(W) * H, 0);
        std::array<float, 4>& maxd = all_maxd[static_cast<std::size_t>(c)];
        godot::PackedVector4Array& dims = all_dims[static_cast<std::size_t>(c)];
        godot::PackedVector3Array& tints = all_tints[static_cast<std::size_t>(c)];
        godot::PackedVector3Array& barks = all_barks[static_cast<std::size_t>(c)];
        dims.resize(CELLS);
        tints.resize(CELLS);
        barks.resize(CELLS);
        for (std::size_t k = 0; k < members.size(); ++k) {
            VariantModel& vm = *members[k];
            vm.cell = static_cast<int>(k);
            const auto& im = impostors[vm.asset];
            if (im[0].is_null() || im[1].is_null()) {
                models_.v9_problem = models_.manifest.assets[vm.asset].name + ": no impostor maps";
                return;
            }
            const godot::PackedByteArray cb = im[0]->get_data();
            const godot::PackedByteArray ob = im[1]->get_data();
            const int x0 = (vm.cell % IMPOSTOR_ATLAS_COLS) * IMPOSTOR_CELL_PX;
            const int y0 = (vm.cell / IMPOSTOR_ATLAS_COLS) * IMPOSTOR_CELL_PX;
            for (int y = 0; y < IMPOSTOR_CELL_PX; ++y) {
                const std::size_t row = static_cast<std::size_t>(y0 + y) * W + static_cast<std::size_t>(x0);
                std::memcpy(rgb.data() + 3 * row, cb.ptr() + static_cast<std::size_t>(y) * IMPOSTOR_CELL_PX * 3, IMPOSTOR_CELL_PX * 3);
                std::memcpy(op.data() + row, ob.ptr() + static_cast<std::size_t>(y) * IMPOSTOR_CELL_PX, IMPOSTOR_CELL_PX);
            }
            dims.set(vm.cell, godot::Vector4(vm.dims[0], vm.dims[1], vm.dims[2], vm.dims[3]));
            tints.set(vm.cell, godot::Vector3(vm.impostor_tint[0], vm.impostor_tint[1], vm.impostor_tint[2]));
            barks.set(vm.cell, godot::Vector3(vm.impostor_bark[0], vm.impostor_bark[1], vm.impostor_bark[2]));
            for (std::size_t d = 0; d < 4; ++d) {
                maxd[d] = std::max(maxd[d], vm.dims[d]);
            }
        }
    }
    // The five atlases packed at once (coverage-kept mipmaps of 8 M texels each).
    {
        godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
        const int64_t id = pool->add_native_group_task(&pack_task, &job, IMPOSTOR_CLASSES, IMPOSTOR_CLASSES, true, "impostor atlases");
        pool->wait_for_group_task_completion(id);
    }
    for (int c = 0; c < IMPOSTOR_CLASSES; ++c) {
        ImpostorClass& ic = models_.classes[static_cast<std::size_t>(c)];
        const std::vector<VariantModel*>& members = all_members[static_cast<std::size_t>(c)];
        if (members.empty()) {
            continue;
        }
        const std::vector<std::uint8_t>& rgb = job.rgb[static_cast<std::size_t>(c)];
        const std::vector<std::uint8_t>& op = job.op[static_cast<std::size_t>(c)];
        const std::array<float, 4>& maxd = all_maxd[static_cast<std::size_t>(c)];
        const godot::PackedVector4Array& dims = all_dims[static_cast<std::size_t>(c)];
        const godot::PackedVector3Array& tints = all_tints[static_cast<std::size_t>(c)];
        const godot::PackedVector3Array& barks = all_barks[static_cast<std::size_t>(c)];
        // The class's alpha-weighted mean colour (backlight).
        std::array<double, 3> mean{};
        double n = 0.0;
        for (std::size_t i = 0; i < op.size(); i += 11) {
            if (op[i] >= 128) {
                for (std::size_t k = 0; k < 3; ++k) {
                    mean[k] += srgb_to_linear(static_cast<double>(rgb[3 * i + k]) / 255.0);
                }
                n += 1.0;
            }
        }
        for (double& m : mean) {
            m = n > 0.0 ? m / n : 0.1;
        }
        const std::vector<std::uint8_t>& packed = job.packed[static_cast<std::size_t>(c)];
        if (packed.empty()) {
            models_.v9_problem = "impostor class " + std::to_string(c) + ": the atlas does not pack";
            return;
        }
        godot::PackedByteArray data;
        data.resize(static_cast<int64_t>(packed.size()));
        std::memcpy(data.ptrw(), packed.data(), packed.size());
        godot::Ref<godot::Image> atlas = godot::Image::create_from_data(W, H, true, godot::Image::FORMAT_RGBA8, data);
        atlas->compress(godot::Image::COMPRESS_S3TC);
        models_.video_bytes += static_cast<std::uint64_t>(atlas->get_data_size());
        const godot::Ref<godot::ImageTexture> tex = godot::ImageTexture::create_from_image(atlas);

        // The unit mesh from the first member's impostor cards. The side cards
        // use the left half of every impostor map; the top card's square
        // differs with the bake's pixel layout (V3D-08's shrubs and WOODLAND
        // shapes), so each cell carries its own top-card UV rectangle.
        const godot::Ref<godot::ArrayMesh> ref = members[0]->lods.back();
        godot::Array arrays = ref->surface_get_arrays(0);
        auto top_rect = [](const godot::Array& a) {
            const godot::PackedVector2Array uv = a[godot::Mesh::ARRAY_TEX_UV];
            const godot::PackedVector3Array nn = a[godot::Mesh::ARRAY_NORMAL];
            godot::Vector4 r(1e9f, 1e9f, -1e9f, -1e9f);
            for (int64_t i = 0; i < uv.size() && i < nn.size(); ++i) {
                if (nn[i].y > 0.9f) {
                    r.x = std::min(r.x, uv[i].x);
                    r.y = std::min(r.y, uv[i].y);
                    r.z = std::max(r.z, uv[i].x);
                    r.w = std::max(r.w, uv[i].y);
                }
            }
            return godot::Vector4(r.x, r.y, std::max(r.z - r.x, 1e-4f), std::max(r.w - r.y, 1e-4f));
        };
        const godot::Vector4 ref_top = top_rect(arrays);
        godot::PackedVector4Array tops;
        tops.resize(CELLS);
        for (VariantModel* vm : members) {
            const godot::Array a = vm->lods.back()->surface_get_arrays(0);
            tops.set(vm->cell, top_rect(a));
            const godot::PackedVector2Array uv = a[godot::Mesh::ARRAY_TEX_UV];
            const godot::PackedVector3Array nn = a[godot::Mesh::ARRAY_NORMAL];
            for (int64_t i = 0; i < uv.size() && i < nn.size(); ++i) {
                if (nn[i].y <= 0.9f && (uv[i].x < -1e-3f || uv[i].x > 0.501f || uv[i].y < -1e-3f || uv[i].y > 1.001f)) {
                    models_.v9_problem = models_.manifest.assets[vm->asset].name + ": impostor side cards outside the map's left half";
                    return;
                }
            }
        }
        godot::PackedVector3Array v = arrays[godot::Mesh::ARRAY_VERTEX];
        const godot::PackedVector3Array nv = arrays[godot::Mesh::ARRAY_NORMAL];
        const std::array<float, 4>& d0 = members[0]->dims;
        for (int64_t i = 0; i < v.size(); ++i) {
            const godot::Vector3 p = v[i];
            if (nv[i].y > 0.9f) {
                v.set(i, godot::Vector3(p.x / std::max(d0[3], 1e-3f), 1.0f, p.z / std::max(d0[3], 1e-3f)));
            } else {
                v.set(i, godot::Vector3(p.x / std::max(d0[0], 1e-3f), p.y / std::max(d0[1], 1e-3f), p.z / std::max(d0[0], 1e-3f)));
            }
        }
        arrays[godot::Mesh::ARRAY_VERTEX] = v;
        godot::Ref<godot::ShaderMaterial> mat;
        mat.instantiate();
        mat->set_shader(shader);
        mat->set_shader_parameter("albedo_tex", tex);
        mat->set_shader_parameter("cell_dims", dims);
        mat->set_shader_parameter("cell_tint", tints);
        mat->set_shader_parameter("cell_bark", barks);
        mat->set_shader_parameter("cell_top", tops);
        mat->set_shader_parameter("ref_top", ref_top);
        mat->set_shader_parameter("backlight_colour", godot::Color(0.15f * srgb_encode(static_cast<float>(mean[0])),
                                                                   0.15f * srgb_encode(static_cast<float>(mean[1])),
                                                                   0.15f * srgb_encode(static_cast<float>(mean[2]))));
        mat->set_shader_parameter("up_bend", 0.45f);
        mat->set_shader_parameter("crown_shade", IMPOSTOR_CLASS_SHADE[static_cast<std::size_t>(c)]);  // V3D-13 r17
        const float R = std::max(maxd[0], maxd[3]);
        const godot::AABB box(godot::Vector3(-R, 0.0f, -R), godot::Vector3(2.0f * R, std::max(maxd[1], maxd[2]) + 1.0f, 2.0f * R));
        auto make = [&](float in_m, float out_m, bool in_imp, bool out_imp) {
            godot::Ref<godot::ShaderMaterial> m = mat->duplicate();
            m->set_shader_parameter("lod_in", in_m);
            m->set_shader_parameter("lod_out", out_m);
            m->set_shader_parameter("lod_in_impostor", in_imp);  // headset feedback 3 (M)
            m->set_shader_parameter("lod_out_impostor", out_imp);
            godot::Ref<godot::ArrayMesh> mesh;
            mesh.instantiate();
            mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
            mesh->surface_set_material(0, m);
            mesh->set_custom_aabb(box);
            return mesh;
        };
        const int rep = CLASS_SLOT[static_cast<std::size_t>(c)];
        const terrain::SpeciesInfo& sp = terrain::SPECIES[static_cast<std::size_t>(rep)];
        ic.cells = static_cast<int>(members.size());
        ic.near_switch = {terrain::lod_switch(rep, 2)[0], terrain::lod_switch(rep, sp.lods - 1)[1]};
        ic.near_mesh = make(ic.near_switch[0], ic.near_switch[1], true, false);
        if (c < terrain::FAR_CLASSES) {
            const std::array<float, 2> l1 = terrain::lod_dither_switch(rep, 1);
            ic.shadow_mesh = make(terrain::lod_switch(rep, 1)[0], l1[1], false, true);
            ic.far_end = sp.far_last_end;
            ic.far_mesh = make(sp.near[1].end, 0.0f, true, false);
            godot::Node3D* sroot = memnew(godot::Node3D);
            sroot->set_name(godot::String("far class ") + godot::String::num_int64(c));
            godot::MeshInstance3D* mi = memnew(godot::MeshInstance3D);
            mi->set_name("MeshLOD0");
            mi->set_mesh(ic.far_mesh);
            sroot->add_child(mi);
            mi->set_owner(sroot);
            godot::Ref<godot::PackedScene> scene;
            scene.instantiate();
            scene->pack(sroot);
            memdelete(sroot);
            ic.scene = scene;
        }
    }
}

std::uint32_t TerrainPreview::species_mask() const noexcept {
    // --look-v3d08 species: V3D-08's 16 slots, one variant each.
    return scene_.v9 ? models_.mask : models_.mask & ((1u << terrain::V3D08_SPECIES_SLOTS) - 1u);
}

void TerrainPreview::species_open() {
    species_world_ = terrain::SpeciesWorld{};
    scene_.coast.clear();
    scene_.caps = terrain::TileCapTable{};
    scene_.caps_usec = 0;
    if (!scene_.v9) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    const terrain::Layout& layout = *scene_.layout;
    scene_.coast = terrain::coast_distance(layout.n, scene_.biome, world_->biome_records());
    species_world_.veg = &veg_inputs_;
    species_world_.ctx.seed = scene_.seed;
    species_world_.ctx.mask = models_.mask;
    species_world_.ctx.variants = &models_.vtable;
    species_world_.coast = scene_.coast;
    species_world_.region = scene_.region;
    if (scene_.corruption) {
        species_world_.corruption = scene_.corruption_grid.c;
    }
    scene_.caps = terrain::build_tile_caps(species_world_);
    scene_.caps_usec = now_usec() - t0;
    // Engineer's aid (V3D-14 r14): UNMAPPED_SPECIES_NEAR="cx cy r" prints
    // every tree and shrub candidate within r cells of (cx, cy) with its
    // slot, ground, place class and place flags.
    if (const char* near = std::getenv("UNMAPPED_SPECIES_NEAR")) {
        int cx = 0, cy = 0, r = 0;
        if (std::sscanf(near, "%d %d %d", &cx, &cy, &r) == 3) {
            for (const terrain::Candidate& c : terrain::place_candidates(veg_inputs_, cx - r, cy - r, cx + r + 1, cy + r + 1)) {
                if (c.kind > 2) {
                    continue;
                }
                const std::array<int, 2> cell = terrain::instance_cell(layout, c.instance);
                const std::size_t i = static_cast<std::size_t>(cell[1]) * static_cast<std::size_t>(layout.n) + static_cast<std::size_t>(cell[0]);
                const terrain::SpeciesPick pk = terrain::species_pick_capped(species_world_, scene_.caps, c);
                const terrain::PlaceClass cls = terrain::place_class(c.instance, scene_.coast.empty() ? terrain::COAST_NONE : scene_.coast[i]);
                godot::UtilityFunctions::print("TerrainPreview: [aid: species near] cell ", cell[0], " ", cell[1], " x ", c.instance.x, " z ", c.instance.z,
                                               " kind ", c.kind, " slot ", pk.slot, pk.slot >= 0 ? godot::String(" ") + terrain::SPECIES[static_cast<std::size_t>(pk.slot)].name : godot::String(),
                                               " drawn ", pk.drawn ? 1 : 0, " ground ", c.instance.ground, " class ", godot::String::chr(terrain::place_class_letter(cls)),
                                               " poor ", c.instance.poor, " steep ", c.instance.steep, " river ", c.instance.river, " elev ", c.instance.elevation_dm,
                                               " coast ", scene_.coast.empty() ? 255 : scene_.coast[i], " scale ", c.instance.scale_pm);
            }
        }
    }
}

const VariantModel* RealModelSet::clear_branches(const terrain::VegetationInputs& veg, const terrain::TileCapTable& caps, const terrain::Instance& in,
                                                 int slot, int variant, float* f, int& outcome) const noexcept {
    const terrain::GroundField* ground = veg.ground;
    outcome = 0;
    const VariantModel* vm = this->variant(slot, variant);
    if (vm == nullptr) {
        return nullptr;
    }
    if (ground == nullptr) {
        return vm;
    }
    auto settle = [&](const VariantModel* m) {
        f[7] = terrain::settle_foot(*ground, f, m->foot[0], m->foot[1], m->foot_radius, in.drawn, m->ring, m->lift);
        return f[7];
    };
    // A model stands when no low branch passes into the ground (13x) and no
    // stem's foot stands above it (r19: a leaning second stem on a bank).
    auto clear = [&](const VariantModel* m, float y) {
        return (m->branches.points.empty() || terrain::branch_burial(*ground, f, y, m->branches) <= terrain::BRANCH_TOUCH_M) &&
               terrain::stem_float(*ground, f, y, m->stems) <= terrain::STEM_FLOAT_M;
    };
    const float y0 = settle(vm);
    if (!branch_check || clear(vm, y0)) {
        return vm;
    }
    const std::array<int, 2> tile = terrain::instance_tile(*veg.layout, in);
    for (int k = 1; k < terrain::MAX_VARIANTS; ++k) {
        const int v = (variant + k) % terrain::MAX_VARIANTS;
        const VariantModel* alt = this->variant(slot, v);
        if (alt == nullptr || alt == vm || !caps.holds(tile[0], tile[1], slot, v)) {
            continue;
        }
        const float y = settle(alt);
        if (clear(alt, y)) {
            outcome = 1;
            return alt;
        }
    }
    outcome = 2;
    return nullptr;
}

terrain::SpeciesPick TerrainPreview::v9_pick(const terrain::Candidate& c) const {
    return terrain::species_pick_capped(species_world_, scene_.caps, c);
}

void TerrainPreview::add_vegetation_v9(godot::Object* instancer) {
    // 8.1: four far ids, one per class; each instance's colour holds its
    // grey tint times the variant's bark tint and its atlas cell in alpha.
    const terrain::Layout& layout = scene_.field.layout;
    const float region_m = static_cast<float>(layout.region_size) * layout.spacing;
    const int cells_per_region = layout.region_size / 32;
    const int cells_per_axis = layout.region_count * cells_per_region;
    const float lo = layout.origin;
    const float cell_m = region_m / static_cast<float>(cells_per_region);
    struct Item {
        std::array<float, 16> f;
        std::uint32_t cell;
    };
    std::array<std::vector<Item>, terrain::FAR_CLASSES> by_class;
    std::vector<bool> used(static_cast<std::size_t>(cells_per_axis) * static_cast<std::size_t>(cells_per_axis), false);
    for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
        for (const terrain::Instance& in : scene_.placement.kinds[static_cast<std::size_t>(kind)]) {
            terrain::Candidate cand;
            cand.instance = in;
            cand.kind = static_cast<std::uint8_t>(kind);
            const terrain::SpeciesPick p = v9_pick(cand);
            const VariantModel* vm = p.drawn ? models_.variant(p.slot, p.variant) : nullptr;
            if (vm == nullptr || vm->cls < 0 || vm->cls >= terrain::FAR_CLASSES || vm->cell < 0) {
                continue;
            }
            Item it;
            terrain::instance_floats(in, p.slot, 0, 0.0f, it.f.data());
            int outcome = 0;
            vm = models_.clear_branches(veg_inputs_, scene_.caps, in, p.slot, p.variant, it.f.data(), outcome);  // V3D-13 13x
            ++branch_counts_.trees;
            branch_counts_.changed += outcome == 1 ? 1u : 0u;
            branch_counts_.dropped += outcome == 2 ? 1u : 0u;
            if (vm != nullptr && veg_inputs_.ground != nullptr) {
                const float fl = terrain::stem_float(*veg_inputs_.ground, it.f.data(), it.f[7], vm->stems);
                branch_counts_.floating += fl > terrain::STEM_FLOAT_M ? 1u : 0u;
                branch_counts_.worst_float = std::max(branch_counts_.worst_float, fl);
            }
            if (vm == nullptr || vm->cls < 0 || vm->cls >= terrain::FAR_CLASSES || vm->cell < 0) {
                continue;
            }
            it.f[15] = static_cast<float>(vm->cell) / 31.0f;
            for (std::size_t k = 0; k < 3; ++k) {
                it.f[12 + k] *= vm->tint[k];
            }
            const int cx = std::clamp(static_cast<int>(std::floor((in.x - lo) / cell_m)), 0, cells_per_axis - 1);
            const int cz = std::clamp(static_cast<int>(std::floor((in.z - lo) / cell_m)), 0, cells_per_axis - 1);
            it.cell = static_cast<std::uint32_t>(cz * cells_per_axis + cx);
            by_class[static_cast<std::size_t>(vm->cls)].push_back(it);
        }
    }
    for (int c = 0; c < terrain::FAR_CLASSES; ++c) {
        auto& list = by_class[static_cast<std::size_t>(c)];
        // Instancer cell by cell, placement order kept within a cell (as V3D-08).
        std::stable_sort(list.begin(), list.end(), [](const Item& a, const Item& b) { return a.cell < b.cell; });
        std::size_t i = 0;
        while (i < list.size()) {
            const std::uint32_t cell = list[i].cell;
            std::size_t j = i;
            while (j < list.size() && list[j].cell == cell) {
                ++j;
            }
            used[cell] = true;
            godot::TypedArray<godot::Transform3D> transforms;
            godot::PackedColorArray colours;
            colours.resize(static_cast<int64_t>(j - i));
            for (std::size_t k = i; k < j; ++k) {
                const auto& f = list[k].f;
                transforms.push_back(godot::Transform3D(godot::Basis(f[0], f[1], f[2], f[4], f[5], f[6], f[8], f[9], f[10]),
                                                        godot::Vector3(f[3], f[7], f[11])));
                colours.set(static_cast<int64_t>(k - i), godot::Color(f[12], f[13], f[14], f[15]));
            }
            instancer->call("add_transforms", c, transforms, colours, false);
            i = j;
        }
    }
    scene_.far_instancer_cells = static_cast<std::uint64_t>(std::count(used.begin(), used.end(), true));
}

std::string TerrainPreview::species_status_line() const {
    if (!scene_.v9) {
        return {};
    }
    int slots = 0;
    for (int s = 0; s < terrain::SPECIES_SLOTS; ++s) {
        slots += (models_.mask & (1u << static_cast<unsigned>(s))) != 0 && terrain::cap_group(s) >= 0 ? 1 : 0;
    }
    int variants = 0;
    for (const VariantModel& vm : models_.variants) {
        variants += terrain::cap_group(vm.slot) >= 0 ? 1 : 0;
    }
    const std::uint64_t r = scene_.caps.instances > 0 ? scene_.caps.remapped * 1000 / scene_.caps.instances : 0;
    return "species: " + std::to_string(slots) + " slots, " + std::to_string(variants) + " variants from " +
           std::to_string(models_.packs) + " packs; tile cap remapped " + std::to_string(r) + " per mille";
}

std::string TerrainPreview::species_bench_line() const {
    // 9: corruption: sources <k>, grid <ms> ms; species: sets per tile mean <m>, max <M>, remapped <r>
    const std::size_t k = scene_.corruption ? scene_.corruption_load.sources.size() : 0;
    std::string line = "corruption: sources " + std::to_string(k) + ", grid " +
                       terrain::one_decimal(static_cast<double>(scene_.grid_usec) / 1000.0) + " ms";
    if (scene_.v9) {
        const double mean = scene_.caps.sets_tiles > 0 ? static_cast<double>(scene_.caps.sets_sum) / static_cast<double>(scene_.caps.sets_tiles) : 0.0;
        line += "; species: sets per tile mean " + terrain::one_decimal(mean) + ", max " + std::to_string(scene_.caps.sets_max) +
                ", remapped " + std::to_string(scene_.caps.remapped) + " of " + std::to_string(scene_.caps.instances) + " (tile caps " +
                terrain::one_decimal(static_cast<double>(scene_.caps_usec) / 1000.0) + " ms)";
    } else {
        line += "; species: as V3D-08";
    }
    return line;
}

}  // namespace unmapped
