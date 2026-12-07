#pragma once

// V3D-10 7.3 route A: an XR interface in C++ that reports the two eye views
// of stereo_proxy.hpp, so that a viewport with use_xr draws them through
// Godot's multiview path as an HMD would (one cull and one shadow pass for
// both eyes). No OpenXR: the head pose is set by the preview each frame from
// its camera, and _post_draw_viewport blits both eyes side by side into the
// window, scaled to fit. V3D-11 replaces this interface with OpenXR's.

#include <godot_cpp/classes/xr_interface_extension.hpp>

#include "terrain/perf.hpp"
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace unmapped {

class StereoProxyInterface : public godot::XRInterfaceExtension {
    GDCLASS(StereoProxyInterface, godot::XRInterfaceExtension)

public:
    static constexpr const char* NAME = "unmapped_stereo_proxy";

    void set_eye_size(int width, int height) {
        eye_w_ = width;
        eye_h_ = height;
    }
    [[nodiscard]] int eye_width() const noexcept { return eye_w_; }
    [[nodiscard]] int eye_height() const noexcept { return eye_h_; }
    // The head pose (the preview camera's global transform).
    void set_head(const godot::Transform3D& head) { head_ = head; }
    [[nodiscard]] const godot::Transform3D& head() const noexcept { return head_; }
    [[nodiscard]] int blits() const noexcept { return blits_; }

    godot::StringName _get_name() const override;
    uint32_t _get_capabilities() const override;
    bool _is_initialized() const override;
    bool _initialize() override;
    void _uninitialize() override;
    godot::Vector2 _get_render_target_size() override;
    uint32_t _get_view_count() override;
    godot::Transform3D _get_camera_transform() override;
    godot::Transform3D _get_transform_for_view(uint32_t view, const godot::Transform3D& origin) override;
    godot::PackedFloat64Array _get_projection_for_view(uint32_t view, double aspect, double z_near, double z_far) override;
    godot::XRInterface::TrackingStatus _get_tracking_status() const override;
    void _post_draw_viewport(const godot::RID& render_target, const godot::Rect2& screen_rect) override;

protected:
    static void _bind_methods() {}

private:
    int eye_w_ = terrain::STEREO_DEFAULT_WIDTH;
    int eye_h_ = terrain::STEREO_DEFAULT_HEIGHT;
    bool initialized_ = false;
    godot::Transform3D head_;
    int blits_ = 0;
};

// A proxy interface of that eye size, added to the XR server and initialised
// (null when the server refuses it). Shared by the preview's --stereo-proxy
// and the VR session's UNMAPPED_VR_PROXY_TEST.
[[nodiscard]] godot::Ref<StereoProxyInterface> make_stereo_proxy(int eye_w, int eye_h);

}  // namespace unmapped
