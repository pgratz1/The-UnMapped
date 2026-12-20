// V3D-15 r4 (Paul's fall through a rock, 2026-12-17): T287, walking across
// the tops of large rocks. Each rock is stood on at its highest point and
// walked off in eight directions; every frame the feet are compared with the
// rock's drawn triangles (the crag shader's displacement included): the
// feet must never be inside the drawn rock (more than a hair below its
// surface) and, standing on it, not float far above it; and the walker must
// still come off its edge. With --walk-probe X Z the rock at that point is
// walked first (and from that point too).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/frame_trace.hpp"
#include "terrain/vr_walk.hpp"

namespace unmapped {

namespace {

constexpr double DT = 1.0 / 60.0;
constexpr int ROCKS_WANTED = 30;
constexpr double BELOW_MAX_M = 0.10;  // feet at most this far inside the drawn rock

godot::String gs(const std::string& t) { return godot::String::utf8(t.c_str(), static_cast<int64_t>(t.size())); }

template <typename... A>
std::string fmt(const char* f, A... a) {
    char buf[512];
    std::snprintf(buf, sizeof buf, f, a...);
    return buf;
}

struct RockRun {
    terrain::Shape shape;
    std::vector<const TerrainPreview::WalkTri*> tris;
    double rise = 0.0;
};

// The rock's drawn surface at (x, z) relative to feet f: whether f is inside
// (an odd number of surfaces above it), the depth to the surface above (inside),
// and the highest surface at or below f.
struct Probe {
    bool inside = false;
    double depth = 0.0;
    double below = -std::numeric_limits<double>::infinity();
    bool over = false;  // any surface at (x, z)
};
Probe probe(const RockRun& r, double x, double z, double f) {
    Probe p;
    int above = 0;
    double nearest_above = std::numeric_limits<double>::infinity();
    for (const TerrainPreview::WalkTri* t : r.tris) {
        const double y = terrain::triangle_vertical_hit(t->a, t->b, t->c, x, z);
        if (!std::isfinite(y)) {
            continue;
        }
        p.over = true;
        if (y > f + 1e-4) {
            ++above;
            nearest_above = std::min(nearest_above, y);
        } else {
            p.below = std::max(p.below, y);
        }
    }
    // Shared edges can be hit twice; a surface pair within 1 mm counts once.
    p.inside = (above % 2) == 1;
    p.depth = p.inside ? nearest_above - f : 0.0;
    return p;
}

}  // namespace

void run_walk_rock_check(TerrainPreview& preview, TerrainChecker& c, double x0, double z0) {
    const TerrainScene& scene = preview.scene();
    const std::optional<std::array<double, 2>> probe_at = preview.walk_probe();
    const double cx = probe_at ? (*probe_at)[0] : x0, cz = probe_at ? (*probe_at)[1] : z0;
    const auto ground = [&](double x, double z) {
        return static_cast<double>(terrain::ground_drawn(scene.field, static_cast<float>(x), static_cast<float>(z)));
    };
    // Large rocks round the point: crags and boulders, alternately, nearest first.
    std::vector<terrain::Shape> crags, boulders, probed;
    double radius = 0.0;
    for (const double R : {48.0, 96.0, 160.0, 240.0}) {
        radius = R;
        crags.clear();
        boulders.clear();
        probed.clear();
        const std::array<int, 2> cc = preview.walk_cell_of(cx, cz);
        const int k = static_cast<int>(std::ceil(R / 16.0));
        std::set<std::pair<double, double>> seen;
        for (auto& [key, shapes] : preview.walk_build_block(cc[0] - k, cc[1] - k, cc[0] + k, cc[1] + k, false, false)) {
            (void)key;
            for (const terrain::Shape& s : shapes) {
                if (s.kind != terrain::Shape::Kind::rock || !s.rock || s.what == terrain::ObstacleWhat::marker || s.what == terrain::ObstacleWhat::wood ||
                    std::hypot(s.ox - cx, s.oz - cz) > R || !seen.insert({s.ox, s.oz}).second) {
                    continue;
                }
                if (probe_at && std::isfinite(terrain::rock_top(*s.rock, cx, cz))) {
                    probed.push_back(s);
                    continue;
                }
                if (s.y_hi - ground(s.ox, s.oz) < 0.8) {
                    continue;
                }
                (s.what == terrain::ObstacleWhat::rock ? crags : boulders).push_back(s);
            }
        }
        if (crags.size() + boulders.size() + probed.size() >= static_cast<std::size_t>(ROCKS_WANTED)) {
            break;
        }
    }
    if (probe_at) {
        // Diagnosis: what stands at the probe point.
        const terrain::WalkWorld w = preview.walk_world();
        TerrainChecker::info(gs(fmt("T287 probe %.2f %.2f: drawn ground %.2f, support %.2f, feet support %.2f, %d rocks hold it", cx, cz, ground(cx, cz),
                                    w.collide.support(cx, cz), terrain::feet_support(w.collide, cx, cz), static_cast<int>(probed.size()))));
        for (const std::array<double, 2> q : {std::array<double, 2>{cx, cz}}) {
            TerrainChecker::info(gs(fmt("T287 at %.2f %.2f: drawn ground %.2f", q[0], q[1], ground(q[0], q[1]))));
            for (const std::string& l : preview.walk_check_rocks_at(q[0], q[1], 14.0)) {
                TerrainChecker::info("T287   " + gs(l));
            }
        }
        for (const terrain::Shape& s : probed) {
            TerrainChecker::info(gs(fmt("T287 probe rock at %.1f %.1f (%s), base %.2f top %.2f, its top here %.2f", s.ox, s.oz, terrain::obstacle_word(s.what), s.rock->base,
                                        s.rock->top, terrain::rock_top(*s.rock, cx, cz))));
        }
    }
    const auto by_dist = [&](const terrain::Shape& a, const terrain::Shape& b) {
        return std::hypot(a.ox - cx, a.oz - cz) < std::hypot(b.ox - cx, b.oz - cz);
    };
    std::sort(crags.begin(), crags.end(), by_dist);
    std::sort(boulders.begin(), boulders.end(), by_dist);
    std::vector<terrain::Shape> chosen = probed;
    std::size_t ic = 0, ib = 0;
    while (chosen.size() < static_cast<std::size_t>(ROCKS_WANTED) && (ic < crags.size() || ib < boulders.size())) {
        if (ic < crags.size() && (ic <= ib || ib >= boulders.size())) {
            chosen.push_back(crags[ic++]);
        } else {
            chosen.push_back(boulders[ib++]);
        }
    }
    const std::vector<TerrainPreview::WalkTri> mesh = preview.walk_mesh_triangles(cx, cz, radius + 20.0, false);
    std::map<std::pair<double, double>, std::vector<const TerrainPreview::WalkTri*>> by_rock;
    for (const TerrainPreview::WalkTri& t : mesh) {
        by_rock[{t.ox, t.oz}].push_back(&t);
    }
    double below_max = 0.0, float_max = 0.0;
    int rocks = 0, n_crag = 0, n_boulder = 0, runs = 0, left = 0, frames_on = 0, inside_frames = 0, rocks_left = 0;
    double rise_lo = 1e30, rise_hi = 0.0;
    std::string worst, worst_float;
    for (std::size_t ri = 0; ri < chosen.size(); ++ri) {
        RockRun r;
        r.shape = chosen[ri];
        const auto it = by_rock.find({r.shape.ox, r.shape.oz});
        if (it == by_rock.end()) {
            TerrainChecker::info(gs(fmt("T287 rock at %.1f %.1f: no drawn triangles found (skipped)", r.shape.ox, r.shape.oz)));
            continue;
        }
        r.tris = it->second;
        const terrain::RockBody& body = *r.shape.rock;
        r.rise = body.top - ground(r.shape.ox, r.shape.oz);
        // The start: the probe point for the probed rocks, else the highest bin.
        double sx = r.shape.ox, sz = r.shape.oz, best = -1e30;
        {
            const double R = body.above.front().reach;
            for (double z = body.cz - R; z <= body.cz + R; z += 0.1) {
                for (double x = body.cx - R; x <= body.cx + R; x += 0.1) {
                    const double h = terrain::rock_top(body, x, z);
                    if (h > best) {
                        best = h;
                        sx = x;
                        sz = z;
                    }
                }
            }
        }
        const bool is_probe = ri < probed.size();
        if (is_probe) {
            sx = cx;
            sz = cz;
        }
        ++rocks;
        ++(r.shape.what == terrain::ObstacleWhat::rock ? n_crag : n_boulder);
        rise_lo = std::min(rise_lo, r.rise);
        rise_hi = std::max(rise_hi, r.rise);
        const terrain::WalkWorld world0 = preview.walk_world();
        const double f0 = terrain::feet_support(world0.collide, sx, sz);
        const Probe p0 = probe(r, sx, sz, f0);
        if (is_probe) {
            TerrainChecker::info(gs(fmt("T287 probe %.2f %.2f: %s rock at %.1f %.1f, reach %.2f m, top %.2f m over the ground; support %.2f m, the drawn top %.2f m "
                                        "(feet %s)",
                                        sx, sz, terrain::obstacle_word(r.shape.what), r.shape.ox, r.shape.oz, r.shape.r, r.rise, f0 - ground(sx, sz),
                                        (p0.inside ? f0 + p0.depth : p0.below) - ground(sx, sz), p0.inside ? "inside" : "on or above")));
        }
        bool any_left = false;
        double rock_below = 0.0;
        for (int k = 0; k < 8; ++k) {
            const double heading = 45.0 * k + (is_probe ? 2.0 : 0.0);
            preview.walk_check_stand(sx, sz, f0, heading);
            ++runs;
            int off_frames = 0;
            for (int f = 0; f < 240 && off_frames < 30; ++f) {
                terrain::WalkInput in;
                in.keys.w = true;
                in.keys.ctrl = (k % 2) == 1;
                std::uint64_t q = 0;
                (void)preview.walk_check_step(in, DT, q);
                const terrain::WalkState& w = preview.walk_state();
                const Probe p = probe(r, w.x, w.z, w.f);
                if (!p.over) {
                    off_frames += w.on_ground ? 1 : 0;
                    continue;
                }
                off_frames = 0;
                if (p.inside) {
                    ++inside_frames;
                    if (p.depth > below_max) {
                        below_max = p.depth;
                        worst = fmt("%s at %.1f %.1f (rise %.2f m), direction %d, frame %d: feet %.2f m under the drawn surface at %.2f %.2f%s", terrain::obstacle_word(r.shape.what),
                                    r.shape.ox, r.shape.oz, r.rise, k, f, p.depth, w.x, w.z, w.on_ground ? "" : " (in the air)");
                    }
                    rock_below = std::max(rock_below, p.depth);
                } else if (w.on_ground && p.below > ground(w.x, w.z) + 0.05) {
                    ++frames_on;
                    // Above the highest drawn surface under the feet: the ground (or the
                    // wading height over deep water: the support), or any rock near.
                    double under = std::max(p.below, world0.collide.support(w.x, w.z));
                    for (const auto& [o, tl] : by_rock) {
                        if (std::abs(o.first - w.x) > 16.0 || std::abs(o.second - w.z) > 16.0) {
                            continue;
                        }
                        for (const TerrainPreview::WalkTri* t : tl) {
                            const double y = terrain::triangle_vertical_hit(t->a, t->b, t->c, w.x, w.z);
                            if (y <= w.f + 1e-4) {
                                under = std::max(under, y);
                            }
                        }
                    }
                    const double fl = w.f - under;
                    if (fl > float_max) {
                        float_max = fl;
                        worst_float = fmt("%s at %.1f %.1f, direction %d, frame %d at %.2f %.2f: feet %.2f, drawn surface under them %.2f, support there %.2f, feet support %.2f, vy %.2f", terrain::obstacle_word(r.shape.what), r.shape.ox, r.shape.oz, k, f, w.x,
                                          w.z, w.f, under, world0.collide.support(w.x, w.z), terrain::feet_support(world0.collide, w.x, w.z), w.vy);
                    }
                }
            }
            const terrain::WalkState& w = preview.walk_state();
            if (!probe(r, w.x, w.z, w.f).over && w.on_ground) {
                ++left;
                any_left = true;
            }
        }
        rocks_left += any_left ? 1 : 0;
        if (is_probe || rock_below > BELOW_MAX_M) {
            TerrainChecker::info(gs(fmt("T287 %s at %.1f %.1f (rise %.2f m): deepest %.2f m inside, came off in %s", terrain::obstacle_word(r.shape.what), r.shape.ox,
                                        r.shape.oz, r.rise, rock_below, any_left ? "some directions" : "no direction")));
        }
    }
    const std::string line = fmt("%d rocks (%d crag pieces, %d boulders, %.1f to %.1f m high, within %.0f m), %d walks from the top: feet inside the drawn rock in %d "
                                 "frames, at most %.3f m; standing on a rock %d frames, at most %.3f m above its surface; came off the edge in %d walks, from %d of the rocks",
                                 rocks, n_crag, n_boulder, rise_lo, rise_hi, radius, runs, inside_frames, below_max, frames_on, float_max, left, rocks_left);
    c.check(rocks >= std::min<int>(ROCKS_WANTED, static_cast<int>(crags.size() + boulders.size() + probed.size())) && rocks > 0 && below_max <= BELOW_MAX_M &&
                rocks_left == rocks,
            "T287 walking across the tops of rocks: " + gs(line));
    if (!worst.empty()) {
        TerrainChecker::info("T287 deepest: " + gs(worst));
    }
    if (!worst_float.empty()) {
        TerrainChecker::info("T287 highest above the surface: " + gs(worst_float));
    }
}

// V3D-15 r9 (Paul's headset run of 2026-12-19: fell into rocks at cells 519
// and 520, 501 of seed 42 at 1024): T292, walking and jumping into and over
// the large rocks round a place (--walk-probe X Z, else the start). Every
// rock (crag piece or boulder at least JUMP_RISE_M over the ground) within
// JUMP_RADIUS_M is approached from 8 directions from outside its reach, W
// held (sprint on odd ones) and a jump every 40 frames, for 300 frames; every
// frame the feet are compared with every drawn rock near them: the feet must
// never be more than BELOW_MAX_M inside a drawn rock.
namespace {
constexpr double JUMP_RADIUS_M = 24.0;
constexpr double JUMP_RISE_M = 0.6;
}  // namespace

// V3D-15 r10 (Paul's headset run of 2026-12-19 at 520 500: running off one
// boulder toward the one below him he ended inside it and was slowly pushed
// back out; walking or jumping did not do it): T293, from the top of every
// large rock round the place toward each neighbour, at every speed (the flat
// walk and sprint, the VR walk and run with the grip), three headings a
// neighbour. Every frame the body's centre line (0.3 m and 1.0 m over the
// feet) and the eye are tested against the drawn rocks: a point inside a
// drawn rock counts by how far it is from leaving it sideways; the eye must
// never be more than EYE_IN_MAX_M inside, the body BODY_IN_MAX_M.
namespace {
constexpr double EYE_IN_MAX_M = 0.10;  // the outlines hold the drawn rock to about this (a level hull of 0.1 m levels and 0.2 m crossings)
constexpr double BODY_IN_MAX_M = 0.10;
constexpr double TOP_RISE_M = 0.3;

// Inside the rock's drawn triangles at (x, y, z): an odd number of surfaces above.
bool in_rock(const RockRun& r, double x, double y, double z) { return probe(r, x, z, y).inside; }

// How far (m, sideways) a point inside a drawn rock is from its outside: 0 outside.
double side_depth(const std::map<std::pair<double, double>, RockRun>& rocks, double x, double y, double z) {
    double worst = 0.0;
    for (const auto& [o, rr] : rocks) {
        if (std::abs(o.first - x) > 16.0 || std::abs(o.second - z) > 16.0 || !in_rock(rr, x, y, z)) {
            continue;
        }
        double best = 1.5;
        for (int k = 0; k < 16; ++k) {
            const double a = 2.0 * 3.14159265358979323846 * k / 16.0;
            for (double d = 0.02; d < best; d += 0.02) {
                if (!in_rock(rr, x + std::sin(a) * d, y, z - std::cos(a) * d)) {
                    best = d;
                    break;
                }
            }
        }
        worst = std::max(worst, best);
    }
    return worst;
}

// V3D-15 r11 (Paul's headset run of 2026-12-19 at 520 500, after r10: "I
// seemed to sink in and get pushed back"): how far a point is inside the
// drawn rocks in three dimensions, the shortest way out sideways (16
// headings) or up through the surface above it; 0 outside. A bounding box
// per rock skips the rocks far from the point.
struct RockBox {
    double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30, y1 = -1e30;
};
std::map<std::pair<double, double>, RockBox> rock_boxes(const std::map<std::pair<double, double>, RockRun>& rocks) {
    std::map<std::pair<double, double>, RockBox> out;
    for (const auto& [o, rr] : rocks) {
        RockBox b;
        for (const TerrainPreview::WalkTri* t : rr.tris) {
            for (const auto* v : {&t->a, &t->b, &t->c}) {
                b.x0 = std::min(b.x0, (*v)[0]);
                b.x1 = std::max(b.x1, (*v)[0]);
                b.z0 = std::min(b.z0, (*v)[2]);
                b.z1 = std::max(b.z1, (*v)[2]);
                b.y1 = std::max(b.y1, (*v)[1]);
            }
        }
        out[o] = b;
    }
    return out;
}
double depth3(const std::map<std::pair<double, double>, RockRun>& rocks, const std::map<std::pair<double, double>, RockBox>& boxes, double x, double y, double z) {
    double worst = 0.0;
    for (const auto& [o, rr] : rocks) {
        const RockBox& b = boxes.at(o);
        if (x < b.x0 || x > b.x1 || z < b.z0 || z > b.z1 || y > b.y1) {
            continue;
        }
        const Probe p = probe(rr, x, z, y);
        if (!p.inside) {
            continue;
        }
        double best = std::min(1.5, p.depth);
        for (int k = 0; k < 16; ++k) {
            const double a = 2.0 * 3.14159265358979323846 * k / 16.0;
            for (double d = 0.01; d < best; d += 0.01) {
                if (!in_rock(rr, x + std::sin(a) * d, y, z - std::cos(a) * d)) {
                    best = d;
                    break;
                }
            }
        }
        worst = std::max(worst, best);
    }
    return worst;
}
}  // namespace

void run_walk_rocktop_runs(TerrainPreview& preview, TerrainChecker& c, const std::vector<terrain::Shape>& rocks,
                           std::map<std::pair<double, double>, RockRun>& by_rock, const std::function<double(double, double)>& ground) {
    terrain::CollideWorld world = preview.walk_world().collide;
    world.radius = terrain::VR_BODY_R_M;
    const terrain::VrGround vg = world.support;
    terrain::VrConfig cfg;
    cfg.eye = 1.7;
    constexpr double VDT = 1.0 / 90.0;
    const char* mode_word[4] = {"flat walk", "flat sprint", "VR walk", "VR run"};
    std::array<double, 4> eye_max{}, body_max{};
    std::array<int, 4> runs{}, eye_frames{}, body_frames{};
    std::array<std::string, 4> worst, worst_body;
    struct Start {
        double x, z, f;
        std::string what;
        std::vector<std::pair<double, std::string>> headings;  // heading, toward
    };
    std::vector<Start> starts;
    if (const std::optional<std::array<double, 2>> pr = preview.walk_probe()) {
        // Paul's place: every 15 degrees from the probe point, on what holds it.
        Start s0{(*pr)[0], (*pr)[1], terrain::feet_support(world, (*pr)[0], (*pr)[1]), "probe point", {}};
        for (int k = 0; k < 24; ++k) {
            s0.headings.emplace_back(15.0 * k, "");
        }
        starts.push_back(std::move(s0));
    }
    for (const terrain::Shape& r : rocks) {
        const auto rit = by_rock.find({r.ox, r.oz});
        if (rit == by_rock.end()) {
            continue;
        }
        // The top: the highest drawn surface over the rock (0.2 m bins).
        double sx = r.ox, sz = r.oz, best = -1e30;
        for (double z = r.oz - r.r; z <= r.oz + r.r; z += 0.2) {
            for (double x = r.ox - r.r; x <= r.ox + r.r; x += 0.2) {
                const Probe p = probe(rit->second, x, z, 1e9);
                if (p.over && p.below > best) {
                    best = p.below;
                    sx = x;
                    sz = z;
                }
            }
        }
        if (best - ground(sx, sz) < TOP_RISE_M) {
            continue;
        }
        Start s1{sx, sz, std::max(terrain::feet_support(world, sx, sz), best), fmt("top of the %s at %.1f %.1f", terrain::obstacle_word(r.what), r.ox, r.oz), {}};
        for (const terrain::Shape& q : rocks) {
            if (&q == &r || std::hypot(q.ox - r.ox, q.oz - r.oz) > r.r + q.r + 6.0) {
                continue;
            }
            const double toward = std::atan2(q.ox - sx, -(q.oz - sz)) * 180.0 / 3.14159265358979323846;
            for (const double off : {-15.0, 0.0, 15.0}) {
                s1.headings.emplace_back(std::fmod(toward + off + 720.0, 360.0), fmt("%.1f %.1f", q.ox, q.oz));
            }
        }
        starts.push_back(std::move(s1));
    }
    int tops = 0;
    for (const Start& st0 : starts) {
        const double sx = st0.x, sz = st0.z, f0 = st0.f;
        ++tops;
        for (const auto& [heading, toward_txt] : st0.headings) {
                for (int mode = 0; mode < 4; ++mode) {
                    ++runs[static_cast<std::size_t>(mode)];
                    const auto look = [&](int f, double x, double z, double feet, double eye, bool air) {
                        const double de = side_depth(by_rock, x, eye, z);
                        // The body above what a step climbs (a rock under feet + STEP_UP_M is stepped onto).
                        const double db = std::max(side_depth(by_rock, x, feet + terrain::STEP_UP_M + 0.1, z), side_depth(by_rock, x, feet + 1.2, z));
                        const auto m = static_cast<std::size_t>(mode);
                        eye_frames[m] += de > EYE_IN_MAX_M ? 1 : 0;
                        body_frames[m] += db > BODY_IN_MAX_M ? 1 : 0;
                        if (de > eye_max[m] || db > body_max[m]) {
                            (de > eye_max[m] ? worst[m] : worst_body[m]) = fmt("from the %s (%.2f %.2f, feet %.2f) heading %.0f%s%s, frame %d at %.2f %.2f: feet %.2f, eye %.2f, ground %.2f%s: eye %.2f m, body %.2f m inside",
                                           st0.what.c_str(), sx, sz, f0, heading, toward_txt.empty() ? "" : " toward ", toward_txt.c_str(), f, x, z, feet, eye, ground(x, z),
                                           air ? " (in the air)" : "", de, db);
                        }
                        eye_max[m] = std::max(eye_max[m], de);
                        body_max[m] = std::max(body_max[m], db);
                    };
                    if (mode < 2) {
                        preview.walk_check_stand(sx, sz, f0, heading);
                        for (int f = 0; f < 120; ++f) {
                            terrain::WalkInput in;
                            in.keys.w = true;
                            in.keys.ctrl = mode == 1;
                            std::uint64_t qu = 0;
                            (void)preview.walk_check_step(in, DT, qu);
                            const terrain::WalkState& w = preview.walk_state();
                            look(f, w.x, w.z, w.f, w.camera_y, !w.on_ground);
                        }
                    } else {
                        terrain::VrStart st;
                        st.x = sx;
                        st.z = sz;
                        st.heading_deg = heading;
                        terrain::VrPose head;
                        head.position = {0.0, 1.7, 0.0};
                        terrain::VrState vs = terrain::vr_start_state(st, head, vg, cfg);
                        terrain::VrWalk vw;
                        terrain::vr_walk_place(vw, vs, head, vg, cfg, &world);
                        // Stood on the top (a placement would look for a free place on the ground).
                        const double g0 = vg(sx, sz);
                        vs.origin.y += (f0 - g0) - vw.lift;
                        vw.feet = f0;
                        vw.ground_f = f0;
                        vw.lift = f0 - g0;
                        for (int f = 0; f < 180; ++f) {
                            terrain::VrInput in;
                            in.focused = true;
                            in.left = {0.0, 1.0};
                            in.grip = mode == 3 ? 1.0 : 0.0;
                            in.head.position = {0.0, 1.7, 0.0};
                            (void)terrain::vr_walk_step(vw, vs, in, VDT, vg, cfg, st, &world, false);
                            const terrain::VrVec3 h = terrain::origin_point(vs.origin, in.head.position);
                            look(f, h.x, h.z, vw.feet, h.y, vw.air);
                        }
                    }
                }
        }
    }
    bool ok = tops > 0;
    for (std::size_t m = 0; m < 4; ++m) {
        const std::string line = fmt("%s, %d runs from %d rock tops: the eye inside a drawn rock (more than %.2f m) %d frames, at most %.3f m; the body (more than %.2f m, above a step) %d frames, "
                                     "at most %.3f m",
                                     mode_word[m], runs[m], tops, EYE_IN_MAX_M, eye_frames[m], eye_max[m], BODY_IN_MAX_M, body_frames[m], body_max[m]);
        (void)0;
        const bool good = eye_max[m] <= EYE_IN_MAX_M && body_max[m] <= BODY_IN_MAX_M;
        ok = ok && good;
        c.check(tops > 0 && good, "T293 off a rock's top into the next (" + gs(mode_word[m]) + "): " + gs(line));
        if (!worst[m].empty()) {
            TerrainChecker::info("T293 deepest eye (" + gs(mode_word[m]) + "): " + gs(worst[m]));
        }
        if (!worst_body[m].empty()) {
            TerrainChecker::info("T293 deepest body (" + gs(mode_word[m]) + "): " + gs(worst_body[m]));
        }
    }
    (void)ok;
}

// V3D-15 r11 (Paul's headset run of 2026-12-19 at 520 500, after r10: "I
// seemed to sink in and get pushed back"; his log: the head inside a solid at
// a move's start 256 frames): T294, the VR walk as Paul plays it. He plays
// seated without --vr-eye: the head 1.19 m over the room's floor, so the eye
// is about 1.2 m over the feet (T293's 1.7 m left half a metre more room
// under a lagging view), the head off the rig's centre, bobbing and turning
// a little, frames of 9.7 to 13 ms. From a grid of places round the probe
// (2.5 m apart within SEAT_RADIUS_M) and from the top of every rock near it,
// 8 headings, walking and running, SEAT_FRAMES frames each. Every frame the
// eye is tested against the drawn rocks in three dimensions (depth3); the
// eye must never be more than SEAT_EYE_MAX_M inside, the head almost never
// inside a solid at a move's start (at most one frame in SEAT_INSIDE_PER),
// and the head never carried backward against the stick by more than
// SEAT_BACK_M in a frame (a push out of a rock).
namespace {
constexpr double SEAT_RADIUS_M = 10.0;
constexpr double SEAT_HEAD_Y = 1.19;
constexpr int SEAT_FRAMES = 150;
constexpr double SEAT_EYE_MAX_M = 0.05;
constexpr int SEAT_INSIDE_PER = 500;
constexpr double SEAT_BACK_M = 0.01;
}  // namespace

void run_walk_seated_runs(TerrainPreview& preview, TerrainChecker& c, const std::vector<terrain::Shape>& rocks,
                          const std::map<std::pair<double, double>, RockRun>& by_rock, const std::function<double(double, double)>& ground, double cx, double cz) {
    terrain::CollideWorld world = preview.walk_world().collide;
    world.radius = terrain::VR_BODY_R_M;
    const terrain::VrGround vg = world.support;
    const terrain::VrConfig cfg;  // Paul's: no --vr-eye, no --vr-lift
    const auto boxes = rock_boxes(by_rock);
    constexpr double TWO_PI = 2.0 * 3.14159265358979323846;
    constexpr double DTS[7] = {0.0111, 0.0111, 0.0104, 0.0116, 0.0111, 0.0130, 0.0097};
    struct Start {
        double x, z;
        bool top;
        double f;
    };
    std::vector<Start> starts;
    for (double dz = -SEAT_RADIUS_M; dz <= SEAT_RADIUS_M + 1e-9; dz += 2.5) {
        for (double dx = -SEAT_RADIUS_M; dx <= SEAT_RADIUS_M + 1e-9; dx += 2.5) {
            if (std::hypot(dx, dz) <= SEAT_RADIUS_M) {
                starts.push_back({cx + dx, cz + dz, false, 0.0});
            }
        }
    }
    int tops = 0;
    for (const terrain::Shape& r : rocks) {
        const auto rit = by_rock.find({r.ox, r.oz});
        if (rit == by_rock.end() || std::hypot(r.ox - cx, r.oz - cz) > SEAT_RADIUS_M + 4.0) {
            continue;
        }
        double sx = r.ox, sz = r.oz, best = -1e30;
        for (double z = r.oz - r.r; z <= r.oz + r.r; z += 0.2) {
            for (double x = r.ox - r.r; x <= r.ox + r.r; x += 0.2) {
                const Probe p = probe(rit->second, x, z, 1e9);
                if (p.over && p.below > best) {
                    best = p.below;
                    sx = x;
                    sz = z;
                }
            }
        }
        if (best - ground(sx, sz) >= TOP_RISE_M) {
            starts.push_back({sx, sz, true, best});
            ++tops;
        }
    }
    const char* mode_word[2] = {"walk", "run"};
    std::array<long, 2> frames{}, eye_frames{}, inside{}, back{};
    std::array<double, 2> eye_max{}, back_max{}, lag_max{};
    std::array<std::string, 2> worst, worst_back;
    int seat_diag = 0;
    for (const Start& s0 : starts) {
        for (int k = 0; k < 8; ++k) {
            const double heading = 45.0 * k + (s0.top ? 22.5 : 0.0);
            for (int mode = 0; mode < 2; ++mode) {
                const auto m = static_cast<std::size_t>(mode);
                terrain::VrStart st;
                st.x = s0.x;
                st.z = s0.z;
                st.heading_deg = heading;
                terrain::VrPose head;
                head.position = {-0.10, SEAT_HEAD_Y, 0.10};
                terrain::VrState vs = terrain::vr_start_state(st, head, vg, cfg);
                terrain::VrWalk vw;
                terrain::vr_walk_place(vw, vs, head, vg, cfg, &world);
                if (s0.top) {
                    // Stood on the top (a placement looks for a free place on the ground).
                    const terrain::VrVec3 h0 = terrain::origin_point(vs.origin, head.position);
                    const double g0 = vg(h0.x, h0.z);
                    const double f0 = std::max(g0, terrain::feet_support_below(world, h0.x, h0.z, s0.f + 0.05));
                    vs.origin.y += (f0 - g0) - vw.lift;
                    vw.feet = f0;
                    vw.ground_f = f0;
                    vw.lift = f0 - g0;
                }
                terrain::VrVec3 prev = terrain::origin_point(vs.origin, head.position);
                double t = 0.0;
                double feet1 = vw.feet, feet2 = vw.feet, lift1 = vw.lift;  // the feet after the last two frames
                for (int f = 0; f < SEAT_FRAMES; ++f) {
                    const double dt = DTS[f % 7];
                    t += dt;
                    terrain::VrInput in;
                    in.focused = true;
                    in.left = {0.0, 1.0};
                    in.grip = mode == 1 ? 1.0 : 0.0;
                    in.head.position = {-0.10 + 0.02 * std::sin(TWO_PI * 1.3 * t), SEAT_HEAD_Y + 0.025 * std::sin(TWO_PI * 2.6 * t), 0.10 + 0.02 * std::cos(TWO_PI * 1.1 * t)};
                    const double yaw = 0.26 * std::sin(TWO_PI * 0.4 * t);
                    in.head.forward = {-std::sin(yaw), 0.0, -std::cos(yaw)};
                    const terrain::VrWalkEvents ev = terrain::vr_walk_step(vw, vs, in, dt, vg, cfg, st, &world, false);
                    const terrain::VrVec3 h = terrain::origin_point(vs.origin, in.head.position);
                    ++frames[m];
                    inside[m] += ev.inside ? 1 : 0;
                    if (ev.inside && seat_diag < 12) {
                        ++seat_diag;
                        TerrainChecker::info(gs(fmt("T294 inside at a move's start (%s from %.2f %.2f%s heading %.1f) frame %d at %.2f %.2f: feet %.3f before it, %.3f the frame before, now %.3f; "
                                                    "ground %.3f; lift %.3f before; wanted %.3f moved %.3f%s",
                                                    mode_word[m], s0.x, s0.z, s0.top ? " (a top)" : "", heading, f, prev.x, prev.z, feet1, feet2, vw.feet, vg(prev.x, prev.z), lift1, ev.wanted,
                                                    ev.moved, vw.air ? " (air)" : "")));
                    }
                    feet2 = feet1;
                    feet1 = vw.feet;
                    lift1 = vw.lift;
                    const terrain::VrVec3 dir = terrain::origin_direction(vs.origin, in.head.forward);
                    const double dl = std::hypot(dir.x, dir.z);
                    const double along = dl > 1e-9 ? ((h.x - prev.x) * dir.x + (h.z - prev.z) * dir.z) / dl : 0.0;
                    if (!vw.air && along < -SEAT_BACK_M) {
                        ++back[m];
                        if (-along > back_max[m]) {
                            back_max[m] = -along;
                            worst_back[m] = fmt("from %.2f %.2f%s heading %.1f, frame %d at %.2f %.2f: carried back %.3f m, feet %.2f, ground %.2f%s", s0.x, s0.z, s0.top ? " (a top)" : "",
                                                heading, f, h.x, h.z, -along, vw.feet, ground(h.x, h.z), ev.inside ? ", inside at the move's start" : "");
                        }
                    }
                    prev = h;
                    if (!vw.air) {
                        lag_max[m] = std::max(lag_max[m], vw.feet + SEAT_HEAD_Y - h.y);
                    }
                    const double d = depth3(by_rock, boxes, h.x, h.y, h.z);
                    eye_frames[m] += d > SEAT_EYE_MAX_M ? 1 : 0;
                    if (d > eye_max[m]) {
                        eye_max[m] = d;
                        worst[m] = fmt("from %.2f %.2f%s heading %.1f, frame %d at %.2f %.2f: eye %.2f, feet %.2f (eye %.2f over them), ground %.2f%s: %.3f m inside", s0.x, s0.z,
                                       s0.top ? " (a top)" : "", heading, f, h.x, h.z, h.y, vw.feet, h.y - vw.feet, ground(h.x, h.z), vw.air ? " (in the air)" : "", d);
                    }
                }
            }
        }
    }
    for (std::size_t m = 0; m < 2; ++m) {
        const std::string line = fmt("VR %s seated (eye about 1.2 m over the feet), %d places round %.1f %.1f and %d rock tops, 8 headings, %ld frames: the eye inside a drawn "
                                     "rock (more than %.2f m) %ld frames, at most %.3f m; the head inside a solid at a move's start %ld frames; carried back against the stick "
                                     "(more than %.2f m) %ld frames, at most %.3f m; the view at most %.2f m under the feet's eye height",
                                     mode_word[m], static_cast<int>(starts.size()) - tops, cx, cz, tops, frames[m], SEAT_EYE_MAX_M, eye_frames[m], eye_max[m], inside[m], SEAT_BACK_M,
                                     back[m], back_max[m], lag_max[m]);
        c.check(frames[m] > 0 && eye_max[m] <= SEAT_EYE_MAX_M && inside[m] * SEAT_INSIDE_PER <= frames[m] && back[m] == 0, "T294 " + gs(line));
        if (!worst[m].empty()) {
            TerrainChecker::info("T294 deepest eye (" + gs(mode_word[m]) + "): " + gs(worst[m]));
        }
        if (!worst_back[m].empty()) {
            TerrainChecker::info("T294 farthest carried back (" + gs(mode_word[m]) + "): " + gs(worst_back[m]));
        }
    }
    // Landing from flight inside a rock (Paul flew low through the crag at
    // 138.8 -184.0 and landed in it): over every rock within 24 m of the probe
    // rising at least 1.5 m, flying with the eye 1.2 m over the ground at 9 points of
    // its outline's inner half, right A; the eye after the landing and over
    // the next 30 frames standing must not be inside a drawn rock.
    long lands = 0, lands_in = 0;
    double land_max = 0.0;
    std::string land_worst;
    for (const terrain::Shape& r : rocks) {
        // T292's measure of a rock's rise (its highest drawn vertex over the
        // ground under it) and its radius (24 m): a crag piece on a slope
        // can stand below the ground at its centre.
        double rise = 0.0;
        if (const auto rit = by_rock.find({r.ox, r.oz}); rit != by_rock.end()) {
            for (const TerrainPreview::WalkTri* t : rit->second.tris) {
                for (const auto* v : {&t->a, &t->b, &t->c}) {
                    rise = std::max(rise, (*v)[1] - ground((*v)[0], (*v)[2]));
                }
            }
        }
        if (std::hypot(r.ox - cx, r.oz - cz) > 24.0 || !r.rock || rise < 1.5) {
            continue;
        }
        for (int k = 0; k < 9; ++k) {
            const double a = TWO_PI * k / 8.0, rr = k == 8 ? 0.0 : 0.4 * r.r;
            terrain::VrStart st;
            st.x = r.ox + std::sin(a) * rr;
            st.z = r.oz - std::cos(a) * rr;
            terrain::VrPose head;
            head.position = {-0.10, SEAT_HEAD_Y, 0.10};
            terrain::VrState vs = terrain::vr_start_state(st, head, vg, cfg);
            terrain::VrWalk vw;
            vs.fly = true;
            vw.feet_known = true;
            terrain::VrInput in;
            in.focused = true;
            in.head.position = head.position;
            in.a = true;
            (void)terrain::vr_walk_step(vw, vs, in, 1.0 / 90.0, vg, cfg, st, &world, false);
            if (vs.fly) {
                continue;
            }
            ++lands;
            in.a = false;
            double dm = 0.0;
            for (int f = 0; f < 30; ++f) {
                const terrain::VrVec3 h = terrain::origin_point(vs.origin, in.head.position);
                dm = std::max(dm, depth3(by_rock, boxes, h.x, h.y, h.z));
                (void)terrain::vr_walk_step(vw, vs, in, 1.0 / 90.0, vg, cfg, st, &world, false);
            }
            lands_in += dm > SEAT_EYE_MAX_M ? 1 : 0;
            if (dm > land_max) {
                land_max = dm;
                land_worst = fmt("over the %s at %.1f %.1f, point %d (%.2f %.2f): the eye %.3f m inside", terrain::obstacle_word(r.what), r.ox, r.oz, k, st.x, st.z, dm);
            }
        }
    }
    c.check(lands > 0 && lands_in == 0, "T294 " + gs(fmt("VR landing from flight over the rocks round %.1f %.1f: %ld landings, the eye inside a drawn rock after %ld, at most %.3f m", cx, cz,
                                                          lands, lands_in, land_max)));
    if (!land_worst.empty()) {
        TerrainChecker::info("T294 deepest landing: " + gs(land_worst));
    }
}

// V3D-15 r11, diagnosis only: UNMAPPED_WALK_TRACE=<trace file>[,<from>,<to>]
// tests the eye of every on-foot frame of a recorded run (from to to, trace
// record numbers) within 40 m of the probe against the drawn rocks.
void run_walk_trace_eyes(TerrainPreview& preview, const std::map<std::pair<double, double>, RockRun>& by_rock, double cx, double cz) {
    const terrain::WalkWorld ww = preview.walk_world();
    const godot::PackedStringArray a = godot::OS::get_singleton()->get_environment("UNMAPPED_WALK_TRACE").split(",", false);
    if (a.is_empty()) {
        return;
    }
    const terrain::TraceFile tf = terrain::read_trace_file(std::string(a[0].utf8().get_data()));
    const std::size_t from = a.size() > 1 ? static_cast<std::size_t>(a[1].to_int()) : 0;
    const std::size_t to = a.size() > 2 ? static_cast<std::size_t>(a[2].to_int()) : tf.records.size();
    const auto boxes = rock_boxes(by_rock);
    long n = 0, deep = 0;
    double dmax = 0.0;
    int lines = 0;
    // Runs of consecutive deep frames: one line each (its first record, length, deepest).
    std::size_t run0 = 0, runlen = 0;
    double runmax = 0.0;
    terrain::TraceRecord first{};
    const auto flush = [&]() {
        if (runlen > 0 && lines < 40) {
            ++lines;
            TerrainChecker::info(gs(fmt("T294 trace records %zu to %zu (frame %u) from %.2f %.2f, eye %.2f (%.2f over the drawn ground): the eye up to %.3f m inside a drawn rock",
                                        run0, run0 + runlen - 1, first.frame, static_cast<double>(first.x), static_cast<double>(first.z), static_cast<double>(first.y),
                                        static_cast<double>(first.above), runmax)));
        }
        if (runlen > 0 && lines <= 8) {
            const double X = static_cast<double>(first.x), Z = static_cast<double>(first.z);
            for (const auto& [o, rr] : by_rock) {
                std::string hits;
                for (const TerrainPreview::WalkTri* t : rr.tris) {
                    const double y = terrain::triangle_vertical_hit(t->a, t->b, t->c, X, Z);
                    if (std::isfinite(y)) {
                        hits += fmt(" %.2f", y);
                    }
                }
                if (!hits.empty()) {
                    TerrainChecker::info(gs(fmt("T294   drawn rock at %.2f %.2f (%s, %zu triangles): surfaces at%s", o.first, o.second, terrain::obstacle_word(rr.tris.front()->what),
                                                rr.tris.size(), hits.c_str())));
                }
            }
            if (const std::vector<terrain::Shape>* list = ww.collide.shapes_at(X, Z); list != nullptr) {
                for (const terrain::Shape& sh : *list) {
                    if (std::hypot(sh.ox - X, sh.oz - Z) > sh.r + 1.0) {
                        continue;
                    }
                    terrain::Body bb = terrain::body_at(static_cast<double>(first.y) - 1.2, terrain::VR_BODY_R_M);
                    TerrainChecker::info(gs(fmt("T294   shape %s at %.2f %.2f r %.2f%s, holds the body on the ground %d", terrain::obstacle_word(sh.what), sh.ox, sh.oz, sh.r,
                                                sh.rock ? fmt(", top here %.2f, base %.2f, top %.2f", terrain::rock_top(*sh.rock, X, Z), sh.rock->base, sh.rock->top).c_str() : "",
                                                terrain::inside(sh, terrain::WalkVec2{X, Z}, bb) ? 1 : 0)));
                }
            } else {
                TerrainChecker::info("T294   no cell list there");
            }
        }
        runlen = 0;
        runmax = 0.0;
    };
    for (std::size_t i = from; i < std::min(to, tf.records.size()); ++i) {
        const terrain::TraceRecord& r = tf.records[i];
        if (r.mode != terrain::TraceMode::foot || std::hypot(static_cast<double>(r.x) - cx, static_cast<double>(r.z) - cz) > 40.0) {
            flush();
            continue;
        }
        ++n;
        const double d = depth3(by_rock, boxes, static_cast<double>(r.x), static_cast<double>(r.y), static_cast<double>(r.z));
        dmax = std::max(dmax, d);
        if (d > 0.03) {
            ++deep;
            if (runlen == 0) {
                run0 = i;
                first = r;
            }
            ++runlen;
            runmax = std::max(runmax, d);
        } else {
            flush();
        }
    }
    flush();
    TerrainChecker::info(gs(fmt("T294 trace %s: %ld on-foot frames near the probe, the eye more than 0.03 m inside a drawn rock in %ld, at most %.3f m", a[0].utf8().get_data(), n, deep,
                                dmax)));
}

void run_walk_jump_check(TerrainPreview& preview, TerrainChecker& c, double x0, double z0) {
    const TerrainScene& scene = preview.scene();
    const std::optional<std::array<double, 2>> probe_at = preview.walk_probe();
    const double cx = probe_at ? (*probe_at)[0] : x0, cz = probe_at ? (*probe_at)[1] : z0;
    const auto ground = [&](double x, double z) {
        return static_cast<double>(terrain::ground_drawn(scene.field, static_cast<float>(x), static_cast<float>(z)));
    };
    const std::array<int, 2> cc = preview.walk_cell_of(cx, cz);
    const int k = static_cast<int>(std::ceil(JUMP_RADIUS_M / 16.0)) + 1;
    std::vector<terrain::Shape> rocks;
    std::set<std::pair<double, double>> seen;
    for (auto& [key, shapes] : preview.walk_build_block(cc[0] - k, cc[1] - k, cc[0] + k, cc[1] + k, false, false)) {
        (void)key;
        for (const terrain::Shape& s : shapes) {
            if (s.kind != terrain::Shape::Kind::rock || !s.rock || s.what == terrain::ObstacleWhat::marker || s.what == terrain::ObstacleWhat::wood ||
                std::hypot(s.ox - cx, s.oz - cz) > JUMP_RADIUS_M || !seen.insert({s.ox, s.oz}).second) {
                continue;
            }
            rocks.push_back(s);
        }
    }
    std::sort(rocks.begin(), rocks.end(), [&](const terrain::Shape& a, const terrain::Shape& b) {
        return std::hypot(a.ox - cx, a.oz - cz) < std::hypot(b.ox - cx, b.oz - cz);
    });
    const std::vector<TerrainPreview::WalkTri> mesh = preview.walk_mesh_triangles(cx, cz, JUMP_RADIUS_M + 30.0, false);
    std::map<std::pair<double, double>, RockRun> by_rock;
    for (const TerrainPreview::WalkTri& t : mesh) {
        if (t.what == terrain::ObstacleWhat::rock || t.what == terrain::ObstacleWhat::boulder) {
            by_rock[{t.ox, t.oz}].tris.push_back(&t);
        }
    }
    // The rise: the highest drawn vertex over the ground under it (on steep
    // ground the ground at a piece's centre says little).
    const auto rise_of = [&](const terrain::Shape& r) {
        double hi = 0.0;
        const auto it = by_rock.find({r.ox, r.oz});
        if (it != by_rock.end()) {
            for (const TerrainPreview::WalkTri* t : it->second.tris) {
                for (const auto* v : {&t->a, &t->b, &t->c}) {
                    hi = std::max(hi, (*v)[1] - ground((*v)[0], (*v)[2]));
                }
            }
        }
        return hi;
    };
    rocks.erase(std::remove_if(rocks.begin(), rocks.end(), [&](const terrain::Shape& r) { return rise_of(r) < JUMP_RISE_M; }), rocks.end());
    double below_max = 0.0;
    int runs = 0, frames = 0, inside_frames = 0, jumps = 0, on_rock = 0, n_crag = 0, n_boulder = 0;
    double rise_hi = 0.0;
    std::string worst;
    std::map<std::pair<double, double>, double> per_rock;
    for (const terrain::Shape& r : rocks) {
        const double rise = rise_of(r);
        rise_hi = std::max(rise_hi, rise);
        TerrainChecker::info(gs(fmt("T292 %s at %.2f %.2f: reach %.2f m, base %.2f, top %.2f, ground at its centre %.2f, rise %.2f m, %d drawn triangles", terrain::obstacle_word(r.what),
                                    r.ox, r.oz, r.r, r.rock->base, r.rock->top, ground(r.ox, r.oz), rise,
                                    by_rock.count({r.ox, r.oz}) ? static_cast<int>(by_rock[{r.ox, r.oz}].tris.size()) : 0)));
        ++(r.what == terrain::ObstacleWhat::rock ? n_crag : n_boulder);
        const double R = r.r + 2.5;
        for (int d = 0; d < 8; ++d) {
            const double a = 2.0 * 3.14159265358979323846 * d / 8.0;
            const double sx = r.ox + std::sin(a) * R, sz = r.oz - std::cos(a) * R;
            // Heading towards the rock's centre (0 north, -Z; clockwise).
            const double heading = std::fmod(180.0 + 45.0 * d, 360.0);
            (void)preview.walk_check_place(sx, sz, heading);
            ++runs;
            for (int f = 0; f < 300; ++f) {
                terrain::WalkInput in;
                in.keys.w = true;
                in.keys.ctrl = (d % 2) == 1;
                in.keys.space = (f % 40) == 20;
                jumps += in.keys.space ? 1 : 0;
                std::uint64_t q = 0;
                (void)preview.walk_check_step(in, DT, q);
                const terrain::WalkState& w = preview.walk_state();
                ++frames;
                bool any_over = false;
                for (auto& [o, rr] : by_rock) {
                    if (std::abs(o.first - w.x) > 16.0 || std::abs(o.second - w.z) > 16.0) {
                        continue;
                    }
                    const Probe p = probe(rr, w.x, w.z, w.f);
                    any_over = any_over || (p.over && !p.inside && w.on_ground && p.below > ground(w.x, w.z) + 0.05 && w.f - p.below < 0.05);
                    if (!p.inside) {
                        continue;
                    }
                    ++inside_frames;
                    per_rock[o] = std::max(per_rock[o], p.depth);
                    if (p.depth > below_max) {
                        below_max = p.depth;
                        worst = fmt("rock at %.2f %.2f (approached the %s at %.1f %.1f from direction %d), frame %d: feet %.3f m under the drawn surface at %.2f %.2f, feet %.2f, "
                                    "ground %.2f%s",
                                    o.first, o.second, terrain::obstacle_word(r.what), r.ox, r.oz, d, f, p.depth, w.x, w.z, w.f, ground(w.x, w.z),
                                    w.on_ground ? "" : " (in the air)");
                    }
                }
                on_rock += any_over ? 1 : 0;
            }
        }
    }
    // The VR walk's step (vr_walk_step, as terrain_preview_vr.cpp drives it,
    // with the scene's collision world at the VR body's radius): the same
    // approaches with the left stick forward (run on odd ones), the right
    // stick pushed up every 50 frames (a jump), the head bobbing in the room
    // (0.2 m forward and back, crouching 0.5 m) as when jumping about.
    double vr_below = 0.0;
    int vr_inside = 0, vr_frames = 0, vr_jumps = 0, vr_on_rock = 0;
    std::string vr_worst;
    double vr_worst_x = 0.0, vr_worst_z = 0.0, vr_worst_f = 0.0;
    int vr_debug_lines = 0;
    {
        terrain::CollideWorld world = preview.walk_world().collide;
        world.radius = terrain::VR_BODY_R_M;
        const terrain::VrGround vg = world.support;
        terrain::VrConfig cfg;
        cfg.eye = 1.7;
        constexpr double VDT = 1.0 / 90.0;
        for (const terrain::Shape& r : rocks) {
            const double R = r.r + 2.5;
            for (int d = 0; d < 8; ++d) {
                const double a = 2.0 * 3.14159265358979323846 * d / 8.0;
                terrain::VrStart st;
                st.x = r.ox + std::sin(a) * R;
                st.z = r.oz - std::cos(a) * R;
                st.heading_deg = std::fmod(180.0 + 45.0 * d, 360.0);
                terrain::VrPose head;
                head.position = {0.0, 1.7, 0.0};
                terrain::VrState vs = terrain::vr_start_state(st, head, vg, cfg);
                terrain::VrWalk vw;
                terrain::vr_walk_place(vw, vs, head, vg, cfg, &world);
                double prev_feet = vw.feet, prev_x = st.x, prev_z = st.z;
                double run_below = 0.0;
                bool vr_debug_done = false;
                for (int f = 0; f < 450; ++f) {
                    terrain::VrInput in;
                    in.focused = true;
                    in.left = {0.0, (d % 2) == 1 ? 1.0 : 0.6};
                    in.grip = (d % 2) == 1 ? 1.0 : 0.0;  // r10: run (the grip) on odd ones; before, every VR approach walked
                    const bool jump = (f % 50) >= 25 && (f % 50) < 28;
                    in.right = {0.0, jump ? 1.0 : 0.0};
                    const double t = f * VDT;
                    in.head.position = {0.0, 1.7 - 0.25 * (1.0 - std::cos(t * 2.1)), -0.2 * std::sin(t * 1.3)};
                    const terrain::VrWalkEvents ev = terrain::vr_walk_step(vw, vs, in, VDT, vg, cfg, st, &world, false);
                    vr_jumps += ev.jumped ? 1 : 0;
                    ++vr_frames;
                    const terrain::VrVec3 h = terrain::origin_point(vs.origin, in.head.position);
                    bool any_over = false;
                    for (auto& [o, rr] : by_rock) {
                        if (std::abs(o.first - h.x) > 16.0 || std::abs(o.second - h.z) > 16.0) {
                            continue;
                        }
                        const Probe p = probe(rr, h.x, h.z, vw.feet);
                        any_over = any_over || (p.over && !p.inside && !vw.air && p.below > ground(h.x, h.z) + 0.05 && vw.feet - p.below < 0.05);
                        if (!p.inside) {
                            continue;
                        }
                        ++vr_inside;
                        run_below = std::max(run_below, p.depth);
                        if (p.depth > vr_below) {
                            vr_below = p.depth;
                            vr_worst_x = h.x;
                            vr_worst_z = h.z;
                            vr_worst_f = vw.feet;
                            vr_worst = fmt("rock at %.2f %.2f (approached the %s at %.1f %.1f from direction %d), frame %d: feet %.3f m under the drawn surface at %.2f %.2f, "
                                           "feet %.2f, ground %.2f%s%s",
                                           o.first, o.second, terrain::obstacle_word(r.what), r.ox, r.oz, d, f, p.depth, h.x, h.z, vw.feet, ground(h.x, h.z),
                                           vw.air ? " (in the air)" : "", ev.landed ? " (landed)" : "");
                        }
                    }
                    vr_on_rock += any_over ? 1 : 0;
                    if (vr_debug_lines < 6 && run_below > BELOW_MAX_M && !vr_debug_done) {
                        vr_debug_done = true;
                        ++vr_debug_lines;
                        TerrainChecker::info(gs(fmt("T292 (VR) first deep frame %d dir %d: head %.3f %.3f feet %.3f (before %.3f) air %d vy %.2f ground %.3f; jumped %d landed %d "
                                                    "blocked %d inside %d bumped %d wanted %.3f moved %.3f; previous head %.3f %.3f",
                                                    f, d, h.x, h.z, vw.feet, prev_feet, vw.air ? 1 : 0, vw.vy, vg(h.x, h.z), ev.jumped, ev.landed, ev.blocked, ev.inside,
                                                    ev.bumped, ev.wanted, ev.moved, prev_x, prev_z)));
                    }
                    prev_feet = vw.feet;
                    prev_x = h.x;
                    prev_z = h.z;
                }
            }
        }
    }
    const std::string vr_line = fmt("the VR walk's step, %d frames with %d jumps: standing on a rock %d frames; feet inside a drawn rock in %d frames, at most %.3f m", vr_frames,
                                    vr_jumps, vr_on_rock, vr_inside, vr_below);
    c.check(!rocks.empty() && vr_below <= BELOW_MAX_M, "T292 (VR) walking and jumping into the rocks of a place: " + gs(vr_line));
    if (!vr_worst.empty()) {
        TerrainChecker::info("T292 (VR) deepest: " + gs(vr_worst));
        // Diagnosis: what is over that point.
        const terrain::WalkWorld ww = preview.walk_world();
        for (auto& [o, rr] : by_rock) {
            std::string hits;
            for (const TerrainPreview::WalkTri* t : rr.tris) {
                const double y = terrain::triangle_vertical_hit(t->a, t->b, t->c, vr_worst_x, vr_worst_z);
                if (std::isfinite(y)) {
                    hits += fmt(" %.2f", y);
                }
            }
            if (hits.empty()) {
                continue;
            }
            std::string shape;
            if (const std::vector<terrain::Shape>* list = ww.collide.shapes_at(vr_worst_x, vr_worst_z); list != nullptr) {
                for (const terrain::Shape& sh : *list) {
                    if (sh.rock && sh.ox == o.first && sh.oz == o.second) {
                        terrain::Body bb = terrain::body_at(vr_worst_f, terrain::VR_BODY_R_M);
                        shape = fmt(" shape: top here %.2f, base %.2f top %.2f, holds for the body at the feet %d, levels %d", terrain::rock_top(*sh.rock, vr_worst_x, vr_worst_z),
                                    sh.rock->base, sh.rock->top, terrain::inside(sh, terrain::WalkVec2{vr_worst_x, vr_worst_z}, bb) ? 1 : 0,
                                    static_cast<int>(sh.rock->above.size()));
                    }
                }
            }
            TerrainChecker::info(gs(fmt("T292 (VR)   rock at %.2f %.2f: drawn surfaces at%s;%s", o.first, o.second, hits.c_str(), shape.empty() ? " no shape in the cell list" : shape.c_str())));
        }
    }
    run_walk_rocktop_runs(preview, c, rocks, by_rock, ground);
    run_walk_seated_runs(preview, c, rocks, by_rock, ground, cx, cz);
    run_walk_trace_eyes(preview, by_rock, cx, cz);
    for (const auto& [o, depth] : per_rock) {
        if (depth > BELOW_MAX_M) {
            TerrainChecker::info(gs(fmt("T292 rock at %.2f %.2f: the feet up to %.3f m inside it", o.first, o.second, depth)));
        }
    }
    const std::string line = fmt("%d rocks round %.1f %.1f (%d crag pieces, %d boulders, up to %.1f m high, within %.0f m), %d walks with %d jumps, %d frames: standing on a "
                                 "rock %d frames; feet inside a drawn rock in %d frames, at most %.3f m",
                                 static_cast<int>(rocks.size()), cx, cz, n_crag, n_boulder, rise_hi, JUMP_RADIUS_M, runs, jumps, frames, on_rock, inside_frames, below_max);
    c.check(!rocks.empty() && below_max <= BELOW_MAX_M, "T292 walking and jumping into the rocks of a place: " + gs(line));
    if (!worst.empty()) {
        TerrainChecker::info("T292 deepest: " + gs(worst));
    }
}

}  // namespace unmapped
