// V3D-15 r4 (Paul's fall through a rock, 2026-12-17): T287, walking across
// the tops of large rocks. Each rock is stood on at its highest point and
// walked off in eight directions; every frame the feet are compared with the
// rock's drawn triangles (the crag shader's displacement included): the
// feet must never be inside the drawn rock (more than a hair below its
// surface) and, standing on it, not float far above it; and the walker must
// still come off its edge. With --walk-probe X Z the rock at that point is
// walked first (and from that point too).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"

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

}  // namespace unmapped
