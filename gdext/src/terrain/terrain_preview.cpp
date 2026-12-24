#include "terrain/ground_relief.hpp"
#include "terrain/terrain_preview.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <span>
#include <string>
#include <utility>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/class_db_singleton.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/performance.hpp>
#include <godot_cpp/classes/procedural_sky_material.hpp>
#include <godot_cpp/classes/sky.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/scene_tree_timer.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/look.hpp"
#include "terrain/placeholder_meshes.hpp"
#include "terrain/terrain_check.hpp"
#include "world_layer.hpp"

namespace unmapped {

namespace {

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size()));
}

std::uint64_t now_usec() {
    return godot::Time::get_singleton()->get_ticks_usec();
}

godot::String ms(std::uint64_t usec) {
    return to_godot(terrain::one_decimal(static_cast<double>(usec) / 1000.0));
}

bool is_headless() {
    return godot::DisplayServer::get_singleton()->get_name() == "headless";
}

// A flat 64 x 64 RGBA8 image with mipmaps (5.3: texture asset 0).
godot::Ref<godot::ImageTexture> flat_texture(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    const godot::Ref<godot::Image> image = godot::Image::create_empty(64, 64, false, godot::Image::FORMAT_RGBA8);
    image->fill(godot::Color(static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f,
                             static_cast<float>(b) / 255.0f, static_cast<float>(a) / 255.0f));
    image->generate_mipmaps();
    return godot::ImageTexture::create_from_image(image);
}

godot::Color rgb_colour(std::uint32_t rgb) {
    return godot::Color(static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
                        static_cast<float>(rgb & 0xFF) / 255.0f);
}

// An RGBA8 256 x 256 image with mipmaps from bytes (V3D-02 3.2).
godot::Ref<godot::ImageTexture> rgba_texture(const std::vector<std::uint8_t>& bytes, int size) {
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(bytes.size()));
    std::memcpy(data.ptrw(), bytes.data(), bytes.size());
    const godot::Ref<godot::Image> image = godot::Image::create_from_data(size, size, false, godot::Image::FORMAT_RGBA8, data);
    image->generate_mipmaps();
    return godot::ImageTexture::create_from_image(image);
}

godot::Color srgb_byte_colour(std::uint32_t rgba) {
    return godot::Color(static_cast<float>((rgba >> 24) & 0xFF) / 255.0f, static_cast<float>((rgba >> 16) & 0xFF) / 255.0f,
                        static_cast<float>((rgba >> 8) & 0xFF) / 255.0f, static_cast<float>(rgba & 0xFF) / 255.0f);
}

// A PackedScene of one vegetation kind built in code (V3D-02 9.1 step 3): a
// Node3D root with one MeshInstance3D child per LOD, MeshLOD0 and MeshLOD1,
// owned by the root.
godot::Ref<godot::PackedScene> vegetation_scene(int kind, const godot::Ref<godot::StandardMaterial3D>& material,
                                                 std::array<godot::Ref<godot::ArrayMesh>, 2>& meshes,
                                                 const terrain::Look& look) {
    godot::Node3D* root = memnew(godot::Node3D);
    root->set_name(terrain::VEGETATION_KINDS_INFO[static_cast<std::size_t>(kind)].name);
    for (int lod = 0; lod < terrain::lod_count(kind); ++lod) {
        const terrain::MeshData data = terrain::build_mesh(kind, lod, look);
        godot::PackedVector3Array vertices;
        godot::PackedVector3Array normals;
        godot::PackedColorArray colours;
        const std::size_t count = data.colours.size();
        vertices.resize(static_cast<int64_t>(count));
        normals.resize(static_cast<int64_t>(count));
        colours.resize(static_cast<int64_t>(count));
        for (std::size_t v = 0; v < count; ++v) {
            const auto i = static_cast<int64_t>(v);
            vertices.set(i, godot::Vector3(data.positions[3 * v], data.positions[3 * v + 1], data.positions[3 * v + 2]));
            normals.set(i, godot::Vector3(data.normals[3 * v], data.normals[3 * v + 1], data.normals[3 * v + 2]));
            colours.set(i, srgb_byte_colour(data.colours[v]));
        }
        godot::Array arrays;
        arrays.resize(godot::Mesh::ARRAY_MAX);
        arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
        arrays[godot::Mesh::ARRAY_NORMAL] = normals;
        arrays[godot::Mesh::ARRAY_COLOR] = colours;
        godot::Ref<godot::ArrayMesh> mesh;
        mesh.instantiate();
        mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
        mesh->surface_set_material(0, material);
        meshes[static_cast<std::size_t>(lod)] = mesh;
        godot::MeshInstance3D* instance = memnew(godot::MeshInstance3D);
        instance->set_name(godot::String("MeshLOD") + godot::String::num_int64(lod));
        instance->set_mesh(mesh);
        root->add_child(instance);
        instance->set_owner(root);
    }
    godot::Ref<godot::PackedScene> scene;
    scene.instantiate();
    scene->pack(root);
    memdelete(root);
    return scene;
}

constexpr float MOUSE_DEG_PER_PIXEL = 0.15f;
constexpr float ARROW_YAW_DEG_PER_S = 90.0f;
constexpr float ARROW_PITCH_DEG_PER_S = 60.0f;

template <class T>
T* find_part(godot::Node* owner, const char* name) {
    godot::Node* node = owner->get_node_or_null(godot::NodePath(godot::String("%") + name));
    T* part = godot::Object::cast_to<T>(node);
    if (part == nullptr) {
        godot::UtilityFunctions::printerr("TerrainPreview: the scene has no node %", name, " of the expected type");
    }
    return part;
}

}  // namespace

void TerrainPreview::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("open_world", "path"), &TerrainPreview::open_world);
    godot::ClassDB::bind_method(godot::D_METHOD("get_status_text"), &TerrainPreview::status_text);
}

godot::String TerrainPreview::status_text() const {
    godot::String text;
    for (std::size_t i = 0; i < status_lines_.size(); ++i) {
        if (i > 0) {
            text += "\n";
        }
        text += status_lines_[i];
    }
    return text;
}

TerrainPreview::~TerrainPreview() {
    for (std::thread& t : vr_shot_workers_) {  // headset feedback 4 (Q)
        if (t.joinable()) {
            t.join();
        }
    }
    // _exit_tree has waited for every task; this is a last guard for a
    // preview freed outside the tree.
    for (NearSlot& slot : near_slots_) {
        if (slot.busy) {
            godot::WorkerThreadPool::get_singleton()->wait_for_task_completion(slot.task);
            slot.busy = false;
        }
    }
}

void TerrainPreview::_exit_tree() {
    // V3D-03 7.1: every worker task is finished before the scene exits.
    check_run_.reset();
    exiting_ = true;
    perf_watchdog_.reset();
    stereo_close();
    // V3D-11 10: the summary line also when the window is closed (after
    // the screenshot workers, whose count it holds).
    vr_shot_drain(true);
    vr_print_summary();
    walk_print_summary();  // V3D-15 8.1
    walk_close();
    trace_finish();  // a flat run's trace (a VR run's is finished with its summary)
    vr_measure_close();
    vr_session_.drop();
    cover_close();
    mist_close();  // V3D-14 7.5
    precip_close();  // V3D-14 r21 8.4: the drops' height map task reads the field
    near_close();
    crags_close();
}

void TerrainPreview::_ready() {
    jump_cap_on_ = godot::OS::get_singleton()->get_environment("UNMAPPED_JUMP_CAP") != "off";  // V3D-14 4.4 lever 3
    if (godot::Engine::get_singleton()->is_editor_hint()) {
        set_process(false);
        set_process_unhandled_input(false);
        return;
    }
    camera_ = find_part<godot::Camera3D>(this, "Camera");
    {
        // Once per process (the server's list is for the editor only).
        static bool camera_global_added = false;
        if (!camera_global_added) {
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(CAMERA_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_VEC3,
                                                                                godot::Vector3());
            // V3D-10 8.2: the LOD switch scale (--lod-scale), 1 at flat.
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(LOD_SCALE_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_FLOAT,
                                                                                1.0f);
            // Headset feedback 3 (M): the model-to-impostor switch's own scale.
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(IMPOSTOR_SCALE_GLOBAL,
                                                                                godot::RenderingServer::GLOBAL_VAR_TYPE_FLOAT, 1.0f);
            // V3D-16 part 9: 1 where a model's lod1_shade is in force (lod1_shade_share).
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(LOD1_SHADE_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_FLOAT,
                                                                                0.0f);
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(SUN_TOWARD_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_VEC3,
                                                                                godot::Vector3());
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(SNOW_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_VEC3,
                                                                                godot::Vector3(0.8f, 0.8f, 0.8f));
            // V3D-14 R4: the stage clock (seconds), read by every moving shader.
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(WIND_TIME_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_FLOAT,
                                                                                0.0f);
            // V3D-16 r9: the sky's haze in sky mode (linear fog colour, strength in a).
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(terrain::SKY_HAZE_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_VEC4,
                                                                                godot::Vector4());
            // V3D-14 7.1 (r11): the wind (set only on change, wind_set_globals).
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(WIND_DIR_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_VEC2,
                                                                                godot::Vector2(0.0f, -1.0f));
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(WIND_STRENGTH_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_FLOAT,
                                                                                0.0f);
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(WIND_RADIUS_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_FLOAT,
                                                                                0.0f);
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(WIND_SHADOWS_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_FLOAT,
                                                                                1.0f);
            // V3D-14 5.11 (r19): the clouds' drift, km on the cloud plane.
            godot::RenderingServer::get_singleton()->global_shader_parameter_add(CLOUD_OFF_GLOBAL, godot::RenderingServer::GLOBAL_VAR_TYPE_VEC2,
                                                                                godot::Vector2());
            camera_global_added = true;
        }
    }
    sea_ = find_part<godot::MeshInstance3D>(this, "Sea");
    hud_ = find_part<godot::Label>(this, "Hud");
    status_ = find_part<godot::Label>(this, "Status");
    open_button_ = find_part<godot::Button>(this, "OpenButton");
    open_dialog_ = find_part<godot::FileDialog>(this, "OpenDialog");
    sun_ = find_part<godot::DirectionalLight3D>(this, "Sun");
    if (camera_ == nullptr || sea_ == nullptr || hud_ == nullptr || status_ == nullptr || open_button_ == nullptr ||
        open_dialog_ == nullptr || sun_ == nullptr) {
        get_tree()->quit(1);
        return;
    }
    open_button_->connect("pressed", callable_mp(this, &TerrainPreview::on_open_pressed));
    open_dialog_->connect("file_selected", callable_mp(this, &TerrainPreview::on_file_selected));
    camera_->set_near(1.0f);

    // V3D-11 6: --vr's options first; without --vr the arguments pass unchanged.
    parse_options(vr_parse(godot::OS::get_singleton()->get_cmdline_user_args()));
    atmosphere_ready();  // V3D-14 part 1: the moon and the sky shader
    if (!picture_pairs_.empty() && !refused_) {
        get_tree()->quit(run_picture_diff());  // V3D-10 9.2: no world
        return;
    }
    if (!refused_) {
        apply_quality_runtime();
        if (stereo_size_) {
            stereo_open();
        }
        if (vr_.vr) {
            vr_start();  // V3D-11 3.3, before the world loads
        }
    }
    // Headset feedback 4 (R): a refusal at the start ends every run with
    // status 1 (it used to leave an interactive run open, which under
    // --xr-mode on meant OpenXR running with no XR viewport); with --vr so
    // does a run with no world or one that cannot be shown.
    if (refused_) {
        show_status();
        start_failed();
        return;
    }
    if (world_path_.is_empty()) {
        status_lines_ = {NO_WORLD_TEXT};
        show_status();
        if (scripted_ || vr_.vr) {
            godot::UtilityFunctions::printerr(NO_WORLD_TEXT);
            start_failed();
        }
        return;
    }
    const bool shown = open_world(world_path_);
    if (refused_) {
        start_failed();
        return;
    }
    if (!check_dir_.is_empty()) {
        // The check runs even when nothing could be shown (T5); after a few
        // frames, once Terrain3D has processed its first frame.
        get_tree()->create_timer(0.25)->connect("timeout", callable_mp(this, &TerrainPreview::run_check_deferred));
        return;
    }
    if (!shown && (scripted_ || vr_.vr || !replay_path_.empty())) {
        godot::UtilityFunctions::printerr(status_text());
        start_failed();
    }
}

void TerrainPreview::start_failed() {
    if (vr_session_.iface().is_valid()) {
        vr_exit_code_ = 1;
        vr_quit();  // uninitialises the XR interface
        return;
    }
    get_tree()->quit(1);
}

void TerrainPreview::refuse(const godot::String& text) {
    refused_ = true;
    status_lines_.push_back(text);
    godot::UtilityFunctions::printerr(text);
}

void TerrainPreview::parse_options(const godot::PackedStringArray& args) {
    auto number = [](const godot::String& text, float& out) {
        if (!text.is_valid_float()) {
            return false;
        }
        out = static_cast<float>(text.to_float());
        return std::isfinite(out);
    };
    godot::String size_w;
    godot::String size_h;
    for (int64_t i = 0; i < args.size(); ++i) {
        const godot::String arg = args[i];
        const bool has_one = i + 1 < args.size();
        if (parse_water_option(args, i)) {
            continue;  // V3D-12 8.1
        }
        if (arg == "--at") {
            if (i + 2 >= args.size() || !args[i + 1].is_valid_int() || !args[i + 2].is_valid_int()) {
                refuse("--at needs two cells");
                i = std::min<int64_t>(i + 2, args.size());
                continue;
            }
            opt_at_ = std::make_pair(static_cast<int>(args[i + 1].to_int()), static_cast<int>(args[i + 2].to_int()));
            i += 2;
        } else if (arg == "--alt" && has_one) {
            float v = 0.0f;
            const godot::String text = args[++i];
            if (number(text, v)) {
                opt_alt_ = v;
            } else {
                refuse("--alt " + text + ": not a number");
            }
        } else if (arg == "--heading" && has_one) {
            float v = 0.0f;
            const godot::String text = args[++i];
            if (number(text, v)) {
                opt_heading_ = v;
            } else {
                refuse("--heading " + text + ": not a number");
            }
        } else if (arg == "--pitch" && has_one) {
            float v = 0.0f;
            const godot::String text = args[++i];
            if (number(text, v) && v >= -89.0f && v <= 89.0f) {
                opt_pitch_ = v;
            } else {
                refuse("--pitch " + text + ": not between -89 and 89");
            }
        } else if (arg == "--speed" && has_one) {
            const godot::String text = args[++i];
            float v = 0.0f;
            std::optional<int> index;
            if (number(text, v)) {
                for (std::size_t k = 0; k < terrain::SPEEDS.size(); ++k) {
                    if (terrain::SPEEDS[k] == v) {
                        index = static_cast<int>(k);
                    }
                }
            }
            // V3D-15 7: 2 and 5 too; the value sets the flat walk's fly speed.
            const std::optional<int> fly = number(text, v) ? terrain::fly_speed_index(static_cast<double>(v)) : std::nullopt;
            if (index) {
                opt_speed_index_ = index;
            }
            if (fly) {
                opt_fly_index_ = fly;
            } else {
                refuse("--speed " + text + terrain::WALK_SPEED_REFUSAL);
            }
        } else if (arg == "--walk") {
            walk_opts_.walk = true;  // V3D-15 7
        } else if (arg == "--fullscreen") {
            walk_opts_.fullscreen = true;
        } else if (arg == "--no-collide") {
            walk_opts_.no_collide = true;
        } else if (arg == "--shot-dir") {
            if (!has_one) {
                refuse("--shot-dir needs a directory");
            } else {
                walk_opts_.shot_dir_given = true;
                walk_opts_.shot_dir = to_utf8(args[++i]);
            }
        } else if (arg == "--walk-rules" && has_one) {
            // r5: pictures only: "r4" builds trees, stumps and logs as before 16.1 and 16.2.
            const std::string r = to_utf8(args[++i]);
            if (r == "r4") {
                walk_low_wood_ = false;
                walk_min_thick_ = 0.0;
            } else if (r != "r5") {
                refuse("--walk-rules " + args[i] + ": r4 or r5");
            }
        } else if (arg == "--walk-script" && has_one) {
            walk_opts_.script = to_utf8(args[++i]);  // r3: keys from a file (a --walk run)
        } else if (arg == "--walk-probe" && i + 2 < args.size()) {
            // r4: a check-only point (world X Z) whose rock T287 walks first.
            walk_probe_ = std::array<double, 2>{args[i + 1].to_float(), args[i + 2].to_float()};
            i += 2;
        } else if (arg == "--walk-check") {
            // V3D-15 11.2: a --check run of T250 to T253 (check only).
        } else if (arg == "--size" && i + 2 < args.size()) {
            size_w = args[i + 1];
            size_h = args[i + 2];
            i += 2;
        } else if (arg == "--screenshot" && has_one) {
            screenshot_path_ = args[++i];
        } else if (arg == "--shot-sequence") {
            // Second tuning round: <n> screenshots <step> m apart along the
            // heading, at the same altitude (to look for a LOD front in
            // motion); files <screenshot>-<k>.png.
            const godot::String a1 = i + 1 < args.size() ? args[i + 1] : godot::String();
            const godot::String a2 = i + 2 < args.size() ? args[i + 2] : godot::String();
            const int64_t n = a1.is_valid_int() ? a1.to_int() : -1;
            if (n >= 2 && n <= 64 && a2.is_valid_float() && a2.to_float() > 0.0) {
                shot_count_ = static_cast<int>(n);
                shot_step_ = static_cast<float>(a2.to_float());
                i += 2;
            } else {
                refuse("--shot-sequence " + a1 + " " + a2 + ": a count from 2 to 64 and a positive step in metres");
            }
        } else if (arg == "--sway") {
            // V3D-12 headset feedback 2: <n> consecutive frames with a small
            // head sway (files <screenshot>-sway-<k>.png), to measure the sea.
            const godot::String a1 = i + 1 < args.size() ? args[i + 1] : godot::String();
            const int64_t n = a1.is_valid_int() ? a1.to_int() : -1;
            if (n >= 2 && n <= 600) {
                sway_count_ = static_cast<int>(n);
                ++i;
            } else {
                refuse("--sway " + a1 + ": a count from 2 to 600");
            }
        } else if (arg == "--at-m") {
            // V3D-12 headset feedback 2: the start in metres (a headset shot's head).
            const godot::String a1 = i + 1 < args.size() ? args[i + 1] : godot::String();
            const godot::String a2 = i + 2 < args.size() ? args[i + 2] : godot::String();
            if (a1.is_valid_float() && a2.is_valid_float()) {
                opt_at_m_ = std::array<float, 2>{static_cast<float>(a1.to_float()), static_cast<float>(a2.to_float())};
                i += 2;
            } else {
                refuse("--at-m " + a1 + " " + a2 + ": two numbers in metres");
            }
        } else if (arg == "--bench") {
            bench_ = true;
        } else if (arg == "--foot-report") {
            foot_report_ = true;  // headset feedback 2, test only
        } else if (arg == "--perf") {
            // V3D-10 6.1.
            const godot::String text = has_one ? args[++i] : godot::String();
            const auto paths = terrain::parse_perf_paths(to_utf8(text));
            if (paths) {
                perf_ = true;
                perf_paths_ = *paths;
            } else {
                refuse("--perf " + text + terrain::PERF_PATHS_REFUSAL);
            }
        } else if (arg == "--perf-frames") {
            // As built: at most n frames a path (the check's T103).
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<int> v = terrain::parse_int_range(to_utf8(text), 1, 100000);
            if (v) {
                perf_frames_cap_ = *v;
            } else {
                refuse("--perf-frames " + text + ": a whole number from 1 to 100000");
            }
        } else if (arg == "--perf-display") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "real" || text == "virtual") {
                perf_virtual_ = text == "virtual";
            } else {
                refuse("--perf-display " + text + ": real or virtual");
            }
        } else if (arg == "--picture-diff") {
            // V3D-10 9.2: pairs of PNG files, compared without a world.
            if (i + 2 < args.size()) {
                picture_pairs_.push_back(args[i + 1]);
                picture_pairs_.push_back(args[i + 2]);
                i += 2;
            } else {
                refuse("--picture-diff needs two PNG files");
            }
        } else if (arg == "--quality") {
            // V3D-10 8.1.
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<terrain::Quality> v = terrain::parse_quality(to_utf8(text));
            if (v) {
                quality_ = *v;
            } else {
                refuse("--quality " + text + terrain::QUALITY_REFUSAL);
            }
        } else if (arg == "--look-v3d09") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (terrain::parse_look_v3d09(to_utf8(text))) {
                look_v3d09_ = true;
            } else if (to_utf8(text) == "reeds") {
                look_v3d09_reeds_ = true;  // round 2: reeds as V3D-09 placed them, nothing else
            } else {
                refuse("--look-v3d09 " + text + terrain::LOOK_V3D09_REFUSAL);
            }
        } else if (arg == "--stereo-proxy") {
            // V3D-10 7.1: an optional <w>x<h>.
            stereo_size_ = std::array<int, 2>{terrain::STEREO_DEFAULT_WIDTH, terrain::STEREO_DEFAULT_HEIGHT};
            if (has_one && !args[i + 1].begins_with("--") && !args[i + 1].begins_with("/") && args[i + 1].length() > 0 &&
                args[i + 1][0] >= '0' && args[i + 1][0] <= '9') {
                const godot::String text = args[++i];
                const auto v = terrain::parse_stereo_size(to_utf8(text));
                if (v) {
                    stereo_size_ = *v;
                } else {
                    refuse("--stereo-proxy " + text + terrain::STEREO_SIZE_REFUSAL);
                }
            }
        } else if (arg == "--shadow-distance" || arg == "--far-end" || arg == "--lod-scale" || arg == "--render-scale" ||
                   arg == "--impostor-scale") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::string t = to_utf8(text);
            if (arg == "--shadow-distance") {
                qover_.shadow_distance = terrain::parse_int_range(t, 200, 3000);
                if (!qover_.shadow_distance) {
                    refuse(arg + godot::String(" ") + text + terrain::SHADOW_DISTANCE_REFUSAL);
                }
            } else if (arg == "--far-end") {
                qover_.far_end = terrain::parse_int_range(t, 1000, 6000);
                if (!qover_.far_end) {
                    refuse(arg + godot::String(" ") + text + terrain::FAR_END_REFUSAL);
                }
            } else if (arg == "--impostor-scale") {
                qover_.impostor_scale = terrain::parse_int_range(t, 100, 2000);
                if (!qover_.impostor_scale) {
                    refuse(arg + godot::String(" ") + text + terrain::IMPOSTOR_SCALE_REFUSAL);
                }
            } else if (arg == "--lod-scale") {
                qover_.lod_scale = terrain::parse_int_range(t, 100, 2000);
                if (!qover_.lod_scale) {
                    refuse(arg + godot::String(" ") + text + terrain::LOD_SCALE_REFUSAL);
                }
            } else {
                qover_.render_scale = terrain::parse_int_range(t, 500, 1000);
                if (!qover_.render_scale) {
                    refuse(arg + godot::String(" ") + text + terrain::RENDER_SCALE_REFUSAL);
                }
            }
        } else if (arg == "--small-plant-shadows") {
            // V3D-16 r13: small plants cast the sun's shadow near the viewer only.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_small_plant_shadows(to_utf8(text))) {
                small_shadows_m_ = *v;
                small_shadows_given_ = true;
            } else {
                refuse("--small-plant-shadows " + text + terrain::SMALL_PLANT_SHADOWS_REFUSAL);
            }
        } else if (arg == "--vr-lean") {
            // V3D-16 r13: four values at once; an option after it overrides its value.
            // r17: an optional on or off. The set is the start of quality vr
            // in the headset and under the stereo proxy (see below); off
            // starts such a run with the level's own values.
            bool on = true;
            if (has_one && (args[i + 1] == "on" || args[i + 1] == "off")) {
                on = args[++i] == "on";
            }
            if (on) {
                if (!lean_seen_) {
                    lean_off_set_ = terrain::lean_of(qover_, small_shadows_m_);
                }
                lean_seen_ = true;
                terrain::lean_into(qover_, small_shadows_m_, terrain::lean_default(), true);
            } else {
                if (lean_seen_) {
                    terrain::lean_into(qover_, small_shadows_m_, lean_off_set_, false);  // the last one given holds
                }
                lean_seen_ = false;
            }
            lean_given_ = true;
        } else if (arg == "--vr-lean-at") {
            // A measuring aid: --vr-lean switched (on, or off after --vr-lean) at that drawn frame.
            const godot::String text = has_one ? args[++i] : godot::String();
            lean_at_.clear();
            const godot::PackedStringArray items = text.split(",", true);
            for (int64_t k = 0; k < items.size(); ++k) {
                const auto v = terrain::parse_int_range(to_utf8(items[k]), 1, 1000000);
                if (!v || (!lean_at_.empty() && *v <= lean_at_.back())) {
                    lean_at_.clear();
                    break;
                }
                lean_at_.push_back(*v);
            }
            if (lean_at_.empty()) {
                refuse("--vr-lean-at " + text + ": a comma list of rising frame numbers from 1 to 1000000");
            }
        } else if (arg == "--shadow-splits") {
            const godot::String text = has_one ? args[++i] : godot::String();
            qover_.shadow_splits = terrain::parse_shadow_splits(to_utf8(text));
            if (!qover_.shadow_splits) {
                refuse("--shadow-splits " + text + terrain::SHADOW_SPLITS_REFUSAL);
            }
        } else if (arg == "--ssao") {
            const godot::String text = has_one ? args[++i] : godot::String();
            qover_.ssao = terrain::parse_on_off(to_utf8(text));
            if (!qover_.ssao) {
                refuse("--ssao " + text + terrain::ON_OFF_REFUSAL);
            }
        } else if (arg == "--alpha-edge") {
            const godot::String text = has_one ? args[++i] : godot::String();
            qover_.alpha_edge = terrain::parse_alpha_edge(to_utf8(text));
            if (!qover_.alpha_edge) {
                refuse("--alpha-edge " + text + terrain::ALPHA_EDGE_REFUSAL);
            }
        } else if (arg == "--check" && has_one) {
            check_dir_ = args[++i];
        } else if (arg == "--expect-terrain3d" && has_one) {
            expect_terrain3d_ = args[++i];
            if (expect_terrain3d_ != "present" && expect_terrain3d_ != "absent") {
                refuse("--expect-terrain3d " + expect_terrain3d_ + ": present or absent");
            }
        } else if (arg == "--no-terrain3d") {
            no_terrain3d_ = true;
        } else if (arg == "--flat-colours") {
            flat_colours_ = true;
        } else if (arg == "--no-trees") {
            no_trees_ = true;
        } else if (arg == "--instance-cap" && has_one) {
            const godot::String text = args[++i];
            const int64_t v = text.is_valid_int() ? text.to_int() : -1;
            if (v >= 0 && v <= static_cast<int64_t>(terrain::MAX_INSTANCE_CAP)) {
                instance_cap_ = static_cast<std::uint64_t>(v);
                instance_cap_given_ = true;
                qover_.instance_cap = instance_cap_;
            } else {
                refuse("--instance-cap " + text + ": not a whole number from 0 to 4000000");
            }
        } else if (crags_option(arg, args, i, has_one)) {
            // V3D-13 part 13b: --no-crags, --crag-density, --crag-far-end
        } else if (arg == "--rock-relief" && has_one) {
            const std::string v = to_utf8(args[++i]);
            if (const std::optional<bool> on = terrain::parse_rock_relief(v)) {
                rock_relief_ = *on;
            } else {
                refuse(to_godot(terrain::rock_relief_refusal(v)));
            }
        } else if (arg == "--rock-shading" && has_one) {
            const std::string v = to_utf8(args[++i]);
            if (const std::optional<bool> on = terrain::parse_on_off(v)) {
                rock_shading_ = *on;
            } else {
                refuse(to_godot(terrain::rock_shading_refusal(v)));
            }
        } else if (arg == "--rock-fissures" && has_one) {
            const std::string v = to_utf8(args[++i]);
            if (const std::optional<bool> on = terrain::parse_on_off(v)) {
                rock_fissures_ = *on;
            } else {
                refuse(to_godot(terrain::rock_fissures_refusal(v)));
            }
        } else if (arg == "--ground-relief" && has_one) {
            const std::string v = to_utf8(args[++i]);
            if (const std::optional<bool> on = terrain::parse_on_off(v)) {
                ground_relief_ = *on;
            } else {
                refuse(to_godot(terrain::ground_relief_refusal(v)));
            }
        } else if (arg == "--tree-line" && has_one) {
            const std::string v = to_utf8(args[++i]);
            if (const std::optional<bool> on = terrain::parse_on_off(v)) {
                tree_line_ = *on;
            } else {
                refuse(to_godot("--tree-line " + v + ": on or off"));
            }
        } else if (arg == "--ground-kinds" && has_one) {
            const std::string v = to_utf8(args[++i]);
            if (const std::optional<bool> on = terrain::parse_on_off(v)) {
                ground_kinds_ = *on;
            } else {
                refuse(to_godot(terrain::ground_kinds_refusal(v)));
            }
        } else if (arg == "--look-v3d12" && has_one) {
            const std::string v = to_utf8(args[++i]);
            if (terrain::parse_look_v3d12(v)) {
                look_v3d12_mountains_ = true;
            } else {
                refuse(to_godot(terrain::look_v3d12_refusal(v)));
            }
        } else if (arg == "--relief" && has_one) {
            const godot::String text = args[++i];
            std::string problem;
            if (const std::optional<float> k = terrain::parse_relief(to_utf8(text), problem)) {
                relief_ = terrain::relief_of_option(*k);
            } else {
                refuse(to_godot(problem));
            }
        } else if (arg == "--trace" || arg == "--replay" || arg == "--replay-log") {
            // The frame trace (terrain_preview_trace.cpp).
            if (!has_one || args[i + 1].begins_with("--")) {
                refuse(arg + godot::String(" needs a file"));
            } else {
                const std::string file = to_utf8(args[++i]);
                (arg == "--trace" ? trace_path_ : arg == "--replay" ? replay_path_ : replay_log_path_) = file;
            }
        } else if (arg == "--replay-speed") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "frames") {
                replay_speed_ = 0.0;
            } else if (text.is_valid_float() && text.to_float() > 0.0 && text.to_float() <= 100.0) {
                replay_speed_ = text.to_float();
            } else {
                refuse("--replay-speed " + text + ": a number above 0 and up to 100, or frames (one record a frame)");
            }
        } else if (arg == "--replay-window") {
            if (i + 2 >= args.size() || !args[i + 1].is_valid_float() || !args[i + 2].is_valid_float() ||
                args[i + 2].to_float() < args[i + 1].to_float()) {
                refuse("--replay-window needs two times in seconds, the first not after the second");
                i = std::min<int64_t>(i + 2, args.size());
                continue;
            }
            replay_window_ = std::array<double, 2>{args[i + 1].to_float(), args[i + 2].to_float()};
            i += 2;
        } else if (arg == "--readout") {
            // V3D-15 r10 (16.10): the position readout at the start.
            if (has_one && (args[i + 1] == "on" || args[i + 1] == "off")) {
                readout_on_ = args[++i] == "on";
            } else {
                refuse("--readout needs on or off");
            }
        } else if (arg == "--tour") {
            if (!has_one || args[i + 1].begins_with("--")) {
                refuse("--tour needs a file");
            } else {
                tour_path_ = args[++i];
            }
        } else if (arg == "--above" && has_one) {
            float v = 0.0f;
            const godot::String text = args[++i];
            if (number(text, v)) {
                opt_above_ = v;
            } else {
                refuse("--above " + text + ": not a number");
            }
        } else if (arg == "--veg-radius" && has_one) {
            // V3D-03 9.1: 0 or a whole number from 1536 to 8192.
            const godot::String text = args[++i];
            const int64_t v = text.is_valid_int() ? text.to_int() : -1;
            if (v == 0 || (v >= static_cast<int64_t>(terrain::NEAR_RADIUS_MIN) &&
                           v <= static_cast<int64_t>(terrain::NEAR_RADIUS_MAX))) {
                veg_radius_ = static_cast<double>(v);
                veg_radius_given_ = true;
                qover_.veg_radius = static_cast<int>(v);
            } else {
                refuse("--veg-radius " + text + ": 0 or a whole number from 1536 to 8192");
            }
        } else if (arg == "--veg-threads" && has_one) {
            const godot::String text = args[++i];
            const int64_t v = text.is_valid_int() ? text.to_int() : -1;
            if (v >= 0 && v <= 8) {
                veg_threads_ = static_cast<int>(v);
            } else {
                refuse("--veg-threads " + text + ": a whole number from 0 to 8");
            }
        } else if (arg == "--veg-whole-map") {
            veg_whole_map_ = true;
        } else if (arg == "--tier-colours") {
            tier_colours_ = true;
        } else if (arg == "--at-forest") {
            at_forest_ = true;
        } else if (arg == "--at-peak") {
            at_peak_ = true;
        } else if (arg == "--look-v3d03") {
            // V3D-04 9.1.
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<terrain::Look> look = terrain::parse_look_v3d03(to_utf8(text));
            if (look) {
                look_ = *look;
            } else {
                refuse("--look-v3d03 " + text + ": all, or a comma list of rock, light, snow, shrubs, sea");
            }
        } else if (arg == "--year" && has_one) {
            // V3D-05 8.1.
            const godot::String text = args[++i];
            opt_year_ = terrain::parse_year(to_utf8(text));
            if (!opt_year_) {
                refuse(to_godot(terrain::year_refusal(to_utf8(text))));
            }
        } else if (arg == "--no-markers") {
            no_markers_ = true;
        } else if (arg == "--at-marker" && has_one) {
            at_marker_ = args[++i];
        } else if (arg == "--ground-detail") {
            // V3D-06 13.2.
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<int> v = terrain::parse_ground_detail(to_utf8(text));
            if (v) {
                ground_detail_ = *v;
            } else {
                refuse(to_godot(terrain::ground_detail_refusal(to_utf8(text))));
            }
        } else if (arg == "--no-boulders") {
            no_boulders_ = true;
        } else if (arg == "--branch-check") {
            // V3D-13 13x: on (default) or off (trees drawn as picked, the look before).
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "on" || text == "off") {
                branch_check_opt_ = text == "on";
            } else {
                refuse("--branch-check takes on or off");
            }
        } else if (arg == "--detail-threads") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<int> v = terrain::parse_detail_threads(to_utf8(text));
            if (v) {
                detail_threads_ = *v;
            } else {
                refuse(to_godot(terrain::detail_threads_refusal(to_utf8(text))));
            }
        } else if (arg == "--textures") {
            // V3D-07 10.1.
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<bool> v = terrain::parse_textures(to_utf8(text));
            if (v) {
                textures_real_ = *v;
            } else {
                refuse("--textures " + text + godot::String(terrain::TEXTURES_REFUSAL));
            }
        } else if (arg == "--texture-size") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<int> v = terrain::parse_texture_size(to_utf8(text));
            if (v) {
                texture_size_ = *v;
            } else {
                refuse("--texture-size " + text + godot::String(terrain::TEXTURE_SIZE_REFUSAL));
            }
        } else if (arg == "--texture-compress") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<terrain::TextureCompress> v = terrain::parse_texture_compress(to_utf8(text));
            if (v) {
                texture_compress_ = *v;
            } else {
                refuse("--texture-compress " + text + godot::String(terrain::TEXTURE_COMPRESS_REFUSAL));
            }
        } else if (arg == "--look-v3d06") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<terrain::Look7> v = terrain::parse_look_v3d06(to_utf8(text));
            if (v) {
                look7_ = *v;
            } else {
                refuse("--look-v3d06 " + text + godot::String(terrain::LOOK_V3D06_REFUSAL));
            }
        } else if (arg == "--models") {
            // V3D-08 9.1.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "real" || text == "placeholder") {
                models_opt_real_ = text == "real";
            } else {
                refuse("--models " + text + ": real or placeholder");
            }
        } else if (arg == "--ground-cover") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "on" || text == "off") {
                ground_cover_opt_ = text == "on";
            } else {
                refuse("--ground-cover " + text + ": on or off");
            }
        } else if (arg == "--veg-shadows") {
            const godot::String text = has_one ? args[++i] : godot::String();
            // V3D-10 8.2: gains cards (the shadow cards past LOD 0 dropped).
            qover_.veg_shadows = terrain::parse_veg_shadows(to_utf8(text));
            if (!qover_.veg_shadows) {
                refuse("--veg-shadows " + text + terrain::VEG_SHADOWS_REFUSAL);
            }
        } else if (arg == "--fog") {
            // V3D-08 second tuning round: the distance fog.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "on" || text == "off") {
                qover_.fog = text == "on";
            } else {
                refuse("--fog " + text + ": on or off");
            }
        } else if (arg == "--cover-radius") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const int64_t v = text.is_valid_int() ? text.to_int() : -1;
            if (v >= 64 && v <= 256 && v % 8 == 0) {  // headset feedback 1: multiples of 8 (was 32)
                qover_.cover_radius = static_cast<int>(v);
            } else {
                refuse("--cover-radius " + text + ": a multiple of 8 from 64 to 256");
            }
        } else if (arg == "--cover-density") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const int64_t v = text.is_valid_int() ? text.to_int() : -1;
            if (v >= 0 && v <= 2000) {
                qover_.cover_density = static_cast<int>(v);
            } else {
                refuse("--cover-density " + text + ": a whole number from 0 to 2000");
            }
        } else if (arg == "--look-v3d07") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<terrain::Look8> v = terrain::parse_look_v3d07(to_utf8(text));
            if (v) {
                look8_ = *v;
            } else {
                refuse("--look-v3d07 " + text + godot::String(terrain::LOOK_V3D07_REFUSAL));
            }
        } else if (arg == "--look-v3d08") {
            // V3D-09 9.
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<terrain::Look9> v = terrain::parse_look_v3d08(to_utf8(text));
            if (v) {
                look9_ = *v;
            } else {
                refuse("--look-v3d08 " + text + godot::String(terrain::LOOK_V3D08_REFUSAL));
            }
        } else if (arg == "--hud") {
            // V3D-09 tuning round: --hud off hides the HUD, the status
            // lines, the open button and the markers, for clean screenshots.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "off" || text == "on") {
                hud_off_ = text == "off";
                markers_on_ = markers_on_ && !hud_off_;
            } else {
                refuse("--hud " + text + ": on or off");
            }
        } else if (arg == "--corruption") {
            const godot::String text = has_one ? args[++i] : godot::String();
            const std::optional<bool> v = terrain::parse_corruption(to_utf8(text));
            if (v) {
                corruption_opt_ = *v;
            } else {
                refuse("--corruption " + text + godot::String(terrain::CORRUPTION_REFUSAL));
            }
        } else if (arg == "--at-wood") {
            const godot::String text = has_one ? args[++i] : godot::String();
            at_wood_ = terrain::parse_at_wood(to_utf8(text));
            if (!at_wood_) {
                refuse("--at-wood " + text + godot::String(terrain::AT_WOOD_REFUSAL));
            }
        } else if (arg == "--at-corruption") {
            at_corruption_ = true;
        } else if (arg == "--time") {
            // V3D-14 5.1.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<int> t = terrain::parse_time(to_utf8(text))) {
                time_minutes_ = *t;
            } else {
                refuse("--time " + text + godot::String(terrain::TIME_REFUSAL));
            }
        } else if (arg == "--weather") {
            // V3D-14 8.1 (r17).
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<int> w = terrain::parse_weather(to_utf8(text))) {
                weather_opt_ = *w;
            } else {
                refuse("--weather " + text + godot::String(terrain::WEATHER_REFUSAL));
            }
        } else if (arg == "--precip" || arg == "--lightning") {
            // V3D-14 8.4, 8.5.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<bool> v = terrain::parse_on_off(to_utf8(text))) {
                (arg == "--precip" ? precip_opt_ : lightning_opt_) = *v;
            } else {
                refuse(arg + godot::String(" ") + text + godot::String(terrain::ON_OFF_REFUSAL));
            }
        } else if (arg == "--look-v3d13") {
            // V3D-14 10.1 (R3).
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<terrain::LookV3d13> v = terrain::parse_look_v3d13(to_utf8(text))) {
                look13_.sky = look13_.sky || v->sky;
                look13_.time = look13_.time || v->time;
                look13_.moods = look13_.moods || v->moods;
                look13_.wind = look13_.wind || v->wind;
                look13_.mist = look13_.mist || v->mist;
                look13_.weather = look13_.weather || v->weather;
            } else {
                refuse("--look-v3d13 " + text + godot::String(terrain::LOOK_V3D13_REFUSAL));
            }
        } else if (arg == "--look-v3d15") {
            // V3D-16 r5: the part's off switches.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<unsigned> v = terrain::parse_look_v3d15(to_utf8(text))) {
                look15_ |= *v;
            } else {
                refuse("--look-v3d15 " + text + godot::String(terrain::LOOK_V3D15_REFUSAL));
            }
        } else if (arg == "--shadow-filter") {
            // V3D-14 r5: auto (hard in stereo, soft flat), soft or hard.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<terrain::ShadowFilter> v = terrain::parse_shadow_filter(to_utf8(text))) {
                shadow_filter_opt_ = *v;
            } else {
                refuse("--shadow-filter " + text + terrain::SHADOW_FILTER_REFUSAL);
            }
        } else if (arg == "--rock-detail") {
            // V3D-14 6.13: the rock models' near detail, on (the default) or off.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "on" || text == "off") {
                rock_detail_on_ = text == "on";
            } else {
                refuse("--rock-detail " + text + ": on or off");
            }
        } else if (arg == "--shadow-roll") {
            // V3D-14 6.13: on (the default) or off (the light unrolled, as before).
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "on" || text == "off") {
                shadow_roll_on_ = text == "on";
            } else {
                refuse("--shadow-roll " + text + ": on or off");
            }
        } else if (arg == "--moods") {
            // V3D-14 10.1: on, off, or the moods to turn off.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<unsigned> v = terrain::parse_moods(to_utf8(text))) {
                moods_off_opt_ = *v;
            } else {
                refuse("--moods " + text + godot::String(terrain::MOODS_REFUSAL));
            }
        } else if (arg == "--mood-radius") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<int> v = terrain::parse_mood_radius(to_utf8(text))) {
                mood_radius_ = *v;
            } else {
                refuse("--mood-radius " + text + godot::String(terrain::MOOD_RADIUS_REFUSAL));
            }
        } else if (arg == "--fog-mode") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<terrain::FogMode> v = terrain::parse_fog_mode(to_utf8(text))) {
                fog_mode_ = *v;
            } else {
                refuse("--fog-mode " + text + godot::String(terrain::FOG_MODE_REFUSAL));
            }
        } else if (arg == "--fairy-motes") {
            // V3D-14 6.14: fireflies and sparkles in the fairy stand-in's places.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<bool> v = terrain::parse_on_off(to_utf8(text))) {
                fairy_motes_on_ = *v;
            } else {
                refuse(arg + godot::String(" ") + text + godot::String(terrain::ON_OFF_REFUSAL));
            }
        } else if (arg == "--wind-time") {
            // V3D-14 R4: the stage clock fixed at <s> seconds.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<double> v = terrain::parse_wind_time(to_utf8(text))) {
                wind_time_opt_ = *v;
            } else {
                refuse("--wind-time " + text + godot::String(terrain::WIND_TIME_REFUSAL));
            }
        } else if (arg == "--wind" || arg == "--wind-shadows" || arg == "--mist") {
            // V3D-14 10.1 (r11): sway, swaying shadows, the low mist.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<bool> v = terrain::parse_on_off(to_utf8(text))) {
                (arg == "--wind" ? wind_opt_ : arg == "--mist" ? mist_opt_ : wind_shadows_) = *v;
            } else {
                refuse(arg + godot::String(" ") + text + godot::String(terrain::ON_OFF_REFUSAL));
            }
        } else if (arg == "--wind-strength") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<std::optional<int>> v = terrain::parse_wind_strength(to_utf8(text))) {
                wind_strength_opt_ = *v;
            } else {
                refuse("--wind-strength " + text + godot::String(terrain::WIND_STRENGTH_REFUSAL));
            }
        } else if (arg == "--wind-radius") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<int> v = terrain::parse_wind_radius(to_utf8(text))) {
                wind_radius_ = *v;
            } else {
                refuse("--wind-radius " + text + godot::String(terrain::WIND_RADIUS_REFUSAL));
            }
        } else if (arg == "--bog-plants") {
            // V3D-14 6.12: reeds and sedges in and beside still and slow water.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<bool> v = terrain::parse_on_off(to_utf8(text))) {
                bog_plants_ = *v;
            } else {
                refuse(arg + godot::String(" ") + text + godot::String(terrain::ON_OFF_REFUSAL));
            }
        } else if (arg == "--stars" || arg == "--clouds") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<bool> v = terrain::parse_on_off(to_utf8(text))) {
                (arg == "--stars" ? stars_opt_ : clouds_opt_) = *v;
            } else {
                refuse(arg + godot::String(" ") + text + godot::String(terrain::ON_OFF_REFUSAL));
            }
        } else if (arg == "--model-root" && has_one) {
            model_root_ = args[++i];
            if (!model_root_.ends_with("/")) {
                model_root_ += "/";
            }
        } else if (arg == "--gpu-view" && has_one) {
            // V3D-08 9.3: settle at the view as --screenshot does, then 300
            // frames of GPU time, triangles and draw calls; then quit.
            gpu_label_ = args[++i];
            screenshot_path_ = "user://gpu-view-unused.png";
        } else if (arg == "--hide") {
            // V3D-16 5.3: classes hidden after they are built.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_hide(to_utf8(text))) {
                hide_opt_ = terrain::cost_mask_of(*v);
                hide_given_ = true;
            } else {
                refuse("--hide " + text + godot::String(terrain::HIDE_REFUSAL));
            }
        } else if (arg == "--attribute") {
            // V3D-16 5.3: the GPU's share of each class at the start pose.
            if (!has_one || args[i + 1].begins_with("--")) {
                refuse("--attribute needs a label");
            } else {
                attrib_label_ = args[++i];
            }
        } else if (arg == "--attribute-only") {
            // V3D-16 r5: --attribute measures only these classes.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_hide(to_utf8(text))) {
                attrib_only_ = terrain::cost_mask_of(*v);
                attrib_only_given_ = true;
            } else {
                refuse("--attribute-only " + text + godot::String(terrain::HIDE_REFUSAL));
            }
        } else if (arg == "--attribute-names") {
            // V3D-16 r12: --attribute measures nodes by name (a measuring tool).
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_attribute_names(to_utf8(text))) {
                attrib_names_ = *v;
            } else {
                refuse("--attribute-names " + text + godot::String(terrain::ATTRIBUTE_NAMES_REFUSAL));
            }
        } else if (arg == "--cost-ground" || arg == "--attribute-ground") {
            // V3D-16 r6 (part 1b): parts of the ground's shading off for the
            // whole run, or measured one at a time by --attribute.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_cost_ground(to_utf8(text))) {
                if (arg == "--cost-ground") {
                    cost_ground_ = terrain::ground_mask_of(*v);
                } else {
                    attrib_ground_ = *v;
                    attrib_ground_given_ = true;
                }
            } else {
                refuse(arg + godot::String(" ") + text + godot::String(terrain::COST_GROUND_REFUSAL));
            }
        } else if (arg == "--ground-blend-far") {
            // V3D-16 r7 (part 2a): one control cell past a distance (0 off; 80 m the default since r11).
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_ground_blend_far(to_utf8(text))) {
                ground_blend_far_ = *v;
            } else {
                refuse("--ground-blend-far " + text + godot::String(terrain::GROUND_BLEND_FAR_REFUSAL));
            }
        } else if (arg == "--sky-haze") {
            // V3D-16 r9 (part 3): the canopy's sky haze drawn by the sky shader (sky) or the low-fog pass (pass); sky the default since r11.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_sky_haze(to_utf8(text))) {
                sky_haze_mode_ = *v;
            } else {
                refuse("--sky-haze " + text + godot::String(terrain::SKY_HAZE_REFUSAL));
            }
        } else if (arg == "--low-fog-lite") {
            // V3D-16 r10 (part 4): the low-fog pass without the march while no mist is in reach (on, the default) or never (off).
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_low_fog_lite(to_utf8(text))) {
                low_fog_lite_opt_ = *v;
                low_fog_lite_applied_ = *v;
                if (*v == terrain::LowFogLite::off) {
                    godot::UtilityFunctions::print("TerrainPreview: low fog lite: off");
                }
            } else {
                refuse("--low-fog-lite " + text + godot::String(terrain::LOW_FOG_LITE_REFUSAL));
            }
        } else if (arg == "--ground-equal-cells") {
            // V3D-16 r8 (part 2b): four equal control cells shaded with one read.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_ground_equal_cells(to_utf8(text))) {
                ground_equal_ = *v;
            } else {
                refuse("--ground-equal-cells " + text + godot::String(terrain::GROUND_EQUAL_CELLS_REFUSAL));
            }
        } else if (arg == "--ground-blend-far-pick") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_ground_far_pick(to_utf8(text))) {
                ground_far_pick_ = *v;
            } else {
                refuse("--ground-blend-far-pick " + text + godot::String(terrain::GROUND_FAR_PICK_REFUSAL));
            }
        } else if (arg == "--attribute-ground-far") {
            // V3D-16 r7: the far blend at each distance measured as a class.
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const auto v = terrain::parse_attribute_ground_far(to_utf8(text))) {
                attrib_ground_far_ = *v;
                attrib_ground_given_ = true;
            } else {
                refuse("--attribute-ground-far " + text + godot::String(terrain::ATTRIBUTE_GROUND_FAR_REFUSAL));
            }
        } else if (arg == "--attribute-sky-haze") {
            // V3D-16 r9: the sky haze's mode flipped against the run's own, measured as a class.
            attrib_sky_haze_ = true;
            attrib_ground_given_ = true;
        } else if (arg == "--attribute-low-fog-lite") {
            // V3D-16 r10: the lite option flipped against the run's own, measured as a class.
            attrib_low_fog_lite_ = true;
            attrib_ground_given_ = true;
        } else if (arg == "--attribute-ground-equal") {
            // V3D-16 r8: the equal-cells shortcut flipped against the run's own, measured as a class.
            attrib_ground_equal_ = true;
            attrib_ground_given_ = true;
        } else if (arg == "--tour-run") {
            // V3D-16 5.5: the tour's places as a scripted run.
            if (!has_one || args[i + 1].begins_with("--")) {
                refuse("--tour-run needs a file");
            } else {
                tour_path_ = args[++i];
                tour_run_ = true;
            }
        } else if (arg == "--tour-pitch" || arg == "--tour-step") {
            if (i + 2 >= args.size()) {
                refuse(arg + godot::String(" needs a place and a value"));
                i = args.size();
                continue;
            }
            const std::array<std::string, 2> v = {to_utf8(args[i + 1]), to_utf8(args[i + 2])};
            (arg == "--tour-pitch" ? tour_pitch_opts_ : tour_step_opts_).push_back(v);
            i += 2;
        } else if (arg == "--tour-fly") {
            if (i + 4 >= args.size()) {
                refuse("--tour-fly needs a place, a heading, a speed and seconds");
                i = args.size();
                continue;
            }
            tour_fly_opts_.push_back({to_utf8(args[i + 1]), to_utf8(args[i + 2]), to_utf8(args[i + 3]), to_utf8(args[i + 4])});
            i += 4;
        } else if (arg == "--vsync") {
            // V3D-16 5.5: the tour run's vsync (on, the default, or off).
            const godot::String text = has_one ? args[++i] : godot::String();
            if (const std::optional<bool> v = terrain::parse_on_off(to_utf8(text))) {
                tour_run_vsync_ = *v;
            } else {
                refuse("--vsync " + text + godot::String(terrain::ON_OFF_REFUSAL));
            }
        } else if (arg == "--debug-draw") {
            const godot::String text = has_one ? args[++i] : godot::String();
            if (text == "overdraw") {
                debug_overdraw_ = true;
            } else {
                refuse("--debug-draw " + text + ": overdraw");
            }
        } else if (arg == "--prep-models") {
            refuse("--prep-models: the prep is a Blender run by hand (gdext/tools/vegetation_prep/, README)");
        } else if (arg == "--texture-root" && has_one) {
            texture_root_ = args[++i];
            if (!texture_root_.ends_with("/")) {
                texture_root_ += "/";
            }
        } else if (!arg.begins_with("--") && world_path_.is_empty()) {
            world_path_ = arg;
        }
        if (arg.begins_with("--")) {
            given_options_.push_back(to_utf8(arg));
        }
    }
    // V3D-10 6.1 and 8.1.
    if (perf_) {
        if (const std::string r = terrain::perf_conflict_refusal(given_options_); !r.empty()) {
            refuse(to_godot(r));
        }
    }
    // V3D-16 5.3 and 5.5.
    if (hide_given_) {
        if (const std::string r = terrain::hide_conflict_refusal(given_options_); !r.empty()) {
            refuse(to_godot(r));
            hide_opt_ = 0;
        }
    }
    if (attrib_ground_given_ && attrib_label_.is_empty()) {
        refuse("--attribute-ground needs --attribute");
        attrib_ground_.clear();
        attrib_ground_far_.clear();
        attrib_ground_equal_ = false;
        attrib_sky_haze_ = false;
        attrib_low_fog_lite_ = false;
    }
    if (!attrib_names_.empty() && (attrib_label_.is_empty() || attrib_ground_given_)) {
        refuse(attrib_label_.is_empty() ? "--attribute-names needs --attribute"
                                        : "--attribute-names cannot be combined with --attribute-ground, -ground-far, -ground-equal, -sky-haze or -low-fog-lite");
        attrib_names_.clear();
    }
    if (cost_ground_ != 0 && option_given("--check")) {
        refuse("--cost-ground cannot be combined with --check");
        cost_ground_ = 0;
    }
    if (attrib_only_given_ && attrib_label_.is_empty()) {
        refuse("--attribute-only needs --attribute");
        attrib_only_ = 0;
    }
    if (tour_run_) {
        if (const std::string r = terrain::tour_run_conflict_refusal(given_options_); !r.empty()) {
            refuse(to_godot(r));
        }
    } else {
        for (const char* o : {"--tour-pitch", "--tour-fly", "--tour-step", "--vsync"}) {
            if (option_given(o)) {
                refuse(godot::String(o) + " needs --tour-run");
            }
        }
    }
    if (!attrib_label_.is_empty()) {
        for (const char* o : {"--perf", "--bench", "--check", "--screenshot", "--gpu-view", "--replay", "--vr"}) {
            if (option_given(o)) {
                refuse(godot::String("--attribute cannot be combined with ") + o);
                break;
            }
        }
    }
    if (debug_overdraw_ && screenshot_path_.is_empty()) {
        refuse("--debug-draw overdraw needs --screenshot");
    }
    if (look_v3d09_ && quality_ == terrain::Quality::vr) {
        refuse(terrain::LOOK_V3D09_VR_REFUSAL);
    }
    // V3D-16 r13: the two sets the toggle switches between. With --vr-lean
    // the run starts on; without it the toggle's "on" is the default set.
    // r17 (Paul, 2026-12-23): without --vr-lean [on|off], quality vr in the
    // headset or under the stereo proxy starts on, as if --vr-lean stood
    // before every other option: the options given override its values, and
    // "off" is the level's own set. Flat quality is as before.
    lean_auto_ = !lean_given_ && !look_v3d09_ && quality_ == terrain::Quality::vr && (vr_.vr || stereo_size_.has_value());
    small_log_ = godot::OS::get_singleton()->get_environment("UNMAPPED_SMALL_SHADOWS_LOG") == "1";
    if (lean_auto_) {
        terrain::LeanSet on = terrain::lean_default();
        if (qover_.lod_scale) {
            on.lod_scale = qover_.lod_scale;
        }
        if (qover_.impostor_scale) {
            on.impostor_scale = qover_.impostor_scale;
        }
        if (qover_.shadow_distance) {
            on.shadow_distance = qover_.shadow_distance;
        }
        if (small_shadows_given_) {
            on.small_plant_shadows = small_shadows_m_;
        }
        lean_off_set_ = terrain::LeanSet{};
        lean_on_set_ = on;
        terrain::lean_into(qover_, small_shadows_m_, on, true);
        lean_ = true;
    } else if (lean_seen_) {
        lean_ = true;
        lean_on_set_ = terrain::lean_of(qover_, small_shadows_m_);
    } else {
        lean_ = false;
        lean_off_set_ = terrain::lean_of(qover_, small_shadows_m_);
        lean_on_set_ = terrain::lean_default();
    }
    {
        const terrain::ResolvedQuality rq = terrain::resolve_quality(look_v3d09_ ? terrain::Quality::flat : quality_, qover_);
        qover_names_ = rq.overrides;
        apply_quality_settings(rq.settings);
    }
    scripted_ = !screenshot_path_.is_empty() || bench_ || !check_dir_.is_empty() || perf_;
    // V3D-08 9.1: --look-v3d06 all and --look-v3d03 all give V3D-07's models, cover and shadows too.
    if ((!look7_.light && !look7_.shadows && !look7_.ao && !look7_.macro && !look7_.projection) ||
        (!look_.rock && !look_.light && !look_.snow && !look_.shrubs && !look_.sea)) {
        look8_ = terrain::Look8{false, false, false, false, false};
    }
    look9_ = terrain::look9_after(look9_, look8_);  // V3D-09 9: --look-v3d07 all implies --look-v3d08 all
    if (const std::string r = terrain::start_options_refusal(opt_at_.has_value(), at_forest_, !at_marker_.is_empty(), at_wood_.has_value(),
                                                             at_corruption_);
        !r.empty()) {
        refuse(to_godot(r));
    }
    if (opt_above_ && opt_alt_) {
        refuse("--above cannot be combined with --alt");
    }
    if (at_water_ && (opt_at_ || at_forest_ || at_peak_ || !at_marker_.is_empty() || at_wood_ || at_corruption_)) {
        refuse(terrain::AT_WATER_CONFLICT);  // V3D-12 8.1
    }
    tour_load();
    tour_run_options_done();  // V3D-16 5.5: the per-place options against the tour's places
    if (!replay_path_.empty()) {
        if (vr_.vr) {
            refuse("--replay cannot be combined with --vr (replay flat, or with --stereo-proxy and --quality vr)");
        } else if (perf_ || bench_ || !check_dir_.is_empty() || !screenshot_path_.is_empty()) {
            refuse("--replay cannot be combined with --perf, --bench, --check, --screenshot or --gpu-view");
        }
    } else if (replay_window_ || !replay_log_path_.empty() || replay_speed_ != 1.0) {
        refuse("--replay-speed, --replay-window and --replay-log need --replay");
    }
    if (veg_whole_map_ && veg_radius_given_) {
        refuse("--veg-whole-map cannot be combined with --veg-radius");
    }
    if (at_forest_ && opt_at_) {
        refuse("--at-forest cannot be combined with --at");
    }
    if (at_peak_ && (opt_at_ || at_forest_)) {
        refuse("--at-peak cannot be combined with --at or --at-forest");
    }
    if (!at_marker_.is_empty() && (opt_at_ || at_forest_ || at_peak_ || no_markers_)) {
        refuse(terrain::AT_MARKER_REFUSAL);  // V3D-05 8.1
    }
    if (!instance_cap_given_ && veg_whole_map_) {
        // V3D-03 9.1: the far budget (the quality level's, V3D-10 8.2), or
        // V3D-02's cap with --veg-whole-map.
        instance_cap_ = terrain::DEFAULT_INSTANCE_CAP;
    }
    if (!screenshot_path_.is_empty()) {
        if (bench_ || !check_dir_.is_empty()) {
            refuse("--screenshot cannot be combined with --bench or --check");
        } else if (is_headless()) {
            refuse("--screenshot needs a display");
        }
    }
    walk_options_done(args);  // V3D-15 7
    if (size_w.is_valid_int() && size_h.is_valid_int() && !is_headless()) {
        godot::DisplayServer::get_singleton()->window_set_size(
            godot::Vector2i(static_cast<int32_t>(size_w.to_int()), static_cast<int32_t>(size_h.to_int())));
    }
}

void TerrainPreview::clear_world() {
    // Every worker task finishes before the inputs it reads are freed.
    walk_close();  // V3D-15 6.4
    cover_close();
    mist_close();  // V3D-14 7.5
    precip_close();  // V3D-14 r21 8.4: the drops' height map task reads the field
    near_close();
    crags_close();
    markers_close();
    water_surface_close();  // V3D-12
    water_ = terrain::WaterModel{};
    water_filter_ = terrain::WaterFilter{};
    if (terrain_ != nullptr) {
        remove_child(terrain_);
        terrain_->queue_free();
        terrain_ = nullptr;
    }
    scene_ = TerrainScene{};
    height_image_.unref();
    control_image_.unref();
    colour_image_.unref();
    colour_corrupted_.unref();
    world_.unref();
    timings_ = TerrainTimings{};
}

void TerrainPreview::read_optional_layer(const char* name, const char* type, std::vector<godot::String>& notes) {
    if (world_->find_layer(name) < 0) {
        return;
    }
    const godot::Ref<WorldLayer> layer = world_->read_layer(name);
    if (layer.is_null()) {
        notes.push_back(godot::String(name) + ": " + world_->get_error_code() + ": " + world_->get_error_message() +
                        "; " + name + " not used.");
        return;
    }
    const int n = scene_.layout->n;
    const auto& grid = layer->layer().grid;
    if (static_cast<int>(grid.width) != n || static_cast<int>(grid.height) != n) {
        notes.push_back(godot::String(name) + " is " + godot::String::num_int64(grid.width) + "x" +
                        godot::String::num_int64(grid.height) + ", expected " + godot::String::num_int64(n) + "x" +
                        godot::String::num_int64(n) + "; " + name + " not used.");
        return;
    }
    if (layer->get_element_type() != type) {
        notes.push_back(godot::String(name) + " is " + layer->get_element_type() + ", expected " + type + "; " + name +
                        " not used.");
        return;
    }
    const std::string key = name;
    if (key == "water_depth") {
        scene_.water_depth = *grid.get_if<std::uint16_t>();
    } else if (key == "biome") {
        scene_.biome = *grid.get_if<std::uint8_t>();
    } else if (key == "region") {
        scene_.region = *grid.get_if<std::uint16_t>();
    } else if (key == "water") {
        scene_.water = *grid.get_if<std::uint8_t>();
    } else if (key == "river") {
        scene_.river = *grid.get_if<std::uint8_t>();
    } else if (key == "flow_dir") {
        scene_.flow_dir = *grid.get_if<std::uint8_t>();
    } else if (key == "timber") {
        scene_.timber = *grid.get_if<std::uint8_t>();
    } else if (key == "temperature") {
        scene_.temperature = *grid.get_if<std::int16_t>();
    } else if (key == "rainfall") {
        scene_.rainfall = *grid.get_if<std::uint16_t>();  // V3D-14 8.1
    } else if (key == "flow_accum") {
        scene_.flow_accum = *grid.get_if<std::uint32_t>();
    } else if (key == "lake") {
        scene_.lake = *grid.get_if<std::uint32_t>();
    }
}

bool TerrainPreview::open_world(const godot::String& path) {
    clear_world();
    status_lines_.clear();
    refused_ = false;
    // Option refusals of parse_options stay (they were printed already).

    std::uint64_t t0 = now_usec();
    current_path_ = path;
    world_.instantiate();
    if (!world_->open(path)) {
        status_lines_.push_back(path + godot::String(": ") + world_->get_error_code() + godot::String(": ") + world_->get_error_message());
        world_.unref();
        show_status();
        return false;
    }
    timings_.open = now_usec() - t0;

    t0 = now_usec();
    if (world_->find_layer("elevation") < 0) {
        status_lines_.push_back(NO_ELEVATION_TEXT);
        show_status();
        return false;
    }
    const godot::Ref<WorldLayer> elevation = world_->read_layer("elevation");
    if (elevation.is_null()) {
        status_lines_.push_back(path + godot::String(": ") + world_->get_error_code() + godot::String(": ") + world_->get_error_message());
        show_status();
        return false;
    }
    if (elevation->get_element_type() != "i16") {
        status_lines_.push_back("elevation is " + elevation->get_element_type() + ", expected i16.");
        show_status();
        return false;
    }
    std::string problem;
    scene_.layout = terrain::layout_for(static_cast<int>(elevation->get_width()),
                                        static_cast<int>(elevation->get_height()), problem);
    if (!scene_.layout) {
        status_lines_.push_back(to_godot(problem));
        show_status();
        return false;
    }
    const terrain::Layout layout = *scene_.layout;
    const int n = layout.n;
    scene_.elevation = *elevation->layer().grid.get_if<std::int16_t>();
    std::vector<godot::String> notes;
    read_optional_layer("water_depth", "u16", notes);
    read_optional_layer("biome", "u8", notes);
    read_optional_layer("region", "u16", notes);
    read_optional_layer("water", "u8", notes);
    read_optional_layer("river", "u8", notes);
    read_optional_layer("flow_dir", "u8", notes);
    read_optional_layer("timber", "u8", notes);
    read_optional_layer("temperature", "i16", notes);
    read_optional_layer("rainfall", "u16", notes);  // V3D-14 8.1: the weather's choice
    read_optional_layer("flow_accum", "u32", notes);  // V3D-12 3.1 (W76)
    read_optional_layer("lake", "u32", notes);
    water_read_wind();  // W77
    {
        // The placement key (V3D-02 2): meta seed, an unsigned decimal.
        const godot::String seed = world_->get_meta_value("seed");
        const std::string text = to_utf8(seed);
        bool ok = !text.empty() && text.size() <= 20;
        std::uint64_t value = 0;
        for (const char ch : text) {
            if (ch < '0' || ch > '9') {
                ok = false;
                break;
            }
            const auto digit = static_cast<std::uint64_t>(ch - '0');
            if (value > (UINT64_MAX - digit) / 10) {
                ok = false;
                break;
            }
            value = value * 10 + digit;
        }
        scene_.seed = ok ? value : 0;
        scene_.seed_known = ok;
    }
    timings_.layers = now_usec() - t0;

    t0 = now_usec();
    // V3D-12 3.2: lakes are beds (hd = e) with this stage's water.
    water_new_ = !look_v3d11_water_ && !scene_.water.empty();
    scene_.heights = terrain::build_heights(layout, scene_.elevation,
                                            water_new_ ? std::span<const std::uint16_t>() : std::span<const std::uint16_t>(scene_.water_depth));
    scene_.world_heights.clear();
    if (!relief_.identity()) {
        // The one place heights enter the preview (with the detail bands'
        // own heights, scaled in band_task): everything placed on the ground
        // reads the scaled field; the slope rules read world_heights.
        scene_.world_heights = scene_.heights;
        terrain::apply_relief(relief_, scene_.heights);
    }
    if (terrain::relief_option(relief_) != 1.0f) {
        const godot::String line = to_godot("relief " + terrain::relief_option_label(relief_) +
                                            ": land above sea level drawn at that multiple of its true height (preview only; the world is unchanged)");
        godot::UtilityFunctions::print("TerrainPreview: ", line);
        notes.push_back(line);
    }
    const auto& records = world_->biome_records();
    const bool have_biome = !scene_.biome.empty();
    scene_.textured = have_biome && !flat_colours_;
    const auto [lo, hi] = std::minmax_element(scene_.heights.begin(), scene_.heights.end());
    scene_.h_min = *lo;
    scene_.h_max = *hi;
    scene_.sea_rgb = terrain::sea_colour(records);
    timings_.buffers = now_usec() - t0;

    // Ground (V3D-02 4, 5): cells whenever there is a biome layer (the
    // placement reads them), control and colours of the textured mode.
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    t0 = now_usec();
    if (have_biome) {
        terrain::GroundInputs in;
        in.layout = &layout;
        in.elevation = scene_.elevation;
        in.biome = scene_.biome;
        in.water = scene_.water;
        in.river = scene_.river;
        in.flow_dir = scene_.flow_dir;
        in.temperature = scene_.temperature;
        in.records = records;
        scene_.ground = terrain::build_ground_cells(in);
        // V3D-13 4.10: the mountain frame, and the snow line lowered on it.
        alpine_ = tree_line_ && !look_v3d12_mountains_ ? terrain::build_alpine_frame(n, scene_.elevation) : terrain::AlpineFrame{};
        terrain::lower_snow_line(alpine_, n, scene_.elevation, scene_.temperature, scene_.ground);
        // V3D-13 r20 (20.2): the crest texture, on the frame.
        crest_tex_.unref();
        crest_stats_ = {};
        if (alpine_.on()) {
            terrain::CrestInputs ci;
            ci.n = n;
            ci.elevation = scene_.elevation;
            ci.water = scene_.water;
            ci.river = scene_.river;
            ci.type = scene_.ground.type;
            ci.k = relief_.k;
            const std::vector<std::uint8_t> texels = terrain::crest_texels(alpine_, ci, &crest_stats_);
            if (!texels.empty()) {
                godot::PackedByteArray bytes;
                bytes.resize(static_cast<int64_t>(texels.size()));
                std::memcpy(bytes.ptrw(), texels.data(), texels.size());
                const godot::Ref<godot::Image> image = godot::Image::create_from_data(n, n, false, godot::Image::FORMAT_RGBA8, bytes);
                crest_tex_ = godot::ImageTexture::create_from_image(image);
                godot::UtilityFunctions::print(godot::String("TerrainPreview: ") + terrain::crest_status_text(crest_stats_).c_str());
            }
        }
        if (water_new_ && ground_detail_ != 0) {
            // V3D-12 4.1: no river paint over whole cells; the bed band replaces it.
            std::fill(scene_.ground.painted.begin(), scene_.ground.painted.end(), std::uint8_t{0});
        }
    }
    timings_.cells = now_usec() - t0;
    // V3D-07 5.4 and 8: the real texture set (once per process) and the rock
    // patches; without the set, V3D-06's textures and rock bands.
    scene_.real_textures = false;
    if (scene_.textured && textures_real_) {
        const bool t3d = !no_terrain3d_ && godot::ClassDBSingleton::get_singleton()->class_exists("Terrain3D");
        scene_.real_textures = !t3d || build_real_textures();
    }
    if (scene_.real_textures) {
        terrain::apply_rock_patches(layout, scene_.ground, scene_.seed);
    }
    t0 = now_usec();
    if (scene_.textured) {
        scene_.control = terrain::build_control(layout, scene_.ground, look_);  // V3D-04 4.4
        scene_.colours = terrain::build_textured_colours(layout, scene_.ground, records);
    } else {
        scene_.control.assign(cells, 0u);
        scene_.colours = terrain::build_colours(layout, scene_.biome, records);
    }
    if (water_new_) {
        // V3D-12 4.1: lake cells' colour is the silt bed (lakes grouped once more in water_build).
        terrain::WaterInputs wi;
        wi.n = n;
        wi.water = scene_.water;
        wi.water_depth = scene_.water_depth;
        wi.lake = scene_.lake;
        wi.elevation = scene_.elevation;
        wi.ground_type = scene_.ground.type;
        terrain::lake_bed_colours(wi, terrain::build_lakes(wi), scene_.colours);
    }
    timings_.control = now_usec() - t0;
    markers_load();  // V3D-06 13.1 step 2: the records and the pads' places
    corruption_open();  // V3D-09 7.2, 7.3: the sources at the shown year and the grid
    moods_open();       // V3D-14 6.1: what the mood indicators read
    build_detail();  // steps 3 and 4: the factor fields, the field, control and colour
    t0 = now_usec();
    scene_.vegetation = have_biome && !no_trees_;
    scene_.tiers = scene_.vegetation && !veg_whole_map_;
    // V3D-08 7.4: the models (once per process) when real models or cover
    // are wanted; real models only in tiers with Terrain3D.
    scene_.models_real = false;
    {
        const bool t3d = !no_terrain3d_ && godot::ClassDBSingleton::get_singleton()->class_exists("Terrain3D");
        const bool want_models = scene_.tiers && models_opt_real_ && look8_.models;
        const bool want_cover = scene_.tiers && ground_cover_opt_ && look8_.cover && veg_radius_ > 0.0;
        if (t3d && (want_models || want_cover)) {
            build_real_models();
        }
        scene_.models_real = want_models && t3d && models_.ok && models_.mask != 0;
        // V3D-09: the new species, variants and far classes unless
        // --look-v3d08 species or far (as built, far implies species).
        scene_.v9 = scene_.models_real && look9_.species && look9_.far && models_.v9_problem.empty();
        if (scene_.models_real && look9_.species && look9_.far && !models_.v9_problem.empty()) {
            godot::UtilityFunctions::printerr("TerrainPreview: V3D-09 species not used: ", to_godot(models_.v9_problem));
        }
        compute_open_tints();
    }
    // V3D-06 11: boulders with the near tier. Headset feedback 3 (N, O):
    // set before the vegetation, which gives way to them (rock_footprint.hpp).
    boulders_on_ = !no_boulders_ && scene_.tiers && veg_radius_ > 0.0 && have_biome;
    boulder_inputs_ = terrain::BoulderInputs{};
    boulder_inputs_.layout = &*scene_.layout;
    boulder_inputs_.elevation = scene_.elevation;
    boulder_inputs_.water = scene_.water;
    boulder_inputs_.cells = &scene_.ground;
    boulder_inputs_.plan = scene_.plan.get();
    boulder_inputs_.field = &scene_.field;
    boulder_inputs_.seed = scene_.seed;
    boulder_inputs_.rock_look = look_.rock;
    rock_shapes_open();
    walk_rock_points_open();  // V3D-15 r3
    boulder_inputs_.shapes = &rock_shapes_;  // V3D-14 r9 6.13: settled for the tilt
    rock_exclusion_ = terrain::RockExclusion{};
    if (boulders_on_) {
        rock_exclusion_ = terrain::RockExclusion{&boulder_inputs_, &rock_shapes_};
    }
    crags_build();  // V3D-13 part 13b: placed rock; the vegetation gives way to it (5.3)
    veg_inputs_ = terrain::VegetationInputs{};
    veg_inputs_.layout = &*scene_.layout;
    veg_inputs_.rocks = rock_exclusion_.on() ? &rock_exclusion_ : nullptr;
    veg_inputs_.heights = scene_.class_heights();  // slopes of the world (Y from the field)
    veg_inputs_.elevation = scene_.elevation;
    veg_inputs_.timber = scene_.timber;
    veg_inputs_.water = scene_.water;
    veg_inputs_.cells = &scene_.ground;
    veg_inputs_.seed = scene_.seed;
    veg_inputs_.ground = &scene_.field;  // V3D-06 10: Y on the field
    if (water_new_) {
        veg_inputs_.water_filter = &water_filter_;  // V3D-12 4.3
        veg_inputs_.river_cells = scene_.detail_spacing != 0;
    }
    veg_control_ = godot::PackedByteArray();
    if (alpine_.on()) {
        // V3D-13 4.10: the mountain rule, reading the drawn fine control (bare ground).
        veg_inputs_.alpine = &alpine_;
        veg_inputs_.alpine_kq = terrain::relief_kq(relief_.k);
        if (scene_.detail_spacing != 0 && control_image_.is_valid()) {
            veg_control_ = control_image_->get_data();
            const int fv = scene_.field.layout.n;
            const std::size_t count = static_cast<std::size_t>(fv) * static_cast<std::size_t>(fv);
            if (static_cast<std::size_t>(veg_control_.size()) == count * sizeof(std::uint32_t)) {
                veg_inputs_.control = std::span<const std::uint32_t>(reinterpret_cast<const std::uint32_t*>(veg_control_.ptr()), count);
                veg_inputs_.control_v = fv;
                veg_inputs_.control_s = scene_.detail_spacing;
            }
        }
    }
    if (scene_.tiers) {
        // V3D-03 7.1: the far tier; the near tier follows the camera.
        terrain::FarTier far = terrain::place_far_tier(veg_inputs_, instance_cap_);
        scene_.far_threshold = far.threshold;
        scene_.far_candidates = far.far_candidates;
        scene_.placement = std::move(far.placement);
        mountain_litter(far.litter_trees);  // V3D-13 4.10.3 r15: after the trees, before the import
    } else if (scene_.vegetation) {
        scene_.placement = terrain::place_vegetation(layout, scene_.class_heights(), scene_.elevation, scene_.timber, scene_.water,
                                                     scene_.ground, scene_.seed, instance_cap_, &scene_.field);
    }
    {
        // V3D-13 4.10: the status's trees per quarter of the mountains' height (with --tree-line off the same frame, for comparison).
        const terrain::AlpineFrame frame = alpine_.on() ? terrain::AlpineFrame{} : terrain::build_alpine_frame(n, scene_.elevation);
        const terrain::AlpineFrame& af = alpine_.on() ? alpine_ : frame;
        terrain::AlpineQuarters q;
        for (const std::int16_t m : af.m_pm) {
            q.cells += m >= 500 ? 1u : 0u;
        }
        for (int kind = 0; kind < 2; ++kind) {
            for (const terrain::Instance& it : scene_.placement.kinds[static_cast<std::size_t>(kind)]) {
                const terrain::AlpineAt a = terrain::alpine_at(af, static_cast<std::int64_t>(std::floor(it.x)) + 8 * static_cast<std::int64_t>(n),
                                                               static_cast<std::int64_t>(std::floor(it.z)) + 8 * static_cast<std::int64_t>(n));
                if (a.m >= 500) {
                    ++q.trees[static_cast<std::size_t>(std::clamp(a.t / 250, 0, 3))];
                }
            }
        }
        alpine_status_ = terrain::alpine_quarters_text(q) + (alpine_.on() ? "" : "; tree line off");
        godot::UtilityFunctions::print("TerrainPreview: ", to_godot(alpine_status_));
    }
    species_open();  // V3D-09 5, 8.2: the coast distance and the tile caps
    scene_.forest_column = have_biome ? terrain::forest_column(layout, scene_.ground) : n / 2;
    scene_.forest = terrain::forest_start_cell(layout, scene_.ground, scene_.forest_column);
    scene_.peak = terrain::peak_view(layout, scene_.elevation, scene_.ground);
    timings_.placement = now_usec() - t0;

    t0 = now_usec();
    if (scene_.detail_spacing == 0) {
        // Little-endian floats for FORMAT_RF: the host's own byte order on
        // x86_64, the only target of the extension. Control values are bit
        // patterns, copied with memcpy, never through float arithmetic.
        godot::PackedByteArray bytes;
        bytes.resize(static_cast<int64_t>(cells * sizeof(float)));
        std::memcpy(bytes.ptrw(), scene_.heights.data(), cells * sizeof(float));
        height_image_ = godot::Image::create_from_data(n, n, false, godot::Image::FORMAT_RF, bytes);
        godot::PackedByteArray control;
        control.resize(static_cast<int64_t>(cells * sizeof(std::uint32_t)));
        std::memcpy(control.ptrw(), scene_.control.data(), cells * sizeof(std::uint32_t));
        control_image_ = godot::Image::create_from_data(n, n, false, godot::Image::FORMAT_RF, control);
        godot::PackedByteArray rgba;
        rgba.resize(static_cast<int64_t>(scene_.colours.size()));
        std::memcpy(rgba.ptrw(), scene_.colours.data(), scene_.colours.size());
        colour_image_ = godot::Image::create_from_data(n, n, false, godot::Image::FORMAT_RGBA8, rgba);
        timings_.images = now_usec() - t0;
    }

    corruption_colours();  // V3D-09 7.4 row 7
    const bool have_class = godot::ClassDBSingleton::get_singleton()->class_exists("Terrain3D");
    if (have_class && !no_terrain3d_) {
        if (!make_terrain()) {
            status_lines_.push_back("Terrain3D could not be created; see the log.");
        }
    } else {
        status_lines_.push_back(NO_TERRAIN3D_TEXT);
    }

    place_sea();
    water_surface_open();  // V3D-12 (interim surface of part 1)
    apply_light();
    markers_open();  // V3D-05 10: after the vegetation, before place_start
    place_start();
    weather_open();  // V3D-14 8.1: the weather at the start cell (once per run)
    mood_update(godot::Vector3(fly_.x, fly_.y, fly_.z), true);  // V3D-14 6.3: the moods at the start
    wind_update(godot::Vector3(fly_.x, fly_.y, fly_.z), true);  // V3D-14 7: the strength and the mist window at the start
    mood_probe();
    near_open();
    crags_open();  // V3D-13 part 13b
    cover_open();  // V3D-08 5
    prewarm_open();  // V3D-10 round 2

    tour_check_cells();
    if (opt_at_) {
        const auto [x, y] = *opt_at_;
        if (x < 0 || y < 0 || x >= n || y >= n) {
            refuse("--at " + godot::String::num_int64(x) + " " + godot::String::num_int64(y) +
                   ": not a cell of this map (0 to " + godot::String::num_int64(n - 1) + ")");
        }
    }

    // Status lines (V3D-01 7, V3D-02 10.3).
    if (scene_.detail_spacing != 0) {
        const terrain::Layout& fl = scene_.field.layout;
        status_lines_.push_back(
            "ground detail: " + godot::String::num_int64(scene_.detail_spacing) + " m, " + godot::String::num_int64(fl.n) +
            " x " + godot::String::num_int64(fl.n) + " vertices in " +
            godot::String::num_int64(static_cast<int64_t>(fl.region_count) * fl.region_count) + " regions of " +
            godot::String::num_int64(fl.region_size) + ", " +
            godot::String::num_int64(static_cast<int64_t>(scene_.plan ? scene_.plan->pads.size() : 0)) + " pads; built in " +
            ms(timings_.field) + " ms on " + godot::String::num_int64(scene_.detail_threads) + " threads");
        if (scene_.detail_limited) {
            status_lines_.push_back(terrain::DETAIL_LIMIT_NOTE);
        }
    } else {
        status_lines_.push_back(terrain::DETAIL_OFF_STATUS);
    }
    // V3D-13 6.
    if (scene_.rock) {
        status_lines_.push_back(to_godot(terrain::rock_relief_status_text(scene_.rock_stats)));
        status_lines_.push_back(to_godot(terrain::rock_cover_status_text(scene_.rock_cover)));
        if (scene_.plan && scene_.plan->ground_kinds) {
            status_lines_.push_back(to_godot(terrain::ground_kinds_status_text(kind_counts_)));
        }
    } else {
        status_lines_.push_back(terrain::ROCK_RELIEF_OFF_STATUS);
    }
    status_lines_.push_back(to_godot(alpine_status_));  // V3D-13 4.10
    status_lines_.push_back(to_godot(rock_shading_status_));
    status_lines_.push_back(to_godot(ground_relief_status_));  // V3D-13 r13 4.9
    crags_status(status_lines_);
    if (boulders_on_) {
        std::uint32_t qmax = 0;
        const int bn = layout.n;
        for (int y = 0; y < bn; ++y) {
            for (int x = 0; x < bn; ++x) {
                qmax = std::max(qmax, terrain::boulder_density(boulder_inputs_, x, y));
            }
        }
        const std::uint32_t per_cell = (qmax >> 8) + ((qmax & 0xFFu) != 0 ? 1u : 0u);
        status_lines_.push_back("boulders: " + godot::String::num_int64(static_cast<int64_t>(per_cell) * 256) +
                                " per near cell at most, near tier only");
    } else if (have_biome) {
        const char* reason = no_boulders_ ? "--no-boulders"
                             : no_trees_ ? "--no-trees"
                             : veg_whole_map_ ? "--veg-whole-map"
                             : veg_radius_ <= 0.0 ? "--veg-radius 0"
                                                  : "no near tier";
        status_lines_.push_back(godot::String("boulders: off (") + reason + ")");
    }
    if (!have_biome) {
        status_lines_.push_back("no biome layer: ground drawn grey, no vegetation");
    } else {
        status_lines_.push_back(scene_.textured ? "ground: textured, 17 ground types" : "ground: flat colours");
        if (scene_.tiers) {
            // V3D-03 9.2.
            godot::String line = "vegetation: far tier " + godot::String::num_int64(static_cast<int64_t>(scene_.placement.kept())) +
                                 " trees and snags of " + godot::String::num_int64(static_cast<int64_t>(scene_.far_candidates)) +
                                 " (budget " + godot::String::num_int64(static_cast<int64_t>(instance_cap_)) + "); ";
            if (veg_radius_ > 0.0) {
                line += "near tier within " + godot::String::num_int64(static_cast<int64_t>(veg_radius_)) + " m in cells of 256 m";
            } else {
                line += "no near tier: no shrubs or reeds";
            }
            status_lines_.push_back(line);
        }
        if (scene_.vegetation && !scene_.tiers) {
            godot::String line = "vegetation: " + godot::String::num_int64(static_cast<int64_t>(scene_.placement.kept())) + " instances";
            if (scene_.placement.candidates > scene_.placement.cap) {
                line += ", thinned from " + godot::String::num_int64(static_cast<int64_t>(scene_.placement.candidates)) + " to the cap";
            }
            status_lines_.push_back(line);
        }
        if (scene_.vegetation) {
            if (!scene_.seed_known) {
                status_lines_.push_back("no seed in meta: vegetation placed with seed 0");
            }
            if (scene_.timber.empty()) {
                status_lines_.push_back("no timber layer: tree density from the biome alone");
            }
        } else {
            status_lines_.push_back("vegetation: off");
        }
        if ((at_forest_ || bench_) && !scene_.forest.found) {
            status_lines_.push_back("no forest on this map: the forest path starts at the map centre");
        }
        if (scene_.textured) {
            if (scene_.water.empty()) {
                status_lines_.push_back("no water layer: rivers not drawn");
            }
            if (scene_.temperature.empty()) {
                status_lines_.push_back("no temperature layer: no snow");
            }
        }
    }
    if (at_peak_ && !scene_.peak.found) {
        status_lines_.push_back("no land on this map: the peak view starts at the map centre");
    }
    if (const std::string items = terrain::restored_items(look_); !items.empty()) {
        status_lines_.push_back(to_godot("look: V3D-03 for " + items));  // V3D-04 9.2
    }
    // V3D-07 10.2.
    if (scene_.textured) {
        if (scene_.real_textures && real_.ok) {
            status_lines_.push_back("textures: real, " + godot::String::num_int64(real_.assets) + " assets at " +
                                    godot::String::num_int64(real_.size) + " (" + godot::String(terrain::compress_name(real_.compress)) +
                                    "), " + godot::String::num_int64(static_cast<int64_t>((real_.file_bytes + 500000) / 1000000)) +
                                    " MB of files; built in " + ms(real_.total_usec) + " ms");
        } else if (textures_real_ && real_.tried && !real_.ok) {
            status_lines_.push_back("textures: real assets missing or damaged (" + to_godot(real_.problem) + "): generated used");
        } else if (!textures_real_) {
            status_lines_.push_back("textures: generated (as V3D-06)");
        }
    }
    if (const std::string items = terrain::restored_items_v3d06(look7()); !items.empty()) {
        status_lines_.push_back(to_godot("look: V3D-06 for " + items));
    }
    // V3D-08 9.2.
    if (scene_.tiers) {
        if (scene_.models_real) {
            const int placeholder = std::max(0, terrain::SPECIES_SLOTS - models_.species);
            status_lines_.push_back("models: real, " + godot::String::num_int64(models_.species) + " species (" +
                                    godot::String::num_int64(placeholder) + " slots drawn by others of their kind), " +
                                    godot::String::num_int64(static_cast<int64_t>((models_.file_bytes + 500000) / 1000000)) +
                                    " MB of files; built in " + ms(models_.total_usec) + " ms");
            if (scene_.v9) {
                status_lines_.push_back(to_godot(species_status_line()));  // V3D-09 9
            }
        } else if (models_opt_real_ && look8_.models && models_.tried && !models_.ok) {
            status_lines_.push_back("models: real assets missing or damaged (" + to_godot(models_.problem) + "): placeholders used");
        } else {
            status_lines_.push_back("models: placeholder (as V3D-07)");
        }
        if (cover_ != nullptr) {
            const double f = cover_radius_ * static_cast<double>(terrain::COVER_FULL) / terrain::COVER_RADIUS_DEFAULT;
            const double e = cover_radius_ * static_cast<double>(terrain::COVER_END) / terrain::COVER_RADIUS_DEFAULT;
            status_lines_.push_back("ground cover: within " + godot::String::num_int64(static_cast<int64_t>(cover_radius_)) +
                                    " m in cells of 32 m, full to " + godot::String::num_int64(static_cast<int64_t>(f)) + " m, gone by " +
                                    godot::String::num_int64(static_cast<int64_t>(e)) + " m, density " +
                                    godot::String::num_int64(cover_density_) + " per mille");
        } else {
            status_lines_.push_back("ground cover: off");
        }
    }
    if (const std::string items = terrain::restored_items_v3d07(look8_); !items.empty()) {
        status_lines_.push_back(to_godot("look: V3D-07 for " + items));
    }
    if (scene_.tiers) {
        status_lines_.push_back(to_godot(corruption_status()));  // V3D-09 9
    }
    if (const std::string items = terrain::restored_items_v3d08(look9_); !items.empty()) {
        status_lines_.push_back(to_godot("look: V3D-08 for " + items));
    }
    {
        const terrain::Look7 l = look7();
        godot::String line = !look_.light ? "light: sun 315/40" : l.light ? "light: sun 210/39" : "light: sun 210/45";
        if (l.shadows) {
            line += ", shadows to " + godot::String::num_int64(shadow_distance_) + " m in " + godot::String::num_int64(shadow_splits_) +
                    (shadow_splits_ == 1 ? " split" : " splits");
            if (shadow_atlas_set_ > 0 && shadow_atlas_set_ != 4096) {
                // V3D-14 6.13 (the vr quality): the finer near split.
                line += ", first split to " + godot::String::num_int64(shadow_distance_ * shadow_split1_pm_ / 1000) + " m, atlas " +
                        godot::String::num_int64(shadow_atlas_set_);
            }
        }
        if (l.ao && ssao_q_) {
            line += ", SSAO";
        }
        status_lines_.push_back(line);
    }
    drawn_.instance_cap = instance_cap_;  // V3D-10 8.2: what this open drew
    drawn_.far_end = far_end_;
    status_lines_.push_back(to_godot(quality_status_line()));
    status_lines_.push_back(to_godot(atmosphere_status()));  // V3D-14 10.4
    print_atmosphere_status();                               // R8
    for (const godot::String& line : marker_status_) {
        status_lines_.push_back(line);  // V3D-05 8.4
    }
    if (scene_.water_depth.empty()) {
        status_lines_.push_back("no water_depth layer: lakes drawn at their beds");
    }
    if (!scene_.water.empty()) {
        status_lines_.push_back(to_godot(look_v3d11_water_        ? std::string(terrain::WATER_STATUS_V3D11)
                                         : scene_.detail_spacing == 0 ? std::string(terrain::WATER_STATUS_PAINTED)
                                                                      : terrain::water_status_text(water_)));
    }
    const std::size_t unknown = terrain::unknown_biome_cells(scene_.biome, records);
    if (unknown > 0) {
        status_lines_.push_back(godot::String::num_int64(static_cast<int64_t>(unknown)) + " cells of unknown biome drawn magenta");
    }
    for (const auto& note : notes) {
        status_lines_.push_back(note);
    }
    show_status();
    after_load();
    return true;
}

void TerrainPreview::build_ground_assets() {
    // V3D-02 9.1 step 3: once per process; the textures and meshes do not
    // depend on the world.
    if (albedo_textures_.empty()) {
        const std::uint64_t t0 = now_usec();
        for (int id = 0; id < terrain::GROUND_TYPE_COUNT; ++id) {
            const terrain::GroundTexture tex = terrain::build_ground_texture(static_cast<terrain::GroundType>(id));
            albedo_textures_.push_back(rgba_texture(tex.albedo, terrain::GROUND_TEXTURE_SIZE));
            normal_textures_.push_back(rgba_texture(tex.normal, terrain::GROUND_TEXTURE_SIZE));
            mean_grey_.push_back(tex.mean_grey);
        }
        timings_.ground_textures = now_usec() - t0;
    }
    if (mesh_scenes_[0].is_null()) {
        godot::Ref<godot::StandardMaterial3D> material;
        material.instantiate();
        material->set_flag(godot::BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
        material->set_flag(godot::BaseMaterial3D::FLAG_SRGB_VERTEX_COLOR, true);
        material->set_roughness(0.9f);
        material->set_cull_mode(godot::BaseMaterial3D::CULL_BACK);
        for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
            mesh_scenes_[static_cast<std::size_t>(kind)] =
                vegetation_scene(kind, material, veg_meshes_[static_cast<std::size_t>(kind)], look_);
        }
    }
}

bool TerrainPreview::make_terrain() {
    ground_maps_.reset();  // kept again after this import (keep_ground_maps)
    godot::ClassDBSingleton* classes = godot::ClassDBSingleton::get_singleton();
    godot::Object* object = classes->instantiate("Terrain3D");
    godot::Node3D* node = godot::Object::cast_to<godot::Node3D>(object);
    if (node == nullptr) {
        godot::UtilityFunctions::printerr("TerrainPreview: Terrain3D is not a Node3D");
        if (object != nullptr) {
            memdelete(object);
        }
        return false;
    }
    node->set_name("Terrain3D");
    node->set("vertex_spacing", scene_.field.layout.spacing);  // V1; V3D-06 3: s
    if (scene_.detail_spacing != 0) {
        node->set("mesh_lods", terrain::detail_mesh_lods(scene_.detail_spacing));  // V3D-06 3.2
    }
    if ((cost_ground_ & terrain::ground_bit(terrain::GroundPart::mesh)) != 0) {
        // V3D-16 r6: --cost-ground mesh, half the clipmap's mesh size (measuring only).
        ground_mesh_size_ = node->get("mesh_size");
        node->set("mesh_size", std::max<std::int64_t>(8, ground_mesh_size_ / 2));
    }
    node->set("free_editor_textures", false);             // no saved Assets file (5.3)

    const godot::Variant assets = classes->instantiate("Terrain3DAssets");
    godot::Object* assets_object = assets;
    if (assets_object != nullptr) {
        if (scene_.textured || scene_.vegetation) {
            build_ground_assets();
        }
        if (scene_.textured && scene_.real_textures && real_.ok) {
            set_real_texture_assets(assets_object);  // V3D-07 5.4 step 5
        } else if (scene_.textured) {
            // The seventeen ground types (V3D-02 3, V3D-04 4.1).
            const auto& records = world_->biome_records();
            for (int id = 0; id < terrain::GROUND_TYPE_COUNT; ++id) {
                const auto type = static_cast<terrain::GroundType>(id);
                const terrain::GroundTypeInfo& info = terrain::GROUND_TYPES[static_cast<std::size_t>(id)];
                const godot::Variant asset = classes->instantiate("Terrain3DTextureAsset");
                godot::Object* a = asset;
                if (a == nullptr) {
                    continue;
                }
                terrain::GroundTexture mean;
                mean.mean_grey = mean_grey_[static_cast<std::size_t>(id)];
                auto c = terrain::albedo_colour(type, mean, records);
                // V3D-12 4.1: the bed (id 13) under this stage's water takes the
                // shore's grain at a neutral mean; the colour map gives it the
                // silt or gravel colour (V3D-02's near-white water tile read pale).
                const std::size_t src = water_new_ && id == static_cast<int>(terrain::BED_ID) ? 14u : static_cast<std::size_t>(id);
                if (src != static_cast<std::size_t>(id)) {
                    const double m = std::max(std::pow((mean_grey_[src] / 255.0 + 0.055) / 1.055, 2.4), 1e-4);
                    const auto k = static_cast<float>(terrain::BED_TEXTURE_MEAN / m);
                    c = {k, k, k};
                }
                a->set("name", godot::String("ground ") + godot::String::num_int64(id));
                a->set("albedo_texture", albedo_textures_[src]);
                a->set("normal_texture", normal_textures_[src]);
                // albedo_color passes through an sRGB-to-linear conversion on its
                // way to the shader, so 3.3's linear value is encoded first.
                a->set("albedo_color", godot::Color(terrain::srgb_encode(c[0]), terrain::srgb_encode(c[1]),
                                                    terrain::srgb_encode(c[2]), 1.0f));
                a->set("uv_scale", info.uv_scale);
                const float detile = (id == 0 || id == 13) ? 0.0f : 0.2f;
                a->set("detiling_rotation", detile);
                a->set("detiling_shift", detile);
                assets_object->call("set_texture_asset", id, asset);
            }
        } else {
            // Texture asset 0 (V3D-01 5.3, V7): white albedo (alpha =
            // height), flat normal (alpha = roughness), both built in code.
            const godot::Variant asset = classes->instantiate("Terrain3DTextureAsset");
            if (godot::Object* a = asset; a != nullptr) {
                a->set("name", "white");
                a->set("albedo_texture", flat_texture(255, 255, 255, 0));
                a->set("normal_texture", flat_texture(128, 128, 255, 230));
                assets_object->call("set_texture_asset", 0, asset);
            }
        }
        if (scene_.vegetation && scene_.v9) {
            // V3D-09 8.1: four far ids, one per class: the class's impostor
            // alone (the model LODs are the near tier's), to its range end.
            for (int c = 0; c < terrain::FAR_CLASSES; ++c) {
                const ImpostorClass& ic = models_.classes[static_cast<std::size_t>(c)];
                const godot::Variant asset = classes->instantiate("Terrain3DMeshAsset");
                godot::Object* a = asset;
                if (a == nullptr) {
                    continue;
                }
                a->set("scene_file", ic.scene.is_valid() ? ic.scene : mesh_scenes_[static_cast<std::size_t>(c == 1 ? 1 : c == 0 ? 0 : 4)]);
                a->set("name", godot::String("far class ") + godot::String::num_int64(c));
                a->set("enabled", trees_visible_);
                a->set("height_offset", 0.0f);
                a->set("visibility_layers", 1);
                a->set("cast_shadows", 0);
                a->set("lod0_range", std::min(ic.far_end > 0.0f ? ic.far_end : 6000.0f, static_cast<float>(far_end_)));  // V3D-10 --far-end
                a->set("fade_margin", 0.0f);
                assets_object->call("set_mesh_asset", static_cast<int64_t>(c), asset);
            }
        } else if (scene_.vegetation && scene_.models_real) {
            // V3D-08 6.3: one mesh asset per far slot (ids of FAR_SLOTS),
            // its four LODs and ranges; a slot without a model takes its
            // kind's placeholder scene. Shadows on LOD 0 to 2 (W49).
            for (std::size_t id = 0; id < terrain::FAR_SLOTS.size(); ++id) {
                const int slot = terrain::FAR_SLOTS[id];
                const terrain::SpeciesInfo& sp = terrain::SPECIES[static_cast<std::size_t>(slot)];
                const godot::Variant asset = classes->instantiate("Terrain3DMeshAsset");
                godot::Object* a = asset;
                if (a == nullptr) {
                    continue;
                }
                const bool real = models_.slot_scenes[static_cast<std::size_t>(slot)].is_valid();
                a->set("scene_file", real ? models_.slot_scenes[static_cast<std::size_t>(slot)]
                                          : mesh_scenes_[static_cast<std::size_t>(sp.kind)]);
                a->set("name", godot::String(sp.name) + " " + godot::String::num_int64(slot));
                a->set("enabled", trees_visible_);
                a->set("height_offset", 0.0f);
                a->set("visibility_layers", 1);
                if (real) {
                    // Two LODs (terrain_preview_models.cpp): LOD 1 to 150 m, the impostor to 6,000 (3,000).
                    // Headset feedback 3 (M): LOD 1 drawn as far as the shader may keep it.
                    a->set("lod0_range", sp.near[1].end * std::max(1.0f, impostor_scale()));
                    a->set("lod1_range", sp.far_last_end);
                    a->set("cast_shadows", veg_shadows_on() ? 1 : 0);
                    if (veg_shadows_on()) {
                        a->set("last_shadow_lod", 0);
                    }
                } else {
                    const terrain::VegetationKindInfo& info = terrain::VEGETATION_KINDS_INFO[static_cast<std::size_t>(sp.kind)];
                    a->set("cast_shadows", 0);
                    a->set("lod0_range", info.lod0_range);
                    if (info.lods > 1) {
                        a->set("lod1_range", info.lod1_range);
                    }
                }
                // Second tuning round: with real models the LOD ranges overlap
                // by Terrain3D's largest margin and each instance's shader
                // picks its LOD (lod_fade_glsl); placeholders switch hard.
                a->set("fade_margin", real ? FAR_LOD_MARGIN : 0.0f);
                assets_object->call("set_mesh_asset", static_cast<int64_t>(id), asset);
            }
        } else if (scene_.vegetation) {
            // Mesh assets 0 to 4 (V3D-02 6.1): scene_file first, since
            // set_scene_file resets name, height offset, density and LOD
            // ranges.
            for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
                const terrain::VegetationKindInfo& info = terrain::VEGETATION_KINDS_INFO[static_cast<std::size_t>(kind)];
                const godot::Variant asset = classes->instantiate("Terrain3DMeshAsset");
                godot::Object* a = asset;
                if (a == nullptr) {
                    continue;
                }
                a->set("scene_file", mesh_scenes_[static_cast<std::size_t>(kind)]);
                a->set("name", info.name);
                a->set("enabled", trees_visible_);
                a->set("height_offset", 0.0f);
                a->set("cast_shadows", 0);
                a->set("visibility_layers", 1);
                a->set("lod0_range", info.lod0_range);
                if (info.lods > 1) {
                    a->set("lod1_range", info.lod1_range);
                }
                a->set("fade_margin", 0.0f);
                assets_object->call("set_mesh_asset", kind, asset);
            }
        }
        node->set("assets", assets);
    }

    add_child(node);
    terrain_ = node;
    if (scene_.field.layout.region_size != terrain::REGION_SIZE) {
        // W30: the property's setter (change_region_size) does nothing before
        // the node is in the tree, since Terrain3D's data object does not
        // exist yet; with no regions it only sets the size.
        node->call("change_region_size", scene_.field.layout.region_size);
    }
    // After entering the tree, Terrain3D's subsystems exist.
    node->set("collision_mode", 0);  // V9: Disabled
    const godot::Variant material = node->get("material");
    if (godot::Object* m = material; m != nullptr) {
        m->set("world_background", 0);  // V8: None
    }
    node->set("cast_shadows", 1);  // V3D-07 9.1: the only shadow caster
    apply_material_features();     // V3D-07 7.2
    // V10. V3D-11 headset feedback 1: in VR the clipmap follows the head;
    // following the idle flat camera left the walker on LOD 1+ geometry a
    // hundred metres from the start, which the rig's ground did not match.
    node->call("set_camera", vr_active_ && vr_session_.head() != nullptr ? static_cast<godot::Camera3D*>(vr_session_.head()) : camera_);

    godot::Object* data = node->call("get_data");
    if (data == nullptr) {
        godot::UtilityFunctions::printerr("TerrainPreview: Terrain3D has no data object");
        return false;
    }
    godot::TypedArray<godot::Image> images;
    images.push_back(height_image_);
    images.push_back(control_image_);
    images.push_back(colour_corrupted_.is_valid() ? colour_corrupted_ : colour_image_);  // V3D-09 7.4 row 7
    const float origin = scene_.layout->origin;
    const std::uint64_t t0 = now_usec();
    data->call("import_images", images, godot::Vector3(origin, 0.0f, origin), 0.0f, 1.0f);  // V3, V4
    import_end_usec_ = now_usec();
    timings_.import = import_end_usec_ - t0;
    crags_keep_maps();  // V3D-13 13b: placed rock reads the colour and control maps after the import
    if (scene_.detail_spacing != 0 && check_dir_.is_empty()) {
        // V3D-06 13.1 step 5: the images are not needed after the import (the
        // check keeps them to compare). V3D-08 4.2: the ground cover reads
        // the fine control, so its bytes are kept (shared, never written).
        if (ground_cover_opt_ && look8_.cover && control_image_.is_valid()) {
            cover_control_ = control_image_->get_data();
        }
        height_image_.unref();
        control_image_.unref();
        colour_image_.unref();
        colour_corrupted_.unref();
    }
    add_vegetation();
    import_end_usec_ = now_usec();  // the first frame starts after the transfer (V3D-02 12)
    return true;
}

void TerrainPreview::add_vegetation() {
    // V3D-02 9.1 step 5. add_transforms copies each region's and each
    // instancer cell's colour array once per instance it appends (Terrain3D
    // writes a PackedColorArray back for every push), so one call with every
    // instance of a kind is quadratic in a region's count. The instances
    // are therefore handed over one instancer cell (32 x 32 vertices, 512 m)
    // at a time, in placement order within each cell, which gives the same
    // stored instances.
    if (!scene_.vegetation || terrain_ == nullptr) {
        return;
    }
    godot::Object* instancer = terrain_->call("get_instancer");
    if (instancer == nullptr) {
        godot::UtilityFunctions::printerr("TerrainPreview: Terrain3D has no instancer");
        return;
    }
    const std::uint64_t t0 = now_usec();
    if (scene_.v9) {
        branch_counts_ = {};
        add_vegetation_v9(instancer);  // V3D-09 8.1
        godot::UtilityFunctions::print(godot::String("branch check: ") + (models_.branch_check ? "on" : "off") + ", " +
                                       godot::String::num_int64(static_cast<int64_t>(branch_counts_.trees)) + " trees, " +
                                       godot::String::num_int64(static_cast<int64_t>(branch_counts_.changed)) + " drawn with another model, " +
                                       godot::String::num_int64(static_cast<int64_t>(branch_counts_.dropped)) + " dropped (low branches under the ground, stems above it); " +
                                       godot::String::num_int64(static_cast<int64_t>(branch_counts_.floating)) + " with a stem's foot more than " +
                                       godot::String::num(static_cast<double>(terrain::STEM_FLOAT_M), 2) + " m above the ground (highest " +
                                       godot::String::num(static_cast<double>(branch_counts_.worst_float), 2) + " m)");
        instancer->call("update_mmis", -1, godot::Vector2i(0, 0), true);
        timings_.transfer = now_usec() - t0;
        return;
    }
    // V3D-06 10: the instancer cells of the fine layout (32 vertices, 32 s m).
    const terrain::Layout& layout = scene_.field.layout;
    const float region_m = static_cast<float>(layout.region_size) * layout.spacing;
    const int cells_per_region = layout.region_size / 32;
    const int cells_per_axis = layout.region_count * cells_per_region;
    const float lo = layout.origin;
    std::vector<bool> used(static_cast<std::size_t>(cells_per_axis) * static_cast<std::size_t>(cells_per_axis), false);
    // V3D-08 6.3: with real models each far instance's mesh id is its
    // slot's far id; the lists keep placement order.
    std::vector<std::vector<terrain::Instance>> by_id;
    if (scene_.models_real) {
        by_id.resize(terrain::FAR_SLOTS.size());
        for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
            for (const terrain::Instance& in : scene_.placement.kinds[static_cast<std::size_t>(kind)]) {
                const int d = terrain::species_draw_at(kind, in, species_mask());
                const int id = terrain::far_id_of_slot(d >= 0 ? d : terrain::species_of(kind, in.ground, in.hash));
                if (id >= 0) {
                    by_id[static_cast<std::size_t>(id)].push_back(in);
                }
            }
        }
    }
    const int ids = scene_.models_real ? static_cast<int>(terrain::FAR_SLOTS.size()) : terrain::VEGETATION_KINDS;
    for (int kind = 0; kind < ids; ++kind) {
        const auto& list = scene_.models_real ? by_id[static_cast<std::size_t>(kind)] : scene_.placement.kinds[static_cast<std::size_t>(kind)];
        if (list.empty()) {
            continue;
        }
        // Group the instances by instancer cell, keeping placement order.
        std::vector<std::uint32_t> cell_of(list.size());
        std::vector<std::uint32_t> count(static_cast<std::size_t>(cells_per_axis) * static_cast<std::size_t>(cells_per_axis) + 1, 0);
        for (std::size_t i = 0; i < list.size(); ++i) {
            const int cx = std::clamp(static_cast<int>(std::floor((list[i].x - lo) / (region_m / static_cast<float>(cells_per_region)))), 0, cells_per_axis - 1);
            const int cz = std::clamp(static_cast<int>(std::floor((list[i].z - lo) / (region_m / static_cast<float>(cells_per_region)))), 0, cells_per_axis - 1);
            cell_of[i] = static_cast<std::uint32_t>(cz * cells_per_axis + cx);
            ++count[cell_of[i] + 1];
        }
        for (std::size_t c = 1; c < count.size(); ++c) {
            count[c] += count[c - 1];
        }
        std::vector<std::uint32_t> order(list.size());
        {
            std::vector<std::uint32_t> next(count.begin(), count.end() - 1);
            for (std::size_t i = 0; i < list.size(); ++i) {
                order[next[cell_of[i]]++] = static_cast<std::uint32_t>(i);
            }
        }
        for (std::size_t c = 0; c + 1 < count.size(); ++c) {
            if (count[c] == count[c + 1]) {
                continue;
            }
            used[c] = true;
            godot::TypedArray<godot::Transform3D> transforms;
            godot::PackedColorArray colours;
            colours.resize(static_cast<int64_t>(count[c + 1] - count[c]));
            int64_t slot = 0;
            for (std::uint32_t k = count[c]; k < count[c + 1]; ++k) {
                const terrain::Instance& in = list[order[k]];
                const float s = static_cast<float>(in.scale_pm) / 1000.0f;
                const float yaw = static_cast<float>(in.yaw1024) * 6.28318530717958647692f / 1024.0f;
                const godot::Basis basis = godot::Basis(godot::Vector3(0.0f, 1.0f, 0.0f), yaw).scaled(godot::Vector3(s, s, s));
                transforms.push_back(godot::Transform3D(basis, godot::Vector3(in.x, in.y, in.z)));
                const float v = static_cast<float>(200 + static_cast<int>(in.tint) * 55 / 255) / 255.0f;
                colours.set(slot++, godot::Color(v, v, v, 1.0f));
            }
            instancer->call("add_transforms", kind, transforms, colours, false);
        }
    }
    instancer->call("update_mmis", -1, godot::Vector2i(0, 0), true);
    timings_.transfer = now_usec() - t0;
    scene_.far_instancer_cells = static_cast<std::uint64_t>(std::count(used.begin(), used.end(), true));
}

void TerrainPreview::place_sea() {
    // V3D-02 7: a plane of 800 km faded by depth fog to the sky's ground
    // colour, so it reaches the horizon with no visible edge.
    const float side = SEA_SIDE;
    godot::Ref<godot::PlaneMesh> plane;
    plane.instantiate();
    plane->set_size(godot::Vector2(side, side));
    godot::Ref<godot::StandardMaterial3D> material;
    material.instantiate();
    material->set_albedo(rgb_colour(scene_.sea_rgb));
    if (water_new_) {
        // V3D-12 5.1: the water shader (its far sea blends to the unshaded
        // deep colour from 4 to 8 km, as V3D-04 6 below). r4 (finding 6): a
        // fixed grid, fine over the map (see sea_grid), not two triangles.
        water_make_materials();
        const terrain::SeaGrid g = terrain::sea_grid(16.0f * static_cast<float>(scene_.layout ? scene_.layout->n : 1024), 0.5f * side);
        godot::PackedVector3Array vertices;
        godot::PackedVector3Array normals;
        godot::PackedInt32Array indices;
        const auto nv = static_cast<int64_t>(g.positions.size() / 3);
        vertices.resize(nv);
        normals.resize(nv);
        for (int64_t k = 0; k < nv; ++k) {
            const auto u = static_cast<std::size_t>(k);
            vertices.set(k, godot::Vector3(g.positions[3 * u], 0.0f, g.positions[3 * u + 2]));
            normals.set(k, godot::Vector3(0.0f, 1.0f, 0.0f));
        }
        indices.resize(static_cast<int64_t>(g.indices.size()));
        for (std::size_t k = 0; k < g.indices.size(); ++k) {
            indices.set(static_cast<int64_t>(k), static_cast<int32_t>(g.indices[k]));
        }
        godot::Array arrays;
        arrays.resize(godot::Mesh::ARRAY_MAX);
        arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
        arrays[godot::Mesh::ARRAY_NORMAL] = normals;
        arrays[godot::Mesh::ARRAY_INDEX] = indices;
        godot::Ref<godot::ArrayMesh> grid;
        grid.instantiate();
        grid->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
        grid->surface_set_material(0, sea_mat_);
        sea_->set_mesh(grid);
        sea_->set_position(godot::Vector3(0.0f, 0.0f, 0.0f));
    } else if (look_.sea) {
        // V3D-04 6: unshaded, so the sea, the fog and the sky below the
        // horizon are one colour and no lighter band can form.
        material->set_shading_mode(godot::BaseMaterial3D::SHADING_MODE_UNSHADED);
    } else {
        material->set_roughness(0.2f);
    }
    if (!water_new_) {
        plane->set_material(material);
        sea_->set_mesh(plane);
        sea_->set_position(godot::Vector3(0.0f, 0.0f, 0.0f));
    }
    camera_->set_far(CAMERA_FAR);
    // Beyond the plane the sky's ground shows below the horizon; give it the
    // sea's colour so the sea reads as reaching the horizon (9.3 G1).
    if (auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"))) {
        const godot::Ref<godot::Environment> env = env_node->get_environment();
        if (env.is_valid()) {
            env->set_fog_enabled(true);
            env->set_fog_mode(godot::Environment::FOG_MODE_DEPTH);
            env->set_fog_light_color(rgb_colour(scene_.sea_rgb));
            env->set_fog_light_energy(1.0f);
            env->set_fog_density(1.0f);
            env->set_fog_sun_scatter(0.0f);
            env->set_fog_aerial_perspective(0.0f);
            env->set_fog_sky_affect(0.0f);
            env->set_fog_depth_begin(FOG_BEGIN);
            env->set_fog_depth_end(FOG_END);
            env->set_fog_depth_curve(1.0f);
        }
        if (env.is_valid()) {
            set_sky_ground(rgb_colour(scene_.sea_rgb));
        }
    }
    apply_fog();
}

void TerrainPreview::apply_fog() {
    auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
    if (env_node == nullptr) {
        return;
    }
    const godot::Ref<godot::Environment> env = env_node->get_environment();
    if (!env.is_valid()) {
        return;
    }
    // V3D-14 5.4 and 9: the haze takes 5.3's horizon colour (V3D-08's
    // SKY_HORIZON_RGB at the default afternoon); the sea below the horizon
    // and far out follows the light (exactly the sea's colour by day).
    const terrain::SkyState st = sky_state_now();
    const double sea_k = look13_.sky ? 1.0 : terrain::sea_light_factor(st.light);
    godot::Color sea = rgb_colour(scene_.sea_rgb);
    if (sea_k < 1.0) {
        const auto k = static_cast<float>(sea_k);
        sea = godot::Color(sea.r * k, sea.g * k, sea.b * k);
    }
    if (sea_mat_.is_valid() && (sea_k < 1.0 || sea_dimmed_)) {
        sea_mat_->set_shader_parameter("sea_deep", godot::Vector3(sea.r, sea.g, sea.b));  // the far sea's unlit colour
        sea_dimmed_ = sea_k < 1.0;
    }
    godot::Color ground = sea;
    if (fog_on()) {
        // Depth fog in the sky's horizon colour; the sea far out and the
        // sky below the horizon take the same mix, so no edge shows.
        // V3D-14 6.5: the moods move its begin, end and colour (the
        // horizon colour with every weight 0); 6.6 the ground mist; the
        // fairy stand-in's glow toward the sun.
        const terrain::MoodLook ml = mood_look_now();
        const godot::Color horizon(static_cast<float>(ml.fog[0]), static_cast<float>(ml.fog[1]), static_cast<float>(ml.fog[2]));
        env->set_fog_enabled(true);
        env->set_fog_mode(godot::Environment::FOG_MODE_DEPTH);
        env->set_fog_light_color(horizon);
        env->set_fog_light_energy(1.0f);
        env->set_fog_density(terrain::FOG8_DENSITY);
        env->set_fog_sky_affect(0.0f);
        env->set_fog_depth_begin(static_cast<float>(ml.fog_begin));
        env->set_fog_depth_end(static_cast<float>(ml.fog_end));
        env->set_fog_depth_curve(terrain::FOG8_CURVE);
        env->set_fog_sun_scatter(static_cast<float>(ml.sun_scatter));
        mood_fog_height_ = mood_ground_ + static_cast<float>(terrain::MOOD_MIST_HEIGHT_M);
        env->set_fog_height(ml.height_fog_density > 0.0 ? mood_fog_height_ : 0.0f);
        env->set_fog_height_density(static_cast<float>(ml.height_fog_density));
        ground = sea.lerp(horizon, terrain::FOG8_DENSITY);
    } else {
        env->set_fog_sun_scatter(0.0f);
        env->set_fog_height(0.0f);
        env->set_fog_height_density(0.0f);
        env->set_fog_light_color(sea);
        env->set_fog_density(1.0f);
        env->set_fog_depth_begin(FOG_BEGIN);
        env->set_fog_depth_end(FOG_END);
        env->set_fog_depth_curve(1.0f);
    }
    set_sky_ground(ground);
    set_sky_far_sea(sea);  // V3D-14 r4: the sky's lowest degrees meet the fogged far sea
    env->set_adjustment_enabled(grade_on());
    if (grade_on()) {
        env->set_adjustment_saturation(static_cast<float>(mood_look_now().saturation));  // V3D-14 6.5
        env->set_adjustment_contrast(terrain::GRADE_CONTRAST);
        env->set_adjustment_brightness(terrain::GRADE_BRIGHTNESS);
    }
}

bool TerrainPreview::toggle_fog() {
    if (!look8_.fog) {
        return false;
    }
    fog_on_ = !fog_on_;
    apply_fog();
    print_atmosphere_status();  // V3D-14 9: the status says fog off
    return fog_on_;
}

void TerrainPreview::apply_light() {
    // V3D-04 5: the sun and the ambient light of the look, in every mode;
    // V3D-07 9.1: the lower sun, terrain shadows and SSAO.
    const bool v4 = look_.light;
    const terrain::Look7 l7 = look7();
    // V3D-14 5.2, 5.3, 5.5: the time of day moves the sun (at the default
    // afternoon exactly V3D-07's 210/39 and its light), and the moon
    // opposite it casts the shadows at night (R7).
    const bool moves = time_moves_sun();
    const terrain::SkyState st = sky_state_now();
    const auto d = !v4       ? terrain::sun_direction(terrain::V3D03_SUN_AZIMUTH_DEG, terrain::V3D03_SUN_ELEVATION_DEG)
                   : moves    ? terrain::sun_direction(static_cast<float>(st.sun.azimuth_deg), static_cast<float>(st.sun.elevation_deg))
                   : l7.light ? terrain::sun_direction(terrain::SUN_AZIMUTH_DEG, terrain::SUN7_ELEVATION_DEG)
                              : terrain::sun_direction(terrain::SUN_AZIMUTH_DEG, terrain::SUN_ELEVATION_DEG);
    const bool moon_casts = moves && !st.sun_casts && moon_ != nullptr;
    if (moon_ != nullptr) {
        const godot::Vector3 md(-d[0], -d[1], -d[2]);
        moon_->set_visible(moves && st.moon_visible);
        moon_->set_basis(godot::Basis::looking_at(md, std::abs(md.y) > 0.999f ? godot::Vector3(0.0f, 0.0f, 1.0f) : godot::Vector3(0.0f, 1.0f, 0.0f)));
        moon_->set_color(godot::Color(static_cast<float>(terrain::MOON_COLOUR[0]), static_cast<float>(terrain::MOON_COLOUR[1]),
                                      static_cast<float>(terrain::MOON_COLOUR[2])));
        moon_->set_param(godot::Light3D::PARAM_ENERGY, static_cast<float>(st.moon_energy * mood_look_now().sun_factor * weather_sun_factor()));  // V3D-14 6.5, 8.2
        moon_->set_shadow(l7.shadows && moon_casts && !cost_hides(terrain::CostClass::shadows));  // V3D-16 5.3
        if (l7.shadows && moon_casts) {
            moon_->set_shadow_mode(shadow_splits_ == 1   ? godot::DirectionalLight3D::SHADOW_ORTHOGONAL
                                   : shadow_splits_ == 2 ? godot::DirectionalLight3D::SHADOW_PARALLEL_2_SPLITS
                                                         : godot::DirectionalLight3D::SHADOW_PARALLEL_4_SPLITS);
            moon_->set_param(godot::Light3D::PARAM_SHADOW_MAX_DISTANCE, static_cast<float>(shadow_distance_));
            moon_->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_1_OFFSET, shadow_split1_now());
            moon_->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_2_OFFSET, terrain::SHADOW_SPLITS[1]);
            moon_->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_3_OFFSET, terrain::SHADOW_SPLITS[2]);
            moon_->set_blend_splits(true);
            moon_->set_param(godot::Light3D::PARAM_SHADOW_NORMAL_BIAS, terrain::SHADOW_NORMAL_BIAS);
            moon_->set_param(godot::Light3D::PARAM_SHADOW_OPACITY, (look9_.species ? terrain::SHADOW_OPACITY9 : 1.0f) * static_cast<float>(weather_shadow_factor()));
        }
    }
    if (sun_ != nullptr) {
        sun_->set_basis(godot::Basis::looking_at(godot::Vector3(d[0], d[1], d[2]), godot::Vector3(0.0f, 1.0f, 0.0f)));
        // V3D-13 18.2: toward the light that casts (the moon at night).
        const godot::Vector3 toward = moon_casts ? godot::Vector3(d[0], d[1], d[2]).normalized() : -godot::Vector3(d[0], d[1], d[2]).normalized();
        godot::RenderingServer::get_singleton()->global_shader_parameter_set(SUN_TOWARD_GLOBAL, toward);
        sun_->set_param(godot::Light3D::PARAM_ENERGY, static_cast<float>(mood_look_now().sun_energy));  // V3D-14 6.5: the base times the moods' factor
        {
            // V3D-14 r7: the moods' tint (1 with every weight 0: the colour as before).
            const terrain::Rgb tint = mood_look_now().sun_tint;
            const terrain::Rgb base = moves ? st.light.sun_colour : terrain::Rgb{1.0, 1.0, 1.0};
            sun_->set_color(godot::Color(static_cast<float>(base[0] * tint[0]), static_cast<float>(base[1] * tint[1]), static_cast<float>(base[2] * tint[2])));
            sun_tinted_ = tint[0] != 1.0 || tint[1] != 1.0 || tint[2] != 1.0;
        }
        sun_->set_visible(!moves || st.sun_visible);
        sun_->set_shadow(l7.shadows && !moon_casts && !cost_hides(terrain::CostClass::shadows));  // V3D-16 5.3
        if (l7.shadows && !moon_casts) {
            // V3D-10 8.2: the distance and the split count of the level.
            sun_->set_shadow_mode(shadow_splits_ == 1   ? godot::DirectionalLight3D::SHADOW_ORTHOGONAL
                                  : shadow_splits_ == 2 ? godot::DirectionalLight3D::SHADOW_PARALLEL_2_SPLITS
                                                        : godot::DirectionalLight3D::SHADOW_PARALLEL_4_SPLITS);
            sun_->set_param(godot::Light3D::PARAM_SHADOW_MAX_DISTANCE, static_cast<float>(shadow_distance_));
            sun_->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_1_OFFSET, shadow_split1_now());
            sun_->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_2_OFFSET, terrain::SHADOW_SPLITS[1]);
            sun_->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_3_OFFSET, terrain::SHADOW_SPLITS[2]);
            sun_->set_blend_splits(true);
            sun_->set_param(godot::Light3D::PARAM_SHADOW_NORMAL_BIAS, terrain::SHADOW_NORMAL_BIAS);
            sun_->set_param(godot::Light3D::PARAM_SHADOW_OPACITY, (look9_.species ? terrain::SHADOW_OPACITY9 : 1.0f) * static_cast<float>(weather_shadow_factor()));  // V3D-14 8.2
        }
    }
    // V3D-14 6.13: the casting light rolled about its axis (a new direction
    // takes a new roll).
    shadow_roll_valid_ = false;
    shadow_roll_frame();
    // V3D-14 r5 (headset review of part 1): Godot's soft filter turns its
    // sample disc by a hash of the screen pixel, a pattern fixed to the
    // screen; in the headset it slides over the ground with every small head
    // movement and differs between the eyes, which reads as sparkle. In
    // stereo the filter is hard (one bilinear comparison, nothing that
    // depends on the pixel); the flat window keeps the project's soft filter
    // unless --shadow-filter says otherwise.
    apply_shadow_filter();
    if (sea_ != nullptr) {
        sea_->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
    }
    auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
    const godot::Ref<godot::Environment> env = env_node != nullptr ? env_node->get_environment() : godot::Ref<godot::Environment>();
    if (env.is_valid()) {
        env->set_ambient_source(godot::Environment::AMBIENT_SOURCE_SKY);
        env->set_ambient_light_sky_contribution(v4 ? terrain::AMBIENT_SKY_CONTRIBUTION : terrain::V3D03_AMBIENT_SKY_CONTRIBUTION);
        // V3D-14 6.5: the base (5.3's row, or V3D-07's ambient when the time
        // does not move the sun) with the moods' factors and tints.
        const terrain::MoodLook ml = mood_look_now();
        env->set_ambient_light_color(godot::Color(static_cast<float>(ml.ambient_colour[0]), static_cast<float>(ml.ambient_colour[1]),
                                                  static_cast<float>(ml.ambient_colour[2])));
        env->set_ambient_light_energy(static_cast<float>(ml.ambient_energy));
        env->set_ssao_enabled(l7.ao && ssao_q_);
        if (l7.ao && ssao_q_) {
            env->set_ssao_radius(terrain::SSAO_RADIUS);
            env->set_ssao_intensity(terrain::SSAO_INTENSITY);
            env->set_ssao_power(terrain::SSAO_POWER);
            env->set_ssao_detail(terrain::SSAO_DETAIL);
            env->set_ssao_horizon(terrain::SSAO_HORIZON);
            env->set_ssao_sharpness(terrain::SSAO_SHARPNESS);
            env->set_ssao_direct_light_affect(terrain::SSAO_LIGHT_AFFECT);
        }
        env->set_ssil_enabled(false);
    }
    apply_atmosphere();  // V3D-14 5.4: the sky follows the same state
}

float TerrainPreview::shadow_split1_now() {
    // Engineer's aid (V3D-14 r7, item 1): UNMAPPED_SHADOW_FIT="<first split
    // fraction>,<atlas size>" for the shadow crawl measurements.
    if (!shadow_fit_read_) {
        shadow_fit_read_ = true;
        const godot::PackedStringArray f = godot::OS::get_singleton()->get_environment("UNMAPPED_SHADOW_FIT").split(",", false);
        if (f.size() == 2 && f[0].is_valid_float() && f[1].is_valid_int()) {
            shadow_fit_split1_ = static_cast<float>(f[0].to_float());
            godot::RenderingServer::get_singleton()->directional_shadow_atlas_set_size(static_cast<int32_t>(f[1].to_int()), true);
            godot::UtilityFunctions::print("TerrainPreview: [aid: first shadow split ", shadow_fit_split1_, ", directional atlas ", f[1], "]");
        }
    }
    return shadow_fit_split1_ > 0.0f ? shadow_fit_split1_ : static_cast<float>(shadow_split1_pm_) / 1000.0f;  // V3D-14 6.13: the quality's
}

void TerrainPreview::apply_shadow_filter() {
    // V3D-14 r7 (item 5): only when the quality changes. Godot's setter
    // resets the scene shaders' specialization and so re-creates every
    // pipeline (about 30 ms of render-thread time in the headset), and
    // apply_light runs on every time step.
    if (const std::optional<bool> hard = terrain::shadow_filter_hard(shadow_filter_opt_, vr_active_ || stereo_.is_valid())) {
        const int want = *hard ? 1 : 0;
        if (want != shadow_filter_set_) {
            shadow_filter_set_ = want;
            ++shadow_filter_sets_;
            godot::RenderingServer::get_singleton()->directional_soft_shadow_filter_set_quality(
                *hard ? godot::RenderingServer::SHADOW_QUALITY_HARD : godot::RenderingServer::SHADOW_QUALITY_SOFT_LOW);
        }
    }
}

terrain::Look7 TerrainPreview::look7() const noexcept {
    terrain::Look7 l = look7_;
    if (!look_.light) {
        l.light = l.shadows = l.ao = false;  // 9.2: V3D-03 had none of them
    }
    if (!scene_.real_textures) {
        l.macro = l.projection = false;
    }
    return l;
}

bool TerrainPreview::toggle_light() {
    // 9.2: the three items together, no reopen.
    const bool on = look7_.light || look7_.shadows || look7_.ao;
    look7_.light = look7_.shadows = look7_.ao = !on;
    apply_light();
    apply_fog();                // V3D-14 9: at V3D-06's light the time does not move the sun
    print_atmosphere_status();
    return true;
}

bool TerrainPreview::toggle_textures() {
    if (!scene_.layout || scene_.biome.empty() || current_path_.is_empty() || flat_colours_) {
        return false;
    }
    const terrain::FlyState keep = fly_;
    const terrain::FlyState keep_start = start_;
    textures_real_ = !textures_real_;
    const godot::String path = current_path_;
    if (!open_world(path)) {
        return false;
    }
    fly_ = keep;
    start_ = keep_start;
    apply_camera();
    return true;
}

godot::Ref<godot::ArrayMesh> TerrainPreview::vegetation_mesh(int kind, int lod) const {
    if (kind < 0 || kind >= terrain::VEGETATION_KINDS || lod < 0 || lod > 1) {
        return {};
    }
    return veg_meshes_[static_cast<std::size_t>(kind)][static_cast<std::size_t>(lod)];
}

std::string TerrainPreview::look_bench_line() const {
    if (!scene_.layout || scene_.ground.type.empty()) {
        return {};
    }
    const terrain::Layout& layout = *scene_.layout;
    terrain::Look old = look_;
    old.rock = false;
    old.snow = false;
    const terrain::LookCounts now = terrain::look_counts(layout, scene_.ground, scene_.control);
    const std::vector<std::uint32_t> v3d03 = terrain::build_control(layout, scene_.ground, old);
    const terrain::LookCounts was = terrain::look_counts(layout, scene_.ground, v3d03);
    auto pct = [a = now.alpine](std::uint64_t v) {
        const std::uint64_t t = terrain::tenths_of(v, a);
        return std::to_string(t / 10) + "." + std::to_string(t % 10) + "%";
    };
    return "look: alpine cells " + std::to_string(now.alpine) + ", snow " + std::to_string(now.snow) + " (" + pct(now.snow) +
           "), rock " + std::to_string(now.rock) + " (" + pct(now.rock) + "); with V3D-03's control snow " +
           std::to_string(was.snow) + " (" + pct(was.snow) + "), rock " + std::to_string(was.rock) + " (" + pct(was.rock) + ")";
}

void TerrainPreview::place_start() {
    const terrain::Layout& layout = *scene_.layout;
    const int n = layout.n;
    if (at_marker_index_) {
        // V3D-05 8.1: the jump view of the marker; --alt, --above, --heading
        // and --pitch override it as with --at-peak.
        start_ = terrain::jump_view(markers_[*at_marker_index_], scene_.field.layout, scene_.field.heights);
        if (opt_alt_) {
            start_.y = *opt_alt_;
        }
        if (opt_above_) {
            start_.y = terrain::ground_top(scene_.field, start_.x, start_.z) + *opt_above_;
        }
        start_.heading_deg = opt_heading_.value_or(start_.heading_deg);
        start_.pitch_deg = opt_pitch_.value_or(start_.pitch_deg);
        start_.speed_index = opt_speed_index_.value_or(terrain::DEFAULT_SPEED_INDEX);
        if (vr_.vr) {
            vr_place_start();  // V3D-11 5.3 step 7
        }
        terrain::step(start_, terrain::FlyInput{}, 0.0f,
                      [this](float X, float Z) { return floor_ground(X, Z); },
                      16.0f * static_cast<float>(n));
        fly_ = start_;
        apply_camera();
        walk_start();  // V3D-15 5
        return;
    }
    int cx = n / 2;
    int cy = 7 * n / 8;
    if (opt_at_ && opt_at_->first >= 0 && opt_at_->second >= 0 && opt_at_->first < n && opt_at_->second < n) {
        cx = opt_at_->first;
        cy = opt_at_->second;
    } else if (at_forest_) {
        cx = scene_.forest.x;  // V3D-03 9.1: the forest path's start (12.1, lead's ruling)
        cy = scene_.forest.y;
    } else if (at_peak_) {
        cx = scene_.peak.cam_x;  // V3D-04 9.1
        cy = scene_.peak.cam_y;
    }
    // V3D-09 9: --at-wood 2 m and --at-corruption 40 m above their cell.
    std::optional<float> v9_above;
    if (at_wood_ && scene_.vegetation) {
        const std::optional<std::array<int, 2>> site = terrain::at_wood_site(veg_inputs_, scene_.coast.empty() ? std::span<const std::uint16_t>() : std::span<const std::uint16_t>(scene_.coast), *at_wood_);
        if (site) {
            cx = (*site)[0];
            cy = (*site)[1];
            v9_above = 2.0f;
        }
        godot::UtilityFunctions::print("TerrainPreview: --at-wood ", godot::String::chr(terrain::place_class_letter(*at_wood_)), ": ",
                                       site ? godot::String("cell ") + godot::String::num_int64((*site)[0]) + " " + godot::String::num_int64((*site)[1])
                                            : godot::String("no such wood, the default start"));
    } else if (at_corruption_) {
        // V3D-09 tuning round: the most wooded point source of some strength
        // (corruption_wooded_source), else the cell of largest c.
        std::optional<std::array<int, 2>> peak;
        godot::String how;
        const std::optional<terrain::WoodedSource> wooded =
            scene_.corruption && scene_.vegetation ? terrain::corruption_wooded_source(veg_inputs_, scene_.corruption_load.sources) : std::nullopt;
        if (wooded) {
            const terrain::CorruptionSource& s = scene_.corruption_load.sources[wooded->index];
            peak = std::array<int, 2>{s.x, s.y};
            // The dead share within r0 as drawn (A8).
            const terrain::Vec2 at = terrain::cell_to_world(layout, s.x, s.y);
            const int reach = s.r0 / 16 + 2;
            const double r2 = static_cast<double>(s.r0) * static_cast<double>(s.r0);
            std::uint64_t trees = 0;
            std::uint64_t dead = 0;
            for (const terrain::Candidate& cand : terrain::place_candidates(veg_inputs_, s.x - reach, s.y - reach, s.x + reach + 1, s.y + reach + 1)) {
                const double dx = static_cast<double>(cand.instance.x) - static_cast<double>(at.x);
                const double dz = static_cast<double>(cand.instance.z) - static_cast<double>(at.z);
                if (cand.kind > 1 || dx * dx + dz * dz > r2) {
                    continue;
                }
                const terrain::SpeciesPick pk = v9_pick(cand);
                ++trees;
                dead += pk.slot >= 0 && terrain::SPECIES[static_cast<std::size_t>(pk.slot)].kind == terrain::DEAD_KIND ? 1u : 0u;
            }
            how = godot::String(", most wooded source: ") + godot::String::utf8(s.text.c_str()) + " (s " + godot::String::num_int64(s.s) +
                  "), " + godot::String::num_int64(static_cast<std::int64_t>(trees)) + " trees within r0 " + godot::String::num_int64(s.r0) +
                  " m, dead " + godot::String::num_int64(static_cast<std::int64_t>(trees > 0 ? dead * 1000u / trees : 0u)) + " per mille";
        } else if (scene_.corruption) {
            peak = terrain::corruption_peak(scene_.corruption_grid);
            how = ", the cell of largest c";
        }
        if (peak) {
            cx = (*peak)[0];
            cy = (*peak)[1];
            v9_above = 40.0f;
        }
        godot::UtilityFunctions::print("TerrainPreview: --at-corruption: ",
                                       peak ? godot::String("cell ") + godot::String::num_int64((*peak)[0]) + " " + godot::String::num_int64((*peak)[1]) + how
                                            : godot::String("no corruption, the default start"));
    }
    // V3D-12 8.2: --at-water's place (camera point and heading), eye height.
    std::optional<std::array<float, 3>> water_cam;
    if (at_water_) {
        float wx = 0.0f, wz = 0.0f, wh = 0.0f;
        bool found = false;
        water_place_start(wx, wz, wh, found);
        if (found) {
            water_cam = std::array<float, 3>{wx, wz, wh};
        }
    }
    const terrain::Vec2 w0 = terrain::cell_to_world(layout, cx, cy);
    const terrain::Vec2 w = opt_at_m_ ? terrain::Vec2{(*opt_at_m_)[0], (*opt_at_m_)[1]}
                            : water_cam ? terrain::Vec2{(*water_cam)[0], (*water_cam)[1]} : w0;
    start_ = terrain::FlyState{};
    start_.x = w.x;
    start_.z = w.z;
    start_.y = opt_alt_.value_or(scene_.h_max + 300.0f);
    if (water_cam && !opt_alt_) {
        start_.y = floor_ground(w.x, w.z);  // the floor's margin lifts it to eye height
    }
    if (opt_above_) {
        start_.y = terrain::ground_top(scene_.field, w.x, w.z) + *opt_above_;
    } else if (v9_above && !opt_alt_) {
        start_.y = terrain::ground_top(scene_.field, w.x, w.z) + *v9_above;
    } else if (at_forest_ && !opt_alt_) {
        start_.y = terrain::forest_start_altitude(terrain::ground_top(scene_.field, w.x, w.z));
    } else if (at_peak_ && !opt_alt_) {
        // V3D-04 9.1: 200 m above the peak vertex (V3D-06 10: of the field).
        start_.y = terrain::field_at_cell(scene_.field, scene_.peak.x, scene_.peak.y) + 200.0f;
    }
    const float default_heading = water_cam ? (*water_cam)[2] : at_forest_ && !scene_.forest.north ? 180.0f : 0.0f;
    start_.heading_deg = opt_heading_.value_or(default_heading);
    start_.pitch_deg = opt_pitch_.value_or(at_peak_ ? -8.0f : -25.0f);
    start_.speed_index = opt_speed_index_.value_or(terrain::DEFAULT_SPEED_INDEX);
    if (vr_.vr) {
        vr_place_start();  // V3D-11 5.3 step 7
    }
    // The heading wrap and the floor of 8.2, without moving.
    terrain::step(start_, terrain::FlyInput{}, 0.0f,
                  [this](float X, float Z) { return floor_ground(X, Z); },
                  16.0f * static_cast<float>(n));
    fly_ = start_;
    apply_camera();
    walk_start();  // V3D-15 5
    // V3D-13 r21: the start in metres, so a picture can be repeated from a nudged camera (--at-m, --alt).
    godot::UtilityFunctions::print("TerrainPreview: start X ", fly_.x, " Y ", fly_.y, " Z ", fly_.z, " heading ", fly_.heading_deg, " pitch ", fly_.pitch_deg);
}

void TerrainPreview::apply_camera() {
    const terrain::Rotation r = terrain::camera_rotation(fly_);
    camera_->set_position(godot::Vector3(fly_.x, fly_.y, fly_.z));
    camera_->set_rotation(godot::Vector3(r.x, r.y, r.z));
    publish_camera();
}

void TerrainPreview::publish_camera() {
    // Second tuning round: the models' LOD dither measures from the main
    // camera in every pass, shadows included.
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        // V3D-11 4: the XR head when OpenXR runs.
        godot::RenderingServer::get_singleton()->global_shader_parameter_set(CAMERA_GLOBAL, view->get_global_position());
        if (stereo_.is_valid()) {
            stereo_->set_head(camera_->get_global_transform());  // V3D-10 7.2: the eyes about the head centre
        }
    }
}

void TerrainPreview::show_status() {
    if (status_ != nullptr) {
        // V3D-15 r3 (item 6): walking or flying, the load and status lines only with F3.
        godot::String text = walk_active_ && !hud_details_ ? godot::String() : status_text();
        if (!flash_text_.is_empty()) {
            text += (text.is_empty() ? godot::String() : godot::String("\n")) + flash_text_;  // V3D-15: a timed line
        }
        status_->set_text(text);
    }
}

std::string TerrainPreview::hud_at(float X, float Y, float Z, int fps) const {
    if (!scene_.layout) {
        return {};
    }
    terrain::HudWorld hud;
    hud.layout = &*scene_.layout;
    hud.heights = scene_.heights;
    hud.field = &scene_.field;
    hud.elevation = scene_.elevation;
    hud.water_depth = scene_.water_depth;
    hud.biome = scene_.biome;
    hud.region = scene_.region;
    const WorldFile* world = world_.ptr();
    hud.biome_name = [world](std::int64_t code) {
        const worldgen::inspect::BiomeRecord* record = world->find_biome(code);
        return record != nullptr ? record->name : std::string();
    };
    hud.region_name = [world](std::int64_t id) { return to_utf8(world->get_region_name(id)); };
    const float speed = walk_active_ ? static_cast<float>(walk_.mode == terrain::WalkMode::fly ? terrain::fly_speed(walk_, boost_)
                                                                                            : std::hypot(walk_.vx, walk_.vz))
                                     : terrain::speed_of(fly_, boost_);
    std::string line = terrain::hud_line(hud, X, Y, Z, speed, fps);
    if (water_new_ && water_.grid.v != 0) {
        // V3D-12 8.3: the above-ground item gains the water under the camera.
        const terrain::WaterHere h = terrain::water_here(water_, scene_.field, X, Z);
        const std::string add = terrain::water_hud_text(h.depth, h.what, h.ribbon_width);
        if (const std::size_t at = line.find(" above ground"); !add.empty() && at != std::string::npos) {
            line.insert(at + 13, add);
        }
    }
    return line;
}

godot::String TerrainPreview::relief_hud() const {
    return terrain::relief_option(relief_) == 1.0f ? godot::String() : to_godot(", relief " + terrain::relief_option_label(relief_));
}

void TerrainPreview::update_hud() {
    if (hud_ == nullptr || !hud_->is_visible() || !scene_.layout) {
        return;
    }
    const int fps = static_cast<int>(std::lround(godot::Engine::get_singleton()->get_frames_per_second()));
    godot::String text;
    if (walk_active_ && !hud_details_) {
        // V3D-15 8.2: one line, then the two key lines.
        const std::array<int, 2> cell = walk_cell_of(walk_.x, walk_.z);
        const double speed = walk_.mode == terrain::WalkMode::fly ? terrain::fly_speed(walk_, boost_) : std::hypot(walk_.vx, walk_.vz);
        text = to_godot(terrain::walk_hud_line(walk_.mode, speed, cell[0], cell[1], terrain::time_text(time_minutes_))) + "\n" +
               terrain::HUD_KEYS + "\n" + terrain::HUD_ALT_KEYS;
    } else if (walk_active_) {
        text = to_godot(hud_at(fly_.x, fly_.y, fly_.z, fps)) + relief_hud() + "\n" + to_godot(vegetation_hud_line()) + "\n" +
               to_godot(markers_hud_text()) + "\n" + terrain::HUD_KEYS + "\n" + terrain::HUD_ALT_KEYS;
    } else {
        text = to_godot(hud_at(fly_.x, fly_.y, fly_.z, fps)) + relief_hud() + "\n" + to_godot(vegetation_hud_line()) + "\n" +
               to_godot(markers_hud_text()) + "\n" + terrain::HUD_KEYS_V3D14 + terrain::MARKER_KEYS + "\n" + terrain::HUD_MOUSE;
    }
    if (!pick_line_.empty()) {
        text += "\n" + to_godot(pick_line_);
    }
    if (readout_on_ && camera_ != nullptr) {
        // V3D-15 r10 (16.10): the readout's line (the F3 details show the cell too).
        const godot::Vector3 c = camera_->get_global_position();
        const godot::Vector3 f = -camera_->get_global_transform().basis.get_column(2);
        const double heading = std::atan2(static_cast<double>(f.x), -static_cast<double>(f.z)) * 180.0 / 3.14159265358979323846;
        text += "\n" + to_godot(readout_line(static_cast<double>(c.x), static_cast<double>(c.y), static_cast<double>(c.z), heading));
    }
    hud_->set_text(text);
}

void TerrainPreview::after_load() {
    update_hud();
    if (foot_report_ && !refused_) {
        print_foot_report();
        get_tree()->quit(0);
        return;
    }
    if (perf_ && !refused_ && perf_index_ < 0) {
        perf_start();  // V3D-10 6
    }
    if (!refused_) {
        if (hide_opt_ != 0) {
            cost_set_hidden(hide_opt_);  // V3D-16 5.3
        }
        if (tour_run_ && trace_path_.empty()) {
            // V3D-16 5.5: the tour run always writes its trace.
            trace_path_ = to_utf8(godot::ProjectSettings::get_singleton()->globalize_path("user://tour-run.trace"));
        }
        trace_open();    // --trace
        replay_start();  // --replay
        tour_run_start();  // --tour-run
        attrib_start();    // --attribute
    }
    if (debug_overdraw_ && !refused_) {
        get_viewport()->set_debug_draw(godot::Viewport::DEBUG_DRAW_OVERDRAW);  // V3D-16 5.3
    }
    if (hud_off_) {
        hud_->set_visible(false);
        status_->set_visible(false);
        open_button_->set_visible(false);
    }
    if (!screenshot_path_.is_empty() && !refused_) {
        // V3D-03 9.1: after the first drawn frame after the terrain is added
        // (the instancer builds its multimeshes in that frame), then once
        // the near tier has settled (at most 30 s), 2.0 s.
        godot::RenderingServer::get_singleton()->connect(
            "frame_post_draw", callable_mp(this, &TerrainPreview::on_first_drawn_frame), godot::Object::CONNECT_ONE_SHOT);
    }
    if (bench_ && !refused_) {
        // 10: the first frame runs from the end of the import to the next
        // frame_post_draw. Headless, no frame is drawn, so the next
        // process frame stands in for it.
        if (import_end_usec_ == 0) {
            import_end_usec_ = now_usec();
        }
        if (is_headless()) {
            get_tree()->connect("process_frame", callable_mp(this, &TerrainPreview::bench_first_frame),
                                godot::Object::CONNECT_ONE_SHOT);
        } else {
            godot::RenderingServer::get_singleton()->connect(
                "frame_post_draw", callable_mp(this, &TerrainPreview::bench_first_frame),
                godot::Object::CONNECT_ONE_SHOT);
        }
    }
}

namespace {

// Video memory in use: the rendering server's total, or where the driver
// reports none (seen with the NVIDIA Vulkan driver), its texture and buffer
// counts.
std::uint64_t video_memory_bytes() {
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    const std::uint64_t total = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_VIDEO_MEM_USED);
    const std::uint64_t parts = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TEXTURE_MEM_USED) +
                                rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_BUFFER_MEM_USED);
    return std::max(total, parts);
}

}  // namespace

void TerrainPreview::on_first_drawn_frame() {
    phase_ = Phase::screenshot_settle;
    phase_frames_ = 0;
    phase_start_usec_ = now_usec();
}

void TerrainPreview::bench_first_frame() {
    first_frame_usec_ = now_usec() - import_end_usec_;
    const int n = scene_.layout->n;
    int64_t regions = 0;
    if (terrain_ != nullptr) {
        godot::Object* data = terrain_->call("get_data");
        if (data != nullptr) {
            regions = data->call("get_region_count");
        }
    }
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: map ", n, ", open ", ms(timings_.open), " ms, layers ",
                                   ms(timings_.layers), " ms, buffers ", ms(timings_.buffers), " ms, images ",
                                   ms(timings_.images), " ms, import ", ms(timings_.import), " ms, first frame ",
                                   ms(first_frame_usec_), " ms");
    godot::Performance* perf = godot::Performance::get_singleton();
    const double mb = 1024.0 * 1024.0;
    godot::UtilityFunctions::print(
        "UNMAPPED-TERRAIN-BENCH: memory static ",
        to_godot(terrain::one_decimal(perf->get_monitor(godot::Performance::MEMORY_STATIC) / mb)), " MB, video ",
        to_godot(terrain::one_decimal(static_cast<double>(video_memory_bytes()) / mb)),
        " MB, regions ", regions);
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ground textures ", ms(timings_.ground_textures), " ms, cells ",
                                   ms(timings_.cells), " ms, control ", ms(timings_.control),
                                   " ms; vegetation placement ", ms(timings_.placement), " ms, transfer ",
                                   ms(timings_.transfer), " ms, instances ",
                                   static_cast<int64_t>(scene_.placement.kept()), " of ",
                                   static_cast<int64_t>(scene_.placement.candidates), " (cap ",
                                   static_cast<int64_t>(instance_cap_), ")");
    if (const std::string line = look_bench_line(); !line.empty()) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(line));  // V3D-04 9.2
    }
    print_markers_bench_line();  // V3D-05 13
    if (const std::string line = detail_bench_line(); !line.empty()) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(line));  // V3D-06 13.3
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(detail_stats_line()));
    }
    if (const std::string line = textures_bench_line(); !line.empty()) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(line));  // V3D-07 10.3
    }
    if (const std::string line = rock_bench_line(); !line.empty() && scene_.real_textures) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(line));
    }
    if (const std::string line = models_bench_line(); !line.empty()) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(line));  // V3D-08 9.3
    }
    if (const std::string line = water_bench_line(); !line.empty()) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(line));  // V3D-12 8.3
    }
    if (scene_.rock) {
        // V3D-13 6 (13a: the relief layer's figures; placed rock comes with 13b).
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: rock: relief +", to_godot(terrain::one_decimal(scene_.rock_stats.build_ms)),
                                       " ms, tiles ", to_godot(terrain::one_decimal(static_cast<double>(scene_.field.rock.bytes()) / (1024.0 * 1024.0))),
                                       " MB; ", to_godot(terrain::rock_relief_status_text(scene_.rock_stats)));
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(terrain::rock_cover_text(scene_.rock_cover)));
    }
    crags_bench();  // V3D-13 part 13b
    // V3D-02 12: the view at the centre cell, 150 m above the ground,
    // heading 0, pitch -10, vsync off: 60 warm-up frames, then 300. V3D-03
    // 12.2: the near tier's settling is timed from here.
    const terrain::Vec2 c = terrain::cell_to_world(*scene_.layout, n / 2, n / 2);
    fly_ = start_;
    fly_.x = c.x;
    fly_.z = c.z;
    fly_.y = terrain::ground_top(scene_.field, c.x, c.z) + 150.0f;
    fly_.heading_deg = 0.0f;
    fly_.pitch_deg = -10.0f;
    apply_camera();
    view_start_usec_ = now_usec();
    settled_usec_ = 0;
    settled_seen_ = false;
    if (is_headless()) {
        // Headless: the V3D-02 lines and the tiers line only.
        if (scene_.tiers) {
            phase_ = Phase::headless_settle;
            phase_frames_ = 0;
            phase_start_usec_ = now_usec();
        } else {
            get_tree()->quit(0);
        }
        return;
    }
    godot::DisplayServer::get_singleton()->window_set_vsync_mode(godot::DisplayServer::VSYNC_DISABLED);
    godot::OS::get_singleton()->set_low_processor_usage_mode(false);
    marker_bench_view_ = true;  // V3D-05 13: the markers' per-frame work over the view
    marker_frame_usec_.clear();
    view_frames_ = 0;
    frame_usec_.clear();
    last_frame_usec_ = now_usec();
    godot::RenderingServer::get_singleton()->connect("frame_post_draw",
                                                     callable_mp(this, &TerrainPreview::bench_view_frame));
}

void TerrainPreview::bench_view_frame() {
    const std::uint64_t t = now_usec();
    ++view_frames_;
    if (view_frames_ > 60) {
        frame_usec_.push_back(t - last_frame_usec_);
    }
    last_frame_usec_ = t;
    if (frame_usec_.size() < 300) {
        return;
    }
    godot::RenderingServer::get_singleton()->disconnect("frame_post_draw",
                                                        callable_mp(this, &TerrainPreview::bench_view_frame));
    std::uint64_t sum = 0;
    std::uint64_t max = 0;
    int over16 = 0;
    for (const std::uint64_t f : frame_usec_) {
        sum += f;
        max = std::max(max, f);
        over16 += f > 16700 ? 1 : 0;
    }
    const int n = scene_.layout->n;
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: view at cell (", n / 2, ", ", n / 2,
                                   "), 150 m above ground: frames 300, mean ", ms(sum / frame_usec_.size()), ", max ",
                                   ms(max), ", over 16.7 ms ", over16);
    {
        // V3D-06 18 W32: what the frame drew at the view.
        godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
        godot::UtilityFunctions::print(
            "UNMAPPED-TERRAIN-BENCH: view draw: objects ",
            static_cast<int64_t>(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME)),
            ", draw calls ",
            static_cast<int64_t>(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME)),
            ", primitives ",
            static_cast<int64_t>(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME)),
            "; far-tier instancer cells ", static_cast<int64_t>(scene_.far_instancer_cells));
    }
    marker_bench_view_ = false;
    print_markers_frame_line();  // V3D-05 13
    // V3D-07 10.3: the view's frame time with each lighting effect.
    effects_saved_ = look7_;
    effect_index_ = 0;
    effect_frames_ = 0;
    effect_means_.clear();
    effect_maxes_.clear();
    start_effect();
    godot::RenderingServer::get_singleton()->connect("frame_post_draw",
                                                     callable_mp(this, &TerrainPreview::bench_effect_frame));
}

void TerrainPreview::start_effect() {
    // base (V3D-06's light), +light, +shadows, +ao, all.
    static constexpr std::array<std::array<bool, 3>, 5> CONFIGS = {{
        {false, false, false}, {true, false, false}, {false, true, false}, {false, false, true}, {true, true, true}}};
    const auto& c = CONFIGS[static_cast<std::size_t>(effect_index_)];
    look7_.light = c[0];
    look7_.shadows = c[1];
    look7_.ao = c[2];
    apply_light();
    effect_frames_ = 0;
    frame_usec_.clear();
    last_frame_usec_ = now_usec();
}

void TerrainPreview::bench_effect_frame() {
    const std::uint64_t t = now_usec();
    ++effect_frames_;
    if (effect_frames_ > 60) {
        frame_usec_.push_back(t - last_frame_usec_);
    }
    last_frame_usec_ = t;
    if (frame_usec_.size() < 300) {
        return;
    }
    std::uint64_t sum = 0;
    std::uint64_t max = 0;
    for (const std::uint64_t f : frame_usec_) {
        sum += f;
        max = std::max(max, f);
    }
    effect_means_.push_back(sum / frame_usec_.size());
    effect_maxes_.push_back(max);
    ++effect_index_;
    if (effect_index_ < 5) {
        start_effect();
        return;
    }
    if (effect_index_ == 5) {
        const std::uint64_t worst = *std::max_element(effect_maxes_.begin(), effect_maxes_.end());
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: view effects: base ", ms(effect_means_[0]), ", +light ",
                                       ms(effect_means_[1]), ", +shadows ", ms(effect_means_[2]), ", +ao ", ms(effect_means_[3]),
                                       ", all ", ms(effect_means_[4]), " (300 frames each, mean; max ", ms(worst), ")");
        look7_ = effects_saved_;
        // V3D-14 10.5: the atmosphere's line, base (V3D-13's sky and light,
        // no moods, wind or mist), then +sky (the run's time and sky),
        // +moods, +wind (r11: at --wind-strength 1000), +mist.
        atmo_bench_saved_ = look13_;
        atmo_bench_keys_ = {moods_key_on_, wind_key_on_, mist_key_on_};
        atmo_bench_strength_ = wind_strength_opt_;
        look13_.sky = look13_.time = true;
        look13_.weather = true;  // r17: +weather is its own figure (a storm)
        moods_key_on_ = wind_key_on_ = mist_key_on_ = false;
    }
    if (effect_index_ >= 5 && effect_index_ <= 10) {
        if (effect_index_ == 6) {
            look13_ = atmo_bench_saved_;
            look13_.weather = true;
        } else if (effect_index_ == 10) {
            look13_.weather = atmo_bench_saved_.weather;
            atmo_bench_weather_ = weather_;
            weather_ = terrain::Weather::storm;
        } else if (effect_index_ == 7) {
            moods_key_on_ = atmo_bench_keys_[0];
        } else if (effect_index_ == 8) {
            wind_key_on_ = atmo_bench_keys_[1];
            wind_strength_opt_ = 1000;
        } else if (effect_index_ == 9) {
            mist_key_on_ = atmo_bench_keys_[2];
        }
        weather_apply_values();
        apply_light();
        apply_fog();
        if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
            mood_update(view->get_global_position(), true);
            wind_update(view->get_global_position(), true);
            low_fog_update(view->get_global_position());
            precip_update(view->get_global_position(), true);
        }
        effect_frames_ = 0;
        frame_usec_.clear();
        last_frame_usec_ = now_usec();
        return;
    }
    wind_strength_opt_ = atmo_bench_strength_;
    weather_ = atmo_bench_weather_;
    weather_apply_values();
    apply_light();
    apply_fog();
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        mood_update(view->get_global_position(), true);
        precip_update(view->get_global_position(), true);
    }
    godot::RenderingServer::get_singleton()->disconnect("frame_post_draw",
                                                        callable_mp(this, &TerrainPreview::bench_effect_frame));
    const auto part = [this](std::size_t i) { return look13_.all() ? godot::String("-") : ms(effect_means_[i]); };
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: atmosphere: base ", ms(effect_means_[5]), ", +sky ", ms(effect_means_[6]),
                                   ", +moods ", part(7), ", +wind ", wind_built() ? ms(effect_means_[8]) : godot::String("-"), ", +mist ",
                                   mist_built() ? ms(effect_means_[9]) : godot::String("-"), ", +weather ",
                                   look13_.weather ? godot::String("-") : ms(effect_means_[10]), " (300 frames each, mean; max ",
                                   ms(*std::max_element(effect_maxes_.begin() + 5, effect_maxes_.end())), ")");
    // V3D-03 12.2: the tiers line once the near tier has settled, then the
    // forest flights, then V3D-01's flight.
    frame_usec_.clear();
    phase_ = Phase::view_settle;
    phase_frames_ = 0;
    phase_start_usec_ = now_usec();
}

void TerrainPreview::start_flight() {
    // The flight: from the start, heading north at pitch -10 and 1000 m/s,
    // for 16 N / 1000 s, vsync off.
    const int n = scene_.layout->n;
    fly_ = start_;
    fly_.heading_deg = 0.0f;
    fly_.pitch_deg = -10.0f;
    fly_.speed_index = 6;
    flight_length_ = 16.0f * static_cast<float>(n) / 1000.0f;
    flight_time_ = 0.0f;
    flying_ = true;
    frame_usec_.clear();
    last_frame_usec_ = now_usec();
    godot::RenderingServer::get_singleton()->connect("frame_post_draw",
                                                     callable_mp(this, &TerrainPreview::bench_flight_frame));
}

void TerrainPreview::bench_flight_frame() {
    const std::uint64_t t = now_usec();
    frame_usec_.push_back(t - last_frame_usec_);
    last_frame_usec_ = t;
}

void TerrainPreview::finish_bench() {
    flying_ = false;
    godot::RenderingServer::get_singleton()->disconnect("frame_post_draw",
                                                        callable_mp(this, &TerrainPreview::bench_flight_frame));
    std::uint64_t sum = 0;
    std::uint64_t max = 0;
    int over11 = 0;
    int over16 = 0;
    int over33 = 0;
    for (const std::uint64_t f : frame_usec_) {
        sum += f;
        max = std::max(max, f);
        over11 += f > 11100 ? 1 : 0;
        over16 += f > 16700 ? 1 : 0;
        over33 += f > 33300 ? 1 : 0;
    }
    const std::uint64_t mean = frame_usec_.empty() ? 0 : sum / frame_usec_.size();
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: flight ",
                                   to_godot(terrain::one_decimal(static_cast<double>(flight_length_))),
                                   " s at 1000 m/s: frames ", static_cast<int64_t>(frame_usec_.size()), ", mean ",
                                   ms(mean), ", max ", ms(max), ", over 11.1 ms ", over11, ", over 16.7 ms ", over16,
                                   ", over 33.3 ms ", over33);
    get_tree()->quit(0);
}

void TerrainPreview::_process(double delta) {
    stage_clock_frame(delta);  // V3D-14 R4
    if (!scene_.layout) {
        return;
    }
    publish_camera();
    {
        const SectionTime st("shadow_roll_frame");
        shadow_roll_frame();  // V3D-14 6.13
    }
    {
        const SectionTime st("mood_frame");
        mood_frame();  // V3D-14 6.3: the moods at the head centre (R5)
    }
    {
        const SectionTime st("motes_frame");
        motes_frame();  // V3D-14 6.14: fairy motes round the head centre
    }
    {
        const SectionTime st("weather_frame");
        const CostSpan cs(this, terrain::Span::precip);  // V3D-16 5.4
        weather_frame();  // V3D-14 8.4, 8.5: rain and snow round the head centre, the storm's flash
    }
    {
        const SectionTime st("cloud_drift_frame");
        cloud_drift_frame();  // V3D-14 5.11 (r19): the clouds move with the wind
    }
    const auto dt = static_cast<float>(delta);
    const float bound = 16.0f * static_cast<float>(scene_.layout->n);
    const auto ground = [this](float X, float Z) {
        return floor_ground(X, Z);  // V3D-12 7: above the water too
    };
    if (check_run_) {
        // The check's path: the check places the camera, the near tier
        // runs its frame, the check looks at the result.
        check_run_->before_frame(*this);
        near_frame();
        if (!check_run_->after_frame(*this)) {
            const int code = check_run_->exit_code();
            check_run_.reset();
            get_tree()->quit(code);
        }
        return;
    }
    if (vr_.test_frames > 0) {
        vr_test_frame();  // V3D-11 T106, T107: the check's quit
    }
    if (vr_active_) {
        vr_process(dt);  // V3D-11 5: the rig moves; the flat keys move nothing
        return;
    }
    if (replay_phase_ != ReplayPhase::off) {
        replay_process();  // --replay: the recorded poses; the keys move nothing
        return;
    }
    if (tour_run_ && tour_run_place_ >= 0) {
        tour_run_process();  // V3D-16 5.5: the tour's poses by frame index
        return;
    }
    if (attrib_phase_ != 0) {
        attrib_process();  // V3D-16 5.3
        return;
    }
    if (flying_) {
        terrain::FlyInput in;
        in.forward = 1;
        terrain::step(fly_, in, dt, ground, bound);
        apply_camera();
        near_frame();
        markers_frame(fly_.x, fly_.y, fly_.z);
        flight_time_ += dt;
        if (flight_time_ >= flight_length_) {
            finish_bench();
        }
        return;
    }
    if (perf_) {
        perf_process();
        return;
    }
    if (scripted_) {
        const Phase before = phase_;
        bench_phases(dt);
        if (phase_ != before) {
            phase_frames_ = 0;
        }
        near_frame();
        markers_frame(fly_.x, fly_.y, fly_.z);
        ++phase_frames_;
        update_hud();
        return;
    }
    if (walk_active_) {
        walk_process(delta);  // V3D-15: the flat walk and fly
        return;
    }
    terrain::FlyInput in;
    const bool dialog_open = open_dialog_ != nullptr && open_dialog_->is_visible();
    // Mouse look follows the window's focus (Paul, 2026-11-29).
    const bool focused = get_window() != nullptr && get_window()->has_focus() && !dialog_open;
    if (focused != focused_) {
        focused_ = focused;
        set_mouse(terrain::mouse_next(mouse_, focused ? terrain::MouseEvent::focus_in : terrain::MouseEvent::focus_out, interactive()));
    }
    if (!dialog_open) {
        godot::Input* input = godot::Input::get_singleton();
        auto held = [input](godot::Key k) { return input->is_physical_key_pressed(k); };
        terrain::FlyKeys keys;
        keys.w = held(godot::KEY_W);
        keys.a = held(godot::KEY_A);
        keys.s = held(godot::KEY_S);
        keys.d = held(godot::KEY_D);
        keys.e = held(godot::KEY_E);
        keys.q = held(godot::KEY_Q);
        keys.ctrl = input->is_key_pressed(godot::KEY_CTRL);
        keys.shift = input->is_key_pressed(godot::KEY_SHIFT);
        in = terrain::fly_input(keys);
        auto key = [input](godot::Key k) { return input->is_physical_key_pressed(k) ? 1 : 0; };
        in.yaw_deg = static_cast<float>(key(godot::KEY_RIGHT) - key(godot::KEY_LEFT)) * ARROW_YAW_DEG_PER_S * dt;
        in.pitch_deg = static_cast<float>(key(godot::KEY_UP) - key(godot::KEY_DOWN)) * ARROW_PITCH_DEG_PER_S * dt;
    }
    in.yaw_deg += pending_yaw_;
    in.pitch_deg += pending_pitch_;
    pending_yaw_ = 0.0f;
    pending_pitch_ = 0.0f;
    boost_ = in.boost;
    terrain::step(fly_, in, dt, ground, bound);
    apply_camera();
    near_frame();
    markers_frame(fly_.x, fly_.y, fly_.z);
    update_hud();
}

void TerrainPreview::_unhandled_input(const godot::Ref<godot::InputEvent>& event) {
    if (event.is_null()) {
        return;
    }
    if (const auto* button = godot::Object::cast_to<godot::InputEventMouseButton>(event.ptr())) {
        if (button->get_button_index() == godot::MOUSE_BUTTON_RIGHT) {
            // Held: the cursor is free for pointing.
            set_mouse(terrain::mouse_next(mouse_, button->is_pressed() ? terrain::MouseEvent::right_down : terrain::MouseEvent::right_up,
                                          interactive()));
            get_viewport()->set_input_as_handled();
        } else if (button->is_pressed() && button->get_button_index() == godot::MOUSE_BUTTON_LEFT) {
            // A click in the view (UI controls take theirs first): a pick
            // while pointing, else it captures the cursor.
            if (terrain::click_picks(mouse_)) {
                pick_at_screen(button->get_position());
            } else {
                set_mouse(terrain::mouse_next(mouse_, terrain::MouseEvent::left_click, interactive()));
            }
            get_viewport()->set_input_as_handled();
        } else if (button->is_pressed() && (button->get_button_index() == godot::MOUSE_BUTTON_WHEEL_UP ||
                                            button->get_button_index() == godot::MOUSE_BUTTON_WHEEL_DOWN)) {
            const int dir = button->get_button_index() == godot::MOUSE_BUTTON_WHEEL_UP ? 1 : -1;
            if (walk_active_) {
                terrain::fly_speed_step(walk_, dir);  // V3D-15 4
                walk_flash("fly speed " + to_godot(terrain::one_decimal(terrain::fly_speed(walk_, false))) + " m/s", 2.0);
            } else {
                terrain::speed_step(fly_, dir);
            }
            get_viewport()->set_input_as_handled();
        }
        return;
    }
    if (const auto* motion = godot::Object::cast_to<godot::InputEventMouseMotion>(event.ptr())) {
        if (mouse_.captured) {
            const godot::Vector2 rel = motion->get_relative();
            pending_yaw_ += rel.x * MOUSE_DEG_PER_PIXEL;
            pending_pitch_ -= rel.y * MOUSE_DEG_PER_PIXEL;
            get_viewport()->set_input_as_handled();
        }
        return;
    }
    if (const auto* key = godot::Object::cast_to<godot::InputEventKey>(event.ptr())) {
        if (walk_active_) {
            walk_key(*key);  // V3D-15 4: Minecraft's keys, the view keys behind Alt
            return;
        }
        if (!key->is_pressed() || key->is_echo()) {
            return;
        }
        switch (key->get_physical_keycode()) {
            case godot::KEY_MINUS:
                terrain::speed_step(fly_, -1);
                break;
            case godot::KEY_EQUAL:
                terrain::speed_step(fly_, 1);
                break;
            case godot::KEY_R:
            case godot::KEY_T:
            case godot::KEY_G:
            case godot::KEY_J:
            case godot::KEY_K:
            case godot::KEY_L:
            case godot::KEY_V:
            case godot::KEY_X:
            case godot::KEY_C:
            case godot::KEY_O:
            case godot::KEY_F:
            case godot::KEY_P:
            case godot::KEY_M:
                view_key(static_cast<char>('A' + (key->get_physical_keycode() - godot::KEY_A)));
                break;
            case godot::KEY_N:
                if (key->is_alt_pressed()) {
                    toggle_mist();  // V3D-14 10.2 (r11): Alt+N mist; bare N the marker jump
                    break;
                }
                jump_marker(key->is_shift_pressed() ? -1 : 1);
                break;
            case godot::KEY_Z:
                toggle_wind();  // V3D-14 10.2 (r11)
                break;
            case godot::KEY_B:
                // The tour (--tour): B the next place, Shift+B the one before.
                if (tour_.empty()) {
                    status_lines_.push_back("key B: no tour (--tour <file>)");
                    show_status();
                } else if (vr_active_) {
                    tour_key_pending_ = key->is_shift_pressed() ? -1 : 1;
                } else {
                    tour_step_flat(key->is_shift_pressed() ? -1 : 1);
                }
                break;
            case godot::KEY_Y:
                step_time(key->is_shift_pressed() ? -1 : 1);  // V3D-14 10.2
                break;
            case godot::KEY_U:
                step_weather(key->is_shift_pressed() ? -1 : 1);  // V3D-14 10.2 (r17): bare in the VR mirror window
                break;
            case godot::KEY_I:
                toggle_moods();  // V3D-14 10.2
                break;
            case godot::KEY_H:
                if (hud_ != nullptr) {
                    hud_->set_visible(!hud_->is_visible());
                }
                break;
            case godot::KEY_ESCAPE:
                if (vr_active_) {
                    vr_quit();  // V3D-11 7
                    break;
                }
                set_mouse(terrain::mouse_next(mouse_, terrain::MouseEvent::escape, interactive()));
                break;
            default:
                return;
        }
        get_viewport()->set_input_as_handled();
    }
}

void TerrainPreview::view_key(char letter) {
    // The view keys' actions (V3D-02 to V3D-14), bare in the VR mirror window
    // and Alt + letter in the flat walk (V3D-15 4).
    switch (letter) {
        case 'R':
            if (scene_.layout) {
                const int speed = fly_.speed_index;
                fly_ = start_;
                fly_.speed_index = speed;
                apply_camera();
            }
            break;
        case 'T':
            toggle_trees();
            break;
        case 'G':
            toggle_ground();
            break;
        case 'J':
            toggle_detail();  // V3D-06 13.2
            break;
        case 'K':
            if (!toggle_textures() && flat_colours_) {
                status_lines_.push_back("key K: no textures with --flat-colours");  // V3D-07 10.1
                show_status();
            }
            break;
        case 'L':
            toggle_light();  // V3D-07 9.2
            break;
        case 'V':
            toggle_models();  // V3D-08 9.1
            break;
        case 'X':
            if (!toggle_corruption()) {
                status_lines_.push_back("key X: corruption does not apply (--look-v3d08 corruption, or no world)");
                show_status();
            }
            break;
        case 'C':
            toggle_cover();
            break;
        case 'O':
            if (!toggle_water()) {
                status_lines_.push_back("key O: no water layer in this world");  // V3D-12 8.3
                show_status();
            }
            break;
        case 'F':
            toggle_fog();  // V3D-08 second tuning round
            break;
        case 'P':
            if (!cycle_quality()) {
                status_lines_.push_back("key P: the quality level is fixed with --look-v3d09 all");  // V3D-10 8.2
                show_status();
            }
            break;
        case 'M':
            toggle_markers();  // V3D-05 8.2
            break;
        case 'I':
            toggle_moods();  // V3D-14 10.2
            break;
        case 'Z':
            toggle_wind();  // V3D-14 10.2 (r11)
            break;
        case 'N':
            toggle_mist();  // V3D-14 10.2 (r11): only through Alt+N (bare N is the marker jump)
            break;
        default:
            break;
    }
}

bool TerrainPreview::toggle_trees() {
    if (no_trees_ || !scene_.vegetation || terrain_ == nullptr) {
        return false;
    }
    trees_visible_ = !trees_visible_;
    if (near_root_ != nullptr) {
        near_root_->set_visible(trees_visible_);  // V3D-03 7.2: the bookkeeping keeps running
    }
    godot::Object* assets = terrain_->call("get_assets");
    if (assets == nullptr) {
        return false;
    }
    const int64_t count = assets->call("get_mesh_count");
    for (int64_t id = 0; id < count; ++id) {
        godot::Object* asset = assets->call("get_mesh_asset", id);
        if (asset != nullptr) {
            asset->set("enabled", trees_visible_);
        }
    }
    return true;
}

bool TerrainPreview::toggle_ground() {
    if (!scene_.layout || scene_.biome.empty() || current_path_.is_empty()) {
        return false;
    }
    const terrain::FlyState keep = fly_;
    const terrain::FlyState keep_start = start_;
    flat_colours_ = !flat_colours_;
    const godot::String path = current_path_;
    if (!open_world(path)) {
        return false;
    }
    fly_ = keep;
    start_ = keep_start;
    apply_camera();
    return true;
}

bool TerrainPreview::toggle_detail() {
    if (!scene_.layout || current_path_.is_empty()) {
        return false;
    }
    const terrain::FlyState keep = fly_;
    const terrain::FlyState keep_start = start_;
    if (ground_detail_ != 0) {
        detail_off_saved_ = ground_detail_;
        ground_detail_ = 0;
    } else {
        ground_detail_ = detail_off_saved_;
    }
    const godot::String path = current_path_;
    if (!open_world(path)) {
        return false;
    }
    fly_ = keep;
    start_ = keep_start;
    apply_camera();
    return true;
}

void TerrainPreview::on_open_pressed() {
    open_dialog_->popup_centered_ratio(0.6f);
}

void TerrainPreview::on_file_selected(const godot::String& path) {
    open_world(path);
}

void TerrainPreview::take_screenshot() {
    if (!gpu_label_.is_empty()) {
        godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
        rs->viewport_set_measure_render_time(get_viewport()->get_viewport_rid(), true);
        gpu_frames_ = 0;
        gpu_ms_.clear();
        gpu_passes_on_ = godot::OS::get_singleton()->get_environment("UNMAPPED_GPU_PASSES") == "1";
        rs->connect("frame_post_draw", callable_mp(this, &TerrainPreview::gpu_view_frame));
        return;
    }
    if (sway_count_ > 0) {
        sway_base_ = fly_;
        sway_index_ = 0;
        // Engineer's aid (V3D-14 6.13): UNMAPPED_SWAY_TRACE="<file.trace>@<t0>"
        // takes the sway's poses from a recorded headset run, one record a
        // frame from t0 on (head position, heading and pitch as recorded);
        // UNMAPPED_SWAY_TRACE_HOLD=1 holds the first record's pose instead.
        const godot::String tr = godot::OS::get_singleton()->get_environment("UNMAPPED_SWAY_TRACE");
        if (!tr.is_empty()) {
            const godot::PackedStringArray parts = tr.split("@", false);
            const terrain::TraceFile file = terrain::read_trace_file(to_utf8(parts[0]));
            const double t0 = parts.size() > 1 ? parts[1].to_float() : 0.0;
            for (const terrain::TraceRecord& r : file.records) {
                if (r.t_s() >= t0 && sway_trace_.size() < static_cast<std::size_t>(sway_count_)) {
                    sway_trace_.push_back(r);
                }
            }
            godot::UtilityFunctions::print("TerrainPreview: [aid: sway from ", tr, ": ", static_cast<int64_t>(sway_trace_.size()), " records",
                                           file.error.empty() ? godot::String() : godot::String(", ") + to_godot(file.error), "]");
            if (!sway_trace_.empty()) {
                sway_trace_pose(0);
            }
        }
        godot::RenderingServer::get_singleton()->connect("frame_post_draw", callable_mp(this, &TerrainPreview::sway_frame));
        return;
    }
    if (lod_study_begin()) {  // V3D-16 part 9: UNMAPPED_LOD_STUDY measures in place of the picture
        return;
    }
    const godot::Ref<godot::Image> image = capture_image();
    finish_screenshot(image);
}

godot::Ref<godot::Image> TerrainPreview::capture_image() {
    // V3D-10 7.1: with the stereo proxy the viewport's texture is a layered
    // (multiview) target; the screenshot is its two eye layers side by side
    // at full size.
    godot::Ref<godot::Image> image;
    if (stereo_.is_valid()) {
        godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
        const godot::RID tex = rs->viewport_get_texture(get_viewport()->get_viewport_rid());
        const godot::Ref<godot::Image> l = rs->texture_2d_layer_get(tex, 0);
        const godot::Ref<godot::Image> r = rs->texture_2d_layer_get(tex, 1);
        if (l.is_valid() && r.is_valid() && l->get_size() == r->get_size()) {
            l->convert(godot::Image::FORMAT_RGBA8);
            r->convert(godot::Image::FORMAT_RGBA8);
            const godot::Vector2i e = l->get_size();
            image = godot::Image::create_empty(2 * e.x, e.y, false, godot::Image::FORMAT_RGBA8);
            image->blit_rect(l, godot::Rect2i(godot::Vector2i(), e), godot::Vector2i());
            image->blit_rect(r, godot::Rect2i(godot::Vector2i(), e), godot::Vector2i(e.x, 0));
        }
    } else {
        image = get_viewport()->get_texture()->get_image();
    }
    return image;
}

void TerrainPreview::sway_frame() {
    // Frame k shows pose k; the next pose is set for the next frame. The sway:
    // a few centimetres across and up, a degree or two of heading and pitch.
    const godot::Ref<godot::Image> image = capture_image();
    const godot::String path = screenshot_path_.get_basename() + "-sway-" + godot::String::num_int64(sway_index_) + ".png";
    if (!image.is_valid() || image->save_png(path) != godot::OK) {
        godot::UtilityFunctions::printerr("TerrainPreview: cannot save a screenshot to ", path);
        godot::RenderingServer::get_singleton()->disconnect("frame_post_draw", callable_mp(this, &TerrainPreview::sway_frame));
        get_tree()->quit(1);
        return;
    }
    if (++sway_index_ >= sway_count_) {
        godot::RenderingServer::get_singleton()->disconnect("frame_post_draw", callable_mp(this, &TerrainPreview::sway_frame));
        godot::UtilityFunctions::print("TerrainPreview: sway frames saved: ", static_cast<int64_t>(sway_count_));
        get_tree()->quit(0);
        return;
    }
    if (!sway_trace_.empty()) {
        sway_trace_pose(static_cast<std::size_t>(sway_index_));
        return;
    }
    const float k = static_cast<float>(sway_index_);
    const float tau = 6.2831853f;
    const float h = sway_base_.heading_deg * 0.0174532925f;
    // Engineer's aid (V3D-14 r7): UNMAPPED_SWAY_SCALE scales the sway (0.001:
    // sub-pixel moves, so a change of the picture is the shadow map's).
    const godot::String scale_text = godot::OS::get_singleton()->get_environment("UNMAPPED_SWAY_SCALE");
    const float sc = scale_text.is_valid_float() ? static_cast<float>(scale_text.to_float()) : 1.0f;
    const float across = sc * 0.04f * std::sin(tau * k / 40.0f);
    fly_ = sway_base_;
    fly_.x += std::cos(h) * across;
    fly_.z += std::sin(h) * across;
    fly_.y += sc * 0.02f * std::sin(tau * k / 27.0f);
    fly_.heading_deg += sc * 1.5f * std::sin(tau * k / 60.0f);
    fly_.pitch_deg += sc * 0.8f * std::sin(tau * k / 45.0f);
    apply_camera();
    if (water_time_) {
        const float t = *water_time_ + k / 90.0f;
        for (godot::Ref<godot::ShaderMaterial>* m : {&water_mat_, &sea_mat_}) {
            if (m->is_valid()) {
                (*m)->set_shader_parameter("time_fixed", t);
            }
        }
    }
}

void TerrainPreview::sway_trace_pose(std::size_t k) {
    const bool hold = godot::OS::get_singleton()->get_environment("UNMAPPED_SWAY_TRACE_HOLD") == "1";
    const terrain::TraceRecord& r = sway_trace_[hold ? 0 : std::min(k, sway_trace_.size() - 1)];
    // UNMAPPED_SWAY_TRACE_RELATIVE=1: the recorded head's moves about the
    // start pose (--at), so the same motion can be shown anywhere.
    const bool relative = godot::OS::get_singleton()->get_environment("UNMAPPED_SWAY_TRACE_RELATIVE") == "1";
    const terrain::TraceRecord& r0 = sway_trace_.front();
    fly_.x = relative ? sway_base_.x + (r.x - r0.x) : r.x;
    fly_.y = relative ? sway_base_.y + (r.y - r0.y) : r.y;
    fly_.z = relative ? sway_base_.z + (r.z - r0.z) : r.z;
    fly_.heading_deg = r.heading_deg;
    fly_.pitch_deg = r.pitch_deg;
    apply_camera();
}

void TerrainPreview::finish_screenshot(const godot::Ref<godot::Image>& image) {
    godot::String path = screenshot_path_;
    if (shot_count_ > 0) {
        path = path.get_basename() + "-" + godot::String::num_int64(shot_index_) + ".png";
    }
    const bool saved = image.is_valid() && image->save_png(path) == godot::OK;
    if (saved) {
        godot::UtilityFunctions::print("TerrainPreview: screenshot saved to ", path);
        print_caster_report();  // headset feedback 2 (K)
        if (debug_overdraw_) {
            overdraw_report(image);  // V3D-16 5.3
        }
        // Engineer's aid (r21): UNMAPPED_WATER_HASH=1 prints the water's bytes and the drawn field's hash.
        if (godot::OS::get_singleton()->get_environment("UNMAPPED_WATER_HASH") == "1") {
            godot::UtilityFunctions::print("TerrainPreview: water hash ", godot::String::num_int64(static_cast<int64_t>(water_bytes_hash() >> 1), 16), " field ",
                                           godot::String::num_int64(static_cast<int64_t>(terrain::fnv1a64(scene_.field.heights.data(), scene_.field.heights.size() * sizeof(float)) >> 1), 16));
        }
    } else {
        godot::UtilityFunctions::printerr("TerrainPreview: cannot save a screenshot to ", path);
    }
    // Engineer's aid (V3D-14 part 1): UNMAPPED_SHOT_TIMES=<time>[,<time>...]
    // (preset names or HH:MM) takes one more picture at each of those times
    // in the same run, as <path>-<time>.png (one world load for a sheet).
    if (saved && shot_count_ == 0) {
        if (!shot_times_read_) {
            shot_times_read_ = true;
            shot_times_ = godot::OS::get_singleton()->get_environment("UNMAPPED_SHOT_TIMES").split(",", false);
            shot_base_ = screenshot_path_.get_basename();
        }
        while (!shot_times_.is_empty()) {
            const godot::String name = shot_times_[0];
            shot_times_.remove_at(0);
            if (const std::optional<int> t = terrain::parse_time(to_utf8(name))) {
                set_time_minutes(*t);
                print_atmosphere_status();
                screenshot_path_ = shot_base_ + "-" + name.replace(":", "") + ".png";
                get_tree()->create_timer(1.0)->connect("timeout", callable_mp(this, &TerrainPreview::take_screenshot));
                return;
            }
        }
    }
    if (saved && shot_count_ > 0 && ++shot_index_ < shot_count_) {
        // The same height above the ground at each step.
        const float above = fly_.y - terrain::ground_top(scene_.field, fly_.x, fly_.z);
        const float h = fly_.heading_deg * 0.0174532925f;
        fly_.x += std::sin(h) * shot_step_;
        fly_.z -= std::cos(h) * shot_step_;
        fly_.y = terrain::ground_top(scene_.field, fly_.x, fly_.z) + above;
        apply_camera();
        get_tree()->create_timer(1.0)->connect("timeout", callable_mp(this, &TerrainPreview::take_screenshot));
        return;
    }
    get_tree()->quit(saved ? 0 : 1);
}

void TerrainPreview::gpu_view_frame() {
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    ++gpu_frames_;
    if (gpu_frames_ <= 30) {
        return;
    }
    gpu_ms_.push_back(rs->viewport_get_measured_render_time_gpu(get_viewport()->get_viewport_rid()));
    // Engineer's aid (V3D-14 4): UNMAPPED_GPU_PASSES=1 adds the renderer's own
    // timestamps (per pass, GPU ms between a stamp and the next), as a median.
    if (godot::RenderingDevice* rd = rs->get_rendering_device(); rd != nullptr && gpu_passes_on_) {
        const uint32_t n = rd->get_captured_timestamps_count();
        for (uint32_t i = 0; i + 1 < n; ++i) {
            const double ms = static_cast<double>(rd->get_captured_timestamp_gpu_time(i + 1) - rd->get_captured_timestamp_gpu_time(i)) * 1.0e-6;
            gpu_passes_[to_utf8(rd->get_captured_timestamp_name(i))].push_back(ms);
        }
    }
    gpu_tris_ = std::max<std::uint64_t>(gpu_tris_, rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME));
    gpu_calls_ = std::max<std::uint64_t>(gpu_calls_, rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME));
    if (gpu_ms_.size() < 300) {
        return;
    }
    rs->disconnect("frame_post_draw", callable_mp(this, &TerrainPreview::gpu_view_frame));
    double sum = 0.0;
    double mx = 0.0;
    for (const double v : gpu_ms_) {
        sum += v;
        mx = std::max(mx, v);
    }
    const godot::Vector2i size = get_viewport()->get_visible_rect().size;
    // V3D-14 4.2: the 10th percentile of the run (the shared GPU's noise lies above it).
    std::vector<double> sorted = gpu_ms_;
    std::sort(sorted.begin(), sorted.end());
    const double p10 = sorted[sorted.size() / 10];
    if (gpu_passes_on_) {
        for (auto& [name, v] : gpu_passes_) {
            std::sort(v.begin(), v.end());
            const double med = v[v.size() / 2];
            if (med >= 0.02) {
                godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: view gpu pass: ", gpu_label_, ": ", to_godot(name), " median ",
                                               godot::String::num(med, 3), " ms");
            }
        }
    }
    std::uint64_t drawn = 0;
    if (cover_) {
        const double end = cover_radius_ * static_cast<double>(terrain::COVER_END) / terrain::COVER_RADIUS_DEFAULT + 16.0;
        for (const int q : cover_->active()) {
            if (cover_->state(q) == terrain::NearState::filled && cover_->distance(q) <= end) {
                drawn += cover_->instances(q);
            }
        }
    }
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: view gpu: ", gpu_label_, " ", size.x, "x", size.y, ": gpu mean ",
                                   to_godot(terrain::one_decimal(sum / static_cast<double>(gpu_ms_.size()) * 100.0 / 100.0)),
                                   " ms, max ", to_godot(terrain::one_decimal(mx)), " ms, p10 ", godot::String::num(p10, 2), " ms, triangles ", static_cast<int64_t>(gpu_tris_),
                                   ", draw calls ", static_cast<int64_t>(gpu_calls_), ", cover drawn ", static_cast<int64_t>(drawn),
                                   " (300 frames)");
    if (cover_) {
        // The fern pass: cover instances held per kind (c0 to c11).
        std::string per;
        for (std::size_t k = 0; k < cover_held_.size(); ++k) {
            per += (k == 0 ? "" : ", ") + std::to_string(cover_held_[k]);
        }
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: view cover: ", gpu_label_, ": held per kind ", to_godot(per));
    }
    get_tree()->quit(0);
}

void TerrainPreview::run_check_deferred() {
    TerrainCheckOptions options;
    options.reference_dir = check_dir_;
    options.expect_terrain3d = expect_terrain3d_.is_empty() ? godot::String("absent") : expect_terrain3d_;
    options.world_path = world_path_;
    const int code = run_terrain_check(*this, options, &check_run_);
    if (check_run_) {
        return;  // the path runs in _process (V3D-03 11.2)
    }
    get_tree()->quit(code);
}

namespace {

// One band task of V3D-06 13.1 step 4: plain C++ on the plan (read only)
// and its own rows of the three outputs; no Godot call.
struct BandJob {
    const terrain::DetailPlan* plan = nullptr;
    float* heights = nullptr;
    std::uint32_t* control = nullptr;
    std::uint8_t* colour = nullptr;
    std::size_t total = 0;
    int rows = 0;
    int v = 0;                // vertices per side
    terrain::Relief relief;   // --relief, applied to the band's own rows
    std::vector<terrain::RockBandOut>* rock = nullptr;  // V3D-13: per band (null without rock relief)
};

void band_task(void* user, uint32_t index) {
    const auto* job = static_cast<const BandJob*>(user);
    const int y0 = static_cast<int>(index) * job->rows;
    terrain::build_detail_band(*job->plan, y0, y0 + job->rows, std::span<float>(job->heights, job->total),
                               std::span<std::uint32_t>(job->control, job->total),
                               std::span<std::uint8_t>(job->colour, 4 * job->total),
                               job->rock != nullptr ? &(*job->rock)[index] : nullptr);
    // V3D-13 4.5: with the rock relief the band writes drawn heights itself.
    if (!job->relief.identity() && job->plan->rock == nullptr) {
        // After the band's control and colour, which classify on the
        // world's heights (the band computes its own rows and halo).
        const std::size_t v = static_cast<std::size_t>(job->v);
        const std::size_t r0 = std::min(static_cast<std::size_t>(y0), v);
        const std::size_t r1 = std::min(static_cast<std::size_t>(y0 + job->rows), v);
        terrain::apply_relief(job->relief, std::span<float>(job->heights + r0 * v, (r1 - r0) * v));
    }
}

// Resident memory of the process in bytes (Linux; 0 elsewhere).
std::uint64_t resident_bytes() {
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

}  // namespace

void TerrainPreview::build_detail() {
    const terrain::Layout& layout = *scene_.layout;
    std::uint64_t t0 = now_usec();
    int s = ground_detail_;
    scene_.detail_limited = false;
    if (s != 0) {
        const int e = terrain::effective_spacing(layout.n, s);
        scene_.detail_limited = e != s;
        s = e;
    }
    scene_.detail_spacing = s;
    // The plan always (its factor fields give the boulders' density); pads
    // only with detail and markers loaded.
    const bool pads = s != 0 && marker_load_.status == terrain::MarkerStatus::loaded;
    const std::vector<terrain::PadPlace> none;
    scene_.plan = std::make_unique<terrain::DetailPlan>(terrain::make_detail_plan(
        layout, s != 0 ? s : terrain::DETAIL_DEFAULT_SPACING, scene_.seed, scene_.elevation,
        water_new_ ? std::span<const std::uint16_t>() : std::span<const std::uint16_t>(scene_.water_depth),
        scene_.ground, scene_.water, pads ? std::span<const terrain::PadPlace>(marker_load_.pad_places) : std::span<const terrain::PadPlace>(none),
        scene_.control, scene_.colours, scene_.textured, look_));
    // V3D-07 7.3 and 8.
    scene_.plan->rock_patches = scene_.real_textures;
    scene_.plan->macro = scene_.real_textures && look7().macro;
    scene_.plan->alpine = alpine_.on() ? &alpine_ : nullptr;  // V3D-13 4.10
    scene_.plan->alpine_kq = terrain::relief_kq(relief_.k);
    timings_.factors = now_usec() - t0;
    water_build(layout, s);  // V3D-12: levels before the bands; plan->water set with detail
    build_rock_plan(layout, s);  // V3D-13 4.1, 4.2: after the water model, before the bands
    if (s == 0) {
        scene_.field = terrain::coarse_field(layout, scene_.heights);
        scene_.field.relief = relief_;
        scene_.detail_threads = 0;
        if (scene_.plan->macro) {
            terrain::apply_macro_coarse(layout, scene_.control, scene_.elevation, scene_.colours, scene_.seed);
        }
        if (bench_) {
            count_rock_overlays(scene_.control);
        }
        return;
    }
    t0 = now_usec();
    scene_.field.layout = terrain::fine_layout(layout, s);
    scene_.field.f = 16 / s;
    scene_.field.relief = relief_;
    const int v = scene_.field.layout.n;
    const std::size_t total = static_cast<std::size_t>(v) * static_cast<std::size_t>(v);
    scene_.field.heights.assign(total, 0.0f);
    // Control and colour straight into the images' bytes (FORMAT_RF holds
    // the control bit patterns, as V3D-02).
    godot::PackedByteArray control;
    control.resize(static_cast<int64_t>(total * sizeof(std::uint32_t)));
    godot::PackedByteArray colour;
    colour.resize(static_cast<int64_t>(total * 4));
    BandJob job;
    job.plan = scene_.plan.get();
    job.heights = scene_.field.heights.data();
    job.control = reinterpret_cast<std::uint32_t*>(control.ptrw());
    job.colour = colour.ptrw();
    job.total = total;
    job.rows = terrain::DETAIL_BAND_ROWS;
    job.v = v;
    job.relief = relief_;
    const int bands = (v + job.rows - 1) / job.rows;
    std::vector<terrain::RockBandOut> rock_bands(scene_.rock ? static_cast<std::size_t>(bands) : 0);
    if (scene_.rock) {
        job.rock = &rock_bands;
    }
    scene_.detail_threads = detail_threads_;
    if (detail_threads_ == 0) {
        for (int b = 0; b < bands; ++b) {
            band_task(&job, static_cast<uint32_t>(b));
        }
    } else {
        godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
        const int64_t id = pool->add_native_group_task(&band_task, &job, bands, detail_threads_, true, "ground detail");
        pool->wait_for_group_task_completion(id);
    }
    timings_.field = now_usec() - t0;
    scene_.field.rock = {};
    if (scene_.rock) {
        // V3D-13 4.4: R per vertex in 64 m tiles, and the status's figures.
        scene_.field.rock = terrain::rock_tiles_for(v, s);
        terrain::merge_rock_bands(rock_bands, scene_.field.rock);
        double sum_sq = 0.0;
        std::uint64_t usec = 0;
        kind_counts_ = {};
        for (const terrain::RockBandOut& b : rock_bands) {
            for (std::size_t q = 0; q < kind_counts_.size(); ++q) {
                kind_counts_[q] += b.kinds[q];
            }
            scene_.rock_stats.vertices += b.nonzero;
            sum_sq += b.sum_sq_m;
            usec += b.usec;
        }
        scene_.rock_stats.total = total;
        scene_.rock_stats.rms_m = scene_.rock_stats.vertices > 0 ? std::sqrt(sum_sq / static_cast<double>(scene_.rock_stats.vertices)) : 0.0;
        scene_.rock_stats.build_ms += static_cast<double>(usec) / 1000.0;
    }
    if (bench_) {
        count_rock_overlays(std::span<const std::uint32_t>(reinterpret_cast<const std::uint32_t*>(control.ptr()), total));
    }
    t0 = now_usec();
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(total * sizeof(float)));
    std::memcpy(bytes.ptrw(), scene_.field.heights.data(), total * sizeof(float));
    height_image_ = godot::Image::create_from_data(v, v, false, godot::Image::FORMAT_RF, bytes);
    control_image_ = godot::Image::create_from_data(v, v, false, godot::Image::FORMAT_RF, control);
    colour_image_ = godot::Image::create_from_data(v, v, false, godot::Image::FORMAT_RGBA8, colour);
    timings_.images = now_usec() - t0;
}

void TerrainPreview::mountain_litter(std::span<const terrain::LitterTree> trees) {
    // V3D-13 4.10.3 (r15): leaf litter only under and around groups of the
    // placed mountain trees, written into the fine control and colour maps
    // (the trees read their own copy, veg_control_, without it).
    if (!alpine_.on() || scene_.plan == nullptr || scene_.detail_spacing == 0 || !control_image_.is_valid() || !colour_image_.is_valid()) {
        return;
    }
    litter_trees_.assign(trees.begin(), trees.end());
    const std::uint64_t t0 = now_usec();
    const int v = scene_.field.layout.n;
    const std::size_t total = static_cast<std::size_t>(v) * static_cast<std::size_t>(v);
    godot::PackedByteArray control = control_image_->get_data();
    godot::PackedByteArray colour = colour_image_->get_data();
    if (static_cast<std::size_t>(control.size()) != total * 4u || static_cast<std::size_t>(colour.size()) != total * 4u ||
        scene_.field.heights.size() != total || scene_.plan->v != v) {
        return;
    }
    const terrain::LitterStats st = terrain::apply_mountain_litter(
        *scene_.plan, trees, scene_.field.heights, std::span<std::uint32_t>(reinterpret_cast<std::uint32_t*>(control.ptrw()), total),
        std::span<std::uint8_t>(colour.ptrw(), total * 4u));
    control_image_ = godot::Image::create_from_data(v, v, false, godot::Image::FORMAT_RF, control);
    colour_image_ = godot::Image::create_from_data(v, v, false, godot::Image::FORMAT_RGBA8, colour);
    char b[420];
    const int s = scene_.detail_spacing;
    std::snprintf(b, sizeof b, "mountain litter: %llu trees, %llu of %llu vertices near them (%llu at least half: thin moss %llu, mossy gravel %llu, moss and litter %llu, litter %llu, of litter leaves %llu), densest at cell %.1f %.1f, highest stand at cell %.1f %.1f, %.0f ms",
                  static_cast<unsigned long long>(st.trees), static_cast<unsigned long long>(st.vertices),
                  static_cast<unsigned long long>(st.mountain), static_cast<unsigned long long>(st.full),
                  static_cast<unsigned long long>(st.kinds[0]), static_cast<unsigned long long>(st.kinds[1]),
                  static_cast<unsigned long long>(st.kinds[2]), static_cast<unsigned long long>(st.kinds[3]),
                  static_cast<unsigned long long>(st.leaves), static_cast<double>(st.densest_x * s) / 16.0,
                  static_cast<double>(st.densest_y * s) / 16.0, static_cast<double>(st.highest_x * s) / 16.0,
                  static_cast<double>(st.highest_y * s) / 16.0, static_cast<double>(now_usec() - t0) / 1000.0);
    godot::UtilityFunctions::print("TerrainPreview: ", b);
}

void TerrainPreview::build_boulder_meshes() {
    if (boulder_meshes_[0][0].is_valid()) {
        return;
    }
    godot::Ref<godot::StandardMaterial3D> material;
    material.instantiate();
    material->set_flag(godot::BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
    material->set_flag(godot::BaseMaterial3D::FLAG_SRGB_VERTEX_COLOR, true);
    material->set_roughness(0.9f);
    material->set_cull_mode(godot::BaseMaterial3D::CULL_BACK);
    for (int shape = 0; shape < terrain::BOULDER_SHAPES; ++shape) {
        for (int lod = 0; lod < 2; ++lod) {
            const terrain::MeshData data = terrain::build_boulder_mesh(shape, lod);
            godot::PackedVector3Array vertices;
            godot::PackedVector3Array normals;
            godot::PackedColorArray colours;
            const std::size_t count = data.colours.size();
            vertices.resize(static_cast<int64_t>(count));
            normals.resize(static_cast<int64_t>(count));
            colours.resize(static_cast<int64_t>(count));
            for (std::size_t k = 0; k < count; ++k) {
                const auto i = static_cast<int64_t>(k);
                vertices.set(i, godot::Vector3(data.positions[3 * k], data.positions[3 * k + 1], data.positions[3 * k + 2]));
                normals.set(i, godot::Vector3(data.normals[3 * k], data.normals[3 * k + 1], data.normals[3 * k + 2]));
                colours.set(i, srgb_byte_colour(data.colours[k]));
            }
            godot::Array arrays;
            arrays.resize(godot::Mesh::ARRAY_MAX);
            arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
            arrays[godot::Mesh::ARRAY_NORMAL] = normals;
            arrays[godot::Mesh::ARRAY_COLOR] = colours;
            godot::Ref<godot::ArrayMesh> mesh;
            mesh.instantiate();
            mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
            mesh->surface_set_material(0, material);
            boulder_meshes_[static_cast<std::size_t>(shape)][static_cast<std::size_t>(lod)] = mesh;
        }
    }
}

godot::Ref<godot::ArrayMesh> TerrainPreview::boulder_mesh(int shape, int lod) const {
    if (shape < 0 || shape >= terrain::BOULDER_SHAPES || lod < 0 || lod > 1) {
        return {};
    }
    return boulder_meshes_[static_cast<std::size_t>(shape)][static_cast<std::size_t>(lod)];
}

void TerrainPreview::build_rock_plan(const terrain::Layout& layout, int s) {
    scene_.rock.reset();
    scene_.rock_stats = {};
    scene_.rock_cover = {};
    if (s == 0 || !rock_relief_ || look_v3d12_mountains_ || !scene_.plan) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    terrain::RockCellInputs in;
    in.n = layout.n;
    in.elevation = scene_.elevation;
    in.hd = scene_.plan->hd;
    in.cells = &scene_.ground;
    in.water = scene_.water;
    in.mw = scene_.plan->factors.mw;
    in.kq = terrain::relief_kq(relief_.k);
    in.cal_pm = terrain::height_cal_pm_for({});
    scene_.rock = std::make_unique<terrain::RockPlan>(
        terrain::make_rock_plan(terrain::build_rock_cells(in), scene_.plan->water, scene_.seed, relief_));
    scene_.rock_cover = terrain::rock_cover(*scene_.rock, scene_.ground);
    scene_.plan->rock = scene_.rock.get();
    scene_.plan->ground_kinds = ground_kinds_ && scene_.real_textures;  // V3D-13 r5 4.7
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::rock_cover_text(scene_.rock_cover)), " (relief ",
                                   to_godot(terrain::relief_option_label(relief_)), ")");
    scene_.rock_stats.build_ms = static_cast<double>(now_usec() - t0) / 1000.0;
}

std::string TerrainPreview::detail_bench_line() const {
    if (!scene_.layout || scene_.detail_spacing == 0) {
        return {};
    }
    const terrain::Layout& fl = scene_.field.layout;
    const double mb = 1024.0 * 1024.0;
    const auto msu = [](std::uint64_t usec) { return terrain::one_decimal(static_cast<double>(usec) / 1000.0); };
    const double field_mb = static_cast<double>(scene_.field.heights.size() * sizeof(float)) / mb;
    const double static_mb = godot::Performance::get_singleton()->get_monitor(godot::Performance::MEMORY_STATIC) / mb;
    return "ground detail: " + std::to_string(scene_.detail_spacing) + " m, " + std::to_string(fl.n) + "^2 vertices, " +
           std::to_string(fl.region_count * fl.region_count) + " regions of " + std::to_string(fl.region_size) +
           ", lods " + std::to_string(terrain::detail_mesh_lods(scene_.detail_spacing)) + "; factors " +
           msu(timings_.factors) + " ms, field, control and colour " + msu(timings_.field) + " ms (" +
           std::to_string(scene_.detail_threads) + " threads); images " + msu(timings_.images) + " ms, import " +
           msu(timings_.import) + " ms; memory field " + terrain::one_decimal(field_mb) + " MB, static " +
           terrain::one_decimal(static_mb) + " MB, resident " +
           terrain::one_decimal(static_cast<double>(resident_bytes()) / mb) + " MB; pads " +
           std::to_string(scene_.plan ? scene_.plan->pads.size() : 0) + " (places " +
           std::to_string(marker_load_.pad_places.size()) + " over " + std::to_string(marker_load_.pad_years) +
           " years in " + msu(marker_load_.places_usec) + " ms); far-tier instancer cells " +
           std::to_string(scene_.far_instancer_cells);
}

std::string TerrainPreview::detail_stats_line() const {
    if (!scene_.plan || scene_.detail_spacing == 0) {
        return {};
    }
    const std::vector<terrain::DetailTypeStats> stats = terrain::detail_stats(*scene_.plan, scene_.field, scene_.ground);
    return "ground detail stats: " + terrain::detail_stats_text(stats);
}

}  // namespace unmapped
