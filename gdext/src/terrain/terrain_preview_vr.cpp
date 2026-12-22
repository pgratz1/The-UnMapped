// V3D-11 the VR viewer (spec docs/specs/v3d-11-vr-viewer.md): --vr starts
// the preview through Godot's OpenXR interface (3), builds the rig (4),
// applies the movement core of vr_move.hpp each frame (5), and prints the
// summary line of 10 on exit. When OpenXR cannot start, the run carries on
// as a flat window (3.4). The movement, options and line are plain C++ in
// vr_move.hpp and perf.hpp; this file only reads the engine and applies them.

#include <algorithm>
#include <chrono>
#include <thread>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/label3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/rd_texture_format.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/projection.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

std::string fmt_m(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.3f", v);
    return b;
}

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

bool headless() { return godot::DisplayServer::get_singleton()->get_name() == "headless"; }

std::uint64_t ms_to_us(double ms) { return ms > 0.0 ? static_cast<std::uint64_t>(std::llround(ms * 1000.0)) : 0u; }

// The tour's label panel draws on render layer 20 only, so the screenshot
// camera can leave it out.
constexpr std::uint32_t TOUR_PANEL_LAYER = 1u << 19;

terrain::VrVec3 vec(const godot::Vector3& v) { return {static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z)}; }

terrain::VrPose pose_of(const godot::Transform3D& t) {
    terrain::VrPose p;
    p.position = vec(t.origin);
    p.forward = vec(-t.basis.get_column(2));
    p.up = vec(t.basis.get_column(1));
    return p;
}

terrain::VrStick stick(const godot::Vector2& v) { return {static_cast<double>(v.x), static_cast<double>(v.y)}; }

}  // namespace

godot::Node3D* TerrainPreview::view_node() const {
    if (vr_active_ && vr_session_.head() != nullptr) {
        return vr_session_.head();
    }
    return camera_;
}

godot::PackedStringArray TerrainPreview::vr_parse(const godot::PackedStringArray& args) {
    std::vector<std::string> in;
    in.reserve(static_cast<std::size_t>(args.size()));
    for (int64_t i = 0; i < args.size(); ++i) {
        in.push_back(to_utf8(args[i]));
    }
    vr_ = terrain::parse_vr_options(in);
    for (const std::string& line : vr_.lines) {
        if (line.rfind("vr:", 0) == 0) {
            godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
        } else {
            godot::UtilityFunctions::printerr("TerrainPreview: ", to_godot(line));
        }
    }
    godot::PackedStringArray out;
    for (const std::string& a : vr_.args) {
        out.push_back(to_godot(a));
    }
    return out;
}

void TerrainPreview::vr_fallback(const char* reason) {
    vr_active_ = false;
    godot::UtilityFunctions::print("TerrainPreview: vr: ", reason, "; falling back to the flat window");
}

void TerrainPreview::vr_start() {
    vr_measure_open();
    if (const char* why = vr_session_.start(this)) {
        vr_fallback(why);
        return;
    }
    vr_active_ = true;
    apply_shadow_filter();  // V3D-14 r5: hard in stereo
    vr_build_rig();
    // Headset feedback 2: the watchdog. Its thread holds no engine object:
    // the summary's fields are copied here, the frames come from vr_log_.
    vr_fields_ = terrain::VrSummary{};
    vr_fields_.map = scene_.layout ? scene_.layout->n : 0;
    vr_fields_.quality = terrain::quality_name(quality_);
    vr_fields_.eye_width = vr_session_.eye()[0];
    vr_fields_.eye_height = vr_session_.eye()[1];
    vr_fields_.refresh_hz = vr_session_.hz();
    vr_fields_.adapter = to_utf8(godot::RenderingServer::get_singleton()->get_video_adapter_name());
    vr_fields_.runtime = vr_session_.runtime();
    {
        const godot::String stall = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_STALL");
        vr_stall_after_ = stall.is_valid_int() ? static_cast<int>(stall.to_int()) : 0;
        // Test only (headset feedback 4, Q): UNMAPPED_VR_TEST_SHOT=<n>[,<m>...]
        // holds the screenshot button in those frames (the proxy has no
        // controllers).
        // Test only (the tour): UNMAPPED_VR_TEST_TOUR=<n>[,<m>...] holds
        // the right B in those frames.
        vr_test_tour_frames_.clear();
        const godot::PackedStringArray tours = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_TOUR").split(",", false);
        for (int64_t i = 0; i < tours.size(); ++i) {
            if (tours[i].is_valid_int()) {
                vr_test_tour_frames_.push_back(static_cast<int>(tours[i].to_int()));
            }
        }
        // Test only (V3D-16 r12): UNMAPPED_VR_TEST_HEAD_YAW=<deg> turns the head's pose in the room.
        if (const godot::String yaw = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_HEAD_YAW"); yaw.is_valid_float()) {
            vr_test_head_yaw_ = yaw.to_float() * 3.14159265358979323846 / 180.0;
            godot::UtilityFunctions::print("TerrainPreview: vr: [test: the head turned ", yaw, " deg in the room]");
        }
        // Test only (the frame trace): UNMAPPED_VR_TEST_LOOK=<amplitude deg>,<deg/s>.
        const godot::PackedStringArray look = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_LOOK").split(",", false);
        if (look.size() == 2 && look[0].is_valid_float() && look[1].is_valid_float()) {
            vr_test_look_amp_ = std::clamp(look[0].to_float(), 0.0, 180.0);
            vr_test_look_rate_ = std::clamp(look[1].to_float(), 0.0, 1000.0);
            godot::UtilityFunctions::print("TerrainPreview: vr: [test: the view swings +-", vr_test_look_amp_, " deg at ", vr_test_look_rate_, " deg/s]");
        }
        // Test only (V3D-15 r10): UNMAPPED_VR_TEST_READOUT=<n>[,<m>...] holds the left thumbstick's click.
        vr_test_readout_frames_.clear();
        const godot::PackedStringArray rsteps = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_READOUT").split(",", false);
        for (int64_t i = 0; i < rsteps.size(); ++i) {
            if (rsteps[i].is_valid_int()) {
                vr_test_readout_frames_.push_back(static_cast<int>(rsteps[i].to_int()));
            }
        }
        vr_test_weather_frames_.clear();
        const godot::PackedStringArray wsteps = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_WEATHER").split(",", false);
        for (int64_t i = 0; i < wsteps.size(); ++i) {
            if (wsteps[i].is_valid_int()) {
                vr_test_weather_frames_.push_back(static_cast<int>(wsteps[i].to_int()));  // test only (V3D-14 10.3 r17)
            }
        }
        // Test only (V3D-16 r13): UNMAPPED_VR_TEST_VRLEAN=<n>[,<m>...] pulls the right trigger in those frames.
        vr_test_vrlean_frames_.clear();
        const godot::PackedStringArray leans = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_VRLEAN").split(",", false);
        for (int64_t i = 0; i < leans.size(); ++i) {
            if (leans[i].is_valid_int()) {
                vr_test_vrlean_frames_.push_back(static_cast<int>(leans[i].to_int()));
            }
        }
        vr_test_time_frames_.clear();
        const godot::PackedStringArray times = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_TIME").split(",", false);
        for (int64_t i = 0; i < times.size(); ++i) {
            if (times[i].is_valid_int()) {
                vr_test_time_frames_.push_back(static_cast<int>(times[i].to_int()));
            }
        }
        // Test only (V3D-15 r5, 16.3): UNMAPPED_VR_TEST_STICK=<from>,<to>,<x>,<y>[;...]
        // holds the left stick at (x, y) in frames from to to - 1, and checks
        // each frame whether the head stands inside a solid.
        vr_test_stick_.clear();
        const godot::PackedStringArray sticks = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_STICK").split(";", false);
        for (int64_t i = 0; i < sticks.size(); ++i) {
            const godot::PackedStringArray f = sticks[i].split(",", false);
            if (f.size() == 4 && f[0].is_valid_int() && f[1].is_valid_int() && f[2].is_valid_float() && f[3].is_valid_float()) {
                vr_test_stick_.push_back({static_cast<int>(f[0].to_int()), static_cast<int>(f[1].to_int()), f[2].to_float(), f[3].to_float()});
            }
        }
        // r6 (16.5), test only: UNMAPPED_VR_TEST_RIGHT=<from>,<to>,<x>,<y>[;...]
        // holds the right stick likewise; UNMAPPED_VR_TEST_LEAN=<from>,<to>,<dx>,<dz>
        // moves the head in the room by (dx, dz) (rig space, m), ramped in
        // from frame from to frame to and held after (a lean).
        const auto parse4 = [](const char* name, std::vector<VrTestStick>& out) {
            out.clear();
            const godot::PackedStringArray items = godot::OS::get_singleton()->get_environment(name).split(";", false);
            for (int64_t i = 0; i < items.size(); ++i) {
                const godot::PackedStringArray f = items[i].split(",", false);
                if (f.size() == 4 && f[0].is_valid_int() && f[1].is_valid_int() && f[2].is_valid_float() && f[3].is_valid_float()) {
                    out.push_back({static_cast<int>(f[0].to_int()), static_cast<int>(f[1].to_int()), f[2].to_float(), f[3].to_float()});
                }
            }
        };
        parse4("UNMAPPED_VR_TEST_RIGHT", vr_test_right_);
        parse4("UNMAPPED_VR_TEST_LEAN", vr_test_lean_);
        parse4("UNMAPPED_VR_TEST_GRIP", vr_test_grip_);
        parse4("UNMAPPED_VR_TEST_A", vr_test_a_);  // V3D-15 r11: right A held (fly mode on its press)  // V3D-15 r11: the left grip held (a run)
        vr_test_inside_ = !vr_test_stick_.empty() || !vr_test_right_.empty() || !vr_test_lean_.empty();
        vr_test_shot_frames_.clear();
        const godot::PackedStringArray shots = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_SHOT").split(",", false);
        for (int64_t i = 0; i < shots.size(); ++i) {
            if (shots[i].is_valid_int()) {
                vr_test_shot_frames_.push_back(static_cast<int>(shots[i].to_int()));
            }
        }
    }
    // Headset feedback 4 (S): 60 s until the first frame is rendered, then 10 s;
    // the trace so far is written before the process ends.
    VrWatchdogOptions watch;
    watch.first_frame_allowance = true;
    watch.before_exit = [this]() {
        if (trace_) {
            trace_->emergency_flush(500);  // the trace so far, before the process ends
        }
    };
    vr_session_.start_watchdog(
        [this]() {
            std::string summary;
            if (!vr_summary_done_.load()) {
                if (std::optional<std::vector<terrain::VrFrame>> frames = vr_log_.try_copy(500)) {
                    terrain::VrSummary s = vr_fields_;
                    s.map = vr_map_n_.load();
                    s.frames = std::move(*frames);
                    s.shots = vr_shots_.load();
                    summary = terrain::vr_summary_line(s);
                }
            }
            return summary;
        },
        [this]() { return vr_log_.size(); }, std::move(watch));
    if (vr_session_.proxy()) {
        vr_focused_ = true;
        vr_was_focused_ = true;
        return;
    }
    vr_session_.connect_signals(callable_mp(this, &TerrainPreview::vr_on_stopping), callable_mp(this, &TerrainPreview::vr_on_exiting),
                                callable_mp(this, &TerrainPreview::vr_on_loss), callable_mp(this, &TerrainPreview::vr_on_focussed),
                                callable_mp(this, &TerrainPreview::vr_on_visible));
}

void TerrainPreview::vr_build_rig() {
    vr_session_.build_rig(this, CAMERA_FAR, std::min(camera_ != nullptr ? camera_->get_near() : 1.0f, 0.05f), camera_);
}

void TerrainPreview::vr_place_start() {
    vr_start_ = terrain::VrStart{};
    vr_start_.x = static_cast<double>(start_.x);
    vr_start_.z = static_cast<double>(start_.z);
    vr_start_.heading_deg = static_cast<double>(start_.heading_deg);
    // V3D-15 r11, test only: UNMAPPED_VR_TEST_START=<x>,<z>,<heading> starts
    // the proxy at a world point (Paul's routes are finer than a cell).
    if (const godot::PackedStringArray f = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_START").split(",", false);
        f.size() == 3 && f[0].is_valid_float() && f[1].is_valid_float() && f[2].is_valid_float() &&
        godot::OS::get_singleton()->get_environment("UNMAPPED_VR_PROXY_TEST") == "1") {
        vr_start_.x = f[0].to_float();
        vr_start_.z = f[1].to_float();
        vr_start_.heading_deg = f[2].to_float();
    }
    if (opt_above_) {
        vr_start_.kind = terrain::VrStart::Kind::above;
        vr_start_.value = static_cast<double>(*opt_above_);
    } else if (opt_alt_) {
        vr_start_.kind = terrain::VrStart::Kind::alt;
        vr_start_.value = static_cast<double>(*opt_alt_);
    }
    const float g = terrain::ground_drawn(scene_.field, start_.x, start_.z);
    vr_map_n_.store(scene_.layout ? scene_.layout->n : 0);
    if (vr_active_) {
        const auto ground = [this](double X, double Z) {
            return wade_ground(X, Z);  // V3D-12 7
        };
        vr_state_ = terrain::vr_start_state(vr_start_, pose_of(vr_session_.head()->get_transform()), ground, vr_.config);
        vr_collide_place(true);  // r5 (16.3)
        vr_session_.origin()->set_position(godot::Vector3(static_cast<float>(vr_state_.origin.x), static_cast<float>(vr_state_.origin.y),
                                                static_cast<float>(vr_state_.origin.z)));
        vr_session_.origin()->set_rotation(godot::Vector3(0.0f, static_cast<float>(vr_state_.origin.yaw), 0.0f));
        vr_tour_panel_warm();  // r22 (C)
        start_.y = g + static_cast<float>(terrain::VR_FALLBACK_EYE);
        start_.pitch_deg = 0.0f;
        return;
    }
    // 3.4: the fly camera at the start pose of 6.1 (the fly camera's floor of
    // 2 m above the ground still applies).
    switch (vr_start_.kind) {
        case terrain::VrStart::Kind::foot:
            start_.y = g + static_cast<float>(vr_.config.eye ? *vr_.config.eye : terrain::VR_FALLBACK_EYE + vr_.config.lift);
            break;
        case terrain::VrStart::Kind::above:
            start_.y = g + static_cast<float>(vr_start_.value);
            break;
        case terrain::VrStart::Kind::alt:
            start_.y = std::max(static_cast<float>(vr_start_.value), g);
            break;
    }
    start_.pitch_deg = 0.0f;
}

void TerrainPreview::vr_process(float dt) {
    // Headset feedback 2: the watchdog is armed by the session's first frame
    // and fed by every frame (a runtime that stops answering blocks the main
    // thread in its frame wait, before the next frame's process).
    if (vr_session_.watchdog_running()) {
        // Headset feedback 4 (S): the first frame counts as rendered at its
        // frame_post_draw (vr_drawn) or, headless (no draw signal), when the
        // second frame's process starts.
        if (++vr_process_seen_ >= 2 && headless()) {
            vr_mark_first_rendered();
        }
        vr_session_.arm();
        if (vr_stall_after_ > 0 && ++vr_stall_seen_ >= vr_stall_after_) {
            // Test only (T112): UNMAPPED_VR_TEST_STALL=<n> blocks the main
            // thread for good after n frames, as the crashed runtime did.
            for (;;) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }
    }
    terrain::VrInput in;
    in.focused = vr_focused_;
    in.head = pose_of(vr_session_.head()->get_transform());
    in.hand = pose_of(vr_session_.left()->get_transform());
    if (vr_test_head_yaw_ != 0.0) {
        // Test only (V3D-16 r12): the head's pose turned to the right in the
        // room (the proxy's head sits at the origin, facing -Z).
        const double c = std::cos(vr_test_head_yaw_), sn = std::sin(vr_test_head_yaw_);
        for (terrain::VrVec3* v : {&in.head.position, &in.head.forward, &in.head.up}) {
            const double x = v->x, z = v->z;
            v->x = x * c - z * sn;
            v->z = x * sn + z * c;
        }
    }
    if (vr_focused_) {
        // 5.1: Godot's default action map (W70): primary is the stick.
        in.left = stick(vr_session_.left()->get_vector2("primary"));
        in.right = stick(vr_session_.right()->get_vector2("primary"));
        in.grip = static_cast<double>(vr_session_.left()->get_float("grip"));
        in.a = vr_session_.right()->is_button_pressed("ax_button");
        in.b = vr_session_.right()->is_button_pressed("by_button");
        in.x_left = vr_session_.left()->is_button_pressed("ax_button");  // V3D-14 10.3: the time of day
        in.trigger_left = static_cast<double>(vr_session_.left()->get_float("trigger"));  // V3D-14 10.3 (r17): the weather
        in.trigger_right = static_cast<double>(vr_session_.right()->get_float("trigger"));  // V3D-16 r13: --vr-lean on or off
    }
    for (const VrTestStick& t : vr_test_stick_) {
        if (vr_focused_ && vr_process_seen_ >= t.from && vr_process_seen_ < t.to) {
            in.left = terrain::VrStick{t.x, t.y};  // test only (r5)
        }
    }
    for (const VrTestStick& t : vr_test_grip_) {
        if (vr_focused_ && vr_process_seen_ >= t.from && vr_process_seen_ < t.to) {
            in.grip = t.x;  // test only (V3D-15 r11)
        }
    }
    for (const VrTestStick& t : vr_test_a_) {
        if (vr_focused_ && vr_process_seen_ >= t.from && vr_process_seen_ < t.to) {
            in.a = true;  // test only (V3D-15 r11)
        }
    }
    for (const VrTestStick& t : vr_test_right_) {
        if (vr_focused_ && vr_process_seen_ >= t.from && vr_process_seen_ < t.to) {
            in.right = terrain::VrStick{t.x, t.y};  // test only (r6)
        }
    }
    for (const VrTestStick& t : vr_test_lean_) {
        if (vr_process_seen_ >= t.from) {
            const double u = t.to > t.from ? std::min(1.0, static_cast<double>(vr_process_seen_ - t.from) / static_cast<double>(t.to - t.from)) : 1.0;
            in.head.position.x += u * t.x;  // test only (r6): a lean in the room
            in.head.position.z += u * t.y;
        }
    }
    // Test only: UNMAPPED_VR_TEST_TIME=<n>[,<m>...] holds the left X in those frames.
    in.x_left = in.x_left || (vr_focused_ && std::find(vr_test_time_frames_.begin(), vr_test_time_frames_.end(), vr_process_seen_) !=
                                                 vr_test_time_frames_.end());
    if (vr_focused_ && std::find(vr_test_weather_frames_.begin(), vr_test_weather_frames_.end(), vr_process_seen_) != vr_test_weather_frames_.end()) {
        in.trigger_left = 1.0;  // test only: UNMAPPED_VR_TEST_WEATHER=<n>[,<m>...]
    }
    if (vr_focused_ && std::find(vr_test_vrlean_frames_.begin(), vr_test_vrlean_frames_.end(), vr_process_seen_) != vr_test_vrlean_frames_.end()) {
        in.trigger_right = 1.0;  // test only: UNMAPPED_VR_TEST_VRLEAN=<n>[,<m>...]
    }
    // V3D-15 r10 (16.10): the left thumbstick's click toggles the position readout.
    {
        bool click = vr_focused_ && vr_session_.left() != nullptr && vr_session_.left()->is_button_pressed("primary_click");
        click = click || std::find(vr_test_readout_frames_.begin(), vr_test_readout_frames_.end(), vr_process_seen_) != vr_test_readout_frames_.end();
        vr_readout_frame(click);
    }
    // Headset feedback 4 (Q): the left Y button takes a picture.
    {
        bool shot_held = vr_focused_ && vr_session_.left()->is_button_pressed("by_button");
        shot_held = shot_held || std::find(vr_test_shot_frames_.begin(), vr_test_shot_frames_.end(), vr_process_seen_) != vr_test_shot_frames_.end();
        vr_shot_drain(false);
        vr_shot_frame();
        vr_shot_button(shot_held);
    }
    terrain::VrConfig cfg = vr_.config;
    cfg.bound = 16.0 * static_cast<double>(scene_.layout->n);
    const auto ground = [this](double X, double Z) {
        return wade_ground(X, Z);  // V3D-12 7
    };
    // The tour: with --tour the right B steps through its places (and B
    // is no longer "back to the start").
    terrain::TourStep tour_step = terrain::TourStep::none;
    if (!tour_.empty()) {
        bool b_held = in.b;
        b_held = b_held || std::find(vr_test_tour_frames_.begin(), vr_test_tour_frames_.end(), vr_process_seen_) != vr_test_tour_frames_.end();
        in.b = false;
        tour_step = terrain::tour_button(tour_gate_, vr_focused_ && b_held, static_cast<double>(now_usec()) * 1.0e-6);
        if (tour_key_pending_ != 0) {
            tour_step = tour_key_pending_ > 0 ? terrain::TourStep::next : terrain::TourStep::previous;
            tour_key_pending_ = 0;
        }
    }
    terrain::VrEvents ev;
    if (vr_collide_) {
        // V3D-15 r5 (16.3): stick movement against the walk's solids.
        if (walk_built_with_ != std::array<bool, 3>{trees_visible_, markers_on_, boulders_on_}) {
            walk_cells_clear();  // what blocks changed (a view key)
        }
        const terrain::VrVec3 h0 = terrain::origin_point(vr_state_.origin, in.head.position);
        walk_cells_frame(h0.x, h0.z, vr_walk_.feet, vr_state_.fly);
        if (vr_place_pending_ > 0 && scene_.layout) {
            // r11: a tour's placement once its cells are in.
            const int n = scene_.layout->n;
            bool ready = true;
            for (const double ox : {-16.0, 0.0, 16.0}) {
                for (const double oz : {-16.0, 0.0, 16.0}) {
                    const std::array<int, 2> c = walk_cell_of(h0.x + ox, h0.z + oz);
                    ready = ready && !(c[0] >= 0 && c[1] >= 0 && c[0] < n && c[1] < n && walk_cells_.find(c[1] * n + c[0]) == walk_cells_.end());
                }
            }
            if (ready || ++vr_place_pending_ > VR_PLACE_WAIT_FRAMES) {
                const SectionTime st("tour vr_collide_place (later)");
                vr_place_pending_ = 0;
                vr_collide_place(true);
                if (!vr_test_tour_frames_.empty()) {
                    godot::UtilityFunctions::print("TerrainPreview: vr: [test: frame ", vr_process_seen_, ", the tour's placement", ready ? "" : " (waited too long)", "]");
                }
            }
        }
        bool hold = vr_place_pending_ > 0;
        if (!vr_state_.fly && scene_.layout) {
            const int n = scene_.layout->n;
            for (const double ox : {-1.0, 0.0, 1.0}) {
                for (const double oz : {-1.0, 0.0, 1.0}) {
                    const std::array<int, 2> c = walk_cell_of(h0.x + ox, h0.z + oz);
                    hold = hold || (c[0] >= 0 && c[1] >= 0 && c[0] < n && c[1] < n && walk_cells_.find(c[1] * n + c[0]) == walk_cells_.end());
                }
            }
        }
        const std::uint64_t main_before = walk_cells_main_;
        const terrain::CollideWorld world = vr_collide_world();
        const std::uint64_t t0 = now_usec();
        const terrain::VrWalkEvents we = terrain::vr_walk_step(vr_walk_, vr_state_, in, static_cast<double>(dt), ground, cfg, vr_start_, &world, hold);
        const std::uint64_t spent = now_usec() - t0;
        vr_col_main_moving_ += walk_cells_main_ - main_before;  // none by design (cells come from workers)
        ++vr_col_frames_;
        vr_col_usec_ += spent;
        vr_col_max_usec_ = std::max(vr_col_max_usec_, spent);
        vr_col_blocked_ += we.blocked ? 1u : 0u;
        vr_col_inside_ += we.inside ? 1u : 0u;
        vr_col_holds_ += we.held ? 1u : 0u;
        vr_col_moved_ += we.moved;
        vr_col_lift_max_ = std::max(vr_col_lift_max_, vr_walk_.lift);
        vr_col_pushed_ += we.pushed ? 1u : 0u;
        vr_col_push_max_ = std::max(vr_col_push_max_, we.push);
        vr_col_jumps_ += we.jumped ? 1u : 0u;
        vr_col_landed_ += we.landed ? 1u : 0u;
        vr_col_rise_max_ = std::max(vr_col_rise_max_, we.rise);
        if (we.jumped || we.landed) {
            godot::UtilityFunctions::print("TerrainPreview: vr: ", we.jumped ? "jump" : "landed", vr_test_inside_ ? (" [test: frame " + std::to_string(vr_process_seen_) + "]").c_str() : "");
        }
        ev = we.ev;
        if (ev.back_to_start) {
            vr_collide_place(false);
        }
        if (vr_test_inside_ && !vr_state_.fly) {
            // r7 (16.6), test only: the head's height each frame of a jump
            // and the 12 frames after its landing, against the flat walk's arc.
            vr_test_air_after_ = we.landed ? 12 : vr_walk_.air ? 0 : std::max(0, vr_test_air_after_ - 1);
            if (vr_walk_.air || we.landed || vr_test_air_after_ > 0) {
                char line[200];
                std::snprintf(line, sizeof line, "vr: test: frame %d jump: dt %.5f, feet %.4f, head %.4f, vy %.3f, lift %.4f%s%s", vr_process_seen_, static_cast<double>(dt),
                              vr_walk_.feet, vr_state_.origin.y + in.head.position.y, vr_walk_.vy, vr_walk_.lift, we.jumped ? ", jumped" : "", we.landed ? ", landed" : "");
                godot::UtilityFunctions::print("TerrainPreview: ", line);
            }
        }
        if (vr_test_inside_ && !vr_state_.fly) {
            const terrain::VrVec3 h = terrain::origin_point(vr_state_.origin, in.head.position);
            terrain::Body b;
            b.f = vr_walk_.feet;
            b.climb = terrain::STEP_UP_M;  // as vr_walk_step's body
            b.head = vr_state_.origin.y + in.head.position.y + terrain::BODY_TOP_M;
            b.r = world.radius;
            const terrain::Shape* holder = terrain::shape_holding(world, terrain::WalkVec2{h.x, h.z}, b);
            if (holder != nullptr && terrain::penetration(world, terrain::WalkVec2{h.x, h.z}, b) <= terrain::VR_TOUCH_M) {
                holder = nullptr;  // touching
            }
            if (holder != nullptr && vr_col_head_inside_ == 0) {
                char line[400];
                std::snprintf(line, sizeof line,
                              "vr: test: frame %d the head inside a solid at %.3f %.3f, feet %.3f (ground %.3f), head %.3f: %s at %.2f %.2f (slot %d), penetration %.3f m; "
                              "this frame wanted %.3f m, moved %.3f m%s",
                              vr_process_seen_, h.x, h.z, b.f, wade_ground(h.x, h.z), b.head, terrain::obstacle_word(holder->what), holder->ox, holder->oz, holder->slot,
                              terrain::penetration(world, terrain::WalkVec2{h.x, h.z}, b), we.wanted, we.moved, we.inside ? " (inside at its start)" : "");
                godot::UtilityFunctions::print("TerrainPreview: ", line);
            }
            vr_col_head_inside_ += holder == nullptr ? 0u : 1u;
            // r9 (16.8), test only: the feet against the drawn rocks (crag
            // pieces and boulders within 40 m of the first test frame's
            // head): inside one when an odd number of its surfaces stand above
            // them; the depth is the nearest surface above.
            if (!vr_test_rock_tris_made_) {
                vr_test_rock_tris_made_ = true;
                for (WalkTri& t : walk_mesh_triangles(h.x, h.z, 40.0, false)) {
                    if (t.what == terrain::ObstacleWhat::rock || t.what == terrain::ObstacleWhat::boulder) {
                        vr_test_rock_tris_.push_back(t);
                    }
                }
            }
            {
                double depth = 0.0;
                std::vector<std::array<double, 4>> per;  // ox, oz, count, nearest
                for (const WalkTri& t : vr_test_rock_tris_) {
                    const double y = terrain::triangle_vertical_hit(t.a, t.b, t.c, h.x, h.z);
                    if (!std::isfinite(y) || y <= vr_walk_.feet + 1e-4) {
                        continue;
                    }
                    auto it = std::find_if(per.begin(), per.end(), [&](const std::array<double, 4>& e) { return e[0] == t.ox && e[1] == t.oz; });
                    if (it == per.end()) {
                        per.push_back({t.ox, t.oz, 1.0, y});
                    } else {
                        (*it)[2] += 1.0;
                        (*it)[3] = std::min((*it)[3], y);
                    }
                }
                for (const auto& e : per) {
                    if (static_cast<int>(e[2]) % 2 == 1) {
                        depth = std::max(depth, e[3] - vr_walk_.feet);
                    }
                }
                if (depth > 0.0) {
                    ++vr_test_feet_under_;
                    if (depth > vr_test_feet_under_max_ && depth > 0.10) {
                        char line[240];
                        std::snprintf(line, sizeof line, "vr: test: frame %d the feet %.3f m under a drawn rock at %.3f %.3f (feet %.3f, ground %.3f)", vr_process_seen_, depth, h.x,
                                      h.z, vr_walk_.feet, wade_ground(h.x, h.z));
                        godot::UtilityFunctions::print("TerrainPreview: ", line);
                    }
                    vr_test_feet_under_max_ = std::max(vr_test_feet_under_max_, depth);
                }
            }
            if (vr_process_seen_ % 40 == 0) {
                char line[300];
                std::snprintf(line, sizeof line, "vr: test: frame %d head at %.2f %.2f, feet %.3f (ground %.3f), lift %.3f%s", vr_process_seen_, h.x, h.z,
                              vr_walk_.feet, wade_ground(h.x, h.z), vr_walk_.lift, we.blocked ? ", blocked" : "");
                godot::UtilityFunctions::print("TerrainPreview: ", line);
                if (we.blocked) {
                    for (const double ahead : {0.02, 0.05, 0.1}) {
                        if (const terrain::Shape* sh = terrain::shape_holding(world, terrain::WalkVec2{h.x, h.z - ahead}, b); sh != nullptr) {
                            std::snprintf(line, sizeof line, "vr: test:   %.2f m north: %s at %.2f %.2f slot %d, kind %d, y %.3f to %.3f, r %.2f%s", ahead,
                                          terrain::obstacle_word(sh->what), sh->ox, sh->oz, sh->slot, static_cast<int>(sh->kind), sh->y_lo, sh->y_hi, sh->r,
                                          sh->rock ? (std::string(", top ") + std::to_string(terrain::rock_top(*sh->rock, h.x, h.z - ahead))).c_str() : "");
                            godot::UtilityFunctions::print("TerrainPreview: ", line);
                        }
                    }
                }
            }
        }
    } else {
        // --no-collide: V3D-11's step, with the jump (r6).
        const terrain::VrWalkEvents we = terrain::vr_walk_step(vr_walk_, vr_state_, in, static_cast<double>(dt), ground, cfg, vr_start_, nullptr);
        ev = we.ev;
        vr_col_jumps_ += we.jumped ? 1u : 0u;
        if (we.jumped || we.landed) {
            godot::UtilityFunctions::print("TerrainPreview: vr: ", we.jumped ? "jump" : "landed");
        }
    }
    if (ev.time_step) {
        step_time(1);  // V3D-14 10.3: left X, the next time preset
    }
    if (ev.weather_step) {
        step_weather(1);  // V3D-14 10.3 (r17): the left trigger, the next weather
    }
    if (ev.lean_step) {
        lean_set(!lean_);  // V3D-16 r13: the right trigger, --vr-lean on or off
    }
    if (tour_step != terrain::TourStep::none) {
        vr_tour_step(tour_step, in.head);
    }
    if (tour_panel_ != nullptr && tour_panel_->is_visible() && now_usec() >= tour_panel_until_us_) {
        tour_panel_->set_visible(false);
        if (!vr_test_tour_frames_.empty()) {
            godot::UtilityFunctions::print("TerrainPreview: vr: [test: frame ", vr_process_seen_, ", the panel hidden]");
        }
    }
    if (ev.fly_entered || ev.fly_left || ev.back_to_start) {
        godot::UtilityFunctions::print("TerrainPreview: vr: ", ev.back_to_start ? "back to the start" : ev.fly_entered ? "fly mode" : "on foot");
    }
    const terrain::VrOrigin& o = vr_state_.origin;
    vr_session_.origin()->set_position(godot::Vector3(static_cast<float>(o.x), static_cast<float>(o.y), static_cast<float>(o.z)));
    double look_yaw = 0.0;
    if (vr_test_look_amp_ > 0.0 && vr_test_look_rate_ > 0.0) {
        // Test only: a triangle wave about the origin's yaw (the proxy's head
        // is at the origin, so this turns the view as a head would).
        vr_test_look_t_ += static_cast<double>(dt);
        const double a = vr_test_look_amp_;
        const double u = std::fmod(vr_test_look_rate_ * vr_test_look_t_, 4.0 * a);
        look_yaw = (u < 2.0 * a ? u - a : 3.0 * a - u) * 3.14159265358979323846 / 180.0;
    }
    vr_session_.origin()->set_rotation(godot::Vector3(0.0f, static_cast<float>(o.yaw + look_yaw), 0.0f));
    // V3D-10 7.2's head centre: every distance rule reads the head.
    const terrain::VrVec3 h = terrain::origin_point(o, in.head.position);
    fly_.x = static_cast<float>(h.x);
    fly_.y = static_cast<float>(h.y);
    fly_.z = static_cast<float>(h.z);
    publish_camera();
    {
        const SectionTime st("vr near_frame");
        near_frame();
    }
    {
        const SectionTime st("vr markers_frame");
        markers_frame(fly_.x, fly_.y, fly_.z);
    }
}

void TerrainPreview::vr_on_focussed() {
    if (!vr_was_focused_ && scene_.layout) {
        // The first focus: the head is tracked now, so the start pose is
        // put again under the real head (5.3 step 7).
        const auto ground = [this](double X, double Z) {
            return wade_ground(X, Z);  // V3D-12 7
        };
        vr_state_ = terrain::vr_start_state(vr_start_, pose_of(vr_session_.head()->get_transform()), ground, vr_.config);
        vr_collide_place(true);  // r5 (16.3)
    }
    vr_focused_ = true;
    vr_was_focused_ = true;
}

void TerrainPreview::vr_on_visible() {
    // Visible before any focus: movement on; visible after focus: the focus
    // is lost (the headset taken off), movement off (3.3 step 7).
    vr_focused_ = !vr_was_focused_;
}

// Headset feedback 2: the orderly ends the runtime reports, each with a line.
// A stopping session (the runtime or the user ends it) quits as Escape; a
// lost session or an exiting instance (the runtime going away) quits with
// VR_LOST_EXIT, so vr_view.sh prints its hint.
void TerrainPreview::vr_on_stopping() {
    godot::UtilityFunctions::print(to_godot(terrain::vr_end_line("session stopping")));
    vr_quit();
}

void TerrainPreview::vr_on_loss() {
    godot::UtilityFunctions::print(to_godot(terrain::vr_end_line("session loss pending")));
    vr_exit_code_ = terrain::VR_LOST_EXIT;
    vr_quit();
}

void TerrainPreview::vr_on_exiting() {
    godot::UtilityFunctions::print(to_godot(terrain::vr_end_line("instance exiting")));
    vr_exit_code_ = terrain::VR_LOST_EXIT;
    vr_quit();
}

void TerrainPreview::vr_measure_open() {
    if (vr_measuring_) {
        return;
    }
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    rs->viewport_set_measure_render_time(get_viewport()->get_viewport_rid(), true);
    if (!headless()) {
        rs->connect("frame_post_draw", callable_mp(this, &TerrainPreview::vr_drawn));
        rs->connect("frame_pre_draw", callable_mp(this, &TerrainPreview::perf_pre_draw));
    }
    get_tree()->connect("process_frame", callable_mp(this, &TerrainPreview::perf_frame_begin));
    vr_measuring_ = true;
}

void TerrainPreview::vr_measure_close() {
    if (!vr_measuring_) {
        return;
    }
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    if (!headless()) {
        rs->disconnect("frame_post_draw", callable_mp(this, &TerrainPreview::vr_drawn));
        rs->disconnect("frame_pre_draw", callable_mp(this, &TerrainPreview::perf_pre_draw));
    }
    if (get_tree() != nullptr) {
        get_tree()->disconnect("process_frame", callable_mp(this, &TerrainPreview::perf_frame_begin));
    }
    vr_measuring_ = false;
}

void TerrainPreview::vr_mark_first_rendered() {
    if (vr_process_seen_ >= 1) {  // armed: a frame was processed
        vr_session_.mark_first_rendered();
    }
}

void TerrainPreview::vr_drawn() {
    ++vr_draws_;
    vr_mark_first_rendered();
    const std::uint64_t now = now_usec();
    if (vr_last_draw_ == 0) {
        vr_last_draw_ = now;
        return;
    }
    terrain::VrFrame f;
    f.interval_us = now - vr_last_draw_;
    vr_last_draw_ = now;
    if (!vr_settled_ && scene_.layout && near_settled() && cover_settled()) {
        vr_settled_ = true;  // counted from here on (10)
    }
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    const godot::RID vp = get_viewport()->get_viewport_rid();
    f.gpu_us = ms_to_us(rs->viewport_get_measured_render_time_gpu(vp));
    f.render_cpu_us = ms_to_us(rs->viewport_get_measured_render_time_cpu(vp) + rs->get_frame_setup_time_cpu());
    f.main_us = perf_main_us_;
    f.settled = vr_settled_;
    f.focused = vr_active_ ? vr_focused_ : true;
    vr_log_.add(f);
    trace_frame(f, true);  // the frame trace (terrain_preview_trace.cpp)
    if (replay_phase_ == ReplayPhase::run) {
        replay_sample(f.interval_us);
    }
}

terrain::CollideWorld TerrainPreview::vr_collide_world() {
    terrain::CollideWorld w;
    w.support = [this](double X, double Z) { return wade_ground(X, Z); };
    w.shapes_at = [this](double X, double Z) {
        const std::array<int, 2> c = walk_cell_of(X, Z);
        return walk_cell(c[0], c[1], false);  // never built here (16.3)
    };
    w.radius = terrain::VR_BODY_R_M;
    return w;
}

void TerrainPreview::vr_collide_place(bool fresh) {
    // r5 (16.3): a placement builds its 3 x 3 cells on the main thread (as
    // the flat walk's) and stands the feet on what is there.
    const CostSpan cs(this, terrain::Span::collision);  // V3D-16 5.4
    if (fresh || !vr_collide_) {
        vr_walk_ = terrain::VrWalk{};  // r6: also ends a jump (--no-collide: the origin was put anew)
    }
    if (!vr_collide_ || !scene_.layout || vr_session_.head() == nullptr) {
        return;
    }
    const terrain::VrPose head = pose_of(vr_session_.head()->get_transform());
    const terrain::VrVec3 h = terrain::origin_point(vr_state_.origin, head.position);
    {
        const SectionTime st("walk_build_around");
        walk_build_around(h.x, h.z);
    }
    const terrain::CollideWorld world = vr_collide_world();
    terrain::VrConfig cfg = vr_.config;
    cfg.bound = 16.0 * static_cast<double>(scene_.layout->n);
    vr_walk_.placed_moved = 0.0;
    terrain::vr_walk_place(vr_walk_, vr_state_, head, [this](double X, double Z) { return wade_ground(X, Z); }, cfg, &world);
    if (vr_walk_.placed_moved > 0.0) {
        char line[160];
        std::snprintf(line, sizeof line, "vr: placed %.2f m from the start, out of a solid", vr_walk_.placed_moved);
        godot::UtilityFunctions::print("TerrainPreview: ", line);
        if (vr_test_inside_) {
            const terrain::VrVec3 h2 = terrain::origin_point(vr_state_.origin, head.position);
            std::snprintf(line, sizeof line, "vr: test: placed at %.3f %.3f: feet %.3f, ground %.3f, feet support %.3f, lift %.3f", h2.x, h2.z, vr_walk_.feet,
                          wade_ground(h2.x, h2.z), terrain::feet_support(world, h2.x, h2.z), vr_walk_.lift);
            godot::UtilityFunctions::print("TerrainPreview: ", line);
        }
    }
}

void TerrainPreview::vr_collide_summary() {
    if (!vr_.vr) {
        return;
    }
    if (!vr_collide_) {
        godot::UtilityFunctions::print("TerrainPreview: vr: collision: off (--no-collide)");
        return;
    }
    char line[768];
    const double mean = vr_col_frames_ > 0 ? static_cast<double>(vr_col_usec_) / static_cast<double>(vr_col_frames_) / 1000.0 : 0.0;
    std::snprintf(line, sizeof line,
                  "vr: collision: %llu frames, moved %.2f m, lift at most %.2f m, blocked %llu frames, held %llu, the head inside a solid at a move's start %llu frames%s; cells %llu built "
                  "(main thread %llu at placements, %llu while moving), per frame mean %.4f ms, max %.4f ms; the head pushed back %llu frames (at most %.3f m a frame), "
                  "jumps %llu (landed %llu), the feet's largest rise in one frame on foot %.2f m",
                  static_cast<unsigned long long>(vr_col_frames_), vr_col_moved_, vr_col_lift_max_, static_cast<unsigned long long>(vr_col_blocked_),
                  static_cast<unsigned long long>(vr_col_holds_), static_cast<unsigned long long>(vr_col_inside_),
                  vr_test_inside_ ? (std::string(" (test: after the step ") + std::to_string(vr_col_head_inside_) + " frames; the feet under a drawn rock " +
                                     std::to_string(vr_test_feet_under_) + " frames, at most " + fmt_m(vr_test_feet_under_max_) + " m)").c_str() : "",
                  static_cast<unsigned long long>(walk_cells_built_), static_cast<unsigned long long>(walk_cells_main_),
                  static_cast<unsigned long long>(vr_col_main_moving_), mean, static_cast<double>(vr_col_max_usec_) / 1000.0,
                  static_cast<unsigned long long>(vr_col_pushed_), vr_col_push_max_, static_cast<unsigned long long>(vr_col_jumps_),
                  static_cast<unsigned long long>(vr_col_landed_), vr_col_rise_max_);
    godot::UtilityFunctions::print("TerrainPreview: ", line);
}

void TerrainPreview::vr_print_summary() {
    if (vr_summary_printed_ || !vr_.vr) {
        return;
    }
    vr_collide_summary();  // r5 (16.3)
    vr_summary_printed_ = true;
    terrain::VrSummary s;
    s.map = scene_.layout ? scene_.layout->n : 0;
    s.quality = terrain::quality_name(quality_);
    if (vr_active_) {
        s.eye_width = vr_session_.eye()[0];
        s.eye_height = vr_session_.eye()[1];
        s.refresh_hz = vr_session_.hz();
    } else if (get_viewport() != nullptr) {
        const godot::Vector2 size = get_viewport()->get_visible_rect().size;
        s.eye_width = static_cast<int>(size.x);
        s.eye_height = static_cast<int>(size.y);
        s.refresh_hz = headless() ? 0 : static_cast<int>(std::lround(godot::DisplayServer::get_singleton()->screen_get_refresh_rate()));
    }
    s.adapter = to_utf8(godot::RenderingServer::get_singleton()->get_video_adapter_name());
    s.runtime = vr_session_.runtime();
    s.frames = vr_log_.take();
    s.shots = vr_shots_.load();
    vr_summary_done_.store(true);
    godot::UtilityFunctions::print(to_godot(terrain::vr_summary_line(s)));
    trace_finish();  // the trace's file and summary after the line
}

void TerrainPreview::vr_quit() {
    if (vr_quitting_) {
        return;
    }
    vr_quitting_ = true;
    vr_shot_drain(true);
    vr_print_summary();
    vr_measure_close();
    vr_session_.end(get_viewport());
    get_tree()->quit(vr_exit_code_);
}

void TerrainPreview::vr_test_frame() {
    if (vr_quitting_ || ++vr_test_seen_ < vr_.test_frames) {
        return;
    }
    // The check's lines (T106): the mode, the quality, the HUD and the XR
    // server's interfaces (the stereo proxy must not be among them).
    godot::String names;
    bool proxy = false;
    if (godot::XRServer* xs = godot::XRServer::get_singleton(); xs != nullptr) {
        const godot::TypedArray<godot::Dictionary> list = xs->get_interfaces();
        for (int64_t i = 0; i < list.size(); ++i) {
            const godot::Dictionary d = list[i];
            const godot::String n = d.get("name", godot::String());
            proxy = proxy || n == godot::String(StereoProxyInterface::NAME);
            names += godot::String(i > 0 ? "," : "") + n;
        }
    }
    godot::UtilityFunctions::print("UNMAPPED-VR-CHECK: mode ", vr_active_ ? "openxr" : "fallback", "; quality ", terrain::quality_name(quality_),
                                   "; hud ", hud_ != nullptr && hud_->is_visible() ? "on" : "off", "; stereo proxy ", proxy ? "present" : "absent",
                                   "; interfaces ", names.is_empty() ? godot::String("none") : names, "; camera ",
                                   view_node() != nullptr ? view_node()->get_name() : godot::StringName("none"));
    vr_quit();
}

// --- Headset feedback 4 (Q): the screenshot button ----------------------------------------

void TerrainPreview::vr_shot_button(bool held) {
    if (!terrain::vr_shot_press(vr_shot_gate_, held, static_cast<double>(now_usec()) * 1.0e-6)) {
        return;
    }
    if (vr_.shot_dir.empty()) {
        godot::UtilityFunctions::print("TerrainPreview: vr: the screenshot button needs --vr-shot-dir <dir> (vr_view.sh passes it); no picture");
        return;
    }
    if (vr_shot_stage_ != 0) {
        godot::UtilityFunctions::print("TerrainPreview: vr: the last picture is still being taken; press again");
        return;
    }
    const std::uint64_t t0 = now_usec();
    std::string dir = vr_.shot_dir;
    while (dir.size() > 1 && dir.back() == '/') {
        dir.pop_back();
    }
    if (godot::DirAccess::make_dir_recursive_absolute(to_godot(dir)) != godot::OK) {
        godot::UtilityFunctions::printerr("TerrainPreview: vr: cannot make the screenshot directory ", to_godot(dir));
        return;
    }
    const godot::Dictionary t = godot::Time::get_singleton()->get_datetime_dict_from_system(false);
    auto field = [&t](const char* key) { return static_cast<int>(static_cast<int64_t>(t.get(key, 0))); };
    ++vr_shot_seq_;
    vr_shot_path_ = dir + "/" +
                    terrain::vr_shot_file_name(field("year"), field("month"), field("day"), field("hour"), field("minute"), field("second"),
                                               vr_shot_seq_);

    const godot::Transform3D head = vr_session_.head()->get_global_transform();
    terrain::VrShotPlace place;
    place.head = vec(head.origin);
    place.forward = vec(-head.basis.get_column(2));
    if (scene_.layout) {
        const terrain::CellHit cell = terrain::world_to_cell(*scene_.layout, head.origin.x, head.origin.z);
        place.cell_x = cell.x;
        place.cell_y = cell.y;
    }
    place.above = static_cast<double>(head.origin.y - terrain::ground_drawn(scene_.field, head.origin.x, head.origin.z));
    vr_shot_text_ = terrain::vr_shot_line(vr_shot_path_, place);

    if (vr_shot_vp_ == nullptr) {
        // A plain (not XR) viewport in the same world, about 1280 wide at the
        // eye's aspect, with the eye's horizontal field of view.
        const int w = terrain::VR_SHOT_WIDTH;
        const int h = terrain::vr_shot_height(vr_session_.eye()[0], vr_session_.eye()[1]);
        vr_shot_vp_ = memnew(godot::SubViewport);
        vr_shot_vp_->set_name("VrShot");
        vr_shot_vp_->set_size(godot::Vector2i(w, h));
        vr_shot_vp_->set_update_mode(godot::SubViewport::UPDATE_DISABLED);
        vr_shot_vp_->set_msaa_3d(get_viewport()->get_msaa_3d());
        vr_shot_vp_->set_screen_space_aa(get_viewport()->get_screen_space_aa());
        add_child(vr_shot_vp_);
        vr_shot_cam_ = memnew(godot::Camera3D);
        vr_shot_cam_->set_name("VrShotCamera");
        vr_shot_cam_->set_near(vr_session_.head()->get_near());
        vr_shot_cam_->set_far(vr_session_.head()->get_far());
        vr_shot_cam_->set_environment(vr_session_.head()->get_environment());
        vr_shot_cam_->set_attributes(vr_session_.head()->get_attributes());
        vr_shot_cam_->set_keep_aspect_mode(godot::Camera3D::KEEP_WIDTH);
        if (vr_test_tour_frames_.empty()) {
            // The tour's label panel stays out of the pictures (but for the
            // tour's test hook, whose picture shows it).
            vr_shot_cam_->set_cull_mask(vr_shot_cam_->get_cull_mask() & ~TOUR_PANEL_LAYER);
        }
        float fov = 100.0f;
        if (vr_session_.iface().is_valid()) {
            const godot::Projection p = vr_session_.iface()->get_projection_for_view(0, static_cast<double>(w) / static_cast<double>(h),
                                                                         static_cast<double>(vr_session_.head()->get_near()), static_cast<double>(vr_session_.head()->get_far()));
            const float f = static_cast<float>(p.get_fov());
            if (f > 20.0f && f < 170.0f) {
                fov = f;
            }
        }
        vr_shot_cam_->set_fov(fov);
        vr_shot_vp_->add_child(vr_shot_cam_);
        vr_shot_cam_->set_current(true);
    }
    vr_shot_cam_->set_global_transform(head);
    vr_shot_vp_->set_update_mode(godot::SubViewport::UPDATE_ONCE);  // drawn in this frame's draw
    vr_shot_stage_ = 1;
    vr_shot_wait_ = 0;
    vr_shot_t0_ = t0;
    vr_shot_main_us_ = now_usec() - t0;
}

void TerrainPreview::vr_shot_frame() {
    if (vr_shot_stage_ == 0) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    ++vr_shot_wait_;
    if (vr_shot_stage_ == 1) {
        // The picture was drawn in the last frame's draw: ask for its pixels.
        // texture_get_data_async queues the copy behind that frame's work
        // and calls back when it is done, so the frame loop never waits.
        godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
        godot::RenderingDevice* rd = rs->get_rendering_device();
        if (rd == nullptr) {
            vr_shot_finish("no rendering device (headless)", {});
            return;
        }
        const godot::RID rdt = rs->texture_get_rd_texture(vr_shot_vp_->get_texture()->get_rid());
        const godot::Ref<godot::RDTextureFormat> fmt = rdt.is_valid() ? rd->texture_get_format(rdt) : godot::Ref<godot::RDTextureFormat>();
        const bool rgba8 = fmt.is_valid() && (fmt->get_format() == godot::RenderingDevice::DATA_FORMAT_R8G8B8A8_UNORM ||
                                              fmt->get_format() == godot::RenderingDevice::DATA_FORMAT_R8G8B8A8_SRGB);
        if (rgba8 && rd->texture_get_data_async(rdt, 0, callable_mp(this, &TerrainPreview::vr_shot_data)) == godot::OK) {
            vr_shot_stage_ = 2;
            vr_shot_wait_ = 0;
            vr_shot_main_us_ += now_usec() - t0;
            return;
        }
        // Another format: the plain read (it waits for the GPU).
        godot::UtilityFunctions::print("TerrainPreview: vr: the shot's texture is not RGBA8; reading it back the slow way");
        const godot::Ref<godot::Image> image = vr_shot_vp_->get_texture()->get_image();
        vr_shot_main_us_ += now_usec() - t0;
        vr_shot_finish(image.is_valid() ? "" : "no image from the viewport", image);
        return;
    }
    godot::PackedByteArray bytes;
    bool arrived = false;
    {
        const std::lock_guard<std::mutex> lock(vr_shot_m_);
        if (vr_shot_arrived_) {
            arrived = true;
            vr_shot_arrived_ = false;
            bytes = vr_shot_bytes_;
            vr_shot_bytes_ = godot::PackedByteArray();
        }
    }
    if (!arrived) {
        if (vr_shot_wait_ > 300) {
            vr_shot_finish("the picture did not come back from the GPU in 300 frames", {});
        }
        return;
    }
    const godot::Vector2i size = vr_shot_vp_->get_size();
    if (bytes.size() != static_cast<int64_t>(size.x) * size.y * 4) {
        vr_shot_finish("the picture came back with " + std::to_string(bytes.size()) + " bytes", {});
        return;
    }
    const godot::Ref<godot::Image> image = godot::Image::create_from_data(size.x, size.y, false, godot::Image::FORMAT_RGBA8, bytes);
    vr_shot_main_us_ += now_usec() - t0;
    vr_shot_finish(image.is_valid() ? "" : "cannot make an image of the picture", image);
}

void TerrainPreview::vr_shot_data(const godot::PackedByteArray& data) {
    const std::lock_guard<std::mutex> lock(vr_shot_m_);
    vr_shot_bytes_ = data;
    vr_shot_arrived_ = true;
}

void TerrainPreview::vr_shot_finish(const std::string& error, godot::Ref<godot::Image> image) {
    vr_shot_stage_ = 0;
    if (!error.empty()) {
        godot::UtilityFunctions::printerr("TerrainPreview: vr: the picture ", to_godot(vr_shot_path_), " was not saved: ", to_godot(error));
        return;
    }
    std::string text = vr_shot_text_;
    if (!vr_test_shot_frames_.empty()) {
        // Test only: what the shot cost the frame loop.
        char buf[128];
        std::snprintf(buf, sizeof buf, " [test: main thread %.2f ms over %d frames, %.0f ms to the hand-off]",
                      static_cast<double>(vr_shot_main_us_) / 1000.0, vr_shot_wait_ + 1, static_cast<double>(now_usec() - vr_shot_t0_) / 1000.0);
        text += buf;
    }
    // The encode and the write on a worker thread: the frame loop only
    // collects the result (vr_shot_drain).
    vr_shot_workers_.emplace_back([this, image, path = vr_shot_path_, text]() mutable {
        image->convert(godot::Image::FORMAT_RGB8);  // opaque, and a smaller file
        const godot::Error e = image->save_png(to_godot(path));
        image.unref();
        const std::lock_guard<std::mutex> lock(vr_shot_m_);
        vr_shot_done_.emplace_back(text, e == godot::OK ? std::string() : "cannot write " + path);
    });
}

void TerrainPreview::vr_shot_drain(bool wait) {
    if (wait) {
        for (std::thread& t : vr_shot_workers_) {
            if (t.joinable()) {
                t.join();
            }
        }
        if (vr_shot_stage_ != 0) {
            godot::UtilityFunctions::printerr("TerrainPreview: vr: the picture ", to_godot(vr_shot_path_), " was not finished at the end");
            vr_shot_stage_ = 0;
        }
    }
    std::vector<std::pair<std::string, std::string>> done;
    {
        const std::lock_guard<std::mutex> lock(vr_shot_m_);
        done.swap(vr_shot_done_);
    }
    for (const auto& [line, error] : done) {
        if (!error.empty()) {
            godot::UtilityFunctions::printerr("TerrainPreview: vr: the picture was not saved: ", to_godot(error));
            continue;
        }
        vr_shots_.fetch_add(1);
        godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
        if (walk_active_ && line.rfind("shot ", 0) == 0) {
            // V3D-15 8.3: the flat picture key's note on screen.
            std::string file = line.substr(5, line.find(": eye") - 5);
            file = file.substr(file.find_last_of('/') + 1);
            walk_flash(to_godot("picture saved: " + file), 3.0);
        }
        if (vr_session_.left() != nullptr && vr_session_.left()->is_inside_tree()) {
            vr_session_.left()->trigger_haptic_pulse("haptic", 0.0, 0.6, 0.12, 0.0);  // a short pulse on the left controller
        }
    }
    vr_shot_drained_ += done.size();
    if (vr_shot_drained_ == vr_shot_workers_.size()) {
        // Every worker has handed in its result: join them (each is past its
        // last statement or about to be).
        for (std::thread& t : vr_shot_workers_) {
            if (t.joinable()) {
                t.join();
            }
        }
        vr_shot_workers_.clear();
        vr_shot_drained_ = 0;
    }
}

// --- The tour (--tour <file>) ------------------------------------------------------------------

void TerrainPreview::tour_load() {
    if (tour_path_.is_empty()) {
        return;
    }
    const godot::String where = godot::String("--tour ") + tour_path_;
    if (!godot::FileAccess::file_exists(tour_path_)) {
        refuse(where + godot::String(": no such file"));
        return;
    }
    const godot::String text = godot::FileAccess::get_file_as_string(tour_path_);
    const terrain::TourParse parsed = terrain::parse_tour(to_utf8(text));
    if (!parsed.error.empty()) {
        refuse(where + godot::String(": ") + to_godot(parsed.error));
        return;
    }
    tour_ = parsed.places;
    godot::UtilityFunctions::print("TerrainPreview: tour of ", static_cast<int64_t>(tour_.size()), " places from ", tour_path_,
                                   vr_.vr ? "; the right B steps through them (held 1 s: back one)" : "; keys B and Shift+B step through them");
}

void TerrainPreview::tour_check_cells() {
    if (tour_.empty() || !scene_.layout) {
        return;
    }
    const int n = scene_.layout->n;
    for (const terrain::TourPlace& p : tour_) {
        if (p.cx < 0 || p.cy < 0 || p.cx >= n || p.cy >= n) {
            refuse(godot::String("--tour ") + tour_path_ + godot::String(": line ") + godot::String::num_int64(p.line) + ": --at " + godot::String::num_int64(p.cx) + " " +
                   godot::String::num_int64(p.cy) + ": not a cell of this map (0 to " + godot::String::num_int64(n - 1) + ")");
            return;
        }
    }
}

bool TerrainPreview::tour_step_flat(int direction) {
    if (tour_.empty() || !scene_.layout) {
        return false;
    }
    const int count = static_cast<int>(tour_.size());
    tour_pos_ = terrain::tour_index(tour_pos_, count, direction >= 0 ? terrain::TourStep::next : terrain::TourStep::previous);
    const terrain::TourPlace& p = tour_[static_cast<std::size_t>(tour_pos_)];
    if (walk_active_ || walk_keep_tris_) {
        // V3D-15 5: a walk stop (no --above, or above <= 2.2) or a fly stop
        // (also in the walk check, r3 T284).
        walk_tour_place(p);
        atmosphere_after_jump();  // r13: the status line names the new place's mist
        trace_state_event("tour place " + std::to_string(tour_pos_ + 1));  // V3D-14 r17 (10.5)
        const std::string line = terrain::tour_line(tour_pos_, count, p.label, p.cx, p.cy, walk_.heading_deg);
        godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
        status_lines_.push_back(to_godot(terrain::tour_panel_text(tour_pos_, count, p.label)));
        flat_tour_text(terrain::tour_panel_text(tour_pos_, count, p.label));  // r3: as VR's panel
        show_status();
        update_hud();
        return true;
    }
    const terrain::Vec2 w = terrain::cell_to_world(*scene_.layout, p.cx, p.cy);
    const float g = terrain::ground_top(scene_.field, w.x, w.z);
    const int speed = fly_.speed_index;
    fly_ = terrain::FlyState{};
    fly_.x = w.x;
    fly_.z = w.z;
    // On foot: the fallback's eye above the ground (the fly camera's floor
    // still applies); above: as given, looking a little down.
    fly_.y = g + static_cast<float>(p.above ? *p.above : terrain::VR_FALLBACK_EYE);
    fly_.heading_deg = static_cast<float>(p.heading.value_or(0.0));
    fly_.pitch_deg = p.above ? -20.0f : 0.0f;
    fly_.speed_index = speed;
    terrain::step(fly_, terrain::FlyInput{}, 0.0f, [this](float X, float Z) { return terrain::ground_top(scene_.field, X, Z); },
                  16.0f * static_cast<float>(scene_.layout->n));
    apply_camera();
    atmosphere_after_jump();
    trace_state_event("tour place " + std::to_string(tour_pos_ + 1));  // V3D-14 r17 (10.5)
    const std::string line = terrain::tour_line(tour_pos_, count, p.label, p.cx, p.cy, static_cast<double>(fly_.heading_deg));
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
    status_lines_.push_back(to_godot(terrain::tour_panel_text(tour_pos_, count, p.label)));
    show_status();
    update_hud();
    return true;
}

void TerrainPreview::vr_tour_step(terrain::TourStep step, const terrain::VrPose& head) {
    const SectionTime st_all("vr_tour_step");
    if (tour_.empty() || !scene_.layout) {
        return;
    }
    const int count = static_cast<int>(tour_.size());
    tour_pos_ = terrain::tour_index(tour_pos_, count, step);
    const terrain::TourPlace& p = tour_[static_cast<std::size_t>(tour_pos_)];
    const terrain::Vec2 w = terrain::cell_to_world(*scene_.layout, p.cx, p.cy);
    const terrain::VrStart start = terrain::tour_start(p, static_cast<double>(w.x), static_cast<double>(w.z));
    terrain::VrConfig cfg = vr_.config;
    cfg.bound = 16.0 * static_cast<double>(scene_.layout->n);
    const auto ground = [this](double X, double Z) {
        return static_cast<double>(terrain::ground_drawn(scene_.field, static_cast<float>(X), static_cast<float>(Z)));
    };
    // As "back to the start" does (vr_step): the start pose of the place
    // under the head, the buttons' edges kept.
    const bool a_was = vr_state_.a_was;
    const bool b_was = vr_state_.b_was;
    // V3D-16 r12: the head, turned any way in the room, faces the place's heading.
    vr_state_ = terrain::tour_start_state(start, head, ground, cfg);
    vr_state_.a_was = a_was;
    vr_state_.b_was = b_was;
    if (vr_collide_ && !scripted_) {
        // V3D-15 r11 (V3D-14 r22, C): the placement waits for the new place's
        // collision cells from the workers (vr_process places once its 3 x 3
        // cells are in, at most VR_PLACE_WAIT_FRAMES later; the sticks wait
        // meanwhile); building them here took up to 15 ms of the jump's frame.
        vr_walk_ = terrain::VrWalk{};
        vr_place_pending_ = 1;
    } else {
        const SectionTime st("tour vr_collide_place");
        vr_collide_place(true);  // r5 (16.3)
    }
    // r5: the atmosphere brought to the new place at once, as the flat tour
    // does (before, the next frame's place update printed the status line
    // after the tour line). The view node is the XR camera: the origin is
    // moved first.
    if (vr_session_.origin() != nullptr) {
        const terrain::VrOrigin& o = vr_state_.origin;
        vr_session_.origin()->set_position(godot::Vector3(static_cast<float>(o.x), static_cast<float>(o.y), static_cast<float>(o.z)));
        vr_session_.origin()->set_rotation(godot::Vector3(0.0f, static_cast<float>(o.yaw), 0.0f));
    }
    atmosphere_after_jump();
    trace_state_event("tour place " + std::to_string(tour_pos_ + 1));  // V3D-14 r17 (10.5)
    // The line from the head as placed.
    const terrain::VrVec3 h = terrain::origin_point(vr_state_.origin, head.position);
    const terrain::VrVec3 f = terrain::origin_direction(vr_state_.origin, head.forward);
    const terrain::CellHit cell = terrain::world_to_cell(*scene_.layout, static_cast<float>(h.x), static_cast<float>(h.z));
    godot::UtilityFunctions::print("TerrainPreview: vr: ", to_godot(terrain::tour_line(tour_pos_, count, p.label, cell.x, cell.y,
                                                                                     terrain::vr_heading_deg(f))));
    if (vr_session_.right() != nullptr && vr_session_.right()->is_inside_tree()) {
        vr_session_.right()->trigger_haptic_pulse("haptic", 0.0, 0.5, 0.08, 0.0);  // a short pulse on the right controller
    }
    vr_tour_panel(terrain::tour_panel_text(tour_pos_, count, p.label));
}

std::string TerrainPreview::readout_line(double x, double eye_y, double z, double heading_deg) const {
    if (!scene_.layout) {
        return {};
    }
    const terrain::CellHit cell = terrain::world_to_cell(*scene_.layout, static_cast<float>(x), static_cast<float>(z));
    const double g = static_cast<double>(terrain::ground_drawn(scene_.field, static_cast<float>(x), static_cast<float>(z)));
    return terrain::readout_text(cell.x, cell.y, eye_y - g, heading_deg, terrain::weather_name(weather_));
}

void TerrainPreview::vr_readout_frame(bool click_held) {
    // V3D-15 r10 (16.10): a press of the left thumbstick toggles it; shown, the
    // line is a child of the head (fixed in the view), 0.9 m ahead and 0.3 m
    // down, its text made anew every READOUT_PERIOD_S.
    const bool press = click_held && !readout_click_was_;
    readout_click_was_ = click_held;
    if (press) {
        readout_on_ = !readout_on_;
        readout_next_us_ = 0;
        godot::UtilityFunctions::print("TerrainPreview: vr: readout ", readout_on_ ? "on" : "off",
                                       vr_test_readout_frames_.empty() ? "" : (" [test: frame " + std::to_string(vr_process_seen_) + "]").c_str());
    }
    godot::Node3D* head = vr_session_.head();
    if (head == nullptr || !scene_.layout) {
        return;
    }
    if (!readout_on_) {
        if (readout_label_ != nullptr && readout_label_->is_visible()) {
            readout_label_->set_visible(false);
        }
        return;
    }
    if (readout_label_ == nullptr) {
        readout_label_ = memnew(godot::Label3D);
        readout_label_->set_name("Readout");
        readout_label_->set_font_size(40);
        readout_label_->set_pixel_size(0.0006f);  // letters about 2 cm high at 0.9 m
        readout_label_->set_outline_size(10);
        readout_label_->set_modulate(godot::Color(0.92f, 0.96f, 1.0f));
        readout_label_->set_outline_modulate(godot::Color(0.0f, 0.0f, 0.0f, 0.85f));
        readout_label_->set_draw_flag(godot::Label3D::FLAG_DISABLE_DEPTH_TEST, true);
        readout_label_->set_draw_flag(godot::Label3D::FLAG_DOUBLE_SIDED, false);
        readout_label_->set_render_priority(100);
        readout_label_->set_outline_render_priority(99);
        readout_label_->set_layer_mask(TOUR_PANEL_LAYER);
        head->add_child(readout_label_);
        readout_label_->set_position(godot::Vector3(0.0f, -0.30f, -0.9f));
        readout_label_->set_rotation(godot::Vector3(0.28f, 0.0f, 0.0f));  // tilted up toward the eye
    }
    const std::uint64_t now = now_usec();
    if (now >= readout_next_us_) {
        readout_next_us_ = now + static_cast<std::uint64_t>(terrain::READOUT_PERIOD_S * 1.0e6);
        const godot::Transform3D local = head->get_transform();
        const terrain::VrVec3 h = terrain::origin_point(vr_state_.origin, vec(local.origin));
        const terrain::VrVec3 f = terrain::origin_direction(vr_state_.origin, vec(-local.basis.get_column(2)));
        const std::string text = readout_line(h.x, h.y, h.z, terrain::vr_heading_deg(f));
        readout_label_->set_text(to_godot(text));
        if (!vr_test_readout_frames_.empty() && vr_process_seen_ % 40 == 0) {
            godot::UtilityFunctions::print("TerrainPreview: vr: [test: frame ", vr_process_seen_, " readout: ", to_godot(text), "]");
        }
    }
    if (!readout_label_->is_visible()) {
        readout_label_->set_visible(true);
    }
}

void TerrainPreview::vr_tour_panel_warm() {
    // V3D-14 r22 (C): the panel made at the start with every printable
    // character, drawn far below for the first frames, so a tour jump's text
    // shapes with glyphs already in the font's cache (a jump's frame spent up
    // to 15 ms rasterizing the 64 px letters and their outline).
    if (tour_panel_ != nullptr || tour_.empty()) {
        return;
    }
    vr_tour_panel(std::string());
    std::string all;
    for (char ch = 32; ch < 127; ++ch) {
        all += ch;
    }
    tour_panel_->set_text(to_godot(all));
    tour_panel_->set_global_transform(godot::Transform3D(godot::Basis(), godot::Vector3(0.0f, -1.0e4f, 0.0f)));
    tour_panel_->set_visible(true);
    tour_panel_until_us_ = now_usec() + 300000;  // hidden by vr_process after
}

void TerrainPreview::vr_tour_panel(const std::string& text) {
    if (tour_panel_ == nullptr) {
        tour_panel_ = memnew(godot::Label3D);
        tour_panel_->set_name("TourPanel");
        tour_panel_->set_font_size(64);
        tour_panel_->set_pixel_size(0.0012f);  // letters about 6 cm high at 1.5 m
        tour_panel_->set_outline_size(16);
        tour_panel_->set_modulate(godot::Color(1.0f, 0.96f, 0.85f));
        tour_panel_->set_outline_modulate(godot::Color(0.0f, 0.0f, 0.0f, 0.85f));
        tour_panel_->set_draw_flag(godot::Label3D::FLAG_DISABLE_DEPTH_TEST, true);  // not hidden by a tree or a slope
        tour_panel_->set_draw_flag(godot::Label3D::FLAG_DOUBLE_SIDED, false);
        tour_panel_->set_render_priority(100);
        tour_panel_->set_outline_render_priority(99);
        tour_panel_->set_layer_mask(TOUR_PANEL_LAYER);
        add_child(tour_panel_);
    }
    // Placed once in the world: 1.5 m ahead of the head along its level
    // view, 0.25 m below the eye, its face turned to the head.
    const terrain::VrOrigin& o = vr_state_.origin;
    const godot::Transform3D local = vr_session_.head()->get_transform();
    const terrain::VrVec3 h = terrain::origin_point(o, vec(local.origin));
    const terrain::VrVec3 fw = terrain::origin_direction(o, vec(-local.basis.get_column(2)));
    const terrain::VrVec3 up = terrain::origin_direction(o, vec(local.basis.get_column(1)));
    const terrain::VrVec3 f = terrain::walk_direction(fw, up);
    const godot::Vector3 at(static_cast<float>(h.x + 1.5 * f.x), static_cast<float>(h.y - 0.25), static_cast<float>(h.z + 1.5 * f.z));
    const double yaw = std::atan2(-f.x, -f.z);  // the label's +Z (its readable side) towards the head
    tour_panel_->set_global_transform(godot::Transform3D(godot::Basis(godot::Vector3(0.0f, 1.0f, 0.0f), static_cast<float>(yaw)), at));
    tour_panel_->set_text(to_godot(text));
    tour_panel_->set_visible(true);
    tour_panel_until_us_ = now_usec() + static_cast<std::uint64_t>(terrain::tour_text_seconds(text) * 1.0e6);  // r19
    if (!vr_test_tour_frames_.empty()) {
        // Test only: where the panel stands against the head.
        const godot::Vector3 head = vr_session_.head()->get_global_transform().origin;
        char buf[200];
        std::snprintf(buf, sizeof buf, "TerrainPreview: vr: [test: frame %d, panel %.2f m ahead of the head, %.2f m below, facing it %.2f]",
                      vr_process_seen_, std::hypot(static_cast<double>(at.x) - h.x, static_cast<double>(at.z) - h.z),
                      h.y - static_cast<double>(at.y),
                      static_cast<double>(tour_panel_->get_global_transform().basis.get_column(2).dot(
                          (godot::Vector3(static_cast<float>(h.x), static_cast<float>(h.y), static_cast<float>(h.z)) - at).normalized())));
        godot::UtilityFunctions::print(buf, " head node ", head);
    }
}

}  // namespace unmapped
