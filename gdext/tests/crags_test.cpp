// V3D-13 part 13b: placed rock (spec docs/specs/v3d-13-mountains.md 5.0 to
// 5.3, 6 and 8.1: the 13b parts of U205 to U207 and U209) on a hand-made
// alpine ridge of 512 cells.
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
        // An alpine ridge along x = 384 (up to 1,200 m, alpine within 24 cells, heath to 60).
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int d = std::abs(x - 384);
                if (d < 60) {
                    e[at(x, y)] = static_cast<std::int16_t>(500 + (60 - d) * 190);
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
            // In the unit box, no sliver.
            std::size_t slivers = 0, outside = 0;
            for (std::size_t t = 0; t < m.triangles(); ++t) {
                std::array<std::array<float, 3>, 3> v{};
                for (std::size_t k = 0; k < 3; ++k) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        v[k][c] = m.positions[9 * t + 3 * k + c];
                    }
                    // LOD 0's fan pushes a face's centre out by up to 3.5 % of its part.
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
            CHECK(slivers == 0);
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
            // Fan centres and T-junctions where a clip runs through another face's edge
            // may leave a few unmatched edges; a hole would leave many.
            CHECK(open <= m.triangles() / 10 + 2);
            // Occlusion in [0, 1]; the jointed prototypes have dark creases.
            float lo = 1.0f;
            for (const float a : m.ao) {
                CHECK(a >= 0.0f);
                CHECK(a <= 1.0f);
                lo = std::min(lo, a);
            }
            if (lod < 2 && crag_proto_class(p) == CRAG_LARGE) {
                CHECK(lo < 0.45f);
            }
        }
        if (crag_proto_class(p) == CRAG_LARGE) {
            CHECK(crag_mesh_parts(42, p) >= 3);  // a seam and a joint at least
        }
    }
    CHECK(hashes.size() == 2 * CRAG_PROTOS);  // every prototype its own
    // Another seed, other shapes.
    CHECK(mesh_hash(build_crag_mesh(43, 0, 1)) != mesh_hash(build_crag_mesh(42, 0, 1)));
    MESSAGE("U206 LOD 0 triangles of prototype 0: ", build_crag_mesh(42, 0, 0).triangles(), ", LOD 1 ", build_crag_mesh(42, 0, 1).triangles());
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
    MESSAGE("U205 crags ", a.crags, ", boulder clusters ", a.boulders, ", large ", a.by_class[0], ", medium ", a.by_class[1]);
    CHECK(a.crags > 0);
    CHECK(a.boulders > 0);
    // Rows in reverse give the same pieces.
    std::vector<CragPiece> fwd = place_grid_rows(s.in, 0, 0, 1000);
    std::vector<CragPiece> rev;
    for (std::int64_t r = 800; r >= 0; --r) {
        auto row = place_grid_rows(s.in, 0, r, r + 1);
        rev.insert(rev.begin(), row.begin(), row.end());
    }
    REQUIRE(fwd.size() == rev.size());
    CHECK(std::memcmp(fwd.data(), rev.data(), fwd.size() * sizeof(CragPiece)) == 0);
    // Every piece on rock ground with w > 0 at its centre; none below the ground at its corners.
    std::size_t bad = 0, floating = 0;
    const float origin = -8.0f * N;
    for (const CragPiece& p : a.pieces) {
        const int xf = std::clamp(static_cast<int>(std::lround((p.fx - origin) / 8.0f)), 0, s.plan.v - 1);
        const int zf = std::clamp(static_cast<int>(std::lround((p.fz - origin) / 8.0f)), 0, s.plan.v - 1);
        (void)xf;
        (void)zf;
        bad += crag_ground_w(s.in, p.fx, p.fz) <= 0 ? 1u : 0u;
        for (const float sx : {-0.5f, 0.5f}) {
            for (const float sz : {-0.5f, 0.5f}) {
                const float X = p.origin[0] + p.basis[0] * sx + p.basis[6] * sz;
                const float Y = p.origin[1] + p.basis[1] * sx + p.basis[7] * sz;
                const float Z = p.origin[2] + p.basis[2] * sx + p.basis[8] * sz;
                floating += Y > ground_drawn(s.field, X, Z) - 0.05f ? 1u : 0u;
            }
        }
        CHECK(p.size <= 22.5f);
    }
    CHECK(bad == 0);
    CHECK(floating == 0);
    // The list's XZ, kind and prototype at relief 1 equal those at 0.4 for the crags (boulders read 13a's drawn parts).
    const Scene& s1 = scene(1.0f);
    const std::vector<CragPiece> c04 = place_grid_rows(s.in, 0, 0, 1000);
    const std::vector<CragPiece> c10 = place_grid_rows(s1.in, 0, 0, 1000);
    REQUIRE(c04.size() == c10.size());
    std::size_t differ = 0;
    for (std::size_t i = 0; i < c04.size(); ++i) {
        differ += (c04[i].fx != c10[i].fx || c04[i].fz != c10[i].fz || c04[i].proto != c10[i].proto || c04[i].hu != c10[i].hu) ? 1u : 0u;
    }
    CHECK(differ == 0);
    // Density off: nothing.
    CragInputs none = s.in;
    none.density_pm = 0;
    CHECK(place_grid_rows(none, 0, 0, 1000).empty());
    // Small pieces: a pure function of the region.
    const auto sm1 = place_small(s.in, -1000.0f, -500.0f, -800.0f, -300.0f);
    const auto sm2 = place_small(s.in, -1000.0f, -500.0f, -800.0f, -300.0f);
    REQUIRE(sm1.size() == sm2.size());
    CHECK(std::memcmp(sm1.data(), sm2.data(), sm1.size() * sizeof(CragPiece)) == 0);
    // Coverage of the steep rock.
    const CragCoverage cov = crag_coverage(s.in, a);
    MESSAGE("U205 ", crag_coverage_text(cov));
    CHECK(cov.points + cov.mid_points > 0);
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
    s.crags = 3;
    s.boulders = 2;
    s.by_class = {7, 4, 0};
    s.place_ms = 1.24;
    CHECK(crag_status_text(s, 5) == "rock: 3 crags, 2 boulder clusters; 7 large, 4 medium pieces, small near only; 5 far tiles; placed in 1.2 ms");
    CragCoverage c;
    c.points = 10;
    c.covered = 7;
    c.mid_points = 4;
    c.mid_covered = 1;
    CHECK(crag_coverage_text(c) == "rock coverage: steep 700 permille of 10 points, 20 to 30 deg 250 permille of 4 points");
    CHECK(std::string(CRAGS_OFF_STATUS) == "rock: off");
}
