#pragma once

// V3D-10 7: the stereo proxy's eyes, as plain C++ (no Godot types). The
// Godot side is StereoProxyInterface (stereo_proxy_interface.hpp), an
// XRInterfaceExtension that reports these two views (route A of 7.3).
//
// Head space: +X right, +Y up, -Z forward (Godot's camera). The head pose is
// the preview camera's; the eyes sit +-31.5 mm along its right axis with
// parallel view directions. Every distance rule (the LOD dither's
// unmapped_camera, the near tier, the cover) stays at the head centre, the
// camera itself, so both eyes pick the same LOD per instance.

#include <array>

namespace unmapped::terrain {

inline constexpr double STEREO_IPD_M = 0.063;
inline constexpr double STEREO_FOV_H_DEG = 104.0;
inline constexpr double STEREO_FOV_V_DEG = 98.0;
inline constexpr double STEREO_OUTER_EXTRA_DEG = 8.0;  // the outer side's half angle is 8 degrees larger
inline constexpr int STEREO_VIEWS = 2;
inline constexpr double STEREO_REFRESH_HZ = 90.0;

// Tangents of the half angles at unit distance: left and bottom negative.
struct EyeFrustum {
    double left = 0.0;
    double right = 0.0;
    double bottom = 0.0;
    double top = 0.0;
};

// eye 0 the left eye, 1 the right. Horizontal 104 degrees as 56 outer + 48
// inner; vertical 49 up and down.
[[nodiscard]] EyeFrustum eye_frustum(int eye) noexcept;
// The eye's position in head space (metres).
[[nodiscard]] std::array<double, 3> eye_offset(int eye) noexcept;
// The mid-point of the two eyes in head space: the head centre (0, 0, 0).
[[nodiscard]] std::array<double, 3> head_centre() noexcept;
// The eye's projection as Godot's Projection::set_frustum(left, right,
// bottom, top, near, far) builds it, column-major, 16 values (the layout
// XRInterfaceExtension::_get_projection_for_view returns).
[[nodiscard]] std::array<double, 16> eye_projection(int eye, double z_near, double z_far) noexcept;

// Where the two eye views go in a window of w x h: side by side, each
// scaled to fit, centred. {x, y, width, height} per eye.
[[nodiscard]] std::array<std::array<int, 4>, 2> stereo_blit_rects(int window_w, int window_h, int eye_w, int eye_h) noexcept;

}  // namespace unmapped::terrain
