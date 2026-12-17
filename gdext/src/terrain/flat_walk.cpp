#include "terrain/flat_walk.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace unmapped::terrain {

namespace {

constexpr double DEG = 3.14159265358979323846 / 180.0;

double k_of(double dt, double tau) { return 1.0 - std::exp(-dt / tau); }

double support_at(const WalkWorld& w, double x, double z) { return w.collide.support ? w.collide.support(x, z) : 0.0; }

// 6: the filter starts at the feet (a placement, a jump, a fall, a mode change).
void reset_view(WalkState& s) {
    s.s1 = s.f;
    s.s2 = s.f;
}

void look(WalkState& s, const WalkInput& in, double frame_dt) {
    const WalkKeys& k = in.keys;
    const double yaw = in.yaw_deg + static_cast<double>((k.right ? 1 : 0) - (k.left ? 1 : 0)) * WALK_ARROW_YAW_DEG_PER_S * frame_dt;
    const double pitch = in.pitch_deg + static_cast<double>((k.up ? 1 : 0) - (k.down ? 1 : 0)) * WALK_ARROW_PITCH_DEG_PER_S * frame_dt;
    double h = std::fmod(s.heading_deg + yaw, 360.0);
    if (h < 0.0) {
        h += 360.0;
    }
    if (h >= 360.0) {
        h -= 360.0;
    }
    s.heading_deg = h;
    s.pitch_deg = std::clamp(s.pitch_deg + pitch, -89.0, 89.0);
}

void to_walk(WalkState& s, bool on_ground) {
    s.mode = WalkMode::walk;
    s.on_ground = on_ground;
    s.vy = 0.0;
    // Fly's speed is not carried on foot.
    const double v = std::hypot(s.vx, s.vz);
    if (v > SPRINT_MPS) {
        s.vx *= SPRINT_MPS / v;
        s.vz *= SPRINT_MPS / v;
    }
    reset_view(s);
}

void fly_move(WalkState& s, const WalkInput& in, double dt, const WalkWorld& w, WalkEvents& ev) {
    const WalkKeys& k = in.keys;
    const WalkWish wish = walk_wish(k, WalkMode::fly);
    const WalkVec2 dir = wish_direction(s.heading_deg, wish.forward, wish.right);
    const double v = fly_speed(s, k.ctrl || s.latch);
    s.vx = dir.x * v;
    s.vz = dir.z * v;
    s.vy = static_cast<double>(wish.up) * v;
    const double x0 = s.x, z0 = s.z;
    s.x = std::clamp(s.x + s.vx * dt, -w.bound, w.bound);
    s.z = std::clamp(s.z + s.vz * dt, -w.bound, w.bound);
    ev.moved = std::hypot(s.x - x0, s.z - z0);
    const double sup = support_at(w, s.x, s.z);
    s.f = std::clamp(s.f + s.vy * dt, sup, std::max(sup, WALK_MAX_ALTITUDE - EYE_M));
    s.on_ground = false;
    if ((k.shift || k.q) && s.f <= sup) {
        // Minecraft: flying down onto the ground with Shift held lands.
        to_walk(s, true);
        ev.mode_changed = true;
    }
    s.s1 = s.s2 = s.f;
    s.e = EYE_M;
    s.camera_y = s.f + EYE_M;
}

void walk_move(WalkState& s, const WalkInput& in, double dt, const WalkWorld& w, WalkEvents& ev) {
    const WalkKeys& k = in.keys;
    // 3. Wish and the horizontal velocity's lag.
    const WalkWish wish = walk_wish(k, WalkMode::walk);
    const WalkVec2 dir = wish_direction(s.heading_deg, wish.forward, wish.right);
    const double speed = walk_speed(s, k);
    const double tx = dir.x * speed, tz = dir.z * speed;
    const double decay = std::exp(-dt / (s.on_ground ? H_TAU_GROUND : H_TAU_AIR));
    s.vx = tx + (s.vx - tx) * decay;
    s.vz = tz + (s.vz - tz) * decay;
    // 4. The horizontal move in substeps through resolve.
    const double dx = s.vx * dt, dz = s.vz * dt;
    const double len = std::hypot(dx, dz);
    const int n = len > 0.0 ? static_cast<int>(std::ceil(len / SUBSTEP_M)) : 0;
    const double x0 = s.x, z0 = s.z;
    for (int i = 0; i < n; ++i) {
        const WalkVec2 p{s.x, s.z};
        const WalkVec2 q{s.x + dx / n, s.z + dz / n};
        const ResolveResult r = resolve(w.collide, p, q, s.f);
        s.x = r.p.x;
        s.z = r.p.z;
        ev.escaped = ev.escaped || r.escaped;
        if (r.shortened && s.latch) {
            s.latch = false;
            ev.latch_ended = true;
        }
    }
    // 7. The map's bound.
    s.x = std::clamp(s.x, -w.bound, w.bound);
    s.z = std::clamp(s.z, -w.bound, w.bound);
    const double moved = std::hypot(s.x - x0, s.z - z0);
    ev.moved = moved;
    // 5. Vertical.
    const double sup = support_at(w, s.x, s.z);
    if (!s.on_ground) {
        const double vy1 = std::max(s.vy - GRAVITY * dt, -FALL_MAX_MPS);
        s.f += 0.5 * (s.vy + vy1) * dt;  // exact for constant gravity
        s.vy = vy1;
        if (s.f <= sup) {
            s.f = sup;
            s.vy = 0.0;
            s.on_ground = true;
        }
    } else if (sup >= s.f) {
        s.f = sup;  // step-up (resolve kept the rise within STEP_UP_M)
    } else if (s.f - sup <= STICK_DROP_M + STICK_SLOPE * moved) {
        s.f = sup;  // ground sticking
    } else {
        s.on_ground = false;  // a fall
        s.vy = 0.0;
    }
    // 6. The view.
    const double kv = k_of(dt, VIEW_TAU);
    if (s.on_ground) {
        s.s1 += (s.f - s.s1) * kv;
        s.s2 += (s.s1 - s.s2) * kv;
        s.s2 = std::clamp(s.s2, s.f - VIEW_MAX_BELOW, s.f + VIEW_MAX_ABOVE);
    } else {
        // Airborne the view follows the feet as they are; the lag it had at
        // take-off fades with VIEW_TAU (as built: a cut to the feet was a
        // step of up to VIEW_MAX_BELOW at the edge of a fall).
        const double off = (s.s2 - s.f) * (1.0 - kv);
        s.s1 = s.s2 = s.f + off;
    }
    const double target = k.shift ? SNEAK_EYE_M : EYE_M;
    s.e += (target - s.e) * k_of(dt, EYE_TAU);
    const double floor = w.ground ? w.ground(s.x, s.z) + EYE_MIN_ABOVE : -1.0e30;
    s.camera_y = std::max(s.s2 + s.e, floor);
}

}  // namespace

WalkWish walk_wish(const WalkKeys& k, WalkMode mode) noexcept {
    WalkWish w;
    w.forward = (k.w ? 1 : 0) - (k.s ? 1 : 0);
    w.right = (k.d ? 1 : 0) - (k.a ? 1 : 0);
    if (mode == WalkMode::fly) {
        w.up = ((k.space || k.e) ? 1 : 0) - ((k.shift || k.q) ? 1 : 0);
    }
    return w;
}

WalkVec2 wish_direction(double heading_deg, int forward, int right) noexcept {
    const double h = heading_deg * DEG;
    const double fx = std::sin(h), fz = -std::cos(h);
    const double rx = std::cos(h), rz = std::sin(h);
    const double x = static_cast<double>(forward) * fx + static_cast<double>(right) * rx;
    const double z = static_cast<double>(forward) * fz + static_cast<double>(right) * rz;
    const double len = std::hypot(x, z);
    if (len < 1e-12) {
        return {0.0, 0.0};
    }
    return {x / len, z / len};
}

double fly_speed(const WalkState& s, bool sprint) noexcept {
    const int i = std::clamp(s.fly_index, 0, static_cast<int>(FLY_SPEEDS.size()) - 1);
    return FLY_SPEEDS[static_cast<std::size_t>(i)] * (sprint ? FLY_SPRINT : 1.0);
}

void fly_speed_step(WalkState& s, int delta) noexcept {
    s.fly_index = std::clamp(s.fly_index + (delta > 0 ? 1 : (delta < 0 ? -1 : 0)), 0, static_cast<int>(FLY_SPEEDS.size()) - 1);
}

std::optional<int> fly_speed_index(double v) noexcept {
    for (std::size_t i = 0; i < FLY_SPEEDS.size(); ++i) {
        if (FLY_SPEEDS[i] == v) {
            return static_cast<int>(i);
        }
    }
    return std::nullopt;
}

double walk_speed(const WalkState& s, const WalkKeys& k) noexcept {
    if (k.shift) {
        return SNEAK_MPS;
    }
    const int forward = (k.w ? 1 : 0) - (k.s ? 1 : 0);
    if ((k.ctrl || s.latch) && forward > 0) {
        return SPRINT_MPS;
    }
    return WALK_MPS;
}

bool above_walks(double above) noexcept { return above <= WALK_ABOVE_MAX; }

bool start_walks(bool walk_option, std::optional<double> above) noexcept { return walk_option || (above && above_walks(*above)); }

bool tour_stop_walks(std::optional<double> above) noexcept { return !above || above_walks(*above); }

std::vector<std::string> refuse_walk_options(WalkOptions& o, const std::vector<std::string>& args, bool vr) {
    std::vector<std::string> lines;
    const char* other = nullptr;
    for (const char* name : WALK_REFUSED_WITH) {
        const std::string n = name;
        bool present = n == "--vr" ? vr : false;
        for (const std::string& a : args) {
            present = present || a == n;
        }
        if (present) {
            other = name;
            break;
        }
    }
    if (other == nullptr) {
        return lines;
    }
    const auto refuse = [&](bool& on, const char* option) {
        if (on) {
            lines.push_back(std::string(option) + " cannot be combined with " + other);
            on = false;
        }
    };
    refuse(o.walk, "--walk");
    refuse(o.fullscreen, "--fullscreen");
    if (o.shot_dir_given) {
        lines.push_back(std::string("--shot-dir cannot be combined with ") + other);
        o.shot_dir_given = false;
        o.shot_dir.clear();
    }
    refuse(o.no_collide, "--no-collide");
    return lines;
}

std::string default_shot_dir(const std::string& build_root, const std::string& home) {
    const std::string root = !build_root.empty() ? build_root : home + "/.cache/the-unmapped";
    return root + "/out/vr/shots";
}

std::string walk_mode_line(WalkMode mode) { return mode == WalkMode::walk ? "walk: walking" : "walk: flying"; }

std::string walk_free_line(const FreeResult& r) {
    if (!r.found) {
        return "walk: no free place within 20 m";
    }
    if (r.moved <= 0.0) {
        return {};
    }
    char buf[96];
    std::snprintf(buf, sizeof buf, "walk: moved %.2f m out of a %s", r.moved, obstacle_word(r.from));
    return buf;
}

std::string walk_hud_line(WalkMode mode, double speed, int cx, int cy, const std::string& time) {
    char buf[160];
    std::snprintf(buf, sizeof buf, "%s %.1f m/s, cell %d %d, %s", mode == WalkMode::walk ? "walk" : "fly", speed, cx, cy, time.c_str());
    return buf;
}

const char* alt_key_name(char letter) noexcept {
    switch (letter) {
        case 'R': return "start";
        case 'T': return "trees";
        case 'G': return "ground";
        case 'J': return "detail";
        case 'K': return "textures";
        case 'L': return "light";
        case 'V': return "models";
        case 'C': return "cover";
        case 'F': return "fog";
        case 'X': return "corruption";
        case 'P': return "quality";
        case 'O': return "water";
        case 'I': return "moods";
        case 'M': return "markers";
        case 'Z': return "wind";   // V3D-14 10.2 (r11)
        case 'N': return "mist";   // V3D-14 10.2 (r11); bare N stays the marker jump
        default: return nullptr;
    }
}

std::string alt_hint(char letter) {
    const char* name = alt_key_name(letter);
    if (name == nullptr) {
        return {};
    }
    return std::string("view keys need Alt: Alt+") + letter + " " + name;
}

WalkEvents walk_step(WalkState& s, const WalkInput& in, double frame_dt, const WalkWorld& w) {
    WalkEvents ev;
    const double raw = std::max(frame_dt, 0.0);
    const double dt = std::min(raw, DT_MAX);
    s.clock += raw;
    (s.mode == WalkMode::walk ? s.walk_s : s.fly_s) += raw;
    const WalkKeys& k = in.keys;
    // 1. Look.
    look(s, in, raw);
    // 2. Edges: Space (jump, or twice: the other mode), W twice (the latch).
    const bool space_edge = k.space && !s.space_was;
    const bool w_edge = k.w && !s.w_was;
    s.space_was = k.space;
    s.w_was = k.w;
    if (space_edge) {
        if (s.clock - s.last_space <= TAP_S) {
            s.last_space = -1.0e9;  // a third press starts a new pair
            if (s.mode == WalkMode::walk) {
                s.mode = WalkMode::fly;
                s.vy = 0.0;
                s.on_ground = false;
            } else {
                to_walk(s, false);
            }
            ev.mode_changed = true;
        } else {
            s.last_space = s.clock;
            if (s.mode == WalkMode::walk && s.on_ground) {
                s.vy = JUMP_MPS;
                s.on_ground = false;
                ev.jumped = true;
            }
        }
    }
    if (w_edge) {
        if (s.clock - s.last_w <= TAP_S) {
            s.latch = true;
            s.last_w = -1.0e9;
        } else {
            s.last_w = s.clock;
        }
    }
    if (s.latch && (!k.w || (k.shift && s.mode == WalkMode::walk))) {
        s.latch = false;
        ev.latch_ended = true;
    }
    if (s.mode == WalkMode::walk) {
        walk_move(s, in, dt, w, ev);
    } else {
        fly_move(s, in, dt, w, ev);
    }
    return ev;
}

FreeResult place_walk(WalkState& s, double x, double z, const WalkWorld& w) {
    FreeResult r = nearest_free(w.collide, WalkVec2{x, z});
    s.x = r.p.x;
    s.z = r.p.z;
    s.f = support_at(w, s.x, s.z);
    s.mode = WalkMode::walk;
    s.on_ground = true;
    s.vx = s.vz = s.vy = 0.0;
    s.latch = false;
    s.e = EYE_M;
    reset_view(s);
    const double floor = w.ground ? w.ground(s.x, s.z) + EYE_MIN_ABOVE : -1.0e30;
    s.camera_y = std::max(s.f + EYE_M, floor);
    return r;
}

void place_fly(WalkState& s, double x, double camera_y, double z, const WalkWorld& w) {
    s.x = x;
    s.z = z;
    const double sup = support_at(w, x, z);
    s.f = std::clamp(camera_y - EYE_M, sup, std::max(sup, WALK_MAX_ALTITUDE - EYE_M));
    s.mode = WalkMode::fly;
    s.on_ground = false;
    s.vx = s.vz = s.vy = 0.0;
    s.latch = false;
    s.e = EYE_M;
    reset_view(s);
    s.camera_y = s.f + EYE_M;
}

}  // namespace unmapped::terrain
