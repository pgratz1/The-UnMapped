// The real ground textures and their bench lines (spec V3D-07 5.4, 6, 7.2,
// 10.3): file reading and decoding through Godot's Image on the main
// thread, packing on WorkerThreadPool tasks (plain C++, texture_set.hpp, no
// Godot call on a worker), compression and the Terrain3D texture assets on
// the main thread again.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include <godot_cpp/classes/class_db_singleton.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/ground.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/ground_relief.hpp"
#include "terrain/rock_shader.hpp"
#include "terrain/steep_shader.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/texture_set.hpp"

namespace unmapped {

namespace {

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string to_utf8(const godot::String& text) {
    const godot::CharString c = text.utf8();
    return std::string(c.get_data(), static_cast<std::size_t>(c.length()));
}

std::string ms1(std::uint64_t usec) { return terrain::one_decimal(static_cast<double>(usec) / 1000.0); }

std::uint64_t resident_now() {
#if defined(__linux__)
    std::ifstream statm("/proc/self/statm");
    std::uint64_t size = 0;
    std::uint64_t resident = 0;
    if (statm >> size >> resident) {
        return resident * 4096;
    }
#endif
    return 0;
}

// One asset's inputs (set on the main thread before the tasks start) and
// outputs (read on the main thread after all have ended).
struct PackSlot {
    int id = 0;
    bool generated = false;
    std::vector<std::uint8_t> colour;  // 3 S S
    std::vector<std::uint8_t> height;  // S S
    std::vector<std::uint8_t> normal;  // 3 S S
    std::vector<std::uint8_t> rough;   // S S
    std::vector<std::uint8_t> ao;      // S S or empty
    std::vector<std::uint8_t> albedo_out;
    std::vector<std::uint8_t> normal_out;
    std::array<double, 3> mean_lin{1.0, 1.0, 1.0};
};

struct PackJob {
    int size = 0;
    std::vector<PackSlot>* slots = nullptr;
};

void pack_task(void* user, uint32_t index) {
    const auto* job = static_cast<const PackJob*>(user);
    PackSlot& slot = (*job->slots)[index];
    const int S = job->size;
    if (slot.generated) {
        // 5.3: V3D-02's 256 tiles upscaled to S, then the same mipmaps.
        const terrain::GroundTexture tex = terrain::build_ground_texture(static_cast<terrain::GroundType>(slot.id));
        std::vector<std::uint8_t> rgb;
        std::vector<std::uint8_t> a;
        terrain::split_rgba(terrain::upscale_tile(tex.albedo, S), rgb, a);
        slot.albedo_out = terrain::pack_albedo(S, rgb, a);
        terrain::split_rgba(terrain::upscale_tile(tex.normal, S), rgb, a);
        slot.normal_out = terrain::pack_normal(S, rgb, a, {});
        return;
    }
    slot.mean_lin = terrain::mean_linear(slot.colour);
    slot.albedo_out = terrain::pack_albedo(S, slot.colour, slot.height);
    slot.normal_out = terrain::pack_normal(S, slot.normal, slot.rough, slot.ao);
    slot.colour = {};
    slot.height = {};
    slot.normal = {};
    slot.rough = {};
    slot.ao = {};
}

// Decodes one file to S x S bytes of 3 or 1 channels; false and a problem
// when it cannot.
bool decode(const godot::String& path, const std::string& name, const terrain::ManifestFile& f, int S, int channels, std::vector<std::uint8_t>& out,
            std::uint64_t& bytes_read, std::uint64_t& read_usec, std::uint64_t& decode_usec, int& resized, std::string& problem) {
    std::uint64_t t0 = now_usec();
    const godot::PackedByteArray data = godot::FileAccess::get_file_as_bytes(path);
    read_usec += now_usec() - t0;
    if (data.size() == 0) {
        problem = name + " missing";
        return false;
    }
    if (static_cast<std::uint64_t>(data.size()) != f.bytes) {
        problem = name + ": " + std::to_string(data.size()) + " bytes, the manifest says " + std::to_string(f.bytes);
        return false;
    }
    bytes_read += static_cast<std::uint64_t>(data.size());
    const auto header = terrain::read_image_header(std::span<const std::uint8_t>(data.ptr(), static_cast<std::size_t>(data.size())));
    if (!header) {
        problem = name + ": not a JPEG or PNG";
        return false;
    }
    t0 = now_usec();
    godot::Ref<godot::Image> image;
    image.instantiate();
    const godot::Error err = header->jpeg ? image->load_jpg_from_buffer(data) : image->load_png_from_buffer(data);
    if (err != godot::OK || image->is_empty()) {
        problem = name + ": cannot be decoded";
        return false;
    }
    image->convert(channels == 3 ? godot::Image::FORMAT_RGB8 : godot::Image::FORMAT_L8);
    if (image->get_width() != S || image->get_height() != S) {
        image->resize(S, S, godot::Image::INTERPOLATE_LANCZOS);
        ++resized;
    }
    const godot::PackedByteArray px = image->get_data();
    const std::size_t want = static_cast<std::size_t>(channels) * static_cast<std::size_t>(S) * static_cast<std::size_t>(S);
    if (static_cast<std::size_t>(px.size()) != want) {
        problem = name + ": unexpected decoded size";
        return false;
    }
    out.assign(px.ptr(), px.ptr() + want);
    decode_usec += now_usec() - t0;
    return true;
}

}  // namespace

bool decode_texture_map(const godot::String& path, int S, int channels, std::vector<std::uint8_t>& out) {
    const godot::PackedByteArray data = godot::FileAccess::get_file_as_bytes(path);
    if (data.size() == 0) {
        return false;
    }
    terrain::ManifestFile f;
    f.bytes = static_cast<std::uint64_t>(data.size());
    std::uint64_t bytes = 0;
    std::uint64_t r = 0;
    std::uint64_t d = 0;
    int resized = 0;
    std::string problem;
    return decode(path, "", f, S, channels, out, bytes, r, d, resized, problem);
}

bool TerrainPreview::build_real_textures() {
    if (real_.tried) {
        return real_.ok;
    }
    real_ = RealTextureSet{};
    real_.tried = true;
    real_.size = texture_size_;
    real_.compress = texture_compress_;
    ++real_builds_;
    const std::uint64_t t_start = now_usec();
    const int S = texture_size_;
    const godot::String root = texture_root_.is_empty() ? godot::String(terrain::TEXTURE_ROOT) : texture_root_;
    auto fail = [this](const std::string& problem) {
        real_.ok = false;
        real_.problem = problem;
        godot::UtilityFunctions::printerr("TerrainPreview: real textures not used: ", to_godot(problem));
        return false;
    };

    // Step 1: the manifest.
    const godot::PackedByteArray mbytes = godot::FileAccess::get_file_as_bytes(root + godot::String(terrain::MANIFEST_FILE));
    if (mbytes.size() == 0) {
        return fail(std::string(terrain::MANIFEST_FILE) + " missing");
    }
    std::string error;
    const std::optional<terrain::Manifest> manifest =
        terrain::parse_manifest(std::string_view(reinterpret_cast<const char*>(mbytes.ptr()), static_cast<std::size_t>(mbytes.size())), &error);
    if (!manifest) {
        return fail(error);
    }
    if (std::string p = terrain::manifest_structure_problem(*manifest); !p.empty()) {
        return fail(p);
    }

    // Step 2: read and decode on the main thread.
    std::vector<PackSlot> slots(terrain::TEXTURE_SLOT_COUNT);
    for (const terrain::TextureSlot& ts : terrain::TEXTURE_SLOTS) {
        PackSlot& slot = slots[static_cast<std::size_t>(ts.id)];
        slot.id = ts.id;
        slot.generated = ts.asset == nullptr;
        if (slot.generated) {
            continue;
        }
        const terrain::ManifestAsset* asset = manifest->find(ts.asset);
        const godot::String dir = root + godot::String(ts.asset) + "/";
        struct Want {
            terrain::MapKind kind;
            int channels;
            std::vector<std::uint8_t>* out;
        };
        const Want wants[] = {{terrain::MapKind::colour, 3, &slot.colour},
                              {terrain::MapKind::height, 1, &slot.height},
                              {terrain::MapKind::normal_gl, 3, &slot.normal},
                              {terrain::MapKind::roughness, 1, &slot.rough},
                              {terrain::MapKind::ao, 1, &slot.ao}};
        for (const Want& w : wants) {
            const terrain::ManifestFile* f = asset->file(w.kind);
            if (f == nullptr) {
                continue;  // only AO may be absent (manifest_structure_problem)
            }
            std::string problem;
            if (!decode(dir + to_godot(f->file), std::string(ts.asset) + "/" + f->file, *f, S, w.channels, *w.out,
                        real_.file_bytes, real_.read_usec, real_.decode_usec, real_.resized, problem)) {
                return fail(problem);
            }
        }
        ++real_.assets;
    }
    real_.resident_peak = std::max(real_.resident_peak, resident_now());

    if (!check_dir_.is_empty() && texture_compress_ == terrain::TextureCompress::none) {
        real_.decoded.resize(slots.size());
        for (const PackSlot& slot : slots) {
            real_.decoded[static_cast<std::size_t>(slot.id)] = {slot.colour, slot.height, slot.normal, slot.rough, slot.ao};
        }
    }
    // Step 3: pack on workers (plain C++ only); the main thread reads nothing
    // until every task has ended.
    std::uint64_t t0 = now_usec();
    PackJob job;
    job.size = S;
    job.slots = &slots;
    real_.threads = detail_threads_;
    if (detail_threads_ == 0) {
        for (std::size_t i = 0; i < slots.size(); ++i) {
            pack_task(&job, static_cast<uint32_t>(i));
        }
    } else {
        godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
        const int64_t id = pool->add_native_group_task(&pack_task, &job, static_cast<int>(slots.size()),
                                                       std::min(detail_threads_, static_cast<int>(slots.size())), true, "ground textures");
        pool->wait_for_group_task_completion(id);
    }
    real_.pack_usec = now_usec() - t0;
    real_.resident_peak = std::max(real_.resident_peak, resident_now());

    // Step 4: images, compression, textures (main thread).
    const bool keep = !check_dir_.is_empty();
    real_.albedo.resize(slots.size());
    real_.normal.resize(slots.size());
    real_.mean_lin.resize(slots.size());
    if (keep) {
        real_.albedo_images.resize(slots.size());
        real_.normal_images.resize(slots.size());
        real_.albedo_raw.resize(slots.size());
        real_.normal_raw.resize(slots.size());
    }
    for (PackSlot& slot : slots) {
        const auto k = static_cast<std::size_t>(slot.id);
        real_.mean_lin[k] = slot.mean_lin;
        for (int which = 0; which < 2; ++which) {
            std::vector<std::uint8_t>& bytes = which == 0 ? slot.albedo_out : slot.normal_out;
            godot::PackedByteArray data;
            data.resize(static_cast<int64_t>(bytes.size()));
            std::memcpy(data.ptrw(), bytes.data(), bytes.size());
            bytes = {};
            const godot::Ref<godot::Image> image = godot::Image::create_from_data(S, S, true, godot::Image::FORMAT_RGBA8, data);
            if (keep) {
                (which == 0 ? real_.albedo_raw : real_.normal_raw)[k] = image->duplicate();
            }
            t0 = now_usec();
            if (texture_compress_ == terrain::TextureCompress::bc3) {
                image->compress(godot::Image::COMPRESS_S3TC, godot::Image::COMPRESS_SOURCE_GENERIC);
            } else if (texture_compress_ == terrain::TextureCompress::bc7) {
                image->compress(godot::Image::COMPRESS_BPTC, godot::Image::COMPRESS_SOURCE_GENERIC);
            }
            real_.compress_usec += now_usec() - t0;
            t0 = now_usec();
            real_.video_bytes += static_cast<std::uint64_t>(image->get_data_size());
            const godot::Ref<godot::ImageTexture> texture = godot::ImageTexture::create_from_image(image);
            (which == 0 ? real_.albedo : real_.normal)[k] = texture;
            if (keep) {
                (which == 0 ? real_.albedo_images : real_.normal_images)[k] = image;
            }
            real_.assets_usec += now_usec() - t0;
        }
    }
    real_.resident_peak = std::max(real_.resident_peak, resident_now());
    real_.total_usec = now_usec() - t_start;
    real_.ok = true;
    return true;
}

void TerrainPreview::set_real_texture_assets(godot::Object* assets_object) {
    // 5.4 step 5: the 17 Terrain3D texture assets.
    godot::ClassDBSingleton* classes = godot::ClassDBSingleton::get_singleton();
    const auto& records = world_->biome_records();
    const bool macro = look7().macro;
    real_.clamped.clear();
    for (const terrain::TextureSlot& ts : terrain::TEXTURE_SLOTS) {
        const int id = ts.id;
        const auto k = static_cast<std::size_t>(id);
        const godot::Variant asset = classes->instantiate("Terrain3DTextureAsset");
        godot::Object* a = asset;
        if (a == nullptr) {
            continue;
        }
        const auto type = static_cast<terrain::GroundType>(terrain::slot_ground_id(id));
        std::array<float, 3> c{};
        if (ts.asset == nullptr) {
            terrain::GroundTexture mean;
            mean.mean_grey = mean_grey_[k];
            c = terrain::albedo_colour(type, mean, records);  // V3D-02 3.3's tint
        } else {
            const std::uint32_t rgb = terrain::ground_type_colour(type, records);
            c = terrain::tint_colour(real_.mean_lin[k], rgb, terrain::slot_ground_id(id), macro);
            if (terrain::tint_clamped(real_.mean_lin[k], rgb, terrain::slot_ground_id(id))) {
                real_.clamped.push_back(id);
            }
        }
        std::size_t src = k;
        if (water_new_ && id == static_cast<int>(terrain::BED_ID)) {
            // V3D-12 4.1: the bed under this stage's water takes the shore's
            // sand (slot 14) at a neutral mean of BED_TEXTURE_MEAN; the colour map gives it the
            // silt or gravel colour (V3D-02's generated water tile read near-white).
            src = 14;
            for (std::size_t ch = 0; ch < 3; ++ch) {
                c[ch] = static_cast<float>(terrain::BED_TEXTURE_MEAN / std::max(real_.mean_lin[src][ch], 1e-4));
            }
        }
        a->set("name", godot::String("ground ") + godot::String::num_int64(id) +
                           (ts.asset != nullptr ? godot::String(" ") + ts.asset : godot::String(src != k ? " bed" : " generated")));
        a->set("albedo_texture", real_.albedo[src]);
        a->set("normal_texture", real_.normal[src]);
        a->set("albedo_color", godot::Color(terrain::srgb_encode(c[0]), terrain::srgb_encode(c[1]), terrain::srgb_encode(c[2]), 1.0f));
        a->set("uv_scale", terrain::slot_uv_scale(terrain::TEXTURE_SLOTS[src]));
        a->set("detiling_rotation", ts.detile_rot);
        a->set("detiling_shift", ts.detile_shift);
        a->set("normal_depth", ground_relief_on() ? terrain::ground_normal_depth(id) : 1.0f);  // V3D-13 r13 4.9
        a->set("ao_strength", 0.5f);
        // V3D-13 r6 (4.7): rock_08 is too smooth for bare rock patches.
        a->set("roughness", ground_kinds_ && id == 15 ? terrain::PALE_ROUGHNESS_MOD : 0.0f);
        assets_object->call("set_texture_asset", id, asset);
    }
}

void TerrainPreview::apply_material_features() {
    // 7.2: projection with real textures; macro variation and dual scaling off.
    if (terrain_ == nullptr) {
        return;
    }
    const godot::Variant material = terrain_->get("material");
    if (godot::Object* m = material; m != nullptr) {
        m->set("projection_enabled", look7().projection);
        m->set("macro_variation_enabled", false);
        m->set("dual_scaling_enabled", false);
    }
    install_rock_shader();  // V3D-13 r7 4.7: the kinds' blend sharpness is in the rock shader patch
}

void TerrainPreview::install_rock_shader() {
    // V3D-13 r5 4.8: Terrain3D's generated shader with one insertion, as its
    // shader override; re-made after every feature change.
    rock_shading_status_ = terrain::ROCK_SHADING_OFF_STATUS;
    ground_relief_status_ = terrain::GROUND_RELIEF_OFF_STATUS;
    steep_on_ = false;
    steep_on_crest_ = false;
    ground_shader_.unref();
    ground_code_.clear();
    ground_applied_ = 0;
    const godot::Variant material = terrain_ != nullptr ? terrain_->get("material") : godot::Variant();
    godot::Object* m = material;
    if (m == nullptr) {
        return;
    }
    m->set("shader_override_enabled", false);
    // r13 (4.9): the ground relief rides in the same override, also without the rock's insertion.
    const bool rock = rock_shader_rock_on();
    const bool relief = ground_relief_on();
    if (!rock && !relief) {
        return;
    }
    godot::Ref<godot::Shader> shader;
    shader.instantiate();
    m->set("shader_override", shader);
    m->set("shader_override_enabled", true);  // Terrain3D fills the empty override with its generated code
    const std::string generated = to_utf8(shader->get_code());
    terrain::RockShaderParams params;
    params.seed = scene_.seed;
    params.rock = rock;
    params.relief = relief;
    params.kind_sharpness = ground_kinds_ ? terrain::KIND_BLEND_SHARPNESS : -1.0f;  // V3D-13 r7 4.7
    params.fissures = rock_fissures_;  // V3D-13 r11 4.8
    params.dip_pm = terrain::strata_dip_pm(scene_.seed);
    const auto& dir = terrain::DIR16[static_cast<std::size_t>(terrain::strata_dip(scene_.seed))];
    params.dx = dir[0];
    params.dz = dir[1];
    const terrain::RockShaderPatch patch = terrain::patch_rock_shader(generated, params);
    if (!patch.missing.empty()) {
        m->set("shader_override_enabled", false);
        rock_shading_status_ = terrain::rock_shading_missing_status(patch.missing);
        godot::UtilityFunctions::push_warning(to_godot("TerrainPreview: " + rock_shading_status_));
        return;
    }
    // V3D-13 r20 (20): the steep path (with Terrain3D's projection on) and the crest rounding.
    std::string code = patch.code;
    terrain::SteepShaderParams steep;
    // Engineer's aid (V3D-14 4): UNMAPPED_STEEP=off leaves Terrain3D's own projection (for measuring the steep path's cost).
    steep.steep = look7().projection && godot::OS::get_singleton()->get_environment("UNMAPPED_STEEP") != "off";
    steep.crest = crest_tex_.is_valid();
    steep.debug = godot::OS::get_singleton()->has_environment("UNMAPPED_STEEP_DEBUG");  // r21: the band painted, for measuring
    if (steep.steep || steep.crest) {
        terrain::RockShaderPatch sp = terrain::patch_steep_shader(code, steep);
        if (sp.missing.empty()) {
            code = std::move(sp.code);
            steep_on_ = steep.steep;
            steep_on_crest_ = steep.crest;
        } else {
            godot::UtilityFunctions::push_warning(to_godot("TerrainPreview: steep faces: not patched (anchor missing: " + sp.missing + ")"));
        }
    }
    // Engineer's aid (V3D-14 4): UNMAPPED_TERRAIN_SUB=<file> of lines
    // "old=>new" (backslash n and t for a line end and a tab) substitutes text in
    // the override (for measuring a part's cost).
    if (const godot::String file = godot::OS::get_singleton()->get_environment("UNMAPPED_TERRAIN_SUB"); !file.is_empty()) {
        godot::String c = to_godot(code);
        for (const godot::String& pair : godot::FileAccess::get_file_as_string(file).split("\n", false)) {
            const godot::PackedStringArray kv = pair.replace("\\n", "\n").replace("\\t", "\t").split("=>");
            if (kv.size() == 2) {
                godot::UtilityFunctions::print("TerrainPreview: terrain shader substitution (", c.count(kv[0]), " found)");
                c = c.replace(kv[0], kv[1]);
            }
        }
        code = to_utf8(c);
    }
    // V3D-16 r6 (part 1b): --cost-ground turns parts of the ground's shading
    // off (measuring only; with no part given the code is unchanged).
    ground_shader_ = shader;
    ground_code_ = code;
    // V3D-16 r7 (part 2a): --ground-blend-far, one control cell past a
    // distance (80 m by default since r11; 0: the code is untouched).
    ground_far_applied_ = 0.0f;
    if (ground_blend_far_ > 0.0f) {
        const terrain::GroundFarPatch fp = terrain::patch_ground_blend_far(code, ground_blend_far_, ground_far_pick_);
        if (fp.missing.empty()) {
            code = fp.code;
            ground_far_applied_ = ground_blend_far_;
            godot::UtilityFunctions::print("TerrainPreview: ground blend far: one control cell past ", static_cast<double>(ground_blend_far_),
                                           " m, faded in from ", static_cast<double>(ground_blend_far_ * terrain::GROUND_BLEND_FAR_BAND_START), " m; cell ",
                                           ground_far_pick_ == terrain::GroundFarPick::dither ? "dither" : "floor");
        } else {
            godot::UtilityFunctions::push_warning(to_godot("TerrainPreview: --ground-blend-far: not applied; anchors not found: " + fp.missing));
        }
    }
    // V3D-16 r8 (part 2b): --ground-equal-cells, after the far blend.
    ground_equal_applied_ = ground_equal_;
    if (ground_equal_ != terrain::GroundEqualMode::off) {
        const std::size_t before = code.size();
        code = ground_equal_apply(code, ground_equal_);
        if (code.size() != before) {
            godot::UtilityFunctions::print("TerrainPreview: ground equal cells: ", ground_equal_ == terrain::GroundEqualMode::show ? "show" : "on");
        }
    }
    if ((cost_ground_ & ~terrain::ground_bit(terrain::GroundPart::mesh)) != 0) {
        const terrain::GroundPatch gp = terrain::patch_cost_ground(code, cost_ground_);
        godot::UtilityFunctions::print("TerrainPreview: --cost-ground: ", static_cast<int64_t>(gp.replaced), " substitutions",
                                       gp.missing.empty() ? godot::String() : to_godot("; not found: " + gp.missing));
        code = gp.code;
        ground_applied_ = cost_ground_ & ~terrain::ground_bit(terrain::GroundPart::mesh);
    }
    shader->set_code(to_godot(code));
    // Engineer's aid (V3D-14 4): UNMAPPED_SHADER_DUMP=<file> writes the override's code.
    if (const godot::String dump = godot::OS::get_singleton()->get_environment("UNMAPPED_SHADER_DUMP"); !dump.is_empty()) {
        if (const godot::Ref<godot::FileAccess> f = godot::FileAccess::open(dump, godot::FileAccess::WRITE); f.is_valid()) {
            f->store_string(to_godot(code));
        }
    }
    if (steep_on_crest_) {
        const float n = static_cast<float>(alpine_.n);
        // Cell (i, j) lies at world (16 (i - n/2), 16 (j - n/2)); texel centres at (i + 0.5) / n.
        m->call("set_shader_param", godot::StringName(terrain::CREST_PARAM.data()), crest_tex_);
        m->call("set_shader_param", godot::StringName(terrain::CREST_MAP_PARAM.data()),
                godot::Vector3(1.0f / (16.0f * n), 0.5f + 0.5f / n, terrain::CREST_STRENGTH));
    }
    if (relief) {
        // r13 (4.9): the relief field (gradient, cavity, height), made once, mipmapped.
        if (ground_relief_tex_.is_null()) {
            const std::vector<std::uint8_t> texels = terrain::ground_relief_texels();
            godot::PackedByteArray bytes;
            bytes.resize(static_cast<int64_t>(texels.size()));
            std::memcpy(bytes.ptrw(), texels.data(), texels.size());
            const godot::Ref<godot::Image> image =
                godot::Image::create_from_data(terrain::GROUND_RELIEF_SIZE, terrain::GROUND_RELIEF_SIZE, false, godot::Image::FORMAT_RGBA8, bytes);
            image->generate_mipmaps();
            ground_relief_tex_ = godot::ImageTexture::create_from_image(image);
        }
        m->call("set_shader_param", godot::StringName(terrain::GROUND_RELIEF_PARAM.data()), ground_relief_tex_);
        ground_relief_status_ = terrain::GROUND_RELIEF_ON_STATUS;
    }
    if (!rock) {
        return;
    }
    if (rock_fissures_) {
        // r11: the fissures' noise texture (value, derivatives, a second value), made once.
        if (fissure_noise_.is_null()) {
            const std::vector<float> texels = terrain::fissure_noise_texels();
            godot::PackedByteArray bytes;
            bytes.resize(static_cast<int64_t>(texels.size() * sizeof(float)));
            std::memcpy(bytes.ptrw(), texels.data(), texels.size() * sizeof(float));
            const godot::Ref<godot::Image> image = godot::Image::create_from_data(terrain::FISSURE_NOISE_SIZE, terrain::FISSURE_NOISE_SIZE, false,
                                                                                  godot::Image::FORMAT_RGBAF, bytes);
            fissure_noise_ = godot::ImageTexture::create_from_image(image);
        }
        m->call("set_shader_param", godot::StringName(terrain::FISSURE_NOISE_PARAM.data()), fissure_noise_);
    }
    rock_shading_status_ = rock_fissures_ ? terrain::ROCK_SHADING_ON_STATUS : terrain::ROCK_SHADING_NO_FISSURES_STATUS;
}

void TerrainPreview::count_rock_overlays(std::span<const std::uint32_t> control) {
    rock_counts_ = {0, 0, 0};
    for (const std::uint32_t v : control) {
        const std::uint32_t overlay = (v >> 22) & 0x1Fu;
        const std::uint32_t blend = (v >> 14) & 0xFFu;
        if (blend == 0) {
            continue;
        }
        rock_counts_[0] += overlay == 11 ? 1u : 0u;
        rock_counts_[1] += overlay == 15 ? 1u : 0u;
        rock_counts_[2] += overlay == 16 ? 1u : 0u;
    }
}

std::string TerrainPreview::textures_bench_line() const {
    if (!scene_.real_textures || !real_.ok) {
        return {};
    }
    const char* format = real_.compress == terrain::TextureCompress::bc3   ? "BC3"
                         : real_.compress == terrain::TextureCompress::bc7 ? "BC7"
                                                                           : "RGBA8";
    std::string clamped;
    for (const int id : real_.clamped) {
        clamped += (clamped.empty() ? "" : ",") + std::to_string(id);
    }
    return "textures: real " + std::to_string(real_.assets) + " at " + std::to_string(real_.size) + " " + format + "; files " +
           terrain::one_decimal(static_cast<double>(real_.file_bytes) / 1e6) + " MB read " + ms1(real_.read_usec) +
           " ms, decode " + ms1(real_.decode_usec) + " ms (" + std::to_string(real_.resized) + " resized), pack " +
           ms1(real_.pack_usec) + " ms (" + std::to_string(real_.threads) + " threads), compress " + ms1(real_.compress_usec) +
           " ms, assets " + ms1(real_.assets_usec) + " ms; video estimate " +
           terrain::one_decimal(static_cast<double>(real_.video_bytes) / 1e6) + " MB; tints clamped " +
           (clamped.empty() ? std::string("none") : clamped) + "; total " + ms1(real_.total_usec) + " ms, resident peak " +
           std::to_string(real_.resident_peak / 1000000) + " MB";
}

std::string TerrainPreview::rock_bench_line() const {
    const std::uint64_t all = rock_counts_[0] + rock_counts_[1] + rock_counts_[2];
    if (all == 0) {
        return {};
    }
    auto pct = [all](std::uint64_t v) {
        const std::uint64_t t = terrain::tenths_of(v, all);
        return std::to_string(t / 10) + "." + std::to_string(t % 10) + "%";
    };
    return "rock patches: 11 " + pct(rock_counts_[0]) + ", 15 " + pct(rock_counts_[1]) + ", 16 " + pct(rock_counts_[2]) +
           " of rock-overlaid vertices";
}

}  // namespace unmapped
