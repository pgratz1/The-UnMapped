// Spec V3D-08 12.1: U81 to U86 and U90, ground cover (cover.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string>
#include <vector>

#include "terrain/bog.hpp"
#include "terrain/cover.hpp"
#include "terrain/detail.hpp"
#include "terrain/vegetation.hpp"

using namespace unmapped::terrain;

namespace {

constexpr int N = 512;

std::size_t at(int x, int y) { return static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x); }

struct Fixture {
    Layout layout;
    std::vector<std::int16_t> e;
    std::vector<std::uint16_t> depth;
    std::vector<std::uint8_t> water;
    GroundCells cells;
    std::vector<std::uint32_t> control;
    std::vector<std::uint8_t> colour;
    DetailPlan plan;
    GroundField field;
    CoverInputs in;
    std::vector<std::uint32_t> fine_control;

    explicit Fixture(std::uint64_t seed) {
        std::string problem;
        layout = *layout_for(N, N, problem);
        const std::size_t t = static_cast<std::size_t>(N) * N;
        e.assign(t, 500);
        depth.assign(t, 0);
        water.assign(t, 0);
        cells.type.assign(t, 1);
        cells.painted.assign(t, 0);
        cells.rock.assign(t, 0);
        cells.snow.assign(t, 0);
        cells.rock_variant.assign(t, 11);
        cells.snow_line.assign(t, 0);
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int d = std::abs(x - 384);
                cells.type[at(x, y)] = static_cast<std::uint8_t>(1 + (x / 32) % 10);
                if (d < 60) {
                    e[at(x, y)] = static_cast<std::int16_t>(500 + (60 - d) * 190);
                    cells.type[at(x, y)] = d < 24 ? 9 : 7;
                    cells.rock[at(x, y)] = d < 24 ? 255 : 0;
                    cells.rock_variant[at(x, y)] = d < 24 ? 15 : 16;  // headset feedback 5 (T): stones read it
                }
                if (y < 20) {
                    water[at(x, y)] = 3;
                    e[at(x, y)] = -100;
                    cells.type[at(x, y)] = 14;
                }
                if (x == 100) {
                    cells.painted[at(x, y)] = 4;
                }
            }
        }
        control = build_control(layout, cells);
        colour.assign(4 * t, 128);
        plan = make_detail_plan(layout, 4, seed, e, depth, cells, water, std::vector<PadPlace>{{200, 300, 64}}, control, colour,
                                true, Look{});
        const DetailBuffers b = build_detail_buffers(plan, 4, true);
        field.layout = fine_layout(layout, 4);
        field.heights = b.heights;
        field.f = 4;
        fine_control = b.control;
        in.layout = &layout;
        in.elevation = e;
        in.water = water;
        in.cells = &cells;
        in.field = &field;
        in.control = fine_control;
        in.plan = &plan;
        in.seed = seed;
    }
};

// The test's own copy of 4.3 for one tile.
std::array<std::vector<CoverInstance>, COVER_KIND_COUNT> own_tile(const CoverInputs& in, int u, int v) {
    std::array<std::vector<CoverInstance>, COVER_KIND_COUNT> out;
    const float lo = -8.0f * N;
    const float Xc = 2.0f * static_cast<float>(u) + 1.0f + lo;
    const float Zc = 2.0f * static_cast<float>(v) + 1.0f + lo;
    const CoverGround g = cover_ground_at(in, static_cast<double>(Xc), static_cast<double>(Zc));
    const std::uint64_t gkey = mix64(in.seed ^ 0x7633642D67636F76ull);
    const std::uint64_t ht = mix64(gkey ^ ((static_cast<std::uint64_t>(u) << 32) | static_cast<std::uint64_t>(v)));
    // Second tuning round: the grasses' seeded patches (own copy of the maps).
    const int patch = cover_patch(in.seed, Xc, Zc);
    int pd = 0;
    if (patch >= 650) {
        pd = 1300 + (patch - 650) * 1300 / 350;
    } else if (patch >= 350) {
        pd = 600 + (patch - 350) * 700 / 300;
    } else if (patch >= 150) {
        pd = (patch - 150) * 600 / 200;
    }
    const int ph = 600 + patch * 1000 / 1000;
    for (std::uint64_t j = 0; j < 6; ++j) {
        std::uint32_t ej = cover_expected(g, static_cast<int>(j), in.density_pm);
        if (j <= 1) {
            ej = static_cast<std::uint32_t>(static_cast<std::uint64_t>(ej) * static_cast<std::uint64_t>(pd) / 1000u);
        }
        const std::uint64_t hc = mix64(ht + 64 * j);
        const std::uint32_t count = (ej >> 8) + ((hc & 0xFF) < (ej & 0xFF) ? 1u : 0u);
        for (std::uint64_t k = 0; k < count; ++k) {
            const std::uint64_t h = mix64(ht + 64 * j + 1 + k);
            const float jx = static_cast<float>(2 * (mix64(h ^ 0x6A09E667F3BCC909ull) >> 57) + 1) / 128.0f - 1.0f;
            const float jz = static_cast<float>(2 * (mix64(h ^ 0xBB67AE8584CAA73Bull) >> 57) + 1) / 128.0f - 1.0f;
            CoverInstance c;
            c.x = Xc + jx;
            c.z = Zc + jz;
            if (c.x < lo || c.x > 8.0f * N - 16.0f || c.z < lo || c.z > 8.0f * N - 16.0f) {
                continue;
            }
            c.yaw1024 = static_cast<std::uint16_t>((h >> 20) & 0x3FF);
            const auto sz = COVER_SIZE[j];
            c.scale_pm = static_cast<std::uint16_t>(static_cast<std::uint64_t>(sz.min_pm) +
                                                    (static_cast<std::uint64_t>(sz.max_pm - sz.min_pm) * ((h >> 30) & 0x3FF) + 511) / 1023);
            if (j <= 1) {
                c.scale_pm = static_cast<std::uint16_t>(static_cast<std::uint32_t>(c.scale_pm) * static_cast<std::uint32_t>(ph) / 1000u);
            }
            c.tint = static_cast<std::uint8_t>((h >> 40) & 0xFF);
            c.fade = static_cast<std::uint8_t>((h >> 48) & 0xFF);
            c.ground = g.base;
            c.y = ground_height(*in.field, c.x, c.z) - 0.05f;
            if (j == 5) {
                // Headset feedback 5 (T): a stone on the lowest of five
                // ground points 0.14 m x scale apart, sunk 3.5 cm x scale;
                // tinted by its cell's rock.
                const float sc = static_cast<float>(c.scale_pm) / 1000.0f;
                const float r = 0.14f * sc;
                float lowest = ground_height(*in.field, c.x, c.z);
                for (const auto& o : {std::array<float, 2>{r, 0.0f}, {-r, 0.0f}, {0.0f, r}, {0.0f, -r}}) {
                    lowest = std::min(lowest, ground_height(*in.field, c.x + o[0], c.z + o[1]));
                }
                c.y = lowest - 0.035f * sc;
                c.rock = g.rock;
            }
            out[j].push_back(c);
        }
    }
    return out;
}

bool same(const CoverInstance& a, const CoverInstance& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.yaw1024 == b.yaw1024 && a.scale_pm == b.scale_pm && a.tint == b.tint &&
           a.fade == b.fade && a.ground == b.ground && a.rock == b.rock;
}

}  // namespace

TEST_CASE("U81 cover_expected") {
    CoverGround g;
    g.base = 1;
    g.land = true;
    CHECK(cover_expected(g, 0, 1000) == 2560);  // second tuning round (1536 before)
    CHECK(cover_expected(g, 5, 1000) == 26);
    CHECK(cover_expected(g, 0, 500) == 1280);
    g.slope_cm = 47;  // 25 degrees
    CHECK(cover_expected(g, 0, 1000) == 2560);
    g.slope_cm = 84;  // 40 degrees
    CHECK(cover_expected(g, 0, 1000) == 0);
    g.slope_cm = 0;
    g.overlay = 12;
    g.blend = 128;
    CHECK(cover_expected(g, 0, 1000) == 0);
    g.blend = 127;
    CHECK(cover_expected(g, 0, 1000) == 2560u * ((255 - 127) * 1000 / 255) / 1000);
    g.overlay = 11;
    g.blend = 255;
    CHECK(cover_expected(g, 0, 1000) == 0);
    CHECK(cover_expected(g, 5, 1000) == 26);  // stones excepted on rock
    g.overlay = 0;
    g.blend = 0;
    g.R = 1000;
    CHECK(cover_expected(g, 0, 1000) == 1280);
    CHECK(cover_expected(g, 5, 1000) == 78);
    g.R = 0;
    g.calm = 1000;
    CHECK(cover_expected(g, 0, 1000) == 0);
    g.calm = 0;
    g.painted = 1;
    CHECK(cover_expected(g, 0, 1000) == 0);
    g.painted = 0;
    g.water = 1;
    CHECK(cover_expected(g, 0, 1000) == 0);
    g.water = 0;
    g.land = false;
    CHECK(cover_expected(g, 0, 1000) == 0);
    g.land = true;
    for (int id : {0, 11, 12, 13, 14, 15, 16}) {
        g.base = static_cast<std::uint8_t>(id);
        for (int k = 0; k < COVER_KIND_COUNT; ++k) {
            CHECK(cover_expected(g, k, 1000) == 0);
        }
    }
}

TEST_CASE("U82 U84 cover_candidates against the test's own copy, and by rectangle") {
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{42}}) {
        const Fixture f(seed);
        // 64 tiles: cell (40, 70)'s first four rows of 16.
        const auto got = cover_candidates(f.in, 40, 70);
        std::array<std::vector<CoverInstance>, COVER_KIND_COUNT> want;
        for (int v = 70 * 16; v < 70 * 16 + 16; ++v) {
            for (int u = 40 * 16; u < 40 * 16 + 16; ++u) {
                const auto t = own_tile(f.in, u, v);
                for (std::size_t k = 0; k < t.size(); ++k) {
                    want[k].insert(want[k].end(), t[k].begin(), t[k].end());
                }
            }
        }
        std::size_t total = 0;
        for (std::size_t k = 0; k < want.size(); ++k) {
            REQUIRE(got[k].size() == want[k].size());
            total += got[k].size();
            for (std::size_t i = 0; i < want[k].size(); ++i) {
                CHECK(same(got[k][i], want[k][i]));
                // U84: inside its tile.
                const float tx = std::floor((got[k][i].x + 8.0f * N) / 2.0f);
                CHECK(std::fabs(got[k][i].x - (2.0f * tx + 1.0f - 8.0f * N)) <= 0.9921875f);
            }
        }
        CHECK(total > 0);
    }
}

TEST_CASE("U95 grass patches: range, determinism, bursts") {
    // Second tuning round: thick stands, ordinary sward and bare spots all
    // occur, keyed by the seed, smooth over a tile.
    int bare = 0;
    int thick = 0;
    int ordinary = 0;
    const int n = 200;
    for (int j = 0; j < n; ++j) {
        for (int i = 0; i < n; ++i) {
            const float X = 3.0f * static_cast<float>(i);
            const float Z = 3.0f * static_cast<float>(j);
            const int p = cover_patch(42, X, Z);
            REQUIRE(p >= 0);
            REQUIRE(p <= 1000);
            CHECK(p == cover_patch(42, X, Z));
            const int d = cover_patch_density(p);
            bare += d == 0 ? 1 : 0;
            thick += d >= 1800 ? 1 : 0;
            ordinary += d >= 600 && d <= 1300 ? 1 : 0;
            CHECK(std::abs(cover_patch(42, X + 0.5f, Z) - p) <= 200);
        }
    }
    CHECK(bare > n * n / 50);
    CHECK(thick > n * n / 50);
    CHECK(ordinary > n * n / 5);
    CHECK(cover_patch(1, 100.0f, 100.0f) != cover_patch(2, 100.0f, 100.0f));
    CHECK(cover_patch_density(0) == 0);
    CHECK(cover_patch_density(1000) == 2600);
    CHECK(cover_patch_height(0) == 600);
    CHECK(cover_patch_height(1000) == 1600);
}

TEST_CASE("U83 exclusions on the test world") {
    const Fixture f(42);
    for (int j = 0; j < N / 2; j += 7) {
        for (int i = 0; i < N / 2; i += 5) {
            const auto got = cover_candidates(f.in, i, j);
            for (std::size_t k = 0; k < got.size(); ++k) {
                for (const CoverInstance& c : got[k]) {
                    const float u = std::floor((c.x + 8.0f * N) / 2.0f);
                    const float v = std::floor((c.z + 8.0f * N) / 2.0f);
                    const CoverGround g = cover_ground_at(f.in, 2.0 * static_cast<double>(u) + 1.0 - 8.0 * N, 2.0 * static_cast<double>(v) + 1.0 - 8.0 * N);
                    CHECK(g.water == 0);
                    CHECK(g.painted == 0);
                    CHECK(g.land);
                    CHECK(g.calm < 1000);
                    CHECK(g.slope_cm < 84);
                    if (k != 5) {
                        const bool rs = g.overlay == 11 || g.overlay == 12 || g.overlay == 15 || g.overlay == 16;
                        CHECK(!(rs && g.blend >= 128));
                    }
                }
            }
        }
    }
}

TEST_CASE("U85 cover_buffer") {
    CoverTints tints{};
    for (auto& t : tints) {
        t = {0.5f, 0.6f, 0.7f};
    }
    std::vector<CoverInstance> in(3);
    in[0].x = 1.0f;
    in[0].y = 2.0f;
    in[0].z = 3.0f;
    in[0].scale_pm = 1000;
    in[0].fade = 255;
    in[0].tint = 0;
    in[0].ground = 1;
    in[1].yaw1024 = 256;
    in[1].scale_pm = 500;
    in[1].tint = 255;
    in[2].scale_pm = 2000;
    const std::vector<float> b = cover_buffer(in, tints);
    REQUIRE(b.size() == 60);
    CHECK(b[0] == doctest::Approx(1.0));
    CHECK(b[3] == 1.0f);
    CHECK(b[7] == 2.0f);
    CHECK(b[11] == 3.0f);
    CHECK(b[12] == doctest::Approx(0.40));
    CHECK(b[16] == doctest::Approx(1.0));
    CHECK(b[20 + 2] == doctest::Approx(0.5).epsilon(1e-5));  // s sin(90) = 0.5
    CHECK(b[20 + 12] == doctest::Approx(0.60));
    CHECK(b[20 + 17] == doctest::Approx(1.0));
    CHECK(b[40 + 5] == doctest::Approx(2.0));
}

TEST_CASE("U86 cover NearCells with CoverParams") {
    const Fixture f(42);
    NearCells cells(build_cover_grid(f.layout, f.field), cover_params(128.0));
    NearViewer v;
    v.x = 0.0;
    v.z = 0.0;
    v.y = static_cast<double>(ground_height(f.field, 0.0f, 0.0f)) + 2.0;
    cells.update(v);
    const auto first = cells.start_computing();
    CHECK(first.size() == 4);
    // Wanted at ground level: within 128 m (plus hysteresis) only.
    for (const int q : cells.active()) {
        CHECK(cells.distance(q) <= 160.0);
    }
    // 300 m up: none wanted (after a teleport nothing new queues).
    NearCells high(build_cover_grid(f.layout, f.field), cover_params(128.0));
    v.y += 300.0;
    high.update(v);
    CHECK(high.start_computing().empty());
}

TEST_CASE("U90 cover_keep") {
    for (float cut : {0.0f, 0.3f, 0.99f}) {
        CHECK(cover_keep(10.0f, cut) == doctest::Approx(static_cast<double>(cut < 0.875f ? 1.0f : 8.0f * (1.0f - cut))));
        CHECK(cover_keep(80.0f, cut) == 0.0f);
        CHECK(cover_keep(100.0f, cut) == 0.0f);
        float prev = 2.0f;
        for (float d = 0.0f; d <= 90.0f; d += 0.5f) {
            const float k = cover_keep(d, cut);
            CHECK(k <= prev);
            prev = k;
        }
    }
    CHECK(cover_keep(48.0f, 0.5f) == 1.0f);
}

TEST_CASE("U113 (spec U110) cover c6 and c7, atlas cells, corruption swaps; c0 to c5 as V3D-08") {
    // 3.4's table, own copy: (ground, c6, c7); c6 on types 1, 2 and 8 raised
    // in the tuning round (205, 51, 51 in the spec), grassland again in tune 2 (600 -> 1200).
    const std::array<std::array<int, 3>, 6> want = {{{1, 1200, 154}, {2, 77, 0}, {3, 26, 102}, {4, 0, 410}, {5, 0, 410}, {8, 77, 0}}};
    for (const auto& r : want) {
        CHECK(COVER_DENSITY_V9[static_cast<std::size_t>(r[0])][6] == static_cast<std::uint32_t>(r[1]));
        CHECK(COVER_DENSITY_V9[static_cast<std::size_t>(r[0])][7] == static_cast<std::uint32_t>(r[2]));
    }
    CHECK(COVER_DENSITY_V9[6][6] == 26);
    CHECK(COVER_DENSITY_V9[6][7] == 0);
    for (const int g : {0, 7, 9, 10, 11, 12, 14}) {
        CHECK(COVER_DENSITY_V9[static_cast<std::size_t>(g)][6] == 0);
        CHECK(COVER_DENSITY_V9[static_cast<std::size_t>(g)][7] == 0);
    }
    for (std::size_t g = 0; g < COVER_DENSITY.size(); ++g) {
        for (std::size_t k = 0; k < 6; ++k) {
            CHECK(COVER_DENSITY_V9[g][k] == COVER_DENSITY[g][k]);
        }
    }
    CHECK(meadow_factor(0) == 0);
    CHECK(meadow_factor(299) == 0);
    CHECK(meadow_factor(300) == 0);
    CHECK(meadow_factor(400) == 1000);
    CHECK(meadow_factor(500) == 2000);
    CHECK(meadow_factor(600) == 1000);
    CHECK(meadow_factor(700) == 0);
    CHECK(meadow_factor(1000) == 0);
    CHECK(cover_cells_allowed(6, 1, 7) == std::vector<int>{0, 1, 2, 3, 4, 5, 6});
    CHECK(cover_cells_allowed(6, 2, 7) == std::vector<int>{4, 6});
    CHECK(cover_cells_allowed(6, 3, 7) == std::vector<int>{6});
    CHECK(cover_cells_allowed(6, 6, 7) == std::vector<int>{3, 4, 5});
    CHECK(cover_cells_allowed(6, 8, 7) == std::vector<int>{1, 2, 4});
    CHECK(cover_cells_allowed(6, 6, 4) == std::vector<int>{3});
    CHECK(cover_cells_allowed(2, 2, 2) == std::vector<int>{0, 1});
    CHECK(cover_cells_allowed(2, 2, 1) == std::vector<int>{0});
    CHECK(cover_cells_allowed(2, 3, 2) == std::vector<int>{0});
    CHECK(cover_cells_allowed(2, 8, 2) == std::vector<int>{1});
    CHECK(cover_cells_allowed(2, 8, 1).empty());
    CHECK(cover_cells_allowed(2, 1, 2) == std::vector<int>{0});

    const Fixture f(23);
    CoverV9 v9;
    v9.cells[2] = 2;
    v9.cells[6] = 7;
    int c6 = 0;
    int c7 = 0;
    for (int j = 0; j < 32; j += 3) {
        for (int i = 0; i < 32; i += 2) {
            const auto old = cover_candidates(f.in, i, j);
            const auto now = cover_candidates_v9(f.in, i, j, v9);
            for (std::size_t k = 0; k < 6; ++k) {
                REQUIRE(old[k].size() == now[k].size());
                for (std::size_t m = 0; m < old[k].size(); ++m) {
                    CHECK(same(old[k][m], now[k][m]));
                    if (k != 2) {
                        CHECK(now[k][m].cell == 0);
                    }
                }
            }
            for (const CoverInstance& c : now[2]) {
                const auto allowed = cover_cells_allowed(2, c.ground, 2);
                CHECK((allowed.empty() ? c.cell == 0 : std::find(allowed.begin(), allowed.end(), c.cell) != allowed.end()));
            }
            for (const CoverInstance& c : now[6]) {
                const auto allowed = cover_cells_allowed(6, c.ground, 7);
                CHECK(std::find(allowed.begin(), allowed.end(), c.cell) != allowed.end());
                ++c6;
            }
            for (const CoverInstance& c : now[7]) {
                ++c7;
                CHECK((c.ground == 1 || c.ground == 3 || c.ground == 4 || c.ground == 5));
                if (c.ground == 1) {
                    const float lo = -8.0f * N;
                    const int u = static_cast<int>(std::floor((c.x - lo) / 2.0f));
                    const int v = static_cast<int>(std::floor((c.z - lo) / 2.0f));
                    CHECK(cover_patch(f.in.seed, 2.0f * static_cast<float>(u) + 1.0f + lo, 2.0f * static_cast<float>(v) + 1.0f + lo) >= 650);
                }
            }
        }
    }
    CHECK(c6 > 0);
    CHECK(c7 > 0);
    // Corruption: c0 drawn as c1 with the dry share, flowers gone, bare spots grow (c0 to c3); positions kept.
    const std::vector<std::uint16_t> grid(static_cast<std::size_t>(N) * N, 600);
    CoverV9 bad = v9;
    bad.corruption = grid;
    std::size_t c0_before = 0;
    std::size_t c0_after = 0;
    std::size_t grass_before = 0;
    std::size_t grass_after = 0;
    for (int i = 0; i < 16; ++i) {
        const auto clean = cover_candidates_v9(f.in, i, 20, v9);
        const auto sick = cover_candidates_v9(f.in, i, 20, bad);
        c0_before += clean[0].size();
        c0_after += sick[0].size();
        grass_before += clean[0].size() + clean[1].size();
        grass_after += sick[0].size() + sick[1].size();
        CHECK(sick[6].empty());
        // Tune 2: the bare patches also take ferns and litter (c2, c3).
        for (std::size_t k = 2; k < 4; ++k) {
            CHECK(sick[k].size() <= clean[k].size());
        }
        for (std::size_t k = 4; k < 6; ++k) {
            CHECK(sick[k].size() == clean[k].size());
        }
        CHECK(sick[7].size() == clean[7].size());
    }
    REQUIRE(c0_before > 1000);
    CHECK(static_cast<double>(c0_after) <= 0.2 * static_cast<double>(c0_before));  // dry share 900 and more bare ground
    CHECK(grass_after <= grass_before);
    CHECK(grass_after > grass_before / 2);
    // The atlas cell reaches the buffer's custom z.
    CoverInstance one;
    one.cell = 3;
    CoverTints tints{};
    const std::vector<float> b = cover_buffer(std::span<const CoverInstance>(&one, 1), tints);
    CHECK(b[18] == doctest::Approx(3.0 / 8.0));
}

// --- The fern pass: c8 bracken, c9 ferns, c10 reeds, c11 silver grass -------------------

namespace {

// Fixture 23 with a lake (water 2, depth 1 m) at coarse x 10..14, y 200..260
// on grassland, and a river (water 1) at x 40, y 200..260 on forest floor.
void add_fresh_water(Fixture& f) {
    for (int y = 200; y <= 260; ++y) {
        for (int x = 10; x <= 14; ++x) {
            f.water[at(x, y)] = 2;
            f.depth[at(x, y)] = 10;
        }
        f.water[at(40, y)] = 1;
    }
    f.in.water_depth = f.depth;
}

int tile_of(float v) { return static_cast<int>(std::floor((v + 8.0f * N) / 2.0f)); }
float centre_of(int t) { return 2.0f * static_cast<float>(t) + 1.0f - 8.0f * N; }

}  // namespace

TEST_CASE("U119 c8 to c11: densities, patch factors, altitude, wet and reed edge rules") {
    // Own copy of the base table (ground, c8, c9, c10, c11).
    const std::array<std::array<int, 5>, 11> want = {{{0, 0, 0, 0, 0},
                                                      {1, 26, 0, 0, 13},
                                                      {2, 154, 38, 0, 0},
                                                      {3, 38, 102, 77, 0},
                                                      {4, 0, 0, 512, 0},
                                                      {5, 0, 0, 307, 0},
                                                      {6, 0, 0, 0, 13},
                                                      {7, 154, 0, 0, 20},
                                                      {8, 77, 0, 0, 8},
                                                      {9, 0, 0, 0, 0},
                                                      {10, 0, 0, 0, 0}}};
    for (const auto& r : want) {
        for (std::size_t k = 0; k < 4; ++k) {
            CHECK(COVER_DENSITY_V9[static_cast<std::size_t>(r[0])][8 + k] == static_cast<std::uint32_t>(r[1 + k]));
        }
    }
    for (std::size_t g = 11; g < COVER_DENSITY_V9.size(); ++g) {
        for (std::size_t k = 8; k < 12; ++k) {
            CHECK(COVER_DENSITY_V9[g][k] == 0);
        }
    }
    CHECK(std::string(COVER_KIND_NAMES_V9[10]) == "reeds");
    CHECK(bracken_patch_factor(449) == 0);
    CHECK(bracken_patch_factor(600) == 1000);
    CHECK(bracken_patch_factor(750) == 2000);
    CHECK(bracken_patch_factor(1000) == 2500);
    CHECK(fern_patch_factor(400) == 0);
    CHECK(fern_patch_factor(600) == 1000);
    CHECK(fern_patch_factor(900) == 2000);
    CHECK(reed_patch_factor(249) == 0);
    CHECK(reed_patch_factor(450) == 1000);
    CHECK(reed_patch_factor(1000) == 1600);
    CHECK(silver_patch_factor(350) == 0);
    CHECK(silver_patch_factor(900) == 3000);
    CHECK(bracken_altitude_factor(0) == 1000);
    CHECK(bracken_altitude_factor(4000) == 1000);
    CHECK(bracken_altitude_factor(6500) == 500);
    CHECK(bracken_altitude_factor(9000) == 0);
    CHECK(fern_wet_factor(0) == 1000);
    CHECK(fern_wet_factor(1) == 4000);
    CHECK(fern_wet_factor(2) == 3001);
    CHECK(fern_wet_factor(3) == 1999);
    CHECK(fern_wet_factor(4) == 1000);
    CoverGround g;
    g.base = 1;
    CHECK(reed_edge_q8(g, 1, 0.0f) == 768);
    CHECK(reed_edge_q8(g, 2, 0.0f) == 422);
    CHECK(reed_edge_q8(g, 3, 0.0f) == 153);
    CHECK(reed_edge_q8(g, 0, 0.0f) == 0);
    CHECK(reed_edge_q8(g, 1, 1.0f) == 384);
    CHECK(reed_edge_q8(g, 1, 1.5f) == 0);
    CHECK(reed_edge_q8(g, 1, -0.7f) == 0);
    g.slope_cm = 25;
    CHECK(reed_edge_q8(g, 1, 0.0f) == 384);
    g.slope_cm = 0;
    g.base = 2;
    CHECK(reed_edge_q8(g, 1, 0.0f) == 192);
    g.base = 9;
    CHECK(reed_edge_q8(g, 1, 0.0f) == 0);
    CHECK(cover_cells_allowed(10, 1, 4) == std::vector<int>{0, 1, 2, 3});
    CHECK(cover_cells_allowed(8, 7, 2) == std::vector<int>{0, 1});
    // The keyed patches are deterministic, in range and differ by key.
    int differ = 0;
    for (int k = 0; k < 200; ++k) {
        const float X = 13.7f * static_cast<float>(k);
        const int a = cover_patch_keyed(42, BRACKEN_PATCH_KEY, BRACKEN_PATCH_M, X, -X);
        CHECK(a == cover_patch_keyed(42, BRACKEN_PATCH_KEY, BRACKEN_PATCH_M, X, -X));
        CHECK((a >= 0 && a <= 1000));
        differ += a != cover_patch_keyed(42, REED_PATCH_KEY, BRACKEN_PATCH_M, X, -X) ? 1 : 0;
    }
    CHECK(differ > 150);
}

TEST_CASE("U120 fresh_water_near: rings, lake level, the sea ignored") {
    Fixture f(23);
    add_fresh_water(f);
    const auto X = [&](int cx) { return static_cast<double>(f.layout.origin) + 16.0 * cx; };
    FreshWater w = fresh_water_near(f.in, X(16), X(230));
    CHECK(w.ring == 2);
    CHECK(w.level == doctest::Approx(51.0));
    w = fresh_water_near(f.in, X(15), X(230));
    CHECK(w.ring == 1);
    w = fresh_water_near(f.in, X(18), X(230));
    CHECK(w.ring == 0);
    w = fresh_water_near(f.in, X(42), X(230));
    CHECK(w.ring == 2);
    CHECK(w.level == doctest::Approx(50.0));
    // Beside the sea (y < 20) only: none.
    CHECK(fresh_water_near(f.in, X(300), X(21)).ring == 0);
    CHECK(fresh_water_near(f.in, X(300), X(21), 6).ring == 0);
}

TEST_CASE("U121 c8 to c11 placement: grounds, reeds only on wet ground or near fresh water, deterministic") {
    Fixture f(23);
    add_fresh_water(f);
    CoverV9 v9;
    v9.cells = {1, 1, 1, 1, 1, 1, 7, 1, 2, 3, 4, 2};
    std::array<std::size_t, 4> n{};
    std::size_t edge_reeds = 0;
    for (int j = 96; j < 134; j += 1) {
        for (int i = 0; i < 26; ++i) {
            const auto a = cover_candidates_v9(f.in, i, j, v9);
            if (i % 5 == 0 && j % 7 == 0) {
                const auto b = cover_candidates_v9(f.in, i, j, v9);
                for (std::size_t k = 8; k < 12; ++k) {
                    REQUIRE(a[k].size() == b[k].size());
                    for (std::size_t m = 0; m < a[k].size(); ++m) {
                        CHECK(same(a[k][m], b[k][m]));
                    }
                }
            }
            for (std::size_t k = 8; k < 12; ++k) {
                n[k - 8] += a[k].size();
                for (const CoverInstance& c : a[k]) {
                    CHECK(c.cell < v9.cells[k]);
                    CHECK(c.brown == 0);
                    const int g = c.ground;
                    if (k == 8) {
                        CHECK((g == 1 || g == 2 || g == 3 || g == 7 || g == 8));
                    } else if (k == 9) {
                        CHECK((g == 2 || g == 3));
                    } else if (k == 11) {
                        CHECK((g == 1 || g == 6 || g == 7 || g == 8));
                    } else {
                        const float Xc = centre_of(tile_of(c.x));
                        const float Zc = centre_of(tile_of(c.z));
                        const FreshWater w = fresh_water_near(f.in, static_cast<double>(Xc), static_cast<double>(Zc));
                        CHECK((g == 3 || g == 4 || g == 5 || (w.ring > 0 && g <= 8)));
                        edge_reeds += (w.ring > 0 && g != 3 && g != 4 && g != 5) ? 1u : 0u;
                    }
                }
            }
        }
    }
    INFO(n[0], " ", n[1], " ", n[2], " ", n[3], " edge ", edge_reeds);
    CHECK(n[0] > 0);
    CHECK(n[1] > 0);
    CHECK(n[2] > 0);
    CHECK(n[3] > 0);
    CHECK(edge_reeds > 0);
    // Along the sea (coarse y 20 to 23) reeds only on wet ground types.
    for (int i = 0; i < 256; i += 3) {
        const auto a = cover_candidates_v9(f.in, i, 10, v9);
        for (const CoverInstance& c : a[10]) {
            CHECK((c.ground == 3 || c.ground == 4 || c.ground == 5));
        }
    }
}

TEST_CASE("U121a reeds on open wet ground only (V3D-10 round 2): none on wood types or under trees; the old rule kept") {
    Fixture f(23);
    add_fresh_water(f);
    // Trees from the fixture's ground (timber absent: each type's fallback).
    std::vector<float> heights(f.e.size());
    for (std::size_t k = 0; k < heights.size(); ++k) {
        heights[k] = static_cast<float>(f.e[k]) / 10.0f;
    }
    VegetationInputs trees;
    trees.layout = &f.layout;
    trees.heights = heights;
    trees.elevation = f.e;
    trees.water = f.water;
    trees.cells = &f.cells;
    trees.seed = 23;
    CoverV9 v9;
    v9.cells = {1, 1, 1, 1, 1, 1, 7, 1, 2, 3, 4, 2};
    CoverInputs open = f.in;
    open.reeds_open = true;
    open.trees = &trees;
    std::size_t old_wood = 0;
    std::size_t wet = 0;
    std::size_t edge = 0;
    std::size_t kept = 0;
    std::size_t total = 0;
    for (int j = 96; j < 134; j += 2) {
        for (int i = 0; i < 82; ++i) {
            const auto before = cover_candidates_v9(f.in, i, j, v9);
            for (const CoverInstance& c : before[10]) {
                old_wood += reed_wood_type(c.ground) ? 1u : 0u;
            }
            const auto after = cover_candidates_v9(open, i, j, v9);
            for (std::size_t k = 0; k < 12; ++k) {
                if (k != 10) {
                    CHECK(after[k].size() == before[k].size());  // only the reeds change
                }
            }
            total += before[10].size();
            for (const CoverInstance& c : after[10]) {
                const float Xc = centre_of(tile_of(c.x));
                const float Zc = centre_of(tile_of(c.z));
                CHECK_FALSE(reed_wood_type(c.ground));
                const int cx = std::clamp(static_cast<int>(std::floor((Xc - f.layout.origin) / 16.0f + 0.5f)), 0, N - 1);
                const int cy = std::clamp(static_cast<int>(std::floor((Zc - f.layout.origin) / 16.0f + 0.5f)), 0, N - 1);
                CHECK_FALSE(reed_wood_type(f.cells.type[at(cx, cy)]));
                for (const Candidate& t : place_candidates(trees, cx - 2, cy - 2, cx + 3, cy + 3)) {
                    if (t.kind == 0 || t.kind == 1) {
                        const float dx = t.instance.x - Xc;
                        const float dz = t.instance.z - Zc;
                        CHECK(dx * dx + dz * dz > REED_CANOPY_M * REED_CANOPY_M);
                    }
                }
                const FreshWater w = fresh_water_near(f.in, static_cast<double>(Xc), static_cast<double>(Zc));
                CHECK((c.ground == 4 || c.ground == 5 || (w.ring > 0 && c.ground <= 8)));
                wet += (c.ground == 4 || c.ground == 5) ? 1u : 0u;
                edge += (w.ring > 0 && c.ground != 4 && c.ground != 5) ? 1u : 0u;
                ++kept;
            }
        }
    }
    INFO("old on wood ", old_wood, ", kept ", kept, " of ", total, ", wet ", wet, ", edge ", edge);
    CHECK(old_wood > 0);  // the V3D-09 rule put reeds on wood types here
    CHECK(wet > 0);
    CHECK(edge > 0);
    CHECK(kept < total);
    CoverGround g;
    g.base = 2;
    CHECK(reed_edge_q8(g, 1, 0.0f, true) == 0);
    g.base = 3;
    CHECK(reed_edge_q8(g, 1, 0.0f, true) == 0);
    g.base = 1;
    CHECK(reed_edge_q8(g, 1, 0.0f, true) == 768);
}

TEST_CASE("U122 c8 to c11 under corruption: thinned, browned, bare patches; the buffer browns") {
    Fixture f(23);
    add_fresh_water(f);
    CoverV9 v9;
    v9.cells = {1, 1, 1, 1, 1, 1, 7, 1, 2, 3, 4, 2};
    const std::vector<std::uint16_t> grid(static_cast<std::size_t>(N) * N, 600);
    CoverV9 bad = v9;
    bad.corruption = grid;
    std::size_t before = 0;
    std::size_t after = 0;
    for (int j = 96; j < 134; j += 2) {
        for (int i = 0; i < 26; ++i) {
            const auto clean = cover_candidates_v9(f.in, i, j, v9);
            const auto sick = cover_candidates_v9(f.in, i, j, bad);
            for (std::size_t k = 8; k < 12; ++k) {
                before += clean[k].size();
                after += sick[k].size();
                CHECK(sick[k].size() <= clean[k].size());
                for (const CoverInstance& c : sick[k]) {
                    CHECK(c.brown == 229);  // the dry share at c 600, 900, x 255 / 1000
                }
            }
        }
    }
    REQUIRE(before > 200);
    CHECK(static_cast<double>(after) <= 0.5 * static_cast<double>(before));
    CoverInstance one;
    one.brown = 255;
    CoverTints tints{};
    for (auto& t : tints) {
        t = {0.2f, 0.6f, 0.2f};
    }
    const std::vector<float> b = cover_buffer(std::span<const CoverInstance>(&one, 1), tints);
    one.brown = 0;
    const std::vector<float> g = cover_buffer(std::span<const CoverInstance>(&one, 1), tints);
    CHECK(b[12] > g[12]);
    CHECK(b[13] < g[13]);
    CHECK(b[12] > b[14]);
}

TEST_CASE("U132 (V3D-10) vr thinning: every cover instance kept at 500 per mille is one of 1000's, keyed") {
    // 8.2's vr level draws the cover at half density (and within 64 m); the
    // instances it keeps are a keyed subset of flat's, the same on two runs.
    // The near tier at vr changes only its radius (whole cells, each the
    // same instances), so its instances are flat's by construction.
    Fixture f(23);
    CoverV9 v9;
    v9.cells[2] = 2;
    v9.cells[6] = 7;
    std::uint64_t kept = 0;
    std::uint64_t full = 0;
    for (int j = 0; j < 32; j += 3) {
        for (int i = 0; i < 32; i += 3) {
            f.in.density_pm = 1000;
            const auto all = cover_candidates_v9(f.in, i, j, v9);
            f.in.density_pm = 500;
            const auto half = cover_candidates_v9(f.in, i, j, v9);
            const auto again = cover_candidates_v9(f.in, i, j, v9);
            for (std::size_t k = 0; k < all.size(); ++k) {
                REQUIRE(half[k].size() == again[k].size());
                CHECK(half[k].size() <= all[k].size());
                kept += half[k].size();
                full += all[k].size();
                for (std::size_t m = 0; m < half[k].size(); ++m) {
                    const CoverInstance& h = half[k][m];
                    CHECK(h.x == again[k][m].x);
                    CHECK(h.z == again[k][m].z);
                    const bool found = std::any_of(all[k].begin(), all[k].end(), [&h](const CoverInstance& a) {
                        return a.x == h.x && a.y == h.y && a.z == h.z && a.yaw1024 == h.yaw1024;
                    });
                    CHECK(found);
                }
            }
        }
    }
    f.in.density_pm = 1000;
    MESSAGE("U132: ", kept, " of ", full, " cover instances kept at 500 per mille");
    CHECK(kept > full / 3);
    CHECK(kept < 2 * full / 3);
}

// Headset feedback 5 (T): small rocks.
TEST_CASE("U155 stones: settled on a slope, rock patch and its tint") {
    std::string problem;
    const Layout L = *layout_for(512, 512, problem);
    const auto n = static_cast<std::size_t>(L.n);
    std::vector<float> h(n * n);
    for (std::size_t y = 0; y < n; ++y) {
        for (std::size_t x = 0; x < n; ++x) {
            h[y * n + x] = 100.0f + 8.0f * static_cast<float>(x);  // 0.5 m per m eastward
        }
    }
    const GroundField f = coarse_field(L, h);
    for (const auto& [X, Z] : {std::pair{3.3f, -7.1f}, std::pair{-100.25f, 40.5f}}) {
        for (const std::uint16_t pm : {std::uint16_t(400), std::uint16_t(1000), std::uint16_t(1600)}) {
            const float sc = static_cast<float>(pm) / 1000.0f;
            const float r = STONE_FOOT_R_M * sc;
            const float lowest = std::min({ground_height(f, X, Z), ground_height(f, X + r, Z), ground_height(f, X - r, Z), ground_height(f, X, Z + r),
                                           ground_height(f, X, Z - r)});
            const float y = stone_settle_y(f, X, Z, pm);
            CHECK(y == lowest - STONE_SINK_M * sc);
            // On this slope the downhill edge is the lowest: below the centre's ground by about r / 2.
            CHECK(y <= ground_height(f, X, Z) - STONE_SINK_M * sc);
            CHECK(lowest == doctest::Approx(static_cast<double>(ground_height(f, X - r, Z))));
        }
    }
    // Flat ground: 3.5 cm under it at scale 1000.
    const GroundField flat = coarse_field(L, std::vector<float>(n * n, 7.0f));
    CHECK(stone_settle_y(flat, 0.0f, 0.0f, 1000) == doctest::Approx(static_cast<double>(7.0f - 0.035f)));

    // The colour is read by the rock id for a stone, by the ground otherwise.
    CoverTints tints{};
    for (std::size_t k = 0; k < tints.size(); ++k) {
        tints[k] = {static_cast<float>(k) / 20.0f, 0.5f, 0.5f};
    }
    CoverInstance a;
    a.scale_pm = 1000;
    a.tint = 127;
    a.ground = 9;
    CoverInstance b = a;
    b.rock = 15;
    const float t = 0.8f + 0.4f * 127.0f / 255.0f;
    CHECK(cover_buffer(std::span<const CoverInstance>(&a, 1), tints)[12] == doctest::Approx(static_cast<double>(9.0f / 20.0f * t)));
    CHECK(cover_buffer(std::span<const CoverInstance>(&b, 1), tints)[12] == doctest::Approx(static_cast<double>(15.0f / 20.0f * t)));

    // Placement: every stone carries its coarse cell's rock variant (the
    // fixture's 15 in the scree band, 16 beside it, 11 elsewhere), every
    // other kind none, and stands no higher than the ground under its centre.
    Fixture fx(42);
    int stones = 0;
    std::array<int, 17> seen{};
    for (int j = 20; j < 28; ++j) {
        for (int i = 180; i < 200; ++i) {
            const auto list = cover_candidates(fx.in, i, j);
            for (std::size_t k = 0; k < list.size(); ++k) {
                for (const CoverInstance& c : list[k]) {
                    if (k != 5) {
                        CHECK(c.rock == 0);
                        continue;
                    }
                    ++stones;
                    REQUIRE(c.rock < 17);
                    ++seen[c.rock];
                    CHECK(c.rock == cover_ground_at(fx.in, static_cast<double>(c.x), static_cast<double>(c.z)).rock);
                    CHECK(c.y < ground_height(*fx.in.field, c.x, c.z));
                }
            }
        }
    }
    CHECK(stones > 0);
    CHECK(seen[15] > 0);
    CHECK(seen[15] + seen[16] + seen[11] == stones);
}

namespace {
// A UV sphere of 8 rings by 12 segments (unit radius), with tangents.
PlainMesh sphere() {
    PlainMesh m;
    constexpr int R = 8;
    constexpr int S = 12;
    for (int r = 0; r <= R; ++r) {
        const double th = 3.14159265358979 * r / R;
        for (int s = 0; s <= S; ++s) {
            const double ph = 2.0 * 3.14159265358979 * s / S;
            const std::array<float, 3> p = {static_cast<float>(std::sin(th) * std::cos(ph)), static_cast<float>(std::cos(th)),
                                            static_cast<float>(std::sin(th) * std::sin(ph))};
            m.pos.push_back(p);
            m.nrm.push_back(p);
            m.uv.push_back({static_cast<float>(s) / S, static_cast<float>(r) / R});
            m.tan.push_back({static_cast<float>(-std::sin(ph)), 0.0f, static_cast<float>(std::cos(ph)), 1.0f});
        }
    }
    for (int r = 0; r < R; ++r) {
        for (int s = 0; s < S; ++s) {
            const int a = r * (S + 1) + s;
            const int b = a + S + 1;
            for (const int v : {a, b, a + 1, a + 1, b, b + 1}) {
                m.idx.push_back(v);
            }
        }
    }
    return m;
}
}  // namespace

TEST_CASE("U156 cluster_mesh: fewer triangles, no degenerate ones, inside the box") {
    const PlainMesh in = sphere();
    const std::size_t tris_in = in.idx.size() / 3;
    for (const int grid : {2, 3, 4, 6}) {
        const PlainMesh m = cluster_mesh(in, grid);
        const std::size_t tris = m.idx.size() / 3;
        CHECK(tris > 0);
        CHECK(tris < tris_in);
        CHECK(m.pos.size() <= static_cast<std::size_t>(grid * grid * grid));
        REQUIRE(m.nrm.size() == m.pos.size());
        REQUIRE(m.uv.size() == m.pos.size());
        REQUIRE(m.tan.size() == m.pos.size());
        for (std::size_t t = 0; t < m.idx.size(); t += 3) {
            const auto a = m.idx[t], b = m.idx[t + 1], c = m.idx[t + 2];
            CHECK((a != b && b != c && a != c));
            CHECK((a >= 0 && b >= 0 && c >= 0));
            CHECK(static_cast<std::size_t>(std::max({a, b, c})) < m.pos.size());
        }
        for (std::size_t v = 0; v < m.pos.size(); ++v) {
            for (std::size_t q = 0; q < 3; ++q) {
                CHECK(std::abs(m.pos[v][q]) <= 1.0001f);
            }
            const float n = std::sqrt(m.nrm[v][0] * m.nrm[v][0] + m.nrm[v][1] * m.nrm[v][1] + m.nrm[v][2] * m.nrm[v][2]);
            CHECK(n == doctest::Approx(1.0).epsilon(1e-4));
        }
        // Deterministic.
        const PlainMesh again = cluster_mesh(in, grid);
        CHECK(again.idx == m.idx);
        CHECK(again.pos == m.pos);
    }
    // A finer grid keeps at least as many triangles here.
    CHECK(cluster_mesh(in, 6).idx.size() >= cluster_mesh(in, 3).idx.size());
    const PlainMesh to = cluster_mesh_to(in, 32);
    CHECK(to.idx.size() / 3 <= 32);
    CHECK(to.idx.size() / 3 >= 4);
    // No tangents in, none out.
    PlainMesh bare = in;
    bare.tan.clear();
    CHECK(cluster_mesh(bare, 3).tan.empty());
}


TEST_CASE("U330 (V3D-14 6.12) bog plants: the rule at a point (slow and fast water, rock, snow, depth, margin)") {
    BogPoint p;
    p.land = true;
    p.base = 5;  // fen
    p.slope = 0.02f;
    // Dry ground at a pool's edge: the margin, reeds and sedges (r9: full on
    // the line, falling behind it).
    p.still = 0.0f;
    CHECK(bog_weight(p).reed == BOG_MARGIN_PM);
    p.still = 0.5f;
    const BogWeight edge = bog_weight(p);
    CHECK(edge.margin);
    CHECK(edge.reed < BOG_MARGIN_PM);
    CHECK(edge.reed > BOG_MARGIN_PM * 3 / 4);
    CHECK(edge.sedge == edge.reed);
    // The bank behind it: less, gone at the reach.
    p.still = 3.0f;
    const BogWeight bank = bog_weight(p);
    CHECK_FALSE(bank.margin);
    CHECK(bank.reed > 0);
    CHECK(bank.reed < edge.reed);
    p.still = BOG_REACH_M + 0.01f;
    CHECK(bog_weight(p).reed == 0);
    // The wet share reaches further and boosts.
    p.wet_pm = 1000;
    CHECK(bog_weight(p).reed > 0);
    p.still = 0.5f;
    CHECK(bog_weight(p).reed > edge.reed);
    p.wet_pm = 0;
    // In the water: reeds to 0.40 m, sedges to 0.15 m, the shallow end full
    // (r9: near the edge).
    p.still = 0.0f;
    p.depth = 0.10f;
    p.inward = 0.3f;
    CHECK(bog_weight(p).reed == BOG_MARGIN_PM);
    CHECK(bog_weight(p).sedge > 0);
    p.depth = 0.20f;
    CHECK(bog_weight(p).reed > 0);
    CHECK(bog_weight(p).sedge == 0);
    p.depth = 0.41f;
    CHECK(bog_weight(p).reed == 0);
    CHECK(bog_weight(p).sedge == 0);
    p.depth.reset();
    p.inward.reset();
    // A slow stream: its margin in the water, nothing further in.
    BogPoint s;
    s.land = true;
    s.base = 1;
    s.ribbon = std::array<float, 3>{-0.3f, 0.05f, 2.0f};
    const BogWeight in_slow = bog_weight(s);
    CHECK(in_slow.margin);
    CHECK(in_slow.reed > 0);
    s.ribbon = std::array<float, 3>{-(bog_ribbon_margin(2.0f) + 0.05f), 0.05f, 2.0f};
    CHECK(bog_weight(s).reed == 0);
    CHECK(bog_ribbon_margin(10.0f) == BOG_RIBBON_IN_M);
    CHECK(bog_ribbon_margin(1.0f) == doctest::Approx(static_cast<double>(BOG_RIBBON_IN_SHARE)));
    // The same stream fast or white: nothing, in it or on its bank.
    s.ribbon = std::array<float, 3>{-0.3f, BOG_FAST_Q, 2.0f};
    CHECK(bog_weight(s).reed == 0);
    s.ribbon = std::array<float, 3>{2.0f, BOG_FAST_Q, 2.0f};
    CHECK(bog_weight(s).reed == 0);
    CHECK(bog_weight(s).sedge == 0);
    s.ribbon = std::array<float, 3>{2.0f, 0.05f, 2.0f};
    CHECK(bog_weight(s).reed > 0);
    // A pool beside a fast channel: the channel wins.
    p.still = 0.5f;
    p.channel = std::array<float, 3>{3.0f, 0.5f, 4.0f};
    CHECK(bog_weight(p).reed == 0);
    p.channel = std::array<float, 3>{3.0f, 0.10f, 4.0f};  // a slow channel
    CHECK(bog_weight(p).reed == edge.reed);
    p.channel.reset();
    // Rock, scree, snow, rocky cells, rock or snow overlays, steep or painted ground: none.
    for (const std::uint8_t b : {std::uint8_t{9}, std::uint8_t{11}, std::uint8_t{12}, std::uint8_t{15}, std::uint8_t{16}}) {
        BogPoint r = p;
        r.base = b;
        CHECK(bog_weight(r).reed == 0);
        CHECK(bog_weight(r).sedge == 0);
        r.depth = 0.1f;
        CHECK(bog_weight(r).reed == 0);
    }
    BogPoint r = p;
    r.rocky = true;
    CHECK(bog_weight(r).reed == 0);
    r = p;
    r.overlay = 12;
    r.blend = 200;
    CHECK(bog_weight(r).sedge == 0);
    r.overlay = 11;
    CHECK(bog_weight(r).sedge == 0);
    r = p;
    r.slope = BOG_MARGIN_SLOPE_END;  // the margin allows steeper banks than the bank behind it
    CHECK(bog_weight(r).reed == 0);
    r = p;
    r.painted = true;
    CHECK(bog_weight(r).reed == 0);
    // On the bank reeds want open ground, sedges grow under trees too; on
    // the waterline both stand (the floors).
    r = p;
    r.base = 2;
    r.still = 0.0f;
    CHECK(bog_weight(r).reed == BOG_MARGIN_PM * BOG_EDGE_FLOOR_REED / 1000);
    r.still = 3.0f;
    CHECK(bog_weight(r).reed == 0);
    CHECK(bog_weight(r).sedge > 0);
    // No water near: nothing.
    BogPoint none;
    none.land = true;
    none.base = 5;
    CHECK(bog_weight(none).reed == 0);
    // Clumps (r9: soft, no bare gaps).
    CHECK(bog_patch_factor(0) == 250);
    CHECK(bog_patch_factor(299) == 250);
    CHECK(bog_patch_factor(520) == 1000);
    CHECK(bog_patch_factor(1000) == 1800);
}

TEST_CASE("U340 (V3D-14 r9 6.12) bog plants: density falls with distance from the waterline, both ways; clumps soften away from it") {
    BogPoint p;
    p.land = true;
    p.base = 5;  // fen
    p.slope = 0.02f;
    // Onto the bank: full on the line, then falling steadily to nothing at the reach.
    int last = BOG_MARGIN_PM + 1;
    int last_near = 1001;
    for (float d = 0.0f; d <= BOG_REACH_M + 0.5f; d += 0.25f) {
        p.still = d;
        const BogWeight w = bog_weight(p);
        CHECK(w.reed <= last);
        CHECK(w.reed_near <= last_near);
        if (d > BOG_LINE_FULL_M && d < BOG_REACH_M) {
            CHECK(w.reed < last);
        }
        CHECK(w.margin == (w.reed > 0 && d <= BOG_MARGIN_DRY_M));
        last = w.reed;
        last_near = w.reed_near;
    }
    CHECK(last == 0);
    p.still = 0.0f;
    CHECK(bog_weight(p).reed_near == 1000);
    p.still = 1.0f;
    const BogWeight mid = bog_weight(p);
    CHECK(mid.reed_near > 300);
    CHECK(mid.reed_near < 900);
    // No step at the margin's dry end (before r9: 3.0 to 0.7).
    p.still = BOG_MARGIN_DRY_M - 0.01f;
    const int in_margin = bog_weight(p).reed;
    p.still = BOG_MARGIN_DRY_M + 0.01f;
    CHECK(in_margin - bog_weight(p).reed < 60);
    // Out into level water at a shallow depth: full near the edge, falling
    // with the distance in, nothing at BOG_IN_END_M or with no edge in reach.
    p.still = 0.0f;
    p.depth = 0.08f;
    last = BOG_MARGIN_PM + 1;
    for (float in = 0.0f; in <= BOG_IN_END_M + 0.5f; in += 0.5f) {
        p.inward = in;
        const BogWeight w = bog_weight(p);
        CHECK(w.margin == (w.reed > 0));
        CHECK(w.reed <= last);
        if (in > BOG_IN_FULL_M + 0.1f && in < BOG_IN_END_M) {
            CHECK(w.reed < last);
        }
        last = w.reed;
    }
    CHECK(last == 0);
    p.inward = 0.2f;
    CHECK(bog_weight(p).reed == BOG_MARGIN_PM);
    CHECK(bog_weight(p).reed_near == 1000);
    p.inward = 3.0f;
    const BogWeight out3 = bog_weight(p);
    CHECK(out3.reed > 0);
    CHECK(out3.reed < BOG_MARGIN_PM * 3 / 4);
    CHECK(out3.reed_near < 750);
    p.inward.reset();
    CHECK(bog_weight(p).reed == 0);  // far out in a wide shallow lake: none
    // Deeper water lowers the closeness too (and ends the sedges first).
    p.inward = 0.2f;
    p.depth = 0.30f;
    CHECK(bog_weight(p).reed_near < 1000);
    CHECK(bog_weight(p).sedge_near == 0);
    // The clump factor: in full on the line (no bare ground), an even 1000 at
    // the outer limit, its contrast falling between.
    for (int patch = 0; patch <= 1000; patch += 50) {
        CHECK(bog_clump_factor(patch, 0, 1000) == bog_patch_factor(patch));
        CHECK(bog_clump_factor(patch, patch, 1000) >= 250);
        CHECK(bog_clump_factor(patch, 1000 - patch, 0) == 1000);
        const int full = std::abs(bog_clump_factor(patch, patch, 1000) - 1000);
        const int half = std::abs(bog_clump_factor(patch, patch, 500) - 1000);
        CHECK(half <= full / 2 + 1);
    }
    // A lone peak away from the line stays far below a peak on it.
    CHECK(bog_clump_factor(1000, 1000, 250) < 1300);
}

TEST_CASE("U373 (V3D-14 r10 6.12) bog plants: the belt's stretch wanders its limits; a dry tile in a water cell takes the land's factor") {
    CHECK(bog_stretch_pm(0) == BOG_STRETCH_MIN_PM);
    CHECK(bog_stretch_pm(1000) == BOG_STRETCH_MAX_PM);
    CHECK(bog_stretch_pm(-5) == BOG_STRETCH_MIN_PM);
    CHECK(bog_stretch_pm(2000) == BOG_STRETCH_MAX_PM);
    for (int p = 0; p < 1000; p += 50) {
        CHECK(bog_stretch_pm(p) <= bog_stretch_pm(p + 50));
    }
    BogPoint p;
    p.land = true;
    p.base = 1;  // grassland
    p.slope = 0.02f;
    for (const int wet : {0, 1000}) {
        p.wet_pm = wet;
        const float reach = BOG_REACH_M + BOG_REACH_WET_M * static_cast<float>(wet) / 1000.0f;
        for (float d = 0.0f; d <= 16.0f; d += 0.25f) {
            p.still = d;
            p.stretch_pm = 1000;
            const BogWeight mid = bog_weight(p);
            p.stretch_pm = BOG_STRETCH_MIN_PM;
            const BogWeight shrunk = bog_weight(p);
            p.stretch_pm = BOG_STRETCH_MAX_PM;
            const BogWeight wide = bog_weight(p);
            // Monotone in the stretch; full on the line whatever it is.
            CHECK(shrunk.reed <= mid.reed);
            CHECK(mid.reed <= wide.reed);
            if (d <= 0.1f) {
                CHECK(shrunk.reed == mid.reed);
                CHECK(wide.reed == mid.reed);
            }
            // Never past the reach the distances are computed to.
            if (d >= BOG_REACH_M + BOG_REACH_WET_M) {
                CHECK(wide.reed == 0);
            }
            if (d >= reach * static_cast<float>(BOG_STRETCH_MIN_PM) / 1000.0f) {
                CHECK(shrunk.reed == 0);
            }
        }
    }
    // Out into the shallows too.
    p.wet_pm = 0;
    p.still = 0.0f;
    p.depth = 0.08f;
    p.inward = 2.5f;
    p.stretch_pm = BOG_STRETCH_MIN_PM;
    const int in_short = bog_weight(p).reed;
    p.stretch_pm = BOG_STRETCH_MAX_PM;
    CHECK(bog_weight(p).reed > in_short);
    // Smooth across the stretch: no step between neighbouring values.
    p.depth.reset();
    p.inward.reset();
    p.still = 3.0f;
    int last = -1;
    for (int s = BOG_STRETCH_MIN_PM; s <= BOG_STRETCH_MAX_PM; s += 25) {
        p.stretch_pm = s;
        const int w = bog_weight(p).reed;
        if (last >= 0) {
            CHECK(std::abs(w - last) <= 60);
        }
        last = w;
    }
    // A dry tile the coarse grid calls lake (13) beside marsh takes marsh's factor.
    p.stretch_pm = 1000;
    p.still = 2.0f;
    p.base = 13;
    p.tint = 14;
    const int as_shore = bog_weight(p).reed;
    p.tint = 4;
    CHECK(bog_weight(p).reed > as_shore);
}
