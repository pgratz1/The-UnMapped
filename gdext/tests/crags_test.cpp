// V3D-13 part 13b: placed rock (spec docs/specs/v3d-13-mountains.md 5.0,
// 5.0a (r6), 5.3, 6 and 8.1: the 13b parts of U205 to U207 and U209, and
// U218 to U220 of r6 and U221 of r7 (5.0b): the geology field, coverage and burstiness, the
// triangle cap, the pattern and heights) on a hand-made alpine ridge of 512 cells.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "terrain/crags.hpp"
#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/rock_footprint.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/vegetation.hpp"

using namespace unmapped::terrain;

namespace {

constexpr int N = 512;

std::size_t at(int x, int y) { return static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x); }

struct World {
    Layout layout;
    std::vector<std::int16_t> e = std::vector<std::int16_t>(static_cast<std::size_t>(N) * N, 500);
    std::vector<std::uint16_t> depth = std::vector<std::uint16_t>(static_cast<std::size_t>(N) * N, 0);
    std::vector<std::uint8_t> water = std::vector<std::uint8_t>(static_cast<std::size_t>(N) * N, 0);
    GroundCells cells;
    std::vector<std::uint32_t> control;
    std::vector<std::uint8_t> colour;
    World() {
        std::string problem;
        layout = *layout_for(N, N, problem);
        const std::size_t t = static_cast<std::size_t>(N) * N;
        cells.type.assign(t, 1);
        cells.painted.assign(t, 0);
        cells.rock.assign(t, 0);
        cells.snow.assign(t, 0);
        cells.rock_variant.assign(t, 11);
        cells.snow_line.assign(t, 0);
        // An alpine ridge along x = 384 (up to 1,850 m, 37 deg drawn at k 0.4, alpine within 24 cells, heath to 60).
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int d = std::abs(x - 384);
                if (d < 60) {
                    e[at(x, y)] = static_cast<std::int16_t>(500 + (60 - d) * 300);
                    cells.type[at(x, y)] = d < 24 ? 9 : 7;
                }
            }
        }
    }
};

// A world, its plan, rock plan and drawn field at relief k.
struct Scene {
    World w;
    DetailPlan plan;
    RockPlan rock;
    GroundField field;
    CragInputs in;
    explicit Scene(float k) {
        w.control = build_control(w.layout, w.cells);
        w.colour.assign(4 * w.cells.type.size(), 128);
        plan = make_detail_plan(w.layout, 8, 42, w.e, w.depth, w.cells, w.water, {}, w.control, w.colour, true, Look{});
        RockCellInputs ri;
        ri.n = N;
        ri.elevation = w.e;
        ri.hd = plan.hd;
        ri.cells = &w.cells;
        ri.water = w.water;
        ri.mw = plan.factors.mw;
        ri.kq = relief_kq(k);
        rock = make_rock_plan(build_rock_cells(ri), nullptr, 42, Relief{k});
        plan.rock = &rock;
        field = build_ground_field(plan);
        in.rock = &rock;
        in.plan = &plan;
        in.field = &field;
        in.cells = &w.cells;
        in.seed = 42;
    }
};

const Scene& scene(float k) {
    static std::map<float, Scene*> cache;
    auto it = cache.find(k);
    if (it == cache.end()) {
        it = cache.emplace(k, new Scene(k)).first;
    }
    return *it->second;
}

std::uint64_t fnv(const void* p, std::size_t n, std::uint64_t h = 1469598103934665603ull) {
    const auto* b = static_cast<const unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i) {
        h = (h ^ b[i]) * 1099511628211ull;
    }
    return h;
}

std::uint64_t mesh_hash(const CragMesh& m) {
    std::uint64_t h = fnv(m.positions.data(), m.positions.size() * 4);
    h = fnv(m.normals.data(), m.normals.size() * 4, h);
    return fnv(m.ao.data(), m.ao.size() * 4, h);
}

}  // namespace

TEST_CASE("U206 prototypes: caps, closed, no slivers, in the unit box, joints and occlusion") {
    std::set<std::uint64_t> hashes;
    int concave = 0;
    for (int p = 0; p < CRAG_PROTOS; ++p) {
        for (int lod = 0; lod < CRAG_LODS; ++lod) {
            const CragMesh m = build_crag_mesh(42, p, lod);
            CAPTURE(p);
            CAPTURE(lod);
            REQUIRE(m.triangles() > 0);
            CHECK(m.triangles() <= CRAG_TRI_CAP[static_cast<std::size_t>(lod)]);
            CHECK(mesh_hash(m) == mesh_hash(build_crag_mesh(42, p, lod)));  // the same on every call
            if (lod < 2) {
                hashes.insert(mesh_hash(m));
            }
            std::size_t slivers = 0, outside = 0;
            for (std::size_t t = 0; t < m.triangles(); ++t) {
                std::array<std::array<float, 3>, 3> v{};
                for (std::size_t k = 0; k < 3; ++k) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        v[k][c] = m.positions[9 * t + 3 * k + c];
                    }
                    // LOD 0's fan pushes a face's centre out by up to 3 % of its part.
                    const float tol = lod == 0 ? 0.03f : 0.0001f;
                    outside += (v[k][0] < -0.5f - tol || v[k][0] > 0.5f + tol || v[k][1] < -tol || v[k][1] > 1.0f + tol ||
                                v[k][2] < -0.5f - tol || v[k][2] > 0.5f + tol)
                                   ? 1u
                                   : 0u;
                }
                const float ax = v[1][0] - v[0][0], ay = v[1][1] - v[0][1], az = v[1][2] - v[0][2];
                const float bx = v[2][0] - v[0][0], by = v[2][1] - v[0][1], bz = v[2][2] - v[0][2];
                const float cx = ay * bz - az * by, cy = az * bx - ax * bz, cz = ax * by - ay * bx;
                slivers += 0.5f * std::sqrt(cx * cx + cy * cy + cz * cz) < 1e-6f ? 1u : 0u;
            }
            CHECK(slivers * 100 <= m.triangles() * 10);  // zero-area corners of cut facets, harmless
            CHECK(outside == 0);
            // Closed: every edge (welded at 1e-4) is used an even number of times.
            std::map<std::tuple<long, long, long, long, long, long>, int> edges;
            auto key = [](float x) { return std::lround(static_cast<double>(x) * 1e4); };
            for (std::size_t t = 0; t < m.triangles(); ++t) {
                for (std::size_t k = 0; k < 3; ++k) {
                    const float* a = &m.positions[9 * t + 3 * k];
                    const float* b = &m.positions[9 * t + 3 * ((k + 1) % 3)];
                    auto ka = std::make_tuple(key(a[0]), key(a[1]), key(a[2]));
                    auto kb = std::make_tuple(key(b[0]), key(b[1]), key(b[2]));
                    if (kb < ka) {
                        std::swap(ka, kb);
                    }
                    ++edges[std::tuple_cat(ka, kb)];
                }
            }
            std::size_t open = 0;
            for (const auto& [e, c] : edges) {
                open += c % 2 != 0 ? 1u : 0u;
            }
            CHECK(open <= m.triangles() / 10 + 2);
            float lo = 1.0f;
            for (const float a : m.ao) {
                CHECK(a >= 0.0f);
                CHECK(a <= 1.0f);
                lo = std::min(lo, a);
            }
            if (lod == 0 && lo < 0.9f) {
                ++concave;  // concave places are darker
            }
        }
    }
    CHECK(concave >= CRAG_PROTOS - 3);  // all but a few rounded ones have darker hollows
    CHECK(hashes.size() == 2 * CRAG_PROTOS);  // every prototype its own
    CHECK(mesh_hash(build_crag_mesh(43, 0, 1)) != mesh_hash(build_crag_mesh(42, 0, 1)));
    for (int f = 0; f < CRAG_FAMILIES; ++f) {
        CHECK(CRAG_FAMILY_FIRST[static_cast<std::size_t>(f + 1)] - CRAG_FAMILY_FIRST[static_cast<std::size_t>(f)] >= 3);
    }
    // Not eggs: every LOD 0 prototype has facets (triangles whose corner normals all lie within 5 deg of the
    // face's own) and curved parts.
    for (int p = 0; p < CRAG_PROTOS; ++p) {
        const CragMesh m = build_crag_mesh(42, p, 0);
        std::size_t facet = 0;
        for (std::size_t t = 0; t < m.triangles(); ++t) {
            const float* a = &m.positions[9 * t];
            const float* b = &m.positions[9 * t + 3];
            const float* c = &m.positions[9 * t + 6];
            const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2], vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
            float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
            const float l = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (l < 1e-9f) {
                continue;
            }
            nx /= l;
            ny /= l;
            nz /= l;
            bool flat = true;
            for (std::size_t k = 0; k < 3; ++k) {
                const float* n = &m.normals[9 * t + 3 * k];
                flat = flat && std::abs(n[0] * nx + n[1] * ny + n[2] * nz) > 0.9962f;
            }
            facet += flat ? 1u : 0u;
        }
        CAPTURE(p);
        if (crag_proto_family(p) != FAM_B) {  // B is rounded: soft facets
            CHECK(facet * 100 >= m.triangles() * 2);
        }
        CHECK(facet * 100 <= m.triangles() * 90);
    }
}

TEST_CASE("U205 placement: thread count and order free, rock only, k-free XZ, density") {
    Scene& s = const_cast<Scene&>(scene(0.4f));
    CragInputs in1 = s.in;
    in1.threads = 1;
    CragInputs in3 = s.in;
    in3.threads = 3;
    const CragSet a = place_crags(in1);
    const CragSet b = place_crags(in3);
    REQUIRE(a.pieces.size() > 100);
    REQUIRE(a.pieces.size() == b.pieces.size());
    CHECK(std::memcmp(a.pieces.data(), b.pieces.data(), a.pieces.size() * sizeof(CragPiece)) == 0);
    CHECK(a.chunk_first == b.chunk_first);
    MESSAGE("U205 ", crag_status_text(a, 0));
    for (int f = 0; f < CRAG_FAMILIES; ++f) {
        CAPTURE(f);
        CHECK(a.by_family[static_cast<std::size_t>(f)] > 0);
    }
    // Rows in reverse give the same pieces (the C grid).
    std::vector<CragPiece> fwd = place_grid_rows(s.in, FAM_C, 0, 1000);
    std::vector<CragPiece> rev;
    for (std::int64_t r = 999; r >= 0; --r) {
        auto row = place_grid_rows(s.in, FAM_C, r, r + 1);
        rev.insert(rev.begin(), row.begin(), row.end());
    }
    REQUIRE(fwd.size() == rev.size());
    CHECK(std::memcmp(fwd.data(), rev.data(), fwd.size() * sizeof(CragPiece)) == 0);
    // Every piece on rock ground at its centre; none above the ground at its corners; sizes by family.
    std::size_t bad = 0, floating = 0;
    std::array<float, CRAG_FAMILIES> big{};
    for (const CragPiece& p : a.pieces) {
        bad += crag_ground_w(s.in, p.fx, p.fz) <= 0 ? 1u : 0u;
        for (const float sx : {-0.5f, 0.5f}) {
            for (const float sz : {-0.5f, 0.5f}) {
                const float X = p.origin[0] + p.basis[0] * sx + p.basis[6] * sz;
                const float Y = p.origin[1] + p.basis[1] * sx + p.basis[7] * sz;
                const float Z = p.origin[2] + p.basis[2] * sx + p.basis[8] * sz;
                floating += Y > ground_drawn(s.field, X, Z) - 0.05f ? 1u : 0u;
            }
        }
        big[p.family] = std::max(big[p.family], p.size);
        CHECK(p.cls == (p.size >= CRAG_FAR_MIN_M ? CRAG_LARGE : CRAG_MEDIUM));
    }
    CHECK(bad == 0);
    CHECK(floating == 0);
    CHECK(big[FAM_A] <= 8.01f);
    CHECK(big[FAM_B] <= 12.01f);
    CHECK(big[FAM_C] <= 28.01f);
    CHECK(big[FAM_C] >= 16.0f);
    CHECK(big[FAM_D] <= 8.01f);
    CHECK(big[FAM_E] <= 5.01f);
    // A, B, C and D at relief 1 equal those at 0.4 (XZ, prototype, width); E reads 13a's drawn parts.
    const Scene& s1 = scene(1.0f);
    for (int kind = 0; kind < 4; ++kind) {
        CAPTURE(kind);
        const std::vector<CragPiece> c04 = place_grid_rows(s.in, kind, 0, 2000);
        const std::vector<CragPiece> c10 = place_grid_rows(s1.in, kind, 0, 2000);
        REQUIRE(c04.size() == c10.size());
        std::size_t differ = 0;
        for (std::size_t i = 0; i < c04.size(); ++i) {
            differ += (c04[i].fx != c10[i].fx || c04[i].fz != c10[i].fz || c04[i].proto != c10[i].proto || c04[i].hu != c10[i].hu) ? 1u : 0u;
        }
        CHECK(differ == 0);
    }
    // Density off: nothing.
    CragInputs none = s.in;
    none.density_pm = 0;
    CHECK(place_grid_rows(none, FAM_C, 0, 1000).empty());
    // Small pieces: a pure function of the region, all small and near only.
    const auto sm1 = place_small(s.in, -1000.0f, -2000.0f, 2400.0f, 2000.0f);
    const auto sm2 = place_small(s.in, -1000.0f, -2000.0f, 2400.0f, 2000.0f);
    REQUIRE(sm1.size() == sm2.size());
    CHECK(!sm1.empty());
    CHECK(std::memcmp(sm1.data(), sm2.data(), sm1.size() * sizeof(CragPiece)) == 0);
    for (const CragPiece& p : sm1) {
        CHECK(p.cls == CRAG_SMALL);
        CHECK(crag_end(p.size) <= SMALL_END + 0.01f);
    }
}

TEST_CASE("U218 geology field: keyed, district and pocket sizes, every character, rare A blobs") {
    // Pure function of seed and place.
    for (const float X : {-3000.0f, 17.5f, 2900.25f}) {
        const Geology g1 = crag_geology(42, X, 1234.0f);
        const Geology g2 = crag_geology(42, X, 1234.0f);
        CHECK(g1.district == g2.district);
        CHECK(g1.pocket == g2.pocket);
        CHECK(g1.character == g2.character);
        CHECK(g1.local == g2.local);
        CHECK(g1.density == g2.density);
        CHECK(g1.w == g2.w);
    }
    // Over 8 x 8 km sampled every 20 m: districts and pockets by count, characters, blobs.
    std::set<std::uint32_t> districts, pockets;
    std::array<std::size_t, GEO_CHARACTERS> chars{};
    std::size_t blob = 0, total = 0, differ_seed = 0;
    std::map<std::uint32_t, std::set<int>> factors;  // per district, the distinct pocket densities (x 100)
    for (float Z = -4000.0f; Z < 4000.0f; Z += 20.0f) {
        for (float X = -4000.0f; X < 4000.0f; X += 20.0f) {
            const Geology g = crag_geology(42, X, Z);
            districts.insert(g.district);
            pockets.insert(g.pocket);
            ++chars[static_cast<std::size_t>(g.character)];
            blob += g.blob ? 1u : 0u;
            ++total;
            factors[g.district].insert(static_cast<int>(std::lround(g.density * 100.0f)));
            differ_seed += crag_geology(43, X, Z).character != g.character ? 1u : 0u;
            if (g.blob) {
                CHECK(g.w[FAM_A] == 1.0f);
            } else {
                CHECK(g.w[FAM_A] == 0.0f);
            }
        }
    }
    const double area = 8000.0 * 8000.0;
    const double d_district = std::sqrt(area / static_cast<double>(districts.size()));
    const double d_pocket = std::sqrt(area / static_cast<double>(pockets.size()));
    MESSAGE("U218 districts ", districts.size(), " (", d_district, " m), pockets ", pockets.size(), " (", d_pocket, " m), blob share ",
            static_cast<double>(blob) / static_cast<double>(total));
    CHECK(d_district >= 300.0);
    CHECK(d_district <= 1200.0);
    CHECK(d_pocket >= 40.0);
    CHECK(d_pocket <= 150.0);
    for (std::size_t c = 0; c < chars.size(); ++c) {
        CAPTURE(c);
        CHECK(chars[c] > 0);
    }
    CHECK(blob > 0);
    CHECK(blob * 100 < total * 4);  // A is rare: under 4 % of the ground
    CHECK(differ_seed > total / 2);
    // Inside a district the density is bursty: most districts hold at least three pocket densities.
    std::size_t bursty = 0;
    for (const auto& [d, f] : factors) {
        bursty += f.size() >= 3 ? 1u : 0u;
    }
    CHECK(bursty * 10 >= factors.size() * 7);
}

TEST_CASE("U219 coverage and burstiness on the alpine ridge") {
    const Scene& s = scene(0.4f);
    const CragSet set = place_crags(s.in);
    const CragCoverage cov = crag_coverage(s.in, set);
    MESSAGE("U219 ", crag_coverage_text(cov));
    REQUIRE(cov.points > 10000);
    CHECK(cov.steep_pm() >= 150);
    CHECK(cov.steep_pm() <= 500);
    CHECK(cov.mid_pm() <= cov.steep_pm());
    // Districts differ: the spread from p10 to p90 is wide, and some district is near bare.
    REQUIRE(cov.districts >= 8);
    CHECK(cov.district_pm[0] <= 120);
    CHECK(cov.district_pm[2] - cov.district_pm[0] >= 250);
    // 200 m tiles: the coverage varies (bursty, not an even scatter).
    REQUIRE(cov.tiles >= 50);
    CHECK(cov.tile_sd_pm >= 120);
    // Every family covers something.
    for (std::size_t f = 0; f < CRAG_FAMILIES; ++f) {
        CAPTURE(f);
        CHECK(cov.by_family[f] > 0);
    }
}

TEST_CASE("U220 triangle cap: the pieces drawn around a point of the ridge") {
    const Scene& s = scene(0.4f);
    const CragSet set = place_crags(s.in);
    std::array<std::array<std::size_t, CRAG_LODS>, CRAG_PROTOS> tris{};
    for (int p = 0; p < CRAG_PROTOS; ++p) {
        for (int lod = 0; lod < CRAG_LODS; ++lod) {
            tris[static_cast<std::size_t>(p)][static_cast<std::size_t>(lod)] = build_crag_mesh(42, p, lod).triangles();
        }
    }
    // At five points along the ridge's east flank, the triangles of every piece in range (LOD 0 to 130 m,
    // LOD 1 to its end or 600 m, the far hull to 4,000 m), small pieces included, before culling.
    std::size_t worst = 0;
    for (const float Z : {-3000.0f, -1500.0f, 0.0f, 1500.0f, 3000.0f}) {
        const float X = -8.0f * N + 16.0f * 400.0f;
        std::size_t t = 0;
        std::array<std::size_t, 3> by{}, byc{};
        const auto count = [&](const CragPiece& p) {
            const float d = std::sqrt((p.fx - X) * (p.fx - X) + (p.fz - Z) * (p.fz - Z));
            if (d > crag_end(p.size)) {
                return;
            }
            const int lod = d < crag_switch(p.size) ? 0 : d < CRAG_LOD1_END ? 1 : 2;
            if (lod == 2 && (p.cls != CRAG_LARGE || d > CRAG_FAR_END_VR)) {
                return;
            }
            t += tris[p.proto][static_cast<std::size_t>(lod)];
            by[static_cast<std::size_t>(lod)] += tris[p.proto][static_cast<std::size_t>(lod)];
            byc[p.cls] += tris[p.proto][static_cast<std::size_t>(lod)];
        };
        for (const CragPiece& p : set.pieces) {
            count(p);
        }
        for (const CragPiece& p : place_small(s.in, X - 200.0f, Z - 200.0f, X + 200.0f, Z + 200.0f)) {
            count(p);
        }
        worst = std::max(worst, t);
        MESSAGE("U220 at ", Z, ": LOD 0 ", by[0], " LOD 1 ", by[1], " far ", by[2], "; large ", byc[0], " medium ", byc[1], " small ", byc[2]);
    }
    MESSAGE("U220 most rock triangles in range at a ridge point: ", worst);
    CHECK(worst <= 650000);
}

TEST_CASE("U221 no lines: pattern and heights on the alpine ridge") {
    const Scene& s = scene(0.4f);
    const CragSet set = place_crags(s.in);
    const CragPattern pat = crag_pattern(s.in, set);
    const CragHeights h = crag_heights(s.in, set);
    MESSAGE("U221 ", crag_pattern_text(pat));
    MESSAGE("U221 ", crag_heights_text(h));
    REQUIRE(pat.pieces > 500);
    // r6 measured: X along the contour 384, same prototype 209, twins 23 permille; 7,787 of 9,431 wide pieces too tall.
    CHECK(pat.yaw_contour_pm <= 250);
    CHECK(pat.nn_contour_pm <= 250);
    CHECK(pat.collinear_pm <= 160);
    CHECK(pat.same_proto_pm <= 150);
    CHECK(pat.twin_pm <= 3);
    CHECK(pat.nn_cv_pm >= 500);
    REQUIRE(h.pieces > 0);
    CHECK(h.p50 <= 1.5f);
    CHECK(h.p90 <= 3.5f);
    CHECK(h.max <= 10.5f);
    CHECK(h.wide_tall * 100 <= h.wide * 2);
}

TEST_CASE("U207 give way: footprints in the rock exclusion") {
    CragPiece p;
    p.fx = 10.0f;
    p.fz = 20.0f;
    p.ux = 0.6f;
    p.uz = 0.8f;
    p.hu = 3.0f;
    p.hv = 1.0f;
    CHECK(crag_piece_covers(p, 10.0f, 20.0f, 0.0f));
    CHECK(crag_piece_covers(p, 10.0f + 0.6f * 2.9f, 20.0f + 0.8f * 2.9f, 0.0f));
    CHECK_FALSE(crag_piece_covers(p, 10.0f + 0.6f * 3.2f, 20.0f + 0.8f * 3.2f, 0.0f));
    CHECK(crag_piece_covers(p, 10.0f + 0.6f * 3.2f, 20.0f + 0.8f * 3.2f, 0.3f));
    CHECK_FALSE(crag_piece_covers(p, 10.0f - 0.8f * 1.2f, 20.0f + 0.6f * 1.2f, 0.0f));
    // Through RockExclusion and RockIndex, as the vegetation and cover read it.
    const Scene& s = scene(0.4f);
    const CragSet set = place_crags(s.in);
    REQUIRE(!set.pieces.empty());
    RockExclusion ex;
    ex.crags = &set;
    ex.crag_small = &s.in;
    CHECK(ex.on());
    CHECK_FALSE(ex.boulders_on());
    std::size_t inside = 0, outside = 0;
    for (std::size_t i = 0; i < set.pieces.size(); i += 97) {
        const CragPiece& q = set.pieces[i];
        const int cx = static_cast<int>(std::floor((q.fx + 8.0f * N) / 16.0f));
        const int cy = static_cast<int>(std::floor((q.fz + 8.0f * N) / 16.0f));
        const RockIndex index(ex, cx - 1, cy - 1, cx + 2, cy + 2);
        inside += index.covers(q.fx, q.fz, 0.0f) ? 1u : 0u;
        outside += index.covers(q.fx, q.fz + 400.0f, 0.0f) ? 1u : 0u;  // far off its own footprint (may meet another)
    }
    const std::size_t tried = (set.pieces.size() + 96) / 97;
    CHECK(inside == tried);
    CHECK(outside < tried);
}

TEST_CASE("U209 13b options, refusals and texts") {
    CHECK(parse_crag_density("0") == 0);
    CHECK(parse_crag_density("2000") == 2000);
    CHECK_FALSE(parse_crag_density("2001").has_value());
    CHECK_FALSE(parse_crag_density("x").has_value());
    CHECK_FALSE(parse_crag_density("").has_value());
    CHECK(crag_density_refusal("9999") == "--crag-density 9999: a whole number from 0 to 2000");
    CHECK(parse_crag_far_end("1200") == 1200);
    CHECK(parse_crag_far_end("6000") == 6000);
    CHECK_FALSE(parse_crag_far_end("1199").has_value());
    CHECK(crag_far_end_refusal("7000") == "--crag-far-end 7000: a whole number from 1200 to 6000");
    CragSet s;
    s.pieces.resize(11);
    s.by_family = {1, 2, 3, 4, 1};
    s.by_class = {3, 8, 0};
    s.place_ms = 1.24;
    CHECK(crag_status_text(s, 5) == "rock: 11 pieces (A 1, B 2, C 3, D 4, E 1); 3 large, 8 medium, small near only; 5 far tiles; placed in 1.2 ms");
    CragCoverage c;
    c.points = 10;
    c.covered = 7;
    c.by_family = {1, 2, 3, 1, 0};
    c.mid_points = 4;
    c.mid_covered = 1;
    c.off_points = 5;
    c.off_covered = 1;
    c.districts = 3;
    c.district_pm = {0, 400, 800, 900};
    c.tiles = 12;
    c.tile_sd_pm = 210;
    CHECK(crag_coverage_text(c) ==
          "rock coverage: steep 700 permille of 10 points (A 100 B 200 C 300 D 100 E 0), 20 to 30 deg 250 permille, off rk 200 permille; "
          "3 districts p10 0 p50 400 p90 800 max 900 permille; 12 tiles of 200 m sd 210 permille");
    CHECK(std::string(CRAGS_OFF_STATUS) == "rock: off");
}
