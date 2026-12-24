// V3D-12 water, the scene side: options, the water model's build before the
// detail bands (levels measured on worker threads), the camera floors,
// --at-water (part 1); the shader of spec 5 on the sea plane, the inland
// meshes (LOD 0 and 1) and the ribbons, the level values of 6.2, key O and
// the bench line (part 2).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/xr_camera3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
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

godot::Vector3 rgb_vec(std::uint32_t rgb) {
    return godot::Vector3(static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
                          static_cast<float>(rgb & 0xFF) / 255.0f);
}

// One surface of 3.7 / 3.8 vertex data: positions, an up normal, COLOR.a,
// CUSTOM0 (RGBA float) and, for ribbons, UV and UV2.
godot::Ref<godot::ArrayMesh> to_mesh(const terrain::WaterMeshData& d) {
    const std::size_t count = d.vertex_count();
    const auto n = static_cast<int64_t>(count);
    godot::PackedVector3Array vertices;
    godot::PackedVector3Array normals;
    godot::PackedColorArray colours;
    godot::PackedFloat32Array custom;
    godot::PackedInt32Array indices;
    vertices.resize(n);
    normals.resize(n);
    colours.resize(n);
    custom.resize(4 * n);
    indices.resize(static_cast<int64_t>(d.indices.size()));
    godot::Vector3* vp = vertices.ptrw();
    godot::Vector3* np = normals.ptrw();
    godot::Color* cp = colours.ptrw();
    float* up = custom.ptrw();
    for (std::size_t k = 0; k < count; ++k) {
        vp[k] = godot::Vector3(d.positions[3 * k], d.positions[3 * k + 1], d.positions[3 * k + 2]);
        np[k] = godot::Vector3(0.0f, 1.0f, 0.0f);
        // r6: COLOR.r the white share q, COLOR.g a ribbon's soft edge.
        // r9: COLOR.b the rim foam (the white sheet).
        cp[k] = godot::Color(k < d.white.size() ? d.white[k] : 0.0f, k < d.edge.size() ? d.edge[k] : 0.0f, k < d.rim.size() ? d.rim[k] : 0.0f,
                             d.alpha[k]);
    }
    std::copy(d.custom0.begin(), d.custom0.end(), up);
    int32_t* ip = indices.ptrw();
    for (std::size_t k = 0; k < d.indices.size(); ++k) {
        ip[k] = static_cast<int32_t>(d.indices[k]);
    }
    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
    arrays[godot::Mesh::ARRAY_NORMAL] = normals;
    arrays[godot::Mesh::ARRAY_COLOR] = colours;
    arrays[godot::Mesh::ARRAY_CUSTOM0] = custom;
    godot::PackedFloat32Array custom1;
    const bool has_c1 = d.custom1.size() == 4 * count && count > 0;
    if (has_c1) {
        custom1.resize(4 * n);
        std::copy(d.custom1.begin(), d.custom1.end(), custom1.ptrw());
        arrays[godot::Mesh::ARRAY_CUSTOM1] = custom1;
    }
    if (d.uv.size() == 2 * count && d.uv2.size() == 2 * count) {
        godot::PackedVector2Array uv;
        godot::PackedVector2Array uv2;
        uv.resize(n);
        uv2.resize(n);
        godot::Vector2* a = uv.ptrw();
        godot::Vector2* b = uv2.ptrw();
        for (std::size_t k = 0; k < count; ++k) {
            a[k] = godot::Vector2(d.uv[2 * k], d.uv[2 * k + 1]);
            b[k] = godot::Vector2(d.uv2[2 * k], d.uv2[2 * k + 1]);
        }
        arrays[godot::Mesh::ARRAY_TEX_UV] = uv;
        arrays[godot::Mesh::ARRAY_TEX_UV2] = uv2;
    }
    arrays[godot::Mesh::ARRAY_INDEX] = indices;
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    auto flags = static_cast<int64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << static_cast<int64_t>(godot::Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT);
    if (has_c1) {
        flags |= static_cast<int64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << static_cast<int64_t>(godot::Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT);
    }
    mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays, godot::TypedArray<godot::Array>(), godot::Dictionary(),
                                  godot::BitField<godot::Mesh::ArrayFormat>(flags));
    return mesh;
}

// The surface data of one 512 m tile, built on a worker thread.
struct TileWork {
    terrain::WaterMeshData inland[2];            // LOD 0, 1
    terrain::WaterMeshData ribbon[3];            // per band, LOD 0 then LOD 1 vertices
    std::vector<terrain::WaterStone> stones;     // r6.4: the channel stones of the tile's pieces
    std::array<std::vector<std::array<std::uint32_t, 2>>, 3> piece_counts;  // per band and piece: LOD 0, LOD 1 vertices
};

struct SurfaceJob {
    const terrain::WaterModel* model = nullptr;
    const terrain::GroundField* field = nullptr;
    const terrain::FieldMm* uncarved = nullptr;
    const std::vector<std::vector<std::uint32_t>>* buckets = nullptr;
    const std::vector<std::vector<std::uint32_t>>* channels = nullptr;  // r6.4
    std::vector<TileWork>* out = nullptr;
    int tiles = 0;
    bool ribbons = false;
};

void surface_task(void* user, uint32_t index) {
    const auto* job = static_cast<const SurfaceJob*>(user);
    const int tx = static_cast<int>(index) % job->tiles;
    const int tz = static_cast<int>(index) / job->tiles;
    TileWork& w = (*job->out)[index];
    w.inland[0] = terrain::inland_tile(*job->model, *job->uncarved, tx, tz, 0);
    w.inland[1] = terrain::inland_tile(*job->model, *job->uncarved, tx, tz, 1);
    if (!job->ribbons) {
        return;
    }
    if (job->channels != nullptr) {
        terrain::channel_stones(*job->model, *job->field, (*job->channels)[index], w.stones);
    }
    for (int band = 0; band < 3; ++band) {
        const std::vector<std::uint32_t>& ids = (*job->buckets)[static_cast<std::size_t>(index) * 3 + static_cast<std::size_t>(band)];
        auto& counts = w.piece_counts[static_cast<std::size_t>(band)];
        counts.assign(ids.size(), {0u, 0u});
        terrain::WaterMeshData& d = w.ribbon[band];
        for (int lod = 0; lod < 2; ++lod) {
            for (std::size_t i = 0; i < ids.size(); ++i) {
                const std::size_t before = d.vertex_count();
                terrain::ribbon_mesh(*job->model, *job->field, std::span<const std::uint32_t>(&ids[i], 1), lod, d);
                counts[i][static_cast<std::size_t>(lod)] = static_cast<std::uint32_t>(d.vertex_count() - before);
            }
        }
    }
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
        } else {
            qover_.water_fade = static_cast<int>(std::lround(*water_fade_));  // 6.2
        }
    } else {
        water_glint_soft_ = terrain::parse_water_glint_soft(v);
        if (!water_glint_soft_) {
            refuse(to_godot(terrain::water_glint_refusal(v)));
        } else {
            qover_.water_glint_soft = *water_glint_soft_;  // 6.2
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
    b.seed = scene_.seed;  // r6.4: the stones
    // Engineer's aid (r19): UNMAPPED_WATER_R18=1 builds the water without r19's pools on the drawn ground and canyon ends.
    b.shore_r19 = godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_R18") != "1";
    // Engineer's aid (r20): UNMAPPED_WATER_R19=1 builds the water without r20's streams on the valley's low line.
    b.valley_r20 = b.shore_r19 && godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_R19") != "1";
    // Engineer's aid (r21): UNMAPPED_WATER_R20=1 builds the water without r21's wide beds (and the sheet's clip).
    b.bed_r21 = b.valley_r20 && godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_R20") != "1";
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
            return terrain::relief_mm(e[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)]);
        };
    }
    water_ = terrain::build_water_model(b);
    if (water_new_ && s != 0) {
        scene_.plan->water = &water_;  // the bands carve and paint
        carve_usec_.store(0);
        scene_.plan->carve_usec = &carve_usec_;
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
    {
        // Engineer's aid (r21): the model's phases.
        godot::String ph = "TerrainPreview: water: model phases";
        for (const auto& [name, us] : water_.phase_us) {
            ph += godot::String(" ") + name + " " + godot::String::num(static_cast<double>(us) / 1000.0, 1);
        }
        godot::UtilityFunctions::print(ph);
    }
    {
        // r3 C: the pools of the ribbons, and where the deepest is (cell).
        std::string line = "water: pools " + std::to_string(water_.pools) + " (" + std::to_string(water_.pool_vertices) +
                            " vertices), hollows past the cap " + std::to_string(water_.hollows_cut) + " (" + std::to_string(water_.hollows_capped_pool) +
                           " with a pool under the cap; deepest cut " +
                           terrain::one_decimal(static_cast<double>(water_.cut_depth_max_mm) / 1000.0) + " m), hollows with a shallow 2D pool " +
                           std::to_string(water_.hollows_shallow);
        if (water_.deepest_pool) {
            const int cx = static_cast<int>(terrain::fdiv(water_.deepest_pool->x + 8000 * static_cast<std::int64_t>(n), 16000));
            const int cy = static_cast<int>(terrain::fdiv(water_.deepest_pool->z + 8000 * static_cast<std::int64_t>(n), 16000));
            // r20: the deepest pool as drawn (after r19's re-levelling), and the deepest flood before carving.
            line += "; deepest pool as drawn " + terrain::one_decimal(static_cast<double>(water_.deepest_pool_mm) / 1000.0) + " m at cell (" +
                    std::to_string(cx) + ", " + std::to_string(cy) + "), X " +
                    terrain::one_decimal(static_cast<double>(water_.deepest_pool->x) / 1000.0) + " Z " +
                    terrain::one_decimal(static_cast<double>(water_.deepest_pool->z) / 1000.0) + " (deepest flood before carving " +
                    terrain::one_decimal(static_cast<double>(water_.deepest_flood_mm) / 1000.0) + " m)";
        }
        godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
    }
    if (!water_.rl_white.empty() || !water_.piece_white_in.empty()) {
        // r6 (6.1): how much of the streams is white, and the whitest channel (riffles).
        std::int64_t white = 0;
        for (const float q : water_.rl_white) {
            white += q >= terrain::DRAPE_FULL_Q ? 1 : 0;
        }
        float best = 0.0f;
        std::int64_t best_cell = -1;
        std::int64_t riffles = 0;
        for (std::size_t i = 0; i < water_.piece_white_in.size(); ++i) {
            const float q = std::max(water_.piece_white_in[i], water_.piece_white_out[i]);
            riffles += q >= 0.1f ? 1 : 0;
            if (q > best) {
                best = q;
                best_cell = static_cast<std::int64_t>(water_.net.pieces[i].cell);
            }
        }
        std::string line = "water: white: stream sections with q >= 0.5 " + std::to_string(white) + " of " + std::to_string(water_.rl_white.size()) +
                           " (" + std::to_string(water_.drape_cut) + " cut where the ground rises), channel pieces with riffles (q >= 0.1) " +
                           std::to_string(riffles);
        if (best_cell >= 0) {
            line += "; whitest channel q " + terrain::one_decimal(static_cast<double>(best) * 10.0) + "/10 at cell (" +
                    std::to_string(best_cell % n) + ", " + std::to_string(best_cell / n) + ")";
        }
        godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
    }
}

void TerrainPreview::water_surface_close() {
    if (inland_water_ != nullptr) {
        inland_water_->queue_free();
        inland_water_ = nullptr;
    }
    ribbon_nodes_.clear();
    ribbon_draws_.clear();
    stone_nodes_.clear();
    stone_mats_.clear();
    water_stones_.clear();
    white_secs_.clear();
    stone_index_ = terrain::StoneIndex{};
    stone_scale_ = 1.0f;
    water_filter_.stones = nullptr;
    water_counts_ = WaterCounts{};
}

void TerrainPreview::water_make_materials() {
    // 5.1: one shader for the sea plane, the inland meshes and the ribbons.
    if (water_mat_.is_valid()) {
        water_apply_quality();
        return;
    }
    godot::Ref<godot::Shader> shader;
    shader.instantiate();
    {
        // Engineer's aid (V3D-14 4): UNMAPPED_WATER_SUB=<file> of lines
        // "old=>new" substitutes text in the water shader (for measuring a part's cost).
        godot::String code = to_godot(terrain::water_shader_code());
        if (const godot::String file = godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_SUB"); !file.is_empty()) {
            const godot::String sub = godot::FileAccess::get_file_as_string(file);
            for (const godot::String& pair : sub.split("\n", false)) {
                const godot::PackedStringArray kv = pair.split("=>");
                if (kv.size() == 2) {
                    godot::UtilityFunctions::print("TerrainPreview: water shader substitution ", kv[0], " (", code.count(kv[0]), " found)");
                    code = code.replace(kv[0], kv[1]);
                }
            }
        }
        shader->set_code(code);
    }
    if (!water_normal_.is_valid()) {
        const std::vector<std::uint8_t> bytes = terrain::water_normal_texture();
        godot::PackedByteArray data;
        data.resize(static_cast<int64_t>(bytes.size()));
        std::copy(bytes.begin(), bytes.end(), data.ptrw());
        godot::Ref<godot::Image> image =
            godot::Image::create_from_data(terrain::WATER_NORMAL_SIZE, terrain::WATER_NORMAL_SIZE, false, godot::Image::FORMAT_RGBA8, data);
        image->generate_mipmaps();
        water_normal_ = godot::ImageTexture::create_from_image(image);
    }
    if (!water_foam_.is_valid()) {
        // r6 (6.3): the foam texture.
        const std::vector<std::uint8_t> bytes = terrain::water_foam_texture();
        godot::PackedByteArray data;
        data.resize(static_cast<int64_t>(bytes.size()));
        std::copy(bytes.begin(), bytes.end(), data.ptrw());
        godot::Ref<godot::Image> image =
            godot::Image::create_from_data(terrain::WATER_FOAM_SIZE, terrain::WATER_FOAM_SIZE, false, godot::Image::FORMAT_R8, data);
        image->generate_mipmaps();
        water_foam_ = godot::ImageTexture::create_from_image(image);
    }
    for (godot::Ref<godot::ShaderMaterial>* m : {&water_mat_, &sea_mat_}) {
        m->instantiate();
        (*m)->set_shader(shader);
        (*m)->set_shader_parameter("normal_tex", water_normal_);
        (*m)->set_shader_parameter("foam_tex", water_foam_);
    }
    sea_mat_->set_shader_parameter("sea", true);
    // r3 D: the sea is drawn before the inland water, so at a mouth the river
    // composes over it.
    sea_mat_->set_render_priority(-1);
    water_apply_quality();
}

void TerrainPreview::water_apply_quality() {
    // 5.2's colours, the wind, the level values of 6.2 and the ribbons' ranges.
    if (!water_mat_.is_valid()) {
        return;
    }
    const terrain::QualitySettings q = quality_in_force();
    const terrain::WaterQuality wq = terrain::water_quality(q.water_fade, q.water_glint_soft);
    const std::array<float, 2> wind = terrain::wind_vector(water_.wind);
    const bool vr = quality_ == terrain::Quality::vr;
    for (godot::Ref<godot::ShaderMaterial>* m : {&water_mat_, &sea_mat_}) {
        (*m)->set_shader_parameter("sea_shallow", rgb_vec(terrain::WATER_COLOURS[0].shallow));
        (*m)->set_shader_parameter("sea_deep", rgb_vec(scene_.sea_rgb));
        (*m)->set_shader_parameter("lake_shallow", rgb_vec(terrain::WATER_COLOURS[1].shallow));
        (*m)->set_shader_parameter("lake_deep", rgb_vec(terrain::WATER_COLOURS[1].deep));
        (*m)->set_shader_parameter("river_shallow", rgb_vec(terrain::WATER_COLOURS[2].shallow));
        (*m)->set_shader_parameter("river_deep", rgb_vec(terrain::WATER_COLOURS[2].deep));
        (*m)->set_shader_parameter("stained_shallow", rgb_vec(terrain::WATER_COLOURS[3].shallow));
        (*m)->set_shader_parameter("stained_deep", rgb_vec(terrain::WATER_COLOURS[3].deep));
        (*m)->set_shader_parameter("wind", godot::Vector2(wind[0], wind[1]));
        (*m)->set_shader_parameter("fade_end", wq.fade_end);
        (*m)->set_shader_parameter("rough_floor", wq.rough_floor);
        (*m)->set_shader_parameter("time_fixed", water_time_ ? *water_time_ : -1.0f);
        (*m)->set_shader_parameter("ribbon_lod0", terrain::RIBBON_LOD0_M);
        (*m)->set_shader_parameter("ground_spacing", scene_.field.layout.spacing > 0.0f ? scene_.field.layout.spacing : 16.0f);
    }
    for (const RibbonNode& r : ribbon_nodes_) {
        r.node->set_visibility_range_end(terrain::ribbon_band_range(r.band, vr));
    }
    // r6.4: stones within 150 m at vr, 300 m at flat: per stone in the rock
    // shader (lod_out, which the shader scales by the LOD scale), per 512 m
    // tile by the node's range (the tile's half diagonal beyond it).
    const float range = vr ? terrain::STONE_RANGE_VR_M : terrain::STONE_RANGE_FLAT_M;
    for (const godot::Ref<godot::ShaderMaterial>& m : stone_mats_) {
        m->set_shader_parameter("lod_out", range / std::max(0.05f, lod_scale()));
    }
    for (const StoneNode& sn : stone_nodes_) {
        if ((look15_ & terrain::LOOK15_WHITEWATER) != 0) {
            sn.node->set_visibility_range_end(range + 0.7072f * static_cast<float>(terrain::SURFACE_TILE_M));
        } else {
            sn.node->set_visibility_range_end(terrain::stone_node_range(range, lod_scale(), terrain::LOD_SPREAD, terrain::LOD_SOFT, sn.reach));
        }
    }
}

void TerrainPreview::water_surface_open() {
    water_surface_close();
    if (!water_new_ || water_.grid.v == 0) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    water_make_materials();
    murk_tex_.unref();  // V3D-14 r7: the grid of this world
    murk_on_set_ = -1;
    water_set_corruption();
    inland_water_ = memnew(godot::Node3D);
    inland_water_->set_name("InlandWater");
    add_child(inland_water_);
    const terrain::DetailPlan* plan = scene_.plan.get();
    const int n = water_.n;
    const std::span<const std::int16_t> e = scene_.elevation;
    const bool detail = scene_.detail_spacing != 0;
    const terrain::FieldMm uncarved = [plan, detail, e, n](int x, int y) -> std::int64_t {
        if (detail) {
            return terrain::field_mm(*plan, x, y);
        }
        return terrain::relief_mm(e[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)]);
    };
    {
        // r3 A: the sea's thickness (and D: its weight under inland water) from data.
        const terrain::SeaTexture st = terrain::sea_texture(water_, uncarved, scene_.field);
        if (st.size > 0) {
            godot::PackedByteArray bytes;
            bytes.resize(static_cast<int64_t>(st.rg.size()));
            std::copy(st.rg.begin(), st.rg.end(), bytes.ptrw());
            godot::Ref<godot::Image> image = godot::Image::create_from_data(st.size, st.size, false, godot::Image::FORMAT_RG8, bytes);
            image->generate_mipmaps();
            sea_tex_ = godot::ImageTexture::create_from_image(image);
            const float side = static_cast<float>(st.size * st.step) * scene_.field.layout.spacing;
            // Texel centres on the vertices: the texture spans one step past the last.
            const float half_step = 0.5f * static_cast<float>(st.step) * scene_.field.layout.spacing;
            sea_mat_->set_shader_parameter("sea_tex", sea_tex_);
            sea_mat_->set_shader_parameter("sea_rect", godot::Vector4(scene_.field.layout.origin - half_step, scene_.field.layout.origin - half_step,
                                                                       1.0f / side, 1.0f / side));
            sea_mat_->set_shader_parameter("sea_depth_max", terrain::SEA_DEPTH_MAX_M);
        }
    }
    {
        // r4 (finding 2): the drawn ground under the inland water, per pixel.
        const terrain::GroundAtlas ga = terrain::ground_atlas(water_, scene_.field);
        if (ga.tiles > 0) {
            auto image_of = [](const std::vector<float>& v, int w, int h) {
                godot::PackedByteArray bytes;
                bytes.resize(static_cast<int64_t>(v.size() * sizeof(float)));
                std::memcpy(bytes.ptrw(), v.data(), v.size() * sizeof(float));
                return godot::ImageTexture::create_from_image(godot::Image::create_from_data(w, h, false, godot::Image::FORMAT_RF, bytes));
            };
            gnd_index_tex_ = image_of(ga.index, ga.tiles, ga.tiles);
            gnd_atlas_tex_ = image_of(ga.atlas, ga.width(), ga.height());
            water_mat_->set_shader_parameter("gnd_index", gnd_index_tex_);
            water_mat_->set_shader_parameter("gnd_atlas", gnd_atlas_tex_);
            water_mat_->set_shader_parameter("gnd_grid", godot::Vector4(scene_.field.layout.origin, scene_.field.layout.spacing,
                                                                         static_cast<float>(ga.per), static_cast<float>(ga.cols)));
            water_mat_->set_shader_parameter("gnd_tiles", static_cast<float>(ga.tiles));
            water_counts_.atlas_tiles = static_cast<std::uint64_t>(std::count_if(ga.index.begin(), ga.index.end(), [](float f) { return f > 0.0f; }));
        }
    }
    const int tiles = terrain::surface_tiles(water_);
    const std::vector<std::vector<std::uint32_t>> buckets = detail ? terrain::ribbon_buckets(water_) : std::vector<std::vector<std::uint32_t>>();
    const std::vector<std::vector<std::uint32_t>> chans = detail ? terrain::channel_buckets(water_) : std::vector<std::vector<std::uint32_t>>();
    std::vector<TileWork> work(static_cast<std::size_t>(tiles) * static_cast<std::size_t>(tiles));
    SurfaceJob job{&water_, &scene_.field, &uncarved, &buckets, detail ? &chans : nullptr, &work, tiles, detail};
    if (detail_threads_ == 0) {
        for (std::size_t t = 0; t < work.size(); ++t) {
            surface_task(&job, static_cast<uint32_t>(t));
        }
    } else {
        godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
        const int64_t id = pool->add_native_group_task(&surface_task, &job, static_cast<int>(work.size()), detail_threads_, true, "water surfaces");
        pool->wait_for_group_task_completion(id);
    }
    const std::uint64_t t1 = now_usec();
    const bool vr = quality_ == terrain::Quality::vr;
    const float tile_m = static_cast<float>(terrain::SURFACE_TILE_M);
    const float origin = static_cast<float>(water_.grid.origin_mm) / 1000.0f;
    auto add_node = [this](const terrain::WaterMeshData& d, const godot::String& name) {
        auto* node = memnew(godot::MeshInstance3D);
        node->set_name(name);  // unique: Godot's own renaming of siblings is slow
        godot::Ref<godot::ArrayMesh> mesh = to_mesh(d);
        mesh->surface_set_material(0, water_mat_);
        node->set_mesh(mesh);
        node->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        inland_water_->add_child(node);
        water_counts_.vertices += d.vertex_count();
        water_counts_.triangles += d.indices.size() / 3;
        return node;
    };
    {
        // V3D-12 r22: channel edges faded out over open water (the measure).
        std::int64_t open = 0, bed = 0;
        float ox = 0.0f, oz = 0.0f;
        for (const TileWork& w : work) {
            if (open == 0 && w.inland[0].open_edges > 0) {
                ox = w.inland[0].open_edge_x;
                oz = w.inland[0].open_edge_z;
            }
            open += w.inland[0].open_edges;
            bed += w.inland[0].open_edges_bed;
        }
        water_open_edges_ = open;
        godot::UtilityFunctions::print("TerrainPreview: water: r22 channel edge vertices faded over open water (over ", godot::String::num(static_cast<double>(terrain::OPEN_EDGE_M), 2),
                                       " m deep) ", open, ", of them in the bed ", bed, open > 0 ? godot::String(", first at X ") + godot::String::num(static_cast<double>(ox), 1) + " Z " + godot::String::num(static_cast<double>(oz), 1) : godot::String(),
                                       "; channel joints where the stained flag changes ", water_model().stain_switches, " (largest step of the stained share at a main-stem joint ",
                                       godot::String::num(static_cast<double>(water_model().stain_joint_step), 3), ")");
    }
    for (std::size_t t = 0; t < work.size(); ++t) {
        TileWork& w = work[t];
        for (int lod = 0; lod < 2; ++lod) {
            if (w.inland[lod].indices.empty()) {
                continue;
            }
            godot::MeshInstance3D* node = add_node(w.inland[lod], godot::String(lod == 0 ? "Inland0_" : "Inland1_") + godot::String::num_int64(static_cast<int64_t>(t)));
            // 3.7: LOD 1 beyond 1,200 m, 50 m margin.
            if (lod == 0) {
                node->set_visibility_range_end(terrain::INLAND_LOD1_FROM_M);
                node->set_visibility_range_end_margin(50.0f);
            } else {
                node->set_visibility_range_begin(terrain::INLAND_LOD1_FROM_M);
                node->set_visibility_range_begin_margin(50.0f);
            }
            ++water_counts_.inland_nodes;
        }
        const float cx = origin + (static_cast<float>(t % static_cast<std::size_t>(tiles)) + 0.5f) * tile_m;
        const float cz = origin + (static_cast<float>(t / static_cast<std::size_t>(tiles)) + 0.5f) * tile_m;
        for (int band = 0; band < 3; ++band) {
            const terrain::WaterMeshData& r = w.ribbon[band];
            const std::vector<std::uint32_t>& ids = detail ? buckets[t * 3 + static_cast<std::size_t>(band)] : std::vector<std::uint32_t>();
            for (std::size_t i = 0; i < ids.size(); ++i) {
                const terrain::Piece& p = water_.net.pieces[ids[i]];
                const auto& c = w.piece_counts[static_cast<std::size_t>(band)][i];
                ribbon_draws_.push_back(RibbonDraw{static_cast<float>(p.p[2].x) / 1000.0f, static_cast<float>(p.p[2].z) / 1000.0f, band, c[0], c[1], cx, cz});
            }
            if (r.indices.empty()) {
                continue;
            }
            godot::MeshInstance3D* node = add_node(r, "Ribbons_" + godot::String::num_int64(static_cast<int64_t>(t)) + "_" + godot::String::num_int64(band));
            // 3.8 rule 6: the band's range; LOD 0 or 1 per piece in the shader.
            node->set_visibility_range_end(terrain::ribbon_band_range(band, vr));
            node->set_visibility_range_end_margin(50.0f);
            ribbon_nodes_.push_back(RibbonNode{node, band});
            water_counts_.ribbon_vertices += r.vertex_count();
            ++water_counts_.ribbon_nodes;
        }
    }
    if (detail) {
        // r21 (r18 B's measure): ribbon sides over the drawn ground.
        terrain::RibbonSideStats rss;
        for (const TileWork& w : work) {
            for (int band = 0; band < 3; ++band) {
                terrain::ribbon_side_stats(w.ribbon[band], scene_.field, rss);
            }
        }
        godot::UtilityFunctions::print("TerrainPreview: water: r21 ribbon sides with the soft edge 2 m out or more ", rss.sides, ", the +-hw vertex over the drawn ground by more than 0.2 m ", rss.over20,
                                       ", 0.4 m ", rss.over40, "; over the land past the soft edge by more than 0.2 m ", rss.stand20, ", 0.4 m ", rss.stand40,
                                       "; wide white sections in a carved bed ", water_.wide_beds, " (shallower on a steep fall ", water_.wide_beds_shallow, ")");
    }
    if (detail) {
        // r6.4: every stone along water (the ribbons' and channels' from the
        // tiles, the pools', the springs'), under the cap, then drawn.
        std::vector<terrain::WaterStone> stones = terrain::spring_stones(water_, scene_.field, scene_.seed);
        water_counts_.spring_stones = stones.size();
        for (TileWork& w : work) {
            for (int band = 0; band < 3; ++band) {
                stones.insert(stones.end(), w.ribbon[band].stones.begin(), w.ribbon[band].stones.end());
            }
            stones.insert(stones.end(), w.stones.begin(), w.stones.end());
        }
        terrain::pool_stones(water_, terrain::pool_shore(water_, scene_.field), scene_.field, stones);
        terrain::joint_stones(water_, scene_.field, stones);  // r14 (item 2b)
        // r9: the white sheet, from every tile's white sections (strips 1 m
        // or wider at LOD 0), with foam round the stones in the stream.
        for (TileWork& w : work) {
            for (int band = 0; band < 3; ++band) {
                white_secs_.insert(white_secs_.end(), w.ribbon[band].white_secs.begin(), w.ribbon[band].white_secs.end());
            }
        }
        water_counts_.sheet_sections = white_secs_.size();
        terrain::white_sheet_levels(scene_.field, white_secs_);  // r12: the level of each section, smoothed along the path
        const std::vector<std::vector<std::uint32_t>> sb = terrain::white_sheet_buckets(white_secs_, origin, tiles);
        // Engineer's aid (r15): UNMAPPED_SPOTS=1 lists the dropped tributaries'
        // joins and the white joints with the other water there.
        if (godot::OS::get_singleton()->get_environment("UNMAPPED_SPOTS") == "1") {
            for (const auto& d : water_.drop_spots) {
                godot::UtilityFunctions::print("SPOT drop ", godot::String::num(static_cast<double>(d[0]), 1), " ", godot::String::num(static_cast<double>(d[1]), 1));
            }
            for (const auto& j : water_.white_joints) {
                const terrain::WaterModel::Cover wc = water_.water_cover(scene_.field, j.x, j.z);
                godot::UtilityFunctions::print("SPOT joint ", godot::String::num(static_cast<double>(j.x), 1), " ", godot::String::num(static_cast<double>(j.z), 1), " q ", godot::String::num(static_cast<double>(j.q), 2), " half ",
                                               godot::String::num(static_cast<double>(j.half), 2), " level ", wc.level ? godot::String::num(static_cast<double>(*wc.level), 2) : godot::String("-"), " ground ",
                                               godot::String::num(static_cast<double>(terrain::ground_drawn(scene_.field, j.x, j.z)), 2));
            }
        }
        // Engineer's aid (r15): UNMAPPED_SHEET_PROBE="x z r" prints the white
        // sheet's sections within r m of (x, z) with the other water there.
        if (const godot::String sp = godot::OS::get_singleton()->get_environment("UNMAPPED_SHEET_PROBE"); !sp.is_empty()) {
            const godot::PackedStringArray w = sp.split(" ", false);
            if (w.size() >= 3) {
                const double px = w[0].to_float(), pz = w[1].to_float(), pr = w[2].to_float();
                for (std::size_t k = 0; k < white_secs_.size(); ++k) {
                    const terrain::WhiteSec& S = white_secs_[k];
                    if (std::hypot(static_cast<double>(S.x) - px, static_cast<double>(S.z) - pz) > pr) {
                        continue;
                    }
                    const terrain::WaterModel::Cover wc = water_.water_cover(scene_.field, S.x, S.z);
                    godot::UtilityFunctions::print("SPROBE ", static_cast<int64_t>(k), " piece ", static_cast<int64_t>(S.piece), " brk ", S.brk ? 1 : 0, " at ",
                                                   godot::String::num(static_cast<double>(S.x), 1), " ", godot::String::num(static_cast<double>(S.z), 1), " hw ", godot::String::num(static_cast<double>(S.hl), 2), " ",
                                                   godot::String::num(static_cast<double>(S.hr), 2), " q ", godot::String::num(static_cast<double>(S.q), 2), " w ", godot::String::num(static_cast<double>(S.w), 2), " lv ",
                                                   godot::String::num(static_cast<double>(S.lv), 2), " ground ", godot::String::num(static_cast<double>(terrain::ground_drawn(scene_.field, S.x, S.z)), 2),
                                                   " other ", wc.level ? godot::String::num(static_cast<double>(*wc.level), 2) : godot::String("-"), " vis ", godot::String::num(static_cast<double>(wc.vis), 2), " sunk ", godot::String::num(static_cast<double>(S.sunk), 2), " surf ", godot::String::num(static_cast<double>(S.surf), 2));
                }
            }
        }
        // r15 (headset feedback 11, item 2): stones never float. r11 raised a
        // stream stone with the white water's fill of its V, so it hung in the
        // sheet over the bed (Paul's shot 2, eye at the waterline): every
        // stone now rests on the drawn ground (bedded by its sink), and the
        // sheet's foam round it (stone_rim) still marks it where it is covered.
        water_place_stones(std::move(stones));
        std::vector<terrain::WaterStone> in_stream;
        for (const terrain::WaterStone& st : water_stones_) {
            if (st.kind == terrain::StoneKind::stream) {
                in_stream.push_back(st);
            }
        }
        std::vector<std::vector<terrain::WaterStone>> stone_bins(sb.size());
        for (const terrain::WaterStone& st : in_stream) {
            const auto stx = static_cast<std::int64_t>(std::floor((st.x - origin) / tile_m));
            const auto stz = static_cast<std::int64_t>(std::floor((st.z - origin) / tile_m));
            for (std::int64_t bz = stz - 1; bz <= stz + 1; ++bz) {
                for (std::int64_t bx = stx - 1; bx <= stx + 1; ++bx) {
                    if (bx >= 0 && bz >= 0 && bx < tiles && bz < tiles) {
                        stone_bins[static_cast<std::size_t>(bz * tiles + bx)].push_back(st);
                    }
                }
            }
        }
        std::vector<terrain::WaterMeshData> sheets(sb.size());
        struct SheetJob {
            const terrain::GroundField* field;
            const std::vector<terrain::WhiteSec>* secs;
            const std::vector<std::vector<std::uint32_t>>* buckets;
            const std::vector<std::vector<terrain::WaterStone>>* stones;
            std::vector<terrain::WaterMeshData>* out;
            int tiles;
            float origin;
        };
        SheetJob sj{&scene_.field, &white_secs_, &sb, &stone_bins, &sheets, tiles, origin};
        auto sheet_task = [](void* user, uint32_t index) {
            const auto* j = static_cast<const SheetJob*>(user);
            (*j->out)[index] = terrain::white_sheet_tile(*j->field, *j->secs, (*j->buckets)[index], (*j->stones)[index], static_cast<int>(index) % j->tiles,
                                                         static_cast<int>(index) / j->tiles, j->origin);
        };
        if (detail_threads_ == 0) {
            for (std::size_t t = 0; t < sheets.size(); ++t) {
                sheet_task(&sj, static_cast<uint32_t>(t));
            }
        } else {
            godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
            const int64_t id = pool->add_native_group_task(sheet_task, &sj, static_cast<int>(sheets.size()), detail_threads_, true, "white sheet");
            pool->wait_for_group_task_completion(id);
        }
        for (std::size_t t = 0; t < sheets.size(); ++t) {
            if (sheets[t].indices.empty()) {
                continue;
            }
            godot::MeshInstance3D* node = add_node(sheets[t], "Sheet_" + godot::String::num_int64(static_cast<int64_t>(t)));
            // r10 (item 1): the sheet lies on the ground, under every other
            // surface (it runs on under pools): drawn first of the water.
            node->set_sorting_offset(-10000.0f);
            node->set_visibility_range_end(terrain::RIBBON_LOD0_M + 0.7072f * tile_m);
            node->set_visibility_range_end_margin(50.0f);
            water_counts_.sheet_vertices += sheets[t].vertex_count();
            water_counts_.sheet_triangles += sheets[t].indices.size() / 3;
            ++water_counts_.sheet_nodes;
        }
    }
    // Engineer's aid (V3D-13 r19): UNMAPPED_WATER_ONLY="Inland Ribbons Sheet"
    // keeps only the water nodes whose names start with one of the words.
    if (const godot::String only = godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_ONLY"); !only.is_empty() && inland_water_ != nullptr) {
        const godot::PackedStringArray keep = only.split(" ", false);
        for (int64_t i = 0; i < inland_water_->get_child_count(); ++i) {
            auto* nd = godot::Object::cast_to<godot::Node3D>(inland_water_->get_child(static_cast<int32_t>(i)));
            bool k = false;
            for (int64_t j = 0; nd != nullptr && j < keep.size(); ++j) {
                k = k || godot::String(nd->get_name()).begins_with(keep[j]);
            }
            if (nd != nullptr && !k) {
                nd->set_visible(false);
            }
        }
    }
    if (sea_ != nullptr) {
        const godot::Ref<godot::ArrayMesh> sm = sea_->get_mesh();
        water_counts_.sea_triangles = sm.is_valid() && sm->get_surface_count() > 0
                                          ? static_cast<std::uint64_t>(sm->surface_get_array_index_len(0) / 3) : 2u;
    }
    water_counts_.mesh_usec = t1 - t0;
    water_counts_.ribbon_usec = now_usec() - t1;
    // Engineer's aid (r11): UNMAPPED_GROUND_PROBE="x0 z0 x1 z1 n" prints the
    // drawn ground along a line with the nearest ribbon and channel there.
    const godot::PackedStringArray gps = godot::OS::get_singleton()->get_environment("UNMAPPED_GROUND_PROBE").split(";", false);
    for (int64_t gi = 0; gi < gps.size(); ++gi) {
        const godot::PackedStringArray w = gps[gi].split(" ", false);
        if (w.size() >= 5) {
            const double x0 = w[0].to_float(), z0 = w[1].to_float(), x1 = w[2].to_float(), z1 = w[3].to_float();
            const int64_t gn = std::max<int64_t>(2, w[4].to_int());
            for (int64_t k = 0; k < gn; ++k) {
                const double f = static_cast<double>(k) / static_cast<double>(gn - 1);
                const auto X = static_cast<float>(x0 + f * (x1 - x0));
                const auto Z = static_cast<float>(z0 + f * (z1 - z0));
                const terrain::PointMm v{std::llround(static_cast<double>(X) * 1000.0), std::llround(static_cast<double>(Z) * 1000.0)};
                const terrain::NearPiece r = water_.nearest(v, false, true);
                const terrain::NearPiece c = water_.nearest(v, true, false);
                godot::String line = "GPROBE " + godot::String::num(static_cast<double>(X), 2) + " " + godot::String::num(static_cast<double>(Z), 2) + " g " +
                                     godot::String::num(static_cast<double>(terrain::ground_drawn(scene_.field, X, Z)), 3);
                if (scene_.plan && water_.grid.s_mm > 0) {
                    const int xf = static_cast<int>(std::lround(static_cast<double>(v.x - water_.grid.origin_mm) / static_cast<double>(water_.grid.s_mm)));
                    const int yf = static_cast<int>(std::lround(static_cast<double>(v.z - water_.grid.origin_mm) / static_cast<double>(water_.grid.s_mm)));
                    const std::int64_t up = terrain::field_mm(*scene_.plan, xf, yf);
                    const std::int64_t cv = water_.carve_mm(water_.vertex_mm(xf, yf), up);
                    line += " vtx up " + godot::String::num(static_cast<double>(water_.relief.map(static_cast<float>(up) / 1000.0f)), 2) + " carved " +
                            godot::String::num(static_cast<double>(water_.relief.map(static_cast<float>(cv) / 1000.0f)), 2);
                    const terrain::BedPaint bp = terrain::bed_paint(water_, water_.vertex_mm(xf, yf), cv);
                    const std::int32_t lw = water_.level_at_vertex(xf, yf);
                    const terrain::WaterModel::Cover wc = water_.water_cover(scene_.field, X, Z);
                    line += " inland " + (lw == terrain::NO_LEVEL ? godot::String("-") : godot::String::num(static_cast<double>(water_.relief.map(static_cast<float>(lw) / 1000.0f)), 2)) +
                            " pool " + godot::String::num_int64(water_.pool_at_vertex(xf, yf) ? 1 : 0) + " outlet " +
                            godot::String::num_int64(water_.pool_outlet_at_vertex(xf, yf) ? 1 : 0) + " lake " + godot::String::num_int64(water_.lake_of_vertex(xf, yf)) +
                            " cover " + (wc.level ? godot::String::num(static_cast<double>(*wc.level), 2) : godot::String("-")) + "/" + godot::String::num(static_cast<double>(wc.vis), 2);
                    line += " paint " + godot::String::num_int64(static_cast<int64_t>(bp.kind)) + "/" + godot::String::num_int64(bp.blend) + " vxz " +
                            godot::String::num(static_cast<double>(water_.vertex_mm(xf, yf).x) / 1000.0, 1) + " " +
                            godot::String::num(static_cast<double>(water_.vertex_mm(xf, yf).z) / 1000.0, 1);
                }
                if (r.piece >= 0) {
                    bool cut = false;
                    (void)water_.ribbon_level_mm(static_cast<std::uint32_t>(r.piece), r.hit, &cut);
                    line += " ribbon " + godot::String::num_int64(r.piece) + " u " + godot::String::num(static_cast<double>(r.hit.j) + static_cast<double>(r.hit.a) / static_cast<double>(r.hit.b), 2) + " r " + godot::String::num(static_cast<double>(r.hit.r) / 1000.0, 2) + " half " +
                            godot::String::num(static_cast<double>(r.half) / 1000.0, 2) + " cut " + godot::String::num_int64(cut ? 1 : 0) + " q " +
                            godot::String::num(static_cast<double>(water_.ribbon_white(static_cast<std::uint32_t>(r.piece), r.hit)), 2) + " sigma " +
                            godot::String::num(static_cast<double>(water_.ribbon_sink(static_cast<std::uint32_t>(r.piece), r.hit)), 2);
                }
                if (c.piece >= 0) {
                    line += " channel " + godot::String::num_int64(c.piece) + " r " + godot::String::num(static_cast<double>(c.hit.r) / 1000.0, 2) + " half " +
                            godot::String::num(static_cast<double>(c.half) / 1000.0, 2);
                }
                godot::UtilityFunctions::print(line);
            }
        }
    }
    // Engineer's aid (r11): UNMAPPED_WATER_PROBE="x z r" prints every ribbon
    // and channel piece within r m of (x, z) with its rl sections.
    if (const godot::String probe = godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_PROBE"); !probe.is_empty()) {
        const godot::PackedStringArray w = probe.split(" ", false);
        if (w.size() >= 3) {
            const double px = w[0].to_float(), pz = w[1].to_float(), pr = w[2].to_float();
            const float kr = water_.relief.identity() ? 1.0f : water_.relief.k;
            for (std::size_t pi = 0; pi < water_.net.pieces.size(); ++pi) {
                const terrain::Piece& p = water_.net.pieces[pi];
                bool near = false;
                for (const auto& q : p.p) {
                    near = near || std::hypot(static_cast<double>(q.x) / 1000.0 - px, static_cast<double>(q.z) / 1000.0 - pz) < pr;
                }
                if (!near) {
                    continue;
                }
                const std::int32_t sp = terrain::ribbon_successor(water_.net, p);
                godot::String line = "PROBE piece " + godot::String::num_int64(static_cast<int64_t>(pi)) + " kind " +
                                     godot::String::num_int64(static_cast<int64_t>(p.kind)) + " stained " + godot::String::num_int64(p.stained ? 1 : 0) + " ground " + godot::String::num_int64(p.ground) +
                                     " fade_out " + godot::String::num_int64(p.fade_out ? 1 : 0) + " w " + godot::String::num_int64(p.w_in) + ".." +
                                     godot::String::num_int64(p.w_out) + " succ " + godot::String::num_int64(sp) +
                                     (sp >= 0 ? " succ_kind " + godot::String::num_int64(static_cast<int64_t>(water_.net.pieces[static_cast<std::size_t>(sp)].kind)) : godot::String()) +
                                     " P0 " + godot::String::num(static_cast<double>(p.p[0].x) / 1000.0, 1) + " " + godot::String::num(static_cast<double>(p.p[0].z) / 1000.0, 1) +
                                     " P4 " + godot::String::num(static_cast<double>(p.p[4].x) / 1000.0, 1) + " " + godot::String::num(static_cast<double>(p.p[4].z) / 1000.0, 1);
                godot::UtilityFunctions::print(line);
                if (pi + 1 < water_.rl_first.size()) {
                    for (std::uint32_t i = water_.rl_first[pi]; i < water_.rl_first[pi + 1]; ++i) {
                        const float pu = water_.rl_u[i];
                        const auto pj = static_cast<std::size_t>(std::clamp(static_cast<int>(pu), 0, static_cast<int>(p.p.size()) - 2));
                        const float pf = std::clamp(pu - static_cast<float>(pj), 0.0f, 1.0f);
                        const float PX = (static_cast<float>(p.p[pj].x) + pf * static_cast<float>(p.p[pj + 1].x - p.p[pj].x)) / 1000.0f;
                        const float PZ = (static_cast<float>(p.p[pj].z) + pf * static_cast<float>(p.p[pj + 1].z - p.p[pj].z)) / 1000.0f;
                        godot::UtilityFunctions::print("PROBE   u ", godot::String::num(static_cast<double>(water_.rl_u[i]), 2), " at ", godot::String::num(static_cast<double>(PX), 1), " ",
                                                       godot::String::num(static_cast<double>(PZ), 1), " ground ", godot::String::num(static_cast<double>(terrain::ground_drawn(scene_.field, PX, PZ)), 2), " level ",
                                                       godot::String::num(static_cast<double>(water_.rl_level[i]) * static_cast<double>(kr) / 1000.0, 2), " surf ",
                                                       i < water_.rl_surf.size() ? godot::String::num(static_cast<double>(water_.rl_surf[i]), 2) : godot::String("-"), " sink_mm ",
                                                       godot::String::num_int64(water_.rl_sink_mm[i]), " sigma ", godot::String::num(static_cast<double>(water_.rl_sink[i]), 2), " q ",
                                                       godot::String::num(static_cast<double>(water_.rl_white[i]), 2), " cut ", godot::String::num_int64(water_.rl_cut[i]), " canyon ",
                                                       i < water_.rl_canyon_mm.size() && water_.rl_canyon_mm[i] != terrain::NO_LEVEL
                                                           ? godot::String::num(static_cast<double>(water_.rl_canyon_mm[i]) * static_cast<double>(kr) / 1000.0, 2)
                                                           : godot::String("-"),
                                                       " pool ", godot::String::num_int64(i < water_.rl_pool.size() ? water_.rl_pool[i] : 0));
                    }
                }
            }
        }
    }
    // Engineer's aid (r13): UNMAPPED_WATER_LIFT=1 prints how far the drawn
    // surface of slow ribbon sections stands over their own surface (the
    // level, sunk, or the ground, plus the depth), and the worst places.
    if (godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_LIFT") == "1") {
        struct Lift {
            float lift, x, z, g, surf;
            std::size_t piece;
        };
        std::vector<Lift> all;
        std::int64_t secs = 0;
        for (std::size_t pi = 0; pi + 1 < water_.rl_first.size() && pi < water_.net.pieces.size(); ++pi) {
            const terrain::Piece& p = water_.net.pieces[pi];
            if (p.kind != terrain::PieceKind::ribbon || std::max(p.w_in, p.w_out) < 1000 || water_.rl_surf.size() != water_.rl_level.size()) {
                continue;
            }
            for (std::uint32_t i = water_.rl_first[pi]; i < water_.rl_first[pi + 1]; ++i) {
                if (water_.rl_white[i] >= terrain::DRAPE_FROM_Q) {
                    continue;
                }
                const float pu = water_.rl_u[i];
                const auto pj = static_cast<std::size_t>(std::clamp(static_cast<int>(pu), 0, static_cast<int>(p.p.size()) - 2));
                const float pf = std::clamp(pu - static_cast<float>(pj), 0.0f, 1.0f);
                const terrain::PointMm q{p.p[pj].x + static_cast<std::int64_t>(std::lround(pf * static_cast<float>(p.p[pj + 1].x - p.p[pj].x))),
                                         p.p[pj].z + static_cast<std::int64_t>(std::lround(pf * static_cast<float>(p.p[pj + 1].z - p.p[pj].z)))};
                const float X = static_cast<float>(q.x) / 1000.0f, Z = static_cast<float>(q.z) / 1000.0f;
                const float g = terrain::ground_drawn(scene_.field, X, Z);
                const std::int64_t w = terrain::width_at(p, terrain::piece_hit(p, q));
                const float own = std::max(water_.relief.map(static_cast<float>(water_.rl_level[i] - water_.rl_sink_mm[i]) / 1000.0f), g) + terrain::ribbon_depth_m(w);
                ++secs;
                all.push_back(Lift{water_.rl_surf[i] - own, X, Z, g, water_.rl_surf[i], pi});
            }
        }
        std::int64_t over[4] = {0, 0, 0, 0};
        const float bounds[4] = {0.05f, 0.15f, 0.5f, 1.0f};
        for (const Lift& l : all) {
            for (int k = 0; k < 4; ++k) {
                over[k] += l.lift > bounds[k] ? 1 : 0;
            }
        }
        godot::UtilityFunctions::print("LIFT slow sections ", secs, " lifted over own surface by >0.05 ", over[0], " >0.15 ", over[1], " >0.5 ", over[2], " >1.0 ", over[3]);
        std::sort(all.begin(), all.end(), [](const Lift& a, const Lift& b) { return a.lift > b.lift; });
        std::vector<Lift> pick;
        for (const Lift& l : all) {
            bool far = l.lift > 0.15f;
            for (const Lift& o : pick) {
                far = far && std::hypot(o.x - l.x, o.z - l.z) > 150.0f;
            }
            if (far) {
                pick.push_back(l);
            }
            if (pick.size() >= 15) {
                break;
            }
        }
        for (const Lift& l : pick) {
            godot::UtilityFunctions::print("LIFT at ", godot::String::num(static_cast<double>(l.x), 1), " ", godot::String::num(static_cast<double>(l.z), 1), " lift ", godot::String::num(static_cast<double>(l.lift), 2), " ground ",
                                           godot::String::num(static_cast<double>(l.g), 2), " surf ", godot::String::num(static_cast<double>(l.surf), 2), " piece ", static_cast<int64_t>(l.piece));
        }
    }
    godot::UtilityFunctions::print("TerrainPreview: water surfaces: ", static_cast<int64_t>(water_counts_.inland_nodes), " inland and ",
                                   static_cast<int64_t>(water_counts_.ribbon_nodes), " ribbon tiles, vertices ",
                                   static_cast<int64_t>(water_counts_.vertices), " (ribbons ", static_cast<int64_t>(water_counts_.ribbon_vertices),
                                   "), triangles ", static_cast<int64_t>(water_counts_.triangles), ", sea triangles ",
                                   static_cast<int64_t>(water_counts_.sea_triangles), ", spring stones ",
                                   static_cast<int64_t>(water_counts_.spring_stones), " in ", static_cast<int64_t>(water_counts_.spring_nodes),
                                   " nodes, stones ", static_cast<int64_t>(water_counts_.stones), " of ", static_cast<int64_t>(water_counts_.stones_wanted),
                                   " (cap ", static_cast<int64_t>(water_counts_.stone_cap), ")",
                                   " (bank ", static_cast<int64_t>(water_counts_.stone_kinds[0]), ", stream ", static_cast<int64_t>(water_counts_.stone_kinds[1]),
                                   ", pool ", static_cast<int64_t>(water_counts_.stone_kinds[2]), ", spring ", static_cast<int64_t>(water_counts_.stone_kinds[3]),
                                   ", scatter ", static_cast<int64_t>(water_counts_.stone_kinds[4]), ", tinted ",
                                   static_cast<int64_t>(water_counts_.stones_tinted), " mean ", godot::String::num(water_counts_.stone_tint_mean, 2),
                                   ") in ", static_cast<int64_t>(water_counts_.stone_nodes),
                                   " nodes, white sheet ", static_cast<int64_t>(water_counts_.sheet_vertices), " vertices ",
                                   static_cast<int64_t>(water_counts_.sheet_triangles), " triangles in ", static_cast<int64_t>(water_counts_.sheet_nodes),
                                   " nodes from ", static_cast<int64_t>(water_counts_.sheet_sections), " sections, ground atlas ",
                                   static_cast<int64_t>(water_counts_.atlas_tiles), " tiles; dry ribbon sections ",
                                   static_cast<int64_t>(water_.dry_sections), "; data ",
                                   godot::String::num(static_cast<double>(t1 - t0) / 1000.0, 1), " ms, nodes ",
                                   godot::String::num(static_cast<double>(water_counts_.ribbon_usec) / 1000.0, 1), " ms; sunk sections carried ",
                                   static_cast<int64_t>(water_.sink_carried), ", capped at the banks ", static_cast<int64_t>(water_.surf_capped), ", lowered to them ", static_cast<int64_t>(water_.surf_lowered), ", tributaries dropped to the receiver ", static_cast<int64_t>(water_.drops), " (", static_cast<int64_t>(water_.surf_dropped), " sections), settled ", static_cast<int64_t>(water_.surf_settled), "; r19: pools lowered to their drawn rim ", static_cast<int64_t>(water_.pools_rimmed), " (largest ", godot::String::num(static_cast<double>(water_.pool_rim_drop_mm) / 1000.0, 2), " m), dried ", static_cast<int64_t>(water_.pools_dried), ", shore vertices added ", static_cast<int64_t>(water_.pool_shore_added), " (made outlets toward a stream ", static_cast<int64_t>(water_.pool_relevel.outlets), "; lowered by a stream through them ", static_cast<int64_t>(water_.pool_relevel.by_drain), "; by under 0.1 m ", static_cast<int64_t>(water_.pool_relevel.drops[0]), ", 0.3 m ", static_cast<int64_t>(water_.pool_relevel.drops[1]), ", 1 m ", static_cast<int64_t>(water_.pool_relevel.drops[2]), ", more ", static_cast<int64_t>(water_.pool_relevel.drops[3]), ")", ", canyons ", static_cast<int64_t>(water_.canyon_runs), " (", static_cast<int64_t>(water_.canyon_sections), " sections)");
    if (scene_.plan) {
        const terrain::DetailPlan* pplan = scene_.plan.get();
        const terrain::WaterModel::PoolEdgeStats pe = water_.pool_edge_stats([pplan](int x, int y) { return terrain::field_mm(*pplan, x, y); });
        godot::UtilityFunctions::print("TerrainPreview: water: r19 pool edges ", pe.edge, ", over the drawn ground by more than 0.10 m ", pe.over10, ", 0.30 m ", pe.over30, " in ", pe.pools_over30, " pools; deepest ", godot::String::num(static_cast<double>(pe.worst_m), 2), " m at X ", godot::String::num(static_cast<double>(pe.worst_x), 1), " Z ", godot::String::num(static_cast<double>(pe.worst_z), 1), " (pools ", water_.pools, ")");
        // r20: streams off the drawn valley's low line, and the white sheet
        // hanging over the ground on a cross slope.
        const terrain::StreamLowStats ls = terrain::stream_low_stats(water_, scene_.field);
        std::int64_t hang = 0;
        for (const terrain::WhiteSec& S : white_secs_) {
            hang += std::max(S.hgl, S.hgr) > 0.30f ? 1 : 0;
        }
        const terrain::RibbonSideStats sst = terrain::sheet_stand_stats(scene_.field, white_secs_);
        const std::int64_t sheet_sides = sst.sides;
        const std::int64_t sheet_stand20 = sst.stand20;
        const std::int64_t sheet_stand40 = sst.stand40;
        godot::UtilityFunctions::print("TerrainPreview: water: r21 white sheet sides ", sheet_sides, ", the level over the land past the soft edge by more than 0.2 m ", sheet_stand20,
                                       ", 0.4 m ", sheet_stand40);
        godot::UtilityFunctions::print("TerrainPreview: water: r20 low line: centres moved ", water_.valley_moved, ", sections on a valley floor ", water_.floor_sections, " (capped ", water_.floor_capped, "), ribbon sections ", ls.sections,
                                       ", off the low line by more than ", godot::String::num(static_cast<double>(terrain::STREAM_LOW_TOL_M), 2), " m ", ls.off_low, " (1 m or wider ",
                                       ls.off_low_wide, "), 0.5 m ", ls.over_50, "; worst ", godot::String::num(static_cast<double>(ls.worst_m), 2), " m at X ",
                                       godot::String::num(static_cast<double>(ls.worst_x), 1), " Z ", godot::String::num(static_cast<double>(ls.worst_z), 1), "; white sheet sections hanging more than 0.30 m over a bank ",
                                       hang, " of ", static_cast<int64_t>(white_secs_.size()));
        // Engineer's aid (r21): UNMAPPED_WIDE_LIST=N lists every N-th white section in a wide bed (X, Z, q, sink weight, width).
        if (const int64_t every = godot::OS::get_singleton()->get_environment("UNMAPPED_WIDE_LIST").to_int(); every > 0) {
            int64_t k = 0;
            for (std::size_t pi = 0; pi + 1 < water_.rl_first.size(); ++pi) {
                const terrain::Piece& p = water_.net.pieces[pi];
                for (std::uint32_t i = water_.rl_first[pi]; i < water_.rl_first[pi + 1]; ++i) {
                    if (water_.rl_white[i] < terrain::DRAPE_FULL_Q || water_.rl_sink[i] <= 0.0f || (k++ % every) != 0) {
                        continue;
                    }
                    const float pu = water_.rl_u[i];
                    const auto pj = static_cast<std::size_t>(std::clamp(static_cast<int>(pu), 0, static_cast<int>(p.p.size()) - 2));
                    const float pf = std::clamp(pu - static_cast<float>(pj), 0.0f, 1.0f);
                    const float PX = (static_cast<float>(p.p[pj].x) + pf * static_cast<float>(p.p[pj + 1].x - p.p[pj].x)) / 1000.0f;
                    const float PZ = (static_cast<float>(p.p[pj].z) + pf * static_cast<float>(p.p[pj + 1].z - p.p[pj].z)) / 1000.0f;
                    godot::UtilityFunctions::print("WIDE ", godot::String::num(static_cast<double>(PX), 1), " ", godot::String::num(static_cast<double>(PZ), 1), " q ", godot::String::num(static_cast<double>(water_.rl_white[i]), 2), " sigma ",
                                                   godot::String::num(static_cast<double>(water_.rl_sink[i]), 2), " w ", p.w_out);
                }
            }
        }
        // Engineer's aid (r20): UNMAPPED_LOW_LIST=N lists every N-th section off the low line.
        if (const int64_t every = godot::OS::get_singleton()->get_environment("UNMAPPED_LOW_LIST").to_int(); every > 0) {
            for (std::size_t k = 0; k < ls.off.size(); k += static_cast<std::size_t>(every)) {
                const auto& o = ls.off[k];
                const auto pi = static_cast<std::size_t>(o[4]);
                const terrain::Piece& lp = water_.net.pieces[pi];
                const terrain::PointMm q{std::llround(static_cast<double>(o[0]) * 1000.0), std::llround(static_cast<double>(o[1]) * 1000.0)};
                const terrain::PieceHit lh = terrain::piece_hit(lp, q);
                godot::UtilityFunctions::print("LOWOFF ", godot::String::num(static_cast<double>(o[0]), 1), " ", godot::String::num(static_cast<double>(o[1]), 1), " over ", godot::String::num(static_cast<double>(o[2]), 2), " at ",
                                               godot::String::num(static_cast<double>(o[3]), 2), " piece ", static_cast<int64_t>(pi), " w ", terrain::width_at(lp, lh), " u ",
                                               godot::String::num(static_cast<double>(lh.j) + static_cast<double>(lh.a) / static_cast<double>(lh.b), 2), " canyon ",
                                               water_.canyon_floor_mm(static_cast<std::uint32_t>(pi), lh) != terrain::NO_LEVEL ? 1 : 0, " floor ",
                                               water_.valley_floor_mm(static_cast<std::uint32_t>(pi), lh) != terrain::NO_LEVEL ? 1 : 0, " q ",
                                               godot::String::num(static_cast<double>(water_.ribbon_white(static_cast<std::uint32_t>(pi), lh)), 2));
            }
        }
    }
}

void TerrainPreview::water_place_stones(std::vector<terrain::WaterStone> stones) {
    // r6.4: the stones along water and at the springs. The cap: when more are
    // wanted than STONE_CAP, every count is scaled down together (each stone
    // is kept when its keyed value lies under the scale) and the status line
    // says so. Plants give way to them (WaterFilter::stones).
    water_counts_.stones_wanted = stones.size();
    const std::size_t cap = terrain::stone_cap_for(scene_.layout ? scene_.layout->n : terrain::STONE_CAP_REF_MAP);
    water_counts_.stone_cap = cap;
    stone_scale_ = terrain::stone_cap_scale(stones.size(), cap);
    if (stone_scale_ < 1.0f) {
        // The cap's keyed share: the `cap` stones of smallest keyed value
        // (ties: all of that value go), the same subset on every run.
        std::vector<float> keys;
        keys.reserve(stones.size());
        for (const terrain::WaterStone& st : stones) {
            keys.push_back(st.keep);
        }
        std::nth_element(keys.begin(), keys.begin() + static_cast<std::ptrdiff_t>(cap), keys.end());
        const float sc = keys[cap];
        std::erase_if(stones, [sc](const terrain::WaterStone& st) { return st.keep >= sc; });
        status_lines_.push_back(to_godot("water stones: " + std::to_string(water_counts_.stones_wanted) + " wanted, scaled by " +
                                         terrain::one_decimal(100.0 * static_cast<double>(sc)) + " % to " + std::to_string(stones.size()) +
                                         " (cap " + std::to_string(cap) + ")"));
    }
    water_stones_ = std::move(stones);
    for (const terrain::WaterStone& st : water_stones_) {
        ++water_counts_.stone_kinds[static_cast<std::size_t>(st.kind)];
    }
    water_counts_.stones = water_stones_.size();
    stone_index_.build(water_stones_);
    water_filter_.stones = &stone_index_;
    if (water_stones_.empty()) {
        return;
    }
    // r5 (finding 5): the boulder models of the rock slots (as the small
    // stones of headset feedback 5 T: slots 10, 12, 11), their LOD 1 with
    // their own rock material; the placeholder boulders (grey) only when no
    // model is loaded. r6.4: each stone's shape picks one of them.
    std::vector<godot::Ref<godot::ArrayMesh>> meshes;
    std::vector<std::array<double, 3>> mesh_mean;  // r9: each model's rock colour mean (linear)
    for (const int sl : {10, 12, 11}) {
        const auto k = static_cast<std::size_t>(sl);
        if ((models_.mask & (1u << static_cast<unsigned>(sl))) != 0 && models_.slot_lods[k].size() >= 2) {
            godot::Ref<godot::ArrayMesh> mesh = models_.slot_lods[k][1]->duplicate();
            for (int32_t si = 0; si < mesh->get_surface_count(); ++si) {
                const godot::Ref<godot::ShaderMaterial> mat = mesh->surface_get_material(si);
                if (mat.is_valid()) {
                    godot::Ref<godot::ShaderMaterial> c = mat->duplicate();
                    c->set_shader_parameter("lod_in", 0.0f);
                    c->set_shader_parameter("lod_out", 0.0f);
                    mesh->surface_set_material(si, c);
                    stone_mats_.push_back(c);
                }
            }
            meshes.push_back(mesh);
            mesh_mean.push_back(models_.rock_mean[k]);
        }
    }
    // r9 (headset feedback 5, item 5): each stone toward the colour of the
    // ground under it (its base and overlay texture by the blend, from the
    // fine control map), over its model's own mean: brown boulders stood
    // out on grey rock and white scree.
    godot::PackedByteArray ctl;
    if (control_image_.is_valid()) {
        ctl = control_image_->get_data();
    } else {
        ctl = cover_control_;
    }
    const int cv = scene_.field.layout.n;
    const bool have_ctl = static_cast<std::size_t>(ctl.size()) == static_cast<std::size_t>(cv) * static_cast<std::size_t>(cv) * sizeof(std::uint32_t) && cv > 0;
    water_counts_.stones_tinted = 0;
    double tint_sum = 0.0;
    auto stone_tint = [&](const terrain::WaterStone& st, std::size_t mi) {
        if (!have_ctl || mi >= mesh_mean.size()) {
            return godot::Color(1.0f, 1.0f, 1.0f, 1.0f);
        }
        const terrain::Layout& L = scene_.field.layout;
        const int xf = std::clamp(static_cast<int>(std::floor((st.x - L.origin) / L.spacing + 0.5f)), 0, cv - 1);
        const int yf = std::clamp(static_cast<int>(std::floor((st.z - L.origin) / L.spacing + 0.5f)), 0, cv - 1);
        std::uint32_t c = 0;
        std::memcpy(&c, ctl.ptr() + (static_cast<std::size_t>(yf) * static_cast<std::size_t>(cv) + static_cast<std::size_t>(xf)) * sizeof(std::uint32_t),
                    sizeof c);
        const auto base = static_cast<std::size_t>(terrain::slot_ground_id(static_cast<int>((c >> 27) & 0x1Fu)));
        const auto over = static_cast<std::size_t>(terrain::slot_ground_id(static_cast<int>((c >> 22) & 0x1Fu)));
        const float bl = static_cast<float>((c >> 14) & 0xFFu) / 255.0f;
        std::array<float, 3> g{};
        std::array<float, 3> mm3{};
        for (std::size_t k = 0; k < 3; ++k) {
            g[k] = ground_lin_[base][k] + bl * (ground_lin_[over][k] - ground_lin_[base][k]);
            mm3[k] = std::max(static_cast<float>(mesh_mean[mi][k]), 1e-4f);
        }
        // Look round 4: the hue of the ground over the model's own, its
        // brightness moved only a little (the plain ratio, 3.35 on average,
        // washed the stones out: the material's own tint is not in the mean).
        const auto lum = [](const std::array<float, 3>& v) { return std::max(0.2126f * v[0] + 0.7152f * v[1] + 0.0722f * v[2], 1e-4f); };
        const float lg = lum(g);
        const float lm = lum(mm3);
        const float bright = std::clamp(0.85f * lg / lm, 0.75f, 1.25f);
        std::array<float, 3> t{};
        for (std::size_t k = 0; k < 3; ++k) {
            t[k] = std::clamp(bright * (g[k] / lg) / (mm3[k] / lm), 0.3f, 3.0f);
        }
        ++water_counts_.stones_tinted;
        tint_sum += static_cast<double>(t[0] + t[1] + t[2]) / 3.0;
        return godot::Color(t[0], t[1], t[2], 1.0f);
    };
    if (meshes.empty()) {
        build_boulder_meshes();
        godot::Ref<godot::StandardMaterial3D> rock;
        rock.instantiate();
        rock->set_albedo(godot::Color(0.34f, 0.33f, 0.31f));
        rock->set_roughness(0.95f);
        for (int sh = 0; sh < 3; ++sh) {
            godot::Ref<godot::ArrayMesh> mesh = boulder_mesh(sh % terrain::BOULDER_SHAPES, 0)->duplicate();
            for (int32_t si = 0; si < mesh->get_surface_count(); ++si) {
                mesh->surface_set_material(si, rock);
            }
            meshes.push_back(mesh);
        }
    }
    constexpr float TILE_M = static_cast<float>(terrain::SURFACE_TILE_M);
    const float origin = static_cast<float>(water_.grid.origin_mm) / 1000.0f;
    // (tile, shape) -> stones; springs keep their own wider range (800 m).
    std::map<std::int64_t, std::vector<const terrain::WaterStone*>> groups;
    // V3D-16 r5: the other stones in tiles of 64 m (--look-v3d15 whitewater: 512 m).
    const float stone_tile = (look15_ & terrain::LOOK15_WHITEWATER) != 0 ? TILE_M : terrain::STONE_TILE_M;
    for (const terrain::WaterStone& st : water_stones_) {
        const std::int64_t spring = st.kind == terrain::StoneKind::spring ? 1 : 0;
        const float tm = spring != 0 ? TILE_M : stone_tile;
        const auto tx = static_cast<std::int64_t>(std::floor((st.x - origin) / tm));
        const auto tz = static_cast<std::int64_t>(std::floor((st.z - origin) / tm));
        const std::int64_t shape = static_cast<std::int64_t>(st.shape % meshes.size());
        groups[((tz * 4096 + tx) * 4 + shape) * 2 + spring].push_back(&st);
    }
    for (const auto& [key, list] : groups) {
        const bool spring = (key & 1) != 0;
        const godot::Ref<godot::ArrayMesh>& mesh = meshes[static_cast<std::size_t>((key >> 1) & 3)];
        const godot::AABB box = mesh->get_aabb();
        const float across = std::max({box.size.x, box.size.z, 1e-4f});
        const float unit = 1.0f / across;
        const float unit_y = 1.0f / std::max(box.size.y, 1e-4f);
        const godot::Vector3 centre(box.position.x + 0.5f * box.size.x, box.position.y, box.position.z + 0.5f * box.size.z);
        godot::Ref<godot::MultiMesh> mm;
        mm.instantiate();
        mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
        mm->set_use_colors(true);
        mm->set_mesh(mesh);
        mm->set_instance_count(static_cast<int32_t>(list.size()));
        const auto mi = static_cast<std::size_t>((key >> 1) & 3);
        std::vector<godot::Vector3> origins;
        origins.reserve(list.size());
        for (std::size_t i = 0; i < list.size(); ++i) {
            const terrain::WaterStone& st = *list[i];
            const float stretch = 0.85f + 0.3f * std::fmod(st.yaw * 7.31f, 1.0f);
            const float sx = st.d * unit * stretch;
            const float sy = terrain::STONE_HEIGHT * st.d * unit_y * (0.91f + 0.18f * std::fmod(st.yaw * 3.17f, 1.0f));
            const float sz = st.d * unit;
            godot::Basis basis = godot::Basis(godot::Vector3(0.0f, 1.0f, 0.0f), st.yaw).scaled_local(godot::Vector3(sx, sy, sz));
            // r8: the base follows the ground's slope under the stone (it lay
            // flat, buried on its uphill side or floating on the other).
            const godot::Vector3 up(-st.gx, 1.0f, -st.gz);
            const godot::Vector3 nrm = up.normalized();
            const godot::Vector3 axis = godot::Vector3(0.0f, 1.0f, 0.0f).cross(nrm);
            if (axis.length() > 1e-5f) {
                basis = godot::Basis(axis.normalized(), std::acos(std::clamp(nrm.y, -1.0f, 1.0f))) * basis;
            }
            const godot::Vector3 pos = godot::Vector3(st.x, st.y, st.z) - basis.xform(centre);
            mm->set_instance_transform(static_cast<int32_t>(i), godot::Transform3D(basis, pos));
            origins.push_back(pos);
            mm->set_instance_color(static_cast<int32_t>(i), stone_tint(st, mi));
        }
        auto* node = memnew(godot::MultiMeshInstance3D);
        node->set_name((spring ? "Springs_" : "Stones_") + godot::String::num_int64(key));
        node->set_multimesh(mm);
        node->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        if (spring) {
            node->set_visibility_range_end(800.0f);
            ++water_counts_.spring_nodes;
        } else {
            // V3D-16 r5: the farthest instance origin (the shader's distance
            // point) from the centre of the box Godot measures the range to.
            const godot::Vector3 c = mm->get_aabb().get_center();
            float reach = 0.0f;
            for (const godot::Vector3& o : origins) {
                reach = std::max(reach, o.distance_to(c));
            }
            stone_nodes_.push_back(StoneNode{node, reach});
            ++water_counts_.stone_nodes;
        }
        node->set_visibility_range_end_margin(50.0f);
        inland_water_->add_child(node);
    }
    if (water_counts_.stones_tinted > 0) {
        water_counts_.stone_tint_mean = tint_sum / static_cast<double>(water_counts_.stones_tinted);
    }
    water_apply_quality();
}

std::uint64_t TerrainPreview::ribbon_vertices_drawn(float X, float Z) const {
    // 6.3: a ribbon tile is drawn when its centre is within the band's range
    // (Godot's visibility range); within it each piece draws LOD 0 within
    // 300 m of its anchor, LOD 1 beyond.
    const bool vr = quality_ == terrain::Quality::vr;
    std::uint64_t total = 0;
    for (const RibbonDraw& d : ribbon_draws_) {
        const float tx = d.cx - X;
        const float tz = d.cz - Z;
        if (std::sqrt(tx * tx + tz * tz) > terrain::ribbon_band_range(d.band, vr)) {
            continue;
        }
        const float ax = d.x - X;
        const float az = d.z - Z;
        total += std::sqrt(ax * ax + az * az) <= terrain::RIBBON_LOD0_M ? d.v0 : d.v1;
    }
    return total;
}

std::string TerrainPreview::water_bench_line() const {
    // 8.3's bench line.
    if (!water_new_ || water_.grid.v == 0) {
        return {};
    }
    auto ms = [](std::uint64_t us) { return terrain::one_decimal(static_cast<double>(us) / 1000.0); };
    return "water: pieces " + std::to_string(water_.net.pieces.size()) + ", levels " + ms(water_usec_) + " ms, carve " +
           ms(carve_usec_.load()) + " ms (summed over threads), meshes " + ms(water_counts_.mesh_usec) + " ms, ribbons " +
           ms(water_counts_.ribbon_usec) + " ms, vertices " + std::to_string(water_counts_.vertices) + ", triangles " +
           std::to_string(water_counts_.triangles) + ", ribbon vertices " + std::to_string(water_counts_.ribbon_vertices) +
           "; threshold T " + std::to_string(water_.net.threshold) + " (W81)";
}

bool TerrainPreview::toggle_water() {
    // Key O (8.3): reopens the world with the other water, keeping the camera.
    if (!scene_.layout || current_path_.is_empty() || scene_.water.empty()) {
        return false;
    }
    const terrain::FlyState keep = fly_;
    const terrain::FlyState keep_start = start_;
    look_v3d11_water_ = !look_v3d11_water_;
    const godot::String path = current_path_;
    if (!open_world(path)) {
        return false;
    }
    fly_ = keep;
    start_ = keep_start;
    apply_camera();
    return true;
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

std::optional<float> TerrainPreview::drawn_water_surface_at(float X, float Z) const {
    std::optional<float> out = water_level_at(X, Z);
    if (!water_new_ || water_.grid.v == 0) {
        return out;
    }
    const terrain::PointMm v{std::llround(static_cast<double>(X) * 1000.0), std::llround(static_cast<double>(Z) * 1000.0)};
    const terrain::NearPiece r = water_.nearest(v, false, true);
    if (r.piece >= 0 && r.hit.r <= r.half) {
        if (const std::optional<float> sf = water_.ribbon_surface_m(static_cast<std::uint32_t>(r.piece), r.hit)) {
            out = out ? std::max(*out, *sf) : *sf;
        }
    }
    return out;
}

float TerrainPreview::floor_ground(float X, float Z) const {
    return terrain::fly_floor_ground(terrain::ground_top(scene_.field, X, Z), water_level_at(X, Z), terrain::GROUND_MARGIN);
}

double TerrainPreview::wade_ground(double X, double Z) const {
    const auto x = static_cast<float>(X);
    const auto z = static_cast<float>(Z);
    // r5 (finding 7): the eye's height above the support (foot_height's
    // terms), so a swimmer's eye stays SWIM_EYE_M above the surface.
    const double head_y = vr_session_.head() != nullptr ? static_cast<double>(vr_session_.head()->get_transform().origin.y) : 0.0;
    const double eye = vr_.config.eye ? *vr_.config.eye : vr_.config.lift + head_y;
    return static_cast<double>(terrain::swim_support(terrain::ground_drawn(scene_.field, x, z), water_level_at(x, z), static_cast<float>(eye)));
}

}  // namespace unmapped

namespace unmapped {

namespace {

void hash_bytes(std::uint64_t& h, const void* data, std::size_t bytes) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    for (std::size_t i = 0; i < bytes; ++i) {
        h ^= p[i];
        h *= 0x100000001B3ull;
    }
}

void hash_meshes(std::uint64_t& h, godot::Node* node) {
    if (node == nullptr) {
        return;
    }
    if (auto* mi = godot::Object::cast_to<godot::MeshInstance3D>(node)) {
        const godot::Ref<godot::Mesh> mesh = mi->get_mesh();
        if (mesh.is_valid()) {
            for (int32_t sfc = 0; sfc < mesh->get_surface_count(); ++sfc) {
                const godot::Array arrays = mesh->surface_get_arrays(sfc);
                const godot::PackedVector3Array pos = arrays[godot::Mesh::ARRAY_VERTEX];
                hash_bytes(h, pos.ptr(), static_cast<std::size_t>(pos.size()) * sizeof(godot::Vector3));
                if (arrays[godot::Mesh::ARRAY_INDEX].get_type() == godot::Variant::PACKED_INT32_ARRAY) {
                    const godot::PackedInt32Array idx = arrays[godot::Mesh::ARRAY_INDEX];
                    hash_bytes(h, idx.ptr(), static_cast<std::size_t>(idx.size()) * sizeof(int32_t));
                }
                if (arrays[godot::Mesh::ARRAY_CUSTOM0].get_type() == godot::Variant::PACKED_FLOAT32_ARRAY) {
                    const godot::PackedFloat32Array c0 = arrays[godot::Mesh::ARRAY_CUSTOM0];
                    hash_bytes(h, c0.ptr(), static_cast<std::size_t>(c0.size()) * sizeof(float));
                }
                if (arrays[godot::Mesh::ARRAY_COLOR].get_type() == godot::Variant::PACKED_COLOR_ARRAY) {
                    const godot::PackedColorArray col = arrays[godot::Mesh::ARRAY_COLOR];
                    hash_bytes(h, col.ptr(), static_cast<std::size_t>(col.size()) * sizeof(godot::Color));
                }
            }
        }
    }
    for (int32_t i = 0; i < node->get_child_count(); ++i) {
        hash_meshes(h, node->get_child(i));
    }
}

}  // namespace

// V3D-13 T139: the water's bytes as drawn: every mesh under the water's
// node (inland surfaces, ribbons, the white sheet), the sea texture and the
// stones (each field in order, no padding).
std::uint64_t TerrainPreview::water_bytes_hash() const {
    std::uint64_t h = 0xCBF29CE484222325ull;
    hash_meshes(h, inland_water_);
    if (sea_tex_.is_valid()) {
        const godot::Ref<godot::Image> img = sea_tex_->get_image();
        if (img.is_valid()) {
            const godot::PackedByteArray b = img->get_data();
            hash_bytes(h, b.ptr(), static_cast<std::size_t>(b.size()));
        }
    }
    for (const terrain::WaterStone& st : water_stones_) {
        const float f[9] = {st.x, st.y, st.z, st.d, st.yaw, st.keep, st.gx, st.gz, st.fill};
        hash_bytes(h, f, sizeof f);
        const std::uint8_t b[2] = {st.shape, static_cast<std::uint8_t>(st.kind)};
        hash_bytes(h, b, sizeof b);
    }
    return h;
}

}  // namespace unmapped
