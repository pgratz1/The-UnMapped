// V3D-15 r5 (Paul's run of 2026-12-18, spec 16.1 and 16.2): T288, stumps and
// logs to stand on, and T289, thin wood that does not block. Both compare
// r4's rules (the stump as a tree's slabs, every piece of bark blocking)
// with r5's on the same places, and measure the feet and the eye against
// the drawn triangles. With --walk-check-wood they run alone.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/species.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

constexpr double DT = 1.0 / 60.0;
constexpr double PI = 3.14159265358979323846;
constexpr int WOOD_WANTED = 12;
constexpr int TREES_WANTED = 20;
constexpr double STEM_PASS_M = 0.15;  // r6 T291: closer to a tree's foot than this is through its stem

godot::String gs(const std::string& t) { return godot::String::utf8(t.c_str(), static_cast<int64_t>(t.size())); }

template <typename... A>
std::string fmt(const char* f, A... a) {
    char buf[600];
    std::snprintf(buf, sizeof buf, f, a...);
    return buf;
}

using Tri = TerrainPreview::WalkTri;
using Key = std::pair<double, double>;

// The highest of the triangles over (x, z) (-infinity: none).
double drawn_top(const std::vector<const Tri*>& tris, double x, double z) {
    double t = -std::numeric_limits<double>::infinity();
    for (const Tri* w : tris) {
        t = std::max(t, terrain::triangle_vertical_hit(w->a, w->b, w->c, x, z));
    }
    return t;
}

// The highest drawn top under the body (its centre and 16 points at half and the whole radius r).
double drawn_top_under(const std::vector<const Tri*>& tris, double x, double z, double r) {
    double t = drawn_top(tris, x, z);
    for (int a = 0; a < 8; ++a) {
        const double ang = a * 3.14159265358979323846 / 4.0;
        for (const double k : {0.5, 1.0}) {
            t = std::max(t, drawn_top(tris, x + std::sin(ang) * r * k, z - std::cos(ang) * r * k));
        }
    }
    return t;
}

// How far the feet are from the drawn surface they stand on: the top at the
// centre, or (perched on a rim after a fall) the highest top under the body.
double feet_off(const std::vector<const Tri*>& tris, double f, double x, double z, double r) {
    return std::min(std::abs(f - drawn_top(tris, x, z)), std::abs(f - drawn_top_under(tris, x, z, r)));
}

double tri_distance(const std::vector<const Tri*>& tris, const std::array<double, 3>& p) {
    double best = 1e30;
    for (const Tri* w : tris) {
        best = std::min(best, terrain::point_triangle_distance(p, w->a, w->b, w->c));
    }
    return best;
}


// The shapes of the walk's cells within R of (x, z), one per owner.
std::vector<terrain::Shape> shapes_near(TerrainPreview& preview, double x, double z, double R) {
    const std::array<int, 2> cc = preview.walk_cell_of(x, z);
    const int k = static_cast<int>(std::ceil(R / 16.0));
    std::vector<terrain::Shape> out;
    std::set<Key> seen;
    for (auto& [key, shapes] : preview.walk_build_block(cc[0] - k, cc[1] - k, cc[0] + k, cc[1] + k, true, false)) {
        (void)key;
        for (const terrain::Shape& s : shapes) {
            if (std::hypot(s.ox - x, s.oz - z) <= R && seen.insert({s.ox, s.oz}).second) {
                out.push_back(s);
            }
        }
    }
    std::sort(out.begin(), out.end(), [&](const terrain::Shape& a, const terrain::Shape& b) { return std::hypot(a.ox - x, a.oz - z) < std::hypot(b.ox - x, b.oz - z); });
    return out;
}

struct Approach {
    bool placed = false;
    bool landed = false;   // ends standing on the wood, within 0.1 m of its drawn top
    bool over = false;     // the feet were over the top and above it in the air
    bool thrown = false;   // pushed out sideways (an escape) after coming over it
    bool overshot = false; // over it in the air, carried past by its own speed
    double dev = 0.0;      // the largest |feet - drawn top| standing on it
    int escapes = 0;
    std::string trace;     // diagnosis of a throw
    std::string dev_at;
};

// A walk onto the wood from direction k of 8: W held, a jump when the
// walker is stopped (up to 3), W let go once over the top in the air.
Approach approach_wood(TerrainPreview& preview, const terrain::Shape& s, const std::vector<const Tri*>& tris, int k,
                       const std::function<double(double, double)>& ground) {
    Approach out;
    const double a = 2.0 * PI * k / 8.0 + 0.2;
    const double reach = s.r;
    const double sx = s.ox + std::sin(a) * (reach + 1.5), sz = s.oz - std::cos(a) * (reach + 1.5);
    const terrain::FreeResult r = preview.walk_check_place(sx, sz, std::fmod(a * 180.0 / PI + 180.0, 360.0));
    if (!r.found || r.moved > 0.5) {
        return out;
    }
    out.placed = true;
    bool released = false;
    int jumps = 0;
    double last_x = preview.walk_state().x, last_z = preview.walk_state().z;
    for (int f = 0; f < 240; ++f) {
        const terrain::WalkState& w0 = preview.walk_state();
        const double moved = std::hypot(w0.x - last_x, w0.z - last_z);
        last_x = w0.x;
        last_z = w0.z;
        const double top0 = drawn_top(tris, w0.x, w0.z);
        const bool over_top = std::isfinite(top0) && top0 > ground(w0.x, w0.z) + 0.05;
        // W is let go once the feet are over the wood and level with its top or above (in the air or standing on it).
        released = released || (over_top && w0.f > top0 - 0.1 && w0.f > ground(w0.x, w0.z) + 0.05);
        terrain::WalkInput in;
        in.keys.w = !released && f < 200;
        if (!released && w0.on_ground && f > 5 && moved < 0.3 * terrain::WALK_MPS * DT && jumps < 3) {
            in.keys.space = true;
            ++jumps;
        }
        std::uint64_t q = 0;
        const terrain::WalkEvents ev = preview.walk_check_step(in, DT, q);
        const terrain::WalkState& w = preview.walk_state();
        if (ev.escaped && out.over) {
            ++out.escapes;
        }
        if (ev.escaped && out.trace.size() < 400) {
            out.trace += fmt(" [frame %d escape: %.2f %.2f f %.2f -> %.2f %.2f f %.2f, ground %.2f, top %.2f]", f, last_x, last_z, w0.f, preview.walk_state().x,
                             preview.walk_state().z, preview.walk_state().f, ground(preview.walk_state().x, preview.walk_state().z),
                             drawn_top(tris, last_x, last_z));
        }
        const double top = drawn_top(tris, w.x, w.z);
        const bool on_wood = std::isfinite(top) && top > ground(w.x, w.z) + 0.05;
        out.over = out.over || (!w.on_ground && on_wood && w.f > top);
        if (w.on_ground && on_wood && w.f > ground(w.x, w.z) + 0.05) {
            const double off = feet_off(tris, w.f, w.x, w.z, preview.walk_world().collide.radius);
            if (off > out.dev) {
                out.dev = off;
                out.dev_at = fmt("frame %d at %.2f %.2f: feet %.3f, drawn top %.3f, highest under the body %.3f, walk support %.3f%s", f, w.x, w.z, w.f, top,
                                 drawn_top_under(tris, w.x, w.z, preview.walk_world().collide.radius),
                                 terrain::feet_support(preview.walk_world().collide, w.x, w.z), ev.rim_landed ? ", landed on a rim this frame" : "");
            }
        }
        if (w.on_ground && released && f > 30 && std::hypot(w.vx, w.vz) < 0.05) {
            break;
        }
    }
    const terrain::WalkState& w = preview.walk_state();
    const double top = drawn_top(tris, w.x, w.z);
    const double under = drawn_top_under(tris, w.x, w.z, preview.walk_world().collide.radius);
    (void)under;
    out.landed = w.on_ground && std::isfinite(top) && feet_off(tris, w.f, w.x, w.z, preview.walk_world().collide.radius) <= 0.1 && top > ground(w.x, w.z) + 0.05;
    out.thrown = out.escapes > 0;
    out.overshot = out.over && !out.landed && !out.thrown;
    out.trace += fmt(" end %.2f %.2f f %.2f on ground %d, ground %.2f, top %.2f, released %d, jumps %d", w.x, w.z, w.f, w.on_ground ? 1 : 0, ground(w.x, w.z),
                     top, released ? 1 : 0, jumps);
    return out;
}

}  // namespace

void run_walk_wood_check(TerrainPreview& preview, TerrainChecker& c, double x0, double z0) {
    const TerrainScene& scene = preview.scene();
    const std::function<double(double, double)> ground = [&](double x, double z) {
        return static_cast<double>(terrain::ground_drawn(scene.field, static_cast<float>(x), static_cast<float>(z)));
    };
    // --- T288: stumps and logs.
    preview.walk_check_rules(true, terrain::THICK_WOOD_M);
    std::vector<terrain::Shape> wood;
    double radius = 0.0;
    for (const double R : {48.0, 96.0, 160.0, 240.0, 320.0}) {
        radius = R;
        wood.clear();
        for (const terrain::Shape& s : shapes_near(preview, x0, z0, R)) {
            if (s.what == terrain::ObstacleWhat::wood && s.rock) {
                wood.push_back(s);
            }
        }
        if (wood.size() >= static_cast<std::size_t>(WOOD_WANTED)) {
            break;
        }
    }
    if (wood.size() > static_cast<std::size_t>(WOOD_WANTED)) {
        wood.resize(static_cast<std::size_t>(WOOD_WANTED));
    }
    const std::vector<Tri> mesh = preview.walk_mesh_triangles(x0, z0, radius + 12.0, true);
    std::map<Key, std::vector<const Tri*>> by_owner;
    for (const Tri& t : mesh) {
        by_owner[{t.ox, t.oz}].push_back(&t);
    }
    std::map<int, int> slots;
    int n = 0, placed = 0, landed = 0, thrown = 0, overshot = 0, escapes = 0, jumpable = 0, wood_ok = 0, walked_off = 0;
    int placed_r4 = 0, landed_r4 = 0, thrown_r4 = 0;
    double dev_max = 0.0, rise_lo = 1e30, rise_hi = 0.0, below_max = 0.0;
    std::string worst;
    std::vector<std::pair<terrain::Shape, std::vector<const Tri*>>> runs;
    for (const terrain::Shape& s : wood) {
        const auto it = by_owner.find({s.ox, s.oz});
        if (it == by_owner.end()) {
            TerrainChecker::info(gs(fmt("T288 wood at %.1f %.1f: no drawn triangles (skipped)", s.ox, s.oz)));
            continue;
        }
        runs.emplace_back(s, it->second);
    }
    for (const auto& [s, tris] : runs) {
        ++n;
        ++slots[s.slot];
        const double rise = s.rock->top - ground(s.ox, s.oz);
        rise_lo = std::min(rise_lo, rise);
        rise_hi = std::max(rise_hi, rise);
        const bool can_jump = rise <= 1.4;
        jumpable += can_jump ? 1 : 0;
        int here = 0, here_placed = 0;
        for (int k = 0; k < 8; ++k) {
            const Approach ap = approach_wood(preview, s, tris, k, ground);
            if (!ap.placed) {
                continue;
            }
            ++placed;
            ++here_placed;
            here += ap.landed ? 1 : 0;
            landed += ap.landed ? 1 : 0;
            thrown += ap.thrown ? 1 : 0;
            escapes += ap.escapes;
            overshot += ap.overshot ? 1 : 0;
            if (ap.thrown) {
                TerrainChecker::info(gs(fmt("T288 slot %d at %.1f %.1f (rise %.2f m, r %.2f) direction %d thrown %d:", s.slot, s.ox, s.oz, rise, s.r, k, ap.thrown ? 1 : 0) + ap.trace));
            }
            if (ap.dev > dev_max) {
                dev_max = ap.dev;
                worst = fmt("slot %d at %.1f %.1f (rise %.2f m), direction %d: feet %.3f m from the drawn top, ", s.slot, s.ox, s.oz, rise, k, ap.dev) + ap.dev_at;
            }
        }
        if (!can_jump || (here_placed > 0 && 2 * here >= here_placed)) {
            ++wood_ok;
        } else {
            TerrainChecker::info(gs(fmt("T288 slot %d at %.1f %.1f (rise %.2f m): on top in %d of %d approaches", s.slot, s.ox, s.oz, rise, here, here_placed)));
        }
        // Stood on its highest point and walked off in 4 directions: never under its drawn top.
        double sx = s.ox, sz = s.oz, best = -1e30;
        for (double z = s.oz - s.r; z <= s.oz + s.r; z += 0.1) {
            for (double x = s.ox - s.r; x <= s.ox + s.r; x += 0.1) {
                const double h = terrain::rock_top(*s.rock, x, z);
                if (h > best) {
                    best = h;
                    sx = x;
                    sz = z;
                }
            }
        }
        bool off_all = true;
        for (int k = 0; k < 4; ++k) {
            preview.walk_check_stand(sx, sz, terrain::feet_support(preview.walk_world().collide, sx, sz), 90.0 * k + 20.0);
            for (int f = 0; f < 180; ++f) {
                terrain::WalkInput in;
                in.keys.w = true;
                std::uint64_t q = 0;
                (void)preview.walk_check_step(in, DT, q);
                const terrain::WalkState& w = preview.walk_state();
                const double top = drawn_top(tris, w.x, w.z);
                if (std::isfinite(top)) {
                    below_max = std::max(below_max, top - w.f);
                }
            }
            // Off it, or (stopped by something beyond) still standing on its top.
            const terrain::WalkState& w = preview.walk_state();
            const double t_end = drawn_top(tris, w.x, w.z);
            const bool on_it = std::isfinite(t_end) && t_end > ground(w.x, w.z) + 0.05;
            const bool ok_here = w.on_ground && (!on_it || feet_off(tris, w.f, w.x, w.z, preview.walk_world().collide.radius) <= 0.1);
            if (!ok_here && off_all) {
                TerrainChecker::info(gs(fmt("T288 slot %d at %.1f %.1f: walk off direction %d ends %.2f %.2f f %.2f on ground %d, ground %.2f, drawn top %.2f", s.slot, s.ox,
                                            s.oz, k, w.x, w.z, w.f, w.on_ground ? 1 : 0, ground(w.x, w.z), t_end)));
            }
            off_all = off_all && ok_here;
        }
        walked_off += off_all ? 1 : 0;
        if (!off_all) {
            const terrain::WalkState& w = preview.walk_state();
            TerrainChecker::info(gs(fmt("T288 slot %d at %.1f %.1f: not walked off: ends %.2f %.2f f %.2f on ground %d, ground %.2f, from %.2f %.2f", s.slot, s.ox, s.oz, w.x, w.z,
                                        w.f, w.on_ground ? 1 : 0, ground(w.x, w.z), sx, sz)));
        }
    }
    // r4's rules on the same places (the stump as a tree's slabs), for the contrast.
    preview.walk_check_rules(false, 0.0);
    for (const auto& [s, tris] : runs) {
        for (int k = 0; k < 8; ++k) {
            const Approach ap = approach_wood(preview, s, tris, k, ground);
            placed_r4 += ap.placed ? 1 : 0;
            landed_r4 += ap.landed ? 1 : 0;
            thrown_r4 += ap.thrown ? 1 : 0;
        }
    }
    preview.walk_check_rules(true, terrain::THICK_WOOD_M);
    std::string kinds;
    for (const auto& [slot, count] : slots) {
        kinds += fmt("%s%d %s", kinds.empty() ? "" : ", ", count, slot >= 0 && slot < terrain::SPECIES_SLOTS ? terrain::SPECIES[static_cast<std::size_t>(slot)].name : "?");
        kinds += slot >= 0 && slot < terrain::SPECIES_SLOTS ? fmt(" (slot %d)", slot) : "";
    }
    const std::string line = fmt("%d stumps and logs within %.0f m (%s; %.2f to %.2f m high, %d low enough to jump onto): r5 on top after %d of %d approaches, "
                                 "thrown off %d, carried past by its own speed %d, escapes after the jump %d, feet at most %.3f m from the drawn top standing on it (the top at the centre, or on a rim the highest under the body), at most %.3f m under it walking across, "
                                 "walked off %d of %d; r4 (as a tree) on top after %d of %d, thrown off %d",
                                 n, radius, kinds.c_str(), rise_lo, rise_hi, jumpable, landed, placed, thrown, overshot, escapes, dev_max, below_max, walked_off, n, landed_r4,
                                 placed_r4, thrown_r4);
    c.check(n >= 10 && wood_ok == n && thrown == 0 && dev_max <= 0.1 && below_max <= 0.1 && walked_off == n, "T288 stumps and logs to stand on: " + gs(line));
    if (!worst.empty()) {
        TerrainChecker::info("T288 farthest from the top: " + gs(worst));
    }

    // --- T289: thin wood does not block (20 dead or evil and 20 living trees).
    std::vector<terrain::Shape> before_all;
    double tree_radius = 0.0;
    std::vector<terrain::Shape> dead, living;
    for (const double R : {48.0, 96.0, 160.0, 240.0, 320.0, 400.0}) {
        tree_radius = R;
        preview.walk_check_rules(false, 0.0);
        before_all = shapes_near(preview, x0, z0, R);
        dead.clear();
        living.clear();
        for (const terrain::Shape& s : before_all) {
            if (s.kind != terrain::Shape::Kind::tree || s.slot < 0 || s.slot >= terrain::SPECIES_SLOTS) {
                continue;
            }
            const int kind = terrain::SPECIES[static_cast<std::size_t>(s.slot)].kind;
            if (kind == terrain::DEAD_KIND && dead.size() < static_cast<std::size_t>(TREES_WANTED)) {
                dead.push_back(s);
            } else if ((kind == 0 || kind == 1) && living.size() < static_cast<std::size_t>(TREES_WANTED)) {
                living.push_back(s);
            }
        }
        if (dead.size() >= static_cast<std::size_t>(TREES_WANTED) && living.size() >= static_cast<std::size_t>(TREES_WANTED)) {
            break;
        }
    }
    preview.walk_check_rules(true, terrain::THICK_WOOD_M);
    std::map<Key, terrain::Shape> after;
    std::vector<terrain::WalkVec2> low_wood_at;  // r6 T291: stumps and logs are solids to stand on (16.1), not trees
    for (const terrain::Shape& s : shapes_near(preview, x0, z0, tree_radius)) {
        if (s.kind == terrain::Shape::Kind::tree) {
            after.emplace(Key{s.ox, s.oz}, s);
        } else if (s.what == terrain::ObstacleWhat::wood) {
            low_wood_at.push_back({s.ox, s.oz});
        }
    }
    const std::vector<Tri> blocking = preview.walk_mesh_triangles(x0, z0, tree_radius + 12.0, true);
    std::map<Key, std::vector<const Tri*>> blocking_of;
    for (const Tri& t : blocking) {
        blocking_of[{t.ox, t.oz}].push_back(&t);
    }
    const double r = preview.walk_world().collide.radius;
    bool all_ok = true;
    for (int group = 0; group < 2; ++group) {
        const std::vector<terrain::Shape>& set = group == 0 ? dead : living;
        std::size_t slabs_before = 0, slabs_after = 0;
        int trunk_trees = 0, trunk_runs = 0, trunk_stopped = 0, trunk_kept_out = 0, thin_tries = 0, thin_passed = 0, no_block = 0;
        double eye_min = 1e30, axis_min = 1e30;
        std::string fail_line;
        for (const terrain::Shape& b4 : set) {
            const double g = ground(b4.ox, b4.oz);
            slabs_before += b4.slabs ? b4.slabs->size() : 0;
            const auto it = after.find({b4.ox, b4.oz});
            const terrain::Shape* af = it != after.end() ? &it->second : nullptr;
            slabs_after += af != nullptr && af->slabs ? af->slabs->size() : 0;
            // Blocking wood at body height (knee to head over the ground at the foot) within 1 m of the foot: a trunk.
            bool trunk = false;
            if (af != nullptr && af->slabs) {
                for (const terrain::Slab& sl : *af->slabs) {
                    trunk = trunk || (sl.y1 > g + terrain::KNEE_M + 0.1 && sl.y0 < g + 1.8 && std::hypot(sl.o.cx - b4.ox, sl.o.cz - b4.oz) < 1.0);
                }
            }
            no_block += af == nullptr ? 1 : 0;
            const auto bt = blocking_of.find({b4.ox, b4.oz});
            static const std::vector<const Tri*> none;
            const std::vector<const Tri*>& btris = bt != blocking_of.end() ? bt->second : none;
            if (trunk) {
                ++trunk_trees;
                for (int k = 0; k < 8; ++k) {
                    const double a = 2.0 * PI * k / 8.0 + 0.3;
                    const double ux = -std::sin(a), uz = std::cos(a);  // towards the foot
                    const terrain::FreeResult fr = preview.walk_check_place(b4.ox - ux * 3.0, b4.oz - uz * 3.0, std::fmod(a * 180.0 / PI + 180.0, 360.0));
                    if (!fr.found || fr.moved > 0.5) {
                        continue;
                    }
                    ++trunk_runs;
                    double run_axis = 1e30;
                    for (int f = 0; f < 150; ++f) {
                        terrain::WalkInput in;
                        in.keys.w = true;
                        std::uint64_t q = 0;
                        (void)preview.walk_check_step(in, DT, q);
                        const terrain::WalkState& w = preview.walk_state();
                        eye_min = std::min(eye_min, tri_distance(btris, {w.x, w.camera_y, w.z}));
                        if (f % 2 == 0) {
                            for (const double y : {w.f + terrain::KNEE_M + 0.05, 0.5 * (w.f + terrain::KNEE_M + w.camera_y), w.camera_y}) {
                                run_axis = std::min(run_axis, tri_distance(btris, {w.x, y, w.z}));
                            }
                        }
                    }
                    axis_min = std::min(axis_min, run_axis);
                    // Kept out of the blocking wood: the body's axis (knee to eye) stays at least 0.8 of its radius from it.
                    trunk_kept_out += run_axis >= 0.8 * r ? 1 : 0;
                    const terrain::WalkState& w = preview.walk_state();
                    // Stopped: not past the foot along the way it walked.
                    const double past = (w.x - b4.ox) * ux + (w.z - b4.oz) * uz;
                    trunk_stopped += past < 0.0 ? 1 : 0;  // else it slid round the trunk
                    if (run_axis < 0.8 * r && fail_line.empty()) {
                        fail_line = fmt("slot %d at %.1f %.1f direction %d: the axis %.3f m from blocking wood", b4.slot, b4.ox, b4.oz, k, run_axis);
                    }
                }
            }
            // Thin wood only: a place inside r4's slabs at body height, free under r5's; walked through.
            if (b4.slabs) {
                int tries_here = 0;
                for (const terrain::Slab& sl : *b4.slabs) {
                    if (tries_here >= 2 || sl.y1 < g + terrain::KNEE_M + 0.1 || sl.y0 > g + 1.8) {
                        continue;
                    }
                    const terrain::WalkVec2 p{sl.o.cx, sl.o.cz};
                    const double gp = ground(p.x, p.z);
                    if (std::abs(gp - g) > 0.4) {
                        continue;
                    }
                    const terrain::WalkWorld ww = preview.walk_world();
                    if (!terrain::free_at(ww.collide, p, terrain::body_at(terrain::feet_support(ww.collide, p.x, p.z), r))) {
                        continue;  // thick wood, or something else there
                    }
                    // Across it, at right angles to the line from the foot (not into the trunk).
                    double ux = p.x - b4.ox, uz = p.z - b4.oz;
                    const double ul = std::hypot(ux, uz);
                    if (ul < 0.6) {
                        continue;
                    }
                    const double tx = -uz / ul, tz = ux / ul;
                    const terrain::FreeResult fr = preview.walk_check_place(p.x - tx * 1.5, p.z - tz * 1.5, std::fmod(std::atan2(tx, -tz) * 180.0 / PI + 360.0, 360.0));
                    if (!fr.found || fr.moved > 0.01) {
                        continue;
                    }
                    ++tries_here;
                    ++thin_tries;
                    double gone = -1e30;
                    for (int f = 0; f < 60; ++f) {
                        terrain::WalkInput in;
                        in.keys.w = true;
                        std::uint64_t q = 0;
                        (void)preview.walk_check_step(in, DT, q);
                        const terrain::WalkState& w = preview.walk_state();
                        gone = std::max(gone, (w.x - p.x) * tx + (w.z - p.z) * tz);
                    }
                    thin_passed += gone > 0.5 ? 1 : 0;
                }
            }
        }
        const int trees = static_cast<int>(set.size());
        const std::string tline =
            fmt("%d %s trees within %.0f m: blocking slab pieces per tree %.1f (r4, all bark) -> %.1f (r5, at least %.2f m thick), %d with no blocking wood left; "
                "%d with a trunk at body height, walked into from up to 8 sides: kept out in %d of %d walks (%d stopped, the rest slid round it), the body's axis "
                "at least %.3f m and the eye %.3f m from blocking wood; thin wood only: walked through in %d of %d tries",
                trees, group == 0 ? "dead or evil" : "living", tree_radius, trees > 0 ? static_cast<double>(slabs_before) / trees : 0.0,
                trees > 0 ? static_cast<double>(slabs_after) / trees : 0.0, terrain::THICK_WOOD_M, no_block, trunk_trees, trunk_kept_out, trunk_runs, trunk_stopped,
                axis_min < 1e29 ? axis_min : -1.0, eye_min < 1e29 ? eye_min : -1.0, thin_passed, thin_tries);
        const bool ok = trees >= TREES_WANTED && trunk_runs > 0 && trunk_kept_out == trunk_runs && eye_min >= 0.30 && (thin_tries == 0 || 10 * thin_passed >= 8 * thin_tries);
        all_ok = all_ok && ok;
        c.check(ok, "T289 thin wood does not block: " + gs(tline));
        if (!fail_line.empty()) {
            TerrainChecker::info("T289 into a trunk: " + gs(fail_line));
        }
    }
    (void)all_ok;

    // --- T291 (r6, 16.6): the trunk of every tree slot blocks. For each
    // slot with a tree (not low wood) round the start, the nearest one is
    // walked into at its foot from 4 sides: the body's axis never comes
    // within STEM_PASS_M of the foot, so a thin stem stops the walker or
    // turns it aside; and every such tree has blocking wood at body height.
    {
        std::map<int, terrain::Shape> nearest;
        for (const terrain::Shape& s : before_all) {
            if (s.kind != terrain::Shape::Kind::tree || s.slot < 0 || s.slot >= terrain::SPECIES_SLOTS || !s.slabs) {
                continue;
            }
            const auto it = nearest.find(s.slot);
            const bool low = std::any_of(low_wood_at.begin(), low_wood_at.end(), [&](const terrain::WalkVec2& q) { return std::hypot(q.x - s.ox, q.z - s.oz) < 0.5; });
            if (low) {
                continue;
            }
            if (it == nearest.end() || std::hypot(s.ox - x0, s.oz - z0) < std::hypot(it->second.ox - x0, it->second.oz - z0)) {
                nearest[s.slot] = s;
            }
        }
        int t_slots = 0, t_runs = 0, kept = 0, no_trunk = 0;
        double stem_min = 1e30;
        std::string fail;
        for (const auto& [slot, b4] : nearest) {
            const double g = ground(b4.ox, b4.oz);
            std::vector<const terrain::Slab*> stem;
            for (const terrain::Slab& sl : *b4.slabs) {
                if (sl.y1 > g + terrain::KNEE_M + 0.1 && sl.y0 < g + 1.8 && std::hypot(sl.o.cx - b4.ox, sl.o.cz - b4.oz) < 1.0) {
                    stem.push_back(&sl);
                }
            }
            if (stem.empty()) {
                continue;  // no bark at body height near the foot (a bare-stemmed shrub's crown is higher)
            }
            ++t_slots;
            const auto it = after.find({b4.ox, b4.oz});
            bool trunk = false;
            if (it != after.end() && it->second.slabs) {
                for (const terrain::Slab& sl : *it->second.slabs) {
                    trunk = trunk || (sl.y1 > g + terrain::KNEE_M + 0.1 && sl.y0 < g + 1.8 && std::hypot(sl.o.cx - b4.ox, sl.o.cz - b4.oz) < 1.0);
                }
            }
            if (!trunk) {
                ++no_trunk;
                TerrainChecker::info(gs(fmt("T291 slot %d (%s) at %.1f %.1f: no blocking wood at body height (%zu r4 slabs there)", slot,
                                            terrain::SPECIES[static_cast<std::size_t>(slot)].name, b4.ox, b4.oz, stem.size())));
                if (fail.empty()) {
                    fail = fmt("slot %d (%s) at %.1f %.1f: no blocking wood at body height", slot, terrain::SPECIES[static_cast<std::size_t>(slot)].name, b4.ox, b4.oz);
                }
            }
            for (int k = 0; k < 4; ++k) {
                const double a = 2.0 * PI * k / 4.0 + 0.2;
                const double ux = -std::sin(a), uz = std::cos(a);
                const terrain::FreeResult fr = preview.walk_check_place(b4.ox - ux * 3.0, b4.oz - uz * 3.0, std::fmod(a * 180.0 / PI + 180.0, 360.0));
                if (!fr.found || fr.moved > 0.5) {
                    continue;
                }
                ++t_runs;
                bool entered = false;
                for (int f = 0; f < 150; ++f) {
                    terrain::WalkInput in;
                    in.keys.w = true;
                    std::uint64_t q = 0;
                    (void)preview.walk_check_step(in, DT, q);
                    const terrain::WalkState& w = preview.walk_state();
                    // The stem stands at the foot (a slab's convex outline
                    // may also hold a whorl of branches, which do not block).
                    const double d = std::hypot(w.x - b4.ox, w.z - b4.oz);
                    stem_min = std::min(stem_min, d);
                    entered = entered || d < STEM_PASS_M;
                }
                kept += entered ? 0 : 1;
                if (entered && fail.empty()) {  // passed through the stem
                    fail = fmt("slot %d (%s) at %.1f %.1f direction %d: walked into its bark", slot, terrain::SPECIES[static_cast<std::size_t>(slot)].name, b4.ox, b4.oz, k);
                }
            }
        }
        const std::string t_line = fmt("%d tree slots within %.0f m, the nearest of each walked into from 4 sides: kept off the stem in %d of %d walks, "
                                     "the axis at least %.3f m from the foot; %d with no blocking wood at body height",
                                     t_slots, tree_radius, kept, t_runs, stem_min < 1e29 ? stem_min : -1.0, no_trunk);
        c.check(t_slots >= 4 && t_runs > 0 && kept == t_runs && no_trunk == 0, "T291 the trunks of every tree slot block: " + gs(t_line));
        if (!fail.empty()) {
            TerrainChecker::info("T291 " + gs(fail));
        }
    }
}

}  // namespace unmapped
