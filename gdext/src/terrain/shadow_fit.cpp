#include "terrain/shadow_fit.hpp"

#include <cmath>

namespace unmapped::terrain {

namespace {

double dot(const Vec3d& a, const Vec3d& b) noexcept { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

Vec3d cross(const Vec3d& a, const Vec3d& b) noexcept {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

Vec3d normalized(const Vec3d& a) noexcept {
    const double l = std::sqrt(dot(a, a));
    return l > 0.0 ? Vec3d{a[0] / l, a[1] / l, a[2] / l} : a;
}

using Vec3f = std::array<float, 3>;

Vec3f to_f(const Vec3d& a) noexcept { return {static_cast<float>(a[0]), static_cast<float>(a[1]), static_cast<float>(a[2])}; }

// Godot's Vector3::dot in real_t (float): (x*x + y*y) + z*z.
float dotf(const Vec3f& a, const Vec3f& b) noexcept {
    const float xy = a[0] * b[0] + a[1] * b[1];
    return xy + a[2] * b[2];
}

// Math::snapped(v, step) = floor(v / step + 0.5) * step.
float snapped(float v, float step) noexcept { return std::floor(v / step + 0.5f) * step; }

double wrap_half(double v) noexcept { return std::abs(v - std::floor(v + 0.5)); }

}  // namespace

double shadow_roll_for(const Vec3d& x_axis, const Vec3d& y_axis, const Vec3d& head) noexcept {
    // y' = -sin(r) x + cos(r) y; y' . head = 0 when tan(r) = (y . head) / (x . head).
    return std::atan2(dot(y_axis, head), dot(x_axis, head));
}

double shadow_roll_next(const Vec3d& x_axis, const Vec3d& y_axis, const Vec3d& head, bool has_current, double current, double hold_m) noexcept {
    if (has_current) {
        const double yh = -std::sin(current) * dot(x_axis, head) + std::cos(current) * dot(y_axis, head);
        if (std::abs(yh) <= hold_m) {
            return current;
        }
    }
    return shadow_roll_for(x_axis, y_axis, head);
}

LightAxes light_axes(const Vec3d& dir) noexcept {
    LightAxes a;
    a.z = normalized(Vec3d{-dir[0], -dir[1], -dir[2]});
    Vec3d up{0.0, 1.0, 0.0};
    if (std::abs(a.z[1]) > 0.999) {
        up = Vec3d{0.0, 0.0, 1.0};
    }
    a.x = normalized(cross(up, a.z));
    a.y = cross(a.z, a.x);
    return a;
}

LightAxes rolled(const LightAxes& a, double roll) noexcept {
    const double c = std::cos(roll);
    const double s = std::sin(roll);
    LightAxes r = a;
    for (int k = 0; k < 3; ++k) {
        r.x[static_cast<std::size_t>(k)] = c * a.x[static_cast<std::size_t>(k)] + s * a.y[static_cast<std::size_t>(k)];
        r.y[static_cast<std::size_t>(k)] = -s * a.x[static_cast<std::size_t>(k)] + c * a.y[static_cast<std::size_t>(k)];
    }
    return r;
}

ShadowGrid godot_split_fit(const Vec3d& eye, double heading_deg, double pitch_deg, double fov_deg, double near_m, double far_m,
                           const Vec3d& x_axis, const Vec3d& y_axis, int atlas) noexcept {
    constexpr double DEG = 3.14159265358979323846 / 180.0;
    const double h = heading_deg * DEG;
    const double p = pitch_deg * DEG;
    const Vec3d fwd{std::sin(h) * std::cos(p), std::sin(p), -std::cos(h) * std::cos(p)};
    const Vec3d right{std::cos(h), 0.0, std::sin(h)};
    const Vec3d up = cross(right, fwd);
    // The camera's basis in float, its columns x = right, y = up, z = -forward.
    const Vec3f cx = to_f(right);
    const Vec3f cy = to_f(up);
    const Vec3f cz = to_f(Vec3d{-fwd[0], -fwd[1], -fwd[2]});
    const Vec3f origin = to_f(eye);
    const double t = std::tan(fov_deg * DEG * 0.5);
    std::array<Vec3f, 8> ends{};
    std::size_t n = 0;
    for (const double d : {near_m, far_m}) {
        for (const double a : {-1.0, 1.0}) {
            for (const double b : {-1.0, 1.0}) {
                const Vec3f local = to_f(Vec3d{a * d * t, b * d * t, -d});
                Vec3f w{};
                for (std::size_t k = 0; k < 3; ++k) {
                    // Transform3D::xform: basis.xform(v) + origin, in float.
                    const float rot = (cx[k] * local[0] + cy[k] * local[1]) + cz[k] * local[2];
                    w[k] = rot + origin[k];
                }
                ends[n++] = w;
            }
        }
    }
    Vec3f centre{0.0f, 0.0f, 0.0f};
    for (const Vec3f& e : ends) {
        for (std::size_t k = 0; k < 3; ++k) {
            centre[k] += e[k];
        }
    }
    for (std::size_t k = 0; k < 3; ++k) {
        centre[k] /= 8.0f;
    }
    float radius = 0.0f;
    for (const Vec3f& e : ends) {
        const Vec3f dv{centre[0] - e[0], centre[1] - e[1], centre[2] - e[2]};
        const float d = std::sqrt(dotf(dv, dv));
        if (d > radius) {
            radius = d;
        }
    }
    const auto ts = static_cast<float>(atlas);
    radius *= ts / (ts - 2.0f);
    const float unit = radius * 4.0f / ts;
    const Vec3f xf = to_f(x_axis);
    const Vec3f yf = to_f(y_axis);
    const float xc = dotf(xf, centre);
    const float yc = dotf(yf, centre);
    ShadowGrid g;
    g.x_min = snapped(xc - radius, unit);
    g.y_min = snapped(yc - radius, unit);
    g.texel_x = (snapped(xc + radius, unit) - g.x_min) / ts;
    g.texel_y = (snapped(yc + radius, unit) - g.y_min) / (ts * 0.5f);
    return g;
}

std::array<double, 2> shadow_grid_move(const ShadowGrid& a, const ShadowGrid& b, const Vec3d& x_axis, const Vec3d& y_axis, const Vec3d& p) noexcept {
    const double px = dot(x_axis, p);
    const double py = dot(y_axis, p);
    const double ax = (px - static_cast<double>(a.x_min)) / static_cast<double>(a.texel_x);
    const double bx = (px - static_cast<double>(b.x_min)) / static_cast<double>(b.texel_x);
    const double ay = (py - static_cast<double>(a.y_min)) / static_cast<double>(a.texel_y);
    const double by = (py - static_cast<double>(b.y_min)) / static_cast<double>(b.texel_y);
    return {wrap_half(bx - ax), wrap_half(by - ay)};
}

}  // namespace unmapped::terrain
