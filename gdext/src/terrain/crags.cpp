#include "terrain/crags.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include "terrain/detail.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/species.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped::terrain {

namespace {

using V3 = std::array<float, 3>;

V3 add(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 mul(const V3& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
V3 unit(const V3& a) {
    const float l = std::sqrt(dot(a, a));
    return l > 1e-12f ? mul(a, 1.0f / l) : V3{0.0f, 1.0f, 0.0f};
}

// A keyed stream of floats in [0, 1) (24 bits).
struct Draw {
    std::uint64_t s;
    float next() {
        s = mix64(s + 0x9E3779B97F4A7C15ull);
        return static_cast<float>(s >> 40) / 16777216.0f;
    }
    float range(float a, float b) { return a + (b - a) * next(); }
    int pick(int n) { return static_cast<int>(next() * static_cast<float>(n)) % n; }
};

// --- Prototypes: noise-deformed icospheres (5.0b item 3) ---------------------------------------

// An icosphere of `level` subdivisions: unit directions and faces (outward
// counter-clockwise).
struct Ico {
    std::vector<V3> v;
    std::vector<std::array<std::uint32_t, 3>> f;
};

Ico icosphere(int level) {
    Ico s;
    const float t = 1.6180340f;
    s.v = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (V3& q : s.v) {
        q = unit(q);
    }
    s.f = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
           {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    for (int l = 0; l < level; ++l) {
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> mid;
        auto midpoint = [&](std::uint32_t a, std::uint32_t b) {
            const auto key = std::make_pair(std::min(a, b), std::max(a, b));
            const auto it = mid.find(key);
            if (it != mid.end()) {
                return it->second;
            }
            s.v.push_back(unit(add(s.v[a], s.v[b])));
            const auto i = static_cast<std::uint32_t>(s.v.size() - 1);
            mid.emplace(key, i);
            return i;
        };
        std::vector<std::array<std::uint32_t, 3>> g;
        for (const auto& tri : s.f) {
            const std::uint32_t a = midpoint(tri[0], tri[1]), b = midpoint(tri[1], tri[2]), c = midpoint(tri[2], tri[0]);
            g.push_back({tri[0], a, c});
            g.push_back({tri[1], b, a});
            g.push_back({tri[2], c, b});
            g.push_back({a, b, c});
        }
        s.f = std::move(g);
    }
    return s;
}

// Smooth value noise in [-1, 1] on the integer lattice (3D), keyed.
float noise3(std::uint64_t key, const V3& p) {
    const float fx = std::floor(p[0]), fy = std::floor(p[1]), fz = std::floor(p[2]);
    const auto ix = static_cast<std::int64_t>(fx), iy = static_cast<std::int64_t>(fy), iz = static_cast<std::int64_t>(fz);
    const auto s = [](float t) { return t * t * (3.0f - 2.0f * t); };
    const float tx = s(p[0] - fx), ty = s(p[1] - fy), tz = s(p[2] - fz);
    const auto val = [key](std::int64_t a, std::int64_t b, std::int64_t c) {
        const std::uint64_t h = mix64(key ^ (static_cast<std::uint64_t>(a) * 0x9E3779B97F4A7C15ull) ^ (static_cast<std::uint64_t>(b) * 0xC2B2AE3D27D4EB4Full) ^
                                      (static_cast<std::uint64_t>(c) * 0x165667B19E3779F9ull));
        return static_cast<float>(h >> 40) / 8388608.0f - 1.0f;
    };
    float out = 0.0f;
    for (int c = 0; c < 2; ++c) {
        float plane = 0.0f;
        for (int b = 0; b < 2; ++b) {
            const float a0 = val(ix, iy + b, iz + c), a1 = val(ix + 1, iy + b, iz + c);
            const float row = a0 + (a1 - a0) * tx;
            plane = b == 0 ? row : plane + (row - plane) * ty;
        }
        out = c == 0 ? plane : out + (plane - out) * tz;
    }
    return out;
}

// A direction in the XZ plane, uniform in angle (rejection in the unit disc).
V3 disc_dir(Draw& r) {
    for (int i = 0; i < 32; ++i) {
        const float x = r.range(-1.0f, 1.0f), z = r.range(-1.0f, 1.0f);
        const float d = x * x + z * z;
        if (d > 0.01f && d <= 1.0f) {
            return unit({x, 0.0f, z});
        }
    }
    return {1.0f, 0.0f, 0.0f};
}

// A direction on the sphere with y in [ylo, yhi], uniform in the band.
V3 band_dir(Draw& r, float ylo, float yhi) {
    const float y = r.range(ylo, yhi);
    const V3 h = disc_dir(r);
    const float s = std::sqrt(std::max(0.0f, 1.0f - y * y));
    return {h[0] * s, y, h[2] * s};
}

struct Shape {
    float pw = 2.0f;                         // superellipsoid exponent: 2 a sphere, 6 to 9 a rounded box
    float ex = 1.0f, ey = 0.5f, ez = 0.8f;  // radii
    float lump = 0.1f, lump_f = 1.3f;        // low-frequency displacement
    float chip = 0.03f, chip_f = 4.5f;       // high-frequency displacement
    float grain = 0.012f;                    // after the cuts: the facets' unevenness
    struct Cut {
        V3 n;
        float share;     // of the extent along n cut away
        float strength;  // 1 a flat facet, less a rounded one
    };
    std::vector<Cut> cuts;
    int steps = 0;          // bedding terraces on the upper part (0 none)
    float step_k = 0.0f;    // their strength
    V3 step_n{0, 1, 0};     // the bedding normal of the terraces
};

// An edge or corner direction of a box, jittered (a chamfer wears that edge); `top`: upper ones only.
V3 edge_dir(Draw& r, bool top) {
    V3 d{0.0f, 1.0f, 0.0f};
    for (int i = 0; i < 16; ++i) {
        const int k = r.pick(20);
        if (k < 12) {
            const float a = (k & 1) != 0 ? 1.0f : -1.0f, b = (k & 2) != 0 ? 1.0f : -1.0f;
            const int axis = k / 4;  // the zero component
            d = axis == 0 ? V3{0.0f, a, b} : axis == 1 ? V3{a, 0.0f, b} : V3{a, b, 0.0f};
        } else {
            const int c = k - 12;
            d = {(c & 1) != 0 ? 1.0f : -1.0f, (c & 2) != 0 ? 1.0f : -1.0f, (c & 4) != 0 ? 1.0f : -1.0f};
        }
        if (!top || d[1] > 0.0f) {
            break;
        }
    }
    return unit(add(d, V3{r.range(-0.15f, 0.15f), r.range(-0.15f, 0.15f), r.range(-0.15f, 0.15f)}));
}

// The shape parameters of a form (5.0c item 3).
Shape form_shape(Draw& r, int form) {
    Shape s;
    const auto cuts = [&](int n, float ylo, float yhi, float lo, float hi, float strength) {
        for (int i = 0; i < n; ++i) {
            s.cuts.push_back({band_dir(r, ylo, yhi), r.range(lo, hi), strength});
        }
    };
    const auto chamfers = [&](int n, float lo, float hi, bool top) {
        for (int i = 0; i < n; ++i) {
            s.cuts.push_back({edge_dir(r, top), r.range(lo, hi), 1.0f});
        }
    };
    switch (form) {
        case FORM_TOR:
        case FORM_SPLIT:
            // A weathered corestone: rounded, lumpy, soft facets.
            s.pw = r.range(2.1f, 2.6f);
            s.ez = r.range(0.65f, 1.0f);
            s.ey = r.range(0.55f, 0.85f);
            s.lump = form == FORM_TOR ? r.range(0.14f, 0.24f) : r.range(0.1f, 0.16f);
            s.lump_f = r.range(1.0f, 1.8f);
            s.chip = r.range(0.03f, 0.05f);
            cuts(form == FORM_TOR ? 3 + r.pick(3) : 2 + r.pick(3), -0.2f, 0.7f, 0.08f, 0.22f, r.range(0.5f, 0.75f));
            break;
        case FORM_WHALEBACK:
            // Low and smooth, with a plucked (steeper, rougher) lee end.
            s.pw = 2.0f;
            s.ez = r.range(0.5f, 0.7f);
            s.ey = r.range(0.4f, 0.55f);
            s.lump = r.range(0.05f, 0.09f);
            s.lump_f = r.range(1.0f, 1.4f);
            s.chip = r.range(0.012f, 0.022f);
            s.grain = 0.008f;
            s.cuts.push_back({unit({1.0f, r.range(0.2f, 0.5f), r.range(-0.2f, 0.2f)}), r.range(0.12f, 0.22f), 0.85f});
            s.cuts.push_back({V3{0.0f, 1.0f, 0.0f}, r.range(0.04f, 0.08f), 0.5f});
            break;
        case FORM_BLOCK:
            // A joint block: a rounded box, its edges chamfered by wear, one tilted joint face.
            s.pw = r.range(6.0f, 9.0f);
            s.ez = r.range(0.6f, 1.0f);
            s.ey = r.range(0.6f, 0.9f);
            s.lump = r.range(0.03f, 0.05f);
            s.lump_f = 1.2f;
            s.chip = r.range(0.02f, 0.035f);
            chamfers(4 + r.pick(4), 0.05f, 0.12f, false);
            cuts(1, 0.1f, 0.6f, 0.1f, 0.25f, 1.0f);
            break;
        case FORM_SLAB:
            // A flake: a plate with a broken rim and worn top edges (placed tilted, 5.0c item 3).
            s.pw = r.range(6.0f, 8.0f);
            s.ez = r.range(0.7f, 1.0f);
            s.ey = 0.5f;
            s.lump = r.range(0.03f, 0.05f);
            s.chip = r.range(0.02f, 0.04f);
            cuts(4 + r.pick(4), -0.15f, 0.15f, 0.06f, 0.2f, 1.0f);
            chamfers(2, 0.06f, 0.14f, true);
            break;
        case FORM_WEDGE:
            // A block whose top slopes down to one edge.
            s.pw = r.range(5.0f, 7.0f);
            s.ez = r.range(0.6f, 1.0f);
            s.ey = r.range(0.7f, 1.0f);
            s.lump = 0.04f;
            s.chip = 0.03f;
            s.cuts.push_back({unit({r.range(-0.2f, 0.2f), 1.0f, (r.next() < 0.5f ? -1.0f : 1.0f) * r.range(0.7f, 1.1f)}), r.range(0.35f, 0.5f), 1.0f});
            chamfers(2 + r.pick(3), 0.05f, 0.12f, false);
            break;
        case FORM_FIN:
            // A blade along the joints (placed narrow) with a ragged crest.
            s.pw = r.range(5.0f, 7.0f);
            s.ez = 0.5f;
            s.ey = 1.0f;
            s.lump = 0.05f;
            s.chip = 0.035f;
            cuts(2 + r.pick(2), 0.55f, 0.9f, 0.1f, 0.25f, 1.0f);
            chamfers(2, 0.05f, 0.1f, false);
            break;
        case FORM_STACK:
            // The lower part of a stack: a low, wide, rounded block.
            s.pw = r.range(3.0f, 4.0f);
            s.ez = r.range(0.7f, 0.95f);
            s.ey = 0.45f;
            s.lump = r.range(0.06f, 0.1f);
            s.chip = 0.03f;
            cuts(2 + r.pick(2), -0.1f, 0.5f, 0.06f, 0.15f, 0.7f);
            break;
        case FORM_MASS:
            // Mass or ledge: long and low, a bedding plane on top, stepped (5.0b's C).
            s.ez = r.range(0.35f, 0.75f);
            s.ey = r.range(0.3f, 0.5f);
            s.lump = r.range(0.12f, 0.2f);
            s.chip = r.range(0.03f, 0.05f);
            s.cuts.push_back({unit({r.range(-0.25f, 0.25f), 1.0f, r.range(-0.25f, 0.25f)}), r.range(0.15f, 0.35f), 0.8f});
            cuts(2 + r.pick(4), 0.2f, 0.75f, 0.06f, 0.25f, 0.6f);
            s.steps = 1 + r.pick(2);
            s.step_k = r.range(0.25f, 0.5f);
            s.step_n = s.cuts[0].n;
            break;
        default:
            // Pavement: a flat plate with a broken rim (5.0b's D).
            s.ez = r.range(0.55f, 0.95f);
            s.ey = r.range(0.25f, 0.4f);
            s.lump = r.range(0.04f, 0.09f);
            s.chip = r.range(0.02f, 0.04f);
            s.cuts.push_back({unit({r.range(-0.2f, 0.2f), 1.0f, r.range(-0.2f, 0.2f)}), r.range(0.3f, 0.45f), 1.0f});
            cuts(4 + r.pick(4), -0.15f, 0.15f, 0.06f, 0.28f, 1.0f);
            break;
    }
    return s;
}

// One shell's points on an icosphere (not yet in the unit box).
std::vector<V3> shell_points(const Shape& s, std::uint64_t key, const Ico& ico) {
    std::vector<V3> pts(ico.v.size());
    for (std::size_t i = 0; i < ico.v.size(); ++i) {
        const V3& d = ico.v[i];
        // The superellipsoid's radius along d (1 for a sphere).
        float se = 1.0f;
        if (s.pw > 2.01f) {
            const float m = std::pow(std::abs(d[0]), s.pw) + std::pow(std::abs(d[1]), s.pw) + std::pow(std::abs(d[2]), s.pw);
            se = std::pow(std::max(m, 1e-6f), -1.0f / s.pw);
        }
        const float rad = se * (1.0f + s.lump * noise3(key, mul(d, s.lump_f)) + s.chip * noise3(key ^ 0xC4100ull, add(mul(d, s.chip_f), V3{17.0f, 3.0f, 9.0f})));
        const V3 q = mul(d, rad);
        pts[i] = {q[0] * s.ex, q[1] * s.ey, q[2] * s.ez};
    }
    // Cuts: points beyond a plane are pulled onto it (chipped facets).
    for (const Shape::Cut& c : s.cuts) {
        float hi = -1e9f, lo = 1e9f;
        for (const V3& q : pts) {
            hi = std::max(hi, dot(c.n, q));
            lo = std::min(lo, dot(c.n, q));
        }
        const float at = hi - c.share * (hi - lo);
        for (V3& q : pts) {
            const float e = dot(c.n, q) - at;
            if (e > 0.0f) {
                q = sub(q, mul(c.n, c.strength * e));
            }
        }
    }
    // Terraces along the bedding on the upper part: stepped ledges.
    if (s.steps > 0) {
        float hi = -1e9f, lo = 1e9f;
        for (const V3& q : pts) {
            hi = std::max(hi, dot(s.step_n, q));
            lo = std::min(lo, dot(s.step_n, q));
        }
        const float span = std::max(hi - lo, 1e-3f);
        for (V3& q : pts) {
            const float t = (dot(s.step_n, q) - lo) / span;
            if (t <= 0.35f) {
                continue;
            }
            const float u = (t - 0.35f) / 0.65f * static_cast<float>(s.steps);
            const float fl = std::floor(u);
            const float fr = u - fl;
            const float sm = std::clamp((fr - 0.55f) / 0.45f, 0.0f, 1.0f);
            const float stepped = (fl + sm * sm * (3.0f - 2.0f * sm)) / static_cast<float>(s.steps) * 0.65f + 0.35f;
            const float nt = t + s.step_k * (stepped - t);
            q = add(q, mul(s.step_n, (nt - t) * span));
        }
    }
    // Grain: the facets are not planes.
    for (std::size_t i = 0; i < pts.size(); ++i) {
        const float g = s.grain * noise3(key ^ 0x6721A1ull, mul(pts[i], 9.0f));
        pts[i] = add(pts[i], mul(ico.v[i], g));
    }
    return pts;
}

// Points into the box [lo, hi] (per axis).
void into_box(std::vector<V3>& pts, std::size_t from, std::size_t to, const V3& blo, const V3& bhi) {
    V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (std::size_t i = from; i < to; ++i) {
        for (std::size_t c = 0; c < 3; ++c) {
            lo[c] = std::min(lo[c], pts[i][c]);
            hi[c] = std::max(hi[c], pts[i][c]);
        }
    }
    for (std::size_t i = from; i < to; ++i) {
        for (std::size_t c = 0; c < 3; ++c) {
            pts[i][c] = blo[c] + (bhi[c] - blo[c]) * (pts[i][c] - lo[c]) / std::max(hi[c] - lo[c], 1e-6f);
        }
    }
}

// A prototype's shells on an icosphere: the points of every shell in turn (each ico.v.size() long),
// in the unit box, and a darkening per point (the faces of a split).
struct Shells {
    std::vector<V3> pts;
    std::vector<float> dark;
    int parts = 1;
};

Shells proto_shells(std::uint64_t seed, int p, const Ico& ico) {
    const std::uint64_t pk = static_cast<std::uint64_t>(static_cast<unsigned>(p)) + 1u;
    Draw r{mix64(seed ^ CRAG_KEY ^ (pk * 0x9E3779B97F4A7C15ull) ^ 0x464F524D53ull)};
    const int form = CRAG_PROTO_FORM[static_cast<std::size_t>(p)];
    const std::uint64_t key = mix64(seed ^ CRAG_KEY ^ (static_cast<std::uint64_t>(static_cast<unsigned>(p)) + 0x4E4F495345ull));
    const Shape s = form_shape(r, form);
    Shells out;
    const std::size_t nv = ico.v.size();
    if (form == FORM_SPLIT) {
        // One corestone cut in two along a plane, the halves apart by a gap; the cut faces dark.
        const std::vector<V3> base = shell_points(s, key, ico);
        const V3 n = unit({1.0f, r.range(-0.2f, 0.3f), r.range(-0.3f, 0.3f)});
        const float g = r.range(0.04f, 0.07f);
        out.parts = 2;
        out.pts.resize(2 * nv);
        out.dark.assign(2 * nv, 1.0f);
        for (std::size_t i = 0; i < nv; ++i) {
            const float e = dot(n, base[i]);
            out.pts[i] = e > -g ? sub(base[i], mul(n, e + g)) : base[i];
            out.dark[i] = e > -g ? 0.55f : 1.0f;
            out.pts[nv + i] = e < g ? add(base[i], mul(n, g - e)) : base[i];
            out.dark[nv + i] = e < g ? 0.55f : 1.0f;
        }
        into_box(out.pts, 0, 2 * nv, {-0.5f, 0.0f, -0.5f}, {0.5f, 1.0f, 0.5f});
        return out;
    }
    if (form == FORM_STACK) {
        // A smaller rounded block resting on a low wide one, a little sunk into it.
        const std::vector<V3> lower = shell_points(s, key, ico);
        Draw r2{mix64(r.s ^ 0x5550ull)};
        const Shape t = form_shape(r2, FORM_TOR);
        const std::vector<V3> upper = shell_points(t, key ^ 0x55505045ull, ico);
        const float s1 = r.range(0.45f, 0.6f), ox = r.range(-0.15f, 0.15f), oz = r.range(-0.12f, 0.12f);
        out.parts = 2;
        out.pts = lower;
        out.pts.insert(out.pts.end(), upper.begin(), upper.end());
        out.dark.assign(2 * nv, 1.0f);
        into_box(out.pts, 0, nv, {-0.5f, 0.0f, -0.5f}, {0.5f, 0.6f, 0.5f});
        into_box(out.pts, nv, 2 * nv, {ox - 0.5f * s1, 0.42f, oz - 0.45f * s1}, {ox + 0.5f * s1, 0.42f + 0.8f * s1, oz + 0.45f * s1});
        into_box(out.pts, 0, 2 * nv, {-0.5f, 0.0f, -0.5f}, {0.5f, 1.0f, 0.5f});
        return out;
    }
    out.pts = shell_points(s, key, ico);
    out.dark.assign(nv, 1.0f);
    into_box(out.pts, 0, nv, {-0.5f, 0.0f, -0.5f}, {0.5f, 1.0f, 0.5f});
    return out;
}

// Triangles with normals averaged over the faces within 35 deg (creases stay
// sharp, lumps smooth) and occlusion from concavity, times the shell's darkening.
void ico_mesh(const Ico& ico, const V3* pts, const float* dark, CragMesh& mesh) {
    const std::size_t nv = ico.v.size();
    std::vector<V3> fn(ico.f.size());
    std::vector<std::vector<std::uint32_t>> vf(nv);
    std::vector<std::vector<std::uint32_t>> nb(nv);
    for (std::size_t i = 0; i < ico.f.size(); ++i) {
        const auto& t = ico.f[i];
        fn[i] = cross(sub(pts[t[1]], pts[t[0]]), sub(pts[t[2]], pts[t[0]]));
        for (std::size_t k = 0; k < 3; ++k) {
            vf[t[k]].push_back(static_cast<std::uint32_t>(i));
            nb[t[k]].push_back(t[(k + 1) % 3]);
        }
    }
    // Occlusion: the vertex against its neighbours' mean along the smooth normal.
    std::vector<float> ao(nv, 1.0f);
    for (std::size_t v = 0; v < nv; ++v) {
        V3 sn{0, 0, 0}, m{0, 0, 0};
        float el = 0.0f;
        for (const std::uint32_t f : vf[v]) {
            sn = add(sn, fn[f]);
        }
        for (const std::uint32_t u : nb[v]) {
            m = add(m, pts[u]);
            el += std::sqrt(dot(sub(pts[u], pts[v]), sub(pts[u], pts[v])));
        }
        const float k = static_cast<float>(std::max<std::size_t>(nb[v].size(), 1));
        m = mul(m, 1.0f / k);
        el = std::max(el / k, 1e-4f);
        const float c = dot(unit(sn), sub(pts[v], m)) / el;  // > 0 convex, < 0 concave
        ao[v] = std::clamp(0.92f + 1.6f * c, 0.5f, 1.0f) * dark[v];
    }
    const float cos35 = 0.8191520f;
    for (std::size_t i = 0; i < ico.f.size(); ++i) {
        const auto& t = ico.f[i];
        const V3 own = unit(fn[i]);
        // Godot's front faces wind clockwise: emit in reverse.
        for (const std::uint32_t v : {t[0], t[2], t[1]}) {
            V3 n{0, 0, 0};
            for (const std::uint32_t f : vf[v]) {
                if (dot(unit(fn[f]), own) > cos35) {
                    n = add(n, fn[f]);
                }
            }
            n = unit(n);
            mesh.positions.insert(mesh.positions.end(), pts[v].begin(), pts[v].end());
            mesh.normals.insert(mesh.normals.end(), n.begin(), n.end());
            mesh.ao.push_back(ao[v]);
        }
    }
}

const Ico& ico_level(int level) {
    static const std::array<Ico, 4> levels = {icosphere(0), icosphere(1), icosphere(2), icosphere(3)};
    return levels[static_cast<std::size_t>(std::clamp(level, 0, 3))];
}

// Every prototype's level-0 points (the far hull's vertices; the rise is measured on them).
std::array<std::vector<V3>, CRAG_PROTOS> hull_points(std::uint64_t seed) {
    std::array<std::vector<V3>, CRAG_PROTOS> out;
    for (int p = 0; p < CRAG_PROTOS; ++p) {
        out[static_cast<std::size_t>(p)] = proto_shells(seed, p, ico_level(0)).pts;
    }
    return out;
}

}  // namespace

CragMesh build_crag_mesh(std::uint64_t seed, int p, int lod) {
    if (p < 0 || p >= CRAG_PROTOS || lod < 0 || lod >= CRAG_LODS) {
        return {};
    }
    // The masses keep level 3 near (they are the largest pieces); every other form level 2.
    const int form = CRAG_PROTO_FORM[static_cast<std::size_t>(p)];
    const Ico& ico = ico_level(lod == 2 ? 0 : lod == 1 ? 1 : form == FORM_MASS ? 3 : 2);
    const Shells sh = proto_shells(seed, p, ico);
    CragMesh mesh;
    mesh.parts = static_cast<std::uint8_t>(sh.parts);
    for (int k = 0; k < sh.parts; ++k) {
        const std::size_t at = static_cast<std::size_t>(k) * ico.v.size();
        ico_mesh(ico, sh.pts.data() + at, sh.dark.data() + at, mesh);
    }
    return mesh;
}

// --- The geology field ------------------------------------------------------------------------

namespace {

constexpr std::uint64_t GEO_SALT_DISTRICT = 0x6469737472696374ull;
constexpr std::uint64_t GEO_SALT_POCKET = 0x706f636b65747331ull;
constexpr std::uint64_t GEO_SALT_WARP = 0x7761727032303236ull;

std::uint64_t geo_hash(std::uint64_t seed, std::uint64_t salt, std::int64_t ix, std::int64_t iz) {
    return mix64(seed ^ CRAG_KEY ^ salt ^ (static_cast<std::uint64_t>(ix) * 0x9E3779B97F4A7C15ull) ^
                 (static_cast<std::uint64_t>(iz) * 0xC2B2AE3D27D4EB4Full));
}
float u16f(std::uint64_t h, int shift) { return static_cast<float>((h >> shift) & 0xFFFF) / 65536.0f; }

// Value noise in [-1, 1] on a lattice of `wave` metres (smooth).
float value_noise(std::uint64_t seed, std::uint64_t salt, float X, float Z, float wave) {
    const float fx = X / wave, fz = Z / wave;
    const float x0 = std::floor(fx), z0 = std::floor(fz);
    const auto ix = static_cast<std::int64_t>(x0), iz = static_cast<std::int64_t>(z0);
    float tx = fx - x0, tz = fz - z0;
    tx = tx * tx * (3.0f - 2.0f * tx);
    tz = tz * tz * (3.0f - 2.0f * tz);
    const auto val = [&](std::int64_t a, std::int64_t b) { return 2.0f * u16f(geo_hash(seed, salt, a, b), 8) - 1.0f; };
    const float a = val(ix, iz) + (val(ix + 1, iz) - val(ix, iz)) * tx;
    const float b = val(ix, iz + 1) + (val(ix + 1, iz + 1) - val(ix, iz + 1)) * tx;
    return a + (b - a) * tz;
}

struct Site {
    std::int64_t cx = 0, cz = 0;
    float x = 0.0f, z = 0.0f;
    float d2 = 1e30f;
    std::uint64_t h = 0;
};

Site nearest_site(std::uint64_t seed, std::uint64_t salt, float X, float Z, float cell) {
    const auto cx0 = static_cast<std::int64_t>(std::floor(X / cell));
    const auto cz0 = static_cast<std::int64_t>(std::floor(Z / cell));
    Site best;
    for (std::int64_t cz = cz0 - 1; cz <= cz0 + 1; ++cz) {
        for (std::int64_t cx = cx0 - 1; cx <= cx0 + 1; ++cx) {
            const std::uint64_t h = geo_hash(seed, salt, cx, cz);
            const float sx = (static_cast<float>(cx) + 0.1f + 0.8f * u16f(h, 0)) * cell;
            const float sz = (static_cast<float>(cz) + 0.1f + 0.8f * u16f(h, 16)) * cell;
            const float d2 = (sx - X) * (sx - X) + (sz - Z) * (sz - Z);
            if (d2 < best.d2) {
                best = {cx, cz, sx, sz, d2, h};
            }
        }
    }
    return best;
}

int pick_character(float u) {
    int acc = 0;
    for (int c = 0; c < GEO_CHARACTERS; ++c) {
        acc += GEO_CHARACTER_PCT[static_cast<std::size_t>(c)];
        if (u * 100.0f < static_cast<float>(acc)) {
            return c;
        }
    }
    return GEO_CHARACTERS - 1;
}

}  // namespace

Geology crag_geology(std::uint64_t seed, float X, float Z) noexcept {
    Geology g;
    const float wx = GEO_WARP_M * value_noise(seed, GEO_SALT_WARP, X, Z, GEO_WARP_WAVE_M);
    const float wz = GEO_WARP_M * value_noise(seed, GEO_SALT_WARP ^ 0x5555ull, X + 1000.0f, Z - 1000.0f, GEO_WARP_WAVE_M);
    const Site d = nearest_site(seed, GEO_SALT_DISTRICT, X + wx, Z + wz, GEO_DISTRICT_M);
    g.district = static_cast<std::uint32_t>((d.cx + 32768) & 0xFFFF) | (static_cast<std::uint32_t>((d.cz + 32768) & 0xFFFF) << 16);
    g.character = pick_character(u16f(d.h, 32));
    const float ud = u16f(d.h, 48);
    float density = ud < 0.25f ? 0.1f + ud : 0.7f + 0.9f * (ud - 0.25f) / 0.75f;
    const Site p = nearest_site(seed, GEO_SALT_POCKET, X, Z, GEO_POCKET_M);
    g.pocket = static_cast<std::uint32_t>((p.cx + 32768) & 0xFFFF) | (static_cast<std::uint32_t>((p.cz + 32768) & 0xFFFF) << 16);
    const std::uint64_t ph = mix64(p.h ^ 0xA5A5A5A5ull);
    const float uf = u16f(ph, 0);
    density *= uf < 0.2f ? 0.1f : uf < 0.45f ? 0.5f : uf < 0.75f ? 1.0f : 1.9f;
    g.local = g.character;
    if (u16f(ph, 16) < 0.22f) {
        int other = pick_character(u16f(ph, 32));
        if (other == g.character || other == GEO_JOINTED) {
            other = (g.character + 1 + static_cast<int>((ph >> 60) % 4)) % GEO_CHARACTERS;
            if (other == GEO_JOINTED) {
                other = GEO_SCREE;
            }
        }
        g.local = other;
    }
    const auto& wt = GEO_WEIGHTS[static_cast<std::size_t>(g.local)];
    for (std::size_t f = 0; f < CRAG_FAMILIES; ++f) {
        g.w[f] = static_cast<float>(wt[f]) / 1000.0f;
    }
    if (u16f(ph, 48) * 1000.0f < static_cast<float>(GEO_A_BLOB_PM[static_cast<std::size_t>(g.character)])) {
        const float rad = 14.0f + 24.0f * u16f(mix64(ph), 0);
        if (p.d2 < rad * rad) {
            g.blob = true;
            for (float& w : g.w) {
                w *= 0.3f;
            }
            g.w[FAM_A] = 1.0f;
            density = std::max(density, 0.9f);
        }
    }
    g.density = density;
    return g;
}

// --- Placement --------------------------------------------------------------------------------

namespace {

struct Ctx {
    const CragInputs& in;
    const RockPlan& rp;
    const DetailPlan& dp;
    const GroundField& field;
    float origin;
    float map_m;
    V3 bed;  // the bedding normal
    explicit Ctx(const CragInputs& i)
        : in(i), rp(*i.rock), dp(*i.plan), field(*i.field), origin(-8.0f * static_cast<float>(i.plan->n)),
          map_m(16.0f * static_cast<float>(i.plan->n)) {
        const float dip = static_cast<float>(rp.dip_pm) / 1000.0f;
        bed = unit({dip * static_cast<float>(rp.dx) / 1024.0f, 1.0f, dip * static_cast<float>(rp.dz) / 1024.0f});
    }
    [[nodiscard]] int fine(float X) const {
        const float f = (X - origin) / static_cast<float>(dp.s);
        return std::clamp(static_cast<int>(std::lround(f)), 0, dp.v - 1);
    }
    [[nodiscard]] int cell(float X) const {
        return std::clamp(static_cast<int>(std::floor((X - origin) / 16.0f)), 0, dp.n - 1);
    }
    [[nodiscard]] std::size_t cell_at(float X, float Z) const {
        return static_cast<std::size_t>(cell(Z)) * static_cast<std::size_t>(dp.n) + static_cast<std::size_t>(cell(X));
    }
    [[nodiscard]] std::int64_t w(float X, float Z) const { return rock_omega(rp, dp, fine(X), fine(Z)); }
    // Rock ground in the wider sense: the larger of rk and the ground's rock
    // share (V3D-02), under the same pad factor and water gap as w.
    [[nodiscard]] std::int64_t ground_w(float X, float Z) const {
        const std::size_t c = cell_at(X, Z);
        std::int64_t base = rp.cells.rk.empty() ? 0 : rp.cells.rk[c];
        if (in.cells != nullptr && !in.cells->rock.empty()) {
            base = std::max<std::int64_t>(base, static_cast<std::int64_t>(in.cells->rock[c]) * 1000 / 255);
        }
        if (base <= 0) {
            return 0;
        }
        const int xf = fine(X), zf = fine(Z);
        const std::int64_t xm = static_cast<std::int64_t>(xf) * dp.s;
        const std::int64_t zm = static_cast<std::int64_t>(zf) * dp.s;
        const std::int64_t pad = pad_noise_factor(dp, xm, zm);
        if (pad <= 0) {
            return 0;
        }
        std::int64_t tau = 1000;
        if (rp.water != nullptr) {
            const std::int64_t o = -8000 * static_cast<std::int64_t>(dp.n);
            tau = water_gap_tau(in.gap != nullptr ? *in.gap : rp.gap, *rp.water, o + 1000 * xm, o + 1000 * zm);
        }
        if (tau <= 0 || world(X, Z) < 2.0f) {  // the world height: k-free (T142)
            return 0;
        }
        return base * pad / 1000;
    }
    [[nodiscard]] float ground(float X, float Z) const { return ground_drawn(field, X, Z); }
    // The cell's slope normal at the target relief (aspect and gd_t: k-free).
    [[nodiscard]] V3 ground_normal(float X, float Z) const {
        const std::size_t c = cell_at(X, Z);
        const auto a = aspect(c);
        const float t = static_cast<float>(gd_t(c)) / 320.0f;
        return unit({a[0] * t, 1.0f, a[1] * t});
    }
    [[nodiscard]] float world(float X, float Z) const { return static_cast<float>(field_mm(dp, fine(X), fine(Z))) / 1000.0f; }
    [[nodiscard]] bool ridge(float X, float Z) const {
        const float s = RIDGE_STEP_M;
        const float m = 0.25f * (world(X + s, Z) + world(X - s, Z) + world(X, Z + s) + world(X, Z - s));
        const float q = static_cast<float>(CRAG_TARGET_KQ) / static_cast<float>(rp.cells.cal_pm);
        if ((world(X, Z) - m) * q > RIDGE_RISE_M) {
            return true;
        }
        const float s2 = 2.0f * s;
        const float m2 = 0.25f * (world(X + s2, Z) + world(X - s2, Z) + world(X, Z + s2) + world(X, Z - s2));
        return (world(X, Z) - m2) * q > 2.0f * RIDGE_RISE_M;
    }
    [[nodiscard]] std::int64_t gd_t(std::size_t c) const {
        return static_cast<std::int64_t>(rp.cells.g[c]) * CRAG_TARGET_KQ / std::max<std::int64_t>(rp.cells.cal_pm, 1);
    }
    [[nodiscard]] std::array<float, 2> aspect(std::size_t c) const {
        const float ax = static_cast<float>(rp.cells.ax[c]);
        const float az = static_cast<float>(rp.cells.az[c]);
        const float l = std::sqrt(ax * ax + az * az);
        return l > 1e-3f ? std::array<float, 2>{ax / l, az / l} : std::array<float, 2>{1.0f, 0.0f};
    }
    // Snow held on the drawn ground (0 to 255): full to 20 deg, none from 35 deg.
    [[nodiscard]] int snow_hold(float X, float Z) const {
        const float q = static_cast<float>(CRAG_TARGET_KQ) / static_cast<float>(rp.cells.cal_pm);
        const float hx = (world(X + 4.0f, Z) - world(X - 4.0f, Z)) * q;
        const float hz = (world(X, Z + 4.0f) - world(X, Z - 4.0f)) * q;
        const float t = std::sqrt(hx * hx + hz * hz) / 8.0f;
        return static_cast<int>(std::lround(255.0f * std::clamp((0.70f - t) / (0.70f - 0.36f), 0.0f, 1.0f)));
    }
    [[nodiscard]] static std::int64_t wfac(std::int64_t w) { return std::min<std::int64_t>(1000, w * 1000 / CRAG_W_FULL); }
    [[nodiscard]] std::uint8_t variant(float X, float Z) const {
        if (in.cells == nullptr || in.cells->rock_variant.empty()) {
            return 11;
        }
        return in.cells->rock_variant[cell_at(X, Z)];
    }
};

// Every prototype's level-0 points per seed (computed once; the rise is measured on them).
using HullTable = std::array<std::vector<V3>, CRAG_PROTOS>;
const HullTable& hulls(std::uint64_t seed) {
    static std::mutex mutex;
    static std::map<std::uint64_t, std::unique_ptr<HullTable>> cache;
    std::lock_guard<std::mutex> lock(mutex);
    auto& slot = cache[seed];
    if (!slot) {
        slot = std::make_unique<HullTable>(hull_points(seed));
    }
    return *slot;
}

// The honest rise (5.0c item 3): the highest hull point above the drawn ground beneath it.
float hull_rise(const Ctx& c, const std::vector<V3>& hull, const V3& o, const V3& bx, const V3& by, const V3& bz) {
    float rise = -1e9f;
    for (const V3& v : hull) {
        const V3 q = add(o, add(mul(bx, v[0]), add(mul(by, v[1]), mul(bz, v[2]))));
        rise = std::max(rise, q[1] - c.ground(q[0], q[2]));
    }
    return rise;
}

// A piece seated in the ground (5.0b items 1 and 4): centre (X, Z), horizontal
// first axis xh, up axis `up`, width w and depth d, its rise above the ground at
// its centre and its buried share. Its base lies under the drawn ground at nine
// footprint points by at least 0.15 m and a tenth of its height. False when
// its centre or a corner leaves rock ground.
bool seat(const Ctx& c, float X, float Z, const V3& xh, const V3& up, float w, float d, float rise, float buried, int proto, int cls,
          std::uint32_t key, std::vector<CragPiece>& out) {
    if (X < c.origin + 1.0f || Z < c.origin + 1.0f || X > c.origin + c.map_m - 1.0f || Z > c.origin + c.map_m - 1.0f) {
        return false;
    }
    if (c.ground_w(X, Z) <= 0) {
        return false;
    }
    const V3 xa = unit(sub(xh, mul(up, dot(xh, up))));
    const V3 za = cross(xa, up);
    for (const float sx : {-0.5f, 0.5f}) {
        for (const float sz : {-0.5f, 0.5f}) {
            const V3 o = add(mul(xa, w * sx), mul(za, d * sz));
            if (c.ground_w(X + o[0], Z + o[2]) <= 0) {
                return false;
            }
        }
    }
    const float gc = c.ground(X, Z);
    const float uy = std::max(up[1], 0.5f);
    float h = rise / ((1.0f - buried) * uy);
    {
        // The rise is over the ground beneath the top, which a tilted piece moves off the centre.
        const float tx = X + up[0] * (1.0f - buried) * h, tz = Z + up[2] * (1.0f - buried) * h;
        h = std::max(rise + c.ground(tx, tz) - gc, 0.3f * rise) / ((1.0f - buried) * uy);
    }
    V3 o{X - up[0] * buried * h, gc - up[1] * buried * h, Z - up[2] * buried * h};
    const float margin = 0.15f + 0.1f * h;
    float lower = 0.0f;
    for (const float sx : {-0.5f, 0.0f, 0.5f}) {
        for (const float sz : {-0.5f, 0.0f, 0.5f}) {
            const V3 q = add(o, add(mul(xa, w * sx), mul(za, d * sz)));
            lower = std::max(lower, margin - (c.ground(q[0], q[2]) - q[1]));
        }
    }
    if (lower > 0.0f) {
        // Lower the piece and keep its top: it grows into the ground.
        h += lower / uy;
        o[1] -= lower;
    }
    {
        // The top as built: no higher above the ground beneath it than the rise asked.
        const V3 top = add(o, mul(up, h));
        const float over = top[1] - c.ground(top[0], top[2]) - rise;
        if (over > 0.0f) {
            h = std::max(h - over / uy, 0.5f * h);
        }
    }
    // The honest rise (5.0c item 3): the hull's highest point above the ground beneath it, trimmed
    // (twice: a lower piece moves its highest point) to the rise asked plus a tolerance.
    const std::vector<V3>& hull = hulls(c.in.seed)[static_cast<std::size_t>(proto)];
    for (int pass = 0; pass < 3; ++pass) {
        const float got = hull_rise(c, hull, o, mul(xa, w), mul(up, h), mul(za, d));
        const float over = got - rise - 0.03f;
        if (over <= 0.0f) {
            break;
        }
        h = std::max(h - over / uy, 0.5f * h);
    }
    {
        // No discs: a thin piece lying flat sinks flush (rise at most 0.25 m).
        const V3 gn = c.ground_normal(X, Z);
        if (h < 0.15f * std::max(w, d) && dot(up, gn) > 0.978f) {
            const float got = hull_rise(c, hull, o, mul(xa, w), mul(up, h), mul(za, d));
            if (got > 0.25f) {
                o[1] -= got - 0.25f;
            }
        }
    }
    // The footprint around the sunk origin (a tilted piece's origin lies off the centre) on rock ground too.
    for (const float sx : {-0.5f, 0.0f, 0.5f}) {
        for (const float sz : {-0.5f, 0.0f, 0.5f}) {
            if ((sx == 0.0f) != (sz == 0.0f)) {
                continue;
            }
            if (c.ground_w(o[0] + xa[0] * w * sx + za[0] * d * sz, o[2] + xa[2] * w * sx + za[2] * d * sz) <= 0) {
                return false;
            }
        }
    }
    CragPiece p;
    p.origin = o;
    const V3 bx = mul(xa, w), by = mul(up, h), bz = mul(za, d);
    p.basis = {bx[0], bx[1], bx[2], by[0], by[1], by[2], bz[0], bz[1], bz[2]};
    p.ground = gc;
    p.size = std::max(w, d);
    p.proto = static_cast<std::uint8_t>(proto);
    p.family = 0;  // set by the caller
    p.form = static_cast<std::uint8_t>(CRAG_PROTO_FORM[static_cast<std::size_t>(proto)]);
    p.cls = static_cast<std::uint8_t>(cls == CRAG_SMALL ? CRAG_SMALL : p.size >= CRAG_FAR_MIN_M ? CRAG_LARGE : CRAG_MEDIUM);
    const std::size_t cell = c.cell_at(X, Z);
    if (c.in.cells != nullptr) {
        if (!c.in.cells->rock_variant.empty()) {
            p.rock_id = c.in.cells->rock_variant[cell];
            // Texture weights: the shares of the ground's rock at nine points around the piece.
            const float rr = std::max(8.0f, 0.5f * p.size);
            int n15 = 0, n16 = 0;
            for (const float oz : {-rr, 0.0f, rr}) {
                for (const float ox : {-rr, 0.0f, rr}) {
                    const std::uint8_t id = c.variant(X + ox, Z + oz);
                    n15 += id == 15 ? 1 : 0;
                    n16 += id == 16 ? 1 : 0;
                }
            }
            p.t15 = static_cast<std::uint8_t>(n15 * 255 / 9);
            p.t16 = static_cast<std::uint8_t>(n16 * 255 / 9);
        }
        if (!c.in.cells->snow_line.empty()) {
            p.snow = static_cast<std::uint8_t>(c.in.cells->snow_line[cell] * c.snow_hold(X, Z) / 255);
        }
    }
    p.key = key;
    p.fx = X;
    p.fz = Z;
    const float l = std::sqrt(xa[0] * xa[0] + xa[2] * xa[2]);
    p.ux = l > 1e-4f ? xa[0] / l : 1.0f;
    p.uz = l > 1e-4f ? xa[2] / l : 0.0f;
    p.hu = 0.5f * w;
    p.hv = 0.5f * d;
    out.push_back(p);
    return true;
}

std::uint64_t square_hash(std::uint64_t seed, int kind, std::int64_t gx, std::int64_t gz) {
    return mix64(seed ^ CRAG_KEY ^ (static_cast<std::uint64_t>(kind + 16) << 56) ^ (static_cast<std::uint64_t>(gx) << 28) ^
                 static_cast<std::uint64_t>(gz));
}

// Form tables per family (5.0c item 3, per mille; tor, whaleback, block, slab, wedge, fin, split, stack, mass, pavement).
constexpr std::array<std::array<int, CRAG_FORMS>, CRAG_FAMILIES> FORM_TABLE = {{
    {150, 0, 250, 200, 250, 150, 0, 0, 0, 0},      // A jointed outcrop
    {350, 200, 120, 0, 80, 0, 150, 100, 0, 0},     // B boulders
    {200, 400, 100, 50, 0, 50, 0, 0, 200, 0},      // C masses (mass always on ridges and the steepest)
    {250, 300, 0, 200, 0, 0, 0, 0, 0, 250},        // D slabs and pavement
    {300, 0, 250, 50, 150, 0, 150, 100, 0, 0},     // E block fields
}};
constexpr int DOMINANT_PM = 400;  // a piece takes its pocket's dominant form

int pick_form(int fam, float u) {
    const auto& t = FORM_TABLE[static_cast<std::size_t>(fam)];
    int sum = 0;
    for (const int w : t) {
        sum += w;
    }
    float x = u * static_cast<float>(sum);
    for (int f = 0; f < CRAG_FORMS; ++f) {
        x -= static_cast<float>(t[static_cast<std::size_t>(f)]);
        if (x < 0.0f && t[static_cast<std::size_t>(f)] > 0) {
            return f;
        }
    }
    for (int f = CRAG_FORMS - 1; f >= 0; --f) {
        if (t[static_cast<std::size_t>(f)] > 0) {
            return f;
        }
    }
    return FORM_TOR;
}

// The k-th prototype of a form, from a base that differs between squares side by side.
int form_proto(int form, int base) {
    std::array<int, CRAG_PROTOS> list{};
    int n = 0;
    for (int p = 0; p < CRAG_PROTOS; ++p) {
        if (CRAG_PROTO_FORM[static_cast<std::size_t>(p)] == form) {
            list[static_cast<std::size_t>(n++)] = p;
        }
    }
    return n == 0 ? 0 : list[static_cast<std::size_t>(((base % n) + n) % n)];
}

// The district's rock type (5.0c item 4), keyed and weighted by its character.
int district_rock(std::uint64_t seed, const Geology& g) {
    const auto& t = CRAG_ROCK_WEIGHTS[static_cast<std::size_t>(std::clamp(g.character, 0, GEO_CHARACTERS - 1))];
    const int u = static_cast<int>((mix64(seed ^ CRAG_KEY ^ 0x524F434Bull ^ (static_cast<std::uint64_t>(g.district) * 0x9E3779B97F4A7C15ull)) >> 40) % 1000);
    int x = u;
    for (int k = 0; k < CRAG_ROCK_TYPES; ++k) {
        x -= t[static_cast<std::size_t>(k)];
        if (x < 0) {
            return k;
        }
    }
    return ROCK_GRANITE;
}

// A heavy-tailed size: most near lo, some up to hi (neighbours differ by factors).
float heavy(Draw& r, float lo, float hi) {
    const float u = r.next();
    return lo + (hi - lo) * u * u * u;
}

// Turns a horizontal unit vector by an angle given as its tangent.
V3 turn(const V3& a, float tan_angle) { return unit({a[0] - a[2] * tan_angle, 0.0f, a[2] + a[0] * tan_angle}); }

// The district's joint direction (A and C pieces follow it or its normal).
V3 joint_dir(std::uint64_t seed, float X, float Z) {
    const Geology g = crag_geology(seed, X, Z);
    Draw r{mix64(seed ^ CRAG_KEY ^ 0x4A4F494E54ull ^ (static_cast<std::uint64_t>(g.district) * 0x9E3779B97F4A7C15ull))};
    return disc_dir(r);
}

// The pieces of one square of a grid (kind 0 to 4 the families, 5 small).
// Returns whether the square was accepted.
bool square(const Ctx& c, int kind, std::int64_t gx, std::int64_t gz, std::vector<CragPiece>& out) {
    const std::int64_t G = CRAG_GRID_MM[static_cast<std::size_t>(kind)];
    const std::uint64_t h = square_hash(c.in.seed, kind, gx, gz);
    const float g = static_cast<float>(G) / 1000.0f;
    float X = c.origin + static_cast<float>(gx) * g + g * (static_cast<float>(h & 0x3FF) + 0.5f) / 1024.0f;
    float Z = c.origin + static_cast<float>(gz) * g + g * (static_cast<float>((h >> 10) & 0x3FF) + 0.5f) / 1024.0f;
    // A warp of +-35 % of the square at twice its wavelength: no lattice.
    {
        const std::uint64_t salt = std::uint64_t{0x5741525000} + static_cast<std::uint64_t>(static_cast<unsigned>(kind));
        const float wx = value_noise(c.in.seed, salt, X, Z, 2.0f * g), wz = value_noise(c.in.seed, salt ^ 0x77ull, X + 311.0f, Z - 173.0f, 2.0f * g);
        X += 0.35f * g * wx;
        Z += 0.35f * g * wz;
    }
    if (X < c.origin || Z < c.origin || X >= c.origin + c.map_m || Z >= c.origin + c.map_m || c.rp.cells.rk.empty()) {
        return false;
    }
    const std::size_t cell = c.cell_at(X, Z);
    if (c.rp.cells.rk[cell] <= 0 && (c.in.cells == nullptr || c.in.cells->rock.empty() || c.in.cells->rock[cell] == 0)) {
        return false;
    }
    const Geology geo = crag_geology(c.in.seed, X, Z);
    float wsum = 0.0f;
    if (kind == CRAG_KIND_SMALL) {
        wsum = std::min(1.0f, geo.w[FAM_A] + 0.3f * geo.w[FAM_B] + 0.3f * geo.w[FAM_C] + geo.w[FAM_D] + geo.w[FAM_E]);
    } else {
        wsum = geo.w[static_cast<std::size_t>(kind)];
    }
    if (wsum <= 0.0f || geo.density <= 0.0f) {
        return false;
    }
    const std::int64_t wr = c.w(X, Z);  // rk rock
    const bool on_rk = wr >= CRAG_W_MIN;
    const bool needs_rk = kind == FAM_A || kind == FAM_C || kind == FAM_E;
    if (needs_rk && !on_rk) {
        return false;
    }
    const std::int64_t wg = needs_rk ? wr : std::max(wr, c.ground_w(X, Z));
    if (wg < CRAG_GROUND_W_MIN) {
        return false;
    }
    const std::int64_t gd = c.gd_t(cell);
    const bool snowy = c.in.cells != nullptr && !c.in.cells->snow_line.empty() &&
                       c.in.cells->snow_line[cell] * c.snow_hold(X, Z) / 255 >= 128;
    float gate = 1.0f;
    bool ridge = false;
    bool riser = false, gully = false, bench = false;
    if (kind == FAM_E) {  // 13a's drawn parts (as r5's boulders; not k-free, E is never large)
        const int xf = c.fine(X), zf = c.fine(Z);
        const RockParts parts = rock_at(c.rp, c.dp, xf, zf, field_mm(c.dp, xf, zf));
        riser = parts.riser && parts.w_st >= 500;
        gully = parts.c0 < -9000 && parts.w_g >= 500;
        bench = !parts.riser && parts.ls >= 400 && parts.w_st >= 500;
    }
    if (kind == FAM_A) {
        gate = gd >= CRAG_GD_A ? 1.0f : 0.0f;
    } else if (kind == FAM_C) {
        ridge = !snowy && c.ridge(X, Z);
        gate = gd >= CRAG_GD_C ? 1.0f : 0.0f;
        if (ridge) {
            // Some ridges carry a mass, most stay bare: no crest lines.
            const bool bare = (mix64(c.in.seed ^ CRAG_KEY ^ (static_cast<std::uint64_t>(geo.pocket) * 0x9E3779B97F4A7C15ull)) & 0xFFu) < 115u;
            gate = bare ? 0.05f : 0.5f;
        }
    } else if (kind == FAM_D) {
        gate = gd > CRAG_GD_D ? 0.3f : 1.0f;
    } else if (kind == FAM_E) {
        gate = (gully || riser || bench) ? 1.0f : 0.6f;
    } else if (kind == FAM_B) {
        gate = gd > 320 ? 0.5f : 1.0f;
    }
    if (!on_rk) {
        gate *= 0.35f;  // the wider rock ground off the mountains: B, D and small only, thin
    }
    if (snowy && gd < CRAG_GD_STEEP) {
        gate *= static_cast<float>(SNOW_P_PM) / 1000.0f;
    }
    const int dens = kind == CRAG_KIND_SMALL ? c.in.small_density_pm : c.in.density_pm;
    const float pf = static_cast<float>(CRAG_P[static_cast<std::size_t>(kind)]) / 1000.0f * wsum * geo.density * gate *
                     static_cast<float>(dens) / 1000.0f * static_cast<float>(Ctx::wfac(wg)) / 1000.0f;
    const auto p = static_cast<std::int64_t>(pf * 65536.0f);
    if (static_cast<std::int64_t>((h >> 20) & 0xFFFF) >= p) {
        return false;
    }
    Draw r{h};
    const std::uint32_t key0 = static_cast<std::uint32_t>(h >> 32) & 0xFFFFFFF0u;
    std::uint32_t idx = 0;
    const V3 gn = c.ground_normal(X, Z);
    const float steep = std::clamp(static_cast<float>(gd - 60) / static_cast<float>(CRAG_GD_STEEP - 60), 0.25f, 1.0f);
    const auto jitter = [&r](const V3& v, float a) { return add(v, V3{r.range(-a, a), 0.0f, r.range(-a, a)}); };
    // The family of a small piece: by the place's weights.
    int fam = kind;
    if (kind == CRAG_KIND_SMALL) {
        float pick = r.next() * (geo.w[FAM_A] + 0.3f * geo.w[FAM_B] + 0.3f * geo.w[FAM_C] + geo.w[FAM_D] + geo.w[FAM_E]);
        // Small pieces take the light meshes of D and E.
        fam = (pick -= geo.w[FAM_D]) < 0.0f ? FAM_D : FAM_E;
    }
    // The pocket's dominant form (5.0c item 3).
    const int dominant = pick_form(fam, static_cast<float>(mix64(c.in.seed ^ CRAG_KEY ^ 0x444F4Dull ^ (static_cast<std::uint64_t>(fam) << 40) ^
                                                                 (static_cast<std::uint64_t>(geo.pocket) * 0x9E3779B97F4A7C15ull)) >> 40) /
                                            16777216.0f);
    const bool mass_only = kind == FAM_C && ridge;  // the buttress skyline stays (5.0c item 3)
    const int base = static_cast<int>(((gx % 7) + 7) % 7 + 2 * (((gz % 7) + 7) % 7));
    const int rock0 = district_rock(c.in.seed, geo);
    // Cluster: count, the main piece's size, the satellites' reach.
    int n = 1;
    float S0 = 1.0f, reach = 2.0f;
    float smin = 1.0f, smax = 2.0f;
    switch (kind) {
        case FAM_A: n = 2 + r.pick(4); smin = 1.5f; smax = 8.0f; break;
        case FAM_B: n = r.next() < 0.5f ? 1 : 2 + r.pick(2); smin = 2.0f; smax = 12.0f; break;
        case FAM_C: n = 1 + (r.next() < 0.5f ? 0 : r.next() < 0.7f ? 1 : 2); smin = 8.0f; smax = 28.0f; break;
        case FAM_D: n = 2 + r.pick(4); smin = 1.5f; smax = 8.0f; break;
        case FAM_E: n = 2 + r.pick(4); smin = 0.8f; smax = 5.0f; break;
        default: n = 1 + r.pick(3); smin = 0.3f; smax = 2.0f; break;
    }
    S0 = kind == FAM_C ? smin + (smax - smin) * [&r] { const float u = r.next(); return u * u; }() : heavy(r, smin, smax);
    reach = kind == FAM_C ? 0.7f * S0 : kind == FAM_D || kind == FAM_E ? r.range(3.0f, 8.0f) : kind == CRAG_KIND_SMALL ? 2.5f : 1.3f * S0 + 2.0f;
    const V3 joint = (kind == FAM_A || kind == FAM_C) ? joint_dir(c.in.seed, X, Z) : V3{1.0f, 0.0f, 0.0f};
    for (int k = 0; k < n; ++k) {
        const float S = k == 0 ? S0 : heavy(r, smin, std::max(smin * 1.05f, 0.9f * S0));
        float bx = X, bz = Z;
        if (k > 0) {
            const V3 o = disc_dir(r);
            const float dd = 0.35f * (S0 + S) + reach * std::sqrt(r.next());
            bx += o[0] * dd;
            bz += o[2] * dd;
        }
        // Yaw: free, or the district's joint set (or its normal) with +-40 deg.
        V3 xh = disc_dir(r);
        if (fam == FAM_A || fam == FAM_C) {
            const V3 j = r.next() < 0.5f ? joint : V3{-joint[2], 0.0f, joint[0]};
            xh = turn(j, r.range(-0.84f, 0.84f));
        }
        const int form = mass_only ? FORM_MASS : r.next() * 1000.0f < static_cast<float>(DOMINANT_PM) ? dominant : pick_form(fam, r.next());
        float W = S, D = S, rise = 0.5f, buried = 0.6f;
        V3 up = gn;
        // The up axis by family: the bedding (A, C, D) or a free tumble (B, E).
        switch (fam) {
            case FAM_A: up = unit(jitter(add(gn, mul(c.bed, 0.8f)), 0.2f)); buried = r.range(0.5f, 0.7f); break;
            case FAM_B: up = unit(jitter(add(mul(gn, 0.6f), V3{0.0f, 0.4f, 0.0f}), 0.25f)); buried = r.range(0.45f, 0.65f); break;
            case FAM_C: up = unit(jitter(add(gn, c.bed), 0.08f)); buried = r.range(0.55f, 0.75f); break;
            case FAM_D: up = unit(jitter(add(gn, mul(c.bed, 0.5f)), 0.1f)); buried = r.range(0.55f, 0.7f); break;
            default: up = unit(jitter(add(mul(gn, 0.6f), V3{0.0f, 0.4f, 0.0f}), 0.3f)); buried = r.range(0.45f, 0.65f); break;
        }
        // Depth and rise by form (5.0c item 3).
        const float rare = r.next();
        switch (form) {
            case FORM_TOR: D = S * r.range(0.65f, 1.0f); rise = std::min(S * r.range(0.18f, 0.3f), rare < 0.1f ? 4.0f : 2.5f); break;
            case FORM_WHALEBACK: D = S * r.range(0.45f, 0.7f); rise = std::min(S * r.range(0.08f, 0.14f), 2.0f); break;
            case FORM_BLOCK:
                D = S * r.range(0.55f, 1.0f);
                rise = std::min(S * r.range(0.15f, 0.3f) * steep, (gd >= 260 && rare < 0.15f) ? 4.0f : 2.5f);
                break;
            case FORM_SLAB: {
                // A flake: tilted 18 to 40 deg about its long axis, one thick edge out of the ground.
                D = S * r.range(0.6f, 1.0f);
                rise = std::min(S * r.range(0.15f, 0.3f), 1.8f);
                const V3 side = unit(cross(xh, up));
                up = unit(add(up, mul(side, (r.next() < 0.5f ? -1.0f : 1.0f) * r.range(0.32f, 0.84f))));
                buried = r.range(0.45f, 0.6f);
                break;
            }
            case FORM_WEDGE: D = S * r.range(0.55f, 0.95f); rise = std::min(S * r.range(0.18f, 0.3f), 2.5f); break;
            case FORM_FIN: D = S * r.range(0.25f, 0.4f); rise = std::min(S * r.range(0.25f, 0.4f), rare < 0.1f ? 3.5f : 2.5f); break;
            case FORM_SPLIT: D = S * r.range(0.6f, 0.9f); rise = std::min(S * r.range(0.22f, 0.35f), 2.5f); break;
            case FORM_STACK: D = S * r.range(0.65f, 0.95f); rise = std::min(S * r.range(0.3f, 0.42f), 2.5f); break;
            case FORM_MASS: {
                D = S * r.range(0.35f, 0.8f);
                const bool tall = ridge || gd >= 300;
                if (tall && rare < 0.3f) {
                    rise = std::min(S * r.range(0.1f, 0.2f), 6.0f);
                } else {
                    rise = std::min(S * r.range(0.06f, 0.16f), r.next() < 0.2f ? 5.0f : 2.5f);
                }
                break;
            }
            default: D = S * r.range(0.5f, 0.95f); rise = r.range(0.06f, 0.2f); break;  // pavement: sunk flush
        }
        if (kind == CRAG_KIND_SMALL) {
            rise = std::min(rise, 0.6f);
        }
        if (std::max(W, D) >= 8.0f) {
            rise = std::min(rise, 0.22f * std::max(W, D));  // wide and low
        }
        rise = std::max(rise, form == FORM_PAVEMENT ? 0.06f : 0.1f);
        const int proto = form_proto(form, base + k);
        if (seat(c, bx, bz, xh, up, W, D, rise, buried, proto, kind == CRAG_KIND_SMALL ? CRAG_SMALL : CRAG_MEDIUM, key0 | idx++, out)) {
            CragPiece& q = out.back();
            q.family = static_cast<std::uint8_t>(fam);
            const int rock = k == 0 ? rock0 : district_rock(c.in.seed, crag_geology(c.in.seed, bx, bz));
            q.rock_type = static_cast<std::uint8_t>(rock);
            const bool rounded = !crag_form_angular(form);
            const bool lichen = rounded && (rock == ROCK_GRANITE || rock == ROCK_LIMESTONE) && r.next() < 0.25f;
            q.material = static_cast<std::uint8_t>(lichen ? MAT_LICHEN : CRAG_ROCK_MATERIAL[static_cast<std::size_t>(rock)]);
        }
    }
    return true;
}

std::int64_t squares(const CragInputs& in, int kind) {
    const std::int64_t G = CRAG_GRID_MM[static_cast<std::size_t>(kind)];
    const std::int64_t m = 16000 * static_cast<std::int64_t>(in.plan->n);
    return (m + G - 1) / G;
}

}  // namespace

std::int64_t crag_ground_w(const CragInputs& in, float X, float Z) {
    if (!in.on() || in.rock->cells.rk.empty()) {
        return 0;
    }
    return Ctx(in).ground_w(X, Z);
}

std::vector<CragPiece> place_grid_rows(const CragInputs& in, int kind, std::int64_t gz0, std::int64_t gz1) {
    std::vector<CragPiece> out;
    if (!in.on() || in.rock->cells.rk.empty() || kind < 0 || kind >= CRAG_KINDS) {
        return out;
    }
    const Ctx c(in);
    const std::int64_t ns = squares(in, kind);
    for (std::int64_t gz = std::max<std::int64_t>(gz0, 0); gz < std::min(gz1, ns); ++gz) {
        for (std::int64_t gx = 0; gx < ns; ++gx) {
            square(c, kind, gx, gz, out);
        }
    }
    return out;
}

std::vector<CragPiece> place_small(const CragInputs& in, float x0, float z0, float x1, float z1) {
    std::vector<CragPiece> out;
    if (!in.on() || in.rock->cells.rk.empty() || in.small_density_pm <= 0) {
        return out;
    }
    const Ctx c(in);
    const float g = static_cast<float>(CRAG_GRID_MM[CRAG_KIND_SMALL]) / 1000.0f;
    const std::int64_t ns = squares(in, CRAG_KIND_SMALL);
    const auto lo = [&](float v) { return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::floor((v - c.origin) / g)), 0, ns); };
    for (std::int64_t gz = lo(z0); gz < lo(z1); ++gz) {
        for (std::int64_t gx = lo(x0); gx < lo(x1); ++gx) {
            square(c, CRAG_KIND_SMALL, gx, gz, out);
        }
    }
    return out;
}

CragSet place_crags(const CragInputs& in) {
    const auto t0 = std::chrono::steady_clock::now();
    CragSet set;
    if (!in.on()) {
        return set;
    }
    set.n = in.plan->n;
    set.origin = -8.0f * static_cast<float>(set.n);
    std::vector<CragPiece> all;
    for (int kind = 0; kind < CRAG_FAMILIES; ++kind) {
        const std::int64_t ns = squares(in, kind);
        const int T = std::max(1, std::min(in.threads, 64));
        std::vector<std::vector<CragPiece>> bands(static_cast<std::size_t>(T));
        std::vector<std::thread> pool;
        for (int b = 0; b < T; ++b) {
            const std::int64_t r0 = ns * b / T, r1 = ns * (b + 1) / T;
            if (T == 1) {
                bands[0] = place_grid_rows(in, kind, r0, r1);
            } else {
                pool.emplace_back([&in, &bands, kind, b, r0, r1] { bands[static_cast<std::size_t>(b)] = place_grid_rows(in, kind, r0, r1); });
            }
        }
        for (std::thread& th : pool) {
            th.join();
        }
        std::uint64_t accepted = 0;
        std::uint32_t last = 0xFFFFFFFFu;
        for (const auto& band : bands) {
            for (const CragPiece& p : band) {
                const std::uint32_t k = p.key & 0xFFFFFFF0u;
                if (k != last) {
                    ++accepted;
                    last = k;
                }
            }
            all.insert(all.end(), band.begin(), band.end());
        }
        set.squares[static_cast<std::size_t>(kind)] = accepted;
    }
    // Counting sort by chunk (stable).
    set.chunks = (16 * set.n + CRAG_CHUNK_M - 1) / CRAG_CHUNK_M;
    const auto chunk_of = [&set](const CragPiece& p) {
        const int cx = std::clamp(static_cast<int>(std::floor((p.fx - set.origin) / static_cast<float>(CRAG_CHUNK_M))), 0, set.chunks - 1);
        const int cz = std::clamp(static_cast<int>(std::floor((p.fz - set.origin) / static_cast<float>(CRAG_CHUNK_M))), 0, set.chunks - 1);
        return static_cast<std::size_t>(cz) * static_cast<std::size_t>(set.chunks) + static_cast<std::size_t>(cx);
    };
    set.chunk_first.assign(static_cast<std::size_t>(set.chunks) * static_cast<std::size_t>(set.chunks) + 1, 0u);
    for (const CragPiece& p : all) {
        ++set.chunk_first[chunk_of(p) + 1];
    }
    for (std::size_t k = 1; k < set.chunk_first.size(); ++k) {
        set.chunk_first[k] += set.chunk_first[k - 1];
    }
    set.pieces.resize(all.size());
    std::vector<std::uint32_t> at(set.chunk_first.begin(), set.chunk_first.end() - 1);
    for (const CragPiece& p : all) {
        set.pieces[at[chunk_of(p)]++] = p;
        ++set.by_class[p.cls];
        ++set.by_family[p.family];
    }
    set.place_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return set;
}

bool crag_piece_covers(const CragPiece& p, float X, float Z, float margin) noexcept {
    const float dx = X - p.fx, dz = Z - p.fz;
    const float u = dx * p.ux + dz * p.uz;
    const float v = -dx * p.uz + dz * p.ux;
    return std::abs(u) <= p.hu + margin && std::abs(v) <= p.hv + margin;
}

namespace {
float reach(const CragPiece& p) { return std::sqrt(p.hu * p.hu + p.hv * p.hv); }
constexpr float INDEX_BIN = 16.0f;
}  // namespace

CragIndex::CragIndex(const CragSet& set, const CragInputs* small, int x0, int y0, int x1, int y1) {
    if (set.n <= 0) {
        return;
    }
    const float o = set.origin;
    const float pad = CRAG_REACH_MAX_M + 2.0f;
    const float X0 = o + 16.0f * static_cast<float>(x0) - pad;
    const float Z0 = o + 16.0f * static_cast<float>(y0) - pad;
    const float X1 = o + 16.0f * static_cast<float>(x1) + pad;
    const float Z1 = o + 16.0f * static_cast<float>(y1) + pad;
    const int c0x = std::clamp(static_cast<int>(std::floor((X0 - o) / static_cast<float>(CRAG_CHUNK_M))), 0, set.chunks - 1);
    const int c0z = std::clamp(static_cast<int>(std::floor((Z0 - o) / static_cast<float>(CRAG_CHUNK_M))), 0, set.chunks - 1);
    const int c1x = std::clamp(static_cast<int>(std::floor((X1 - o) / static_cast<float>(CRAG_CHUNK_M))), 0, set.chunks - 1);
    const int c1z = std::clamp(static_cast<int>(std::floor((Z1 - o) / static_cast<float>(CRAG_CHUNK_M))), 0, set.chunks - 1);
    for (int cz = c0z; cz <= c1z; ++cz) {
        for (int cx = c0x; cx <= c1x; ++cx) {
            const std::size_t k = static_cast<std::size_t>(cz) * static_cast<std::size_t>(set.chunks) + static_cast<std::size_t>(cx);
            for (std::uint32_t i = set.chunk_first[k]; i < set.chunk_first[k + 1]; ++i) {
                const CragPiece& p = set.pieces[i];
                if (p.fx >= X0 && p.fx < X1 && p.fz >= Z0 && p.fz < Z1) {
                    pieces_.push_back(p);
                }
            }
        }
    }
    if (small != nullptr) {
        for (const CragPiece& p : place_small(*small, X0, Z0, X1, Z1)) {
            pieces_.push_back(p);
        }
    }
    x0_ = X0;
    z0_ = Z0;
    w_ = std::max(1, static_cast<int>(std::ceil((X1 - X0) / INDEX_BIN)));
    h_ = std::max(1, static_cast<int>(std::ceil((Z1 - Z0) / INDEX_BIN)));
    first_.assign(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_) + 1, 0u);
    const auto bin = [this](const CragPiece& p) {
        const int bx = std::clamp(static_cast<int>(std::floor((p.fx - x0_) / INDEX_BIN)), 0, w_ - 1);
        const int bz = std::clamp(static_cast<int>(std::floor((p.fz - z0_) / INDEX_BIN)), 0, h_ - 1);
        return static_cast<std::size_t>(bz) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(bx);
    };
    for (const CragPiece& p : pieces_) {
        ++first_[bin(p) + 1];
    }
    for (std::size_t k = 1; k < first_.size(); ++k) {
        first_[k] += first_[k - 1];
    }
    ids_.resize(pieces_.size());
    std::vector<std::uint32_t> at(first_.begin(), first_.end() - 1);
    for (std::size_t i = 0; i < pieces_.size(); ++i) {
        ids_[at[bin(pieces_[i])]++] = static_cast<std::uint32_t>(i);
    }
}

const CragPiece* CragIndex::cover(float X, float Z, float margin) const noexcept {
    if (pieces_.empty()) {
        return nullptr;
    }
    const int bx = static_cast<int>(std::floor((X - x0_) / INDEX_BIN));
    const int bz = static_cast<int>(std::floor((Z - z0_) / INDEX_BIN));
    const int rb = static_cast<int>(std::ceil((CRAG_REACH_MAX_M + margin) / INDEX_BIN));
    for (int z = std::max(bz - rb, 0); z <= std::min(bz + rb, h_ - 1); ++z) {
        for (int x = std::max(bx - rb, 0); x <= std::min(bx + rb, w_ - 1); ++x) {
            const std::size_t k = static_cast<std::size_t>(z) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(x);
            for (std::uint32_t i = first_[k]; i < first_[k + 1]; ++i) {
                const CragPiece& p = pieces_[ids_[i]];
                const float dx = X - p.fx, dz = Z - p.fz;
                const float lim = reach(p) + margin;
                if (dx * dx + dz * dz <= lim * lim && crag_piece_covers(p, X, Z, margin)) {
                    return &p;
                }
            }
        }
    }
    return nullptr;
}

bool CragIndex::covers(float X, float Z, float margin) const noexcept { return cover(X, Z, margin) != nullptr; }

void crag_instance(const CragPiece& p, float* out) noexcept {
    const auto& b = p.basis;
    for (int r = 0; r < 3; ++r) {
        const auto ri = static_cast<std::size_t>(r);
        out[4 * r + 0] = b[ri];
        out[4 * r + 1] = b[3 + ri];
        out[4 * r + 2] = b[6 + ri];
        out[4 * r + 3] = p.origin[ri];
    }
    // The colour map's factor (the scene multiplies it in); the brightness jitter is the shader's.
    out[12] = 1.0f;
    out[13] = 1.0f;
    out[14] = 1.0f;
    out[15] = static_cast<float>(p.snow) / 255.0f;
    // The ground at the centre in unit Y (the base blend, 5.0b item 4).
    out[16] = std::abs(b[4]) > 1e-4f ? (p.ground - p.origin[1]) / b[4] : 0.0f;
    // Material layer, rock type and weathering (0 to 0.99, skewed low).
    const float u = static_cast<float>((mix64(p.key) >> 16) & 0xFF) / 256.0f;
    out[17] = static_cast<float>(std::min<int>(p.material, CRAG_MATERIALS - 1) + 4 * std::min<int>(p.rock_type, CRAG_ROCK_TYPES - 1)) + 0.99f * u * u;
    out[18] = 256.0f * static_cast<float>(p.t15) + static_cast<float>(p.t16);
    out[19] = crag_end(p.size, p.cls);
}

std::uint32_t crag_hash(float ox, float oz) noexcept {
    // The shader's hash (uint arithmetic, wrapping), of the origin in quarter metres.
    const auto q = [](float v) { return static_cast<std::uint32_t>(static_cast<std::int32_t>(std::floor(v * 4.0f)) + 1048576); };
    std::uint32_t h = q(ox) * 2246822519u;
    h ^= q(oz) * 3266489917u;
    h ^= h >> 13u;
    h *= 668265263u;
    h ^= h >> 16u;
    return h;
}

namespace {
float fract1(float x) { return x - std::floor(x); }
float hash13(float x, float y, float z) {
    x = fract1(x * 0.1031f);
    y = fract1(y * 0.1031f);
    z = fract1(z * 0.1031f);
    const float d = x * (z + 31.32f) + y * (y + 31.32f) + z * (x + 31.32f);
    x += d;
    y += d;
    z += d;
    return fract1((x + y) * z);
}
// The shader's noised(): value noise in [-1, 1] (the gradient is not needed here).
float noise_value(float x, float y, float z) {
    const float ix = std::floor(x), iy = std::floor(y), iz = std::floor(z);
    const float wx = x - ix, wy = y - iy, wz = z - iz;
    const float ux = wx * wx * (3.0f - 2.0f * wx), uy = wy * wy * (3.0f - 2.0f * wy), uz = wz * wz * (3.0f - 2.0f * wz);
    const float a = hash13(ix, iy, iz), b = hash13(ix + 1.0f, iy, iz), c = hash13(ix, iy + 1.0f, iz), d = hash13(ix + 1.0f, iy + 1.0f, iz);
    const float e = hash13(ix, iy, iz + 1.0f), f = hash13(ix + 1.0f, iy, iz + 1.0f), g = hash13(ix, iy + 1.0f, iz + 1.0f),
                h = hash13(ix + 1.0f, iy + 1.0f, iz + 1.0f);
    const float k1 = b - a, k2 = c - a, k3 = e - a, k4 = a - b - c + d, k5 = a - c - e + g, k6 = a - b - e + f, k7 = -a + b + c - d + e - f - g + h;
    const float v = a + k1 * ux + k2 * uy + k3 * uz + k4 * ux * uy + k5 * uy * uz + k6 * uz * ux + k7 * ux * uy * uz;
    return 2.0f * v - 1.0f;
}
}  // namespace

std::array<float, 3> crag_displace(const std::array<float, 3>& v, std::uint32_t lh) noexcept {
    const float vx = static_cast<float>(lh & 1023u) * 0.0137f, vy = static_cast<float>((lh >> 10u) & 1023u) * 0.0137f,
                vz = static_cast<float>((lh >> 20u) & 1023u) * 0.0137f;
    const float amp = CRAG_VAR_AMP * (0.6f + 0.8f * static_cast<float>((lh >> 7u) & 255u) / 255.0f);
    const float n1 = noise_value(v[0] * CRAG_VAR_FREQ + vx, v[1] * CRAG_VAR_FREQ + vy, v[2] * CRAG_VAR_FREQ + vz);
    const float f2 = 2.6f * CRAG_VAR_FREQ;
    const float n2 = noise_value(v[0] * f2 + vz, v[1] * f2 + vx, v[2] * f2 + vy);  // vs.zxy
    float rx = v[0] + 1e-4f, ry = v[1] - 0.35f + 1e-4f, rz = v[2] + 1e-4f;
    const float len = std::sqrt(rx * rx + ry * ry + rz * rz);
    rx /= len;
    ry /= len;
    rz /= len;
    const float k = amp * (n1 + 0.35f * n2);
    return {v[0] + rx * k, v[1] + ry * k, v[2] + rz * k};
}

float crag_spread(float ox, float oz) noexcept {
    const std::uint32_t h = crag_hash(ox, oz);
    return 1.0f + LOD_SPREAD * (static_cast<float>(h & 65535u) / 65535.0f - 0.5f);
}

namespace {
float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
}  // namespace

CragKeep crag_keep(float size, float end, int lod, float d, float spread, float far_end) noexcept {
    // The threshold range [0, 1) is cut at 1 - x01 (LOD 0 below, LOD 1 above) and 1 - x12 (LOD 1
    // below, the far hull above); everything keeps only t < f, the end fade.
    const bool large = end >= 0.5f * CRAG_END_LARGE;
    const bool small = !large && end < CRAG_MEDIUM_END_MIN - 0.01f;
    const float E = (large ? far_end : end) * spread;
    const float f = 1.0f - smooth((1.0f - CRAG_FADE) * E, E, d);
    const float s01 = crag_switch(size) * spread;
    const float x01 = small ? 0.0f : smooth((1.0f - CRAG_X01) * s01, (1.0f + CRAG_X01) * s01, d);
    const float s12 = CRAG_S12 * spread;
    const float x12 = large ? smooth((1.0f - CRAG_X12) * s12, (1.0f + CRAG_X12) * s12, d) : 0.0f;
    CragKeep k;
    if (lod == 0) {
        k = {0.0f, std::min(1.0f - x01, f)};
    } else if (lod == 1) {
        k = small ? CragKeep{} : CragKeep{1.0f - x01, std::min(1.0f - x12, f)};
    } else {
        k = large ? CragKeep{1.0f - x12, f} : CragKeep{};
    }
    return k;
}

std::array<float, 2> crag_lod_band(int lod, float far_end) noexcept {
    const float hi = 1.0f + 0.5f * LOD_SPREAD, lo = 1.0f - 0.5f * LOD_SPREAD;
    if (lod == 0) {
        return {0.0f, std::max(SMALL_END, (1.0f + CRAG_X01) * CRAG_S01_MAX) * hi};
    }
    if (lod == 1) {
        return {(1.0f - CRAG_X01) * CRAG_S01_MIN * lo, std::max(CRAG_MEDIUM_END_MAX, (1.0f + CRAG_X12) * CRAG_S12) * hi};
    }
    return {(1.0f - CRAG_X12) * CRAG_S12 * lo, far_end * hi};
}

float crag_stream_reach(int lod, float step) noexcept { return crag_lod_band(lod, CRAG_FAR_END_FLAT)[1] + 2.0f * step; }

CragNodeRange crag_node_range(int lod, const float* inst, std::size_t n, float far_end) noexcept {
    CragNodeRange r;
    std::array<float, 6> box{1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f};
    float in_m = 1e30f, out_m = 0.0f;
    const float g = 0.5f + CRAG_DISPLACE_MAX;
    for (std::size_t i = 0; i < n; ++i) {
        const float* o = inst + i * CRAG_FLOATS;
        // The unit box grown by the displacement, [-g, g] x [0.5 - g, 0.5 + g] x [-g, g], under the transform (rows of 4).
        for (int corner = 0; corner < 8; ++corner) {
            const float ux = (corner & 1) != 0 ? g : -g;
            const float uy = (corner & 2) != 0 ? 0.5f + g : 0.5f - g;
            const float uz = (corner & 4) != 0 ? g : -g;
            for (int c = 0; c < 3; ++c) {
                const float* row = o + 4 * c;
                const float v = row[0] * ux + row[1] * uy + row[2] * uz + row[3];
                box[static_cast<std::size_t>(c)] = std::min(box[static_cast<std::size_t>(c)], v);
                box[static_cast<std::size_t>(c + 3)] = std::max(box[static_cast<std::size_t>(c + 3)], v);
            }
        }
        const std::array<float, 2> band = crag_instance_band(lod, o, far_end);
        in_m = std::min(in_m, band[0]);
        out_m = std::max(out_m, band[1]);
    }
    if (n == 0) {
        return r;
    }
    r.box = box;
    const float dx = box[3] - box[0], dy = box[4] - box[1], dz = box[5] - box[2];
    const float half = 0.5f * std::sqrt(dx * dx + dy * dy + dz * dz);
    r.begin = std::max(0.0f, in_m - half);
    r.end = out_m + half;
    return r;
}

std::vector<float> crag_order_by_reach(int lod, std::vector<float>& inst, std::size_t n, float far_end, const std::array<float, 6>& box) {
    const float cx = 0.5f * (box[0] + box[3]), cy = 0.5f * (box[1] + box[4]), cz = 0.5f * (box[2] + box[5]);
    std::vector<float> reach(n);
    std::vector<std::uint32_t> order(n);
    for (std::size_t i = 0; i < n; ++i) {
        const float* o = inst.data() + i * CRAG_FLOATS;
        const float dx = o[3] - cx, dy = o[7] - cy, dz = o[11] - cz;
        reach[i] = crag_instance_band(lod, o, far_end)[1] + std::sqrt(dx * dx + dy * dy + dz * dz);
        order[i] = static_cast<std::uint32_t>(i);
    }
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) { return reach[a] > reach[b]; });
    std::vector<float> sorted(n * CRAG_FLOATS);
    std::vector<float> out(n);
    for (std::size_t i = 0; i < n; ++i) {
        std::copy_n(inst.data() + static_cast<std::size_t>(order[i]) * CRAG_FLOATS, CRAG_FLOATS, sorted.data() + i * CRAG_FLOATS);
        out[i] = reach[order[i]];
    }
    std::copy(sorted.begin(), sorted.end(), inst.begin());
    return out;
}

std::vector<float> crag_order_by_camera(int lod, std::vector<float>& inst, std::size_t n, float far_end, const std::array<float, 3>& cam) {
    std::vector<float> key(n);
    std::vector<std::uint32_t> order(n);
    for (std::size_t i = 0; i < n; ++i) {
        const float* o = inst.data() + i * CRAG_FLOATS;
        const float dx = o[3] - cam[0], dy = o[7] - cam[1], dz = o[11] - cam[2];
        key[i] = std::sqrt(dx * dx + dy * dy + dz * dz) - crag_instance_band(lod, o, far_end)[1];
        order[i] = static_cast<std::uint32_t>(i);
    }
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) { return key[a] < key[b]; });
    std::vector<float> sorted(n * CRAG_FLOATS);
    std::vector<float> out(n);
    for (std::size_t i = 0; i < n; ++i) {
        std::copy_n(inst.data() + static_cast<std::size_t>(order[i]) * CRAG_FLOATS, CRAG_FLOATS, sorted.data() + i * CRAG_FLOATS);
        out[i] = key[order[i]];
    }
    std::copy(sorted.begin(), sorted.end(), inst.begin());
    return out;
}

std::uint32_t crag_camera_count(const std::vector<float>& keys, float moved) noexcept {
    // keys ascend: the first one above the slack ends the list.
    const float slack = moved + CRAG_HEAD_MARGIN;
    const auto it = std::partition_point(keys.begin(), keys.end(), [slack](float k) { return k <= slack; });
    return static_cast<std::uint32_t>(it - keys.begin());
}

std::uint32_t crag_reach_count(const std::vector<float>& reaches, float d) noexcept {
    // reaches descend: the first one below d ends the list.
    const auto it = std::partition_point(reaches.begin(), reaches.end(), [d](float r) { return r >= d; });
    return static_cast<std::uint32_t>(it - reaches.begin());
}

std::array<float, 2> crag_instance_band(int lod, const float* o, float far_end) noexcept {
    const float hi_s = 1.0f + 0.5f * LOD_SPREAD, lo_s = 1.0f - 0.5f * LOD_SPREAD;
    const float size = std::max(std::sqrt(o[0] * o[0] + o[4] * o[4] + o[8] * o[8]), std::sqrt(o[2] * o[2] + o[6] * o[6] + o[10] * o[10]));
    const float end = o[19];
    const bool large = end >= 0.5f * CRAG_END_LARGE;
    const bool small = !large && end < CRAG_MEDIUM_END_MIN - 0.01f;
    const float E = large ? far_end : end;
    const float s01 = crag_switch(size);
    if (lod == 0) {
        return {0.0f, (small ? E : std::min(E, (1.0f + CRAG_X01) * s01)) * hi_s};
    }
    if (lod == 1) {
        return {(1.0f - CRAG_X01) * s01 * lo_s, (large ? (1.0f + CRAG_X12) * CRAG_S12 : E) * hi_s};
    }
    return {(1.0f - CRAG_X12) * CRAG_S12 * lo_s, E * hi_s};
}

CragCoverage crag_coverage(const CragInputs& in, const CragSet& set) {
    CragCoverage cov;
    if (!in.on() || set.n <= 0) {
        return cov;
    }
    const Ctx c(in);
    const int n = set.n;
    const CragIndex index(set, nullptr, 0, 0, n, n);
    struct District {
        std::uint64_t points = 0, covered = 0;
        double sx = 0.0, sz = 0.0;
        int character = 0;
    };
    std::map<std::uint32_t, District> districts;
    const int tiles = std::max(1, static_cast<int>(std::ceil(16.0f * static_cast<float>(n) / 200.0f)));
    std::vector<std::array<std::uint64_t, 2>> tile(static_cast<std::size_t>(tiles) * static_cast<std::size_t>(tiles), {0, 0});
    std::uint32_t district = 0;
    for (int y = 0; y < 2 * n; ++y) {
        for (int x = 0; x < 2 * n; ++x) {
            const float X = c.origin + 8.0f * static_cast<float>(x) + 4.0f;
            const float Z = c.origin + 8.0f * static_cast<float>(y) + 4.0f;
            const std::size_t cell = c.cell_at(X, Z);
            const std::int64_t rk = c.rp.cells.rk[cell];
            if (rk < COVER_RK_MIN) {
                if (in.cells != nullptr && !in.cells->rock.empty() && in.cells->rock[cell] > 0 && c.ground_w(X, Z) > 0) {
                    ++cov.off_points;
                    cov.off_covered += index.covers(X, Z, 0.0f) ? 1u : 0u;
                }
                continue;
            }
            const std::int64_t gd = c.gd_t(cell);
            if (gd < CRAG_GD_MID || c.w(X, Z) <= 0) {
                continue;
            }
            const CragPiece* hit = index.cover(X, Z, 0.0f);
            if (gd >= CRAG_GD_STEEP) {
                ++cov.points;
                if (hit != nullptr) {
                    ++cov.covered;
                    ++cov.by_family[std::min<std::size_t>(hit->family, CRAG_FAMILIES - 1)];
                }
                int character = 0;
                if (x % 4 == 0 || district == 0) {
                    const Geology g = crag_geology(in.seed, X, Z);
                    district = g.district + 1u;
                    character = g.character;
                    districts[district].character = character;
                }
                auto& d = districts[district];
                ++d.points;
                d.covered += hit != nullptr ? 1u : 0u;
                d.sx += static_cast<double>(X);
                d.sz += static_cast<double>(Z);
                const int tx = std::min(tiles - 1, static_cast<int>((X - c.origin) / 200.0f));
                const int tz = std::min(tiles - 1, static_cast<int>((Z - c.origin) / 200.0f));
                auto& t = tile[static_cast<std::size_t>(tz) * static_cast<std::size_t>(tiles) + static_cast<std::size_t>(tx)];
                ++t[0];
                t[1] += hit != nullptr ? 1u : 0u;
            } else {
                ++cov.mid_points;
                cov.mid_covered += hit != nullptr ? 1u : 0u;
            }
        }
    }
    std::vector<int> pm;
    for (const auto& [id, d] : districts) {
        if (d.points >= COVER_DISTRICT_MIN) {
            const int v = static_cast<int>(d.covered * 1000 / d.points);
            pm.push_back(v);
            auto& e = cov.examples[static_cast<std::size_t>(d.character)];
            if (d.points > e.points) {
                const double mx = d.sx / static_cast<double>(d.points), mz = d.sz / static_cast<double>(d.points);
                e.cx = static_cast<int>((mx - static_cast<double>(c.origin)) / 16.0);
                e.cy = static_cast<int>((mz - static_cast<double>(c.origin)) / 16.0);
                e.points = d.points;
                e.pm = v;
            }
        }
    }
    std::sort(pm.begin(), pm.end());
    cov.districts = static_cast<int>(pm.size());
    if (!pm.empty()) {
        const auto q = [&pm](int k) { return pm[std::min(pm.size() - 1, pm.size() * static_cast<std::size_t>(k) / 10)]; };
        cov.district_pm = {q(1), q(5), q(9), pm.back()};
    }
    double sum = 0.0, sum2 = 0.0;
    int nt = 0;
    for (const auto& t : tile) {
        if (t[0] >= 100) {
            const double v = static_cast<double>(t[1]) / static_cast<double>(t[0]);
            sum += v;
            sum2 += v * v;
            ++nt;
        }
    }
    cov.tiles = nt;
    if (nt > 1) {
        const double mean = sum / nt;
        cov.tile_sd_pm = static_cast<int>(std::lround(1000.0 * std::sqrt(std::max(0.0, sum2 / nt - mean * mean))));
    }
    return cov;
}

std::string crag_district_text(const CragCoverage& c) {
    std::string out = "rock districts:";
    for (std::size_t k = 0; k < c.examples.size(); ++k) {
        const auto& e = c.examples[k];
        char buf[96];
        std::snprintf(buf, sizeof buf, "%s %s %d %d %d permille of %llu", k == 0 ? "" : ",", GEO_CHARACTER_NAMES[k], e.cx, e.cy, e.pm,
                      static_cast<unsigned long long>(e.points));
        out += buf;
    }
    return out;
}

// --- Options --------------------------------------------------------------------------------

namespace {
std::optional<int> whole(std::string_view v, int lo, int hi) noexcept {
    if (v.empty() || v.size() > 6) {
        return std::nullopt;
    }
    int x = 0;
    for (const char ch : v) {
        if (ch < '0' || ch > '9') {
            return std::nullopt;
        }
        x = 10 * x + (ch - '0');
    }
    if (x < lo || x > hi) {
        return std::nullopt;
    }
    return x;
}
}  // namespace

std::optional<int> parse_crag_density(std::string_view v) noexcept { return whole(v, 0, 2000); }
std::string crag_density_refusal(std::string_view v) {
    return "--crag-density " + std::string(v) + ": a whole number from 0 to 2000";
}
std::optional<int> parse_crag_far_end(std::string_view v) noexcept { return whole(v, 1200, 6000); }
std::string crag_far_end_refusal(std::string_view v) {
    return "--crag-far-end " + std::string(v) + ": a whole number from 1200 to 6000";
}

std::string crag_status_text(const CragSet& s, int far_tiles) {
    char buf[320];
    const auto u = [](std::uint64_t v) { return static_cast<unsigned long long>(v); };
    std::snprintf(buf, sizeof buf,
                  "rock: %llu pieces (A %llu, B %llu, C %llu, D %llu, E %llu); %llu large, %llu medium, small near only; %d far tiles; "
                  "placed in %.1f ms",
                  u(s.pieces.size()), u(s.by_family[0]), u(s.by_family[1]), u(s.by_family[2]), u(s.by_family[3]), u(s.by_family[4]),
                  u(s.by_class[CRAG_LARGE]), u(s.by_class[CRAG_MEDIUM]), far_tiles, s.place_ms);
    return buf;
}

std::string crag_coverage_text(const CragCoverage& c) {
    char buf[400];
    const auto pm = [&c](std::uint64_t v) { return c.points == 0 ? 0ll : static_cast<long long>(v * 1000 / c.points); };
    std::snprintf(buf, sizeof buf,
                  "rock coverage: steep %lld permille of %llu points (A %lld B %lld C %lld D %lld E %lld), 20 to 30 deg %lld permille, "
                  "off rk %lld permille; %d districts p10 %d p50 %d p90 %d max %d permille; %d tiles of 200 m sd %d permille",
                  static_cast<long long>(c.steep_pm()), static_cast<unsigned long long>(c.points), pm(c.by_family[0]), pm(c.by_family[1]),
                  pm(c.by_family[2]), pm(c.by_family[3]), pm(c.by_family[4]), static_cast<long long>(c.mid_pm()),
                  static_cast<long long>(c.off_pm()), c.districts, c.district_pm[0], c.district_pm[1], c.district_pm[2], c.district_pm[3],
                  c.tiles, c.tile_sd_pm);
    return buf;
}

// --- Pattern and heights ------------------------------------------------------------------------

namespace {
float piece_rise(const Ctx& c, const CragPiece& p) {
    const auto& b = p.basis;
    return hull_rise(c, hulls(c.in.seed)[p.proto], p.origin, V3{b[0], b[1], b[2]}, V3{b[3], b[4], b[5]}, V3{b[6], b[7], b[8]});
}
}  // namespace

float crag_rise(const CragInputs& in, const CragPiece& p) {
    if (!in.on()) {
        return 0.0f;
    }
    return piece_rise(Ctx(in), p);
}

CragHeights crag_heights(const CragInputs& in, const CragSet& set) {
    CragHeights h;
    if (!in.on()) {
        return h;
    }
    const Ctx c(in);
    std::vector<float> r;
    r.reserve(set.pieces.size());
    for (const CragPiece& p : set.pieces) {
        const float v = piece_rise(c, p);
        r.push_back(v);
        if (p.size >= 8.0f) {
            ++h.wide;
            h.wide_tall += v > 0.25f * p.size ? 1u : 0u;
        }
    }
    h.pieces = r.size();
    if (!r.empty()) {
        std::sort(r.begin(), r.end());
        h.p50 = r[r.size() / 2];
        h.p90 = r[r.size() * 9 / 10];
        h.max = r.back();
    }
    return h;
}

bool crag_is_disc(const CragInputs& in, const CragPiece& p) {
    if (!in.on()) {
        return false;
    }
    const Ctx c(in);
    const auto& b = p.basis;
    const float h = std::sqrt(b[3] * b[3] + b[4] * b[4] + b[5] * b[5]);
    if (h >= 0.15f * p.size || h <= 0.0f) {
        return false;
    }
    const V3 up = mul(V3{b[3], b[4], b[5]}, 1.0f / h);
    return dot(up, c.ground_normal(p.fx, p.fz)) > 0.978f && piece_rise(c, p) > 0.26f;
}

CragForms crag_forms(const CragInputs& in, const CragSet& set) {
    CragForms f;
    for (const CragPiece& p : set.pieces) {
        ++f.by_type[std::min<std::size_t>(p.rock_type, CRAG_ROCK_TYPES - 1)];
        f.discs += crag_is_disc(in, p) ? 1u : 0u;
        if (p.size <= FORMS_MIN_M || p.cls == CRAG_SMALL) {
            continue;
        }
        ++f.pieces;
        ++f.by_form[std::min<std::size_t>(p.form, CRAG_FORMS - 1)];
        f.angular += crag_form_angular(p.form) ? 1u : 0u;
    }
    return f;
}

std::string crag_forms_text(const CragForms& f) {
    std::string out = "rock forms: " + std::to_string(f.pieces) + " pieces over 3 m:";
    for (int k = 0; k < CRAG_FORMS; ++k) {
        out += std::string(" ") + CRAG_FORM_NAMES[static_cast<std::size_t>(k)] + " " + std::to_string(f.form_pm(k));
    }
    out += " permille, angular " + std::to_string(f.angular_pm()) + " permille; discs " + std::to_string(f.discs) + "; rock types";
    std::uint64_t all = 0;
    for (const auto v : f.by_type) {
        all += v;
    }
    for (int k = 0; k < CRAG_ROCK_TYPES; ++k) {
        out += std::string(" ") + CRAG_ROCK_TYPE_NAMES[static_cast<std::size_t>(k)] + " " +
               std::to_string(all == 0 ? 0 : f.by_type[static_cast<std::size_t>(k)] * 1000 / all);
    }
    return out + " permille";
}

std::string crag_heights_text(const CragHeights& h) {
    char buf[200];
    std::snprintf(buf, sizeof buf, "rock heights: rise p50 %.2f m p90 %.2f m max %.2f m; %llu of %llu pieces 8 m or wider rise above a quarter of their width",
                  static_cast<double>(h.p50), static_cast<double>(h.p90), static_cast<double>(h.max), static_cast<unsigned long long>(h.wide_tall),
                  static_cast<unsigned long long>(h.wide));
    return buf;
}

std::string crag_pattern_text(const CragPattern& p) {
    char buf[240];
    std::snprintf(buf, sizeof buf,
                  "rock pattern: %llu pieces; nearest along the contour %d permille, X along the contour %d permille, spacing cv %d permille, "
                  "same prototype %d permille, twins %d permille, in line %d permille",
                  static_cast<unsigned long long>(p.pieces), p.nn_contour_pm, p.yaw_contour_pm, p.nn_cv_pm, p.same_proto_pm, p.twin_pm, p.collinear_pm);
    return buf;
}

CragPattern crag_pattern(const CragInputs& in, const CragSet& set) {
    CragPattern out;
    if (!in.on() || set.n <= 0) {
        return out;
    }
    const Ctx c(in);
    std::map<std::uint32_t, std::vector<const CragPiece*>> by;
    for (const CragPiece& p : set.pieces) {
        if (p.cls == CRAG_SMALL || p.size < PATTERN_MIN_M) {
            continue;
        }
        by[crag_geology(in.seed, p.fx, p.fz).district].push_back(&p);
    }
    const float cos15 = 0.9659258f;
    std::uint64_t n = 0, along = 0, yaw = 0, same = 0, twin = 0, col = 0;
    std::vector<int> cvs;
    for (const auto& [d, ps] : by) {
        if (ps.size() < 2) {
            continue;
        }
        // Bins of 32 m for the nearest-neighbour search.
        std::map<std::pair<int, int>, std::vector<std::size_t>> bins;
        const auto bin = [](float v) { return static_cast<int>(std::floor(v / 32.0f)); };
        for (std::size_t i = 0; i < ps.size(); ++i) {
            bins[{bin(ps[i]->fx), bin(ps[i]->fz)}].push_back(i);
        }
        std::vector<double> dist;
        for (std::size_t i = 0; i < ps.size(); ++i) {
            const CragPiece& p = *ps[i];
            float best = 1e30f, best2 = 1e30f;
            std::size_t bj = i, bj2 = i;
            for (int r = 1; r <= 8 && bj2 == i; r *= 2) {
                best = best2 = 1e30f;
                bj = bj2 = i;
                for (int bz = bin(p.fz) - r; bz <= bin(p.fz) + r; ++bz) {
                    for (int bx = bin(p.fx) - r; bx <= bin(p.fx) + r; ++bx) {
                        const auto it = bins.find({bx, bz});
                        if (it == bins.end()) {
                            continue;
                        }
                        for (const std::size_t j : it->second) {
                            if (j == i) {
                                continue;
                            }
                            const float dx = ps[j]->fx - p.fx, dz = ps[j]->fz - p.fz;
                            const float dd = dx * dx + dz * dz;
                            if (dd < best) {
                                best2 = best;
                                bj2 = bj;
                                best = dd;
                                bj = j;
                            } else if (dd < best2) {
                                best2 = dd;
                                bj2 = j;
                            }
                        }
                    }
                }
                if (bj2 != i && std::sqrt(best2) > 32.0f * static_cast<float>(r)) {
                    bj2 = i;  // a nearer one may lie in a ring not yet searched
                }
            }
            if (bj == i || bj2 == i) {
                continue;
            }
            {
                const float ax = ps[bj]->fx - p.fx, az = ps[bj]->fz - p.fz, bx = ps[bj2]->fx - p.fx, bz = ps[bj2]->fz - p.fz;
                const float la = std::sqrt(ax * ax + az * az), lb = std::sqrt(bx * bx + bz * bz);
                if (la > 1e-3f && lb > 1e-3f && (ax * bx + az * bz) / (la * lb) < -0.9396926f) {
                    ++col;
                }
            }
            const CragPiece& q = *ps[bj];
            const auto a = c.aspect(c.cell_at(p.fx, p.fz));
            const float tx = -a[1], tz = a[0];
            const float l = std::sqrt(best);
            ++n;
            dist.push_back(static_cast<double>(l));
            if (l > 1e-3f && std::abs(((q.fx - p.fx) * tx + (q.fz - p.fz) * tz) / l) > cos15) {
                ++along;
            }
            if (std::abs(p.ux * tx + p.uz * tz) > cos15) {
                ++yaw;
            }
            if (p.proto == q.proto) {
                ++same;
                const auto upn = [](const CragPiece& x) {
                    const V3 u{x.basis[3], x.basis[4], x.basis[5]};
                    return unit(u);
                };
                if (std::abs(p.size / std::max(q.size, 1e-3f) - 1.0f) < 0.1f && dot(upn(p), upn(q)) > 0.9961947f &&
                std::abs(p.ux * q.ux + p.uz * q.uz) > 0.9848078f) {
                    ++twin;
                }
            }
        }
        if (dist.size() >= 30) {
            double s = 0.0, s2 = 0.0;
            for (const double v : dist) {
                s += v;
                s2 += v * v;
            }
            const double m = s / static_cast<double>(dist.size());
            const double sd = std::sqrt(std::max(0.0, s2 / static_cast<double>(dist.size()) - m * m));
            cvs.push_back(static_cast<int>(std::lround(1000.0 * sd / std::max(m, 1e-6))));
        }
    }
    out.pieces = n;
    if (n > 0) {
        out.nn_contour_pm = static_cast<int>(along * 1000 / n);
        out.yaw_contour_pm = static_cast<int>(yaw * 1000 / n);
        out.same_proto_pm = static_cast<int>(same * 1000 / n);
        out.twin_pm = static_cast<int>(twin * 1000 / n);
        out.collinear_pm = static_cast<int>(col * 1000 / n);
    }
    if (!cvs.empty()) {
        std::sort(cvs.begin(), cvs.end());
        out.nn_cv_pm = cvs[cvs.size() / 2];
    }
    return out;
}

}  // namespace unmapped::terrain
