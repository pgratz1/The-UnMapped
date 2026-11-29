#include "terrain/cover.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

#include "terrain/detail.hpp"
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

NearParams cover_params(double radius) {
    NearParams p;
    p.radius = radius;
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
    g.land = in.elevation[c] > 0;
    if (!fine_control) {
        g.base = in.cells->type[c];
    }
    // Slope: the larger |dh| to the four neighbours, cm per m.
    const float h = field.heights[at(v, xf, yf)];
    float dmax = 0.0f;
    const int nx[4] = {std::max(xf - 1, 0), std::min(xf + 1, v - 1), xf, xf};
    const int ny[4] = {yf, yf, std::max(yf - 1, 0), std::min(yf + 1, v - 1)};
    for (int k = 0; k < 4; ++k) {
        dmax = std::max(dmax, std::fabs(field.heights[at(v, nx[k], ny[k])] - h));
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

std::uint32_t cover_expected(const CoverGround& g, int kind, int density_pm) {
    if (kind < 0 || kind >= COVER_KIND_COUNT || g.base < 1 || g.base > 10 || g.painted > 0 || g.water != 0 || !g.land) {
        return 0;
    }
    const bool rock_or_snow = g.overlay == 11 || g.overlay == 12 || g.overlay == 15 || g.overlay == 16;
    if (rock_or_snow && g.blend >= 128 && kind != 5) {
        return 0;
    }
    const auto base = static_cast<std::int64_t>(COVER_DENSITY[g.base][static_cast<std::size_t>(kind)]);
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

float cover_jitter(std::uint64_t draw) noexcept { return static_cast<float>(2 * (draw >> 57) + 1) / 128.0f - 1.0f; }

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
                    c.y = ground_height(*in.field, X, Z) - 0.05f;
                    out[k].push_back(c);
                }
            }
        }
    }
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
        const auto& rgb = tints[std::min<std::size_t>(in.ground, GROUND_TYPE_COUNT - 1)];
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
        p[12] = rgb[0] * t;
        p[13] = rgb[1] * t;
        p[14] = rgb[2] * t;
        p[15] = 1.0f;
        p[16] = static_cast<float>(in.fade) / 255.0f;
        p[17] = static_cast<float>(in.tint) / 255.0f;
        p[18] = 0.0f;
        p[19] = 0.0f;
        p += 20;
    }
    return out;
}

float cover_keep(float d, float cut, float full, float end) noexcept {
    const float keep = std::clamp((end - d) / (end - full), 0.0f, 1.0f);
    return std::clamp((keep - cut) * 8.0f, 0.0f, 1.0f);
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

}  // namespace unmapped::terrain
