#include "terrain/stereo_proxy.hpp"

#include <algorithm>
#include <cmath>

namespace unmapped::terrain {

namespace {

constexpr double PI = 3.14159265358979323846;

double tan_deg(double deg) { return std::tan(deg * PI / 180.0); }

}  // namespace

EyeFrustum eye_frustum(int eye) noexcept {
    const double inner = tan_deg((STEREO_FOV_H_DEG - STEREO_OUTER_EXTRA_DEG) / 2.0);  // 48 degrees
    const double outer = tan_deg((STEREO_FOV_H_DEG + STEREO_OUTER_EXTRA_DEG) / 2.0);  // 56 degrees
    const double v = tan_deg(STEREO_FOV_V_DEG / 2.0);
    EyeFrustum f;
    f.left = eye == 0 ? -outer : -inner;
    f.right = eye == 0 ? inner : outer;
    f.bottom = -v;
    f.top = v;
    return f;
}

std::array<double, 3> eye_offset(int eye) noexcept {
    return {eye == 0 ? -STEREO_IPD_M / 2.0 : STEREO_IPD_M / 2.0, 0.0, 0.0};
}

std::array<double, 3> head_centre() noexcept {
    const std::array<double, 3> l = eye_offset(0);
    const std::array<double, 3> r = eye_offset(1);
    return {(l[0] + r[0]) / 2.0, (l[1] + r[1]) / 2.0, (l[2] + r[2]) / 2.0};
}

std::array<double, 16> eye_projection(int eye, double z_near, double z_far) noexcept {
    const EyeFrustum f = eye_frustum(eye);
    const double l = f.left * z_near;
    const double r = f.right * z_near;
    const double b = f.bottom * z_near;
    const double t = f.top * z_near;
    std::array<double, 16> m{};
    m[0] = 2.0 * z_near / (r - l);
    m[5] = 2.0 * z_near / (t - b);
    m[8] = (r + l) / (r - l);
    m[9] = (t + b) / (t - b);
    m[10] = -(z_far + z_near) / (z_far - z_near);
    m[11] = -1.0;
    m[14] = -2.0 * z_far * z_near / (z_far - z_near);
    return m;
}

std::array<std::array<int, 4>, 2> stereo_blit_rects(int window_w, int window_h, int eye_w, int eye_h) noexcept {
    const double s = std::min(static_cast<double>(window_w) / (2.0 * eye_w), static_cast<double>(window_h) / eye_h);
    const int w = static_cast<int>(std::floor(eye_w * s));
    const int h = static_cast<int>(std::floor(eye_h * s));
    const int x0 = (window_w - 2 * w) / 2;
    const int y0 = (window_h - h) / 2;
    return {{{x0, y0, w, h}, {x0 + w, y0, w, h}}};
}

}  // namespace unmapped::terrain
