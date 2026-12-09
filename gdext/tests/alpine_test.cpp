// Spec V3D-13 4.10: trees on mountains and the snow line (alpine.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "terrain/alpine.hpp"
#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/vegetation.hpp"
#include "world_fixture.hpp"

using namespace unmapped::terrain;
using namespace unmapped::terrain::testing;

// By hand: the frame and the trees on seed 42 at 1024 (UNMAPPED_ALPINE_WORLD).
TEST_SUITE("alpine-stats" * doctest::skip()) {
TEST_CASE("alpine stats on the check world") {
    const std::string path = env_or("UNMAPPED_ALPINE_WORLD", home_dir() + "/.cache/the-unmapped/out/perf/seed42-1024-s18.db");
    std::string error;
    auto world = load_world(path, &error);
    REQUIRE_MESSAGE(world.has_value(), error);
    const LoadedWorld& w = *world;
    const int n = w.layout.n;
    const AlpineFrame f = build_alpine_frame(n, w.elevation);
    std::vector<std::int32_t> hs;
    for (std::size_t k = 0; k < f.t_pm.size(); ++k) {
        if (w.elevation[k] > 0) {
            hs.push_back(f.summit_dm[k] - f.foot_dm[k]);
        }
    }
    std::sort(hs.begin(), hs.end());
    std::printf("H dm percentiles 10..90:");
    for (int p = 1; p <= 9; ++p) {
        std::printf(" %d", hs[hs.size() * static_cast<std::size_t>(p) / 10]);
    }
    std::printf("; max elevation %d\n", *std::max_element(w.elevation.begin(), w.elevation.end()));
    std::array<std::uint64_t, 4> cells{}, rock{}, timber{};
    std::array<std::array<std::uint64_t, 11>, 4> types{};
    for (std::size_t k = 0; k < f.t_pm.size(); ++k) {
        if (f.m_pm[k] < 500) {
            continue;
        }
        const std::size_t q = static_cast<std::size_t>(std::min(3, f.t_pm[k] / 250));
        ++cells[q];
        rock[q] += w.cells.rock[k] >= 128 ? 1u : 0u;
        timber[q] += w.timber.empty() ? 0u : w.timber[k];
        if (w.cells.type[k] <= 10) {
            ++types[q][w.cells.type[k]];
        }
    }
    std::array<std::uint64_t, 4> trees{};
    const VegetationInputs in = veg_inputs(w);
    for (const Candidate& c : place_candidates(in, 0, 0, n, n)) {
        if (c.kind > 1) {
            continue;
        }
        const AlpineAt a = alpine_at(f, static_cast<std::int64_t>(c.instance.x) + 8 * n, static_cast<std::int64_t>(c.instance.z) + 8 * n);
        if (a.m >= 500) {
            ++trees[static_cast<std::size_t>(std::min(3, a.t / 250))];
        }
    }
    // The mountain rule on a coarse drawn field at relief 0.4.
    std::vector<float> drawn = w.heights;
    apply_relief(Relief{0.4f}, drawn);
    const GroundField field = coarse_field(w.layout, drawn);
    GroundCells cells2 = w.cells;
    lower_snow_line(f, n, w.elevation, w.temperature, cells2);
    VegetationInputs in2 = in;
    in2.cells = &cells2;
    in2.ground = &field;
    in2.alpine = &f;
    std::array<std::uint64_t, 4> trees2{};
    for (const Candidate& c : place_candidates(in2, 0, 0, n, n)) {
        if (c.kind > 1) {
            continue;
        }
        const AlpineAt a = alpine_at(f, static_cast<std::int64_t>(c.instance.x) + 8 * n, static_cast<std::int64_t>(c.instance.z) + 8 * n);
        if (a.m >= 500) {
            ++trees2[static_cast<std::size_t>(std::min(3, a.t / 250))];
        }
    }
    {
        // A map (PPM, cells 300..700 x 250..650): grey by t, green by the new rule's trees, red by V3D-11's, white where snow.
        std::vector<int> tn(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), 0), to(tn.size(), 0);
        for (const Candidate& c : place_candidates(in2, 0, 0, n, n)) {
            if (c.kind <= 1) {
                ++tn[static_cast<std::size_t>(std::clamp(static_cast<int>(c.instance.z / 16.0f) + n / 2, 0, n - 1)) * static_cast<std::size_t>(n) +
                     static_cast<std::size_t>(std::clamp(static_cast<int>(c.instance.x / 16.0f) + n / 2, 0, n - 1))];
            }
        }
        for (const Candidate& c : place_candidates(in, 0, 0, n, n)) {
            if (c.kind <= 1) {
                ++to[static_cast<std::size_t>(std::clamp(static_cast<int>(c.instance.z / 16.0f) + n / 2, 0, n - 1)) * static_cast<std::size_t>(n) +
                     static_cast<std::size_t>(std::clamp(static_cast<int>(c.instance.x / 16.0f) + n / 2, 0, n - 1))];
            }
        }
        const std::string out = env_or("UNMAPPED_ALPINE_PPM", "");
        if (!out.empty()) {
            std::FILE* fp = std::fopen(out.c_str(), "wb");
            std::fprintf(fp, "P6 800 400 255\n");
            for (int y = 250; y < 650; ++y) {
                for (int half = 0; half < 2; ++half) {
                    for (int x = 300; x < 700; ++x) {
                        const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
                        const int g = w.elevation[k] <= 0 ? 0 : 40 + f.t_pm[k] / 6;
                        const int count = half == 0 ? to[k] : tn[k];
                        unsigned char px[3] = {static_cast<unsigned char>(g), static_cast<unsigned char>(std::min(255, g + 60 * count)),
                                               static_cast<unsigned char>(g)};
                        if ((half == 0 ? w.cells.snow_line[k] : cells2.snow_line[k]) >= 128) {
                            px[0] = px[1] = px[2] = 255;
                        }
                        if (w.water[k] != 0) {
                            px[0] = 0; px[1] = 0; px[2] = 160;
                        }
                        std::fwrite(px, 1, 3, fp);
                    }
                }
            }
            std::fclose(fp);
        }
    }
    std::printf("new rule trees per quarter: %llu %llu %llu %llu\n", static_cast<unsigned long long>(trees2[0]),
                static_cast<unsigned long long>(trees2[1]), static_cast<unsigned long long>(trees2[2]), static_cast<unsigned long long>(trees2[3]));
    // Poses near Paul's (cells 380..620 x 330..620): mid-slope, tree line, snow line.
    int found[3] = {};
    for (int y = 383; y < 620; y += 11) {
        for (int x = 383; x < 620; x += 13) {
            const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            if (f.m_pm[k] < 900) {
                continue;
            }
            const AlpineAt a = alpine_at(f, 16 * x, 16 * y);
            const int te = alpine_t_eff(a, w.seed, 16 * x, 16 * y);
            const double gx = static_cast<double>(w.elevation[k + 3]) - w.elevation[k - 3];
            const double gz = static_cast<double>(w.elevation[k + 3 * static_cast<std::size_t>(n)]) - w.elevation[k - 3 * static_cast<std::size_t>(n)];
            const int H = static_cast<int>(std::lround(std::atan2(gx, -gz) * 57.29577951308232 + 360.0)) % 360;  // uphill heading
            if (te > 430 && te < 520 && cells2.snow_line[k] == 0 && found[0] < 6) {
                std::printf("mid %d %d t %d H %d\n", x, y, a.t, H);
                ++found[0];
            } else if (te > 850 && te < 890 && found[1] < 6) {
                std::printf("treeline %d %d t %d H %d\n", x, y, a.t, H);
                ++found[1];
            } else if (cells2.snow_line[k] > 60 && cells2.snow_line[k] < 128 && w.cells.snow_line[k] == 0 && found[2] < 6) {
                std::printf("snowline %d %d t %d H %d line %d was %d\n", x, y, a.t, H, cells2.snow_line[k], w.cells.snow_line[k]);
                ++found[2];
            }
        }
    }
    std::uint64_t snow_before = 0, snow_after = 0;
    for (std::size_t k = 0; k < cells2.snow_line.size(); ++k) {
        snow_before += w.cells.snow_line[k] >= 128 ? 1u : 0u;
        snow_after += cells2.snow_line[k] >= 128 ? 1u : 0u;
    }
    std::printf("snow line cells: before %llu after %llu\n", static_cast<unsigned long long>(snow_before), static_cast<unsigned long long>(snow_after));
    for (std::size_t q = 0; q < 4; ++q) {
        std::printf("quarter %zu: cells %llu rock>=128 %llu permille timber mean %llu trees %llu; types", q,
                    static_cast<unsigned long long>(cells[q]), static_cast<unsigned long long>(cells[q] ? rock[q] * 1000 / cells[q] : 0),
                    static_cast<unsigned long long>(cells[q] ? timber[q] / cells[q] : 0), static_cast<unsigned long long>(trees[q]));
        for (std::size_t t = 0; t <= 10; ++t) {
            if (types[q][t] * 50 > cells[q]) {
                std::printf(" %zu:%llu", t, static_cast<unsigned long long>(types[q][t] * 1000 / std::max<std::uint64_t>(1, cells[q])));
            }
        }
        std::printf("\n");
    }
}
}

namespace {

// A cone 2,000 m high (world) of radius 100 cells on a 512 map at sea level,
// with a cliff ring (cells 60 to 62 from the summit), a lake in the east and
// forest-floor ground everywhere.
struct Cone {
    Layout layout;
    std::vector<std::int16_t> elevation;
    std::vector<std::uint8_t> water;
    std::vector<std::uint8_t> timber;
    std::vector<float> heights;
    GroundCells cells;
    GroundField field;
    AlpineFrame frame;
    std::vector<std::uint32_t> control;  // fine, s = 4
    int n = 512;
};

Cone make_cone(bool scree_quadrant) {
    Cone c;
    std::string problem;
    c.layout = *layout_for(c.n, c.n, problem);
    const std::size_t total = static_cast<std::size_t>(c.n) * static_cast<std::size_t>(c.n);
    c.elevation.assign(total, 0);
    c.water.assign(total, 0);
    c.timber.assign(total, 200);
    for (int y = 0; y < c.n; ++y) {
        for (int x = 0; x < c.n; ++x) {
            const double d = std::hypot(x - 256.0, y - 256.0);
            double e = 20000.0 - 200.0 * d;
            if (d > 60.0) {
                e -= 600.0 * std::min(2.0, d - 60.0);  // the cliff ring
            }
            const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(c.n) + static_cast<std::size_t>(x);
            c.elevation[k] = static_cast<std::int16_t>(std::max(-50.0, e));
            if (x > 298 && x < 304 && y > 238 && y < 274) {
                c.water[k] = 2;  // a lake on the east flank
            }
        }
    }
    c.cells.type.assign(total, 2);
    c.cells.painted.assign(total, 0);
    c.cells.rock.assign(total, 0);
    c.cells.snow.assign(total, 0);
    c.cells.rock_variant.assign(total, 11);
    c.cells.snow_line.assign(total, 0);
    for (int y = 0; y < c.n; ++y) {
        for (int x = 0; x < c.n; ++x) {
            const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(c.n) + static_cast<std::size_t>(x);
            if (c.elevation[k] <= 0) {
                c.cells.type[k] = 14;
                continue;
            }
            // V3D-02's rock of the world slope (ground.cpp).
            auto E = [&](int i, int j) {
                return static_cast<std::int64_t>(c.elevation[static_cast<std::size_t>(std::clamp(j, 0, c.n - 1)) * static_cast<std::size_t>(c.n) +
                                                             static_cast<std::size_t>(std::clamp(i, 0, c.n - 1))]);
            };
            const std::int64_t dx = E(x + 1, y) - E(x - 1, y);
            const std::int64_t dy = E(x, y + 1) - E(x, y - 1);
            const std::int64_t g = isqrt64(dx * dx + dy * dy);
            c.cells.rock[k] = static_cast<std::uint8_t>(g <= 224 ? 0 : g >= 320 ? 255 : ((g - 224) * 255 + 48) / 96);
        }
    }
    c.heights = build_heights(c.layout, c.elevation, {});
    std::vector<float> drawn = c.heights;
    apply_relief(Relief{0.4f}, drawn);
    c.field = coarse_field(c.layout, drawn);
    c.field.relief = Relief{0.4f};
    c.frame = build_alpine_frame(c.n, c.elevation);
    const int v = c.n * 4;
    c.control.assign(static_cast<std::size_t>(v) * static_cast<std::size_t>(v), 1u << 27);
    if (scree_quadrant) {
        for (int y = 0; y < v / 2; ++y) {
            for (int x = 0; x < v / 2; ++x) {
                c.control[static_cast<std::size_t>(y) * static_cast<std::size_t>(v) + static_cast<std::size_t>(x)] =
                    (9u << 27) | (17u << 22) | (230u << 14);
            }
        }
    }
    return c;
}

VegetationInputs cone_inputs(const Cone& c, bool alpine, bool control) {
    VegetationInputs in;
    in.layout = &c.layout;
    in.heights = c.heights;
    in.elevation = c.elevation;
    in.timber = c.timber;
    in.water = c.water;
    in.cells = &c.cells;
    in.seed = 42;
    in.ground = &c.field;
    if (alpine) {
        in.alpine = &c.frame;
    }
    if (control) {
        in.control = c.control;
        in.control_v = c.n * 4;
        in.control_s = 4;
    }
    return in;
}

std::size_t cell_of(const Cone& c, const Instance& it) {
    const int x = std::clamp(static_cast<int>(std::lround(it.x / 16.0f)) + c.n / 2, 0, c.n - 1);
    const int y = std::clamp(static_cast<int>(std::lround(it.z / 16.0f)) + c.n / 2, 0, c.n - 1);
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(c.n) + static_cast<std::size_t>(x);
}

}  // namespace

TEST_CASE("U240 the mountain frame: foot, summit, gate, shelter and north") {
    const Cone c = make_cone(false);
    const std::size_t top = 256u * 512u + 256u;
    CHECK(c.frame.t_pm[top] >= 950);
    CHECK(c.frame.m_pm[top] == 1000);
    const std::size_t foot = 256u * 512u + 256u + 95u;  // 95 cells east: near the foot
    CHECK(c.frame.t_pm[foot] < 150);
    CHECK(c.frame.m_pm[foot] < 500);
    // Half way up: the gate is full and t near half.
    const std::size_t mid = 256u * 512u + 256u + 45u;
    CHECK(c.frame.m_pm[mid] == 1000);
    CHECK(c.frame.t_pm[mid] > 350);
    CHECK(c.frame.t_pm[mid] < 650);
    // The north face (smaller y, rising towards +Z) faces north; the south face does not.
    CHECK(c.frame.north_pm[(256u - 40u) * 512u + 256u] > 500);
    CHECK(c.frame.north_pm[(256u + 40u) * 512u + 256u] == 0);
    // The summit is a ridge (exposed), the foot of the cliff a hollow.
    CHECK(c.frame.shelter_pm[top] < 0);
    // A flat world has no mountain.
    const std::vector<std::int16_t> flat(512u * 512u, 500);
    const AlpineFrame ff = build_alpine_frame(512, flat);
    CHECK(std::all_of(ff.m_pm.begin(), ff.m_pm.end(), [](std::int16_t m) { return m == 0; }));
}

TEST_CASE("U241 the slope rule: dense to 32 degrees, none from 45 (trees) and 49 (shrubs)") {
    CHECK(alpine_slope_pm(0, false) == 1000);
    CHECK(alpine_slope_pm(625, false) == 1000);  // tan 32
    CHECK(alpine_slope_pm(1000, false) == 0);    // tan 45
    CHECK(alpine_slope_pm(2000, false) == 0);
    CHECK(alpine_slope_pm(1000, true) > 0);
    CHECK(alpine_slope_pm(1150, true) == 0);     // tan 49
    for (int s = 0; s < 1200; s += 7) {
        CHECK(alpine_slope_pm(s + 7, false) <= alpine_slope_pm(s, false));
        CHECK(alpine_slope_pm(s, true) >= alpine_slope_pm(s, false));
    }
}

TEST_CASE("U242 the height rule: thinning, a sparse top quarter, a tree line, shrubs a little higher") {
    CHECK(alpine_height_pm(0, 0, false) == 1000);
    CHECK(alpine_height_pm(ALP_THIN_T0, 0, false) == 1000);
    CHECK(alpine_height_pm(ALP_SPARSE_T, 0, false) == ALP_SPARSE_PM);
    CHECK(alpine_height_pm(ALP_TREE_LINE_T, 1000, false) == 0);
    CHECK(alpine_height_pm(1000, 1000, false) == 0);
    for (int t = 0; t < 1000; t += 5) {
        CHECK(alpine_height_pm(t + 5, 0, false) <= alpine_height_pm(t, 0, false));
        CHECK(alpine_height_pm(t, 0, true) >= alpine_height_pm(t, 0, false));
        if (t >= ALP_SPARSE_T) {
            CHECK(alpine_height_pm(t, 0, false) <= ALP_SPARSE_PM);
            // Sheltered spots keep more trees than ridges.
            CHECK(alpine_height_pm(t, 800, false) >= alpine_height_pm(t, -800, false));
        }
    }
    CHECK(alpine_height_pm(830, 800, false) > alpine_height_pm(830, -800, false));
    CHECK(alpine_height_pm(ALP_TREE_LINE_T + ALP_SHRUB_LIFT / 2, 0, true) > 0);
    // Stunted towards the line.
    CHECK(alpine_scale_pm(ALP_STUNT_T0) == 1000);
    CHECK(alpine_scale_pm(ALP_TREE_LINE_T) == 1000 - ALP_STUNT_PM);
}

TEST_CASE("U243 the tree line wanders: lower on ridges and north faces, higher in hollows, never a contour") {
    AlpineAt a;
    a.t = 800;
    const std::int32_t plain = alpine_t_eff(a, 7, 1000, 1000);
    a.shelter = 1000;
    CHECK(alpine_t_eff(a, 7, 1000, 1000) == plain - ALP_WANDER_SHELTER);
    a.shelter = -1000;
    a.north = 1000;
    CHECK(alpine_t_eff(a, 7, 1000, 1000) == plain + ALP_WANDER_SHELTER + ALP_WANDER_NORTH);
    // Along one contour (t fixed) the noise moves the line by up to ALP_WANDER_NOISE.
    AlpineAt b;
    b.t = 800;
    std::int32_t lo = 10000, hi = -10000;
    for (int x = 0; x < 4000; x += 16) {
        const std::int32_t te = alpine_t_eff(b, 7, x, 2000);
        lo = std::min(lo, te);
        hi = std::max(hi, te);
    }
    CHECK(hi - lo > ALP_WANDER_NOISE / 2);
    CHECK(hi - lo <= 2 * ALP_WANDER_NOISE);
}

TEST_CASE("U244 trees on the cone: per height band, none past the slope limit, on water, on scree or above the line") {
    const Cone c = make_cone(true);
    const VegetationInputs off = cone_inputs(c, false, false);
    const VegetationInputs on = cone_inputs(c, true, true);
    std::array<std::uint64_t, 4> before{}, after{};
    std::uint64_t scree_quadrant = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (const Candidate& cand : place_candidates(pass == 0 ? off : on, 0, 0, c.n, c.n)) {
            const std::size_t k = cell_of(c, cand.instance);
            const AlpineAt a = alpine_at(c.frame, static_cast<std::int64_t>(std::floor(cand.instance.x)) + 8 * c.n,
                                         static_cast<std::int64_t>(std::floor(cand.instance.z)) + 8 * c.n);
            if (cand.kind > 1 || a.m < 500) {
                continue;
            }
            ++(pass == 0 ? before : after)[static_cast<std::size_t>(std::min(3, a.t / 250))];
            if (pass == 1) {
                CHECK(c.water[k] == 0);
                CHECK(ground_drawn_slope(c.field, cand.instance.x, cand.instance.z) < 1.001f);
                CHECK(cand.instance.alpine - 1 < ALP_TREE_LINE_T);
                CHECK(cand.instance.alpine > 0);
                const int xm = static_cast<int>(cand.instance.x) + 8 * c.n;
                const int zm = static_cast<int>(cand.instance.z) + 8 * c.n;
                scree_quadrant += (xm < 8 * c.n - 2 && zm < 8 * c.n - 2) ? 1u : 0u;
            }
        }
    }
    MESSAGE("trees per quarter before " << before[0] << " " << before[1] << " " << before[2] << " " << before[3] << ", after " << after[0]
                                        << " " << after[1] << " " << after[2] << " " << after[3]);
    CHECK(scree_quadrant == 0);
    // More trees up the mountain, thinning with height, few in the top quarter.
    CHECK(after[1] > after[2]);
    CHECK(after[2] > after[3]);
    CHECK(after[1] + after[2] > before[1] + before[2]);
    const std::uint64_t all = after[0] + after[1] + after[2] + after[3];
    CHECK(after[3] * 50 < all);
    // The cliff ring (drawn slope over 43 degrees) carries none: checked per tree above.
}

TEST_CASE("U245 the snow line: lowered by a tenth of the mountain, irregular, none on steep faces") {
    const Cone c = make_cone(false);
    const std::size_t top = 256u * 512u + 256u;
    const std::int64_t H = static_cast<std::int64_t>(c.frame.summit_dm[top]) - c.frame.foot_dm[top];
    const std::int32_t off = snow_temperature_offset(c.frame, top);
    // A tenth of the height (plus the aspect and shelter terms) at 6.5 C per km.
    const std::int64_t tenth = H * SNOW_LOWER_PM / 1000 * SNOW_LAPSE_PER_10KM_DM / 10000;
    CHECK(off <= 0);
    CHECK(-off >= tenth - tenth * (SNOW_SHELTER_PM + 10) / SNOW_LOWER_PM);
    CHECK(-off <= tenth + tenth * (SNOW_NORTH_PM + SNOW_SHELTER_PM + 10) / SNOW_LOWER_PM);
    // Lowering the line puts snow on more cells.
    const std::vector<std::int16_t> temperature(512u * 512u, -5);  // -0.5 C: just above the line
    GroundCells cells = c.cells;
    lower_snow_line(c.frame, 512, c.elevation, temperature, cells);
    std::uint64_t more = 0;
    for (std::size_t k = 0; k < cells.snow_line.size(); ++k) {
        CHECK(cells.snow_line[k] >= c.cells.snow_line[k]);
        more += cells.snow_line[k] > 0 ? 1u : 0u;
    }
    CHECK(more > 0);
    // The fine edge: hollows hold more snow, ridges less; none past 50 degrees drawn.
    CHECK(fine_snow_blend(128, 1, 100, 100, 1500, 0) > fine_snow_blend(128, 1, 100, 100, 0, 0));
    CHECK(fine_snow_blend(128, 1, 100, 100, -1500, 0) < fine_snow_blend(128, 1, 100, 100, 0, 0));
    CHECK(fine_snow_blend(255, 1, 100, 100, 0, SNOW_DRAWN_NONE) == 0);
    CHECK(fine_snow_blend(0, 1, 100, 100, 1500, 0) == 0);
    std::int64_t lo = 255, hi = 0;
    for (int x = 0; x < 2000; x += 4) {
        const std::int64_t b = fine_snow_blend(128, 1, x, 77, 0, 0);
        lo = std::min(lo, b);
        hi = std::max(hi, b);
    }
    CHECK(hi - lo > SNOW_PATCH_SHIFT / 2);  // patchy at its lower edge
}

TEST_CASE("U246 forest floor under the mountain forest; bare ground read from the control") {
    const Cone c = make_cone(false);
    // Half way up on a gentle slope: full soil; past the tree line or on a cliff: none.
    // The cone's flank is 1.25 world (0.5 drawn at 0.4): full soil half way up; none on a vertex face past 75 degrees.
    CHECK(alpine_soil_pm(c.frame, 42, 16 * 256 + 16 * 45, 16 * 256, 400, 500) == 1000);
    CHECK(alpine_soil_pm(c.frame, 42, 16 * 256 + 16 * 45, 16 * 256, 400, 4000) == 0);
    // At relief 1 the flank is 51 degrees drawn: none.
    CHECK(alpine_soil_pm(c.frame, 42, 16 * 256 + 16 * 45, 16 * 256, 1000, 500) == 0);
    CHECK(alpine_soil_pm(c.frame, 42, 16 * 256, 16 * 256, 400, 300) == 0);
    CHECK(control_bare_pm((1u << 27) | (17u << 22) | (255u << 14)) == 1000);
    CHECK(control_bare_pm((2u << 27) | (11u << 22) | (0u << 14)) == 0);
    CHECK(control_bare_pm((11u << 27) | (2u << 22) | (51u << 14)) == 800);
    CHECK(control_bare_pm((1u << 27) | (12u << 22) | (100u << 14)) == 784);  // snow counts double
}

TEST_CASE("U247 mountain trees take their class and species from the relative height") {
    Instance it;
    it.ground = 9;
    it.alpine = static_cast<std::int16_t>(ALP_MONTANE_T + 10 + 1);
    it.elevation_dm = 20000;
    CHECK(place_class(it, COAST_NONE) == PlaceClass::M);
    it.alpine = static_cast<std::int16_t>(ALP_ALPINE_T + 1);
    CHECK(place_class(it, COAST_NONE) == PlaceClass::A);
    it.alpine = 0;
    CHECK(place_class(it, COAST_NONE) == PlaceClass::A);  // as before: the alpine ground
    // Near the line: small pine, young spruce and dead conifers only.
    SpeciesContext ctx;
    ctx.mask = 0xFFFFFFFFu;
    it.alpine = static_cast<std::int16_t>(ALP_STUNTED_T + 50 + 1);
    for (std::uint64_t h = 1; h < 400; ++h) {
        it.hash = mix64(h);
        it.stand = static_cast<std::uint32_t>(mix64(h * 7));
        const SpeciesPick p = species_draw_v9(1, it, PlaceClass::A, 0, ctx);
        CHECK((p.slot == 13 || p.slot == 4 || p.slot == 27 || p.slot == 28 || p.slot == 19));
    }
}
