#include "terrain/cover.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <limits>

#include "terrain/bog.hpp"
#include "terrain/corruption.hpp"
#include "terrain/detail.hpp"
#include "terrain/rock_footprint.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped::terrain {

// 4.1, tuned once against A1 and A8 (README, V3D-08). Columns c0 to c5.
const std::array<std::array<std::uint32_t, COVER_KIND_COUNT>, GROUND_TYPE_COUNT> COVER_DENSITY = {{
    {0, 0, 0, 0, 0, 0},            // 0 unknown
    {2560, 0, 0, 0, 0, 26},        // 1 grassland (second tuning round: 1536 -> 2560, then cover_patch)
    {205, 0, 307, 1024, 154, 51},  // 2 forest floor
    {410, 0, 614, 614, 102, 0},    // 3 carr
    {1536, 0, 0, 0, 0, 0},         // 4 marsh
    {1229, 0, 0, 0, 0, 0},         // 5 fen
    {0, 1843, 0, 0, 0, 102},       // 6 steppe
    {410, 410, 0, 0, 51, 205},     // 7 heath
    {1229, 0, 102, 0, 0, 205},     // 8 moor
    {102, 0, 0, 0, 0, 1024},       // 9 scree
    {0, 205, 0, 0, 102, 307},      // 10 waste
    {0, 0, 0, 0, 0, 0},            // 11 rock
    {0, 0, 0, 0, 0, 0},            // 12 snow
    {0, 0, 0, 0, 0, 0},            // 13
    {0, 0, 0, 0, 0, 0},            // 14 shore
    {0, 0, 0, 0, 0, 0},            // 15
    {0, 0, 0, 0, 0, 0},            // 16
}};

const std::array<CoverSize, COVER_KIND_COUNT> COVER_SIZE = {{{600, 1400}, {600, 1400}, {700, 1300}, {800, 1200}, {800, 1200}, {400, 1600}}};

NearParams cover_params(double radius, double lead) {
    NearParams p;
    p.radius = radius + lead;
    p.hysteresis = 32.0;
    p.max_in_flight = 4;
    p.max_attach_cells = 4;
    p.max_drop_cells = 16;
    p.max_attach_instances = 16384;
    p.cell_m = COVER_CELL_M;
    p.visible_max = static_cast<double>(COVER_END) * radius / COVER_RADIUS_DEFAULT + 16.0;
    return p;
}

namespace {

std::size_t at(int n, int x, int y) {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
}

}  // namespace

CoverGround cover_ground_at(const CoverInputs& in, double X, double Z) {
    CoverGround g;
    const GroundField& field = *in.field;
    const int v = field.layout.n;
    const double s = static_cast<double>(field.layout.spacing);
    const double o = static_cast<double>(field.layout.origin);
    // The nearest field vertex, round half up.
    const int xf = std::clamp(static_cast<int>(std::floor((X - o) / s + 0.5)), 0, v - 1);
    const int yf = std::clamp(static_cast<int>(std::floor((Z - o) / s + 0.5)), 0, v - 1);
    const bool fine_control = in.control.size() == static_cast<std::size_t>(v) * static_cast<std::size_t>(v);
    if (fine_control) {
        const std::uint32_t c = in.control[at(v, xf, yf)];
        g.base = static_cast<std::uint8_t>((c >> 27) & 0x1Fu);
        g.overlay = static_cast<std::uint8_t>((c >> 22) & 0x1Fu);
        g.blend = static_cast<std::uint8_t>((c >> 14) & 0xFFu);
    }
    // The coarse cell of the point.
    const Layout& L = *in.layout;
    const int n = L.n;
    const int cx = std::clamp(static_cast<int>(std::floor((X - static_cast<double>(L.origin)) / 16.0 + 0.5)), 0, n - 1);
    const int cy = std::clamp(static_cast<int>(std::floor((Z - static_cast<double>(L.origin)) / 16.0 + 0.5)), 0, n - 1);
    const std::size_t c = at(n, cx, cy);
    g.painted = in.cells->painted[c];
    g.water = in.water.empty() ? 0 : in.water[c];
    if (in.river_cells && g.water == 1) {
        g.water = 0;  // V3D-12: river cells hold cover; the water filter keeps it out of the stream
    }
    g.land = in.elevation[c] > 0;
    if (!fine_control) {
        g.base = in.cells->type[c];
    }
    g.rock = in.rock_look && !in.cells->rock_variant.empty() ? in.cells->rock_variant[c] : 11;
    // Slope: the larger |dh| to the four neighbours, cm per m; on the
    // world's heights (--relief changes the shape drawn, not the cover); with
    // the rock relief (V3D-13 4.4) the world-equivalent field.
    const float h = world_equiv_vertex(field, xf, yf);
    float dmax = 0.0f;
    const int nx[4] = {std::max(xf - 1, 0), std::min(xf + 1, v - 1), xf, xf};
    const int ny[4] = {yf, yf, std::max(yf - 1, 0), std::min(yf + 1, v - 1)};
    for (int k = 0; k < 4; ++k) {
        dmax = std::max(dmax, std::fabs(world_equiv_vertex(field, nx[k], ny[k]) - h));
    }
    g.slope_cm = static_cast<std::int32_t>(std::lround(static_cast<double>(dmax) * 100.0 / s));
    if (in.plan != nullptr) {
        const DetailPlan& p = *in.plan;
        g.R = p.factors.rough.empty() ? 0 : p.factors.rough[c];
        g.mw = p.factors.mw.empty() ? 0 : p.factors.mw[c];
        const auto xm = static_cast<std::int64_t>(std::floor(X - static_cast<double>(L.origin)));
        const auto zm = static_cast<std::int64_t>(std::floor(Z - static_cast<double>(L.origin)));
        g.calm = 1000 - pad_noise_factor(p, std::max<std::int64_t>(0, xm), std::max<std::int64_t>(0, zm));
    }
    return g;
}

namespace {

// 4.2's modifiers on a base density (kind 5, stones, gains with R).
std::uint32_t expected_from(const CoverGround& g, int kind, std::uint32_t base_q8, int density_pm) {
    const bool rock_or_snow = g.overlay == 11 || g.overlay == 12 || g.overlay == 15 || g.overlay == 16;
    if (rock_or_snow && g.blend >= 128 && kind != 5) {
        return 0;
    }
    const auto base = static_cast<std::int64_t>(base_q8);
    const std::int64_t fs = std::clamp<std::int64_t>(1000 - (static_cast<std::int64_t>(g.slope_cm) - 47) * 1000 / 37, 0, 1000);
    const std::int64_t fo = g.overlay == 12 ? (255 - static_cast<std::int64_t>(g.blend)) * 1000 / 255 : 1000;
    const std::int64_t fr = kind == 5 ? 1000 + 2 * static_cast<std::int64_t>(g.R) : 1000 - static_cast<std::int64_t>(g.R) / 2;
    const std::int64_t fp = 1000 - static_cast<std::int64_t>(g.calm);
    std::int64_t e = base * fs / 1000;
    e = e * fo / 1000;
    e = e * std::max<std::int64_t>(0, fr) / 1000;
    e = e * std::max<std::int64_t>(0, fp) / 1000;
    e = e * std::clamp(density_pm, 0, 2000) / 1000;
    return static_cast<std::uint32_t>(std::max<std::int64_t>(0, e));
}

bool cover_ground_ok(const CoverGround& g) { return g.base >= 1 && g.base <= 10 && g.painted == 0 && g.water == 0 && g.land; }

}  // namespace

std::uint32_t cover_expected(const CoverGround& g, int kind, int density_pm) {
    if (kind < 0 || kind >= COVER_KIND_COUNT || !cover_ground_ok(g)) {
        return 0;
    }
    return expected_from(g, kind, COVER_DENSITY[g.base][static_cast<std::size_t>(kind)], density_pm);
}

// V3D-09 3.4: c0 to c5 as COVER_DENSITY, then c6 and c7.
const std::array<std::array<std::uint32_t, COVER_KIND_COUNT_V9>, GROUND_TYPE_COUNT> COVER_DENSITY_V9 = [] {
    std::array<std::array<std::uint32_t, COVER_KIND_COUNT_V9>, GROUND_TYPE_COUNT> t{};
    for (std::size_t g = 0; g < t.size(); ++g) {
        for (std::size_t k = 0; k < static_cast<std::size_t>(COVER_KIND_COUNT); ++k) {
            t[g][k] = COVER_DENSITY[g][k];
        }
    }
    t[1][6] = 1200;  // times the meadow factor (spec 205; tuning round 600; tune 2 1200)
    t[1][7] = 154;  // where the patch value >= 650
    t[2][6] = 77;
    t[3][6] = 26;
    t[3][7] = 102;
    t[4][7] = 410;
    t[5][7] = 410;
    t[6][6] = 26;
    t[8][6] = 77;
    // c8 bracken (times the altitude and bracken patch factors): forest
    // floor, heath and moor edges, a little into grassland and carr.
    t[1][8] = 26;
    t[2][8] = 154;
    t[3][8] = 38;
    t[7][8] = 154;
    t[8][8] = 77;
    // c9 ferns (times the wet and fern patch factors): shaded wet woods.
    t[2][9] = 38;
    t[3][9] = 102;
    // c10 reeds: wet ground alone; any land type 1 to 8 at a water's edge
    // (reed_edge_q8, the larger of the two). Times the reed patch factor.
    t[3][10] = 77;
    t[4][10] = 512;
    t[5][10] = 307;
    // c11 silver grass (times the silver patch factor): sparse tufts.
    t[1][11] = 13;
    t[6][11] = 13;
    t[7][11] = 20;
    t[8][11] = 8;
    return t;
}();

const std::array<CoverSize, COVER_KIND_COUNT_V9> COVER_SIZE_V9 = {
    {{600, 1400}, {600, 1400}, {700, 1300}, {800, 1200}, {800, 1200}, {400, 1600}, {700, 1300}, {700, 1300},
     {670, 1330}, {750, 1250}, {750, 1250}, {800, 1200}}};

int meadow_factor(int p) noexcept {
    if (p < 300 || p >= 700) {
        return 0;
    }
    if (p <= 500) {
        return (p - 300) * 2000 / 200;
    }
    return (700 - p) * 2000 / 200;
}

std::uint32_t cover_expected_v9(const CoverGround& g, int kind, int density_pm) {
    if (kind < 0 || kind >= COVER_KIND_COUNT_V9 || !cover_ground_ok(g)) {
        return 0;
    }
    return expected_from(g, kind, COVER_DENSITY_V9[g.base][static_cast<std::size_t>(kind)], density_pm);
}

std::vector<int> cover_cells_allowed(int kind, int ground, int cells) {
    std::vector<int> allowed;
    if (kind == 6) {
        switch (ground) {
            case 1: allowed = {0, 1, 2, 3, 4, 5, 6}; break;
            case 2: allowed = {4, 6}; break;
            case 3: allowed = {6}; break;
            case 6: allowed = {3, 4, 5}; break;
            case 8: allowed = {1, 2, 4}; break;
            default: break;
        }
    } else if (kind >= 8 && kind < COVER_KIND_COUNT_V9) {
        for (int c = 0; c < cells; ++c) {
            allowed.push_back(c);
        }
    } else if (kind == 2) {
        switch (ground) {
            case 2: allowed = {0, 1}; break;
            case 8: allowed = {1}; break;
            default: allowed = {0}; break;
        }
    }
    std::erase_if(allowed, [cells](int c) { return c >= cells; });
    return allowed;
}

std::uint64_t cover_tile_hash(std::uint64_t seed, int u, int v) noexcept {
    const std::uint64_t gkey = mix64(seed ^ COVER_KEY);
    return mix64(gkey ^ ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(u)) << 32) |
                         static_cast<std::uint64_t>(static_cast<std::uint32_t>(v))));
}

namespace {

float lattice(std::uint64_t key, std::int64_t i, std::int64_t j) noexcept {
    const std::uint64_t h = mix64(key ^ ((static_cast<std::uint64_t>(i) << 32) ^ (static_cast<std::uint64_t>(j) & 0xFFFFFFFFull)));
    return static_cast<float>(h >> 40) / 16777216.0f;
}

float value_noise(std::uint64_t key, float x, float z) noexcept {
    const float fx = std::floor(x);
    const float fz = std::floor(z);
    const auto i = static_cast<std::int64_t>(fx);
    const auto j = static_cast<std::int64_t>(fz);
    float tx = x - fx;
    float tz = z - fz;
    tx = tx * tx * (3.0f - 2.0f * tx);
    tz = tz * tz * (3.0f - 2.0f * tz);
    const float a = lattice(key, i, j) + (lattice(key, i + 1, j) - lattice(key, i, j)) * tx;
    const float b = lattice(key, i, j + 1) + (lattice(key, i + 1, j + 1) - lattice(key, i, j + 1)) * tx;
    return a + (b - a) * tz;
}

}  // namespace

int cover_patch(std::uint64_t seed, float X, float Z) noexcept {
    const std::uint64_t key = mix64(seed ^ COVER_PATCH_KEY);
    const float v = 0.7f * value_noise(key, X / COVER_PATCH_M, Z / COVER_PATCH_M) +
                    0.3f * value_noise(mix64(key), 3.0f * X / COVER_PATCH_M, 3.0f * Z / COVER_PATCH_M);
    // Value noise piles up near the middle; stretch it so bare spots and thick stands both occur.
    const float s = std::clamp(0.5f + (v - 0.5f) * 2.4f, 0.0f, 1.0f);
    return static_cast<int>(std::lround(s * 1000.0f));
}

int cover_patch_density(int p) noexcept {
    p = std::clamp(p, 0, 1000);
    if (p < 150) {
        return 0;
    }
    if (p < 350) {
        return (p - 150) * 600 / 200;
    }
    if (p < 650) {
        return 600 + (p - 350) * 700 / 300;
    }
    return 1300 + (p - 650) * 1300 / 350;
}

int cover_patch_height(int p) noexcept { return 600 + std::clamp(p, 0, 1000) * 1000 / 1000; }

int cover_patch_keyed(std::uint64_t seed, std::uint64_t key, float lattice_m, float X, float Z) noexcept {
    const std::uint64_t k = mix64(seed ^ key);
    const float v = 0.7f * value_noise(k, X / lattice_m, Z / lattice_m) +
                    0.3f * value_noise(mix64(k), 3.0f * X / lattice_m, 3.0f * Z / lattice_m);
    const float s = std::clamp(0.5f + (v - 0.5f) * 2.4f, 0.0f, 1.0f);
    return static_cast<int>(std::lround(s * 1000.0f));
}

namespace {

// Piecewise linear through (x, y) points, flat outside.
int ramp(int p, std::initializer_list<std::array<int, 2>> pts) noexcept {
    const std::array<int, 2>* prev = nullptr;
    for (const auto& q : pts) {
        if (p < q[0]) {
            if (prev == nullptr) {
                return q[1];
            }
            return (*prev)[1] + (p - (*prev)[0]) * (q[1] - (*prev)[1]) / (q[0] - (*prev)[0]);
        }
        prev = &q;
    }
    return prev != nullptr ? (*prev)[1] : 0;
}

}  // namespace

int bracken_patch_factor(int p) noexcept { return ramp(std::clamp(p, 0, 1000), {{450, 0}, {750, 2000}, {1000, 2500}}); }
int fern_patch_factor(int p) noexcept { return ramp(std::clamp(p, 0, 1000), {{400, 0}, {800, 2000}}); }
int reed_patch_factor(int p) noexcept { return ramp(std::clamp(p, 0, 1000), {{250, 0}, {450, 1000}, {800, 1600}}); }
int silver_patch_factor(int p) noexcept { return ramp(std::clamp(p, 0, 1000), {{350, 0}, {900, 3000}}); }
int bracken_altitude_factor(int e) noexcept { return ramp(e, {{4000, 1000}, {9000, 0}}); }

FreshWater fresh_water_near(const CoverInputs& in, double X, double Z, int reach) {
    FreshWater w;
    if (in.water.empty()) {
        return w;
    }
    const Layout& L = *in.layout;
    const int n = L.n;
    const int cx = std::clamp(static_cast<int>(std::floor((X - static_cast<double>(L.origin)) / 16.0 + 0.5)), 0, n - 1);
    const int cy = std::clamp(static_cast<int>(std::floor((Z - static_cast<double>(L.origin)) / 16.0 + 0.5)), 0, n - 1);
    for (int r = 1; r <= reach; ++r) {
        for (int y = cy - r; y <= cy + r; ++y) {
            for (int x = cx - r; x <= cx + r; ++x) {
                if ((std::abs(x - cx) != r && std::abs(y - cy) != r) || x < 0 || y < 0 || x >= n || y >= n) {
                    continue;
                }
                const std::size_t c = at(n, x, y);
                const std::uint8_t t = in.water[c];
                if (t != 1 && t != 2) {
                    continue;
                }
                const std::int32_t e = in.elevation[c];
                const std::int32_t d = (t == 2 && !in.water_depth.empty()) ? static_cast<std::int32_t>(in.water_depth[c]) : 0;
                w.ring = r;
                w.level = static_cast<float>(relief_mm(e + d)) / 1000.0f;  // relief metres (e and d land units)
                return w;
            }
        }
    }
    return w;
}

int fern_wet_factor(int ring) noexcept {
    static constexpr std::array<int, 3> W = {1000, 667, 333};
    return ring >= 1 && ring <= 3 ? 1000 + 3000 * W[static_cast<std::size_t>(ring - 1)] / 1000 : 1000;
}

std::uint32_t reed_edge_q8(const CoverGround& g, int ring, float dh, bool open) noexcept {
    static constexpr std::array<std::int64_t, 3> R = {1000, 550, 200};
    if (ring < 1 || ring > 3 || g.base < 1 || g.base > 8 || (open && reed_wood_type(g.base))) {
        return 0;
    }
    const auto dcm = static_cast<int>(std::lround(static_cast<double>(dh) * 100.0));
    const std::int64_t fh = dcm < -60 ? 0 : ramp(dcm, {{50, 1000}, {150, 0}});
    const std::int64_t ff = ramp(g.slope_cm, {{15, 1000}, {35, 0}});
    // Under trees (forest floor) a bank keeps a quarter: reeds want light.
    const std::int64_t fg = g.base == 2 ? 250 : 1000;
    return static_cast<std::uint32_t>(768 * R[static_cast<std::size_t>(ring - 1)] / 1000 * fh / 1000 * ff / 1000 * fg / 1000);
}

float cover_jitter(std::uint64_t draw) noexcept { return static_cast<float>(2 * (draw >> 57) + 1) / 128.0f - 1.0f; }

namespace {

// Headset feedback 3 (N): no cover instance stands where a boulder's body
// covers the ground (rock_footprint.hpp); the others keep their draws.
template <class Lists>
void drop_under_rocks(const CoverInputs& in, int i, int j, Lists& out) {
    if (in.water_filter != nullptr && in.water_filter->on()) {
        // V3D-12 4.3.
        for (std::size_t k = 0; k < out.size(); ++k) {
            const FilterKind kind = k == 10 ? FilterKind::reed : FilterKind::cover;
            std::erase_if(out[k], [&in, kind](const CoverInstance& c) { return !in.water_filter->keep(kind, c.x, c.z); });
        }
    }
    if (in.rocks == nullptr || !in.rocks->on()) {
        return;
    }
    // Cover cell (i, j) spans terrain cells 2i to 2i + 2 (by nearest centre);
    // a boulder reaches one cell beyond its own.
    const RockIndex rocks(*in.rocks, 2 * i - 1, 2 * j - 1, 2 * i + 4, 2 * j + 4);
    if (rocks.size() == 0) {
        return;
    }
    for (auto& list : out) {
        std::erase_if(list, [&rocks](const CoverInstance& c) { return rocks.covers(c.x, c.z, COVER_ROCK_MARGIN_M); });
    }
}

template <class Lists>
void drop_bog_under_rocks(const CoverInputs& in, int i, int j, Lists& out) {
    if (in.water_filter != nullptr && in.water_filter->on() && in.water_filter->stones != nullptr) {
        for (auto& list : out) {
            std::erase_if(list, [&in](const CoverInstance& c) { return in.water_filter->stones->covers(c.x, c.z, 0.10f); });
        }
    }
    if (in.rocks == nullptr || !in.rocks->on()) {
        return;
    }
    const RockIndex rocks(*in.rocks, 2 * i - 1, 2 * j - 1, 2 * i + 4, 2 * j + 4);
    if (rocks.size() == 0) {
        return;
    }
    for (auto& list : out) {
        std::erase_if(list, [&rocks](const CoverInstance& c) { return rocks.covers(c.x, c.z, COVER_ROCK_MARGIN_M); });
    }
}

}  // namespace

std::array<std::vector<CoverInstance>, COVER_KIND_COUNT> cover_candidates(const CoverInputs& in, int i, int j) {
    std::array<std::vector<CoverInstance>, COVER_KIND_COUNT> out;
    const int N = in.layout->n;
    const int tiles = 8 * N;
    const int u0 = std::clamp(COVER_CELL_TILES * i, 0, tiles);
    const int u1 = std::clamp(COVER_CELL_TILES * i + COVER_CELL_TILES, 0, tiles);
    const int v0 = std::clamp(COVER_CELL_TILES * j, 0, tiles);
    const int v1 = std::clamp(COVER_CELL_TILES * j + COVER_CELL_TILES, 0, tiles);
    const float lo = -8.0f * static_cast<float>(N);
    const float hi = 8.0f * static_cast<float>(N) - 16.0f;
    for (int v = v0; v < v1; ++v) {
        for (int u = u0; u < u1; ++u) {
            const float Xc = 2.0f * static_cast<float>(u) + 1.0f + lo;
            const float Zc = 2.0f * static_cast<float>(v) + 1.0f + lo;
            const CoverGround g = cover_ground_at(in, static_cast<double>(Xc), static_cast<double>(Zc));
            std::array<std::uint32_t, COVER_KIND_COUNT> e{};
            bool any = false;
            for (int k = 0; k < COVER_KIND_COUNT; ++k) {
                e[static_cast<std::size_t>(k)] = cover_expected(g, k, in.density_pm);
                any = any || e[static_cast<std::size_t>(k)] != 0;
            }
            if (!any) {
                continue;
            }
            const std::uint64_t ht = cover_tile_hash(in.seed, u, v);
            const int patch = cover_patch(in.seed, Xc, Zc);
            for (std::uint64_t k = 0; k < COVER_KIND_COUNT; ++k) {
                std::uint32_t ek = e[k];
                if (k <= 1) {
                    ek = static_cast<std::uint32_t>(static_cast<std::uint64_t>(ek) * static_cast<std::uint64_t>(cover_patch_density(patch)) / 1000u);
                }
                if (ek == 0) {
                    continue;
                }
                const std::uint64_t hc = mix64(ht + 64 * k);
                const std::uint32_t count = (ek >> 8) + ((hc & 0xFF) < (ek & 0xFF) ? 1u : 0u);
                const CoverSize sz = COVER_SIZE[k];
                for (std::uint64_t m = 0; m < count; ++m) {
                    const std::uint64_t h = mix64(ht + 64 * k + 1 + m);
                    const float X = Xc + cover_jitter(mix64(h ^ JITTER_KEY_X));
                    const float Z = Zc + cover_jitter(mix64(h ^ JITTER_KEY_Z));
                    if (X < lo || X > hi || Z < lo || Z > hi) {
                        continue;
                    }
                    CoverInstance c;
                    c.x = X;
                    c.z = Z;
                    c.yaw1024 = static_cast<std::uint16_t>((h >> 20) & 0x3FF);
                    const auto range = static_cast<std::uint64_t>(sz.max_pm - sz.min_pm);
                    c.scale_pm = static_cast<std::uint16_t>(static_cast<std::uint64_t>(sz.min_pm) + (range * ((h >> 30) & 0x3FF) + 511) / 1023);
                    if (k <= 1) {
                        c.scale_pm = static_cast<std::uint16_t>(static_cast<std::uint32_t>(c.scale_pm) * static_cast<std::uint32_t>(cover_patch_height(patch)) / 1000u);
                    }
                    c.tint = static_cast<std::uint8_t>((h >> 40) & 0xFF);
                    c.fade = static_cast<std::uint8_t>((h >> 48) & 0xFF);
                    c.ground = g.base;
                    c.y = k == 5 ? stone_settle_y(*in.field, X, Z, c.scale_pm) : ground_height(*in.field, X, Z) - 0.05f;
                    c.rock = k == 5 ? g.rock : 0;
                    out[k].push_back(c);
                }
            }
        }
    }
    drop_under_rocks(in, i, j, out);
    return out;
}

std::vector<float> cover_buffer(std::span<const CoverInstance> instances, const CoverTints& tints) {
    std::vector<float> out(20 * instances.size());
    float* p = out.data();
    for (const CoverInstance& in : instances) {
        const float s = static_cast<float>(in.scale_pm) / 1000.0f;
        const float a = static_cast<float>(in.yaw1024) * (6.28318530717958647692f / 1024.0f);
        const float c = std::cos(a);
        const float sn = std::sin(a);
        const float t = 0.8f + 0.4f * static_cast<float>(in.tint) / 255.0f;  // as built (spec 0.9 + 0.2 t)
        const auto& rgb = tints[std::min<std::size_t>(in.rock != 0 ? in.rock : in.ground, GROUND_TYPE_COUNT - 1)];
        // Tune 2: corrupted ground's cover darkens and greys as the colour map.
        const std::array<int, 3> bf = in.blight > 0 ? corruption_colour_factor(4 * static_cast<int>(in.blight)) : std::array<int, 3>{1000, 1000, 1000};
        p[0] = s * c;
        p[1] = 0.0f;
        p[2] = s * sn;
        p[3] = in.x;
        p[4] = 0.0f;
        p[5] = s;
        p[6] = 0.0f;
        p[7] = in.y;
        p[8] = -(s * sn);
        p[9] = 0.0f;
        p[10] = s * c;
        p[11] = in.z;
        std::array<float, 3> col = {rgb[0] * t * static_cast<float>(bf[0]) / 1000.0f, rgb[1] * t * static_cast<float>(bf[1]) / 1000.0f,
                                    rgb[2] * t * static_cast<float>(bf[2]) / 1000.0f};
        if (in.brown > 0) {
            // c8 to c11 under corruption: towards a dead-bracken brown of the same luminance.
            const float lum = 0.2126f * col[0] + 0.7152f * col[1] + 0.0722f * col[2];
            const std::array<float, 3> brown = {1.35f * lum, 1.0f * lum, 0.55f * lum};
            const float w = 0.85f * static_cast<float>(in.brown) / 255.0f;
            for (std::size_t q = 0; q < 3; ++q) {
                col[q] += (brown[q] - col[q]) * w;
            }
        }
        p[12] = col[0];
        p[13] = col[1];
        p[14] = col[2];
        p[15] = 1.0f;
        p[16] = static_cast<float>(in.fade) / 255.0f;
        p[17] = static_cast<float>(in.tint) / 255.0f;
        p[18] = static_cast<float>(in.cell) / 8.0f;
        p[19] = 0.0f;
        p += 20;
    }
    return out;
}

float cover_keep(float d, float cut, float full, float end) noexcept {
    const float keep = std::clamp((end - d) / (end - full), 0.0f, 1.0f);
    return std::clamp((keep - cut) * 8.0f, 0.0f, 1.0f);
}


std::array<std::vector<CoverInstance>, COVER_KIND_COUNT_V9> cover_candidates_v9(const CoverInputs& in, int i, int j, const CoverV9& v9) {
    std::array<std::vector<CoverInstance>, COVER_KIND_COUNT_V9> out;
    const int N = in.layout->n;
    const int tiles = 8 * N;
    const int u0 = std::clamp(COVER_CELL_TILES * i, 0, tiles);
    const int u1 = std::clamp(COVER_CELL_TILES * i + COVER_CELL_TILES, 0, tiles);
    const int v0 = std::clamp(COVER_CELL_TILES * j, 0, tiles);
    const int v1 = std::clamp(COVER_CELL_TILES * j + COVER_CELL_TILES, 0, tiles);
    const float lo = -8.0f * static_cast<float>(N);
    const float hi = 8.0f * static_cast<float>(N) - 16.0f;
    const Layout& L = *in.layout;
    // Round 2: the trees standing over this cover cell (kinds 0 and 1 of the
    // terrain cells around it), found the first time a tile could hold reeds.
    std::vector<std::array<float, 2>> canopy;
    bool canopy_done = false;
    auto under_canopy = [&](float X, float Z) {
        if (in.trees == nullptr) {
            return false;
        }
        if (!canopy_done) {
            canopy_done = true;
            auto cell = [&L](float p) { return static_cast<int>(std::floor((static_cast<double>(p) - static_cast<double>(L.origin)) / 16.0)); };
            const float X0 = 2.0f * static_cast<float>(u0) + lo;
            const float X1 = 2.0f * static_cast<float>(u1) + lo;
            const float Z0 = 2.0f * static_cast<float>(v0) + lo;
            const float Z1 = 2.0f * static_cast<float>(v1) + lo;
            for (const Candidate& c : place_candidates(*in.trees, cell(X0) - 1, cell(Z0) - 1, cell(X1) + 2, cell(Z1) + 2)) {
                if (c.kind == 0 || c.kind == 1) {
                    canopy.push_back({c.instance.x, c.instance.z});
                }
            }
        }
        constexpr float r2 = REED_CANOPY_M * REED_CANOPY_M;
        for (const auto& t : canopy) {
            const float dx = t[0] - X;
            const float dz = t[1] - Z;
            if (dx * dx + dz * dz <= r2) {
                return true;
            }
        }
        return false;
    };
    for (int v = v0; v < v1; ++v) {
        for (int u = u0; u < u1; ++u) {
            const float Xc = 2.0f * static_cast<float>(u) + 1.0f + lo;
            const float Zc = 2.0f * static_cast<float>(v) + 1.0f + lo;
            const CoverGround g = cover_ground_at(in, static_cast<double>(Xc), static_cast<double>(Zc));
            std::array<std::uint32_t, COVER_KIND_COUNT_V9> e{};
            std::uint32_t band7 = 0;
            std::uint32_t band10 = 0;
            bool any = band7 != 0;
            for (int k = 0; k < COVER_KIND_COUNT_V9; ++k) {
                e[static_cast<std::size_t>(k)] = cover_expected_v9(g, k, in.density_pm);
            }
            if (cover_ground_ok(g)) {
                // c8 to c11: their own factors (cover.hpp).
                const std::size_t cc = at(N, std::clamp(static_cast<int>(std::floor((static_cast<double>(Xc) - static_cast<double>(L.origin)) / 16.0 + 0.5)), 0, N - 1),
                                          std::clamp(static_cast<int>(std::floor((static_cast<double>(Zc) - static_cast<double>(L.origin)) / 16.0 + 0.5)), 0, N - 1));
                const FreshWater fw = fresh_water_near(in, static_cast<double>(Xc), static_cast<double>(Zc));
                auto scale = [](std::uint32_t q, int pm) {
                    return static_cast<std::uint32_t>(static_cast<std::uint64_t>(q) * static_cast<std::uint64_t>(std::max(0, pm)) / 1000u);
                };
                if (e[8] != 0) {
                    e[8] = scale(scale(e[8], bracken_altitude_factor(in.elevation[cc])),
                                 bracken_patch_factor(cover_patch_keyed(in.seed, BRACKEN_PATCH_KEY, BRACKEN_PATCH_M, Xc, Zc)));
                }
                if (e[9] != 0) {
                    e[9] = scale(scale(e[9], fern_wet_factor(fw.ring)),
                                 fern_patch_factor(cover_patch_keyed(in.seed, FERN_PATCH_KEY, FERN_PATCH_M, Xc, Zc)));
                }
                // V3D-14 r10 (6.12): with the bog plants on, the reeds at a
                // water's edge are theirs (one belt from the drawn waterline,
                // bog.hpp). The coarse rings' edge reeds started only at the
                // first land cell past a lake's coarse cell, so they left a bare
                // strip behind the waterline's belt and ended in the straight
                // lines of the 16 m cells (Paul's shot at 611 253).
                const bool ring_edge = !in.bog || in.bog_r9;
                const std::uint32_t edge =
                    ring_edge && fw.ring > 0 ? reed_edge_q8(g, fw.ring, world_equiv(*in.field, Xc, Zc) - fw.level, in.reeds_open) : 0u;
                std::uint32_t reed = std::max(COVER_DENSITY_V9[g.base][10], edge);
                if (in.reeds_open && reed != 0 &&
                    (reed_wood_type(g.base) || reed_wood_type(in.cells->type[cc]) || under_canopy(Xc, Zc))) {
                    reed = 0;  // round 2: open wet ground only
                }
                e[10] = reed == 0 ? 0u
                                  : scale(expected_from(g, 10, reed, in.density_pm),
                                          reed_patch_factor(cover_patch_keyed(in.seed, REED_PATCH_KEY, REED_PATCH_M, Xc, Zc)));
                if (e[11] != 0) {
                    e[11] = scale(e[11], silver_patch_factor(cover_patch_keyed(in.seed, SILVER_PATCH_KEY, SILVER_PATCH_M, Xc, Zc)));
                }
                // r9 (headset feedback 5, item 6): reeds and tall grass line a
                // slow stream across open ground, thinning smoothly to the
                // ground's own cover over BANK_BAND_END_M.
                if (in.water_filter != nullptr && in.water_filter->on() && !reed_wood_type(g.base)) {
                    const float bw = in.water_filter->bank_band(Xc, Zc);
                    if (bw > 0.0f) {
                        band7 = scale(static_cast<std::uint32_t>(std::lround(bw * static_cast<float>(BANK_TALL_Q8))), in.density_pm);
                        band10 = scale(static_cast<std::uint32_t>(std::lround(bw * static_cast<float>(BANK_REED_Q8))), in.density_pm);
                    }
                }
            }
            for (int k = 0; k < COVER_KIND_COUNT_V9; ++k) {
                any = any || e[static_cast<std::size_t>(k)] != 0;
            }
            any = any || band7 != 0 || band10 != 0;
            if (!any) {
                continue;
            }
            const std::uint64_t ht = cover_tile_hash(in.seed, u, v);
            const int patch = cover_patch(in.seed, Xc, Zc);
            // 7.4 at the tile's coarse cell (as cover_ground_at finds it).
            int c = 0;
            if (!v9.corruption.empty()) {
                const int cx = std::clamp(static_cast<int>(std::floor((static_cast<double>(Xc) - static_cast<double>(L.origin)) / 16.0 + 0.5)), 0, N - 1);
                const int cy = std::clamp(static_cast<int>(std::floor((static_cast<double>(Zc) - static_cast<double>(L.origin)) / 16.0 + 0.5)), 0, N - 1);
                const std::size_t ci = static_cast<std::size_t>(cy) * static_cast<std::size_t>(N) + static_cast<std::size_t>(cx);
                c = ci < v9.corruption.size() ? v9.corruption[ci] : 0;
            }
            for (std::uint64_t k = 0; k < static_cast<std::uint64_t>(COVER_KIND_COUNT_V9); ++k) {
                std::uint32_t ek = e[k];
                if (k <= 1) {
                    const int pd = c > 0 && patch < 150 + corruption_bare_raise(c) ? 0 : cover_patch_density(patch);
                    ek = static_cast<std::uint32_t>(static_cast<std::uint64_t>(ek) * static_cast<std::uint64_t>(pd) / 1000u);
                } else if ((k == 2 || k == 3 || k >= 8) && c > 0 && patch < 150 + corruption_bare_raise(c)) {
                    // Tune 2: the blight's bare patches take the forest floor's
                    // ferns and litter too.
                    ek = 0;
                } else if (k == 6 && g.base == 1) {
                    ek = static_cast<std::uint32_t>(static_cast<std::uint64_t>(ek) * static_cast<std::uint64_t>(meadow_factor(patch)) / 1000u);
                } else if (k == 7 && g.base == 1 && patch < COVER_TALL_PATCH) {
                    ek = 0;
                }
                // r9: the bank band, whatever the patches say.
                ek = std::max(ek, k == 7 ? band7 : (k == 10 ? band10 : 0u));
                if (ek == 0) {
                    continue;
                }
                const std::uint64_t hc = mix64(ht + 64 * k);
                const std::uint32_t count = (ek >> 8) + ((hc & 0xFF) < (ek & 0xFF) ? 1u : 0u);
                const CoverSize sz = COVER_SIZE_V9[k];
                std::vector<int> allowed;
                if (k == 2 || k == 6 || k >= 8) {
                    allowed = cover_cells_allowed(static_cast<int>(k), g.base, v9.cells[k]);
                }
                for (std::uint64_t m = 0; m < count; ++m) {
                    const std::uint64_t h = mix64(ht + 64 * k + 1 + m);
                    const float X = Xc + cover_jitter(mix64(h ^ JITTER_KEY_X));
                    const float Z = Zc + cover_jitter(mix64(h ^ JITTER_KEY_Z));
                    if (X < lo || X > hi || Z < lo || Z > hi) {
                        continue;
                    }
                    CoverInstance ci;
                    ci.x = X;
                    ci.z = Z;
                    ci.yaw1024 = static_cast<std::uint16_t>((h >> 20) & 0x3FF);
                    const auto range = static_cast<std::uint64_t>(sz.max_pm - sz.min_pm);
                    ci.scale_pm = static_cast<std::uint16_t>(static_cast<std::uint64_t>(sz.min_pm) + (range * ((h >> 30) & 0x3FF) + 511) / 1023);
                    if (k <= 1) {
                        ci.scale_pm = static_cast<std::uint16_t>(static_cast<std::uint32_t>(ci.scale_pm) * static_cast<std::uint32_t>(cover_patch_height(patch)) / 1000u);
                    }
                    ci.tint = static_cast<std::uint8_t>((h >> 40) & 0xFF);
                    ci.fade = static_cast<std::uint8_t>((h >> 48) & 0xFF);
                    ci.ground = g.base;
                    ci.blight = static_cast<std::uint8_t>(std::clamp(c / 4, 0, 250));
                    if (!allowed.empty()) {
                        ci.cell = static_cast<std::uint8_t>(allowed[static_cast<std::size_t>((h >> 56) % allowed.size())]);
                    }
                    ci.y = k == 5 ? stone_settle_y(*in.field, X, Z, ci.scale_pm) : ground_height(*in.field, X, Z) - 0.05f;
                    ci.rock = k == 5 ? g.rock : 0;
                    std::size_t kind = k;
                    if (c > 0 && k == 0 && corruption_draw(h, CORRUPT_DRY) < static_cast<std::uint32_t>(corruption_dry_share(c))) {
                        kind = 1;  // dry grass, at the same place and size
                    }
                    if (c > 0 && k == 6 && corruption_draw(h, CORRUPT_FLOWER) >= static_cast<std::uint32_t>(corruption_flower_keep(c))) {
                        continue;  // flowers gone
                    }
                    if (c > 0 && k >= 8) {
                        // Ferns, reeds and tall grasses thin out and brown.
                        const int dry = corruption_dry_share(c);
                        if (corruption_draw(h, CORRUPT_THIN) < static_cast<std::uint32_t>(dry * 7 / 10)) {
                            continue;
                        }
                        ci.brown = static_cast<std::uint8_t>(dry * 255 / 1000);
                    }
                    out[kind].push_back(ci);
                }
            }
        }
    }
    drop_under_rocks(in, i, j, out);
    if (in.bog) {
        // V3D-14 6.12: the bog plants, after the others (so with the option
        // off nothing changes); out of boulders and stones, but not out of
        // the water's margin.
        std::array<std::vector<CoverInstance>, COVER_KIND_COUNT_V9> bog;
        append_bog_plants(in, i, j, v9, under_canopy, bog);
        drop_bog_under_rocks(in, i, j, bog);
        for (std::size_t k = 0; k < bog.size(); ++k) {
            out[k].insert(out[k].end(), bog[k].begin(), bog[k].end());
        }
    }
    return out;
}

NearGrid build_cover_grid(const Layout& coarse, const GroundField& field) {
    NearGrid grid;
    const int N = coarse.n;
    grid.m = N / 2;
    const int m = grid.m;
    grid.boxes.resize(static_cast<std::size_t>(m) * static_cast<std::size_t>(m));
    const int v = field.layout.n;
    const double s = static_cast<double>(field.layout.spacing);
    const double o = static_cast<double>(field.layout.origin);
    for (int j = 0; j < m; ++j) {
        for (int i = 0; i < m; ++i) {
            NearBox& b = grid.boxes[static_cast<std::size_t>(j) * static_cast<std::size_t>(m) + static_cast<std::size_t>(i)];
            b.x0 = -8.0 * N + COVER_CELL_M * i;
            b.x1 = b.x0 + COVER_CELL_M;
            b.z0 = -8.0 * N + COVER_CELL_M * j;
            b.z1 = b.z0 + COVER_CELL_M;
            const int xa = std::clamp(static_cast<int>(std::floor((b.x0 - o) / s)) - 1, 0, v - 1);
            const int xb = std::clamp(static_cast<int>(std::ceil((b.x1 - o) / s)) + 1, 0, v - 1);
            const int ya = std::clamp(static_cast<int>(std::floor((b.z0 - o) / s)) - 1, 0, v - 1);
            const int yb = std::clamp(static_cast<int>(std::ceil((b.z1 - o) / s)) + 1, 0, v - 1);
            float lo = std::numeric_limits<float>::max();
            float hi = std::numeric_limits<float>::lowest();
            for (int y = ya; y <= yb; ++y) {
                for (int x = xa; x <= xb; ++x) {
                    const float h = field.heights[at(v, x, y)];
                    lo = std::min(lo, h);
                    hi = std::max(hi, h);
                }
            }
            b.bot = static_cast<double>(lo) - COVER_BOX_BELOW;
            b.top = static_cast<double>(hi) + COVER_BOX_ABOVE;
        }
    }
    return grid;
}


float stone_settle_y(const GroundField& field, float X, float Z, std::uint16_t scale_pm) {
    const float s = static_cast<float>(scale_pm) / 1000.0f;
    const float r = STONE_FOOT_R_M * s;
    float g = ground_height(field, X, Z);
    g = std::min(g, ground_height(field, X + r, Z));
    g = std::min(g, ground_height(field, X - r, Z));
    g = std::min(g, ground_height(field, X, Z + r));
    g = std::min(g, ground_height(field, X, Z - r));
    return g - STONE_SINK_M * s;
}

PlainMesh cluster_mesh(const PlainMesh& in, int grid) {
    PlainMesh out;
    if (in.pos.empty() || grid < 1) {
        return out;
    }
    std::array<float, 3> lo = in.pos[0];
    std::array<float, 3> hi = in.pos[0];
    for (const auto& p : in.pos) {
        for (std::size_t a = 0; a < 3; ++a) {
            lo[a] = std::min(lo[a], p[a]);
            hi[a] = std::max(hi[a], p[a]);
        }
    }
    auto cell_of = [&](const std::array<float, 3>& p) {
        int c = 0;
        for (std::size_t a = 0; a < 3; ++a) {
            const float span = hi[a] - lo[a];
            const int q = span > 0.0f ? std::clamp(static_cast<int>((p[a] - lo[a]) / span * static_cast<float>(grid)), 0, grid - 1) : 0;
            c = c * grid + q;
        }
        return c;
    };
    const bool has_n = in.nrm.size() == in.pos.size();
    const bool has_uv = in.uv.size() == in.pos.size();
    const bool has_t = in.tan.size() == in.pos.size();
    std::vector<int> slot(static_cast<std::size_t>(grid * grid * grid), -1);
    std::vector<int> count;
    std::vector<int> remap(in.pos.size(), -1);
    // Cells numbered in order of first use by the index list.
    for (const std::int32_t i : in.idx) {
        const auto v = static_cast<std::size_t>(i);
        if (remap[v] >= 0) {
            continue;
        }
        const auto c = static_cast<std::size_t>(cell_of(in.pos[v]));
        if (slot[c] < 0) {
            slot[c] = static_cast<int>(out.pos.size());
            out.pos.push_back({0.0f, 0.0f, 0.0f});
            out.nrm.push_back({0.0f, 0.0f, 0.0f});
            out.uv.push_back({0.0f, 0.0f});
            out.tan.push_back({0.0f, 0.0f, 0.0f, has_t ? in.tan[v][3] : 1.0f});
            count.push_back(0);
        }
        remap[v] = slot[c];
        const auto o = static_cast<std::size_t>(slot[c]);
        ++count[o];
        for (std::size_t a = 0; a < 3; ++a) {
            out.pos[o][a] += in.pos[v][a];
            out.nrm[o][a] += has_n ? in.nrm[v][a] : 0.0f;
            out.tan[o][a] += has_t ? in.tan[v][a] : 0.0f;
        }
        for (std::size_t a = 0; a < 2; ++a) {
            out.uv[o][a] += has_uv ? in.uv[v][a] : 0.0f;
        }
    }
    auto unit = [](auto& v) {
        const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (l > 0.0f) {
            v[0] /= l;
            v[1] /= l;
            v[2] /= l;
        }
    };
    for (std::size_t o = 0; o < out.pos.size(); ++o) {
        const float n = static_cast<float>(count[o]);
        for (std::size_t a = 0; a < 3; ++a) {
            out.pos[o][a] /= n;
        }
        for (std::size_t a = 0; a < 2; ++a) {
            out.uv[o][a] /= n;
        }
        unit(out.nrm[o]);
        unit(out.tan[o]);
    }
    if (!has_n) {
        out.nrm.clear();
    }
    if (!has_uv) {
        out.uv.clear();
    }
    if (!has_t) {
        out.tan.clear();
    }
    std::vector<std::array<int, 3>> seen;
    for (std::size_t t = 0; t + 2 < in.idx.size(); t += 3) {
        const int a = remap[static_cast<std::size_t>(in.idx[t])];
        const int b = remap[static_cast<std::size_t>(in.idx[t + 1])];
        const int c = remap[static_cast<std::size_t>(in.idx[t + 2])];
        if (a == b || b == c || a == c) {
            continue;
        }
        // The same turn: rotated so that the smallest comes first.
        std::array<int, 3> key = {a, b, c};
        while (key[0] != std::min({a, b, c})) {
            key = {key[1], key[2], key[0]};
        }
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            continue;
        }
        seen.push_back(key);
        out.idx.push_back(a);
        out.idx.push_back(b);
        out.idx.push_back(c);
    }
    return out;
}

PlainMesh cluster_mesh_to(const PlainMesh& in, std::size_t max_tris) {
    for (int grid = 8; grid >= 3; --grid) {
        PlainMesh m = cluster_mesh(in, grid);
        if (m.idx.size() / 3 <= max_tris && m.idx.size() / 3 >= 4) {
            return m;
        }
    }
    return cluster_mesh(in, 2);
}

}  // namespace unmapped::terrain
