#include "terrain/crags.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <thread>

#include "terrain/detail.hpp"
#include "terrain/rock_relief.hpp"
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

// --- Convex parts as planes ---------------------------------------------------------------

struct Plane {
    V3 n;     // unit, outward
    float d;  // inside: n . x <= d
};
using Part = std::vector<Plane>;

// The 26 axis, edge and corner directions (unnormalised).
constexpr std::array<std::array<int, 3>, 26> DIR26 = {{
    {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1},
    {1, 1, 0}, {1, -1, 0}, {-1, 1, 0}, {-1, -1, 0}, {1, 0, 1}, {1, 0, -1},
    {-1, 0, 1}, {-1, 0, -1}, {0, 1, 1}, {0, 1, -1}, {0, -1, 1}, {0, -1, -1},
    {1, 1, 1}, {1, 1, -1}, {1, -1, 1}, {1, -1, -1}, {-1, 1, 1}, {-1, 1, -1}, {-1, -1, 1}, {-1, -1, -1},
}};

V3 dir26(int k) {
    const auto& d = DIR26[static_cast<std::size_t>(k)];
    return unit({static_cast<float>(d[0]), static_cast<float>(d[1]), static_cast<float>(d[2])});
}

// The box [x0, x1] x [y0, y1] x [z0, z1] as six planes.
Part box_part(float x0, float x1, float y0, float y1, float z0, float z1) {
    return {{{1, 0, 0}, x1}, {{-1, 0, 0}, -x0}, {{0, 1, 0}, y1}, {{0, -1, 0}, -y0}, {{0, 0, 1}, z1}, {{0, 0, -1}, -z0}};
}

// The face polygon of plane k of a part (counter-clockwise seen from outside).
std::vector<V3> face_polygon(const Part& part, std::size_t k) {
    const Plane& p = part[k];
    const V3 a = std::abs(p.n[1]) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0};
    const V3 u = unit(cross(a, p.n));
    const V3 v = cross(p.n, u);  // u x v = n
    const V3 c = mul(p.n, p.d);
    constexpr float L = 8.0f;
    std::vector<V3> poly = {add(c, add(mul(u, -L), mul(v, -L))), add(c, add(mul(u, L), mul(v, -L))),
                            add(c, add(mul(u, L), mul(v, L))), add(c, add(mul(u, -L), mul(v, L)))};
    for (std::size_t j = 0; j < part.size() && poly.size() >= 3; ++j) {
        if (j == k) {
            continue;
        }
        const Plane& q = part[j];
        std::vector<V3> out;
        out.reserve(poly.size() + 1);
        for (std::size_t i = 0; i < poly.size(); ++i) {
            const V3& s = poly[i];
            const V3& e = poly[(i + 1) % poly.size()];
            const float ds = dot(q.n, s) - q.d;
            const float de = dot(q.n, e) - q.d;
            if (ds <= 0.0f) {
                out.push_back(s);
            }
            if ((ds < 0.0f && de > 0.0f) || (ds > 0.0f && de < 0.0f)) {
                const float t = ds / (ds - de);
                out.push_back(add(s, mul(sub(e, s), t)));
            }
        }
        poly = std::move(out);
    }
    // Drop repeated points (a clip through a vertex).
    std::vector<V3> clean;
    for (const V3& q : poly) {
        if (clean.empty() || dot(sub(q, clean.back()), sub(q, clean.back())) > 1e-12f) {
            clean.push_back(q);
        }
    }
    while (clean.size() >= 2 && dot(sub(clean.front(), clean.back()), sub(clean.front(), clean.back())) <= 1e-12f) {
        clean.pop_back();
    }
    return clean.size() >= 3 ? clean : std::vector<V3>{};
}

// The extent of a part's corners along n.
std::array<float, 2> extent_along(const Part& part, const V3& n) {
    float lo = 1e9f, hi = -1e9f;
    for (std::size_t k = 0; k < part.size(); ++k) {
        for (const V3& q : face_polygon(part, k)) {
            lo = std::min(lo, dot(n, q));
            hi = std::max(hi, dot(n, q));
        }
    }
    return {lo, hi};
}

// Cuts the part by a plane of normal n taking `share` of its extent along n.
void cut(Part& part, const V3& n, float share) {
    const auto e = extent_along(part, n);
    if (e[1] <= e[0]) {
        return;
    }
    part.push_back({n, e[1] - share * (e[1] - e[0])});
}

// Chamfers: the four vertical edges, and the top (bottom) ones when asked.
void chamfer(Part& part, Draw& r, float lo, float hi, bool top, bool bottom) {
    for (const V3 n : {V3{1, 0, 1}, V3{1, 0, -1}, V3{-1, 0, 1}, V3{-1, 0, -1}}) {
        cut(part, unit(n), r.range(lo, hi));
    }
    if (top) {
        for (const V3 n : {V3{1, 1, 0}, V3{-1, 1, 0}, V3{0, 1, 1}, V3{0, 1, -1}}) {
            cut(part, unit(n), r.range(lo, hi));
        }
    }
    if (bottom) {
        for (const V3 n : {V3{1, -1, 0}, V3{-1, -1, 0}, V3{0, -1, 1}, V3{0, -1, -1}}) {
            cut(part, unit(n), r.range(0.5f * lo, 0.5f * hi));
        }
    }
}

// Corner cuts: `count` planes from DIR26 (mostly upper), jittered by `jit`.
void corner_cuts(Part& part, Draw& r, int count, float lo, float hi, float jit = 0.15f) {
    for (int c = 0; c < count; ++c) {
        int k = 6 + r.pick(20);
        if (DIR26[static_cast<std::size_t>(k)][1] < 0 && r.next() < 0.7f) {
            k = 18 + r.pick(2);
        }
        V3 n = dir26(k);
        for (float& x : n) {
            x += r.range(-jit, jit);
        }
        cut(part, unit(n), r.range(lo, hi));
    }
}

// Splits every part by the plane n . x = d with a gap g (a joint or crack).
std::vector<Part> split(const std::vector<Part>& parts, const V3& n, float d, float g) {
    std::vector<Part> out;
    for (const Part& q : parts) {
        Part a = q, b = q;
        a.push_back({n, d - 0.5f * g});
        b.push_back({mul(n, -1.0f), -(d + 0.5f * g)});
        for (Part* s : {&a, &b}) {
            bool empty = false;
            for (std::size_t k = 0; k < s->size() && !empty; ++k) {
                (void)k;
            }
            // Keep a half only if it has faces.
            std::size_t faces = 0;
            for (std::size_t k = 0; k < s->size(); ++k) {
                faces += face_polygon(*s, k).empty() ? 0u : 1u;
            }
            empty = faces < 4;
            if (!empty) {
                out.push_back(std::move(*s));
            }
        }
    }
    return out;
}

// The convex parts of prototype p in unit space (B has none: an icosphere).
std::vector<Part> proto_parts(std::uint64_t seed, int p) {
    const std::uint64_t pk = static_cast<std::uint64_t>(static_cast<unsigned>(p)) + 1u;
    Draw r{mix64(seed ^ CRAG_KEY ^ (pk * 0x9E3779B97F4A7C15ull))};
    std::vector<Part> parts;
    const int fam = crag_proto_family(p);
    const int k = p - CRAG_FAMILY_FIRST[static_cast<std::size_t>(fam)];
    if (fam == FAM_A) {
        // Tiers along the bedding (seams), joints tilted out of the vertical
        // through all tiers or the upper ones, strong corner cuts: angular,
        // fractured, not cubic.
        const int tiers = k == 1 || k == 3 ? 3 : 2;
        std::vector<float> ys = {0.0f};
        for (int t = 1; t < tiers; ++t) {
            ys.push_back(tiers == 2 ? r.range(0.35f, 0.62f) : r.range(0.26f, 0.38f) + 0.3f * static_cast<float>(t - 1));
        }
        ys.push_back(1.0f);
        const V3 jn = unit({1.0f, r.range(-0.3f, 0.3f), r.range(-0.4f, 0.4f)});
        const float xj = r.range(-0.2f, 0.2f);
        const float gj = r.range(0.02f, 0.045f);
        const int joint_from = k % 2 == 0 ? 0 : 1;
        const bool cross_joint = k >= 2;
        const V3 cn = unit({r.range(-0.3f, 0.3f), r.range(-0.25f, 0.25f), 1.0f});
        const float zj = r.range(-0.1f, 0.2f);
        // An oblique side: the footprint is not a rectangle.
        const V3 oblique = unit({r.next() < 0.5f ? 1.0f : -1.0f, 0.0f, r.range(-1.2f, -0.4f)});
        const float oblique_share = r.range(0.12f, 0.3f);
        float back = 0.0f;
        for (int t = 0; t < tiers; ++t) {
            const float gs = t == 0 ? 0.0f : r.range(0.01f, 0.025f);
            const float y0 = ys[static_cast<std::size_t>(t)] + 0.5f * gs;
            const float y1 = ys[static_cast<std::size_t>(t + 1)] - (t + 1 < tiers ? 0.005f : 0.0f);
            if (t > 0) {
                back += r.range(0.05f, 0.22f);
            }
            const float side = t > 0 ? r.range(0.0f, 0.1f) : 0.0f;
            std::vector<Part> tier = {box_part(-0.5f + side, 0.5f - side, y0, y1, -0.5f + back, 0.5f)};
            cut(tier[0], oblique, oblique_share);
            if (t >= joint_from) {
                tier = split(tier, jn, xj, gj);
            }
            if (cross_joint && t == tiers - 1) {
                tier = split(tier, cn, zj, r.range(0.02f, 0.04f));
            }
            for (Part& q : tier) {
                corner_cuts(q, r, 3 + r.pick(3), 0.1f, 0.36f, 0.3f);
                chamfer(q, r, 0.02f, 0.07f, t + 1 == tiers || r.next() < 0.4f, false);
                parts.push_back(std::move(q));
            }
        }
    } else if (fam == FAM_C) {
        // Large masses: few parts, long faces, stepped seams and sloped tops.
        if (k == 0) {
            // Buttress (X along the fall line): a lower and an upper tier,
            // one joint across, the top sloping down to the front.
            const float ys = r.range(0.42f, 0.6f);
            std::vector<Part> tiers = {box_part(-0.5f, 0.5f, 0.0f, ys, -0.5f, 0.5f),
                                       box_part(-0.5f + r.range(0.05f, 0.2f), 0.5f, ys + 0.012f, 1.0f, -0.5f + r.range(0.04f, 0.12f),
                                                0.5f - r.range(0.0f, 0.1f))};
            cut(tiers[1], unit({-0.7f, 1.0f, 0.0f}), r.range(0.25f, 0.45f));
            tiers = split(tiers, unit({1.0f, r.range(-0.15f, 0.15f), r.range(-0.2f, 0.2f)}), r.range(-0.25f, 0.15f), r.range(0.012f, 0.022f));
            for (Part& q : tiers) {
                corner_cuts(q, r, 2 + r.pick(2), 0.06f, 0.2f, 0.25f);
                chamfer(q, r, 0.015f, 0.04f, true, false);
                parts.push_back(std::move(q));
            }
        } else if (k == 1) {
            // Wall (X along the contour): three parts of different heights.
            const float j0 = r.range(-0.3f, -0.12f), j1 = r.range(0.1f, 0.3f);
            const std::array<float, 4> xs = {-0.5f, j0, j1, 0.5f};
            for (int i = 0; i < 3; ++i) {
                const float g = 0.008f;
                const float x0 = xs[static_cast<std::size_t>(i)] + (i > 0 ? g : 0.0f);
                const float x1 = xs[static_cast<std::size_t>(i + 1)] - (i < 2 ? g : 0.0f);
                const float top = r.range(0.62f, 1.0f);
                const float zb = r.range(-0.5f, -0.35f);
                Part q = box_part(x0, x1, 0.0f, top, zb, 0.5f);
                cut(q, unit({r.range(-0.6f, 0.6f), 1.0f, r.range(-0.8f, -0.2f)}), r.range(0.1f, 0.3f));
                corner_cuts(q, r, 2 + r.pick(2), 0.05f, 0.22f, 0.25f);
                chamfer(q, r, 0.015f, 0.04f, true, false);
                parts.push_back(std::move(q));
            }
        } else {
            // Slab: a broad plate with a stepped seam, the upper part set back.
            const float ys = r.range(0.45f, 0.65f);
            std::vector<Part> tiers = {box_part(-0.5f, 0.5f, 0.0f, ys, -0.5f, 0.5f),
                                       box_part(-0.5f + r.range(0.0f, 0.15f), 0.5f - r.range(0.0f, 0.15f), ys + 0.015f, 1.0f,
                                                -0.5f + r.range(0.15f, 0.35f), 0.5f)};
            cut(tiers[0], unit({0.0f, 1.0f, -0.6f}), r.range(0.1f, 0.25f));
            for (Part& q : tiers) {
                corner_cuts(q, r, 2 + r.pick(2), 0.05f, 0.2f, 0.25f);
                chamfer(q, r, 0.015f, 0.04f, true, false);
                parts.push_back(std::move(q));
            }
        }
    } else if (fam == FAM_D) {
        if (k == 0) {
            // A pavement plate cracked into three.
            Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
            chamfer(a, r, 0.04f, 0.12f, false, false);
            std::vector<Part> plates = {a};
            plates = split(plates, unit({1.0f, 0.0f, r.range(-0.6f, 0.6f)}), r.range(-0.15f, 0.15f), r.range(0.02f, 0.04f));
            plates = split(plates, unit({r.range(-0.6f, 0.6f), 0.0f, 1.0f}), r.range(-0.2f, 0.2f), r.range(0.02f, 0.04f));
            for (Part& q : plates) {
                cut(q, unit({r.range(-0.5f, 0.5f), 1.0f, r.range(-0.5f, 0.5f)}), r.range(0.05f, 0.25f));
                parts.push_back(std::move(q));
            }
        } else {
            // A tilted slab with cut corners.
            Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
            a.push_back({unit({0.0f, 1.0f, r.range(0.5f, 1.0f)}), 0.6f});
            corner_cuts(a, r, 3, 0.06f, 0.22f, 0.3f);
            chamfer(a, r, 0.04f, 0.1f, false, false);
            parts.push_back(std::move(a));
        }
    } else if (fam == FAM_E) {
        // Tumbled blocks: many cuts, chamfered all round; one of two split.
        Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
        if (k == 1) {
            std::vector<Part> two = split({a}, unit({1.0f, r.range(-0.3f, 0.3f), r.range(-0.3f, 0.3f)}), r.range(-0.18f, 0.18f),
                                          r.range(0.025f, 0.045f));
            for (Part& q : two) {
                corner_cuts(q, r, 3 + r.pick(3), 0.06f, 0.28f, 0.3f);
                chamfer(q, r, 0.04f, 0.1f, true, true);
                parts.push_back(std::move(q));
            }
        } else {
            corner_cuts(a, r, 5 + r.pick(3), 0.06f, 0.32f, 0.3f);
            chamfer(a, r, 0.04f, 0.11f, true, true);
            parts.push_back(std::move(a));
        }
    }
    return parts;
}

// The family hull of LOD 2.
Part hull_part(int fam) {
    Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
    cut(a, unit({1.0f, 1.0f, -0.4f}), 0.2f);
    cut(a, unit({-1.0f, 0.8f, 0.5f}), 0.16f);
    for (const V3 n : {V3{1, 0, 1}, V3{-1, 0, -1}}) {
        cut(a, unit(n), fam == FAM_C ? 0.05f : 0.12f);
    }
    return a;
}

// Ray o + t d (t > 0) against a part: the entry distance, or -1.
float ray_part(const Part& part, const V3& o, const V3& d, float tmax) {
    float t0 = 0.0f, t1 = tmax;
    for (const Plane& p : part) {
        const float den = dot(p.n, d);
        const float num = p.d - dot(p.n, o);
        if (std::abs(den) < 1e-9f) {
            if (num < 0.0f) {
                return -1.0f;
            }
            continue;
        }
        const float t = num / den;
        if (den < 0.0f) {
            t0 = std::max(t0, t);
        } else {
            t1 = std::min(t1, t);
        }
        if (t0 > t1) {
            return -1.0f;
        }
    }
    return t0;
}

// Baked occlusion at a point of part `own` with normal n: rays over the
// hemisphere against the other parts and the ground plane (y = AO_GROUND).
constexpr float AO_REACH = 0.45f;
constexpr float AO_GROUND = 0.08f;
float occlusion(const std::vector<Part>& parts, std::size_t own, const V3& at, const V3& n) {
    float sum = 0.0f, hit = 0.0f;
    const V3 o = add(at, mul(n, 1e-3f));
    for (int k = 0; k < 26; ++k) {
        const V3 d = dir26(k);
        const float c = dot(d, n);
        if (c <= 0.05f) {
            continue;
        }
        sum += c;
        float best = AO_REACH;
        for (std::size_t j = 0; j < parts.size(); ++j) {
            if (j == own) {
                continue;
            }
            const float t = ray_part(parts[j], o, d, AO_REACH);
            if (t >= 0.0f && t < best) {
                best = t;
            }
        }
        if (d[1] < 0.0f) {
            const float t = (o[1] - AO_GROUND) / -d[1];
            if (t >= 0.0f && t < best) {
                best = std::max(t, 0.0f);
            }
        }
        if (best < AO_REACH) {
            hit += c * (1.0f - 0.6f * best / AO_REACH);
        }
    }
    return sum > 0.0f ? hit / sum : 0.0f;
}

void emit(CragMesh& m, const std::vector<Part>& parts, std::size_t own, const V3& a, const V3& n, bool bake) {
    m.positions.insert(m.positions.end(), a.begin(), a.end());
    m.normals.insert(m.normals.end(), n.begin(), n.end());
    float ao = 1.0f;
    if (bake) {
        ao = 1.0f - 0.85f * occlusion(parts, own, a, n);
    }
    // Lower parts a little darker (soil, shade).
    ao *= 0.86f + 0.14f * std::clamp(a[1], 0.0f, 1.0f);
    m.ao.push_back(std::clamp(ao, 0.08f, 1.0f));
}

CragMesh mesh_of(const std::vector<Part>& parts, bool fan, std::uint64_t key, bool bake, float fan_amp) {
    CragMesh m;
    Draw r{key};
    for (std::size_t pi = 0; pi < parts.size(); ++pi) {
        const Part& part = parts[pi];
        const auto ext = extent_along(part, {0, 1, 0});
        const float size = std::max(0.05f, ext[1] - ext[0]);
        for (std::size_t k = 0; k < part.size(); ++k) {
            const std::vector<V3> poly = face_polygon(part, k);
            if (poly.size() < 3) {
                continue;
            }
            const V3& n = part[k].n;
            if (fan && poly.size() >= 4) {
                V3 c{0, 0, 0};
                for (const V3& q : poly) {
                    c = add(c, q);
                }
                c = mul(c, 1.0f / static_cast<float>(poly.size()));
                c = add(c, mul(n, r.range(-fan_amp, 0.85f * fan_amp) * std::min(size, 0.6f)));
                for (std::size_t i = 0; i < poly.size(); ++i) {
                    const V3& a = poly[i];
                    const V3& b = poly[(i + 1) % poly.size()];
                    const V3 fn = unit(cross(sub(a, c), sub(b, c)));
                    // Godot's front faces wind clockwise.
                    emit(m, parts, pi, c, fn, true);
                    emit(m, parts, pi, b, fn, true);
                    emit(m, parts, pi, a, fn, true);
                }
            } else {
                for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
                    emit(m, parts, pi, poly[0], n, bake);
                    emit(m, parts, pi, poly[i + 1], n, bake);
                    emit(m, parts, pi, poly[i], n, bake);
                }
            }
        }
    }
    return m;
}

// --- B: weathered rounded blocks (lumpy icospheres, smooth normals) ---------------------------

CragMesh round_mesh(std::uint64_t seed, int p, int level) {
    const std::uint64_t pk = static_cast<std::uint64_t>(static_cast<unsigned>(p)) + 1u;
    Draw r{mix64(seed ^ CRAG_KEY ^ (pk * 0x9E3779B97F4A7C15ull) ^ 0xB0B0ull)};
    // The icosahedron.
    const float t = 1.6180340f;
    std::vector<V3> v = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t},
                         {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (V3& q : v) {
        q = unit(q);
    }
    std::vector<std::array<std::uint32_t, 3>> f = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4},
                                                   {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8},
                                                   {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    for (int l = 0; l < level; ++l) {
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> mid;
        auto midpoint = [&](std::uint32_t a, std::uint32_t b) {
            const auto key = std::make_pair(std::min(a, b), std::max(a, b));
            const auto it = mid.find(key);
            if (it != mid.end()) {
                return it->second;
            }
            v.push_back(unit(add(v[a], v[b])));
            const auto i = static_cast<std::uint32_t>(v.size() - 1);
            mid.emplace(key, i);
            return i;
        };
        std::vector<std::array<std::uint32_t, 3>> g;
        for (const auto& tri : f) {
            const std::uint32_t a = midpoint(tri[0], tri[1]), b = midpoint(tri[1], tri[2]), c = midpoint(tri[2], tri[0]);
            g.push_back({tri[0], a, c});
            g.push_back({tri[1], b, a});
            g.push_back({tri[2], c, b});
            g.push_back({a, b, c});
        }
        f = std::move(g);
    }
    // Lumps: five keyed bumps and dents, the same at every level; a flatter
    // top on one of three (a tor block), a broad base.
    std::array<V3, 5> dirs{};
    std::array<float, 5> amp{};
    for (std::size_t i = 0; i < dirs.size(); ++i) {
        dirs[i] = unit({r.range(-1.0f, 1.0f), r.range(-0.6f, 1.0f), r.range(-1.0f, 1.0f)});
        amp[i] = r.range(-0.22f, 0.16f);
    }
    const float flat_top = p - CRAG_FAMILY_FIRST[FAM_B] == 1 ? r.range(0.55f, 0.75f) : r.range(0.8f, 0.95f);
    for (V3& q : v) {
        float rad = 1.0f;
        for (std::size_t i = 0; i < dirs.size(); ++i) {
            const float c = std::max(0.0f, dot(q, dirs[i]));
            rad += amp[i] * c * c * c;
        }
        q = mul(q, rad);
        q[1] = std::min(q[1], flat_top);
        q[1] = std::max(q[1], -0.7f);
    }
    // Into the unit box.
    V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (const V3& q : v) {
        for (std::size_t c = 0; c < 3; ++c) {
            lo[c] = std::min(lo[c], q[c]);
            hi[c] = std::max(hi[c], q[c]);
        }
    }
    for (V3& q : v) {
        q = {(q[0] - lo[0]) / (hi[0] - lo[0]) - 0.5f, (q[1] - lo[1]) / (hi[1] - lo[1]), (q[2] - lo[2]) / (hi[2] - lo[2]) - 0.5f};
    }
    // Smooth normals (outward), from the faces' normals.
    std::vector<V3> vn(v.size(), V3{0, 0, 0});
    for (const auto& tri : f) {
        const V3 n = cross(sub(v[tri[1]], v[tri[0]]), sub(v[tri[2]], v[tri[0]]));
        for (const std::uint32_t i : tri) {
            vn[i] = add(vn[i], n);
        }
    }
    CragMesh m;
    const V3 centre{0.0f, 0.5f, 0.0f};
    for (const auto& tri : f) {
        std::array<std::uint32_t, 3> o = tri;
        const V3 n = cross(sub(v[o[1]], v[o[0]]), sub(v[o[2]], v[o[0]]));
        if (dot(n, sub(v[o[0]], centre)) < 0.0f) {
            std::swap(o[1], o[2]);
        }
        // Godot's front faces wind clockwise: emit in reverse.
        for (const std::uint32_t i : {o[0], o[2], o[1]}) {
            const V3& q = v[i];
            const V3 n2 = unit(vn[i]);
            m.positions.insert(m.positions.end(), q.begin(), q.end());
            m.normals.insert(m.normals.end(), n2.begin(), n2.end());
            const float up = std::clamp(q[1] / 0.45f, 0.0f, 1.0f);
            float ao = (0.55f + 0.45f * up * up * (3.0f - 2.0f * up)) * (0.78f + 0.22f * (0.5f + 0.5f * n2[1]));
            m.ao.push_back(std::clamp(ao, 0.08f, 1.0f));
        }
    }
    return m;
}

}  // namespace

int crag_mesh_parts(std::uint64_t seed, int p) {
    return crag_proto_family(p) == FAM_B ? 1 : static_cast<int>(proto_parts(seed, p).size());
}

CragMesh build_crag_mesh(std::uint64_t seed, int p, int lod) {
    if (p < 0 || p >= CRAG_PROTOS || lod < 0 || lod >= CRAG_LODS) {
        return {};
    }
    const int fam = crag_proto_family(p);
    if (fam == FAM_B) {
        return round_mesh(seed, lod == 2 ? CRAG_FAMILY_FIRST[FAM_B] : p, 2 - lod);
    }
    if (lod == 2) {
        return mesh_of({hull_part(fam)}, false, 0, false, 0.0f);
    }
    const std::vector<Part> parts = proto_parts(seed, p);
    const float amp = fam == FAM_C ? 0.05f : fam == FAM_D ? 0.02f : 0.035f;
    return mesh_of(parts, lod == 0, mix64(seed ^ CRAG_KEY ^ (static_cast<std::uint64_t>(static_cast<unsigned>(p)) + 77u)), true, amp);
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

constexpr std::array<std::array<std::int32_t, 2>, 9> ROT9 = {{{962, -350},
                                                              {984, -265},
                                                              {1001, -178},
                                                              {1020, -89},
                                                              {1024, 0},
                                                              {1020, 89},
                                                              {1001, 178},
                                                              {984, 265},
                                                              {962, 350}}};

// The tone of a family (linear factor on the ground's rock): B weathered,
// a little warmer and lighter; D and E a little darker (shaded, soil).
constexpr std::array<std::array<float, 3>, CRAG_FAMILIES> FAMILY_TONE = {{
    {0.97f, 0.97f, 0.97f}, {1.06f, 1.03f, 0.98f}, {1.0f, 1.0f, 1.0f}, {0.93f, 0.93f, 0.92f}, {0.94f, 0.94f, 0.93f},
}};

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

// One block: centre (X, Z), horizontal first axis xh (unit), up (unit), width
// w, depth d, exposure e and the share of the corners' ground spread its
// height takes. False when a corner leaves rock ground.
bool block(const Ctx& c, float X, float Z, V3 xh, const V3& up, float w, float d, float e, float spread_share, int proto, int cls,
           std::uint32_t key, std::vector<CragPiece>& out) {
    if (X < c.origin + 1.0f || Z < c.origin + 1.0f || X > c.origin + c.map_m - 1.0f || Z > c.origin + c.map_m - 1.0f) {
        return false;
    }
    if (c.ground_w(X, Z) <= 0) {
        return false;
    }
    const V3 xa = unit(sub(xh, mul(up, dot(xh, up))));
    const V3 za = cross(xa, up);
    float lo = 1e9f, hi = -1e9f;
    for (const float sx : {-0.5f, 0.5f}) {
        for (const float sz : {-0.5f, 0.5f}) {
            const V3 o = add(mul(xa, w * sx), mul(za, d * sz));
            const float px = X + o[0];
            const float pz = Z + o[2];
            if (c.ground_w(px, pz) <= 0) {
                return false;
            }
            const float g = c.ground(px, pz) - o[1];
            lo = std::min(lo, g);
            hi = std::max(hi, g);
        }
    }
    const float gc = c.ground(X, Z);
    lo = std::min(lo, gc);
    hi = std::max(hi, gc);
    float h = spread_share * (hi - lo) + e;
    const float sink = 0.12f * h + std::min(0.3f, 0.08f * std::max(w, d));
    h = std::min(h + sink, 2.4f * std::max(w, d) + 1.0f);
    CragPiece p;
    p.origin = {X, lo - sink, Z};
    const V3 bx = mul(xa, w), by = mul(up, h), bz = mul(za, d);
    p.basis = {bx[0], bx[1], bx[2], by[0], by[1], by[2], bz[0], bz[1], bz[2]};
    p.ground = gc;
    p.size = std::max(w, d);
    p.proto = static_cast<std::uint8_t>(proto);
    p.family = static_cast<std::uint8_t>(crag_proto_family(proto));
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

V3 rot(const std::array<float, 2>& t, int k) {
    const auto& q = ROT9[static_cast<std::size_t>(k)];
    const float cs = static_cast<float>(q[0]) / 1024.0f, sn = static_cast<float>(q[1]) / 1024.0f;
    return {t[0] * cs - t[1] * sn, 0.0f, t[0] * sn + t[1] * cs};
}

std::uint64_t square_hash(std::uint64_t seed, int kind, std::int64_t gx, std::int64_t gz) {
    return mix64(seed ^ CRAG_KEY ^ (static_cast<std::uint64_t>(kind + 16) << 56) ^ (static_cast<std::uint64_t>(gx) << 28) ^
                 static_cast<std::uint64_t>(gz));
}

int family_proto(Draw& r, int fam) {
    const auto f = static_cast<std::size_t>(fam);
    return CRAG_FAMILY_FIRST[f] + r.pick(CRAG_FAMILY_FIRST[f + 1] - CRAG_FAMILY_FIRST[f]);
}

// The pieces of one square of a grid (kind 0 to 4 the families, 5 small).
// Returns whether the square was accepted.
bool square(const Ctx& c, int kind, std::int64_t gx, std::int64_t gz, std::vector<CragPiece>& out) {
    const std::int64_t G = CRAG_GRID_MM[static_cast<std::size_t>(kind)];
    const std::uint64_t h = square_hash(c.in.seed, kind, gx, gz);
    const float g = static_cast<float>(G) / 1000.0f;
    const float X = c.origin + static_cast<float>(gx) * g + g * (static_cast<float>(h & 0x3FF) + 0.5f) / 1024.0f;
    const float Z = c.origin + static_cast<float>(gz) * g + g * (static_cast<float>((h >> 10) & 0x3FF) + 0.5f) / 1024.0f;
    if (X >= c.origin + c.map_m || Z >= c.origin + c.map_m || c.rp.cells.rk.empty()) {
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
            // Some ridges carry masses, some stay bare: by the pocket.
            const bool bare = (mix64(c.in.seed ^ CRAG_KEY ^ (static_cast<std::uint64_t>(geo.pocket) * 0x9E3779B97F4A7C15ull)) & 0xFFu) < 115u;
            gate = bare ? 0.1f : std::max(gate, 1.0f) * 1.4f;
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
    const int kc = CRAG_MEDIUM;  // block() makes it CRAG_LARGE from CRAG_FAR_MIN_M
    const std::uint32_t key0 = static_cast<std::uint32_t>(h >> 32) & 0xFFFFFFF0u;
    std::uint32_t idx = 0;
    const auto a = c.aspect(cell);
    const std::array<float, 2> t = {-a[1], a[0]};  // along the contour
    const V3 down{a[0], 0.0f, a[1]};
    const V3 gn = c.ground_normal(X, Z);
    const float steep = std::clamp(static_cast<float>(gd - 60) / static_cast<float>(CRAG_GD_STEEP - 60), 0.25f, 1.0f);
    const auto free_dir = [&r]() { return unit({r.range(-1.0f, 1.0f), 0.0f, r.range(-1.0f, 1.0f)}); };
    if (kind == FAM_A) {
        // A tight jointed outcrop: 2 to 4 angular blocks, tilted, high.
        const int n = 2 + r.pick(3);
        const float W0 = 2.0f + 7.0f * r.next() * r.next();
        for (int k = 0; k < n; ++k) {
            const float W = k == 0 ? W0 : W0 * r.range(0.5f, 0.9f);
            const float D = W * r.range(0.6f, 1.1f);
            float bx = X, bz = Z;
            if (k > 0) {
                const V3 o = free_dir();
                const float dd = r.range(0.5f, 0.9f) * (W0 + W) * 0.5f;
                bx += o[0] * dd;
                bz += o[2] * dd;
            }
            const V3 tilt{r.range(-0.28f, 0.28f), 0.0f, r.range(-0.28f, 0.28f)};
            const V3 up = unit(add(add(c.bed, mul(gn, r.range(0.5f, 1.3f))), tilt));
            const V3 xh = rot(t, r.pick(9));
            block(c, bx, bz, xh, up, W, D, D * r.range(0.35f, 0.9f) * steep, 1.0f, family_proto(r, FAM_A), kc, key0 | idx++, out);
        }
        return true;
    }
    if (kind == FAM_B) {
        // A weathered rounded block, 4 to 15 m (heavy tail); a fifth are tors of 2 or 3.
        const float u = r.next();
        const float S = 4.0f + 11.0f * u * u;
        const V3 up = unit(add(add(mul(gn, 0.35f), V3{0.0f, 0.65f, 0.0f}), V3{r.range(-0.15f, 0.15f), 0.0f, r.range(-0.15f, 0.15f)}));
        const std::size_t before = out.size();
        if (!block(c, X, Z, free_dir(), up, S * r.range(0.85f, 1.15f), S * r.range(0.7f, 1.0f), S * r.range(0.45f, 0.8f), 0.3f,
                   family_proto(r, FAM_B), kc, key0 | idx++, out)) {
            return true;
        }
        if (r.next() < 0.2f) {
            const int extra = 1 + r.pick(2);
            for (int k = 0; k < extra; ++k) {
                const CragPiece base = out.back();
                const float s = base.size * r.range(0.5f, 0.78f);
                // Seated on the block below, its top at 80 % of its height; XZ from the
                // up axis and the nominal size (k-free), Y from the drawn block.
                const float bx = base.fx + up[0] * 0.5f * base.size + r.range(-0.12f, 0.12f) * base.size;
                const float bz = base.fz + up[2] * 0.5f * base.size + r.range(-0.12f, 0.12f) * base.size;
                const float by = base.origin[1] + 0.8f * base.basis[4];
                std::vector<CragPiece> one;
                if (!block(c, bx, bz, free_dir(), V3{0.0f, 1.0f, 0.0f}, s, s * r.range(0.7f, 1.0f), s * r.range(0.5f, 0.75f), 0.0f,
                           family_proto(r, FAM_B), kc, key0 | idx++, one)) {
                    break;
                }
                CragPiece top = one.front();
                const float hgt = top.basis[4];
                top.origin[1] = by - 0.12f * hgt;
                top.ground = base.ground;
                top.spare = 1;  // stacked: stands on the block below, not on the ground
                out.push_back(top);
            }
        }
        (void)before;
        return true;
    }
    if (kind == FAM_C) {
        // One large mass: a wall along the contour, a buttress down the fall
        // line or a broad slab; few joints; taller on ridges.
        const float u = r.next();
        const float L = 20.0f + 40.0f * u * std::sqrt(u);
        const float D = std::min(L * r.range(0.3f, 0.5f), 22.0f);
        const float roll = r.next();
        const V3 up = unit(add(c.bed, mul(gn, r.range(0.7f, 1.2f))));
        V3 xh = rot(t, r.pick(9));
        float e = 0.0f, share = 1.0f;
        int proto = CRAG_FAMILY_FIRST[FAM_C] + 1;  // wall
        float w = L, d = D;
        if (roll < 0.3f && !ridge) {
            proto = CRAG_FAMILY_FIRST[FAM_C];  // buttress: X down the fall line
            xh = down;
            w = L;
            d = std::min(D, 0.35f * L);
            e = r.range(5.0f, 12.0f);
            share = 0.6f;
        } else if (roll < 0.55f && !ridge) {
            proto = CRAG_FAMILY_FIRST[FAM_C] + 2;  // slab
            e = r.range(1.5f, 4.0f) + 0.08f * D;
            share = 0.4f;
        } else {
            e = D * r.range(0.25f, 0.5f) * steep;
        }
        if (ridge) {
            e = 1.6f * e + 0.15f * L;
        }
        if (!block(c, X, Z, xh, up, w, d, e, share, proto, kc, key0 | idx++, out)) {
            return true;
        }
        // Neighbours of the same mass along its long axis, past a narrow
        // joint, stepped (a cliff band of two or three masses).
        const int more = r.pick(3);
        float side = r.next() < 0.5f ? 1.0f : -1.0f;
        for (int k = 0; k < more; ++k) {
            const float w2 = w * r.range(0.45f, 0.85f);
            const float off = 0.5f * w + r.range(0.3f, 1.5f) + 0.5f * w2;
            const float step = d * r.range(-0.3f, 0.3f);
            const float sx = X + side * xh[0] * off + down[0] * step;
            const float sz = Z + side * xh[2] * off + down[2] * step;
            block(c, sx, sz, rot({xh[0], xh[2]}, 3 + r.pick(3)), up, w2, d * r.range(0.7f, 1.05f), e * r.range(0.6f, 1.15f), share, proto, kc,
                  key0 | idx++, out);
            side = -side;
        }
        return true;
    }
    if (kind == FAM_D) {
        // Low slabs and broken pavement, nearly flush.
        const int n = 2 + r.pick(4);
        for (int k = 0; k < n; ++k) {
            const float S = 1.0f + 5.0f * r.next() * r.next();
            const float bx = X + (k == 0 ? 0.0f : r.range(-3.5f, 3.5f)), bz = Z + (k == 0 ? 0.0f : r.range(-3.5f, 3.5f));
            const V3 xh = r.next() < 0.6f ? rot(t, r.pick(9)) : free_dir();
            block(c, bx, bz, xh, gn, S, S * r.range(0.5f, 0.95f), S * r.range(0.06f, 0.16f), 0.15f, family_proto(r, FAM_D), kc,
                  key0 | idx++, out);
        }
        return true;
    }
    if (kind == FAM_E) {
        // A block field: 2 to 6 tumbled blocks of mixed sizes.
        const int n = 2 + r.pick(5);
        const float R = r.range(3.0f, 7.0f);
        for (int k = 0; k < n; ++k) {
            const float u = r.next();
            const float S = 0.8f + 6.2f * u * u * u;
            const V3 o = free_dir();
            const float dd = k == 0 ? 0.0f : R * std::sqrt(r.next());
            const V3 up = unit(add(add(mul(gn, 0.6f), V3{0.0f, 0.4f, 0.0f}), V3{r.range(-0.4f, 0.4f), 0.0f, r.range(-0.4f, 0.4f)}));
            const int proto = r.next() < 0.7f ? family_proto(r, FAM_E) : family_proto(r, FAM_B);
            block(c, X + o[0] * dd, Z + o[2] * dd, free_dir(), up, S * r.range(0.8f, 1.15f), S * r.range(0.6f, 1.0f),
                  S * r.range(0.4f, 0.8f), 0.5f, proto, kc, key0 | idx++, out);
        }
        return true;
    }
    // Small pieces of the place's families.
    const int n = 1 + r.pick(3);
    for (int k = 0; k < n; ++k) {
        const float u = r.next();
        const float S = 0.4f + 2.0f * u * u;
        float pick = r.next() * (geo.w[FAM_A] + 0.3f * geo.w[FAM_B] + 0.3f * geo.w[FAM_C] + geo.w[FAM_D] + geo.w[FAM_E]);
        int fam = FAM_E;
        if ((pick -= geo.w[FAM_D]) < 0.0f) {
            fam = FAM_D;
        } else if ((pick -= 0.3f * geo.w[FAM_B]) < 0.0f) {
            fam = FAM_B;
        }
        const float bx = X + r.range(-2.0f, 2.0f), bz = Z + r.range(-2.0f, 2.0f);
        const V3 xh = r.next() < 0.6f ? rot(t, r.pick(9)) : free_dir();
        const V3 up = fam == FAM_D ? gn : unit(add(gn, mul(c.bed, 0.5f)));
        const float e = fam == FAM_D ? S * r.range(0.1f, 0.22f) : S * r.range(0.25f, 0.6f);
        block(c, bx, bz, xh, up, S, S * r.range(0.5f, 1.0f), e, fam == FAM_D ? 0.15f : 0.6f, family_proto(r, fam), CRAG_SMALL,
              key0 | idx++, out);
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
    // A brightness of the piece's own: 0.94 to 1.06, times its family's tone.
    const float k = 0.94f + 0.12f * static_cast<float>((p.key >> 8) & 0xFF) / 255.0f;
    const auto& tone = FAMILY_TONE[std::min<std::size_t>(p.family, CRAG_FAMILIES - 1)];
    out[12] = tone[0] * k;
    out[13] = tone[1] * k;
    out[14] = tone[2] * k;
    out[15] = static_cast<float>(p.snow) / 255.0f;
    out[16] = p.ground;
    out[17] = static_cast<float>(p.t15) / 255.0f;
    out[18] = static_cast<float>(p.t16) / 255.0f;
    out[19] = crag_end(p.size);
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

}  // namespace unmapped::terrain
