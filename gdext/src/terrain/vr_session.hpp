#pragma once

// The VR start-up shared by TerrainPreview (V3D-11) and PropRoom (V3D-11a,
// spec docs/specs/v3d-11a-prop-room.md 5.5): the interface (OpenXR, or the
// stereo proxy under UNMAPPED_VR_PROXY_TEST=1), its initialisation, the
// refresh rate and physics rate, the rig (origin, head and the two aim
// controllers), the watchdog and the session signals, and the teardown.
// Each owner keeps its own frame, measures and summary line; every line the
// session prints starts with the owner's name ("TerrainPreview: vr: ...").

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/xr_camera3d.hpp>
#include <godot_cpp/classes/xr_controller3d.hpp>
#include <godot_cpp/classes/xr_interface.hpp>
#include <godot_cpp/classes/xr_origin3d.hpp>
#include <godot_cpp/variant/callable.hpp>

#include "terrain/perf.hpp"

namespace godot {
class Camera3D;
class Viewport;
}  // namespace godot

namespace unmapped {

// What a watchdog adds to the plain one (V3D-12 merge).
struct VrWatchdogOptions {
    // Headset feedback 4 (S): VR_FIRST_FRAME_TIMEOUT_MS until the owner
    // calls mark_first_rendered(), VR_HANG_TIMEOUT_MS from then on, and
    // the report names which allowance ran out. Off: VR_HANG_TIMEOUT_MS
    // throughout, as before.
    bool first_frame_allowance = false;
    // Run on the watchdog's thread after summary() and before the report
    // is printed and the process ends (the terrain viewer's trace flush).
    std::function<void()> before_exit;
};

class VrSession {
public:
    // who: the prefix of every line ("TerrainPreview", "PropRoom").
    explicit VrSession(const char* who) : who_(who) {}
    ~VrSession();
    VrSession(const VrSession&) = delete;
    VrSession& operator=(const VrSession&) = delete;

    // V3D-11 3.3 steps 1 to 6 on the owner's viewport: nullptr when the
    // session runs, else the fallback's reason (nothing printed for it; the
    // owner prints its fallback line).
    [[nodiscard]] const char* start(godot::Node* owner);
    // The rig under parent: XROrigin3D "VrOrigin" (1 m per unit), the
    // XRCamera3D "VrHead" made current (flat, when given, no longer is),
    // the aim controllers "VrLeft" and "VrRight".
    void build_rig(godot::Node* parent, float far, float near, godot::Camera3D* flat);
    // Headset feedback 2: a watchdog that, when no frame came for its
    // allowance, prints the hang report with summary() (built on the
    // watchdog's thread; "" for the short form) and frames() and ends the
    // process with VR_HANG_EXIT. Fed by arm() once a frame.
    void start_watchdog(std::function<std::string()> summary, std::function<std::size_t()> frames, VrWatchdogOptions options = {});
    void arm() noexcept {
        if (watchdog_) {
            watchdog_->arm();
        }
    }
    [[nodiscard]] bool watchdog_running() const noexcept { return watchdog_ != nullptr; }
    // The first frame was rendered: the allowance falls to VR_HANG_TIMEOUT_MS
    // (once; nothing without a watchdog or without first_frame_allowance).
    void mark_first_rendered() noexcept;
    [[nodiscard]] bool first_rendered() const noexcept { return first_rendered_.load(); }
    // The OpenXR session's signals (not for the proxy).
    void connect_signals(const godot::Callable& stopping, const godot::Callable& exiting, const godot::Callable& loss,
                         const godot::Callable& focussed, const godot::Callable& visible);
    // use_xr off, the interface uninitialised (the proxy also removed).
    void end(godot::Viewport* viewport);
    // At exit: the interface uninitialised and released (no other change).
    void drop();

    [[nodiscard]] bool proxy() const noexcept { return proxy_; }
    [[nodiscard]] int hz() const noexcept { return hz_; }
    [[nodiscard]] const std::array<int, 2>& eye() const noexcept { return eye_; }
    [[nodiscard]] const std::string& runtime() const noexcept { return runtime_; }
    [[nodiscard]] const godot::Ref<godot::XRInterface>& iface() const noexcept { return iface_; }
    [[nodiscard]] godot::XROrigin3D* origin() const noexcept { return origin_; }
    [[nodiscard]] godot::XRCamera3D* head() const noexcept { return head_; }
    [[nodiscard]] godot::XRController3D* left() const noexcept { return left_; }
    [[nodiscard]] godot::XRController3D* right() const noexcept { return right_; }

private:
    const char* who_;
    bool proxy_ = false;
    int hz_ = 0;
    std::array<int, 2> eye_{};
    std::string runtime_ = "none";
    godot::Ref<godot::XRInterface> iface_;
    std::unique_ptr<terrain::PerfWatchdog> watchdog_;
    bool first_frame_allowance_ = false;
    std::atomic<bool> first_rendered_{false};
    godot::XROrigin3D* origin_ = nullptr;
    godot::XRCamera3D* head_ = nullptr;
    godot::XRController3D* left_ = nullptr;
    godot::XRController3D* right_ = nullptr;
};

}  // namespace unmapped
