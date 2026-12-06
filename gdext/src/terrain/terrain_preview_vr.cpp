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

constexpr const char* NO_INTERFACE = "no OpenXR interface (start Godot with --xr-mode on)";
// W66 as found: Godot registers its OpenXR interface whether or not OpenXR
// was asked for (and OS::get_cmdline_args() does not hold --xr-mode), so a
// run without --xr-mode on also ends here.
constexpr const char* NO_INIT = "OpenXR did not initialise (no runtime or no headset, or Godot started without --xr-mode on; see vr_view.sh)";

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
    if (vr_active_ && vr_head_ != nullptr) {
        return vr_head_;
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
    godot::XRServer* xs = godot::XRServer::get_singleton();
    if (xs == nullptr) {
        vr_fallback(NO_INTERFACE);
        return;
    }
    // By hand only (README): UNMAPPED_VR_PROXY_TEST=1 drives the rig and the
    // movement through the stereo proxy interface instead of OpenXR, so the
    // OpenXR path's own code runs without a headset (untracked: the head
    // stays at the origin; the session counts as focussed).
    const bool proxy_test = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_PROXY_TEST") == "1";
    godot::Ref<godot::XRInterface> xr;
    if (proxy_test) {
        xr = make_stereo_interface(1024, 1024);
        godot::UtilityFunctions::print("TerrainPreview: vr: UNMAPPED_VR_PROXY_TEST: the stereo proxy stands in for OpenXR");
    } else {
        xr = xs->find_interface("OpenXR");
    }
    if (xr.is_null()) {
        vr_fallback(NO_INTERFACE);
        return;
    }
    if (!xr->is_initialized() && !xr->initialize()) {
        vr_fallback(NO_INIT);
        return;
    }
    vr_iface_ = xr;
    xs->set_primary_interface(xr);
    get_viewport()->set_use_xr(true);
    if (!headless()) {
        godot::DisplayServer::get_singleton()->window_set_vsync_mode(godot::DisplayServer::VSYNC_DISABLED);  // the runtime paces frames
    }
    godot::Engine::get_singleton()->set_max_fps(0);
    // 3.3 step 5 (W69): OpenXRInterface's rates, through the variant calls
    // so the reference need not be cast.
    // Headset feedback 1 (XR_ERROR_DISPLAY_REFRESH_RATE_UNSUPPORTED_FB in the
    // log): ask only for a rate exactly as the runtime lists it, and only
    // when the current rate is not already 90.
    double hz = static_cast<double>(xr->call("get_display_refresh_rate"));
    if (std::lround(hz) != 90) {
        const godot::Array rates = xr->call("get_available_display_refresh_rates");
        for (int64_t i = 0; i < rates.size(); ++i) {
            const double r = static_cast<double>(rates[i]);
            if (std::lround(r) == 90) {
                xr->call("set_display_refresh_rate", r);
                hz = static_cast<double>(xr->call("get_display_refresh_rate"));
                break;
            }
        }
    }
    if (!(hz > 0.0)) {
        hz = 90.0;
    }
    vr_hz_ = static_cast<int>(std::lround(hz));
    godot::Engine::get_singleton()->set_physics_ticks_per_second(vr_hz_);
    const godot::Vector2 eye = xr->get_render_target_size();
    vr_eye_ = {static_cast<int>(eye.x), static_cast<int>(eye.y)};
    const godot::Dictionary info = xr->get_system_info();
    const godot::String name = info.get("XRRuntimeName", godot::String());
    const godot::String version = info.get("XRRuntimeVersion", godot::String());
    vr_runtime_ = name.is_empty() ? std::string("unknown") : to_utf8(version.is_empty() ? name : name + godot::String(" ") + version);
    godot::UtilityFunctions::print("TerrainPreview: vr: OpenXR runtime \"", to_godot(vr_runtime_), "\", refresh ", vr_hz_, ", eye ", vr_eye_[0],
                                   "x", vr_eye_[1]);
    vr_active_ = true;
    vr_build_rig();
    // Headset feedback 2: the watchdog. Its thread holds no engine object:
    // the summary's fields are copied here, the frames come from vr_log_.
    vr_fields_ = terrain::VrSummary{};
    vr_fields_.map = scene_.layout ? scene_.layout->n : 0;
    vr_fields_.quality = terrain::quality_name(quality_);
    vr_fields_.eye_width = vr_eye_[0];
    vr_fields_.eye_height = vr_eye_[1];
    vr_fields_.refresh_hz = vr_hz_;
    vr_fields_.adapter = to_utf8(godot::RenderingServer::get_singleton()->get_video_adapter_name());
    vr_fields_.runtime = vr_runtime_;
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
        // Test only (the frame trace): UNMAPPED_VR_TEST_LOOK=<amplitude deg>,<deg/s>.
        const godot::PackedStringArray look = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_LOOK").split(",", false);
        if (look.size() == 2 && look[0].is_valid_float() && look[1].is_valid_float()) {
            vr_test_look_amp_ = std::clamp(look[0].to_float(), 0.0, 180.0);
            vr_test_look_rate_ = std::clamp(look[1].to_float(), 0.0, 1000.0);
            godot::UtilityFunctions::print("TerrainPreview: vr: [test: the view swings +-", vr_test_look_amp_, " deg at ", vr_test_look_rate_, " deg/s]");
        }
        vr_test_shot_frames_.clear();
        const godot::PackedStringArray shots = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_TEST_SHOT").split(",", false);
        for (int64_t i = 0; i < shots.size(); ++i) {
            if (shots[i].is_valid_int()) {
                vr_test_shot_frames_.push_back(static_cast<int>(shots[i].to_int()));
            }
        }
    }
    // Headset feedback 4 (S): 60 s until the first frame is rendered, then 10 s.
    vr_first_rendered_.store(false);
    vr_watchdog_ = std::make_unique<terrain::PerfWatchdog>(terrain::VR_FIRST_FRAME_TIMEOUT_MS, [this](const std::string&) {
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
        const bool first = vr_first_rendered_.load();
        if (trace_) {
            trace_->emergency_flush(500);  // the trace so far, before the process ends
        }
        const std::string report = terrain::vr_hang_report(terrain::vr_watchdog_timeout_ms(first), summary, vr_log_.size(), first);
        std::fputs(report.c_str(), stdout);
        std::fflush(stdout);
        std::fflush(stderr);
        std::_Exit(terrain::VR_HANG_EXIT);
    });
    if (proxy_test) {
        vr_focused_ = true;
        vr_was_focused_ = true;
        return;
    }
    xr->connect("session_stopping", callable_mp(this, &TerrainPreview::vr_on_stopping));
    xr->connect("instance_exiting", callable_mp(this, &TerrainPreview::vr_on_exiting));
    if (xr->has_signal("session_loss_pending")) {
        xr->connect("session_loss_pending", callable_mp(this, &TerrainPreview::vr_on_loss));
    }
    xr->connect("session_focussed", callable_mp(this, &TerrainPreview::vr_on_focussed));
    xr->connect("session_visible", callable_mp(this, &TerrainPreview::vr_on_visible));
    // pose_recentered: nothing (the runtime recentres local-floor itself).
}

void TerrainPreview::vr_build_rig() {
    vr_origin_ = memnew(godot::XROrigin3D);
    vr_origin_->set_name("VrOrigin");
    vr_origin_->set_world_scale(1.0f);  // 1 unit = 1 m
    add_child(vr_origin_);
    vr_origin_->set_current(true);
    vr_head_ = memnew(godot::XRCamera3D);
    vr_head_->set_name("VrHead");
    vr_head_->set_far(CAMERA_FAR);
    vr_head_->set_near(std::min(camera_ != nullptr ? camera_->get_near() : 1.0f, 0.05f));
    vr_origin_->add_child(vr_head_);
    auto hand = [this](const char* node, const char* tracker) {
        auto* c = memnew(godot::XRController3D);
        c->set_name(node);
        c->set_tracker(tracker);
        c->set_pose_name("aim");
        vr_origin_->add_child(c);
        return c;
    };
    vr_left_ = hand("VrLeft", "left_hand");
    vr_right_ = hand("VrRight", "right_hand");
    if (camera_ != nullptr) {
        camera_->set_current(false);
    }
    vr_head_->set_current(true);
}

void TerrainPreview::vr_place_start() {
    vr_start_ = terrain::VrStart{};
    vr_start_.x = static_cast<double>(start_.x);
    vr_start_.z = static_cast<double>(start_.z);
    vr_start_.heading_deg = static_cast<double>(start_.heading_deg);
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
        vr_state_ = terrain::vr_start_state(vr_start_, pose_of(vr_head_->get_transform()), ground, vr_.config);
        vr_origin_->set_position(godot::Vector3(static_cast<float>(vr_state_.origin.x), static_cast<float>(vr_state_.origin.y),
                                                static_cast<float>(vr_state_.origin.z)));
        vr_origin_->set_rotation(godot::Vector3(0.0f, static_cast<float>(vr_state_.origin.yaw), 0.0f));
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
    if (vr_watchdog_) {
        // Headset feedback 4 (S): the first frame counts as rendered at its
        // frame_post_draw (vr_drawn) or, headless (no draw signal), when the
        // second frame's process starts.
        if (++vr_process_seen_ >= 2 && headless()) {
            vr_mark_first_rendered();
        }
        vr_watchdog_->arm();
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
    in.head = pose_of(vr_head_->get_transform());
    in.hand = pose_of(vr_left_->get_transform());
    if (vr_focused_) {
        // 5.1: Godot's default action map (W70): primary is the stick.
        in.left = stick(vr_left_->get_vector2("primary"));
        in.right = stick(vr_right_->get_vector2("primary"));
        in.grip = static_cast<double>(vr_left_->get_float("grip"));
        in.a = vr_right_->is_button_pressed("ax_button");
        in.b = vr_right_->is_button_pressed("by_button");
    }
    // Headset feedback 4 (Q): the left Y button takes a picture.
    {
        bool shot_held = vr_focused_ && vr_left_->is_button_pressed("by_button");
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
    const terrain::VrEvents ev = terrain::vr_step(vr_state_, in, static_cast<double>(dt), ground, cfg, vr_start_);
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
    vr_origin_->set_position(godot::Vector3(static_cast<float>(o.x), static_cast<float>(o.y), static_cast<float>(o.z)));
    double look_yaw = 0.0;
    if (vr_test_look_amp_ > 0.0 && vr_test_look_rate_ > 0.0) {
        // Test only: a triangle wave about the origin's yaw (the proxy's head
        // is at the origin, so this turns the view as a head would).
        vr_test_look_t_ += static_cast<double>(dt);
        const double a = vr_test_look_amp_;
        const double u = std::fmod(vr_test_look_rate_ * vr_test_look_t_, 4.0 * a);
        look_yaw = (u < 2.0 * a ? u - a : 3.0 * a - u) * 3.14159265358979323846 / 180.0;
    }
    vr_origin_->set_rotation(godot::Vector3(0.0f, static_cast<float>(o.yaw + look_yaw), 0.0f));
    // V3D-10 7.2's head centre: every distance rule reads the head.
    const terrain::VrVec3 h = terrain::origin_point(o, in.head.position);
    fly_.x = static_cast<float>(h.x);
    fly_.y = static_cast<float>(h.y);
    fly_.z = static_cast<float>(h.z);
    publish_camera();
    near_frame();
    markers_frame(fly_.x, fly_.y, fly_.z);
}

void TerrainPreview::vr_on_focussed() {
    if (!vr_was_focused_ && scene_.layout) {
        // The first focus: the head is tracked now, so the start pose is
        // put again under the real head (5.3 step 7).
        const auto ground = [this](double X, double Z) {
            return wade_ground(X, Z);  // V3D-12 7
        };
        vr_state_ = terrain::vr_start_state(vr_start_, pose_of(vr_head_->get_transform()), ground, vr_.config);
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
    if (vr_watchdog_ && vr_process_seen_ >= 1 && !vr_first_rendered_.load()) {  // armed: a frame was processed
        vr_first_rendered_.store(true);
        vr_watchdog_->set_timeout_ms(terrain::vr_watchdog_timeout_ms(true));
        vr_watchdog_->beat();
    }
}

void TerrainPreview::vr_drawn() {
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

void TerrainPreview::vr_print_summary() {
    if (vr_summary_printed_ || !vr_.vr) {
        return;
    }
    vr_summary_printed_ = true;
    terrain::VrSummary s;
    s.map = scene_.layout ? scene_.layout->n : 0;
    s.quality = terrain::quality_name(quality_);
    if (vr_active_) {
        s.eye_width = vr_eye_[0];
        s.eye_height = vr_eye_[1];
        s.refresh_hz = vr_hz_;
    } else if (get_viewport() != nullptr) {
        const godot::Vector2 size = get_viewport()->get_visible_rect().size;
        s.eye_width = static_cast<int>(size.x);
        s.eye_height = static_cast<int>(size.y);
        s.refresh_hz = headless() ? 0 : static_cast<int>(std::lround(godot::DisplayServer::get_singleton()->screen_get_refresh_rate()));
    }
    s.adapter = to_utf8(godot::RenderingServer::get_singleton()->get_video_adapter_name());
    s.runtime = vr_runtime_;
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
    if (vr_iface_.is_valid()) {
        if (get_viewport() != nullptr) {
            get_viewport()->set_use_xr(false);
        }
        if (vr_iface_->is_initialized()) {
            vr_iface_->uninitialize();
        }
        if (godot::XRServer* xs = godot::XRServer::get_singleton(); xs != nullptr && vr_iface_->get_name() != godot::StringName("OpenXR")) {
            xs->remove_interface(vr_iface_);  // the proxy test's interface
        }
        vr_iface_.unref();
    }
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

    const godot::Transform3D head = vr_head_->get_global_transform();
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
        const int h = terrain::vr_shot_height(vr_eye_[0], vr_eye_[1]);
        vr_shot_vp_ = memnew(godot::SubViewport);
        vr_shot_vp_->set_name("VrShot");
        vr_shot_vp_->set_size(godot::Vector2i(w, h));
        vr_shot_vp_->set_update_mode(godot::SubViewport::UPDATE_DISABLED);
        vr_shot_vp_->set_msaa_3d(get_viewport()->get_msaa_3d());
        vr_shot_vp_->set_screen_space_aa(get_viewport()->get_screen_space_aa());
        add_child(vr_shot_vp_);
        vr_shot_cam_ = memnew(godot::Camera3D);
        vr_shot_cam_->set_name("VrShotCamera");
        vr_shot_cam_->set_near(vr_head_->get_near());
        vr_shot_cam_->set_far(vr_head_->get_far());
        vr_shot_cam_->set_environment(vr_head_->get_environment());
        vr_shot_cam_->set_attributes(vr_head_->get_attributes());
        vr_shot_cam_->set_keep_aspect_mode(godot::Camera3D::KEEP_WIDTH);
        if (vr_test_tour_frames_.empty()) {
            // The tour's label panel stays out of the pictures (but for the
            // tour's test hook, whose picture shows it).
            vr_shot_cam_->set_cull_mask(vr_shot_cam_->get_cull_mask() & ~TOUR_PANEL_LAYER);
        }
        float fov = 100.0f;
        if (vr_iface_.is_valid()) {
            const godot::Projection p = vr_iface_->get_projection_for_view(0, static_cast<double>(w) / static_cast<double>(h),
                                                                         static_cast<double>(vr_head_->get_near()), static_cast<double>(vr_head_->get_far()));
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
        if (vr_left_ != nullptr && vr_left_->is_inside_tree()) {
            vr_left_->trigger_haptic_pulse("haptic", 0.0, 0.6, 0.12, 0.0);  // a short pulse on the left controller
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
    const std::string line = terrain::tour_line(tour_pos_, count, p.label, p.cx, p.cy, static_cast<double>(fly_.heading_deg));
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
    status_lines_.push_back(to_godot(terrain::tour_panel_text(tour_pos_, count, p.label)));
    show_status();
    update_hud();
    return true;
}

void TerrainPreview::vr_tour_step(terrain::TourStep step, const terrain::VrPose& head) {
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
    vr_state_ = terrain::vr_start_state(start, head, ground, cfg);
    vr_state_.a_was = a_was;
    vr_state_.b_was = b_was;
    // The line from the head as placed.
    const terrain::VrVec3 h = terrain::origin_point(vr_state_.origin, head.position);
    const terrain::VrVec3 f = terrain::origin_direction(vr_state_.origin, head.forward);
    const terrain::CellHit cell = terrain::world_to_cell(*scene_.layout, static_cast<float>(h.x), static_cast<float>(h.z));
    godot::UtilityFunctions::print("TerrainPreview: vr: ", to_godot(terrain::tour_line(tour_pos_, count, p.label, cell.x, cell.y,
                                                                                     terrain::vr_heading_deg(f))));
    if (vr_right_ != nullptr && vr_right_->is_inside_tree()) {
        vr_right_->trigger_haptic_pulse("haptic", 0.0, 0.5, 0.08, 0.0);  // a short pulse on the right controller
    }
    vr_tour_panel(terrain::tour_panel_text(tour_pos_, count, p.label));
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
    const godot::Transform3D local = vr_head_->get_transform();
    const terrain::VrVec3 h = terrain::origin_point(o, vec(local.origin));
    const terrain::VrVec3 fw = terrain::origin_direction(o, vec(-local.basis.get_column(2)));
    const terrain::VrVec3 up = terrain::origin_direction(o, vec(local.basis.get_column(1)));
    const terrain::VrVec3 f = terrain::walk_direction(fw, up);
    const godot::Vector3 at(static_cast<float>(h.x + 1.5 * f.x), static_cast<float>(h.y - 0.25), static_cast<float>(h.z + 1.5 * f.z));
    const double yaw = std::atan2(-f.x, -f.z);  // the label's +Z (its readable side) towards the head
    tour_panel_->set_global_transform(godot::Transform3D(godot::Basis(godot::Vector3(0.0f, 1.0f, 0.0f), static_cast<float>(yaw)), at));
    tour_panel_->set_text(to_godot(text));
    tour_panel_->set_visible(true);
    tour_panel_until_us_ = now_usec() + static_cast<std::uint64_t>(terrain::VR_TOUR_PANEL_SECONDS * 1.0e6);
    if (!vr_test_tour_frames_.empty()) {
        // Test only: where the panel stands against the head.
        const godot::Vector3 head = vr_head_->get_global_transform().origin;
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
