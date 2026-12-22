// V3D-11 the VR viewer's movement core and options (vr_move.hpp).

#include "terrain/vr_move.hpp"
#include "terrain/weather.hpp"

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

namespace {
VrState start_state_at_yaw(const VrStart& start, const VrPose& head, const VrGround& ground, const VrConfig& cfg, double yaw) {
    VrState s;
    s.origin.yaw = yaw;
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
}  // namespace

VrState vr_start_state(const VrStart& start, const VrPose& head, const VrGround& ground, const VrConfig& cfg) {
    return start_state_at_yaw(start, head, ground, cfg, wrap_angle(-start.heading_deg * DEG));
}

double tour_origin_yaw(double heading_deg, const VrVec3& head_forward, const VrVec3& head_up) noexcept {
    // The head's level facing in the origin's space, as a heading (0 along
    // -Z, 90 along +X); a yaw turns a heading by -yaw, so the head's world
    // heading is local - yaw / DEG.
    const VrVec3 f = walk_direction(head_forward, head_up);
    const double local = std::atan2(f.x, -f.z);
    return wrap_angle(local - heading_deg * DEG);
}

VrState tour_start_state(const VrStart& start, const VrPose& head, const VrGround& ground, const VrConfig& cfg) {
    return start_state_at_yaw(start, head, ground, cfg, tour_origin_yaw(start.heading_deg, head.forward, head.up));
}

VrEvents vr_step(VrState& state, const VrInput& in, double dt, const VrGround& ground, const VrConfig& cfg, const VrStart& start) {
    VrEvents ev;
    dt = std::clamp(dt, 0.0, VR_DT_MAX);
    VrOrigin& o = state.origin;
    if (in.focused) {
        // V3D-14 10.3: left X steps the time of day on its press edge.
        ev.time_step = in.x_left && !state.x_was;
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
    state.x_was = in.x_left;
    ev.weather_step = trigger_step(state.trigger_armed, in.trigger_left, in.focused);  // V3D-14 10.3 (r17)
    ev.lean_step = trigger_step(state.lean_armed, in.trigger_right, in.focused);  // V3D-16 r13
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

std::string vr_shot_line(const std::string& file, const VrShotPlace& p) { return vr_shot_line(file, p, ShotLine::vr); }

std::string vr_shot_line(const std::string& file, const VrShotPlace& p, ShotLine form) {
    // Whole degrees; heading 360 after rounding is 0.
    long heading = std::lround(vr_heading_deg(p.forward));
    if (heading >= 360) {
        heading -= 360;
    }
    const long pitch = std::lround(vr_pitch_deg(p.forward));
    char buf[512];
    if (form == ShotLine::flat) {
        std::snprintf(buf, sizeof buf,
                      "shot %s: eye %.1f %.1f %.1f m, cell %d %d, heading %ld, pitch %ld; return with --at %d %d --heading %ld --above %.1f --pitch %ld",
                      file.c_str(), p.head.x, p.head.y, p.head.z, p.cell_x, p.cell_y, heading, pitch, p.cell_x, p.cell_y, heading,
                      std::max(p.above, 0.0), pitch);
        return buf;
    }
    std::snprintf(buf, sizeof buf,
                  "vr: shot %s: head %.1f %.1f %.1f m, cell %d %d, heading %ld, pitch %ld; return with --at %d %d --heading %ld --above %.1f "
                  "(flat: also --pitch %ld)",
                  file.c_str(), p.head.x, p.head.y, p.head.z, p.cell_x, p.cell_y, heading, pitch, p.cell_x, p.cell_y, heading,
                  std::max(p.above, 0.0), pitch);
    return buf;
}

// --- The tour ---------------------------------------------------------------------------------

namespace {

bool is_blank(char c) noexcept { return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v'; }

std::string trim(const std::string& s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && is_blank(s[a])) {
        ++a;
    }
    while (b > a && is_blank(s[b - 1])) {
        --b;
    }
    return s.substr(a, b - a);
}

std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    std::size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && is_blank(s[i])) {
            ++i;
        }
        std::size_t j = i;
        while (j < s.size() && !is_blank(s[j])) {
            ++j;
        }
        if (j > i) {
            out.push_back(s.substr(i, j - i));
        }
        i = j;
    }
    return out;
}

bool is_int(const std::string& t, int& out) {
    if (t.empty() || t.size() > 9) {
        return false;
    }
    std::size_t k = t[0] == '-' ? 1 : 0;
    if (k == t.size()) {
        return false;
    }
    for (std::size_t i = k; i < t.size(); ++i) {
        if (t[i] < '0' || t[i] > '9') {
            return false;
        }
    }
    out = std::atoi(t.c_str());
    return true;
}

}  // namespace

TourParse parse_tour(const std::string& text) {
    TourParse r;
    int line_no = 0;
    std::size_t pos = 0;
    auto fail = [&r, &line_no](const std::string& why) {
        r.places.clear();
        r.error = "line " + std::to_string(line_no) + ": " + why;
        return r;
    };
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string line = trim(text.substr(pos, end - pos));
        ++line_no;
        pos = end + 1;
        if (line.empty() || line[0] == '#') {
            continue;
        }
        // The label ends at the first ':' followed by "--".
        std::size_t colon = std::string::npos;
        for (std::size_t c = line.find(':'); c != std::string::npos; c = line.find(':', c + 1)) {
            if (trim(line.substr(c + 1)).rfind("--", 0) == 0) {
                colon = c;
                break;
            }
        }
        if (colon == std::string::npos) {
            return fail("not '<label>: --at <cx> <cy> [--heading <deg>] [--above <m>]'");
        }
        TourPlace p;
        p.line = line_no;
        p.label = trim(line.substr(0, colon));
        if (p.label.empty()) {
            return fail("no label before ':'");
        }
        const std::vector<std::string> w = words(line.substr(colon + 1));
        bool at = false;
        for (std::size_t i = 0; i < w.size(); ++i) {
            const std::string& o = w[i];
            if (o == "--at") {
                if (at) {
                    return fail("--at given twice");
                }
                if (i + 2 >= w.size() || !is_int(w[i + 1], p.cx) || !is_int(w[i + 2], p.cy)) {
                    return fail("--at needs two cells");
                }
                at = true;
                i += 2;
            } else if (o == "--heading" || o == "--above") {
                double v = 0.0;
                if (i + 1 >= w.size() || !is_number(w[i + 1], v)) {
                    return fail(o + " needs a number");
                }
                std::optional<double>& slot = o == "--heading" ? p.heading : p.above;
                if (slot) {
                    return fail(o + " given twice");
                }
                if (o == "--above" && (v < 0.0 || v > VR_FLY_MAX_ABOVE)) {
                    return fail("--above " + w[i + 1] + ": 0 to 2000");
                }
                slot = v;
                ++i;
            } else {
                return fail("'" + o + "' is not --at, --heading or --above");
            }
        }
        if (!at) {
            return fail("no --at <cx> <cy>");
        }
        if (static_cast<int>(r.places.size()) == VR_TOUR_MAX) {
            return fail("more than 64 places");
        }
        r.places.push_back(std::move(p));
        if (end == text.size()) {
            break;
        }
    }
    if (r.places.empty()) {
        r.error = "no places";
    }
    return r;
}

TourStep tour_button(TourGate& gate, bool held, double now_s) noexcept {
    TourStep step = TourStep::none;
    if (held && !gate.was) {
        gate.down_s = now_s;
        gate.back_done = false;
    } else if (held && !gate.back_done && now_s - gate.down_s >= VR_TOUR_HOLD_SECONDS) {
        gate.back_done = true;
        step = TourStep::previous;
    } else if (!held && gate.was && !gate.back_done) {
        step = TourStep::next;
    }
    gate.was = held;
    return step;
}

int tour_index(int current, int count, TourStep step) noexcept {
    if (count <= 0) {
        return -1;
    }
    switch (step) {
        case TourStep::next:
            return current < 0 ? 0 : (current + 1) % count;
        case TourStep::previous:
            return current <= 0 ? count - 1 : current - 1;
        case TourStep::none:
            break;
    }
    return current;
}

VrStart tour_start(const TourPlace& place, double x, double z) noexcept {
    VrStart s;
    s.x = x;
    s.z = z;
    s.heading_deg = place.heading.value_or(0.0);
    if (place.above) {
        s.kind = VrStart::Kind::above;
        s.value = *place.above;
    }
    return s;
}

std::string tour_line(int index, int count, const std::string& label, int cell_x, int cell_y, double heading_deg) {
    long h = std::lround(heading_deg);
    h = ((h % 360) + 360) % 360;
    return "tour " + std::to_string(index + 1) + "/" + std::to_string(count) + " " + label + ": cell " + std::to_string(cell_x) + " " +
           std::to_string(cell_y) + ", heading " + std::to_string(h);
}

int text_word_count(std::string_view text) noexcept {
    int words = 0;
    bool in = false;
    for (const char ch : text) {
        const bool space = ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
        if (!space && !in) {
            ++words;
        }
        in = !space;
    }
    return words;
}

double tour_text_seconds(std::string_view text) noexcept {
    const int extra = std::max(0, text_word_count(text) - TOUR_TEXT_FREE_WORDS);
    return std::min(TOUR_TEXT_MAX_SECONDS, TOUR_TEXT_MIN_SECONDS + TOUR_TEXT_PER_WORD_SECONDS * static_cast<double>(extra));
}

std::string tour_panel_text(int index, int count, const std::string& label) {
    return std::to_string(index + 1) + "/" + std::to_string(count) + " " + label;
}

std::string readout_text(int cell_x, int cell_y, double above_m, double heading_deg, const std::string& weather) {
    long h = std::lround(heading_deg) % 360;
    h = h < 0 ? h + 360 : h;
    char buf[200];
    std::snprintf(buf, sizeof buf, "cell %d %d, %.1f m above the ground, heading %ld, %s", cell_x, cell_y, std::abs(above_m) < 0.05 ? 0.0 : above_m, h, weather.c_str());
    return buf;
}

}  // namespace unmapped::terrain
