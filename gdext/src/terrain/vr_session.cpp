// The VR start-up shared by TerrainPreview and PropRoom (vr_session.hpp).
// Moved here from terrain_preview_vr.cpp (V3D-11a 5.5) without a change of
// behaviour or text.

#include "terrain/vr_session.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <utility>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/stereo_proxy_interface.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

bool headless() { return godot::DisplayServer::get_singleton()->get_name() == "headless"; }

constexpr const char* NO_INTERFACE = "no OpenXR interface (start Godot with --xr-mode on)";
// W66 as found: Godot registers its OpenXR interface whether or not OpenXR
// was asked for (and OS::get_cmdline_args() does not hold --xr-mode), so a
// run without --xr-mode on also ends here.
constexpr const char* NO_INIT = "OpenXR did not initialise (no runtime or no headset, or Godot started without --xr-mode on; see vr_view.sh)";

}  // namespace

VrSession::~VrSession() { watchdog_.reset(); }

const char* VrSession::start(godot::Node* owner) {
    godot::XRServer* xs = godot::XRServer::get_singleton();
    if (xs == nullptr) {
        return NO_INTERFACE;
    }
    // By hand only (README): UNMAPPED_VR_PROXY_TEST=1 drives the rig and the
    // movement through the stereo proxy interface instead of OpenXR, so the
    // OpenXR path's own code runs without a headset (untracked: the head
    // stays at the origin; the session counts as focussed).
    proxy_ = godot::OS::get_singleton()->get_environment("UNMAPPED_VR_PROXY_TEST") == "1";
    godot::Ref<godot::XRInterface> xr;
    if (proxy_) {
        xr = make_stereo_proxy(1024, 1024);
        godot::UtilityFunctions::print(who_, ": vr: UNMAPPED_VR_PROXY_TEST: the stereo proxy stands in for OpenXR");
    } else {
        xr = xs->find_interface("OpenXR");
    }
    if (xr.is_null()) {
        return NO_INTERFACE;
    }
    if (!xr->is_initialized() && !xr->initialize()) {
        return NO_INIT;
    }
    iface_ = xr;
    xs->set_primary_interface(xr);
    owner->get_viewport()->set_use_xr(true);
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
    hz_ = static_cast<int>(std::lround(hz));
    godot::Engine::get_singleton()->set_physics_ticks_per_second(hz_);
    const godot::Vector2 eye = xr->get_render_target_size();
    eye_ = {static_cast<int>(eye.x), static_cast<int>(eye.y)};
    const godot::Dictionary info = xr->get_system_info();
    const godot::String name = info.get("XRRuntimeName", godot::String());
    const godot::String version = info.get("XRRuntimeVersion", godot::String());
    runtime_ = name.is_empty() ? std::string("unknown") : to_utf8(version.is_empty() ? name : name + godot::String(" ") + version);
    godot::UtilityFunctions::print(who_, ": vr: OpenXR runtime \"", to_godot(runtime_), "\", refresh ", hz_, ", eye ", eye_[0], "x", eye_[1]);
    return nullptr;
}

void VrSession::build_rig(godot::Node* parent, float far, float near, godot::Camera3D* flat) {
    origin_ = memnew(godot::XROrigin3D);
    origin_->set_name("VrOrigin");
    origin_->set_world_scale(1.0f);  // 1 unit = 1 m
    parent->add_child(origin_);
    origin_->set_current(true);
    head_ = memnew(godot::XRCamera3D);
    head_->set_name("VrHead");
    head_->set_far(far);
    head_->set_near(near);
    origin_->add_child(head_);
    auto hand = [this](const char* node, const char* tracker) {
        auto* c = memnew(godot::XRController3D);
        c->set_name(node);
        c->set_tracker(tracker);
        c->set_pose_name("aim");
        origin_->add_child(c);
        return c;
    };
    left_ = hand("VrLeft", "left_hand");
    right_ = hand("VrRight", "right_hand");
    if (flat != nullptr) {
        flat->set_current(false);
    }
    head_->set_current(true);
}

void VrSession::start_watchdog(std::function<std::string()> summary, std::function<std::size_t()> frames, VrWatchdogOptions options) {
    first_frame_allowance_ = options.first_frame_allowance;
    first_rendered_.store(!first_frame_allowance_);  // without the allowance the report is the plain one
    watchdog_ = std::make_unique<terrain::PerfWatchdog>(
        terrain::vr_watchdog_timeout_ms(first_rendered_.load()),
        [this, summary = std::move(summary), frames = std::move(frames), before_exit = std::move(options.before_exit)](const std::string&) {
            const std::string line = summary ? summary() : std::string();
            const bool first = first_rendered_.load();
            if (before_exit) {
                before_exit();
            }
            const std::string report = terrain::vr_hang_report(terrain::vr_watchdog_timeout_ms(first), line, frames ? frames() : 0, first);
            std::fputs(report.c_str(), stdout);
            std::fflush(stdout);
            std::fflush(stderr);
            std::_Exit(terrain::VR_HANG_EXIT);
        });
}

void VrSession::mark_first_rendered() noexcept {
    if (watchdog_ && first_frame_allowance_ && !first_rendered_.load()) {
        first_rendered_.store(true);
        watchdog_->set_timeout_ms(terrain::vr_watchdog_timeout_ms(true));
        watchdog_->beat();
    }
}

void VrSession::connect_signals(const godot::Callable& stopping, const godot::Callable& exiting, const godot::Callable& loss,
                                const godot::Callable& focussed, const godot::Callable& visible) {
    if (iface_.is_null() || proxy_) {
        return;
    }
    iface_->connect("session_stopping", stopping);
    iface_->connect("instance_exiting", exiting);
    if (iface_->has_signal("session_loss_pending")) {
        iface_->connect("session_loss_pending", loss);
    }
    iface_->connect("session_focussed", focussed);
    iface_->connect("session_visible", visible);
    // pose_recentered: nothing (the runtime recentres local-floor itself).
}

void VrSession::end(godot::Viewport* viewport) {
    if (!iface_.is_valid()) {
        return;
    }
    if (viewport != nullptr) {
        viewport->set_use_xr(false);
    }
    if (iface_->is_initialized()) {
        iface_->uninitialize();
    }
    if (godot::XRServer* xs = godot::XRServer::get_singleton(); xs != nullptr && iface_->get_name() != godot::StringName("OpenXR")) {
        xs->remove_interface(iface_);  // the proxy test's interface
    }
    iface_.unref();
}

void VrSession::drop() {
    if (iface_.is_valid() && iface_->is_initialized()) {
        iface_->uninitialize();
    }
    iface_.unref();
}

}  // namespace unmapped
