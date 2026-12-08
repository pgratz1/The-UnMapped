#include "terrain/crags.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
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

// The extent of a part's corners along n: the part's polygons' vertices.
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

// Chamfers: the four vertical edges, and the top ones when `top`.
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

// Corner cuts: `count` planes from DIR26 (no straight down), jittered.
void corner_cuts(Part& part, Draw& r, int count, float lo, float hi) {
    for (int c = 0; c < count; ++c) {
        int k = 6 + r.pick(20);
        if (DIR26[static_cast<std::size_t>(k)][1] < 0 && r.next() < 0.7f) {
            k = 18 + r.pick(2);  // mostly upper corners
        }
        V3 n = dir26(k);
        for (float& x : n) {
            x += r.range(-0.15f, 0.15f);
        }
        cut(part, unit(n), r.range(lo, hi));
    }
}

// The convex parts of prototype p in unit space.
std::vector<Part> proto_parts(std::uint64_t seed, int p) {
    const std::uint64_t pk = static_cast<std::uint64_t>(static_cast<unsigned>(p)) + 1u;
    Draw r{mix64(seed ^ CRAG_KEY ^ (pk * 0x9E3779B97F4A7C15ull))};
    std::vector<Part> parts;
    const int cls = crag_proto_class(p);
    const int k = p - CRAG_CLASS_FIRST[static_cast<std::size_t>(cls)];
    if (cls == CRAG_LARGE) {
        // Tiers along the bedding (seams), a crossing joint (cleft) through
        // all tiers or the upper ones, the upper tiers set back from the front.
        const int tiers = k == 2 || k == 5 ? 3 : 2;
        std::vector<float> ys = {0.0f};
        for (int t = 1; t < tiers; ++t) {
            ys.push_back(tiers == 2 ? r.range(0.38f, 0.62f) : r.range(0.28f, 0.4f) + 0.3f * static_cast<float>(t - 1));
        }
        ys.push_back(1.0f);
        const float xj = r.range(-0.22f, 0.22f);
        const float gj = r.range(0.022f, 0.05f);
        const float jt = r.range(-0.18f, 0.18f);  // the joint's lean
        const int joint_from = k % 2 == 0 ? 0 : 1;  // through every tier, or the upper ones (split blocks)
        const bool cross_joint = k == 1 || k == 4;  // a second, crossing joint in the top tier
        const float zj = r.range(-0.05f, 0.2f);
        float back = 0.0f;
        for (int t = 0; t < tiers; ++t) {
            const float gs = t == 0 ? 0.0f : r.range(0.01f, 0.02f);
            const float y0 = ys[static_cast<std::size_t>(t)] + 0.5f * gs;
            const float y1 = ys[static_cast<std::size_t>(t + 1)] - (t + 1 < tiers ? 0.005f : 0.0f);
            if (t > 0) {
                back += r.range(0.05f, 0.2f);  // the step of the seam
            }
            const float side = t > 0 ? r.range(0.0f, 0.08f) : 0.0f;
            std::vector<Part> tier;
            if (t >= joint_from) {
                const V3 jn = unit({1.0f, 0.0f, jt});
                Part a = box_part(-0.5f + side, 0.5f - side, y0, y1, -0.5f + back, 0.5f);
                Part b = a;
                a.push_back({jn, xj - 0.5f * gj});
                b.push_back({mul(jn, -1.0f), -(xj + 0.5f * gj)});
                tier.push_back(std::move(a));
                tier.push_back(std::move(b));
            } else {
                tier.push_back(box_part(-0.5f + side, 0.5f - side, y0, y1, -0.5f + back, 0.5f));
            }
            if (cross_joint && t == tiers - 1) {
                // Split the wider half across Z.
                std::vector<Part> split;
                for (std::size_t i = 0; i < tier.size(); ++i) {
                    if (i + 1 == tier.size()) {
                        const float g2 = r.range(0.02f, 0.04f);
                        Part a = tier[i];
                        Part b = tier[i];
                        a.push_back({{0, 0, 1}, zj - 0.5f * g2});
                        b.push_back({{0, 0, -1}, -(zj + 0.5f * g2)});
                        split.push_back(std::move(a));
                        split.push_back(std::move(b));
                    } else {
                        split.push_back(tier[i]);
                    }
                }
                tier = std::move(split);
            }
            for (Part& q : tier) {
                corner_cuts(q, r, 2 + r.pick(3), 0.08f, 0.3f);
                chamfer(q, r, 0.03f, 0.09f, t + 1 == tiers || r.next() < 0.4f, false);
                parts.push_back(std::move(q));
            }
        }
    } else if (cls == CRAG_MEDIUM) {
        // A tumbled block: many cuts, chamfered all round; two of four split by a cleft.
        Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
        if (k == 1 || k == 3) {
            const V3 jn = unit({1.0f, r.range(-0.3f, 0.3f), r.range(-0.3f, 0.3f)});
            const float xj = r.range(-0.18f, 0.18f);
            const float gj = r.range(0.025f, 0.045f);
            Part b = a;
            a.push_back({jn, xj - 0.5f * gj});
            b.push_back({mul(jn, -1.0f), -(xj + 0.5f * gj)});
            for (Part* q : {&a, &b}) {
                corner_cuts(*q, r, 3 + r.pick(3), 0.06f, 0.26f);
                chamfer(*q, r, 0.05f, 0.12f, true, true);
            }
            parts.push_back(std::move(a));
            parts.push_back(std::move(b));
        } else {
            corner_cuts(a, r, 4 + r.pick(4), 0.06f, 0.3f);
            chamfer(a, r, 0.05f, 0.13f, true, true);
            parts.push_back(std::move(a));
        }
    } else {
        // Small pieces: a stepped slab, a cracked block, an angular slab, a wedge.
        if (k == 0) {
            Part a = box_part(-0.5f, 0.5f, 0.0f, 0.55f, -0.5f, 0.5f);
            Part b = box_part(-0.5f + r.range(0.0f, 0.15f), 0.5f, 0.56f, 1.0f, r.range(-0.15f, 0.15f), 0.5f);
            corner_cuts(a, r, 2, 0.06f, 0.2f);
            corner_cuts(b, r, 2, 0.06f, 0.25f);
            chamfer(a, r, 0.03f, 0.08f, true, false);
            chamfer(b, r, 0.03f, 0.08f, true, false);
            parts.push_back(std::move(a));
            parts.push_back(std::move(b));
        } else if (k == 1) {
            Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
            Part b = a;
            const V3 jn = unit({1.0f, 0.0f, r.range(-0.4f, 0.4f)});
            a.push_back({jn, -0.02f});
            b.push_back({mul(jn, -1.0f), -0.02f});
            for (Part* q : {&a, &b}) {
                corner_cuts(*q, r, 2, 0.08f, 0.25f);
                chamfer(*q, r, 0.04f, 0.1f, true, false);
            }
            parts.push_back(std::move(a));
            parts.push_back(std::move(b));
        } else if (k == 2) {
            Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
            corner_cuts(a, r, 5, 0.06f, 0.3f);
            chamfer(a, r, 0.04f, 0.1f, true, false);
            parts.push_back(std::move(a));
        } else {
            Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
            a.push_back({unit({0.0f, 1.0f, r.range(0.6f, 1.0f)}), 0.55f});  // a wedge rising to the front
            corner_cuts(a, r, 2, 0.06f, 0.2f);
            chamfer(a, r, 0.04f, 0.1f, false, false);
            parts.push_back(std::move(a));
        }
    }
    return parts;
}

// The class hull of LOD 2.
Part hull_part(int cls) {
    Part a = box_part(-0.5f, 0.5f, 0.0f, 1.0f, -0.5f, 0.5f);
    cut(a, unit({1.0f, 1.0f, -0.4f}), 0.2f);
    cut(a, unit({-1.0f, 0.8f, 0.5f}), 0.16f);
    for (const V3 n : {V3{1, 0, 1}, V3{-1, 0, -1}}) {
        cut(a, unit(n), cls == CRAG_LARGE ? 0.06f : 0.12f);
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

CragMesh mesh_of(const std::vector<Part>& parts, bool fan, std::uint64_t key, bool bake) {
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
                c = add(c, mul(n, r.range(-0.035f, 0.03f) * std::min(size, 0.6f)));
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

}  // namespace

int crag_mesh_parts(std::uint64_t seed, int p) { return static_cast<int>(proto_parts(seed, p).size()); }

CragMesh build_crag_mesh(std::uint64_t seed, int p, int lod) {
    if (p < 0 || p >= CRAG_PROTOS || lod < 0 || lod >= CRAG_LODS) {
        return {};
    }
    if (lod == 2) {
        return mesh_of({hull_part(crag_proto_class(p))}, false, 0, false);
    }
    const std::vector<Part> parts = proto_parts(seed, p);
    return mesh_of(parts, lod == 0, mix64(seed ^ CRAG_KEY ^ (static_cast<std::uint64_t>(static_cast<unsigned>(p)) + 77u)), true);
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
    // Rock ground in the wider sense (boulders and small pieces): the larger
    // of rk and the ground's rock share (V3D-02), under the same pad factor
    // and water gap as w.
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
        // Clear of water by the gap alone (not l_wet's 64 m), and above the sea.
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
    // Read on the world's heights scaled to the target relief, so that the
    // list's XZ, yaw, size and kind do not depend on k (invariant 5).
    [[nodiscard]] float world(float X, float Z) const { return static_cast<float>(field_mm(dp, fine(X), fine(Z))) / 1000.0f; }
    [[nodiscard]] bool ridge(float X, float Z) const {
        const float s = RIDGE_STEP_M;
        const float m = 0.25f * (world(X + s, Z) + world(X - s, Z) + world(X, Z + s) + world(X, Z - s));
        const float q = static_cast<float>(CRAG_TARGET_KQ) / static_cast<float>(rp.cells.cal_pm);
        if ((world(X, Z) - m) * q > RIDGE_RISE_M) {
            return true;
        }
        // Broad summits and domes: the rise over twice the step.
        const float s2 = 2.0f * s;
        const float m2 = 0.25f * (world(X + s2, Z) + world(X - s2, Z) + world(X, Z + s2) + world(X, Z - s2));
        return (world(X, Z) - m2) * q > 2.0f * RIDGE_RISE_M;
    }
    // The drawn slope at the target relief: world g scaled by CRAG_TARGET_KQ / cal.
    [[nodiscard]] std::int64_t gd_t(std::size_t c) const {
        return static_cast<std::int64_t>(rp.cells.g[c]) * CRAG_TARGET_KQ / std::max<std::int64_t>(rp.cells.cal_pm, 1);
    }
    [[nodiscard]] std::array<float, 2> aspect(std::size_t c) const {
        const float ax = static_cast<float>(rp.cells.ax[c]);
        const float az = static_cast<float>(rp.cells.az[c]);
        const float l = std::sqrt(ax * ax + az * az);
        return l > 1e-3f ? std::array<float, 2>{ax / l, az / l} : std::array<float, 2>{1.0f, 0.0f};
    }
    // Snow held on the drawn ground (0 to 255): full to 20 deg, none from 35 deg,
    // as the ground's snow thins on the drawn steep (the coarse snow line knows only g).
    [[nodiscard]] int snow_hold(float X, float Z) const {
        // The world field at the target relief, k-free (T142); 8 m apart, as the field's own spacing.
        const float q = static_cast<float>(CRAG_TARGET_KQ) / static_cast<float>(rp.cells.cal_pm);
        const float hx = (world(X + 4.0f, Z) - world(X - 4.0f, Z)) * q;
        const float hz = (world(X, Z + 4.0f) - world(X, Z - 4.0f)) * q;
        const float t = std::sqrt(hx * hx + hz * hz) / 8.0f;  // tan of the slope at the target
        return static_cast<int>(std::lround(255.0f * std::clamp((0.70f - t) / (0.70f - 0.36f), 0.0f, 1.0f)));
    }
    [[nodiscard]] std::int64_t wfac(std::int64_t w) const { return std::min<std::int64_t>(1000, w * 1000 / CRAG_W_FULL); }
};

// One block: centre (X, Z), horizontal first axis xh (unit), up (unit), width
// w, depth d, exposure e and the share of the corners' ground spread its
// height takes. False when a corner leaves rock ground (w = 0).
bool block(const Ctx& c, float X, float Z, V3 xh, const V3& up, float w, float d, float e, float spread_share, int proto,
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
    p.cls = static_cast<std::uint8_t>(crag_proto_class(proto));
    const std::size_t cell = c.cell_at(X, Z);
    if (c.in.cells != nullptr) {
        if (!c.in.cells->rock_variant.empty()) {
            p.rock_id = c.in.cells->rock_variant[cell];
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
    return mix64(seed ^ CRAG_KEY ^ (static_cast<std::uint64_t>(kind) << 56) ^ (static_cast<std::uint64_t>(gx) << 28) ^
                 static_cast<std::uint64_t>(gz));
}

// The pieces of one square of a grid (kind 0 crags, 1 boulders, 2 small).
// Returns whether the square was accepted.
bool square(const Ctx& c, int kind, std::int64_t gx, std::int64_t gz, std::vector<CragPiece>& out) {
    const std::int64_t G = kind == 0 ? CRAG_GRID_MM : kind == 1 ? BOULDER_GRID_MM : SMALL_GRID_MM;
    const std::uint64_t h = square_hash(c.in.seed, kind, gx, gz);
    const float g = static_cast<float>(G) / 1000.0f;
    const float X = c.origin + static_cast<float>(gx) * g + g * (static_cast<float>(h & 0x3FF) + 0.5f) / 1024.0f;
    const float Z = c.origin + static_cast<float>(gz) * g + g * (static_cast<float>((h >> 10) & 0x3FF) + 0.5f) / 1024.0f;
    if (X >= c.origin + c.map_m || Z >= c.origin + c.map_m) {
        return false;
    }
    const std::size_t cell = c.cell_at(X, Z);
    if (c.rp.cells.rk.empty()) {
        return false;
    }
    if (c.rp.cells.rk[cell] <= 0 && (c.in.cells == nullptr || c.in.cells->rock.empty() || c.in.cells->rock[cell] == 0)) {
        return false;
    }
    // Snow-covered ground (the ground's snow wins from 128, V3D-04 4.4) shows few pieces.
    const bool snowy = c.in.cells != nullptr && !c.in.cells->snow_line.empty() &&
                       c.in.cells->snow_line[cell] * c.snow_hold(X, Z) / 255 >= 128;
    const bool ridge0 = kind == 0 && !snowy && c.ridge(X, Z);
    // Crags on rk; on ridges and summits also on the wider rock ground (domes of rock texture).
    const std::int64_t w = kind == 0 ? std::max(c.w(X, Z), ridge0 ? c.ground_w(X, Z) : 0) : c.ground_w(X, Z);
    const std::int64_t wmin = kind == 0 ? CRAG_W_MIN : kind == 1 ? BOULDER_W_MIN : SMALL_W_MIN;
    if (w < wmin) {
        return false;
    }
    const std::int64_t gd = c.gd_t(cell);
    std::int64_t p = 0;
    if (kind == 0) {
        p = gd >= CRAG_GD_STEEP ? CRAG_P_STEEP
            : gd >= CRAG_GD_MID ? CRAG_P_MID + (CRAG_P_STEEP - CRAG_P_MID) * (gd - CRAG_GD_MID) / (CRAG_GD_STEEP - CRAG_GD_MID) / 2
                                : CRAG_P_LOW;
        if (p < CRAG_P_STEEP && ridge0) {
            p = CRAG_P_RIDGE;  // ridges and summits break the skyline
        }
        p = p * c.in.density_pm / 1000;
    } else if (kind == 1) {
        const int xf = c.fine(X), zf = c.fine(Z);
        const RockParts parts = rock_at(c.rp, c.dp, xf, zf, field_mm(c.dp, xf, zf));
        const bool gully = parts.c0 < -9000 && parts.w_g >= 500;
        const bool bench = !parts.riser && parts.ls >= 400 && parts.w_st >= 500;
        p = (gully || bench) ? BOULDER_P_SITE : BOULDER_P_SLOPE;
        p = p * c.in.density_pm / 1000;
    } else {
        p = SMALL_P * c.in.small_density_pm / 1000;
    }
    p = p * c.wfac(w) / 1000;
    if (snowy && gd < CRAG_GD_STEEP) {
        p = p * SNOW_P_PM / 1000;
    }
    if (static_cast<std::int64_t>((h >> 20) & 0xFFFF) >= 65536 * p / 1000) {
        return false;
    }
    Draw r{h};
    const std::uint32_t key0 = static_cast<std::uint32_t>(h >> 32) & 0xFFFFFFF0u;
    const auto a = c.aspect(cell);
    const std::array<float, 2> t = {-a[1], a[0]};  // along the contour
    const V3 down{a[0], 0.0f, a[1]};
    if (kind == 0) {
        const bool ridge = ridge0;
        const float u = r.next();
        float W = 5.0f + 17.0f * u * u;
        if (ridge) {
            W *= 0.8f;
        }
        const float D = std::min(W * r.range(0.6f, 1.2f), 18.0f);
        // Exposure grows with the slope: low slabs on gentle ground, risers on steep.
        const float steep = std::clamp(static_cast<float>(gd - 60) / static_cast<float>(CRAG_GD_STEEP + 60 - 60), 0.25f, 1.0f);
        float e = D * r.range(0.15f, 0.5f) * steep;
        if (ridge) {
            e = 1.8f * e + 0.35f * W;
        }
        // The pieces lean between the bedding and the slope: plates whose tops
        // rise with the hill and whose fronts stand as risers (ref3).
        const V3 gn = c.ground_normal(X, Z);
        const V3 up = unit(add(c.bed, mul(gn, ridge ? 0.3f : r.range(0.6f, 1.4f))));
        const V3 xh = rot(t, static_cast<int>((h >> 56) % 9));
        const int first = CRAG_CLASS_FIRST[CRAG_LARGE];
        std::uint32_t idx = 0;
        block(c, X, Z, xh, up, W, D, e, 1.0f, first + r.pick(CRAG_CLASS_PROTOS[CRAG_LARGE]), key0 | idx++, out);
        const float roll = r.next();
        const int sides = roll < 0.3f ? 0 : roll < 0.75f ? 1 : 2;
        for (int s = 0; s < sides; ++s) {
            const float sign = (s == 0) == (r.next() < 0.5f) ? 1.0f : -1.0f;
            const float ws = W * r.range(0.45f, 0.85f);
            const float gap = r.range(0.15f, 0.6f);
            const float off = 0.5f * W + gap + 0.5f * ws;
            const float along = D * r.range(-0.25f, 0.25f);
            const float sx = X + sign * xh[0] * off + down[0] * along;
            const float sz = Z + sign * xh[2] * off + down[2] * along;
            block(c, sx, sz, rot({xh[0], xh[2]}, 2 + r.pick(5)), up, ws, D * r.range(0.6f, 1.0f), e * r.range(0.5f, 1.0f),
                  1.0f, first + r.pick(CRAG_CLASS_PROTOS[CRAG_LARGE]), key0 | idx++, out);
        }
        const int ups = r.pick(4);
        float back = 0.0f;
        for (int s = 0; s < ups; ++s) {
            back += D * r.range(0.55f, 0.85f);
            const float lat = W * r.range(-0.25f, 0.25f);
            const float sx = X - down[0] * back + xh[0] * lat;
            const float sz = Z - down[2] * back + xh[2] * lat;
            block(c, sx, sz, rot({xh[0], xh[2]}, 2 + r.pick(5)), up, W * r.range(0.55f, 0.9f), D * r.range(0.6f, 0.9f),
                  e * r.range(0.6f, 1.1f), 1.0f, first + r.pick(CRAG_CLASS_PROTOS[CRAG_LARGE]), key0 | idx++, out);
        }
        return idx > 0;
    }
    const V3 gn = c.ground_normal(X, Z);
    if (kind == 1) {
        const float u = r.next();
        const float S = 3.0f + 9.0f * u * u;
        const int n = 1 + r.pick(4);
        const int first = CRAG_CLASS_FIRST[CRAG_MEDIUM];
        std::uint32_t idx = 0;
        for (int k = 0; k < n; ++k) {
            const float s = k == 0 ? S : S * r.range(0.35f, 0.8f);
            float bx = X, bz = Z;
            if (k > 0) {
                const float ox = r.range(-1.0f, 1.0f), oz = r.range(-1.0f, 1.0f);
                const float l = std::max(0.2f, std::sqrt(ox * ox + oz * oz));
                const float dd = r.range(0.6f, 1.2f) * 0.5f * (S + s);
                bx += ox / l * dd;
                bz += oz / l * dd;
            }
            V3 xh = unit({r.range(-1.0f, 1.0f), 0.0f, r.range(-1.0f, 1.0f)});
            const V3 up = unit(add(add(mul(gn, 0.6f), V3{0.0f, 0.4f, 0.0f}), V3{r.range(-0.35f, 0.35f), 0.0f, r.range(-0.35f, 0.35f)}));
            block(c, bx, bz, xh, up, s * r.range(0.8f, 1.15f), s * r.range(0.6f, 1.0f), s * r.range(0.4f, 0.75f), 0.5f,
                  first + r.pick(CRAG_CLASS_PROTOS[CRAG_MEDIUM]), key0 | idx++, out);
        }
        return true;
    }
    const int n = 1 + r.pick(3);
    const int first = CRAG_CLASS_FIRST[CRAG_SMALL];
    std::uint32_t idx = 0;
    const V3 up = unit(add(gn, c.bed));
    for (int k = 0; k < n; ++k) {
        const float u = r.next();
        const float S = 0.5f + 2.5f * u * u;
        const float bx = X + r.range(-2.0f, 2.0f), bz = Z + r.range(-2.0f, 2.0f);
        const V3 xh = r.next() < 0.6f ? rot(t, r.pick(9)) : unit({r.range(-1.0f, 1.0f), 0.0f, r.range(-1.0f, 1.0f)});
        block(c, bx, bz, xh, up, S, S * r.range(0.5f, 1.0f), S * r.range(0.15f, 0.45f), 0.6f, first + r.pick(CRAG_CLASS_PROTOS[CRAG_SMALL]),
              key0 | idx++, out);
    }
    return true;
}

std::int64_t squares(const CragInputs& in, int kind) {
    const std::int64_t G = kind == 0 ? CRAG_GRID_MM : kind == 1 ? BOULDER_GRID_MM : SMALL_GRID_MM;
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
    if (!in.on() || in.rock->cells.rk.empty()) {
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
    const float g = static_cast<float>(SMALL_GRID_MM) / 1000.0f;
    const std::int64_t ns = squares(in, 2);
    const auto lo = [&](float v) { return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::floor((v - c.origin) / g)), 0, ns); };
    for (std::int64_t gz = lo(z0); gz < lo(z1); ++gz) {
        for (std::int64_t gx = lo(x0); gx < lo(x1); ++gx) {
            square(c, 2, gx, gz, out);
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
    for (int kind = 0; kind < 2; ++kind) {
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
        for (const auto& band : bands) {
            all.insert(all.end(), band.begin(), band.end());
        }
        // Accepted squares: distinct keys of index 0 (each accepted square gives its first piece index 0... count squares by key).
        std::uint64_t squares_accepted = 0;
        std::uint32_t last = 0xFFFFFFFFu;
        for (const auto& band : bands) {
            for (const CragPiece& p : band) {
                const std::uint32_t k = p.key & 0xFFFFFFF0u;
                if (k != last) {
                    ++squares_accepted;
                    last = k;
                }
            }
        }
        (kind == 0 ? set.crags : set.boulders) = squares_accepted;
    }
    // Counting sort by chunk (stable).
    set.chunks = (16 * set.n + CRAG_CHUNK_M - 1) / CRAG_CHUNK_M;
    const auto chunk_of = [&set](const CragPiece& p) {
        const int cx = std::clamp(static_cast<int>(std::floor((p.origin[0] - set.origin) / static_cast<float>(CRAG_CHUNK_M))), 0, set.chunks - 1);
        const int cz = std::clamp(static_cast<int>(std::floor((p.origin[2] - set.origin) / static_cast<float>(CRAG_CHUNK_M))), 0, set.chunks - 1);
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
    const float pad = 24.0f;  // the largest reach (W <= 22 m, D <= 18 m: 14.2 m) and margins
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

bool CragIndex::covers(float X, float Z, float margin) const noexcept {
    if (pieces_.empty()) {
        return false;
    }
    const int bx = static_cast<int>(std::floor((X - x0_) / INDEX_BIN));
    const int bz = static_cast<int>(std::floor((Z - z0_) / INDEX_BIN));
    for (int z = std::max(bz - 1, 0); z <= std::min(bz + 1, h_ - 1); ++z) {
        for (int x = std::max(bx - 1, 0); x <= std::min(bx + 1, w_ - 1); ++x) {
            const std::size_t k = static_cast<std::size_t>(z) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(x);
            for (std::uint32_t i = first_[k]; i < first_[k + 1]; ++i) {
                const CragPiece& p = pieces_[ids_[i]];
                const float dx = X - p.fx, dz = Z - p.fz;
                const float lim = reach(p) + margin;
                if (dx * dx + dz * dz <= lim * lim && crag_piece_covers(p, X, Z, margin)) {
                    return true;
                }
            }
        }
    }
    return false;
}

void crag_instance(const CragPiece& p, const std::array<std::array<float, 3>, 17>& tints, float* out) noexcept {
    const auto& b = p.basis;
    // Rows of [X Y Z | origin].
    for (int r = 0; r < 3; ++r) {
        const auto ri = static_cast<std::size_t>(r);
        out[4 * r + 0] = b[ri];
        out[4 * r + 1] = b[3 + ri];
        out[4 * r + 2] = b[6 + ri];
        out[4 * r + 3] = p.origin[ri];
    }
    const std::size_t id = std::min<std::size_t>(p.rock_id, 16);
    // A brightness of the piece's own: 0.86 to 1.1.
    const float k = 0.86f + 0.24f * static_cast<float>((p.key >> 8) & 0xFF) / 255.0f;
    out[12] = tints[id][0] * k;
    out[13] = tints[id][1] * k;
    out[14] = tints[id][2] * k;
    out[15] = static_cast<float>(p.snow) / 255.0f;
    out[16] = p.ground;
    out[17] = p.size;
    out[18] = 0.0f;
    out[19] = 0.0f;
}

CragCoverage crag_coverage(const CragInputs& in, const CragSet& set) {
    CragCoverage cov;
    if (!in.on() || set.n <= 0) {
        return cov;
    }
    const Ctx c(in);
    const int n = set.n;
    const CragIndex index(set, nullptr, 0, 0, n, n);
    for (int y = 0; y < 2 * n; ++y) {
        for (int x = 0; x < 2 * n; ++x) {
            const float X = c.origin + 8.0f * static_cast<float>(x) + 4.0f;
            const float Z = c.origin + 8.0f * static_cast<float>(y) + 4.0f;
            const std::size_t cell = c.cell_at(X, Z);
            if (c.rp.cells.rk[cell] < COVER_RK_MIN) {
                continue;
            }
            const std::int64_t gd = c.gd_t(cell);
            if (gd < CRAG_GD_MID || c.w(X, Z) <= 0) {
                continue;
            }
            const bool hit = index.covers(X, Z, 0.0f);
            if (gd >= CRAG_GD_STEEP) {
                ++cov.points;
                cov.covered += hit ? 1 : 0;
            } else {
                ++cov.mid_points;
                cov.mid_covered += hit ? 1 : 0;
            }
        }
    }
    return cov;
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
    char buf[256];
    std::snprintf(buf, sizeof buf, "rock: %llu crags, %llu boulder clusters; %llu large, %llu medium pieces, small near only; %d far tiles; placed in %.1f ms",
                  static_cast<unsigned long long>(s.crags), static_cast<unsigned long long>(s.boulders),
                  static_cast<unsigned long long>(s.by_class[CRAG_LARGE]), static_cast<unsigned long long>(s.by_class[CRAG_MEDIUM]),
                  far_tiles, s.place_ms);
    return buf;
}

std::string crag_coverage_text(const CragCoverage& c) {
    char buf[200];
    std::snprintf(buf, sizeof buf, "rock coverage: steep %lld permille of %llu points, 20 to 30 deg %lld permille of %llu points",
                  static_cast<long long>(c.steep_pm()), static_cast<unsigned long long>(c.points), static_cast<long long>(c.mid_pm()),
                  static_cast<unsigned long long>(c.mid_points));
    return buf;
}

}  // namespace unmapped::terrain
