// V3D-12 water, the scene side of part 1: options, the water model's build
// before the detail bands (levels measured on worker threads), the camera
// floors, --at-water and an INTERIM inland surface and ribbon draw (plain
// StandardMaterial3D, LOD 0 only) that part 2 replaces with the shader of
// spec 5 and the meshes' LOD 1 and visibility rules.

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/detail.hpp"
#include "terrain/fly_state.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/water.hpp"
#include "world_file.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/inspect/geography.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string to_utf8(const godot::String& s) {
    const godot::CharString c = s.utf8();
    return std::string(c.get_data(), static_cast<std::size_t>(c.length()));
}

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

struct MeasureJob {
    const std::vector<terrain::LevelNode>* nodes = nullptr;
    std::vector<std::int64_t>* out = nullptr;
    const terrain::FieldGrid* grid = nullptr;
    const terrain::FieldMm* field = nullptr;
    std::size_t per = 1;
};

void measure_task(void* user, uint32_t index) {
    const auto* job = static_cast<const MeasureJob*>(user);
    const std::size_t a = static_cast<std::size_t>(index) * job->per;
    const std::size_t b = std::min(job->nodes->size(), a + job->per);
    for (std::size_t i = a; i < b; ++i) {
        const terrain::LevelNode& node = (*job->nodes)[i];
        (*job->out)[i] = terrain::measure_node_level(*job->grid, *job->field, node.p, node.hc);
    }
}

godot::Color srgb(std::uint32_t rgb, float a) {
    return godot::Color(static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
                        static_cast<float>(rgb & 0xFF) / 255.0f, a);
}

godot::Ref<godot::ArrayMesh> to_mesh(const terrain::WaterMeshData& d, bool ribbon) {
    const std::size_t count = d.vertex_count();
    godot::PackedVector3Array vertices;
    godot::PackedVector3Array normals;
    godot::PackedColorArray colours;
    godot::PackedInt32Array indices;
    vertices.resize(static_cast<int64_t>(count));
    normals.resize(static_cast<int64_t>(count));
    colours.resize(static_cast<int64_t>(count));
    for (std::size_t k = 0; k < count; ++k) {
        const auto i = static_cast<int64_t>(k);
        vertices.set(i, godot::Vector3(d.positions[3 * k], d.positions[3 * k + 1], d.positions[3 * k + 2]));
        normals.set(i, godot::Vector3(0.0f, 1.0f, 0.0f));
        const auto kind = static_cast<int>(d.custom0[4 * k + 3]);
        const bool stained = kind == 2 || kind == 3 || kind == 5;
        const std::uint32_t rgb = stained ? 0x6E6844u : (kind == 0 ? 0x4F8478u : 0x5E8A7Au);
        colours.set(i, srgb(rgb, (ribbon ? 0.55f : 0.8f) * d.alpha[k]));
    }
    indices.resize(static_cast<int64_t>(d.indices.size()));
    for (std::size_t k = 0; k < d.indices.size(); ++k) {
        indices.set(static_cast<int64_t>(k), static_cast<int32_t>(d.indices[k]));
    }
    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
    arrays[godot::Mesh::ARRAY_NORMAL] = normals;
    arrays[godot::Mesh::ARRAY_COLOR] = colours;
    arrays[godot::Mesh::ARRAY_INDEX] = indices;
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
    return mesh;
}

}  // namespace

bool TerrainPreview::parse_water_option(const godot::PackedStringArray& args, int64_t& i) {
    const godot::String arg = args[i];
    const bool has_one = i + 1 < args.size();
    if (!has_one || (arg != "--look-v3d11" && arg != "--at-water" && arg != "--water-time" && arg != "--water-fade" &&
                     arg != "--water-glint")) {
        return false;
    }
    const godot::String text = args[++i];
    const std::string v = to_utf8(text);
    if (arg == "--look-v3d11") {
        if (terrain::parse_look_v3d11(v)) {
            look_v3d11_water_ = true;
        } else {
            refuse(to_godot(terrain::look_v3d11_refusal(v)));
        }
    } else if (arg == "--at-water") {
        at_water_ = terrain::parse_at_water(v);
        if (!at_water_) {
            refuse(to_godot(terrain::at_water_refusal(v)));
        }
    } else if (arg == "--water-time") {
        water_time_ = terrain::parse_water_time(v);
        if (!water_time_) {
            refuse(to_godot(terrain::water_time_refusal(v)));
        }
    } else if (arg == "--water-fade") {
        water_fade_ = terrain::parse_water_fade(v);
        if (!water_fade_) {
            refuse(to_godot(terrain::water_fade_refusal(v)));
        }
    } else {
        water_glint_soft_ = terrain::parse_water_glint_soft(v);
        if (!water_glint_soft_) {
            refuse(to_godot(terrain::water_glint_refusal(v)));
        }
    }
    return true;
}

void TerrainPreview::water_read_wind() {
    scene_.wind_toward.reset();
    const worldgen::db::WorldReader* reader = world_.is_valid() ? world_->reader() : nullptr;
    if (reader == nullptr) {
        return;
    }
    auto rows = reader->table_rows(worldgen::db::CLIMATE_TABLE);
    if (!rows.ok()) {
        return;
    }
    const worldgen::inspect::ClimateTableResult r = worldgen::inspect::read_climate_rows(rows.value());
    if (!r.problem && r.wind_toward) {
        scene_.wind_toward = r.wind_toward;
    }
}

void TerrainPreview::water_build(const terrain::Layout& layout, int s) {
    water_inputs_ = terrain::WaterInputs{};
    water_ = terrain::WaterModel{};
    water_filter_ = terrain::WaterFilter{};
    if (scene_.water.empty()) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    const int n = layout.n;
    terrain::WaterInputs& in = water_inputs_;
    in.n = n;
    in.water = scene_.water;
    in.water_depth = scene_.water_depth;
    in.flow_dir = scene_.flow_dir;
    in.flow_accum = scene_.flow_accum;
    in.river = scene_.river;
    in.lake = scene_.lake;
    in.elevation = scene_.elevation;
    in.ground_type = scene_.ground.type;
    in.wind_toward = scene_.wind_toward;
    terrain::WaterBuild b;
    b.in = &in;
    b.relief = relief_;
    b.detail = s != 0;
    std::vector<std::int64_t> measured;
    if (s != 0) {
        b.grid.v = n * (16 / s);
        b.grid.s_mm = 1000 * static_cast<std::int64_t>(s);
        b.grid.origin_mm = -8000 * static_cast<std::int64_t>(n);
        const terrain::DetailPlan* plan = scene_.plan.get();
        b.field = [plan](int x, int y) { return terrain::field_mm(*plan, x, y); };
        // 3.5's S_meas per node: pure, so measured on worker threads.
        const terrain::RiverNet pre = terrain::water_net_only(in, terrain::build_lakes(in), b.grid.s_mm, true);
        const std::vector<terrain::LevelNode> nodes = terrain::level_nodes(pre);
        measured.assign(nodes.size(), 0);
        if (!nodes.empty()) {
            MeasureJob job{&nodes, &measured, &b.grid, &b.field, 64};
            const auto tasks = static_cast<int>((nodes.size() + job.per - 1) / job.per);
            if (detail_threads_ == 0) {
                for (int t = 0; t < tasks; ++t) {
                    measure_task(&job, static_cast<uint32_t>(t));
                }
            } else {
                godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
                const int64_t id = pool->add_native_group_task(&measure_task, &job, tasks, detail_threads_, true, "water levels");
                pool->wait_for_group_task_completion(id);
            }
        }
        b.measured = &measured;
    } else {
        b.grid.v = n;
        b.grid.s_mm = 16000;
        b.grid.origin_mm = -8000 * static_cast<std::int64_t>(n);
        const std::span<const std::int16_t> e = scene_.elevation;
        b.field = [e, n](int x, int y) {
            return 100 * static_cast<std::int64_t>(e[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)]);
        };
    }
    water_ = terrain::build_water_model(b);
    if (water_new_ && s != 0) {
        scene_.plan->water = &water_;  // the bands carve and paint
    }
    water_filter_ = terrain::WaterFilter{&water_, &scene_.field};
    water_usec_ = now_usec() - t0;
    godot::UtilityFunctions::print("TerrainPreview: water: threshold T ", static_cast<int64_t>(water_.net.threshold),
                                   " cells (W81), pieces ", static_cast<int64_t>(water_.net.pieces.size()), ", channel ",
                                   static_cast<int64_t>(water_.net.channel_count()), ", level nodes ",
                                   static_cast<int64_t>(measured.size()), ", lakes ",
                                   static_cast<int64_t>(water_.lakes.lakes.size()), ", wind ",
                                   scene_.wind_toward ? godot::String::num_int64(*scene_.wind_toward) : godot::String("assumed"),
                                   "; model ", godot::String::num(static_cast<double>(water_usec_) / 1000.0, 1), " ms");
}

void TerrainPreview::water_surface_close() {
    if (inland_water_ != nullptr) {
        inland_water_->queue_free();
        inland_water_ = nullptr;
    }
}

void TerrainPreview::water_surface_open() {
    water_surface_close();
    if (!water_new_ || water_.grid.v == 0) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    inland_water_ = memnew(godot::Node3D);
    inland_water_->set_name("InlandWater");
    add_child(inland_water_);
    godot::Ref<godot::StandardMaterial3D> material;
    material.instantiate();
    material->set_flag(godot::BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
    material->set_flag(godot::BaseMaterial3D::FLAG_SRGB_VERTEX_COLOR, true);
    material->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA);
    material->set_roughness(0.1f);
    material->set_cull_mode(godot::BaseMaterial3D::CULL_DISABLED);
    const terrain::DetailPlan* plan = scene_.plan.get();
    const int n = water_.n;
    const std::span<const std::int16_t> e = scene_.elevation;
    const bool detail = scene_.detail_spacing != 0;
    const terrain::FieldMm uncarved = [plan, detail, e, n](int x, int y) -> std::int64_t {
        if (detail) {
            return terrain::field_mm(*plan, x, y);
        }
        return 100 * static_cast<std::int64_t>(e[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)]);
    };
    const int tiles = terrain::surface_tiles(water_);
    std::size_t vertices = 0;
    std::size_t ribbon_vertices = 0;
    for (int tz = 0; tz < tiles; ++tz) {
        for (int tx = 0; tx < tiles; ++tx) {
            const terrain::WaterMeshData d = terrain::inland_tile(water_, uncarved, tx, tz, 0);
            if (!d.indices.empty()) {
                auto* node = memnew(godot::MeshInstance3D);
                godot::Ref<godot::ArrayMesh> mesh = to_mesh(d, false);
                mesh->surface_set_material(0, material);
                node->set_mesh(mesh);
                node->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
                inland_water_->add_child(node);
                vertices += d.vertex_count();
            }
            if (!detail) {
                continue;
            }
            for (int band = 0; band < 3; ++band) {
                const terrain::WaterMeshData r = terrain::ribbon_tile(water_, scene_.field, tx, tz, band, 0);
                if (r.indices.empty()) {
                    continue;
                }
                auto* node = memnew(godot::MeshInstance3D);
                godot::Ref<godot::ArrayMesh> mesh = to_mesh(r, true);
                mesh->surface_set_material(0, material);
                node->set_mesh(mesh);
                node->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
                node->set_visibility_range_end(terrain::ribbon_band_range(band, false));
                inland_water_->add_child(node);
                ribbon_vertices += r.vertex_count();
            }
        }
    }
    godot::UtilityFunctions::print("TerrainPreview: water (interim surface): inland vertices ", static_cast<int64_t>(vertices),
                                   ", ribbon vertices ", static_cast<int64_t>(ribbon_vertices), "; ",
                                   godot::String::num(static_cast<double>(now_usec() - t0) / 1000.0, 1), " ms");
}

void TerrainPreview::water_place_start(float& x, float& z, float& heading, bool& found) {
    found = false;
    if (!at_water_) {
        return;
    }
    const std::optional<terrain::WaterPlace> p =
        water_.grid.v == 0 ? std::nullopt : terrain::at_water_place(*at_water_, water_inputs_, water_);
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::at_water_line(*at_water_, p)));
    if (p) {
        x = p->cam_x;
        z = p->cam_z;
        heading = p->heading_deg;
        found = true;
    }
}

std::optional<float> TerrainPreview::water_level_at(float X, float Z) const {
    if (!water_new_ || water_.grid.v == 0) {
        return std::nullopt;
    }
    return water_.water_level(scene_.field, X, Z);
}

float TerrainPreview::floor_ground(float X, float Z) const {
    return terrain::fly_floor_ground(terrain::ground_top(scene_.field, X, Z), water_level_at(X, Z), terrain::GROUND_MARGIN);
}

double TerrainPreview::wade_ground(double X, double Z) const {
    const auto x = static_cast<float>(X);
    const auto z = static_cast<float>(Z);
    return static_cast<double>(terrain::wade_support(terrain::ground_drawn(scene_.field, x, z), water_level_at(x, z)));
}

}  // namespace unmapped
