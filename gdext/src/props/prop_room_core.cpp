// V3D-11a the prop room's plain-C++ core (prop_room_core.hpp).

#include "props/prop_room_core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numeric>

namespace unmapped::props {

const char* class_name(PropClass c) noexcept {
    switch (c) {
        case PropClass::small:
            return "small";
        case PropClass::held:
            return "held";
        case PropClass::furniture:
            return "furniture";
    }
    return "small";
}

std::optional<PropClass> parse_class(const std::string& text) noexcept {
    if (text == "small") {
        return PropClass::small;
    }
    if (text == "held") {
        return PropClass::held;
    }
    if (text == "furniture") {
        return PropClass::furniture;
    }
    return std::nullopt;
}

PropClass class_of(const std::optional<PropClass>& given, double longest_side) noexcept {
    if (given) {
        return *given;
    }
    return longest_side < SMALL_LONGEST ? PropClass::small : PropClass::furniture;
}

bool on_table(const PropSpec& p) noexcept { return p.cls == PropClass::small || p.cls == PropClass::held || p.held; }

namespace {

std::vector<std::size_t> name_order(const std::vector<PropSpec>& props, bool table) {
    std::vector<std::size_t> idx;
    for (std::size_t i = 0; i < props.size(); ++i) {
        if (on_table(props[i]) == table) {
            idx.push_back(i);
        }
    }
    std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) {
        if (props[a].reference != props[b].reference) {
            return !props[a].reference;
        }
        return props[a].name < props[b].name;
    });
    return idx;
}

}  // namespace

Layout layout_room(const std::vector<PropSpec>& props) {
    Layout out;
    out.places.resize(props.size());

    // Tables along -Z.
    {
        int row = 0;
        double cursor = ROW_X_MIN;
        bool open = false;
        bool in_refs = false;
        double last_centre = 0.0;
        double last_width = 0.0;
        auto close = [&]() {
            if (open) {
                cursor = out.tables.back().x1 + TABLE_GAP;
                open = false;
            }
        };
        for (std::size_t i : name_order(props, true)) {
            const PropSpec& p = props[i];
            const double w = std::max(p.width, 0.0);
            if (p.reference && !in_refs) {
                close();
                in_refs = true;
            }
            double centre = 0.0;
            if (open) {
                centre = last_centre + std::max(TABLE_PITCH, (last_width + w) / 2.0 + TABLE_CLEAR);
                const double end = centre + w / 2.0 + TABLE_END;
                if (end - out.tables.back().x0 > TABLE_MAX_LENGTH || end > ROW_X_MAX) {
                    close();
                }
            }
            if (!open) {
                double x0 = cursor;
                if (x0 + 2.0 * TABLE_END + w > ROW_X_MAX && x0 > ROW_X_MIN) {
                    ++row;  // the row is full: a new row nearer the centre
                    x0 = ROW_X_MIN;
                }
                Table t;
                t.x0 = x0;
                t.x1 = x0;
                t.z = TABLE_ROW_Z + TABLE_ROW_STEP * row;
                t.reference = p.reference;
                out.tables.push_back(t);
                open = true;
                centre = x0 + TABLE_END + w / 2.0;
            }
            Table& t = out.tables.back();
            t.x1 = centre + w / 2.0 + TABLE_END;
            Place& pl = out.places[i];
            pl.x = centre;
            pl.z = t.z;
            pl.surface = TABLE_HEIGHT;
            pl.table = static_cast<int>(out.tables.size()) - 1;
            last_centre = centre;
            last_width = w;
        }
    }

    // Furniture along +Z: each row's props share their back line.
    {
        double back = ROOM_Z / 2.0 - 0.4;
        double row_front = back;
        bool first = true;
        double last_centre = 0.0;
        double last_width = 0.0;
        for (std::size_t i : name_order(props, false)) {
            const PropSpec& p = props[i];
            const double w = std::max(p.width, 0.0);
            const double d = std::max(p.depth, 0.0);
            double centre = 0.0;
            if (first) {
                centre = ROW_X_MIN + w / 2.0;
                first = false;
            } else {
                centre = last_centre + std::max(FLOOR_PITCH, (last_width + w) / 2.0 + FLOOR_CLEAR);
                if (centre + w / 2.0 > ROW_X_MAX) {
                    back = row_front - FLOOR_CLEAR;  // a new row nearer the centre
                    row_front = back;
                    centre = ROW_X_MIN + w / 2.0;
                }
            }
            Place& pl = out.places[i];
            pl.x = centre;
            pl.z = back - d / 2.0;
            pl.surface = 0.0;
            pl.table = -1;
            row_front = std::min(row_front, back - d);
            last_centre = centre;
            last_width = w;
        }
    }
    return out;
}

double box_distance(const Box& b, const VrVec3& p) noexcept {
    const double dx = std::max({b.min.x - p.x, 0.0, p.x - b.max.x});
    const double dy = std::max({b.min.y - p.y, 0.0, p.y - b.max.y});
    const double dz = std::max({b.min.z - p.z, 0.0, p.z - b.max.z});
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

std::optional<double> ray_box(const Box& b, const VrVec3& o, const VrVec3& d) noexcept {
    double t0 = 0.0;
    double t1 = std::numeric_limits<double>::infinity();
    const double os[3] = {o.x, o.y, o.z};
    const double ds[3] = {d.x, d.y, d.z};
    const double lo[3] = {b.min.x, b.min.y, b.min.z};
    const double hi[3] = {b.max.x, b.max.y, b.max.z};
    for (int k = 0; k < 3; ++k) {
        if (std::abs(ds[k]) < 1e-12) {
            if (os[k] < lo[k] || os[k] > hi[k]) {
                return std::nullopt;
            }
            continue;
        }
        double a = (lo[k] - os[k]) / ds[k];
        double c = (hi[k] - os[k]) / ds[k];
        if (a > c) {
            std::swap(a, c);
        }
        t0 = std::max(t0, a);
        t1 = std::min(t1, c);
        if (t0 > t1) {
            return std::nullopt;
        }
    }
    return t0;
}

GrabChoice choose_grab(const std::vector<Box>& boxes, const VrVec3& hand, const VrVec3& ray_origin, const VrVec3& ray_dir, double reach,
                       double ray_max) {
    GrabChoice best;
    double best_centre = 0.0;
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const double dist = box_distance(boxes[i], hand);
        if (dist > reach) {
            continue;
        }
        const Box& b = boxes[i];
        const double cx = (b.min.x + b.max.x) / 2.0 - hand.x;
        const double cy = (b.min.y + b.max.y) / 2.0 - hand.y;
        const double cz = (b.min.z + b.max.z) / 2.0 - hand.z;
        const double centre = std::sqrt(cx * cx + cy * cy + cz * cz);
        if (best.index < 0 || dist < best.distance || (dist == best.distance && centre < best_centre)) {
            best.index = static_cast<int>(i);
            best.distance = dist;
            best_centre = centre;
        }
    }
    if (best.index >= 0) {
        return best;
    }
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const std::optional<double> t = ray_box(boxes[i], ray_origin, ray_dir);
        if (t && *t <= ray_max && (best.index < 0 || *t < best.distance)) {
            best.index = static_cast<int>(i);
            best.distance = *t;
            best.far = true;
        }
    }
    return best;
}

int next_lod(int current, int levels) noexcept {
    if (levels <= 1) {
        return 0;
    }
    return (current + 1) % levels;
}

double prop_mass(double x, double y, double z) noexcept {
    return std::clamp(std::abs(x * y * z) * DENSITY, MASS_MIN, MASS_MAX);
}

void VelocityWindow::push(const VrVec3& linear, const VrVec3& angular) {
    lin_[next_] = linear;
    ang_[next_] = angular;
    next_ = (next_ + 1) % VELOCITY_FRAMES;
    count_ = std::min(count_ + 1, VELOCITY_FRAMES);
}

namespace {

VrVec3 mean_of(const std::array<VrVec3, VELOCITY_FRAMES>& v, std::size_t count) noexcept {
    VrVec3 m;
    if (count == 0) {
        return m;
    }
    for (std::size_t i = 0; i < count; ++i) {
        m.x += v[i].x;
        m.y += v[i].y;
        m.z += v[i].z;
    }
    const double n = static_cast<double>(count);
    return {m.x / n, m.y / n, m.z / n};
}

}  // namespace

// While fewer than VELOCITY_FRAMES were pushed, the filled slots are 0 to count - 1.
VrVec3 VelocityWindow::linear() const noexcept { return mean_of(lin_, count_); }
VrVec3 VelocityWindow::angular() const noexcept { return mean_of(ang_, count_); }

std::string label_text(const std::string& name, long triangles, int lod, bool reference) {
    std::string s = name + "\n" + (triangles >= 0 ? std::to_string(triangles) : std::string("?")) + " triangles LOD" + std::to_string(lod);
    if (reference) {
        s += "\nreference";
    }
    return s;
}

namespace {

bool number(const std::string& t, double& out) {
    if (t.empty()) {
        return false;
    }
    char* end = nullptr;
    out = std::strtod(t.c_str(), &end);
    return end != nullptr && *end == '\0' && std::isfinite(out);
}

}  // namespace

PropRoomOptions parse_prop_room_options(const std::vector<std::string>& args) {
    PropRoomOptions o;
    const std::size_t n = args.size();
    auto three = [&](std::size_t& i, const std::string& name) -> std::optional<std::array<double, 3>> {
        std::array<double, 3> v{};
        for (int k = 0; k < 3; ++k) {
            if (i + 1 >= n || !number(args[i + 1], v[static_cast<std::size_t>(k)])) {
                o.errors.push_back(name + ": three numbers x y z");
                return std::nullopt;
            }
            ++i;
        }
        return v;
    };
    for (std::size_t i = 0; i < n; ++i) {
        const std::string& a = args[i];
        if (a == "--vr") {
            o.vr = true;
        } else if (a == "--check") {
            o.check = true;
        } else if (a == "--refs" || a == "--screenshot") {
            if (i + 1 >= n || args[i + 1].empty() || args[i + 1].rfind("--", 0) == 0) {
                o.errors.push_back(a + " needs a path");
                continue;
            }
            (a == "--refs" ? o.refs.emplace_back() : o.screenshot) = args[++i];
        } else if (a == "--at") {
            o.at = three(i, a);
        } else if (a == "--look-at") {
            o.look_at = three(i, a);
        } else if (a.rfind("--", 0) == 0) {
            o.errors.push_back(a + ": unknown option");
        } else if (o.folder.empty()) {
            o.folder = a;
        } else {
            o.errors.push_back(a + ": only one prop folder");
        }
    }
    if (o.folder.empty()) {
        o.errors.emplace_back("no prop folder (the first argument after --, an absolute path)");
    } else if (o.folder[0] != '/' && !(o.folder.size() > 2 && o.folder[1] == ':')) {
        o.errors.push_back(o.folder + ": the prop folder must be an absolute path");
    }
    if (!o.screenshot.empty() && o.vr) {
        o.errors.emplace_back("--screenshot cannot be combined with --vr (flat only)");
    }
    if (!o.screenshot.empty() && o.check) {
        o.errors.emplace_back("--screenshot cannot be combined with --check");
    }
    if ((o.at || o.look_at) && o.screenshot.empty()) {
        o.errors.emplace_back("--at and --look-at need --screenshot");
    }
    return o;
}

std::string props_summary_line(const PropsSummary& s) {
    double total = 0.0;
    for (double f : s.frame_s) {
        total += f;
    }
    double avg = 0.0;
    double p1 = 0.0;
    if (!s.frame_s.empty() && total > 0.0) {
        avg = static_cast<double>(s.frame_s.size()) / total;
        std::vector<double> sorted = s.frame_s;
        std::sort(sorted.begin(), sorted.end());
        // The 99th percentile interval (nearest rank).
        const std::size_t rank = static_cast<std::size_t>(std::ceil(0.99 * static_cast<double>(sorted.size())));
        const double slow = sorted[std::clamp<std::size_t>(rank, 1, sorted.size()) - 1];
        p1 = slow > 0.0 ? 1.0 / slow : 0.0;
    }
    char buf[256];
    std::snprintf(buf, sizeof buf, "UNMAPPED-PROPS v1 props=%d refs=%d failed=%d grabs=%d frames=%zu fps_avg=%.1f fps_p1=%.1f runtime=\"", s.props,
                  s.refs, s.failed, s.grabs, s.frame_s.size(), avg, p1);
    return std::string(buf) + s.runtime + "\"";
}

}  // namespace unmapped::props
