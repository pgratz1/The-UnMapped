#include "terrain/detail.hpp"
#include "terrain/water.hpp"
#include "terrain/texture_set.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <utility>

#include "terrain/rock_relief.hpp"
#include "terrain/alpine.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped::terrain {

const std::array<DetailAmplitude, 11> DETAIL_AMPLITUDE = {{
    {100, 0, 0},     // 0 unknown
    {200, 0, 600},   // 1 grassland (spec 120; tuned, V8: no visible swell at 2 or 20 m, rms 0.16 m)
    {300, 0, 300},   // 2 forest floor (spec 200; tuned with grassland, rms 0.26 m)
    {120, 0, 300},   // 3 carr
    {40, 0, 0},      // 4 marsh
    {60, 0, 0},      // 5 fen
    {160, 0, 600},   // 6 steppe
    {240, 300, 0},   // 7 heath
    {300, 400, 0},   // 8 moor
    {600, 1000, 0},  // 9 alpine (scree)
    {240, 500, 0},   // 10 waste
}};

namespace {

std::size_t at(int n, int x, int y) {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
}

int clampi(int v, int lo, int hi) { return std::min(std::max(v, lo), hi); }

constexpr std::int64_t abs64(std::int64_t v) noexcept { return v < 0 ? -v : v; }

std::optional<int> whole(std::string_view v) {
    if (v.empty() || v.size() > 4) {
        return std::nullopt;
    }
    int out = 0;
    for (const char c : v) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        out = out * 10 + (c - '0');
    }
    return out;
}

// S16 of 6: smoothstep on 0..65536.
std::int64_t s16(std::int64_t t) noexcept { return (t * t * (196608 - 2 * t)) >> 32; }

std::int32_t lattice(std::uint32_t key, std::int64_t p, std::int64_t q) noexcept {
    return static_cast<std::int32_t>(hash32(static_cast<std::uint32_t>(p), static_cast<std::uint32_t>(q), key) >> 16) - 32768;
}

// Windowed max - min over (2r + 1)^2, cells outside skipped (separable).
std::vector<std::int32_t> window_range(std::span<const std::int16_t> e, int n, int r) {
    std::vector<std::int32_t> rmax(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));
    std::vector<std::int32_t> rmin(rmax.size());
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            std::int32_t hi = e[at(n, x, y)];
            std::int32_t lo = hi;
            for (int k = std::max(0, x - r); k <= std::min(n - 1, x + r); ++k) {
                hi = std::max<std::int32_t>(hi, e[at(n, k, y)]);
                lo = std::min<std::int32_t>(lo, e[at(n, k, y)]);
            }
            rmax[at(n, x, y)] = hi;
            rmin[at(n, x, y)] = lo;
        }
    }
    std::vector<std::int32_t> out(rmax.size());
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            std::int32_t hi = rmax[at(n, x, y)];
            std::int32_t lo = rmin[at(n, x, y)];
            for (int k = std::max(0, y - r); k <= std::min(n - 1, y + r); ++k) {
                hi = std::max(hi, rmax[at(n, x, k)]);
                lo = std::min(lo, rmin[at(n, x, k)]);
            }
            out[at(n, x, y)] = hi - lo;
        }
    }
    return out;
}

// Windowed max - min over (2r + 1)^2 for a large r: monotonic queues per
// row, then per column (the same values as window_range, in O(n^2)).
std::vector<std::int32_t> window_range_wide(std::span<const std::int16_t> e, int n, int r) {
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    std::vector<std::int32_t> rmax(total), rmin(total), out(total);
    std::vector<int> qa(static_cast<std::size_t>(n)), qb(static_cast<std::size_t>(n));
    // pass(get, put): sliding max and min of get(0..n-1) with window [i - r, i + r].
    auto pass = [&](auto get, auto put) {
        std::size_t ha = 0, ta = 0, hb = 0, tb = 0;
        int next = 0;
        for (int i = 0; i < n; ++i) {
            for (; next < n && next <= i + r; ++next) {
                const std::int32_t v = get(next);
                while (ta > ha && get(qa[ta - 1]) <= v) {
                    --ta;
                }
                qa[ta++] = next;
                while (tb > hb && get(qb[tb - 1]) >= v) {
                    --tb;
                }
                qb[tb++] = next;
            }
            while (qa[ha] < i - r) {
                ++ha;
            }
            while (qb[hb] < i - r) {
                ++hb;
            }
            put(i, get(qa[ha]), get(qb[hb]));
        }
    };
    for (int y = 0; y < n; ++y) {
        pass([&](int x) { return static_cast<std::int32_t>(e[at(n, x, y)]); },
             [&](int x, std::int32_t hi, std::int32_t lo) {
                 rmax[at(n, x, y)] = hi;
                 rmin[at(n, x, y)] = lo;
             });
    }
    std::vector<std::int32_t> cmax(total);
    for (int x = 0; x < n; ++x) {
        pass([&](int y) { return rmax[at(n, x, y)]; }, [&](int y, std::int32_t hi, std::int32_t) { cmax[at(n, x, y)] = hi; });
        pass([&](int y) { return rmin[at(n, x, y)]; },
             [&](int y, std::int32_t, std::int32_t lo) { out[at(n, x, y)] = cmax[at(n, x, y)] - lo; });
    }
    return out;
}

// Windowed sum over (2r + 1)^2 of v, cells outside skipped (separable).
std::vector<std::int64_t> window_sum(const std::vector<std::int64_t>& v, int n, int r) {
    std::vector<std::int64_t> rows(v.size());
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            std::int64_t s = 0;
            for (int k = std::max(0, x - r); k <= std::min(n - 1, x + r); ++k) {
                s += v[at(n, k, y)];
            }
            rows[at(n, x, y)] = s;
        }
    }
    std::vector<std::int64_t> out(v.size());
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            std::int64_t s = 0;
            for (int k = std::max(0, y - r); k <= std::min(n - 1, y + r); ++k) {
                s += rows[at(n, x, k)];
            }
            out[at(n, x, y)] = s;
        }
    }
    return out;
}

struct Quad {
    int i0, i1, j0, j1;
    std::int64_t a, b;
};

Quad quad_of(const DetailPlan& p, int xf, int yf) noexcept {
    Quad q{};
    const int i = std::min(xf / p.f, p.n - 1);
    const int j = std::min(yf / p.f, p.n - 1);
    q.a = xf - i * p.f;
    q.b = yf - j * p.f;
    if (q.a >= p.f) {
        q.a = p.f - 1;
    }
    if (q.b >= p.f) {
        q.b = p.f - 1;
    }
    q.i0 = i;
    q.j0 = j;
    q.i1 = std::min(i + 1, p.n - 1);
    q.j1 = std::min(j + 1, p.n - 1);
    return q;
}

template <class T>
std::int64_t bil(const DetailPlan& p, const std::vector<T>& field, const Quad& q) noexcept {
    const std::int64_t f = p.f;
    const std::int64_t s = static_cast<std::int64_t>(field[at(p.n, q.i0, q.j0)]) * (f - q.a) * (f - q.b) +
                           static_cast<std::int64_t>(field[at(p.n, q.i1, q.j0)]) * q.a * (f - q.b) +
                           static_cast<std::int64_t>(field[at(p.n, q.i0, q.j1)]) * (f - q.a) * q.b +
                           static_cast<std::int64_t>(field[at(p.n, q.i1, q.j1)]) * q.a * q.b;
    return fdiv(s + f * f / 2, f * f);
}

constexpr std::int64_t BLOCK_M = 256;

}  // namespace

// --- Options and layouts ------------------------------------------------------------------

std::optional<int> parse_ground_detail(std::string_view v) {
    if (v == "off") {
        return 0;
    }
    if (v == "8") {
        return 8;
    }
    if (v == "4") {
        return 4;
    }
    if (v == "2") {
        return 2;
    }
    return std::nullopt;
}

std::optional<int> parse_detail_threads(std::string_view v) {
    const std::optional<int> n = whole(v);
    if (!n || *n > DETAIL_MAX_THREADS) {
        return std::nullopt;
    }
    return n;
}

std::string ground_detail_refusal(std::string_view v) {
    return "--ground-detail " + std::string(v) + ": off, 8, 4 or 2";
}

std::string detail_threads_refusal(std::string_view v) {
    return "--detail-threads " + std::string(v) + ": a whole number from 0 to 16";
}

int effective_spacing(int n, int s) noexcept { return (s == 2 && n >= 2048) ? 4 : s; }

Layout fine_layout(const Layout& coarse, int s) {
    if (s != 2 && s != 4 && s != 8) {
        throw std::invalid_argument("fine_layout: spacing must be 2, 4 or 8");
    }
    const int f = 16 / s;
    const int v = coarse.n * f;
    Layout out;
    out.n = v;
    out.spacing = static_cast<float>(s);
    out.region_size = std::max(256, v / 16);
    out.region_min = -v / (2 * out.region_size);
    out.region_count = v / out.region_size;
    out.origin = -8.0f * static_cast<float>(coarse.n);
    return out;
}

int detail_mesh_lods(int s) noexcept {
    int lods = 7;
    for (int f = 16 / std::max(1, s); f > 1; f /= 2) {
        ++lods;
    }
    return lods;
}

// --- Upsampling ---------------------------------------------------------------------------

std::vector<std::int32_t> coarse_decimetres(std::span<const std::int16_t> elevation,
                                            std::span<const std::uint16_t> water_depth) {
    std::vector<std::int32_t> out(elevation.size());
    for (std::size_t k = 0; k < elevation.size(); ++k) {
        const std::int32_t e = elevation[k];
        const std::int32_t d = water_depth.empty() ? 0 : static_cast<std::int32_t>(water_depth[k]);
        out[k] = (e > 0 && d > 0) ? e + d : e;
    }
    return out;
}

std::array<std::int64_t, 4> catmull_rom_weights(int a_, int f_) noexcept {
    const std::int64_t a = a_;
    const std::int64_t f = f_;
    return {-a * a * a + 2 * a * a * f - a * f * f, 3 * a * a * a - 5 * a * a * f + 2 * f * f * f,
            -3 * a * a * a + 4 * a * a * f + a * f * f, a * a * a - a * a * f};
}

std::int64_t upsample_mm(std::span<const std::int32_t> hd, int n, int f, int xf, int yf) noexcept {
    const int i = std::min(xf / f, n - 1);
    const int j = std::min(yf / f, n - 1);
    const int a = std::min(xf - i * f, f - 1);
    const int b = std::min(yf - j * f, f - 1);
    const auto wx = catmull_rom_weights(a, f);
    const auto wy = catmull_rom_weights(b, f);
    std::int64_t s = 0;
    for (int q = -1; q <= 2; ++q) {
        const int y = clampi(j + q, 0, n - 1);
        std::int64_t row = 0;
        for (int p = -1; p <= 2; ++p) {
            const int x = clampi(i + p, 0, n - 1);
            row += wx[static_cast<std::size_t>(p + 1)] * hd[at(n, x, y)];
        }
        s += wy[static_cast<std::size_t>(q + 1)] * row;
    }
    const std::int64_t f6 = static_cast<std::int64_t>(f) * f * f * f * f * f;
    const std::int64_t cr = fdiv(100 * s + 2 * f6, 4 * f6);
    const int i1 = std::min(i + 1, n - 1);
    const int j1 = std::min(j + 1, n - 1);
    const std::int64_t c[4] = {hd[at(n, i, j)], hd[at(n, i1, j)], hd[at(n, i, j1)], hd[at(n, i1, j1)]};
    const std::int64_t lo = std::min(std::min(c[0], c[1]), std::min(c[2], c[3]));
    const std::int64_t hi = std::max(std::max(c[0], c[1]), std::max(c[2], c[3]));
    return std::clamp(cr, 100 * lo, 100 * hi);
}

// --- Factor fields ------------------------------------------------------------------------

std::vector<std::int32_t> chamfer_distance(const std::vector<std::uint8_t>& source, int n) {
    const std::int32_t far = 6 * n;
    std::vector<std::int32_t> d(source.size());
    for (std::size_t k = 0; k < source.size(); ++k) {
        d[k] = source[k] != 0 ? 0 : far;
    }
    auto get = [&d, n, far](int x, int y) { return (x < 0 || y < 0 || x >= n || y >= n) ? far : d[at(n, x, y)]; };
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            std::int32_t v = d[at(n, x, y)];
            v = std::min(v, get(x - 1, y) + 3);
            v = std::min(v, get(x - 1, y - 1) + 4);
            v = std::min(v, get(x, y - 1) + 3);
            v = std::min(v, get(x + 1, y - 1) + 4);
            d[at(n, x, y)] = v;
        }
    }
    for (int y = n - 1; y >= 0; --y) {
        for (int x = n - 1; x >= 0; --x) {
            std::int32_t v = d[at(n, x, y)];
            v = std::min(v, get(x + 1, y) + 3);
            v = std::min(v, get(x + 1, y + 1) + 4);
            v = std::min(v, get(x, y + 1) + 3);
            v = std::min(v, get(x - 1, y + 1) + 4);
            d[at(n, x, y)] = v;
        }
    }
    return d;
}

std::int32_t detail_ramp(std::int32_t d) noexcept {
    if (d <= 4) {
        return 0;
    }
    return std::clamp((d - 3) * 1000 / 6, 0, 1000);
}

std::uint32_t patch_key(std::uint64_t seed, int k) noexcept {
    const std::uint64_t salt = static_cast<std::uint64_t>(static_cast<std::uint32_t>(k)) << 8;
    return static_cast<std::uint32_t>(mix64(seed ^ (DETAIL_KEY ^ salt)) >> 32);
}

std::int32_t patch_z(std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept {
    const std::int64_t small = noise_octave(patch_key(seed, 1), PATCH_LAMBDA_SMALL, xm, zm);
    const std::int64_t large = noise_octave(patch_key(seed, 2), PATCH_LAMBDA_LARGE, xm, zm);
    const std::int64_t u = PATCH_W_LARGE * large + (1000 - PATCH_W_LARGE) * small;  // per mille of 32768
    return static_cast<std::int32_t>(std::clamp<std::int64_t>(fdiv(u, 32768), -1000, 1000));
}

std::int32_t patch_factor(std::int32_t z) noexcept {
    if (z <= PATCH_KNOTS[0][0]) {
        return PATCH_KNOTS[0][1];
    }
    for (std::size_t k = 1; k < PATCH_KNOTS.size(); ++k) {
        if (z <= PATCH_KNOTS[k][0]) {
            const std::int64_t z0 = PATCH_KNOTS[k - 1][0], p0 = PATCH_KNOTS[k - 1][1];
            const std::int64_t z1 = PATCH_KNOTS[k][0], p1 = PATCH_KNOTS[k][1];
            return static_cast<std::int32_t>(p0 + fdiv((p1 - p0) * (z - z0), z1 - z0));
        }
    }
    return PATCH_KNOTS.back()[1];
}

std::int32_t rough_weight(std::int32_t z) noexcept {
    const std::int64_t t = std::clamp<std::int64_t>((static_cast<std::int64_t>(z) - ROUGH_Z0) * 1000 / (ROUGH_Z1 - ROUGH_Z0), 0, 1000);
    return static_cast<std::int32_t>(pad_smooth(t));
}

DetailFactors build_detail_factors(const Layout& layout, std::span<const std::int16_t> elevation,
                                   const GroundCells& cells, std::span<const std::uint8_t> water, std::uint64_t seed) {
    const int n = layout.n;
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (elevation.size() != total || (!water.empty() && water.size() != total) ||
        (!cells.type.empty() && (cells.type.size() != total || cells.painted.size() != total))) {
        throw std::invalid_argument("build_detail_factors: a layer is not n * n long");
    }
    const bool have_cells = !cells.type.empty();
    auto type_of = [&](std::size_t k) -> std::uint8_t { return have_cells ? cells.type[k] : 0; };
    auto painted = [&](std::size_t k) -> bool { return have_cells && cells.painted[k] > 0; };
    std::vector<std::uint8_t> wet_noise(total);
    std::vector<std::uint8_t> wet_level(total);
    std::vector<std::uint8_t> alpine(total);
    std::vector<std::int64_t> amp(total), ridge(total), billow(total), land(total);
    for (std::size_t k = 0; k < total; ++k) {
        const std::uint8_t t = type_of(k);
        const std::uint8_t w = water.empty() ? 0 : water[k];
        wet_noise[k] = (w != 0 || painted(k) || !is_land_type(t)) ? 1 : 0;
        wet_level[k] = (w == 2 || w == 3 || t == 13 || t == 14) ? 1 : 0;
        alpine[k] = (t == 9 && !painted(k)) ? 1 : 0;
        if (is_land_type(t)) {
            const DetailAmplitude& a = DETAIL_AMPLITUDE[t];
            amp[k] = a.amp_cm;
            ridge[k] = a.ridge_pm;
            billow[k] = a.billow_pm;
            land[k] = 1;
        }
    }
    const std::vector<std::int32_t> dn = chamfer_distance(wet_noise, n);
    const std::vector<std::int32_t> dl = chamfer_distance(wet_level, n);
    const std::vector<std::int32_t> da = chamfer_distance(alpine, n);
    const std::vector<std::int32_t> relief = window_range(elevation, n, 4);
    const std::vector<std::int32_t> relief_wide = window_range_wide(elevation, n, WIDE_R);
    const auto sa = window_sum(amp, n, 2);
    const auto sr = window_sum(ridge, n, 2);
    const auto sb = window_sum(billow, n, 2);
    const auto sl = window_sum(land, n, 2);
    DetailFactors out;
    out.n = n;
    out.a_cell.resize(total);
    out.ridge.resize(total);
    out.billow.resize(total);
    out.w_noise.resize(total);
    out.w_level.resize(total);
    out.m.resize(total);
    out.mw.resize(total);
    out.patch.resize(total);
    out.rough.resize(total);
    out.h_cell.resize(total);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t k = at(n, x, y);
            const std::int64_t wn = detail_ramp(dn[k]);
            out.w_noise[k] = static_cast<std::int16_t>(wn);
            out.w_level[k] = static_cast<std::int16_t>(detail_ramp(dl[k]));
            const std::int64_t p = std::clamp<std::int64_t>(1000 - static_cast<std::int64_t>(da[k]) * 1000 / PROX_REACH, 0, 1000);
            const std::int64_t rc =
                std::clamp<std::int64_t>((static_cast<std::int64_t>(relief[k]) - REL_LO_DM) * 1000 / (REL_HI_DM - REL_LO_DM), 0, 1000);
            const std::int64_t rw = std::clamp<std::int64_t>(
                (static_cast<std::int64_t>(relief_wide[k]) - WIDE_LO_DM) * 1000 / (WIDE_HI_DM - WIDE_LO_DM), 0, 1000);
            const std::int64_t mw = std::max(std::max(p * p / 1000, rc), rw);
            const std::int64_t M = 1000 + M_GAIN * mw / 1000;
            out.mw[k] = static_cast<std::int16_t>(mw);
            out.m[k] = static_cast<std::int16_t>(M);
            const std::int32_t z = patch_z(seed, 16 * static_cast<std::int64_t>(x), 16 * static_cast<std::int64_t>(y));
            std::int64_t P = patch_factor(z);
            if (P < 1000) {
                P += (1000 - P) * mw / 1000;  // no calm patches in the mountains
            }
            const std::int64_t R = rough_weight(z);
            out.patch[k] = static_cast<std::int16_t>(P);
            out.rough[k] = static_cast<std::int16_t>(R);
            const std::int64_t count = sl[k];
            const std::int64_t ab = count > 0 ? sa[k] / count : 0;
            out.ridge[k] = static_cast<std::int16_t>(count > 0 ? sr[k] / count : 0);
            out.billow[k] = static_cast<std::int16_t>(count > 0 ? sb[k] / count : 0);
            out.a_cell[k] = static_cast<std::int32_t>(std::min<std::int64_t>(A_MAX_CM, ab * M / 1000 * P / 1000) * wn / 1000);
            // Hummocks: the larger of the rough patches' (scaled down on marsh
            // and fen, whose amplitude is below grassland's) and the
            // mountains', the latter with P at most HUM_MOUNT_P_MAX (second
            // retune: a sum with P up to 7000 broke U59's 45 degree bound on
            // patches at the foot of hills).
            const std::int64_t tf = std::clamp<std::int64_t>(ab * 1000 / DETAIL_AMPLITUDE[1].amp_cm, 0, 1000);
            const std::int64_t hm = mw * (2000 - mw) / 1000;
            const std::int64_t h = std::max(HUM_PATCH_CM * R / 1000 * tf / 1000,
                                            HUM_MOUNT_CM * hm / 1000 * std::min<std::int64_t>(P, HUM_MOUNT_P_MAX) / 1000);
            out.h_cell[k] = static_cast<std::int32_t>(std::min<std::int64_t>(H_MAX_CM, h) * wn / 1000);
        }
    }
    return out;
}

// --- Noise ----------------------------------------------------------------------------------

std::uint32_t octave_key(std::uint64_t seed, int o) noexcept {
    return static_cast<std::uint32_t>(mix64(seed ^ DETAIL_KEY) >> 32) ^
           (0x9E3779B9u * static_cast<std::uint32_t>(o + 1));
}

std::uint32_t warp_key(std::uint64_t seed, int axis) noexcept {
    return static_cast<std::uint32_t>(mix64(seed ^ (DETAIL_KEY ^ static_cast<std::uint64_t>(axis))) >> 32);
}

std::int32_t noise_octave(std::uint32_t key, std::int32_t lambda, std::int64_t xm, std::int64_t zm) noexcept {
    const std::int64_t L = xm / lambda;
    const std::int64_t K = zm / lambda;
    const std::int64_t sx = s16((xm % lambda) * 65536 / lambda);
    const std::int64_t sy = s16((zm % lambda) * 65536 / lambda);
    const std::int64_t top = static_cast<std::int64_t>(lattice(key, L, K)) * (65536 - sx) +
                             static_cast<std::int64_t>(lattice(key, L + 1, K)) * sx;
    const std::int64_t bot = static_cast<std::int64_t>(lattice(key, L, K + 1)) * (65536 - sx) +
                             static_cast<std::int64_t>(lattice(key, L + 1, K + 1)) * sx;
    return static_cast<std::int32_t>((top * (65536 - sy) + bot * sy) >> 32);
}

int octave_count(int s) noexcept {
    int count = 0;
    for (const std::int32_t lambda : OCT_LAMBDA) {
        count += lambda >= 2 * s ? 1 : 0;
    }
    return count;
}

std::int32_t detail_noise(const std::array<std::uint32_t, 6>& keys, int octaves, std::int64_t xm, std::int64_t zm,
                          std::int32_t ridge, std::int32_t billow) noexcept {
    std::int64_t sum = 0;
    for (int o = 0; o < octaves; ++o) {
        const std::int64_t n = noise_octave(keys[static_cast<std::size_t>(o)], OCT_LAMBDA[static_cast<std::size_t>(o)], xm, zm);
        const std::int64_t mag = n < 0 ? -n : n;
        const std::int64_t r = std::max<std::int64_t>(-32768, 32767 - 2 * mag);
        const std::int64_t b = 2 * mag - 32768;
        const std::int64_t c = n + fdiv(ridge * (r - n) + billow * (b - n), 1000);
        sum += OCT_PM[static_cast<std::size_t>(o)] * c;
    }
    return static_cast<std::int32_t>(fdiv(sum, 1000));
}

std::array<std::int32_t, 2> detail_noise_parts(const std::array<std::uint32_t, 6>& keys, int octaves, std::int64_t xm,
                                               std::int64_t zm, std::int32_t ridge, std::int32_t billow) noexcept {
    std::array<std::int64_t, 2> sum{};
    for (int o = 0; o < octaves; ++o) {
        const std::int64_t n = noise_octave(keys[static_cast<std::size_t>(o)], OCT_LAMBDA[static_cast<std::size_t>(o)], xm, zm);
        const std::int64_t mag = n < 0 ? -n : n;
        const std::int64_t r = std::max<std::int64_t>(-32768, 32767 - 2 * mag);
        const std::int64_t b = 2 * mag - 32768;
        const std::int64_t c = n + fdiv(ridge * (r - n) + billow * (b - n), 1000);
        sum[OCT_LAMBDA[static_cast<std::size_t>(o)] > SHORT_LAMBDA ? 0 : 1] += OCT_PM[static_cast<std::size_t>(o)] * c;
    }
    return {static_cast<std::int32_t>(fdiv(sum[0], 1000)), static_cast<std::int32_t>(fdiv(sum[1], 1000))};
}

std::int32_t hummock_noise(const std::array<std::uint32_t, 3>& keys, std::int64_t xm, std::int64_t zm,
                           std::int32_t ridge) noexcept {
    std::int64_t sum = 0;
    for (std::size_t o = 0; o < keys.size(); ++o) {
        const std::int64_t n = noise_octave(keys[o], HUM_LAMBDA[o], xm, zm);
        const std::int64_t mag = n < 0 ? -n : n;
        const std::int64_t r = std::max<std::int64_t>(-32768, 32767 - 2 * mag);
        sum += HUM_PM[o] * (n + fdiv(ridge * (r - n), 1000));
    }
    return static_cast<std::int32_t>(fdiv(sum, 1000));
}

// --- Pads -----------------------------------------------------------------------------------

std::int64_t terrace_mm(const Pad& pad, std::int64_t up_mm) noexcept {
    const std::int64_t d = up_mm - pad.p_mm;
    if (d > TERRACE_FLAT_MM) {
        return pad.p_mm + fdiv((d - TERRACE_FLAT_MM) * TERRACE_SLOPE_PM, 1000);
    }
    if (d < -TERRACE_FLAT_MM) {
        return pad.p_mm - fdiv((-d - TERRACE_FLAT_MM) * TERRACE_SLOPE_PM, 1000);
    }
    return pad.p_mm;
}

std::vector<Pad> build_pads(std::span<const PadPlace> places, int n, std::span<const std::int32_t> hd,
                            std::span<const std::int16_t> elevation, std::span<const std::uint8_t> water) {
    std::vector<Pad> out;
    for (const PadPlace& place : places) {
        if (place.cell_x < 0 || place.cell_y < 0 || place.cell_x >= n || place.cell_y >= n) {
            continue;
        }
        const std::size_t k = at(n, place.cell_x, place.cell_y);
        // Built: no pad on a lake or the sea (water 2 or 3) or at E <= 0. The
        // spec's water != 0 also drops river cells (water 1), where nearly
        // every settlement stands, so almost no pad would remain.
        if ((!water.empty() && (water[k] == 2 || water[k] == 3)) || elevation[k] <= 0) {
            continue;
        }
        Pad pad;
        pad.cell_x = place.cell_x;
        pad.cell_y = place.cell_y;
        pad.x = 16 * static_cast<std::int64_t>(place.cell_x);
        pad.z = 16 * static_cast<std::int64_t>(place.cell_y);
        pad.r0 = place.r0;
        const int reach = place.r0 / 16;
        std::int32_t lo = hd[k];
        std::int32_t hi = hd[k];
        std::int64_t sum = 0;
        std::int64_t count = 0;
        for (int y = std::max(0, place.cell_y - reach); y <= std::min(n - 1, place.cell_y + reach); ++y) {
            for (int x = std::max(0, place.cell_x - reach); x <= std::min(n - 1, place.cell_x + reach); ++x) {
                lo = std::min(lo, hd[at(n, x, y)]);
                hi = std::max(hi, hd[at(n, x, y)]);
                sum += hd[at(n, x, y)];
                ++count;
            }
        }
        pad.rel_dm = hi - lo;
        // Relief mm (terrain_data.hpp; relief_mm is linear, 100 per unit).
        pad.p_mm = fdiv(relief_mm(sum) + count / 2, count);
        const std::int64_t cut = std::max(abs64(relief_mm(hi) - terrace_mm(pad, relief_mm(hi))),
                                          abs64(relief_mm(lo) - terrace_mm(pad, relief_mm(lo))));
        pad.fall = static_cast<std::int32_t>(std::clamp<std::int64_t>(3 * ((cut + 999) / 1000) + 8, PAD_FALL, PAD_FALL_MAX));
        out.push_back(pad);
    }
    return out;
}

std::int64_t pad_smooth(std::int64_t t) noexcept { return t * t * (3000 - 2 * t) / 1000000; }

std::int64_t pad_rho(const Pad& pad, std::int64_t d) noexcept {
    if (d <= pad.r0) {
        return 1000;
    }
    if (d >= pad.r0 + pad.fall) {
        return 0;
    }
    return pad_smooth((pad.r0 + pad.fall - d) * 1000 / pad.fall);
}

std::int64_t pad_reach(const Pad& pad) noexcept { return static_cast<std::int64_t>(pad.r0) + pad.fall + PAD_APRON; }

std::int64_t pad_calm(const Pad& pad, std::int64_t d) noexcept {
    const std::int64_t inner = static_cast<std::int64_t>(pad.r0) + PAD_QUIET;
    const std::int64_t outer = pad_reach(pad);
    if (d <= inner) {
        return 1000;
    }
    if (d >= outer) {
        return 0;
    }
    return pad_smooth((outer - d) * 1000 / (outer - inner));
}

// --- The plan --------------------------------------------------------------------------------

DetailPlan make_detail_plan(const Layout& coarse, int s, std::uint64_t seed, std::span<const std::int16_t> elevation,
                            std::span<const std::uint16_t> water_depth, const GroundCells& cells,
                            std::span<const std::uint8_t> water, std::span<const PadPlace> places,
                            std::span<const std::uint32_t> control, std::span<const std::uint8_t> colour, bool textured,
                            const Look& look) {
    DetailPlan p;
    p.n = coarse.n;
    p.s = s;
    p.f = 16 / s;
    p.v = p.n * p.f;
    p.seed = seed;
    p.hd = coarse_decimetres(elevation, water_depth);
    p.factors = build_detail_factors(coarse, elevation, cells, water, seed);
    p.pads = build_pads(places, p.n, p.hd, elevation, water);
    p.blocks = p.n / 16;
    p.block_pads.assign(static_cast<std::size_t>(p.blocks) * static_cast<std::size_t>(p.blocks), {});
    for (std::size_t i = 0; i < p.pads.size(); ++i) {
        const Pad& pad = p.pads[i];
        const std::int64_t r = pad_reach(pad);
        const int bx0 = static_cast<int>(std::max<std::int64_t>(0, fdiv(pad.x - r, BLOCK_M)));
        const int bx1 = static_cast<int>(std::min<std::int64_t>(p.blocks - 1, fdiv(pad.x + r, BLOCK_M)));
        const int bz0 = static_cast<int>(std::max<std::int64_t>(0, fdiv(pad.z - r, BLOCK_M)));
        const int bz1 = static_cast<int>(std::min<std::int64_t>(p.blocks - 1, fdiv(pad.z + r, BLOCK_M)));
        for (int bz = bz0; bz <= bz1; ++bz) {
            for (int bx = bx0; bx <= bx1; ++bx) {
                p.block_pads[at(p.blocks, bx, bz)].push_back(static_cast<std::uint32_t>(i));
            }
        }
    }
    for (int o = 0; o < 6; ++o) {
        p.keys[static_cast<std::size_t>(o)] = octave_key(seed, o);
    }
    for (std::size_t o = 0; o < p.hum_keys.size(); ++o) {
        p.hum_keys[o] = patch_key(seed, 3) ^ (0x9E3779B9u * static_cast<std::uint32_t>(o + 1));
    }
    p.octaves = octave_count(s);
    p.warp_x = warp_key(seed, 1);
    p.warp_z = warp_key(seed, 2);
    p.control = control;
    p.colour = colour;
    p.textured = textured;
    p.look = look;
    return p;
}

std::int32_t pad_noise_factor(const DetailPlan& plan, std::int64_t xm, std::int64_t zm) noexcept {
    if (plan.pads.empty()) {
        return 1000;
    }
    const int bx = static_cast<int>(std::min<std::int64_t>(plan.blocks - 1, xm / BLOCK_M));
    const int bz = static_cast<int>(std::min<std::int64_t>(plan.blocks - 1, zm / BLOCK_M));
    std::int64_t rho = 0;
    for (const std::uint32_t i : plan.block_pads[at(plan.blocks, bx, bz)]) {
        const Pad& pad = plan.pads[i];
        const std::int64_t d = std::max(abs64(xm - pad.x), abs64(zm - pad.z));
        rho = std::max(rho, pad_calm(pad, d));
    }
    return static_cast<std::int32_t>(1000 - rho);
}

std::int64_t field_mm(const DetailPlan& p, int xf, int yf) noexcept {
    const std::int64_t xm = static_cast<std::int64_t>(xf) * p.s;
    const std::int64_t zm = static_cast<std::int64_t>(yf) * p.s;
    const Quad q = quad_of(p, xf, yf);
    const std::int64_t up = upsample_mm(p.hd, p.n, p.f, xf, yf);
    const std::vector<std::uint32_t>* list = nullptr;
    std::int64_t calm = 0;
    std::int64_t rho_max = 0;
    if (!p.pads.empty()) {
        const int bx = static_cast<int>(std::min<std::int64_t>(p.blocks - 1, xm / BLOCK_M));
        const int bz = static_cast<int>(std::min<std::int64_t>(p.blocks - 1, zm / BLOCK_M));
        list = &p.block_pads[at(p.blocks, bx, bz)];
        for (const std::uint32_t i : *list) {
            const Pad& pad = p.pads[i];
            const std::int64_t d = std::max(abs64(xm - pad.x), abs64(zm - pad.z));
            calm = std::max(calm, pad_calm(pad, d));
            rho_max = std::max(rho_max, pad_rho(pad, d));
        }
    }
    const std::int64_t n_pad = 1000 - calm;
    std::int64_t a_mm = 10 * bil(p, p.factors.a_cell, q) * n_pad / 1000;
    std::int64_t h_mm = 10 * bil(p, p.factors.h_cell, q) * n_pad / 1000;
    // The sea guard on both layers together.
    const std::int64_t lim = std::max<std::int64_t>(0, up - 200);
    if (a_mm + h_mm > lim) {
        const std::int64_t sum = a_mm + h_mm;
        a_mm = a_mm * lim / sum;
        h_mm = h_mm * lim / sum;
    }
    std::int64_t h1 = up;
    if (a_mm > 0 || h_mm > 0) {
        const auto ridge = static_cast<std::int32_t>(bil(p, p.factors.ridge, q));
        std::int64_t sum = 0;
        if (a_mm > 0) {
            const auto billow = static_cast<std::int32_t>(bil(p, p.factors.billow, q));
            const auto parts = detail_noise_parts(p.keys, p.octaves, xm, zm, ridge, billow);
            sum += a_mm * parts[0] + std::min<std::int64_t>(a_mm, 10 * A_SHORT_CAP_CM) * parts[1];
        }
        if (h_mm > 0) {
            sum += h_mm * hummock_noise(p.hum_keys, xm, zm, ridge * HUM_RIDGE_PM / 1000);
        }
        h1 = up + fdiv(sum + 16384, 32768);
    }
    if (list == nullptr || rho_max == 0) {
        return h1;
    }
    std::int64_t ls = 0;
    std::int64_t hs = 0;
    for (const std::uint32_t i : *list) {
        const Pad& pad = p.pads[i];
        const std::int64_t d = std::max(abs64(xm - pad.x), abs64(zm - pad.z));
        const std::int64_t l = pad_rho(pad, d);
        if (l == 0) {
            continue;
        }
        ls += l;
        hs += l * (terrace_mm(pad, up) - h1);
    }
    const std::int64_t wl = bil(p, p.factors.w_level, q);
    return h1 + fdiv(hs * wl, 1000 * std::max<std::int64_t>(1000, ls));
}

// --- Fine control and colour -----------------------------------------------------------------

std::int64_t fine_rock(std::int64_t g_f, int s) noexcept {
    const std::int64_t D = 2000 * static_cast<std::int64_t>(s);
    if (g_f * 320 <= 224 * D) {
        return 0;
    }
    if (g_f >= D) {
        return 255;
    }
    return ((320 * g_f - 224 * D) * 255 + 48 * D) / (96 * D);
}

std::array<std::int32_t, 2> fine_warp(const DetailPlan& p, int xf, int yf) noexcept {
    const std::int64_t xm = static_cast<std::int64_t>(xf) * p.s;
    const std::int64_t zm = static_cast<std::int64_t>(yf) * p.s;
    return {static_cast<std::int32_t>(fdiv(64 * static_cast<std::int64_t>(noise_octave(p.warp_x, 32, xm, zm)), 32768)),
            static_cast<std::int32_t>(fdiv(64 * static_cast<std::int64_t>(noise_octave(p.warp_z, 32, xm, zm)), 32768))};
}

namespace {

struct Corners {
    std::array<std::size_t, 4> k{};
    std::array<std::int64_t, 4> w{};
};

Corners warped_corners(const DetailPlan& p, int xf, int yf) noexcept {
    const auto warp = fine_warp(p, xf, yf);
    const std::int64_t u = 16 * static_cast<std::int64_t>(xf) * p.s + warp[0];
    const std::int64_t v = 16 * static_cast<std::int64_t>(yf) * p.s + warp[1];
    const int i = static_cast<int>(std::clamp<std::int64_t>(fdiv(u, 256), 0, p.n - 1));
    const int j = static_cast<int>(std::clamp<std::int64_t>(fdiv(v, 256), 0, p.n - 1));
    const std::int64_t fu = std::clamp<std::int64_t>(u - 256 * i, 0, 255);
    const std::int64_t fv = std::clamp<std::int64_t>(v - 256 * j, 0, 255);
    const int i1 = std::min(i + 1, p.n - 1);
    const int j1 = std::min(j + 1, p.n - 1);
    Corners c;
    c.k = {at(p.n, i, j), at(p.n, i1, j), at(p.n, i, j1), at(p.n, i1, j1)};
    c.w = {(256 - fu) * (256 - fv), fu * (256 - fv), (256 - fu) * fv, fu * fv};
    return c;
}

bool base_id(int k) { return k <= 10 || k == 13 || k == 14; }

}  // namespace

namespace {

std::uint32_t control_at(const DetailPlan& p, const Corners& c, int xf, int yf, std::int64_t h, std::int64_t hl,
                         std::int64_t hr, std::int64_t hu, std::int64_t hd_) noexcept {
    if (!p.textured || p.control.empty()) {
        return 0;
    }
    std::array<std::int64_t, 17> acc{};
    std::size_t nearest = 0;
    for (std::size_t q = 0; q < 4; ++q) {
        const std::uint32_t cc = p.control[c.k[q]];
        const std::uint32_t base = (cc >> 27) & 0x1Fu;
        const std::uint32_t overlay = (cc >> 22) & 0x1Fu;
        const std::int64_t blend = (cc >> 14) & 0xFFu;
        acc[std::min<std::uint32_t>(base, 16)] += c.w[q] * (255 - blend);
        acc[std::min<std::uint32_t>(overlay, 16)] += c.w[q] * blend;
        if (c.w[q] > c.w[nearest]) {
            nearest = q;
        }
    }
    int k1 = -1;
    std::int64_t w1 = 0;
    for (int k = 0; k <= 16; ++k) {
        if (base_id(k) && (k1 < 0 || acc[static_cast<std::size_t>(k)] > w1)) {
            k1 = k;
            w1 = acc[static_cast<std::size_t>(k)];
        }
    }
    if (w1 == 0) {
        // Built: every corner fully overlaid; the nearest corner's base.
        k1 = static_cast<int>((p.control[c.k[nearest]] >> 27) & 0x1Fu);
        if (!base_id(k1)) {
            k1 = 0;
        }
    }
    int k2 = -1;
    std::int64_t w2 = 0;
    for (int k = 0; k <= 16; ++k) {
        if (k != k1 && (k2 < 0 || acc[static_cast<std::size_t>(k)] > w2)) {
            k2 = k;
            w2 = acc[static_cast<std::size_t>(k)];
        }
    }
    std::uint32_t base = static_cast<std::uint32_t>(k1);
    std::uint32_t overlay = w2 == 0 ? base : static_cast<std::uint32_t>(k2);
    std::int64_t blend = w2 == 0 ? 0 : (255 * w2 + (w1 + w2) / 2) / (w1 + w2);
    if (base <= 10) {
        const std::int64_t dx = hr - hl;
        const std::int64_t dz = hd_ - hu;
        const std::int64_t g_f = isqrt64(dx * dx + dz * dz);
        const std::int64_t rock = fine_rock(g_f, p.s);
        const std::int64_t xm = static_cast<std::int64_t>(xf) * p.s;
        const std::int64_t zm = static_cast<std::int64_t>(yf) * p.s;
        // 4.10: the drawn slope (rise per metre x 1000) of the world-equivalent one.
        const std::int32_t drawn_pm = p.alpine != nullptr
                                          ? static_cast<std::int32_t>(std::min<std::int64_t>(g_f * p.alpine_kq / (2 * static_cast<std::int64_t>(p.s)) / 1000, 100000))
                                          : 0;
        if (overlay == 12) {
            const std::int64_t g = g_f * 320 / (2000 * static_cast<std::int64_t>(p.s));
            constexpr std::int64_t span = SNOW_HOLD_NONE_G - SNOW_HOLD_FULL_G;
            const std::int64_t hold =
                g <= SNOW_HOLD_FULL_G ? 255 : g >= SNOW_HOLD_NONE_G ? 0 : ((SNOW_HOLD_NONE_G - g) * 255 + span / 2) / span;
            if (p.alpine != nullptr) {
                // 4.10: the line's edge into hollows and in patches; none on drawn faces past 50 degrees.
                const std::int64_t curv = (hl + hr + hu + hd_) / 4 - h;
                blend = fine_snow_blend(blend, p.seed, xm, zm, curv, drawn_pm);
            }
            blend = blend * hold / 255;
        }
        if (rock > blend && !(overlay == 12 && blend >= 128)) {
            overlay = !p.look.rock ? 11u
                      : p.rock_patches
                          ? rock_patch(p.seed, xm, zm)
                          : rock_variant(xf, yf, static_cast<std::int32_t>(fdiv(h, 100)));
            blend = rock;
        }
    }
    return (base << 27) | (overlay << 22) | (static_cast<std::uint32_t>(blend) << 14);
}

std::array<std::uint8_t, 4> colour_at(const DetailPlan& p, const Corners& c) noexcept {
    std::array<std::uint8_t, 4> out{};
    if (p.colour.empty()) {
        return out;
    }
    for (std::size_t ch = 0; ch < 4; ++ch) {
        std::int64_t s = 0;
        for (std::size_t q = 0; q < 4; ++q) {
            s += c.w[q] * p.colour[4 * c.k[q] + ch];
        }
        out[ch] = static_cast<std::uint8_t>((s + 32768) >> 16);
    }
    return out;
}

}  // namespace

std::uint32_t fine_control(const DetailPlan& p, int xf, int yf, std::int64_t h, std::int64_t hl, std::int64_t hr,
                           std::int64_t hu, std::int64_t hd_) noexcept {
    return control_at(p, warped_corners(p, xf, yf), xf, yf, h, hl, hr, hu, hd_);
}

std::array<std::uint8_t, 4> fine_colour(const DetailPlan& p, int xf, int yf) noexcept {
    return colour_at(p, warped_corners(p, xf, yf));
}

LitterStats apply_mountain_litter(const DetailPlan& p, std::span<const LitterTree> trees, std::span<const float> heights,
                                  std::span<std::uint32_t> control, std::span<std::uint8_t> colour) {
    LitterStats st;
    const int v = p.v;
    const std::size_t total = static_cast<std::size_t>(v) * static_cast<std::size_t>(v);
    if (p.alpine == nullptr || !p.alpine->on() || v <= 0 || heights.size() != total || control.size() != total) {
        return st;
    }
    st.trees = trees.size();
    const float half = 8.0f * static_cast<float>(p.n);
    // r17: the near sum S of every tree and of the broadleaves, and the wide sum W.
    const std::vector<std::uint16_t> sums = litter_sums(v, p.s, half, trees);
    std::vector<LitterTree> wide(trees.begin(), trees.end());
    std::vector<LitterTree> broad;
    for (LitterTree& t : wide) {
        if (t.kind == 0) {
            broad.push_back(t);
        }
        t.r *= FLOOR_RADIUS_M / LIT_RADIUS_M;
    }
    const std::vector<std::uint16_t> wsums = litter_sums(v, p.s, half, wide);
    const std::vector<std::uint16_t> bsums = litter_sums(v, p.s, half, broad);
    const int reach = std::max(1, static_cast<int>(std::lround(LIT_HOLLOW_M / static_cast<float>(p.s))));
    const float inv2s = 1000.0f / (2.0f * static_cast<float>(p.s));
    auto h = [&](int x, int y) { return heights[at(v, std::clamp(x, 0, v - 1), std::clamp(y, 0, v - 1))]; };
    for (int y = 0; y < v; ++y) {
        for (int x = 0; x < v; ++x) {
            const std::size_t k = at(v, x, y);
            const std::int64_t xm = static_cast<std::int64_t>(x) * p.s;
            const std::int64_t zm = static_cast<std::int64_t>(y) * p.s;
            if (wsums[k] == 0) {
                continue;
            }
            const AlpineAt a = alpine_at(*p.alpine, xm, zm);
            if (a.m <= 0) {
                continue;
            }
            ++st.mountain;
            const float hc = h(x, y);
            const float gx = (h(x + 1, y) - h(x - 1, y)) * inv2s;
            const float gz = (h(x, y + 1) - h(x, y - 1)) * inv2s;
            const auto slope = static_cast<std::int32_t>(std::min(100000.0f, std::sqrt(gx * gx + gz * gz)));
            const float mean = (h(x - reach, y) + h(x + reach, y) + h(x, y - reach) + h(x, y + reach)) / 4.0f;
            const auto hollow = static_cast<std::int32_t>(std::clamp((mean - hc) * 1000.0f, -100000.0f, 100000.0f));
            const std::int32_t cover = floor_cover_pm(wsums[k], p.seed, xm, zm, a.m, slope, hollow);
            if (cover <= 0) {
                continue;
            }
            const std::int32_t rich = floor_richness(sums[k], cover, p.seed, xm, zm);
            const std::int32_t leaf = sums[k] > 0 ? static_cast<std::int32_t>(std::int64_t{bsums[k]} * 1000 / sums[k]) : 0;
            const FloorMix mix = floor_mix(rich, leaf, p.seed, xm, zm);
            const std::uint32_t before = control[k];
            const std::uint32_t after = insert_floor(before, cover, mix);
            if (after == before) {
                continue;
            }
            control[k] = after;
            ++st.vertices;
            if (cover >= 500) {
                ++st.full;
                const int kind = floor_kind(mix);
                ++st.kinds[static_cast<std::size_t>(kind)];
                st.leaves += kind >= 2 && mix.b == FLOOR_LEAF_ID ? 1u : 0u;
                if (a.m >= 500 && sums[k] > st.densest_sum) {
                    st.densest_sum = sums[k];
                    st.densest_x = x;
                    st.densest_y = y;
                }
                if (a.m >= 500 && sums[k] == 0 && cover >= 900 && a.t <= ALP_SPARSE_T && a.t > st.highest_t) {
                    st.highest_t = a.t;
                    st.highest_x = x;
                    st.highest_y = y;
                }
            }
            if (colour.size() == 4 * total) {
                // r17: the drawn pair's colour scale (floor_colour_scale), the old one divided out.
                const Corners c = warped_corners(p, x, y);
                std::size_t nearest = 0;
                for (std::size_t q = 1; q < 4; ++q) {
                    nearest = c.w[q] > c.w[nearest] ? q : nearest;
                }
                const std::uint32_t own = (p.control[c.k[nearest]] >> 27) & 0x1Fu;
                for (std::size_t ch = 0; ch < 3; ++ch) {
                    const std::int64_t old_scale = std::max<std::int64_t>(1, floor_colour_scale(before, ch, own));
                    const std::int64_t new_scale = floor_colour_scale(after, ch, own);
                    const std::int64_t byte = (std::int64_t{colour[4 * k + ch]} * new_scale + old_scale / 2) / old_scale;
                    colour[4 * k + ch] = static_cast<std::uint8_t>(std::clamp<std::int64_t>(byte, 0, 255));
                }
            }
        }
    }
    return st;
}

void build_detail_band(const DetailPlan& p, int y0, int y1, std::span<float> heights, std::span<std::uint32_t> control,
                       std::span<std::uint8_t> colour, RockBandOut* rock_out) {
    const int v = p.v;
    y0 = std::clamp(y0, 0, v);
    y1 = std::clamp(y1, y0, v);
    if (y0 == y1) {
        return;
    }
    const bool maps = !control.empty() || !colour.empty();
    const int r0 = maps ? std::max(0, y0 - 1) : y0;
    const int r1 = maps ? std::min(v, y1 + 1) : y1;
    std::vector<std::int32_t> rows(static_cast<std::size_t>(r1 - r0) * static_cast<std::size_t>(v));
    for (int y = r0; y < r1; ++y) {
        for (int x = 0; x < v; ++x) {
            rows[at(v, x, y - r0)] = static_cast<std::int32_t>(field_mm(p, x, y));
        }
    }
    std::vector<std::int32_t> raw;
    if (p.water != nullptr) {
        // V3D-12 3.6: the carved field; the wet band reads the uncarved one.
        if (maps) {
            raw = rows;
        }
        const auto c0 = std::chrono::steady_clock::now();
        for (int y = r0; y < r1; ++y) {
            for (int x = 0; x < v; ++x) {
                std::int32_t& h = rows[at(v, x, y - r0)];
                h = static_cast<std::int32_t>(p.water->carve_mm(p.water->vertex_mm(x, y), h));
            }
        }
        if (p.carve_usec != nullptr) {
            const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - c0).count();
            p.carve_usec->fetch_add(static_cast<std::uint64_t>(us), std::memory_order_relaxed);
        }
    }
    // V3D-13 4.5 step 2: R on the band's rows and its extra rows; the
    // darkening of 4.6 on its own rows.
    std::vector<std::int32_t> rr;
    std::vector<std::uint8_t> dk;
    std::vector<RockParts> kp;  // r5 (4.7): the band's own rows, for the ground kinds
    std::vector<KindOut> kd;  // r6: the kinds of each of the band's vertices (the colour map's scale)
    if (p.rock != nullptr) {
        if (p.ground_kinds && !control.empty()) {
            kp.resize(static_cast<std::size_t>(y1 - y0) * static_cast<std::size_t>(v));
            kd.assign(kp.size(), KindOut{});
        }
        const auto t0 = std::chrono::steady_clock::now();
        rr.assign(rows.size(), 0);
        if (!colour.empty()) {
            dk.assign(static_cast<std::size_t>(y1 - y0) * static_cast<std::size_t>(v), 0);
        }
        for (int y = r0; y < r1; ++y) {
            for (int x = 0; x < v; ++x) {
                const RockParts parts = rock_at(*p.rock, p, x, y, rows[at(v, x, y - r0)]);
                rr[at(v, x, y - r0)] = parts.r;
                if (!dk.empty() && y >= y0 && y < y1) {
                    dk[at(v, x, y - y0)] = static_cast<std::uint8_t>(rock_dark(parts));
                }
                if (!kp.empty() && y >= y0 && y < y1) {
                    kp[at(v, x, y - y0)] = parts;
                }
            }
        }
        if (rock_out != nullptr) {
            const int per = std::max(1, 64 / p.s);
            const int tiles = (v + per - 1) / per;
            const int ty0 = y0 / per;
            const int ty1 = (y1 - 1) / per;
            std::vector<std::int32_t> local(static_cast<std::size_t>(ty1 - ty0 + 1) * static_cast<std::size_t>(tiles), -1);
            const std::size_t pp = static_cast<std::size_t>(per) * static_cast<std::size_t>(per);
            for (int y = y0; y < y1; ++y) {
                for (int x = 0; x < v; ++x) {
                    const std::int32_t r = rr[at(v, x, y - r0)];
                    if (r == 0) {
                        continue;
                    }
                    ++rock_out->nonzero;
                    const double rm = static_cast<double>(r) / 1000.0;
                    rock_out->sum_sq_m += rm * rm;
                    const std::size_t li = static_cast<std::size_t>(y / per - ty0) * static_cast<std::size_t>(tiles) + static_cast<std::size_t>(x / per);
                    if (local[li] < 0) {
                        local[li] = static_cast<std::int32_t>(rock_out->tile_ids.size());
                        rock_out->tile_ids.push_back(static_cast<std::uint32_t>((y / per) * tiles + x / per));
                        rock_out->values.resize(rock_out->values.size() + pp, 0);
                    }
                    rock_out->values[static_cast<std::size_t>(local[li]) * pp + static_cast<std::size_t>(y % per) * static_cast<std::size_t>(per) +
                                     static_cast<std::size_t>(x % per)] = r;
                }
            }
            rock_out->usec += static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
        }
    }
    for (int y = y0; y < y1; ++y) {
        for (int x = 0; x < v; ++x) {
            heights[at(v, x, y)] = p.rock != nullptr ? rock_drawn(p.rock->relief, rows[at(v, x, y - r0)], rr[at(v, x, y - r0)])
                                                     : static_cast<float>(rows[at(v, x, y - r0)]) / 1000.0f;
        }
    }
    if (!maps) {
        return;
    }
    // Control and colour read Hc (4.4, 4.6): B where R = 0.
    auto H = [&](int x, int y) -> std::int64_t {
        const std::size_t k = at(v, clampi(x, 0, v - 1), clampi(y, r0, r1 - 1) - r0);
        return p.rock != nullptr ? rock_hc(rows[k], rr[k], p.rock->kq) : rows[k];
    };
    for (int y = y0; y < y1; ++y) {
        for (int x = 0; x < v; ++x) {
            const std::size_t k = at(v, x, y);
            const Corners c = warped_corners(p, x, y);
            std::uint32_t r4_base = 0;
            if (!control.empty()) {
                control[k] = control_at(p, c, x, y, H(x, y), H(x - 1, y), H(x + 1, y), H(x, y - 1), H(x, y + 1));
                r4_base = control[k] >> 27;
                if (!kp.empty()) {
                    const RockParts& parts = kp[at(v, x, y - y0)];
                    if (parts.wk >= KIND_W_MIN) {
                        // r6 (4.7): the bilinear share of the coarse corners with the snow overlay.
                        std::int64_t sw = 0;
                        for (std::size_t q = 0; q < 4; ++q) {
                            sw += ((p.control[c.k[q]] >> 22) & 0x1Fu) == 12u ? c.w[q] : 0;
                        }
                        const KindOut ko = ground_kind(*p.rock, parts, static_cast<std::int64_t>(x) * p.s, static_cast<std::int64_t>(y) * p.s,
                                                       control[k], sw * 1000 / 65536);
                        control[k] = ko.control;
                        kd[at(v, x, y - y0)] = ko;
                        if (rock_out != nullptr) {
                            ++rock_out->kinds[static_cast<std::size_t>(ko.kind)];
                        }
                    }
                }
            }
            if (!colour.empty()) {
                auto rgba = colour_at(p, c);
                // r6: the macro colour and the darkening go by r4's base (the ground kinds may write a kind as base).
                if (p.macro && !control.empty() && macro_base(r4_base)) {
                    MacroPoint mp;
                    mp.xm = static_cast<std::int64_t>(x) * p.s;
                    mp.zm = static_cast<std::int64_t>(y) * p.s;
                    mp.h_mm = H(x, y);
                    mp.slope_pm = slope_pm(H(x - 1, y), H(x + 1, y), H(x, y - 1), H(x, y + 1), p.s);
                    mp.control = control[k];
                    const auto mb = macro_rgb(p.seed, mp);
                    for (std::size_t ch = 0; ch < 3; ++ch) {
                        rgba[ch] = macro_scale(rgba[ch], mb[ch]);
                    }
                }
                if (!dk.empty() && !control.empty()) {
                    // 4.6: gully floors and risers darkened, land bases only, never under snow.
                    const std::int64_t d = dk[at(v, x, y - y0)];
                    const std::uint32_t cc = control[k];
                    const bool snow = ((cc >> 22) & 0x1Fu) == 12 && ((cc >> 14) & 0xFFu) >= 128;
                    if (d > 0 && r4_base <= 10 && !snow) {
                        for (std::size_t ch = 0; ch < 3; ++ch) {
                            rgba[ch] = rock_dark_byte(rgba[ch], d);
                        }
                    }
                }
                if (!kd.empty()) {
                    const KindOut& ko = kd[at(v, x, y - y0)];
                    if (ko.dim_rgb[0] < 1000 || ko.dim_rgb[1] < 1000 || ko.dim_rgb[2] < 1000) {
                        for (std::size_t ch = 0; ch < 3; ++ch) {
                            rgba[ch] = kind_dim_byte(rgba[ch], kind_colour_scale(ko, ch));
                        }
                    }
                }
                for (std::size_t ch = 0; ch < 4; ++ch) {
                    colour[4 * k + ch] = rgba[ch];
                }
            }
            if (p.water != nullptr) {
                apply_water_ground(*p.water, x, y, raw[at(v, x, y - r0)], control.empty() ? nullptr : &control[k],
                                   colour.empty() ? nullptr : &colour[4 * k]);
            }
        }
    }
}

DetailBuffers build_detail_buffers(const DetailPlan& plan, int bands, bool with_maps) {
    DetailBuffers out;
    const std::size_t total = static_cast<std::size_t>(plan.v) * static_cast<std::size_t>(plan.v);
    out.heights.resize(total);
    if (with_maps) {
        out.control.resize(total);
        out.colour.resize(4 * total);
    }
    bands = std::max(1, bands);
    const int rows = (plan.v + bands - 1) / bands;
    std::vector<RockBandOut> rock(plan.rock != nullptr ? static_cast<std::size_t>(bands) : 0);
    for (int b = 0; b < bands; ++b) {
        build_detail_band(plan, b * rows, (b + 1) * rows, out.heights, out.control, out.colour,
                          rock.empty() ? nullptr : &rock[static_cast<std::size_t>(b)]);
    }
    if (plan.rock != nullptr) {
        out.rock = rock_tiles_for(plan.v, plan.s);
        merge_rock_bands(rock, out.rock);
    }
    return out;
}

GroundField build_ground_field(const DetailPlan& plan) {
    std::string problem;
    const std::optional<Layout> coarse = layout_for(plan.n, plan.n, problem);
    if (!coarse) {
        throw std::invalid_argument("build_ground_field: " + problem);
    }
    GroundField field;
    field.layout = fine_layout(*coarse, plan.s);
    field.f = plan.f;
    DetailBuffers b = build_detail_buffers(plan, 1, false);
    field.heights = std::move(b.heights);
    if (plan.rock != nullptr) {
        field.rock = std::move(b.rock);
        field.relief = plan.rock->relief;
    }
    return field;
}

// --- Stats ------------------------------------------------------------------------------------

std::vector<DetailTypeStats> detail_stats(const DetailPlan& p, const GroundField& field, const GroundCells& cells) {
    std::vector<DetailTypeStats> out;
    if (cells.type.empty() || field.heights.size() != static_cast<std::size_t>(p.v) * static_cast<std::size_t>(p.v)) {
        return out;
    }
    const int v = p.v;
    const int win = std::max(1, 64 / p.s);
    const int need = win * win / 2;
    std::array<std::vector<double>, 11> windows;
    std::array<std::uint64_t, 11> count{};
    std::array<std::uint64_t, 11> steep{};
    std::array<std::uint64_t, 11> steep_base{};
    const double tan35 = 0.7;
    for (int wy = 0; wy + win <= v; wy += win) {
        for (int wx = 0; wx + win <= v; wx += win) {
            std::array<double, 11> s{};
            std::array<double, 11> s2{};
            std::array<int, 11> c{};
            for (int y = wy; y < wy + win; ++y) {
                for (int x = wx; x < wx + win; ++x) {
                    const int i = std::min(x / p.f, p.n - 1);
                    const int j = std::min(y / p.f, p.n - 1);
                    const std::size_t k = at(p.n, i, j);
                    const std::uint8_t t = cells.type[k];
                    if (!is_land_type(t) || p.factors.w_noise[k] != 1000 ||
                        pad_noise_factor(p, static_cast<std::int64_t>(x) * p.s, static_cast<std::int64_t>(y) * p.s) != 1000) {
                        continue;
                    }
                    const double h = static_cast<double>(field.heights[at(v, x, y)]);
                    const double d = h - static_cast<double>(upsample_mm(p.hd, p.n, p.f, x, y)) / 1000.0;
                    s[t] += d;
                    s2[t] += d * d;
                    ++c[t];
                    const double dx = static_cast<double>(field.heights[at(v, std::min(x + 1, v - 1), y)]) -
                                      static_cast<double>(field.heights[at(v, std::max(x - 1, 0), y)]);
                    const double dz = static_cast<double>(field.heights[at(v, x, std::min(y + 1, v - 1))]) -
                                      static_cast<double>(field.heights[at(v, x, std::max(y - 1, 0))]);
                    if (std::sqrt(dx * dx + dz * dz) / (2.0 * p.s) > tan35) {
                        ++steep[t];
                    }
                    const auto up = [&](int ux, int uy) {
                        return static_cast<double>(upsample_mm(p.hd, p.n, p.f, std::clamp(ux, 0, v - 1), std::clamp(uy, 0, v - 1))) / 1000.0;
                    };
                    const double bx = up(x + 1, y) - up(x - 1, y);
                    const double bz = up(x, y + 1) - up(x, y - 1);
                    if (std::sqrt(bx * bx + bz * bz) / (2.0 * p.s) > tan35) {
                        ++steep_base[t];
                    }
                    ++count[t];
                }
            }
            for (std::size_t t = 0; t < 11; ++t) {
                if (c[t] >= need) {
                    const double mean = s[t] / c[t];
                    windows[t].push_back(std::sqrt(std::max(0.0, s2[t] / c[t] - mean * mean)));
                }
            }
        }
    }
    for (std::size_t t = 0; t < 11; ++t) {
        if (count[t] == 0) {
            continue;
        }
        DetailTypeStats st;
        st.type = static_cast<int>(t);
        st.vertices = count[t];
        st.windows = windows[t].size();
        if (!windows[t].empty()) {
            auto& w = windows[t];
            std::nth_element(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(w.size() / 2), w.end());
            st.rms = w[w.size() / 2];
        }
        st.steep_pm = 1000.0 * static_cast<double>(steep[t]) / static_cast<double>(count[t]);
        st.steep_base_pm = 1000.0 * static_cast<double>(steep_base[t]) / static_cast<double>(count[t]);
        out.push_back(st);
    }
    return out;
}

std::string detail_stats_text(std::span<const DetailTypeStats> stats) {
    static const char* names[11] = {"unknown", "grassland", "forest", "carr", "marsh", "fen",
                                    "steppe",  "heath",     "moor",   "alpine", "waste"};
    std::string out;
    for (const DetailTypeStats& s : stats) {
        if (!out.empty()) {
            out += "; ";
        }
        char buffer[128];
        std::snprintf(buffer, sizeof buffer, "%s rms %.2f m, steep %.2f (%.2f without detail)", names[s.type], s.rms,
                      s.steep_pm, s.steep_base_pm);
        out += buffer;
    }
    return out;
}

std::uint64_t fnv1a64(const void* data, std::size_t bytes) noexcept {
    const auto* p = static_cast<const std::uint8_t*>(data);
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (std::size_t i = 0; i < bytes; ++i) {
        h ^= p[i];
        h *= 0x100000001B3ull;
    }
    return h;
}

}  // namespace unmapped::terrain
