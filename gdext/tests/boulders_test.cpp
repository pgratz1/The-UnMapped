// Spec V3D-06 15.1, U61 and U62: boulder placement and meshes (boulders.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "terrain/boulders.hpp"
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
    std::vector<std::uint8_t> timber;
    GroundCells cells;
    std::vector<std::uint32_t> control;
    std::vector<std::uint8_t> colour;
    DetailPlan plan;
    GroundField field;
    BoulderInputs in;

    Fixture() {
        std::string problem;
        layout = *layout_for(N, N, problem);
        const std::size_t t = static_cast<std::size_t>(N) * N;
        e.assign(t, 500);
        depth.assign(t, 0);
        water.assign(t, 0);
        timber.assign(t, 128);
        cells.type.assign(t, 1);
        cells.painted.assign(t, 0);
        cells.rock.assign(t, 0);
        cells.snow.assign(t, 0);
        cells.rock_variant.assign(t, 11);
        cells.snow_line.assign(t, 0);
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int d = std::abs(x - 384);
                if (d < 60) {
                    e[at(x, y)] = static_cast<std::int16_t>(500 + (60 - d) * 190);
                    cells.type[at(x, y)] = d < 24 ? 9 : 7;
                    cells.rock[at(x, y)] = d < 24 ? 255 : 0;
                    cells.rock_variant[at(x, y)] = d < 12 ? 15 : 11;
                }
                if (y < 20) {
                    water[at(x, y)] = 3;
                    e[at(x, y)] = -100;
                    cells.type[at(x, y)] = 14;
                }
            }
        }
        control = build_control(layout, cells);
        colour.assign(4 * t, 128);
        plan = make_detail_plan(layout, 4, 42, e, depth, cells, water, std::vector<PadPlace>{{200, 300, 64}}, control,
                                colour, true, Look{});
        field = build_ground_field(plan);
        in.layout = &layout;
        in.elevation = e;
        in.water = water;
        in.cells = &cells;
        in.plan = &plan;
        in.field = &field;
        in.seed = 42;
    }
};

const Fixture& fixture() {
    static const Fixture f;
    return f;
}

}  // namespace

TEST_CASE("U61 boulder placement") {
    const Fixture& f = fixture();
    const BoulderInputs& in = f.in;
    // Counts within 4 standard deviations of the expected sum of q / 256.
    std::map<int, std::pair<double, double>> expect;  // type: (expected, variance)
    std::map<int, double> got;
    for (int y = 20; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const double q = static_cast<double>(boulder_density(in, x, y)) / 256.0;
            const double frac = q - std::floor(q);
            expect[f.cells.type[at(x, y)]].first += q;
            expect[f.cells.type[at(x, y)]].second += frac * (1.0 - frac);
        }
    }
    const std::vector<Boulder> all = place_boulders(in, 0, 0, N, N);
    for (const Boulder& b : all) {
        const CellHit c = world_to_cell(f.layout, b.x, b.z);
        got[f.cells.type[at(c.x, c.y)]] += 1.0;
    }
    for (const auto& [type, ev] : expect) {
        CHECK(std::abs(got[type] - ev.first) <= 4.0 * std::sqrt(ev.second) + 1.0);
    }
    // Calm plains (no rough patch, mountain weight at most MB0, no rock): none.
    std::size_t calm = 0;
    for (int y = 20 + 4; y < N; y += 3) {
        for (int x = 0; x < 250; x += 3) {
            const std::size_t k = at(x, y);
            if (f.plan.factors.rough[k] == 0 && f.plan.factors.mw[k] <= BOULDER_MB0 && f.cells.rock[k] == 0) {
                ++calm;
                CHECK(boulder_density(in, x, y) == 0u);
            }
        }
    }
    CHECK(calm > 1000);
    CHECK(expect[9].first > 1000.0);
    // Exclusions: none on the sea, none within the pad's flat part.
    for (const Boulder& b : all) {
        const CellHit c = world_to_cell(f.layout, b.x, b.z);
        CHECK(f.water[at(c.x, c.y)] == 0);
        CHECK(std::abs(c.x - 200) + std::abs(c.y - 300) > 4);
        // Jitter < 8 m: the boulder's nearest vertex is its own cell.
        CHECK(c.inside);
    }
    // Diameters: 0.3 + 3.7 u^3 m, one in 32 from 4 to 8 m: median about
    // 0.81 m, about 3.1 % at 4 m or more, none above 8 m.
    std::vector<float> d;
    for (const Boulder& b : all) {
        d.push_back(b.d);
    }
    REQUIRE(d.size() > 1000);
    std::sort(d.begin(), d.end());
    CHECK(std::abs(d[d.size() / 2] - 0.81f) <= 0.05f);
    const auto big = static_cast<double>(std::count_if(d.begin(), d.end(), [](float v) { return v >= 4.0f; }));
    CHECK(std::abs(big / static_cast<double>(d.size()) - 1.0 / 32.0) <= 0.008);
    CHECK(d.front() >= 0.3f);
    CHECK(d.back() <= 8.0f);
    // Every boulder's lowest point at or below the ground at its five points.
    for (std::size_t k = 0; k < all.size(); k += 7) {
        const Boulder& b = all[k];
        const float r = 0.5f * b.d;
        for (const auto& p : {std::make_pair(0.0f, 0.0f), std::make_pair(r, 0.0f), std::make_pair(-r, 0.0f),
                              std::make_pair(0.0f, r), std::make_pair(0.0f, -r)}) {
            CHECK(b.y <= ground_height(f.field, b.x + p.first, b.z + p.second));
        }
    }
    // Two calls identical; vegetation candidates unchanged by boulders.
    const std::vector<Boulder> again = place_boulders(in, 0, 0, N, N);
    REQUIRE(again.size() == all.size());
    for (std::size_t k = 0; k < all.size(); ++k) {
        CHECK(again[k].x == all[k].x);
        CHECK(again[k].y == all[k].y);
        CHECK(again[k].d == all[k].d);
    }
    VegetationInputs vi;
    vi.layout = &f.layout;
    std::vector<float> h(static_cast<std::size_t>(N) * N, 50.0f);
    vi.heights = h;
    vi.elevation = f.e;
    vi.timber = f.timber;
    vi.water = f.water;
    vi.cells = &f.cells;
    vi.seed = 42;
    vi.ground = &f.field;
    const auto c1 = place_candidates(vi, 300, 100, 420, 200);
    (void)near_boulders(in, 20, 8);
    const auto c2 = place_candidates(vi, 300, 100, 420, 200);
    REQUIRE(c1.size() == c2.size());
    for (std::size_t k = 0; k < c1.size(); ++k) {
        CHECK(c1[k].instance.x == c2[k].instance.x);
        CHECK(c1[k].thin == c2[k].thin);
    }
    CHECK(BOULDER_SLOT == 5);
}

TEST_CASE("U69 boulder fields: clusters and the mountain weight") {
    const Fixture& f = fixture();
    const BoulderInputs& in = f.in;
    // On the ridge's alpine cells (mountain weight 1000, rock 255) q follows
    // the cluster factor K: dense fields and gaps, never above Q_MAX.
    double hi_q = 0.0, lo_q = 0.0;
    std::size_t hi_n = 0, lo_n = 0, zero_k = 0, full_k = 0, cells = 0;
    for (int y = 40; y < N; ++y) {
        for (int x = 384 - 20; x <= 384 + 20; ++x) {
            const std::int64_t K = boulder_cluster(42, x, y);
            CHECK(K >= 0);
            CHECK(K <= CLUSTER_MAX);
            const std::uint32_t q = boulder_density(in, x, y);
            CHECK(q <= static_cast<std::uint32_t>(BOULDER_Q_MAX));
            ++cells;
            zero_k += K == 0 ? 1u : 0u;
            full_k += K == CLUSTER_MAX ? 1u : 0u;
            if (K >= 1500) {
                hi_q += q;
                ++hi_n;
            } else if (K <= 500) {
                lo_q += q;
                ++lo_n;
            }
        }
    }
    REQUIRE(hi_n > 100);
    REQUIRE(lo_n > 100);
    CHECK(hi_q / static_cast<double>(hi_n) >= 3.0 * (lo_q / static_cast<double>(lo_n)));
    CHECK(hi_q / static_cast<double>(hi_n) >= 768.0);  // at least 3 boulders per 16 m cell in a dense field
    CHECK(static_cast<double>(zero_k) >= 0.05 * static_cast<double>(cells));
    CHECK(static_cast<double>(full_k) >= 0.05 * static_cast<double>(cells));
    // K is a smooth field (one octave of 128 m): neighbouring cells differ by
    // at most half its range, so a field fades out over two cells or more.
    std::int64_t worst = 0;
    for (int y = 40; y < 200; ++y) {
        for (int x = 0; x < 200; ++x) {
            worst = std::max<std::int64_t>(worst, std::abs(boulder_cluster(42, x + 1, y) - boulder_cluster(42, x, y)));
        }
    }
    MESSAGE("largest step of K between neighbouring cells ", worst);
    CHECK(worst <= CLUSTER_MAX / 2);
}

TEST_CASE("U62 boulder meshes") {
    const int tris[3] = {80, 80, 32};
    for (int shape = 0; shape < BOULDER_SHAPES; ++shape) {
        for (int lod = 0; lod < 2; ++lod) {
            const MeshData m = build_boulder_mesh(shape, lod);
            CHECK(m.triangles() == static_cast<std::size_t>(lod == 0 ? tris[shape] : 8));
            // Closed: every edge in two triangles (positions compared exactly).
            std::map<std::pair<std::array<float, 3>, std::array<float, 3>>, int> edges;
            const auto vtx = [&m](std::size_t i) {
                return std::array<float, 3>{m.positions[3 * i], m.positions[3 * i + 1], m.positions[3 * i + 2]};
            };
            float lo = 1e9f, hi = -1e9f, x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
            for (std::size_t t = 0; t < m.triangles(); ++t) {
                for (std::size_t k = 0; k < 3; ++k) {
                    auto a = vtx(3 * t + k), b = vtx(3 * t + (k + 1) % 3);
                    if (b < a) {
                        std::swap(a, b);
                    }
                    ++edges[{a, b}];
                }
                // Outward unit normal, clockwise seen from outside.
                const auto a = vtx(3 * t), b = vtx(3 * t + 1), c = vtx(3 * t + 2);
                const float nx = m.normals[9 * t], ny = m.normals[9 * t + 1], nz = m.normals[9 * t + 2];
                CHECK(std::abs(nx * nx + ny * ny + nz * nz - 1.0f) < 1e-4f);
                const float cx = (a[0] + b[0] + c[0]) / 3.0f, cy = (a[1] + b[1] + c[1]) / 3.0f - 0.5f * boulder_height(shape),
                            cz = (a[2] + b[2] + c[2]) / 3.0f;
                CHECK(nx * cx + ny * cy + nz * cz > 0.0f);
                const std::uint32_t g = m.colours[3 * t] >> 24;
                CHECK(g >= 224u);
                CHECK(g <= 255u);
            }
            for (std::size_t i = 0; i < m.colours.size(); ++i) {
                lo = std::min(lo, m.positions[3 * i + 1]);
                hi = std::max(hi, m.positions[3 * i + 1]);
                x0 = std::min(x0, m.positions[3 * i]);
                x1 = std::max(x1, m.positions[3 * i]);
                z0 = std::min(z0, m.positions[3 * i + 2]);
                z1 = std::max(z1, m.positions[3 * i + 2]);
            }
            for (const auto& [edge, count] : edges) {
                CHECK(count == 2);
            }
            CHECK(std::abs(lo) < 1e-5f);
            CHECK(std::abs(hi - boulder_height(shape)) < 1e-5f);
            CHECK(std::abs(std::max(x1 - x0, z1 - z0) - 1.0f) < 1e-5f);
        }
    }
}

TEST_CASE("U222 boulders on rock ground take the drawn rock's tone") {
    // V3D-13 (after 13b round 3): a 4 x 4 drawn ground at 2 m from -4 m.
    DrawnGroundMaps g;
    g.cv = 4;
    g.cw = 4;
    g.spacing = 2.0f;
    g.origin = -4.0f;
    const auto word = [](std::uint32_t base, std::uint32_t overlay, std::uint32_t blend) { return (base << 27) | (overlay << 22) | (blend << 14); };
    g.control.assign(16, word(11, 15, 128));  // rock: Rock030 under a half overlay of 15
    g.colour.assign(64, 255);
    for (std::size_t i = 0; i < 16; ++i) {
        g.colour[4 * i] = 128;  // red halved in sRGB
    }
    std::array<std::array<float, 3>, 17> tints{};
    for (auto& t : tints) {
        t = {1.0f, 1.0f, 1.0f};
    }
    tints[11] = {0.5f, 0.5f, 0.5f};
    tints[15] = {1.5f, 1.5f, 1.5f};
    Boulder b;
    b.x = 0.0f;
    b.z = 0.0f;
    b.d = 1.0f;
    b.tint = 255;
    b.rock_id = 16;  // the generator's class is ignored on rock ground
    std::array<float, 3> t{};
    REQUIRE(boulder_drawn_tone(b, g, tints, t));
    const float w15 = 128.0f / 255.0f;
    const float mean = (1.0f - w15) * 0.5f + w15 * 1.5f;
    const float red = std::pow((128.0f / 255.0f + 0.055f) / 1.055f, 2.4f);
    CHECK(t[1] == doctest::Approx(static_cast<double>(mean)).epsilon(1e-4));
    CHECK(t[0] == doctest::Approx(static_cast<double>(mean * red)).epsilon(1e-4));
    // Scree (17) counts as Rock030.
    g.control.assign(16, word(11, 17, 255));
    REQUIRE(boulder_drawn_tone(b, g, tints, t));
    CHECK(t[1] == doctest::Approx(0.5).epsilon(1e-4));
    // Off rock (grass id 1 with a third of rock overlay): unchanged, and the buffer keeps the tinted colour.
    g.control.assign(16, word(1, 11, 85));
    CHECK_FALSE(boulder_drawn_tone(b, g, tints, t));
    const std::vector<Boulder> one{b};
    CHECK(boulder_buffer_toned(one, tints, g) == boulder_buffer_tinted(one, tints));
}

// V3D-13 13x (Paul's headset run of 2026-12-10: pink pieces on white snow and
// dark rock, pale stones on dark ground): the rock models' tone from the
// drawn ground, any ground; the tone distance between piece and ground bounded.
TEST_CASE("U270 rock models take the hue and brightness of the ground under them") {
    DrawnGroundMaps g;
    g.cv = 4;
    g.cw = 4;
    g.spacing = 2.0f;
    g.origin = -4.0f;
    g.colour.assign(64, 255);  // a neutral colour map
    const auto word = [](std::uint32_t base, std::uint32_t overlay, std::uint32_t blend) { return (base << 27) | (overlay << 22) | (blend << 14); };
    BoulderTone t;
    for (auto& c : t.slot_lin) {
        c = {0.2f, 0.25f, 0.1f};  // a green ground
    }
    t.slot_lin[11] = {0.10f, 0.10f, 0.11f};  // dark grey rock
    t.slot_lin[15] = {0.30f, 0.30f, 0.30f};
    t.slot_lin[2] = {0.035f, 0.03f, 0.025f};  // dark forest floor
    t.slot_lin[12] = {0.80f, 0.82f, 0.85f};   // snow
    t.model_mean = {{{0.40f, 0.25f, 0.20f}, {0.30f, 0.32f, 0.28f}, {0.25f, 0.25f, 0.25f}}};  // a warm (pink) boulder first
    t.ok = true;
    const auto lum = [](const std::array<float, 3>& c) { return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2]; };
    const auto chroma = [&lum](const std::array<float, 3>& c) {
        const float l = lum(c);
        return std::array<float, 3>{c[0] / l, c[1] / l, c[2] / l};
    };
    const auto dist = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
        return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
    };
    for (const auto& [ground, name] : {std::pair{word(11, 11, 0), "rock"}, std::pair{word(2, 11, 64), "dark floor"}, std::pair{word(12, 12, 0), "snow"},
                                       std::pair{word(12, 11, 128), "half snow"}}) {
        CAPTURE(name);
        g.control.assign(16, ground);
        for (int model = 0; model < 3; ++model) {
            std::vector<float> lums;
            for (const std::uint8_t tint : {std::uint8_t{0}, std::uint8_t{128}, std::uint8_t{255}}) {
                Boulder b;
                b.d = 1.0f;
                b.tint = tint;
                const BoulderGroundTone tone = boulder_ground_tone(b, model, g, t);
                // Hue: the rock's, with at most a quarter of the model's own (the old
                // rule kept the whole of the model's hue: a pink piece on grey rock).
                const float own = dist(chroma(t.model_mean[static_cast<std::size_t>(model)]), chroma(tone.rock));
                CHECK(dist(chroma(tone.piece), chroma(tone.rock)) <= BOULDER_OWN_HUE * own + 1e-3f);
                // Brightness: within the boulder's own spread of a point 60 % of the
                // way from the rock's luminance to the ground's (snow excluded).
                const float lr = lum(tone.rock), lg = lum(tone.ground), lp = lum(tone.piece);
                const float mid = lr + BOULDER_GROUND_PULL * (lg - lr);
                CHECK(lp >= 0.88f * mid - 1e-4f);
                CHECK(lp <= 1.12f * mid + 1e-4f);
                // The tone distance to the ground itself is bounded: at most the
                // jitter and the rock-to-ground gap left by the pull.
                CHECK(std::abs(std::log(lp / lg)) <= std::log(1.0f / 0.88f) + std::abs(std::log(std::max(mid, 1e-4f) / lg)) + 1e-3f);
                lums.push_back(lp);
            }
            CHECK(lums[2] > lums[0]);  // variation kept
        }
        const std::vector<Boulder> one(1);
        const std::vector<float> buf = boulder_buffer_ground(one, 0, g, t);
        const float snow = std::string(name) == "snow" ? 1.0f : std::string(name) == "half snow" ? 127.0f / 255.0f : 0.0f;
        CHECK(buf[15] == doctest::Approx(static_cast<double>(1.0f - snow)).epsilon(1e-3));
    }
    // On dark ground the piece is darker than on bare rock (the pale stones of the
    // second pose), and on snow it keeps the rock's tone (the snow goes on top).
    Boulder b;
    b.d = 1.0f;
    b.tint = 128;
    g.control.assign(16, word(11, 11, 0));
    const float on_rock = lum(boulder_ground_tone(b, 1, g, t).piece);
    g.control.assign(16, word(2, 2, 0));
    CHECK(lum(boulder_ground_tone(b, 1, g, t).piece) < 0.75f * on_rock);
    g.control.assign(16, word(12, 12, 0));
    CHECK(lum(boulder_ground_tone(b, 1, g, t).piece) == doctest::Approx(static_cast<double>(on_rock)).epsilon(1e-4));
}
