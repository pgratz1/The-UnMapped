#include "terrain/stereo_proxy_interface.hpp"

#include <array>

#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/variant/rect2i.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/stereo_proxy.hpp"

namespace unmapped {

godot::Ref<StereoProxyInterface> make_stereo_proxy(int eye_w, int eye_h) {
    godot::Ref<StereoProxyInterface> iface;
    iface.instantiate();
    iface->set_eye_size(eye_w, eye_h);
    godot::XRServer* xr = godot::XRServer::get_singleton();
    if (xr == nullptr) {
        return {};
    }
    xr->add_interface(iface);
    if (!iface->initialize()) {
        xr->remove_interface(iface);
        return {};
    }
    return iface;
}

godot::StringName StereoProxyInterface::_get_name() const { return NAME; }

uint32_t StereoProxyInterface::_get_capabilities() const {
    return static_cast<uint32_t>(godot::XRInterface::XR_STEREO) | static_cast<uint32_t>(godot::XRInterface::XR_VR);
}

bool StereoProxyInterface::_is_initialized() const { return initialized_; }

bool StereoProxyInterface::_initialize() {
    initialized_ = true;
    return true;
}

void StereoProxyInterface::_uninitialize() { initialized_ = false; }

godot::Vector2 StereoProxyInterface::_get_render_target_size() {
    return godot::Vector2(static_cast<float>(eye_w_), static_cast<float>(eye_h_));
}

uint32_t StereoProxyInterface::_get_view_count() { return terrain::STEREO_VIEWS; }

godot::Transform3D StereoProxyInterface::_get_camera_transform() { return head_; }

godot::Transform3D StereoProxyInterface::_get_transform_for_view(uint32_t view, const godot::Transform3D& /*origin*/) {
    // No XROrigin3D: the head pose is already in world space.
    const std::array<double, 3> o = terrain::eye_offset(view == 0 ? 0 : 1);
    godot::Transform3D t = head_;
    t.origin += head_.basis.xform(godot::Vector3(static_cast<float>(o[0]), static_cast<float>(o[1]), static_cast<float>(o[2])));
    return t;
}

godot::PackedFloat64Array StereoProxyInterface::_get_projection_for_view(uint32_t view, double /*aspect*/, double z_near,
                                                                        double z_far) {
    const std::array<double, 16> m = terrain::eye_projection(view == 0 ? 0 : 1, z_near, z_far);
    godot::PackedFloat64Array out;
    out.resize(16);
    for (int64_t i = 0; i < 16; ++i) {
        out.set(i, m[static_cast<std::size_t>(i)]);
    }
    return out;
}

godot::XRInterface::TrackingStatus StereoProxyInterface::_get_tracking_status() const {
    return godot::XRInterface::XR_NORMAL_TRACKING;
}

void StereoProxyInterface::_post_draw_viewport(const godot::RID& render_target, const godot::Rect2& screen_rect) {
    // 7.1: both views side by side in the window, scaled down to fit.
    const auto rects = terrain::stereo_blit_rects(static_cast<int>(screen_rect.size.x), static_cast<int>(screen_rect.size.y), eye_w_, eye_h_);
    for (uint32_t eye = 0; eye < 2; ++eye) {
        const auto& r = rects[eye];
        add_blit(render_target, godot::Rect2(0.0f, 0.0f, 1.0f, 1.0f), godot::Rect2i(r[0], r[1], r[2], r[3]), true, eye, false,
                 godot::Vector2(), 0.0, 0.0, 1.0, 1.0);
    }
    ++blits_;
}

}  // namespace unmapped
