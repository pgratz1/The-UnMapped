// V3D-11 the VR viewer's movement core and options (vr_move.hpp).

#include "terrain/vr_move.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>

namespace unmapped::terrain {

namespace {

constexpr double DEG = std::numbers::pi / 180.0;

double length2(double x, double z) noexcept { return std::sqrt(x * x + z * z); }

double wrap_angle(double a) noexcept {
    // Into (-pi, pi].
    a = std::fmod(a, 2.0 * std::numbers::pi);
    if (a <= -std::numbers::pi) {
        a += 2.0 * std::numbers::pi;
    } else if (a > std::numbers::pi) {
        a -= 2.0 * std::numbers::pi;
    }
    return a;
}

}  // namespace

VrStick shape_stick(VrStick s) noexcept {
    const double m = std::sqrt(s.x * s.x + s.y * s.y);
    if (!(m > VR_DEADZONE)) {
        return {};
    }
    const double k = std::min(1.0, (m - VR_DEADZONE) / (1.0 - VR_DEADZONE)) / m;
    return {s.x * k, s.y * k};
}

VrVec3 origin_direction(const VrOrigin& o, const VrVec3& v) noexcept {
    // Rotation about +Y by yaw: x' = x cos + z sin, z' = -x sin + z cos.
    const double c = std::cos(o.yaw);
    const double s = std::sin(o.yaw);
    return {v.x * c + v.z * s, v.y, -v.x * s + v.z * c};
}

VrVec3 origin_point(const VrOrigin& o, const VrVec3& p) noexcept {
    const VrVec3 r = origin_direction(o, p);
    return {o.x + r.x, o.y + r.y, o.z + r.z};
}

VrVec3 walk_direction(const VrVec3& forward, const VrVec3& up) noexcept {
    double x = forward.x;
    double z = forward.z;
    if (length2(x, z) < VR_DIRECTION_MIN) {
        // Looking nearly straight down: the head's up axis points the way
        // the face is turned; looking up, its opposite does.
        const double sign = forward.y < 0.0 ? 1.0 : -1.0;
        x = sign * up.x;
        z = sign * up.z;
    }
    const double len = length2(x, z);
    if (!(len > 1e-9)) {
        return {0.0, 0.0, -1.0};
    }
    return {x / len, 0.0, z / len};
}

VrVec3 walk_right(const VrVec3& f) noexcept { return {-f.z, 0.0, f.x}; }

void turn_about(VrOrigin& o, const VrVec3& h, double angle) noexcept {
    // origin = T(h) R(angle) T(-h) origin.
    const VrOrigin r{0.0, 0.0, 0.0, angle};
    const VrVec3 d = origin_direction(r, {o.x - h.x, 0.0, o.z - h.z});
    o.x = h.x + d.x;
    o.z = h.z + d.z;
    o.yaw = wrap_angle(o.yaw + angle);
}

double follow_ground(double y, double g, double dt) noexcept {
    y += (g - y) * (1.0 - std::exp(-dt / VR_GROUND_TAU));
    if (g - y > VR_GROUND_MAX_BELOW) {
        y = g - VR_GROUND_MAX_BELOW;
    }
    return y;
}

double foot_height(const VrConfig& cfg, double ground, double head_y) noexcept {
    return cfg.eye ? ground + *cfg.eye - head_y : ground + cfg.lift;
}

VrState vr_start_state(const VrStart& start, const VrPose& head, const VrGround& ground, const VrConfig& cfg) {
    VrState s;
    s.origin.yaw = wrap_angle(-start.heading_deg * DEG);
    const VrVec3 h = origin_direction(s.origin, {head.position.x, 0.0, head.position.z});
    s.origin.x = start.x - h.x;
    s.origin.z = start.z - h.z;
    const double g = ground(start.x, start.z);
    switch (start.kind) {
        case VrStart::Kind::foot:
            s.origin.y = foot_height(cfg, g, head.position.y);
            break;
        case VrStart::Kind::above:
            s.origin.y = g + start.value;
            s.fly = true;
            break;
        case VrStart::Kind::alt:
            s.origin.y = std::max(start.value, g);
            s.fly = true;
            break;
    }
    return s;
}

VrEvents vr_step(VrState& state, const VrInput& in, double dt, const VrGround& ground, const VrConfig& cfg, const VrStart& start) {
    VrEvents ev;
    dt = std::clamp(dt, 0.0, VR_DT_MAX);
    VrOrigin& o = state.origin;
    if (in.focused) {
        if (in.b && !state.b_was) {
            const bool a_was = state.a_was;
            state = vr_start_state(start, in.head, ground, cfg);
            state.a_was = a_was;
            ev.back_to_start = true;
        }
        if (in.a && !state.a_was) {
            if (state.fly) {
                state.fly = false;
                const VrVec3 h = origin_point(o, in.head.position);
                o.y = foot_height(cfg, ground(h.x, h.z), in.head.position.y);  // a cut, not a fall
                ev.fly_left = true;
            } else {
                state.fly = true;  // keeps the current height
                ev.fly_entered = true;
            }
        }
        // Snap turn with hysteresis, about the head.
        const double rx = in.right.x;
        if (state.snap_armed && std::abs(rx) > VR_SNAP_ON) {
            const double angle = (rx > 0.0 ? -VR_SNAP_DEG : VR_SNAP_DEG) * DEG;
            turn_about(o, origin_point(o, in.head.position), angle);
            state.snap_armed = false;
            ev.turns = rx > 0.0 ? -1 : 1;
        } else if (!state.snap_armed && std::abs(rx) < VR_SNAP_OFF) {
            state.snap_armed = true;
        }
        // Walk or fly: constant velocity, the speed following the stick at once.
        const VrStick s = shape_stick(in.left);
        const VrPose& pose = cfg.move == VrMoveMode::hand ? in.hand : in.head;
        const VrVec3 f = walk_direction(origin_direction(o, pose.forward), origin_direction(o, pose.up));
        const VrVec3 r = walk_right(f);
        const bool fast = in.grip > VR_GRIP_HELD;
        const double speed = state.fly ? (fast ? VR_FLY_FAST_MPS : VR_FLY_MPS) : (fast ? VR_RUN_MPS : VR_WALK_MPS);
        o.x += (s.y * f.x + s.x * r.x) * speed * dt;
        o.z += (s.y * f.z + s.x * r.z) * speed * dt;
        o.x = std::clamp(o.x, -cfg.bound, cfg.bound);
        o.z = std::clamp(o.z, -cfg.bound, cfg.bound);
        if (state.fly) {
            const VrStick up = shape_stick(in.right);
            o.y += up.y * (fast ? VR_FLY_UP_FAST_MPS : VR_FLY_UP_MPS) * dt;
        }
    }
    state.a_was = in.a;
    state.b_was = in.b;
    // The height follows the ground under the head (also when the player
    // walks in the room without the sticks).
    const VrVec3 h = origin_point(o, in.head.position);
    const double foot = foot_height(cfg, ground(h.x, h.z), in.head.position.y);
    if (state.fly) {
        o.y = std::clamp(o.y, foot, foot + VR_FLY_MAX_ABOVE);
    } else if (!ev.back_to_start && !ev.fly_left) {
        o.y = follow_ground(o.y, foot, dt);
    }
    return ev;
}

// --- 6. Options ---------------------------------------------------------------------------------

namespace {

bool is_number(const std::string& t, double& out) {
    if (t.empty()) {
        return false;
    }
    char* end = nullptr;
    out = std::strtod(t.c_str(), &end);
    return end != nullptr && *end == '\0' && std::isfinite(out);
}

bool starts_with_digit(const std::string& t) { return !t.empty() && t[0] >= '0' && t[0] <= '9'; }

}  // namespace

VrOptions parse_vr_options(const std::vector<std::string>& args) {
    VrOptions o;
    for (const std::string& a : args) {
        if (a == "--vr") {
            o.vr = true;
        }
    }
    bool quality_given = false;
    bool hud_off_given = false;
    std::vector<std::string> refused;  // as found, printed in VR_REFUSED's order
    const std::size_t n = args.size();
    for (std::size_t i = 0; i < n; ++i) {
        const std::string& a = args[i];
        const bool has_one = i + 1 < n;
        const std::string next = has_one ? args[i + 1] : std::string();
        if (a == "--vr") {
            continue;
        }
        if (a == "--vr-shot-dir") {
            if (has_one) {
                ++i;
            }
            if (!o.vr) {
                o.lines.push_back(a + " needs --vr");
            } else if (next.empty()) {
                o.lines.push_back("--vr-shot-dir needs a directory");
            } else {
                o.shot_dir = next;
            }
            continue;
        }
        if (a == "--vr-move" || a == "--vr-lift" || a == "--vr-eye" || a == "--vr-test-frames") {
            if (has_one) {
                ++i;
            }
            if (!o.vr) {
                o.lines.push_back(a + " needs --vr");
                continue;
            }
            double v = 0.0;
            if (a == "--vr-move") {
                if (next == "head" || next == "hand") {
                    o.config.move = next == "hand" ? VrMoveMode::hand : VrMoveMode::head;
                } else {
                    o.lines.push_back("--vr-move " + next + ": head or hand");
                }
            } else if (a == "--vr-lift") {
                if (is_number(next, v) && v >= 0.0 && v <= VR_LIFT_MAX) {
                    o.config.lift = v;
                } else {
                    o.lines.push_back("--vr-lift " + next + ": 0 to 2");
                }
            } else if (a == "--vr-eye") {
                if (is_number(next, v) && v >= VR_EYE_MIN && v <= VR_EYE_MAX) {
                    o.config.eye = v;
                } else {
                    o.lines.push_back("--vr-eye " + next + ": 1.0 to 2.2");
                }
            } else {
                if (is_number(next, v) && v >= 1.0 && v <= 100000.0 && v == std::floor(v)) {
                    o.test_frames = static_cast<int>(v);
                } else {
                    o.lines.push_back("--vr-test-frames " + next + ": a whole number from 1 to 100000");
                }
            }
            continue;
        }
        if (o.vr) {
            // 6.2: refused options leave with their values.
            std::size_t values = 0;
            std::string name = a;
            if (a == "--stereo-proxy") {
                values = has_one && starts_with_digit(next) ? 1 : 0;
            } else if (a == "--perf" || a == "--perf-frames" || a == "--screenshot" || a == "--check" || a == "--gpu-view" ||
                       a == "--pitch") {
                values = has_one ? 1 : 0;
            } else if (a == "--shot-sequence" || a == "--picture-diff") {
                values = std::min<std::size_t>(2, n - 1 - i);
            } else if (a == "--bench") {
                values = 0;
            } else if (a == "--hud" && next == "on") {
                values = 1;
                name = "--hud on";
            } else {
                name.clear();
            }
            if (!name.empty()) {
                refused.push_back(name);
                i += values;
                continue;
            }
            if (a == "--quality") {
                quality_given = true;
                if (next == "flat") {
                    o.quality_flat = true;
                }
            } else if (a == "--hud" && next == "off") {
                hud_off_given = true;
            }
        }
        o.args.push_back(a);
    }
    if (o.vr) {
        for (const char* r : VR_REFUSED) {
            if (std::find(refused.begin(), refused.end(), std::string(r)) != refused.end()) {
                o.lines.push_back(std::string(r) + " cannot be combined with --vr");
            }
        }
        if (o.quality_flat) {
            o.lines.push_back("vr: quality flat by option");
        }
        if (!quality_given) {
            o.args.emplace_back("--quality");
            o.args.emplace_back("vr");
        }
        if (!hud_off_given) {
            o.args.emplace_back("--hud");
            o.args.emplace_back("off");
        }
    }
    return o;
}

bool vr_shot_press(VrShotGate& gate, bool held, double now_s) noexcept {
    const bool edge = held && !gate.was;
    gate.was = held;
    if (!edge || now_s - gate.last_s < VR_SHOT_MIN_SECONDS) {
        return false;
    }
    gate.last_s = now_s;
    return true;
}

std::string vr_shot_file_name(int year, int month, int day, int hour, int minute, int second, int nn) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%04d%02d%02d-%02d%02d%02d-%02d.png", year, month, day, hour, minute, second, nn);
    return buf;
}

int vr_shot_height(int eye_w, int eye_h) noexcept {
    if (eye_w <= 0 || eye_h <= 0) {
        return 720;
    }
    const long long h = (static_cast<long long>(VR_SHOT_WIDTH) * eye_h + eye_w / 2) / eye_w;
    return static_cast<int>(std::clamp<long long>(h + (h & 1), 2, 4096));
}

double vr_heading_deg(const VrVec3& f) noexcept {
    if (std::abs(f.x) < 1e-12 && std::abs(f.z) < 1e-12) {
        return 0.0;
    }
    double h = std::atan2(f.x, -f.z) / DEG;
    if (h < 0.0) {
        h += 360.0;
    }
    return h >= 360.0 ? h - 360.0 : h;
}

double vr_pitch_deg(const VrVec3& f) noexcept {
    const double len = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
    if (!(len > 0.0)) {
        return 0.0;
    }
    return std::asin(std::clamp(f.y / len, -1.0, 1.0)) / DEG;
}

std::string vr_shot_line(const std::string& file, const VrShotPlace& p) {
    // Whole degrees; heading 360 after rounding is 0.
    long heading = std::lround(vr_heading_deg(p.forward));
    if (heading >= 360) {
        heading -= 360;
    }
    const long pitch = std::lround(vr_pitch_deg(p.forward));
    char buf[512];
    std::snprintf(buf, sizeof buf,
                  "vr: shot %s: head %.1f %.1f %.1f m, cell %d %d, heading %ld, pitch %ld; return with --at %d %d --heading %ld --above %.1f "
                  "(flat: also --pitch %ld)",
                  file.c_str(), p.head.x, p.head.y, p.head.z, p.cell_x, p.cell_y, heading, pitch, p.cell_x, p.cell_y, heading,
                  std::max(p.above, 0.0), pitch);
    return buf;
}

}  // namespace unmapped::terrain
