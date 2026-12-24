// V3D-15 11.2: T250 to T253, the flat walk's terrain checks (a --check run
// with --walk-check; docs/specs/v3d-15-flat-walk.md). The scene's real walk
// (its field, water and collision cells) is driven through the check hooks
// of TerrainPreview at dt 1/60, synchronously; the collision cells it needs
// are built on the main thread as it goes (late builds, excluded from the
// query time as the interactive run excludes them).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <utility>
#include <string>
#include <vector>

#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

template <typename... A>
std::string fmt(const char* f, A... a) {
    char buf[400];
    std::snprintf(buf, sizeof buf, f, static_cast<double>(a)...);
    return buf;
}

struct Motion {
    std::vector<double> acc;  // |vertical acceleration| per frame, m/s^2
    double step_max = 0.0;    // the largest per-frame vertical step, m
    // keep: per sample, whether it counts (r3: frames on the plain ground; empty: all).
    void add(const std::vector<double>& y, double dt, const std::vector<char>& keep = {}) {
        const auto kept = [&](std::size_t i) { return keep.empty() || keep[i] != 0; };
        for (std::size_t i = 1; i < y.size(); ++i) {
            if (kept(i) && kept(i - 1)) {
                step_max = std::max(step_max, std::abs(y[i] - y[i - 1]));
            }
        }
        for (std::size_t i = 1; i + 1 < y.size(); ++i) {
            if (kept(i - 1) && kept(i) && kept(i + 1)) {
                acc.push_back(std::abs(y[i + 1] - 2.0 * y[i] + y[i - 1]) / (dt * dt));
            }
        }
    }
    [[nodiscard]] double p99() const {
        if (acc.empty()) {
            return 0.0;
        }
        std::vector<double> a = acc;
        std::sort(a.begin(), a.end());
        return a[std::min(a.size() - 1, static_cast<std::size_t>(0.99 * static_cast<double>(a.size())))];
    }
    [[nodiscard]] double max() const { return acc.empty() ? 0.0 : *std::max_element(acc.begin(), acc.end()); }
    [[nodiscard]] std::string text() const {
        return "vertical acceleration p99 " + fmt("%.2f", p99()) + ", max " + fmt("%.2f", max()) + " m/s^2, largest step " +
               fmt("%.3f", step_max) + " m per frame";
    }
};

// r3: the walker's body as walk_step uses it (feet, climb, head over the camera).
terrain::Body walker_body(const terrain::WalkState& w, double r) {
    terrain::Body b;
    b.f = w.f;
    b.climb = w.on_ground ? terrain::STEP_UP_M : std::max(terrain::AIR_CLIMB_M, w.ground_f + terrain::STEP_UP_M - w.f);
    b.head = std::max(w.f + w.e, w.camera_y) + terrain::BODY_TOP_M;
    b.r = r;
    return b;
}

// r3: the drawn triangles with their boxes, for the eye's distance to them.
struct TriSet {
    std::vector<TerrainPreview::WalkTri> tris;
    std::vector<std::array<double, 6>> box;  // min x y z, max x y z
    explicit TriSet(std::vector<TerrainPreview::WalkTri> t) : tris(std::move(t)) {
        for (const auto& w : tris) {
            box.push_back({std::min({w.a[0], w.b[0], w.c[0]}), std::min({w.a[1], w.b[1], w.c[1]}), std::min({w.a[2], w.b[2], w.c[2]}),
                           std::max({w.a[0], w.b[0], w.c[0]}), std::max({w.a[1], w.b[1], w.c[1]}), std::max({w.a[2], w.b[2], w.c[2]})});
        }
    }
    // The least distance from p to a triangle, looked for within `within` (else `within`).
    [[nodiscard]] double distance(const std::array<double, 3>& p, double within, const TerrainPreview::WalkTri** hit = nullptr) const {
        double best = within;
        for (std::size_t i = 0; i < tris.size(); ++i) {
            const auto& b = box[i];
            const double dx = std::max({b[0] - p[0], 0.0, p[0] - b[3]});
            const double dy = std::max({b[1] - p[1], 0.0, p[1] - b[4]});
            const double dz = std::max({b[2] - p[2], 0.0, p[2] - b[5]});
            if (dx * dx + dy * dy + dz * dz >= best * best) {
                continue;
            }
            const double d = terrain::point_triangle_distance(p, tris[i].a, tris[i].b, tris[i].c);
            if (d < best) {
                best = d;
                if (hit != nullptr) {
                    *hit = &tris[i];
                }
            }
        }
        return best;
    }
};

#ifdef NDEBUG
constexpr bool BUDGET_ENFORCED = true;
#else
constexpr bool BUDGET_ENFORCED = false;  // a debug build's times are not the budget's
#endif

}  // namespace

bool walk_check_run(const TerrainPreview& preview) { return preview.option_given("--walk-check"); }

namespace {

constexpr double R3_DT = 1.0 / 60.0;

struct Obstacle {
    terrain::Shape shape;
    double ground = 0.0;  // the drawn ground at its origin
    double rise = 0.0;    // a rock's top above it
    double rise_min = 0.0;  // ... above the highest ground round it (out of reach from every side when 2.2 or more)
};

// The blocking things round (x0, z0) from the walk's own cells.
std::vector<Obstacle> obstacles_near(TerrainPreview& preview, double x0, double z0, double radius) {
    const TerrainScene& scene = preview.scene();
    const std::array<int, 2> c = preview.walk_cell_of(x0, z0);
    const int k = static_cast<int>(std::ceil(radius / 16.0));
    std::vector<Obstacle> out;
    std::set<std::pair<double, double>> seen;
    for (auto& [key, shapes] : preview.walk_build_block(c[0] - k, c[1] - k, c[0] + k, c[1] + k, true)) {
        (void)key;
        for (const terrain::Shape& s : shapes) {
            if (s.what == terrain::ObstacleWhat::marker || std::hypot(s.ox - x0, s.oz - z0) > radius || !seen.insert({s.ox, s.oz}).second) {
                continue;
            }
            Obstacle o;
            o.shape = s;
            o.ground = static_cast<double>(terrain::ground_drawn(scene.field, static_cast<float>(s.ox), static_cast<float>(s.oz)));
            o.rise = s.kind == terrain::Shape::Kind::rock ? s.y_hi - o.ground : 0.0;
            if (s.kind == terrain::Shape::Kind::rock) {
                double high = o.ground;
                for (int a = 0; a < 16; ++a) {
                    const double t = a * 2.0 * 3.14159265358979323846 / 16.0;
                    high = std::max(high, static_cast<double>(terrain::ground_drawn(scene.field, static_cast<float>(s.ox + std::sin(t) * (s.r + 0.6)),
                                                                                    static_cast<float>(s.oz - std::cos(t) * (s.r + 0.6)))));
                }
                o.rise_min = s.y_hi - high;
            }
            out.push_back(o);
        }
    }
    std::sort(out.begin(), out.end(), [&](const Obstacle& a, const Obstacle& b) {
        return std::hypot(a.shape.ox - x0, a.shape.oz - z0) < std::hypot(b.shape.ox - x0, b.shape.oz - z0);
    });
    return out;
}

// The height where the vertical line through (x, z) meets the triangle (-inf: it does not).
double vertical_hit(const TerrainPreview::WalkTri& t, double x, double z) {
    const double d = (t.b[2] - t.c[2]) * (t.a[0] - t.c[0]) + (t.c[0] - t.b[0]) * (t.a[2] - t.c[2]);
    if (std::abs(d) < 1e-12) {
        return -1e30;
    }
    const double l1 = ((t.b[2] - t.c[2]) * (x - t.c[0]) + (t.c[0] - t.b[0]) * (z - t.c[2])) / d;
    const double l2 = ((t.c[2] - t.a[2]) * (x - t.c[0]) + (t.a[0] - t.c[0]) * (z - t.c[2])) / d;
    const double l3 = 1.0 - l1 - l2;
    if (l1 < 0.0 || l2 < 0.0 || l3 < 0.0) {
        return -1e30;
    }
    return l1 * t.a[1] + l2 * t.b[1] + l3 * t.c[1];
}

// Where to walk at: a tree's slab at eye height above its ground (else its origin).
std::array<double, 2> aim_of(const terrain::Shape& s, double ground) {
    if (s.kind == terrain::Shape::Kind::tree && s.slabs) {
        double best = 1e30;
        std::array<double, 2> at{s.ox, s.oz};
        for (const terrain::Slab& sl : *s.slabs) {
            const double d = std::abs(0.5 * (sl.y0 + sl.y1) - (ground + 1.6));
            if (d < best) {
                best = d;
                at = {sl.o.cx, sl.o.cz};
            }
        }
        return at;
    }
    return {s.ox, s.oz};
}

// Places the walker `out` m beyond the obstacle's bound on direction k of 16, heading at it.
bool approach(TerrainPreview& preview, const terrain::Shape& s, int k, double out, double ground = 0.0) {
    const double a = static_cast<double>(k) * 2.0 * 3.14159265358979323846 / 16.0;
    const std::array<double, 2> aim = aim_of(s, ground);
    const double reach = s.r + std::hypot(aim[0] - s.ox, aim[1] - s.oz);
    const double x = aim[0] + std::sin(a) * (reach + out), z = aim[1] - std::cos(a) * (reach + out);
    const double heading = std::fmod(a * 180.0 / 3.14159265358979323846 + 180.0, 360.0);
    const terrain::FreeResult r = preview.walk_check_place(x, z, heading);
    return r.found && r.moved < 0.5;
}

}  // namespace

void run_walk_checks_r3(TerrainPreview& preview, TerrainChecker& c, double x0, double z0) {
    const TerrainScene& scene = preview.scene();
    const double radius = preview.walk_world().collide.radius;
    c.check(std::abs(static_cast<double>(preview.camera_near()) - static_cast<double>(TerrainPreview::WALK_NEAR_M)) < 1e-6 && radius >= terrain::CLEAR_MIN_M,
            "T280 the walk's near plane " + to_godot(fmt("%.2f", static_cast<double>(preview.camera_near()))) + " m (was 1 m) and the body's radius " +
                to_godot(fmt("%.3f", radius)) + " m (walk_clearance)");

    // r3 point 8 (diagnosis, no check): the vegetation round the start, for
    // naming a model seen in a picture taken there.
    for (const std::string& l : preview.walk_check_near_list(x0, z0, preview.walk_state().heading_deg, 9.0)) {
        TerrainChecker::info("T285 near the start: " + to_godot(l));
    }

    // --- T280: walking into trunks and rocks from 16 directions, the eye's
    // least distance to the drawn triangles, and how far short it stops.
    std::vector<Obstacle> all = obstacles_near(preview, x0, z0, 32.0);
    {
        // Diagnosis: the nearest few of each (headings to walk into them, for pictures).
        int shown_t = 0, shown_r = 0;
        for (const Obstacle& o : all) {
            const bool tree = o.shape.kind == terrain::Shape::Kind::tree;
            if ((tree ? shown_t : shown_r) >= 4) {
                continue;
            }
            ++(tree ? shown_t : shown_r);
            const double dx = o.shape.ox - x0, dz = o.shape.oz - z0;
            const double heading = std::fmod(std::atan2(dx, -dz) * 180.0 / 3.14159265358979323846 + 360.0, 360.0);
            TerrainChecker::info("T285 obstacle: " + to_godot(std::string(tree ? "tree" : "rock") + fmt(" at %.1f m, heading %.0f", std::hypot(dx, dz), heading) +
                                                             fmt(", rise %.2f m", o.rise)));
        }
    }
    std::vector<Obstacle> picked;
    int trees = 0, rocks = 0;
    for (const Obstacle& o : all) {
        if (o.shape.kind == terrain::Shape::Kind::tree && trees < 8) {
            picked.push_back(o);
            ++trees;
        } else if (o.shape.kind == terrain::Shape::Kind::rock && o.shape.what != terrain::ObstacleWhat::wood && o.rise > terrain::STEP_UP_M + 0.2 && rocks < 4) {
            picked.push_back(o);
            ++rocks;
        }
    }
    const TriSet mesh(preview.walk_mesh_triangles(x0, z0, 40.0));
    double eye_min = 1e30, gap_max = 0.0, gap_sum = 0.0;
    int runs = 0, stopped = 0, far_short = 0;
    std::string worst;
    for (const Obstacle& o : picked) {
        for (int k = 0; k < 16; ++k) {
            if (!approach(preview, o.shape, k, 2.5, o.ground)) {
                continue;
            }
            ++runs;
            std::vector<std::array<double, 2>> path;
            std::string trace;
            bool was_free = true;
            for (int f = 0; f < 150; ++f) {
                terrain::WalkInput in;
                in.keys.w = true;
                in.keys.ctrl = (k % 2) == 1;  // every other direction sprinting
                const terrain::WalkState before = preview.walk_state();
                std::uint64_t q = 0;
                (void)preview.walk_check_step(in, R3_DT, q);
                const terrain::WalkState& w = preview.walk_state();
                path.push_back({w.x, w.z});
                {
                    const terrain::WalkWorld tw = preview.walk_world();
                    const bool fr = terrain::free_at(tw.collide, terrain::WalkVec2{w.x, w.z}, walker_body(w, tw.collide.radius));
                    if (was_free && !fr && trace.empty()) {
                        const double g0 = static_cast<double>(terrain::ground_drawn(scene.field, static_cast<float>(before.x), static_cast<float>(before.z)));
                        trace = fmt("; first inside at frame %.0f: from %.2f %.2f f %.2f (ground %.2f, on ground %.0f, eye %.2f) to %.2f %.2f f %.2f (on ground %.0f, eye %.2f)",
                                    f, before.x, before.z, before.f, g0, before.on_ground ? 1.0 : 0.0, before.camera_y - before.f, w.x, w.z, w.f,
                                    w.on_ground ? 1.0 : 0.0, w.camera_y - w.f);
                    }
                    was_free = fr;
                }
                const TerrainPreview::WalkTri* hit = nullptr;
                const double d = mesh.distance({w.x, w.camera_y, w.z}, 2.0, &hit);
                if (d < eye_min) {
                    eye_min = d;
                    const double g = static_cast<double>(terrain::ground_drawn(scene.field, static_cast<float>(w.x), static_cast<float>(w.z)));
                    worst = std::string(terrain::obstacle_word(hit != nullptr ? hit->what : o.shape.what)) + " at " + fmt("%.1f", hit != nullptr ? hit->ox : o.shape.ox) +
                            " " + fmt("%.1f", hit != nullptr ? hit->oz : o.shape.oz) + ", direction " + std::to_string(k) + ", frame " + std::to_string(f) +
                            ", feet " + fmt("%.2f", w.f - g) + " m above the ground" + (w.on_ground ? "" : " (in the air)") + ", eye " + fmt("%.2f", w.camera_y - w.f) +
                            " above the feet";
                    worst += trace;
                    const terrain::WalkWorld ww = preview.walk_world();
                    const terrain::Body b = walker_body(w, ww.collide.radius);
                    worst += fmt("; body %.2f to %.2f free ", b.f - g, b.head - g) + (terrain::free_at(ww.collide, terrain::WalkVec2{w.x, w.z}, b) ? "yes" : "no");
                    if (hit != nullptr) {
                        worst += fmt("; triangle y %.2f %.2f %.2f above the ground", hit->a[1] - g, hit->b[1] - g, hit->c[1] - g);
                        if (const std::vector<terrain::Shape>* list = ww.collide.shapes_at(w.x, w.z); list != nullptr) {
                            for (const terrain::Shape& sh : *list) {
                                if (std::abs(sh.ox - hit->ox) > 1e-3 || std::abs(sh.oz - hit->oz) > 1e-3) {
                                    continue;
                                }
                                worst += "; its shape";
                                if (sh.slabs) {
                                    for (const terrain::Slab& sl : *sh.slabs) {
                                        if (sl.y1 > w.camera_y - 0.3 && sl.y0 < w.camera_y + 0.3) {
                                            worst += fmt(", slab %.2f to %.2f edge %.2f pad %.2f", sl.y0 - g, sl.y1 - g,
                                                         terrain::outline_edge_distance(sl.o, terrain::WalkVec2{w.x, w.z}), sl.o.pad) +
                                                     (terrain::outline_holds(sl.o, terrain::WalkVec2{w.x, w.z}) ? " in" : "");
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            const terrain::WalkState& w = preview.walk_state();
            const std::array<double, 2>& back = path[path.size() - 21];
            if (std::hypot(w.x - back[0], w.z - back[1]) < 0.02) {
                // Stopped: the gap from the body's axis (knee to eye) to the drawn surface.
                ++stopped;
                double gap = 1e30;
                for (double y = w.f + terrain::KNEE_M; y <= w.camera_y + 1e-9; y += 0.1) {
                    gap = std::min(gap, mesh.distance({w.x, y, w.z}, 3.0));
                }
                gap_max = std::max(gap_max, gap);
                gap_sum += gap;
                far_short += gap > 0.6 ? 1 : 0;
            }
        }
    }
    const godot::String r280 = to_godot(std::to_string(trees) + " trees and " + std::to_string(rocks) + " rocks, " + std::to_string(runs) + " runs (" +
                                        std::to_string(mesh.tris.size()) + " triangles): the eye's least distance to the drawn mesh " +
                                        fmt("%.3f", eye_min) + " m (" + worst + "); stopped in " + std::to_string(stopped) + ", gap to the surface mean " +
                                        fmt("%.2f", stopped > 0 ? gap_sum / stopped : 0.0) + ", max " + fmt("%.2f", gap_max) + " m, " +
                                        std::to_string(far_short) + " above 0.6 m");
    c.check(runs > 0 && eye_min >= 0.30 && far_short * 10 <= stopped, "T280 " + r280);

    // --- T281, T282: onto a rock within the jump's reach, not onto one out of it.
    const TriSet rock_mesh(preview.walk_mesh_triangles(x0, z0, 72.0, false));
    int misses_shown = 0;
    const auto jump_onto = [&](const Obstacle& o, int k, bool& on_top, double& top_err, double& top_above) {
        on_top = false;
        top_err = 0.0;
        top_above = 0.0;
        if (!approach(preview, o.shape, k, 1.5)) {
            return false;
        }
        bool jumped = false, landed = false, on_rock_at_take_off = false;
        double take_off = 0.0, apex = -1e30, take_x = 0.0, take_z = 0.0, land_x = 0.0, land_z = 0.0, land_f = 0.0;
        std::string trace;
        int still = 0;
        double px = preview.walk_state().x, pz = preview.walk_state().z;
        for (int f = 0; f < 240; ++f) {
            terrain::WalkInput in;
            const terrain::WalkState& w0 = preview.walk_state();
            // W until the jump has landed (then stand where it landed); the
            // jump when pressed against the rock (or after 1.5 s).
            landed = landed || (jumped && w0.on_ground);
            in.keys.w = f < 150 && !landed;
            // A player keeps the rock in front: turn to its centre until the jump.
            if (!jumped) {
                const double want = std::atan2(o.shape.ox - w0.x, -(o.shape.oz - w0.z)) * 180.0 / 3.14159265358979323846;
                in.yaw_deg = std::remainder(want - w0.heading_deg, 360.0);
            }
            // Pressed: slowed below 1 m/s by the rock (sliding round it counts).
            still = std::hypot(w0.x - px, w0.z - pz) < 1.0 * R3_DT ? still + 1 : 0;
            px = w0.x;
            pz = w0.z;
            in.keys.space = !jumped && w0.on_ground && (still >= 3 || f == 90);
            if (in.keys.space) {
                const double under = terrain::rock_top(*o.shape.rock, w0.x, w0.z);
                on_rock_at_take_off = std::isfinite(under) && under > w0.f - 0.05;
                take_off = w0.f;
                take_x = w0.x;
                take_z = w0.z;
            }
            jumped = jumped || in.keys.space;
            if (jumped) {
                apex = std::max(apex, w0.f);
            }
            std::uint64_t q = 0;
            (void)preview.walk_check_step(in, R3_DT, q);
            const terrain::WalkState& w1 = preview.walk_state();
            if (jumped && f % 3 == 0 && trace.size() < 1500) {
                const double rt = terrain::rock_top(*o.shape.rock, w1.x, w1.z);
                trace += fmt(" [%.0f: d %.2f f %.2f top %.2f v %.1f", f, std::hypot(w1.x - o.shape.ox, w1.z - o.shape.oz), w1.f - take_off,
                             std::isfinite(rt) ? rt - take_off : -9.0, std::hypot(w1.vx, w1.vz)) +
                         (w1.on_ground ? " g" : "") + (in.keys.w ? " W]" : "]");
            }
            if (jumped && !on_top && w1.on_ground && w1.f > take_off + 0.4 && std::isfinite(terrain::rock_top(*o.shape.rock, w1.x, w1.z))) {
                on_top = true;  // landed on it
                land_x = w1.x;
                land_z = w1.z;
                land_f = w1.f;
            }
        }
        const terrain::WalkState& w = preview.walk_state();
        top_above = o.shape.y_hi - take_off;
        if (on_rock_at_take_off) {
            return false;  // walked onto it from higher ground: no jump to judge
        }
        if (!on_top && top_above >= 0.8 && top_above <= 1.6 && misses_shown < 3) {
            ++misses_shown;
            TerrainChecker::info("T281 trace:" + to_godot(trace));
            TerrainChecker::info("T281 miss: rock " + to_godot(fmt("%.1f %.1f", o.shape.ox, o.shape.oz)) + " direction " + godot::String::num_int64(k) +
                                 to_godot(fmt(": took off %.2f m from its centre at %.2f, rock top %.2f above that; apex %.2f above take-off; ended %.2f m from the centre, feet ",
                                              std::hypot(take_x - o.shape.ox, take_z - o.shape.oz), take_off - o.ground, o.shape.y_hi - take_off, apex - take_off,
                                              std::hypot(w.x - o.shape.ox, w.z - o.shape.oz)) +
                                          fmt("%.2f above the rock's ground", w.f - o.ground) + (w.on_ground ? "" : " in the air")));
        }
        if (on_top) {
            // Where it landed, against the drawn rock: the highest triangle
            // under the feet within one top bin (0.2 m) of their centre (a
            // body may stand with its centre just past an edge).
            top_err = 1e30;
            for (int a = -1; a < 8; ++a) {
                const double px2 = a < 0 ? land_x : land_x + 0.2 * std::cos(a * 0.785398163397448), pz2 = a < 0 ? land_z : land_z + 0.2 * std::sin(a * 0.785398163397448);
                double drawn = static_cast<double>(terrain::ground_drawn(scene.field, static_cast<float>(px2), static_cast<float>(pz2)));
                for (const auto& t : rock_mesh.tris) {
                    const double y = vertical_hit(t, px2, pz2);
                    if (y <= land_f + 0.5) {
                        drawn = std::max(drawn, y);
                    }
                }
                top_err = std::min(top_err, std::abs(land_f - drawn));
            }
        }
        return true;
    };
    // Each try is judged by the rock's top above the ground it took off from
    // (a rock on a slope is in reach from above and out of it from below).
    int reach_rocks = 0, reach_tries = 0, reach_on = 0, high_rocks = 0, high_tries = 0, high_on = 0;
    double err_max = 0.0;
    std::vector<Obstacle> wide = obstacles_near(preview, x0, z0, 64.0);
    for (const Obstacle& o : wide) {
        if (o.shape.kind != terrain::Shape::Kind::rock || !o.shape.rock || o.shape.what == terrain::ObstacleWhat::wood || o.shape.r > 4.0 || o.rise < 0.6) {  // r5: stumps and logs are T288's
            continue;
        }
        if (reach_rocks >= 4 && high_rocks >= 3) {
            break;
        }
        bool any_reach = false, any_high = false;
        for (int k = 0; k < 16; k += 2) {
            bool on = false;
            double err = 0.0, above = 0.0;
            if (!jump_onto(o, k, on, err, above)) {
                continue;
            }
            if (above >= 0.8 && above <= 1.6 && reach_rocks < 4) {
                any_reach = true;
                ++reach_tries;
                reach_on += on ? 1 : 0;
                err_max = on ? std::max(err_max, std::abs(err)) : err_max;
            } else if (o.rise_min >= 2.2 && high_rocks < 3) {
                any_high = true;
                ++high_tries;
                high_on += on ? 1 : 0;
            }
        }
        reach_rocks += any_reach ? 1 : 0;
        high_rocks += any_high ? 1 : 0;
    }
    if (reach_tries > 0) {
        c.check(reach_on * 2 >= reach_tries && err_max <= 0.15,
                "T281 onto rocks 0.8 to 1.6 m above the take-off with a jump: " + godot::String::num_int64(reach_on) + " of " + godot::String::num_int64(reach_tries) +
                    " tries on " + godot::String::num_int64(reach_rocks) + " rocks stand on the top (feet within " + to_godot(fmt("%.3f", err_max)) +
                    " m of the drawn surface within 0.2 m of where they land)");
    } else {
        TerrainChecker::info("T281 no rock 0.8 to 1.6 m high within 64 m of the start (the unit tests U424 and U425 cover it)");
    }
    if (high_tries > 0) {
        c.check(high_on == 0, "T282 onto rocks 2.2 m or more above the ground all round with a jump: " + godot::String::num_int64(high_on) + " of " +
                                  godot::String::num_int64(high_tries) + " tries on " + godot::String::num_int64(high_rocks) + " rocks");
    } else {
        TerrainChecker::info("T282 no rock 2.2 m or higher within 64 m of the start (the unit test U425 covers it)");
    }

    // --- T283: the eye over deep water.
    {
        const std::array<int, 2> sc = preview.walk_cell_of(x0, z0);
        const int n = scene.layout->n;
        bool found = false;
        for (int r = 0; r <= 400 && !found; r += 2) {
            for (int dy = -r; dy <= r && !found; dy += 2) {
                for (int dx = -r; dx <= r && !found; dx += 2) {
                    if (std::max(std::abs(dx), std::abs(dy)) != r) {
                        continue;
                    }
                    const int cx = sc[0] + dx, cy = sc[1] + dy;
                    if (cx < 0 || cy < 0 || cx >= n || cy >= n) {
                        continue;
                    }
                    const terrain::Vec2 p = terrain::cell_to_world(*scene.layout, cx, cy);
                    const std::optional<float> level = preview.water_level_at(p.x, p.z);
                    if (!level || *level - terrain::ground_drawn(scene.field, p.x, p.z) < 3.0f) {
                        continue;
                    }
                    found = true;
                    (void)preview.walk_check_place(static_cast<double>(p.x), static_cast<double>(p.z), 0.0);
                    double low = 1e30;
                    for (int f = 0; f < 120; ++f) {
                        terrain::WalkInput in;
                        in.keys.w = f < 60;
                        std::uint64_t q = 0;
                        (void)preview.walk_check_step(in, R3_DT, q);
                        const terrain::WalkState& w = preview.walk_state();
                        const std::optional<float> lv = preview.water_level_at(static_cast<float>(w.x), static_cast<float>(w.z));
                        if (lv && *lv - terrain::ground_drawn(scene.field, static_cast<float>(w.x), static_cast<float>(w.z)) > 2.0f) {
                            low = std::min(low, w.camera_y - static_cast<double>(*lv));
                        }
                    }
                    c.check(low >= 0.95 && low < 1.2, "T283 the eye over deep water (cell " + godot::String::num_int64(cx) + " " +
                                                          godot::String::num_int64(cy) + "): at least " + to_godot(fmt("%.2f", low)) + " m above the surface");
                }
            }
        }
        if (!found) {
            TerrainChecker::info("T283 no water 3 m deep within 400 cells of the start (the unit test U426 covers it)");
        }
    }

    // --- T284: the tour text, shown with the texts hidden, gone after its time.
    {
        const std::array<int, 2> sc = preview.walk_cell_of(x0, z0);
        const terrain::TourParse tour = terrain::parse_tour("first stop: --at " + std::to_string(sc[0]) + " " + std::to_string(sc[1]) +
                                                            "\nsecond stop: --at " + std::to_string(sc[0]) + " " + std::to_string(sc[1]) + " --above 40\n");
        preview.walk_check_tour(tour.places);
        preview.walk_check_hide_texts(true);
        const bool stepped = preview.walk_check_tour_step(1);
        const bool shown = preview.tour_text_shown();
        const std::string text = preview.tour_text_now();
        godot::Label* label = preview.tour_label();
        const int size = label != nullptr ? label->get_theme_font_size("font_size") : 0;
        const double secs = terrain::tour_text_seconds(text);  // r19: 8 s for a short text
        preview.walk_check_tour_age(secs - 0.1);
        const bool still = preview.tour_text_shown();
        preview.walk_check_tour_age(secs + 1.6);
        const bool gone = !preview.tour_text_shown();
        preview.walk_check_tour_step(1);
        const std::string second = preview.tour_text_now();
        preview.walk_check_hide_texts(false);
        c.check(stepped && shown && text == "1/2 first stop" && size >= 40 && still && gone && second == "2/2 second stop",
                "T284 the tour text with the texts hidden: '" + to_godot(text) + "', then '" + to_godot(second) + "', font " +
                    godot::String::num_int64(size) + ", shown at 7.9 s " + (still ? "yes" : "no") + ", gone at 9.6 s " + (gone ? "yes" : "no"));
    }

    // --- T286 (r3, the walk through a ruin, 2026-12-17): the marker models
    // are solids. The nearest settlement or ruin model to the start, walked
    // into from 16 directions (every other sprinting) and stood at its
    // parts' centres: the eye at least 0.30 m from the model's triangles
    // and never inside a part below its top + EYE_MIN_ABOVE.
    {
        const terrain::Marker3D* best = nullptr;
        double best_d = 1e30;
        for (const terrain::Marker3D& m : preview.markers()) {
            const bool town = m.rec.kind == terrain::MarkerKind::settlement || m.rec.kind == terrain::MarkerKind::ruin ||
                              m.rec.kind == terrain::MarkerKind::old_ruin;
            const double d = std::hypot(static_cast<double>(m.X) - x0, static_cast<double>(m.Z) - z0);
            if (town && d < best_d) {
                best = &m;
                best_d = d;
            }
        }
        if (best == nullptr) {
            TerrainChecker::info("T286 no settlement or ruin model in the world (the unit test U431 covers it)");
        } else {
            const terrain::Marker3D m = *best;
            const double mx = static_cast<double>(m.X), mz = static_cast<double>(m.Z);
            const double reach = terrain::marker_reach(m.rec);
            std::vector<TerrainPreview::WalkTri> near_tris = preview.walk_mesh_triangles(mx, mz, reach + 8.0, false);
            std::vector<TerrainPreview::WalkTri> own;
            for (const auto& t : near_tris) {
                if (t.what == terrain::ObstacleWhat::marker && t.ox == mx && t.oz == mz) {
                    own.push_back(t);
                }
            }
            const TriSet model_mesh(std::move(own));
            // The model's solids, from the walk's own cells.
            std::vector<terrain::Shape> solids;
            {
                const std::array<int, 2> mc = preview.walk_cell_of(mx, mz);
                const int k = static_cast<int>(std::ceil(reach / 16.0));
                std::set<std::pair<double, double>> seen;
                for (auto& [key, shapes] : preview.walk_build_block(mc[0] - k, mc[1] - k, mc[0] + k, mc[1] + k, false)) {
                    (void)key;
                    for (const terrain::Shape& sh : shapes) {
                        if (sh.what == terrain::ObstacleWhat::marker && sh.rock && seen.insert({sh.ox, sh.oz}).second &&
                            std::hypot(sh.ox - mx, sh.oz - mz) <= reach) {
                            solids.push_back(sh);
                        }
                    }
                }
            }
            double low = 1e30;
            int inside = 0, frames = 0, places = 0;
            const auto look = [&]() {
                const terrain::WalkState& w = preview.walk_state();
                low = std::min(low, model_mesh.distance({w.x, w.camera_y, w.z}, 2.0));
                for (const terrain::Shape& sh : solids) {
                    if (terrain::outline_holds(sh.rock->above.front(), terrain::WalkVec2{w.x, w.z}) &&
                        w.camera_y < terrain::rock_top(*sh.rock, w.x, w.z) + terrain::EYE_MIN_ABOVE) {
                        ++inside;
                        break;
                    }
                }
            };
            for (std::size_t i = 0; i < solids.size() && places < 24; i += std::max<std::size_t>(1, solids.size() / 24)) {
                (void)preview.walk_check_place(solids[i].ox, solids[i].oz, 0.0);
                look();
                ++places;
            }
            for (int k = 0; k < 16; ++k) {
                const double a = 2.0 * 3.14159265358979323846 * k / 16.0;
                (void)preview.walk_check_place(mx + std::sin(a) * (reach + 4.0), mz - std::cos(a) * (reach + 4.0), std::fmod(180.0 + 22.5 * k, 360.0));
                for (int f = 0; f < 480; ++f) {
                    terrain::WalkInput in;
                    in.keys.w = true;
                    in.keys.ctrl = (k % 2) == 1;
                    std::uint64_t q = 0;
                    (void)preview.walk_check_step(in, R3_DT, q);
                    look();
                    ++frames;
                }
            }
            const std::array<int, 2> mc = preview.walk_cell_of(mx, mz);
            c.check(!solids.empty() && inside == 0 && low >= 0.30,
                    "T286 the marker model '" + to_godot(m.rec.name) + "' (" + to_godot(m.rec.kind_word) + ", cell " + godot::String::num_int64(mc[0]) + " " +
                        godot::String::num_int64(mc[1]) + "): " + godot::String::num_int64(static_cast<int64_t>(solids.size())) + " solids, " +
                        godot::String::num_int64(places) + " placements and " + godot::String::num_int64(frames) + " frames walked into it, the eye inside a part " +
                        godot::String::num_int64(inside) + " times, at least " + to_godot(fmt("%.2f", low)) + " m from its triangles");
        }
    }
}

void run_walk_checks_r3(TerrainPreview& preview, TerrainChecker& c, double x0, double z0);
void run_walk_jump_check(TerrainPreview& preview, TerrainChecker& c, double x0, double z0);

void run_walk_checks(TerrainPreview& preview, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const terrain::FlyState start = preview.start_state();
    const double x0 = static_cast<double>(start.x), z0 = static_cast<double>(start.z);
    const std::array<int, 2> start_cell = preview.walk_cell_of(x0, z0);
    TerrainChecker::info(godot::String("walk check from cell ") + godot::String::num_int64(start_cell[0]) + " " +
                         godot::String::num_int64(start_cell[1]));
    if (preview.option_given("--walk-check-jump")) {
        run_walk_jump_check(preview, c, x0, z0);  // r9: T292 alone
        return;
    }
    if (preview.option_given("--walk-check-rocks")) {
        run_walk_rock_check(preview, c, x0, z0);  // r4: T287 alone
        return;
    }
    if (preview.option_given("--walk-check-wood")) {
        run_walk_wood_check(preview, c, x0, z0);  // r5: T288 and T289 alone
        return;
    }

    // --- T250 and T253: eight headings, 15 s each, W held, no jumps.
    constexpr double DT = 1.0 / 60.0;
    constexpr int FRAMES = 900;
    Motion walk, old, on_rocks;
    int rock_frames = 0;
    bool eye_ok = true, outside_ok = true, progress_ok = true;
    double eye_low = 1e30, progress_min = 1e30;
    std::uint64_t q_sum = 0, q_max = 0, q_n = 0, place_max = 0;
    std::uint64_t first_place = 0;
    for (int h = 0; h < 8; ++h) {
        const double heading = 45.0 * h;
        const terrain::FreeResult r = preview.walk_check_place(x0, z0, heading);
        (void)r;
        place_max = std::max(place_max, preview.walk_place_build_usec());
        if (h == 0) {
            first_place = preview.walk_place_build_usec();
        }
        const terrain::WalkState& s = preview.walk_state();
        const double sx = s.x, sz = s.z;
        std::vector<double> ys{s.camera_y}, olds;
        std::vector<char> plain{1};  // r3: on the plain ground (not on a rock, not in the air) for the view's lag after it
        int since_rock = 1000;
        olds.push_back(static_cast<double>(terrain::fly_floor_ground(terrain::ground_top(scene.field, static_cast<float>(s.x), static_cast<float>(s.z)),
                                                                     preview.water_level_at(static_cast<float>(s.x), static_cast<float>(s.z)),
                                                                     terrain::GROUND_MARGIN)));
        const terrain::WalkWorld world = preview.walk_world();
        for (int f = 0; f < FRAMES; ++f) {
            terrain::WalkInput in;
            in.keys.w = true;
            std::uint64_t q = 0;
            (void)preview.walk_check_step(in, DT, q);
            q_sum += q;
            q_max = std::max(q_max, q);
            ++q_n;
            const terrain::WalkState& w = preview.walk_state();
            ys.push_back(w.camera_y);
            const bool on_plain = w.on_ground && std::abs(w.f - world.collide.support(w.x, w.z)) < 1e-6;
            since_rock = on_plain ? since_rock + 1 : 0;
            plain.push_back(since_rock * DT >= 4.0 * terrain::VIEW_TAU ? 1 : 0);
            rock_frames += on_plain ? 0 : 1;
            const auto fx = static_cast<float>(w.x), fz = static_cast<float>(w.z);
            // The old fly camera pressed onto its floor on the same path
            // (ground_top + 2 m: the steps of section 3).
            olds.push_back(static_cast<double>(terrain::fly_floor_ground(terrain::ground_top(scene.field, fx, fz), preview.water_level_at(fx, fz),
                                                                         terrain::GROUND_MARGIN)));
            const double above = w.camera_y - static_cast<double>(terrain::ground_drawn(scene.field, fx, fz));
            eye_low = std::min(eye_low, above);
            eye_ok = eye_ok && above >= 1.2;
            outside_ok = outside_ok && terrain::shape_holding(world.collide, terrain::WalkVec2{w.x, w.z}, walker_body(w, world.collide.radius)) == nullptr;
        }
        const terrain::WalkState& e = preview.walk_state();
        const double dist = std::hypot(e.x - sx, e.z - sz);
        progress_min = std::min(progress_min, dist / (terrain::WALK_MPS * DT * FRAMES));
        progress_ok = progress_ok && dist >= 0.6 * terrain::WALK_MPS * DT * FRAMES;
        walk.add(ys, DT, plain);
        old.add(olds, DT, plain);
        on_rocks.add(ys, DT);
    }
    c.check(walk.p99() <= 6.0 && walk.max() <= 20.0, "T250 the walk's eye on the plain ground: " + to_godot(walk.text()));
    // r3: rocks are stood on (steps of up to 0.6 m, falls off their edges at gravity): information.
    TerrainChecker::info("T250 with the frames on rocks and in the air (" + godot::String::num_int64(rock_frames) + " frames, information): " +
                         to_godot(on_rocks.text()));
    TerrainChecker::info("T250 the old fly camera's floor on the same paths (information): " + to_godot(old.text()));
    c.check(eye_ok, "T250 eye at least 1.2 m above the drawn ground (lowest " + to_godot(fmt("%.2f", eye_low)) + " m)");
    c.check(outside_ok, "T250 no frame inside a blocking shape");
    c.check(progress_ok, "T250 progress at least 60 % of the straight distance on every heading (least " +
                             to_godot(fmt("%.0f", 100.0 * progress_min)) + " %)");
    const double q_mean_ms = q_n > 0 ? static_cast<double>(q_sum) / static_cast<double>(q_n) / 1000.0 : 0.0;
    const double q_max_ms = static_cast<double>(q_max) / 1000.0;
    const double place_ms = static_cast<double>(first_place) / 1000.0;
    const godot::String budget = to_godot("query mean " + fmt("%.4f", q_mean_ms) + " ms, max " + fmt("%.3f", q_max_ms) + " ms over " +
                                          std::to_string(q_n) + " frames; 3 x 3 build at the first placement " + fmt("%.2f", place_ms) +
                                          " ms (largest " + fmt("%.2f", static_cast<double>(place_max) / 1000.0) + " ms); cells cached " +
                                          std::to_string(preview.walk_cells_cached()));
    if (BUDGET_ENFORCED) {
        c.check(q_mean_ms <= 0.05 && q_max_ms <= 0.2 && place_ms <= 15.0, "T253 budget: " + budget);
    } else {
        TerrainChecker::info("T253 budget (debug build, not enforced): " + budget);
    }

    // --- T251: the shapes match what is drawn (near cell of the start, the
    // 5 x 5 cells round it).
    const int m = preview.near_grid_side();
    if (!scene.v9 || m <= 0) {
        TerrainChecker::info("T251 skipped: not the V3D-09 near tier");
    } else {
        const auto in_area = [&](double X, double Z) {
            const std::array<int, 2> k = preview.walk_cell_of(X, Z);
            return std::abs(k[0] - start_cell[0]) <= 2 && std::abs(k[1] - start_cell[1]) <= 2;
        };
        std::vector<std::array<double, 2>> drawn;
        std::set<int> quads;
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                quads.insert(((start_cell[1] + dy) / 16) * m + (start_cell[0] + dx) / 16);
            }
        }
        const RealModelSet& models = preview.real_models();
        for (const int q : quads) {
            for (const auto& [index, buf] : preview.near_v9_sets_now(q)) {
                const VariantModel& vm = models.variants[static_cast<std::size_t>(index)];
                if (vm.stems.empty()) {
                    continue;  // shrubs and rocks do not block
                }
                for (std::size_t k = 0; k + 16 <= buf.size(); k += 16) {
                    const double X = static_cast<double>(buf[k + 3]), Z = static_cast<double>(buf[k + 11]);
                    if (in_area(X, Z)) {
                        drawn.push_back({X, Z});
                    }
                }
            }
        }
        // Placeholder picks are drawn by the placeholder sets or the far tier.
        float f[16];
        std::size_t placeholders = 0;
        for (const terrain::Candidate& cand : terrain::place_candidates(preview.vegetation_inputs(), start_cell[0] - 2, start_cell[1] - 2,
                                                                        start_cell[0] + 3, start_cell[1] + 3)) {
            if (!terrain::tree_kind_blocks(cand.kind)) {
                continue;
            }
            const NearPick pick = near_pick(preview.vegetation_inputs(), preview.species_world(), scene.caps, models, 0, cand, f);
            if (pick.out == NearPick::Out::placeholder && in_area(static_cast<double>(cand.instance.x), static_cast<double>(cand.instance.z))) {
                drawn.push_back({static_cast<double>(cand.instance.x), static_cast<double>(cand.instance.z)});
                ++placeholders;
            }
        }
        std::vector<std::array<double, 2>> owners;
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                for (const terrain::Shape& s : preview.walk_build_cell(start_cell[0] + dx, start_cell[1] + dy, true)) {
                    // r5: a stump or log is low wood (16.1), its shape a rock solid at the same instance.
                    if ((s.what != terrain::ObstacleWhat::tree && s.what != terrain::ObstacleWhat::wood) || !in_area(s.ox, s.oz)) {
                        continue;
                    }
                    bool seen = false;
                    for (const auto& o : owners) {
                        seen = seen || (o[0] == s.ox && o[1] == s.oz);
                    }
                    if (!seen) {
                        owners.push_back({s.ox, s.oz});
                    }
                }
            }
        }
        const auto near_any = [](const std::array<double, 2>& p, const std::vector<std::array<double, 2>>& set) {
            for (const auto& q : set) {
                if (std::hypot(p[0] - q[0], p[1] - q[1]) <= 0.05) {
                    return true;
                }
            }
            return false;
        };
        std::size_t no_shape = 0, no_tree = 0;
        for (const auto& d : drawn) {
            no_shape += near_any(d, owners) ? 0u : 1u;
        }
        for (const auto& o : owners) {
            no_tree += near_any(o, drawn) ? 0u : 1u;
        }
        c.check(!drawn.empty() && no_shape == 0 && no_tree == 0,
                "T251 the stem circles match the drawn trees: " + godot::String::num_int64(static_cast<int64_t>(drawn.size())) + " drawn (" +
                    godot::String::num_int64(static_cast<int64_t>(placeholders)) + " placeholders), " +
                    godot::String::num_int64(static_cast<int64_t>(owners.size())) + " with circles; without a circle " +
                    godot::String::num_int64(static_cast<int64_t>(no_shape)) + ", circles without a tree " +
                    godot::String::num_int64(static_cast<int64_t>(no_tree)));
    }

    // --- T252: placements. A cell centre in a trunk or boulder near the start.
    {
        const terrain::WalkWorld world = preview.walk_world();
        bool found = false;
        const int n = scene.layout->n;
        for (int r = 0; r <= 40 && !found; ++r) {
            for (int dy = -r; dy <= r && !found; ++dy) {
                for (int dx = -r; dx <= r && !found; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dy)) != r) {
                        continue;
                    }
                    const int cx = start_cell[0] + dx, cy = start_cell[1] + dy;
                    if (cx < 0 || cy < 0 || cx >= n || cy >= n) {
                        continue;
                    }
                    const terrain::Vec2 w = terrain::cell_to_world(*scene.layout, cx, cy);
                    // r3: held as the walker would be, standing on the ground's support there.
                    const terrain::Body here = terrain::body_at(world.collide.support(static_cast<double>(w.x), static_cast<double>(w.z)), world.collide.radius);
                    const terrain::Shape* held = terrain::shape_holding(world.collide, terrain::WalkVec2{static_cast<double>(w.x), static_cast<double>(w.z)}, here);
                    if (held == nullptr || held->what == terrain::ObstacleWhat::rock) {
                        continue;
                    }
                    found = true;
                    const terrain::FreeResult res = preview.walk_check_place(static_cast<double>(w.x), static_cast<double>(w.z), 0.0);
                    const terrain::WalkState& s = preview.walk_state();
                    const bool out = terrain::shape_holding(world.collide, terrain::WalkVec2{s.x, s.z}, walker_body(s, world.collide.radius)) == nullptr;
                    c.check(res.found && res.moved > 0.0 && out,
                            "T252 cell " + godot::String::num_int64(cx) + " " + godot::String::num_int64(cy) + " (centre in a " +
                                terrain::obstacle_word(held->what) + "): " + to_godot(terrain::walk_free_line(res)));
                }
            }
        }
        if (!found) {
            c.check(false, "T252 no cell centre in a trunk or boulder within 40 cells of the start");
        }
        const terrain::TourParse tour = terrain::parse_tour("on foot: --at " + std::to_string(start_cell[0]) + " " + std::to_string(start_cell[1]) +
                                                            "\nhigh: --at " + std::to_string(start_cell[0]) + " " + std::to_string(start_cell[1]) +
                                                            " --above 30\nlow: --at " + std::to_string(start_cell[0]) + " " +
                                                            std::to_string(start_cell[1]) + " --above 2.2 --heading 90\n");
        bool modes = tour.error.empty() && tour.places.size() == 3;
        std::string got;
        for (const terrain::TourPlace& p : tour.places) {
            preview.walk_tour_place(p);
            got += preview.walk_state().mode == terrain::WalkMode::walk ? " walk" : " fly";
        }
        modes = modes && got == " walk fly walk";
        c.check(modes, "T252 a tour of a walk, a fly (--above 30) and a walk (--above 2.2) stop gives:" + to_godot(got));
    }
    run_walk_checks_r3(preview, c, x0, z0);
    run_walk_rock_check(preview, c, x0, z0);  // r4
    run_walk_wood_check(preview, c, x0, z0);  // r5
}

}  // namespace unmapped
