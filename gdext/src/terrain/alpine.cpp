#include "terrain/alpine.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <deque>
#include <string>

#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/rock_relief.hpp"

namespace unmapped::terrain {

namespace {

std::size_t idx(int n, int x, int y) noexcept {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
}

// Sliding max (want_max) or min over [i - r, i + r] of n values, monotonic queue.
template <class Get, class Put>
void slide(int n, int r, bool want_max, Get get, Put put) {
    std::deque<int> q;
    int next = 0;
    for (int i = 0; i < n; ++i) {
        for (; next < n && next <= i + r; ++next) {
            const std::int32_t v = get(next);
            while (!q.empty() && (want_max ? get(q.back()) <= v : get(q.back()) >= v)) {
                q.pop_back();
            }
            q.push_back(next);
        }
        while (q.front() < i - r) {
            q.pop_front();
        }
        put(i, get(q.front()));
    }
}

std::vector<std::int32_t> window_extreme(std::span<const std::int32_t> e, int n, int r, bool want_max) {
    std::vector<std::int32_t> rows(e.size()), out(e.size());
    for (int y = 0; y < n; ++y) {
        slide(n, r, want_max, [&](int i) { return e[idx(n, i, y)]; }, [&](int i, std::int32_t v) { rows[idx(n, i, y)] = v; });
    }
    for (int x = 0; x < n; ++x) {
        slide(n, r, want_max, [&](int i) { return rows[idx(n, x, i)]; }, [&](int i, std::int32_t v) { out[idx(n, x, i)] = v; });
    }
    return out;
}

// The mean over the window of r each way (clipped at the map's edge).
std::vector<std::int32_t> window_mean(std::span<const std::int32_t> e, int n, int r) {
    const std::size_t w = static_cast<std::size_t>(n) + 1;
    std::vector<std::int64_t> s(w * w, 0);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            s[static_cast<std::size_t>(y + 1) * w + static_cast<std::size_t>(x + 1)] =
                e[idx(n, x, y)] + s[static_cast<std::size_t>(y) * w + static_cast<std::size_t>(x + 1)] +
                s[static_cast<std::size_t>(y + 1) * w + static_cast<std::size_t>(x)] - s[static_cast<std::size_t>(y) * w + static_cast<std::size_t>(x)];
        }
    }
    std::vector<std::int32_t> out(e.size());
    for (int y = 0; y < n; ++y) {
        const int y0 = std::max(0, y - r);
        const int y1 = std::min(n, y + r + 1);
        for (int x = 0; x < n; ++x) {
            const int x0 = std::max(0, x - r);
            const int x1 = std::min(n, x + r + 1);
            const std::int64_t sum = s[static_cast<std::size_t>(y1) * w + static_cast<std::size_t>(x1)] -
                                     s[static_cast<std::size_t>(y0) * w + static_cast<std::size_t>(x1)] -
                                     s[static_cast<std::size_t>(y1) * w + static_cast<std::size_t>(x0)] +
                                     s[static_cast<std::size_t>(y0) * w + static_cast<std::size_t>(x0)];
            const std::int64_t count = static_cast<std::int64_t>(y1 - y0) * static_cast<std::int64_t>(x1 - x0);
            out[idx(n, x, y)] = static_cast<std::int32_t>(fdiv(sum, count));
        }
    }
    return out;
}

std::int64_t ramp(std::int64_t v, std::int64_t lo, std::int64_t hi) noexcept {
    if (v <= lo) {
        return 0;
    }
    if (v >= hi) {
        return 1000;
    }
    return (v - lo) * 1000 / (hi - lo);
}

}  // namespace

AlpineFrame build_alpine_frame(int n, std::span<const std::int16_t> elevation) {
    AlpineFrame f;
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (n <= 0 || elevation.size() != total) {
        return f;
    }
    f.n = n;
    std::vector<std::int32_t> e(total);
    for (std::size_t k = 0; k < total; ++k) {
        e[k] = std::max<std::int32_t>(0, elevation[k]);
    }
    f.summit_dm = window_mean(window_extreme(e, n, ALP_WINDOW, true), n, ALP_SMOOTH);
    f.foot_dm = window_mean(window_extreme(e, n, ALP_WINDOW, false), n, ALP_SMOOTH);
    const std::vector<std::int32_t> local = window_mean(e, n, ALP_SHELTER_R);
    f.t_pm.assign(total, 0);
    f.m_pm.assign(total, 0);
    f.shelter_pm.assign(total, 0);
    f.north_pm.assign(total, 0);
    f.slope_pm.assign(total, 0);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t k = idx(n, x, y);
            const std::int64_t S = std::max(f.summit_dm[k], e[k]);
            const std::int64_t F = std::min(f.foot_dm[k], e[k]);
            const std::int64_t H = S - F;
            if (elevation[k] <= 0 || H <= 0) {
                continue;
            }
            f.t_pm[k] = static_cast<std::int16_t>(std::clamp<std::int64_t>((e[k] - F) * 1000 / H, 0, 1000));
            f.m_pm[k] = static_cast<std::int16_t>(ramp(H, ALP_H0_DM, ALP_H1_DM) * ramp(f.t_pm[k], ALP_BODY_T0, ALP_BODY_T1) / 1000);
            f.shelter_pm[k] = static_cast<std::int16_t>(
                std::clamp<std::int64_t>((static_cast<std::int64_t>(local[k]) - e[k]) * 1000 / ALP_SHELTER_DM, -1000, 1000));
            const std::int64_t gz = static_cast<std::int64_t>(e[idx(n, x, std::min(y + 1, n - 1))]) - e[idx(n, x, std::max(y - 1, 0))];
            f.north_pm[k] = static_cast<std::int16_t>(std::clamp<std::int64_t>(gz * 1000 / ALP_NORTH_DM, 0, 1000));
            const std::int64_t gx = static_cast<std::int64_t>(e[idx(n, std::min(x + 1, n - 1), y)]) - e[idx(n, std::max(x - 1, 0), y)];
            f.slope_pm[k] = static_cast<std::int32_t>(isqrt64(gx * gx + gz * gz) * 1000 / 320);  // dm over 32 m
        }
    }
    return f;
}

AlpineAt alpine_at(const AlpineFrame& f, std::int64_t xm, std::int64_t zm) noexcept {
    AlpineAt a;
    if (!f.on()) {
        return a;
    }
    const int n = f.n;
    const std::int64_t i0 = std::clamp<std::int64_t>(fdiv(xm, 16), 0, n - 1);
    const std::int64_t j0 = std::clamp<std::int64_t>(fdiv(zm, 16), 0, n - 1);
    const std::int64_t fu = std::clamp<std::int64_t>(xm - 16 * i0, 0, 16);
    const std::int64_t fv = std::clamp<std::int64_t>(zm - 16 * j0, 0, 16);
    const int i1 = static_cast<int>(std::min<std::int64_t>(i0 + 1, n - 1));
    const int j1 = static_cast<int>(std::min<std::int64_t>(j0 + 1, n - 1));
    const std::array<std::size_t, 4> k = {idx(n, static_cast<int>(i0), static_cast<int>(j0)), idx(n, i1, static_cast<int>(j0)),
                                          idx(n, static_cast<int>(i0), j1), idx(n, i1, j1)};
    const std::array<std::int64_t, 4> w = {(16 - fu) * (16 - fv), fu * (16 - fv), (16 - fu) * fv, fu * fv};
    std::int64_t t = 0, m = 0, sh = 0, no = 0, h = 0, sl = 0;
    for (std::size_t q = 0; q < 4; ++q) {
        t += w[q] * f.t_pm[k[q]];
        m += w[q] * f.m_pm[k[q]];
        sh += w[q] * f.shelter_pm[k[q]];
        no += w[q] * f.north_pm[k[q]];
        sl += w[q] * f.slope_pm[k[q]];
        h += w[q] * (static_cast<std::int64_t>(f.summit_dm[k[q]]) - f.foot_dm[k[q]]);
    }
    a.t = static_cast<std::int32_t>(fdiv(t, 256));
    a.m = static_cast<std::int32_t>(fdiv(m, 256));
    a.shelter = static_cast<std::int32_t>(fdiv(sh, 256));
    a.north = static_cast<std::int32_t>(fdiv(no, 256));
    a.slope = static_cast<std::int32_t>(fdiv(sl, 256));
    a.height_dm = static_cast<std::int32_t>(std::max<std::int64_t>(0, fdiv(h, 256)));
    return a;
}

std::int32_t alpine_t_eff(const AlpineAt& a, std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept {
    const std::int64_t nz = noise_octave(patch_key(seed, ALP_WANDER_KEY), ALP_WANDER_LAMBDA_M, xm, zm);
    return static_cast<std::int32_t>(a.t + fdiv(ALP_WANDER_NOISE * nz, 32768) - ALP_WANDER_SHELTER * a.shelter / 1000 +
                                     ALP_WANDER_NORTH * a.north / 1000);
}

std::int32_t alpine_height_pm(std::int32_t t_eff, std::int32_t shelter, bool shrub) noexcept {
    const std::int64_t t = shrub ? static_cast<std::int64_t>(t_eff) - ALP_SHRUB_LIFT : t_eff;
    if (t <= ALP_THIN_T0) {
        return 1000;
    }
    if (t <= ALP_SPARSE_T) {
        return static_cast<std::int32_t>(1000 - (1000 - ALP_SPARSE_PM) * (t - ALP_THIN_T0) / (ALP_SPARSE_T - ALP_THIN_T0));
    }
    if (t >= ALP_TREE_LINE_T) {
        return 0;
    }
    // The sparse belt: fading to the line, and more and more only where sheltered.
    const std::int64_t u = (t - ALP_SPARSE_T) * 1000 / (ALP_TREE_LINE_T - ALP_SPARSE_T);
    const std::int64_t shelt = std::clamp<std::int64_t>(300 + static_cast<std::int64_t>(shelter), 0, 1000);
    const std::int64_t need = shrub ? 1000 - u / 2 + u / 2 * std::max<std::int64_t>(shelt, 500) / 1000 : 1000 - u + u * shelt / 1000;
    return static_cast<std::int32_t>(ALP_SPARSE_PM * (1000 - u) / 1000 * need / 1000);
}

std::int32_t alpine_slope_pm(std::int32_t slope_pm, bool shrub) noexcept {
    const std::int64_t none = shrub ? ALP_SHRUB_SLOPE_NONE : ALP_SLOPE_NONE;
    return static_cast<std::int32_t>(1000 - ramp(slope_pm, ALP_SLOPE_FULL, none));
}

std::int32_t alpine_scale_pm(std::int32_t t_eff) noexcept {
    return static_cast<std::int32_t>(1000 - ALP_STUNT_PM * ramp(t_eff, ALP_STUNT_T0, ALP_TREE_LINE_T) / 1000);
}

std::int32_t alpine_soil_pm(const AlpineFrame& f, std::uint64_t seed, std::int64_t xm, std::int64_t zm, std::int32_t kq,
                            std::int32_t vertex_slope_pm) noexcept {
    const AlpineAt a = alpine_at(f, xm, zm);
    if (a.m <= 0) {
        return 0;
    }
    const std::int64_t te = alpine_t_eff(a, seed, xm, zm);
    const std::int32_t drawn = static_cast<std::int32_t>(static_cast<std::int64_t>(a.slope) * kq / 1000);
    const std::int64_t d = static_cast<std::int64_t>(alpine_height_pm(static_cast<std::int32_t>(te), a.shelter, false)) *
                           alpine_slope_pm(drawn, false) / 1000 * a.m / 1000;
    const std::int64_t face = 1000 - ramp(vertex_slope_pm, ALP_SOIL_FACE_T0, ALP_SOIL_FACE_T1);
    return static_cast<std::int32_t>(std::min<std::int64_t>(1000, d * ALP_SOIL_GAIN / 1000) * face / 1000);
}

std::int32_t snow_temperature_offset(const AlpineFrame& f, std::size_t k) noexcept {
    if (!f.on() || k >= f.m_pm.size() || f.m_pm[k] <= 0) {
        return 0;
    }
    const std::int64_t H = static_cast<std::int64_t>(f.summit_dm[k]) - f.foot_dm[k];
    const std::int64_t share = SNOW_LOWER_PM + SNOW_NORTH_PM * f.north_pm[k] / 1000 + SNOW_SHELTER_PM * f.shelter_pm[k] / 1000;
    const std::int64_t dh = std::max<std::int64_t>(0, H * f.m_pm[k] / 1000 * share / 1000);
    return static_cast<std::int32_t>(-(dh * SNOW_LAPSE_PER_10KM_DM / 10000));
}

void lower_snow_line(const AlpineFrame& f, int n, std::span<const std::int16_t> elevation, std::span<const std::int16_t> temperature,
                     GroundCells& cells) {
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (!f.on() || f.n != n || temperature.size() != total || elevation.size() != total || cells.type.size() != total ||
        cells.snow_line.size() != total || cells.snow.size() != total) {
        return;
    }
    auto E = [&](int x, int y) {
        return static_cast<std::int64_t>(elevation[idx(n, std::clamp(x, 0, n - 1), std::clamp(y, 0, n - 1))]);
    };
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t k = idx(n, x, y);
            const std::uint8_t type = cells.type[k];
            if (!is_land_type(type)) {
                continue;
            }
            const std::int32_t off = snow_temperature_offset(f, k);
            if (off == 0) {
                continue;
            }
            const std::int64_t T = static_cast<std::int64_t>(temperature[k]) + off;
            const std::int64_t dx = E(x + 1, y) - E(x - 1, y);
            const std::int64_t dy = E(x, y + 1) - E(x, y - 1);
            cells.snow_line[k] = snow_line(x, y, T, isqrt64(dx * dx + dy * dy));
            if (type == static_cast<std::uint8_t>(GroundType::scree)) {
                const std::int64_t snow = T >= -20 ? 0 : T <= -60 ? 255 : ((-20 - T) * 255 + 20) / 40;
                cells.snow[k] = static_cast<std::uint8_t>(snow);
            }
        }
    }
}

std::int64_t fine_snow_blend(std::int64_t blend, std::uint64_t seed, std::int64_t xm, std::int64_t zm, std::int64_t curv_mm,
                             std::int32_t drawn_slope_pm) noexcept {
    // Most of the shift at the line's lower edge (blend near 128), a third of it elsewhere.
    const std::int64_t b = std::clamp<std::int64_t>(blend, 0, 255);
    const std::int64_t edge = std::max<std::int64_t>(333, 4 * b * (255 - b) * 1000 / (255 * 255));
    const std::int64_t hollow = std::clamp<std::int64_t>(curv_mm * 1000 / SNOW_HOLLOW_MM, -1000, 1000);
    const std::int64_t nz = noise_octave(patch_key(seed, SNOW_PATCH_KEY), SNOW_PATCH_LAMBDA_M, xm, zm);
    const std::int64_t shift = SNOW_HOLLOW_SHIFT * hollow / 1000 + fdiv(SNOW_PATCH_SHIFT * nz, 32768);
    std::int64_t out = b > 0 ? std::clamp<std::int64_t>(b + shift * edge / 1000, 0, 255) : 0;
    out = out * (1000 - ramp(drawn_slope_pm, SNOW_DRAWN_FULL, SNOW_DRAWN_NONE)) / 1000;
    return out;
}

std::int32_t control_bare_pm(std::uint32_t control, std::int32_t soil) noexcept {
    const std::uint32_t base = (control >> 27) & 0x1Fu;
    const std::uint32_t overlay = (control >> 22) & 0x1Fu;
    const std::int64_t blend = (control >> 14) & 0xFFu;
    const std::int64_t keep = 1000 - std::clamp<std::int64_t>(soil, 0, 1000);
    // Rock (discounted by the soil the forest could hold), scree and snow.
    auto bare = [keep](std::uint32_t id) -> std::int64_t {
        return id == 11 || id == 15 || id == 16 ? keep : id == 12 || id == 17 ? 1000 : 0;
    };
    std::int64_t s = (bare(base) * (255 - blend) + bare(overlay) * blend) / 1000;
    const std::int64_t snow = overlay == 12 ? 2 * blend : 0;
    return static_cast<std::int32_t>(std::min<std::int64_t>(255, std::max(s, snow)) * 1000 / 255);
}

std::int32_t litter_pm(std::int32_t sum_pm, std::uint64_t seed, std::int64_t xm, std::int64_t zm, std::int32_t m,
                       std::int32_t vertex_slope_pm, std::int32_t hollow_mm) noexcept {
    if (sum_pm <= 0 || m <= 0) {
        return 0;
    }
    const std::int64_t n0 = noise_octave(patch_key(seed, LIT_KEY), LIT_LAMBDA_M[0], xm, zm);
    const std::int64_t n1 = noise_octave(patch_key(seed, LIT_KEY + 1), LIT_LAMBDA_M[1], xm, zm);
    const std::int64_t s = sum_pm + fdiv(LIT_NOISE * fdiv(2 * n0 + n1, 3), 32768);
    std::int64_t l = ramp(s, LIT_S0, LIT_S1);
    l = l * std::min<std::int64_t>(1000, static_cast<std::int64_t>(m) * 1000 / LIT_GATE_M) / 1000;
    l = l * (1000 - ramp(vertex_slope_pm, ALP_SOIL_FACE_T0, ALP_SOIL_FACE_T1)) / 1000;
    l = l * (1000 - ramp(hollow_mm, LIT_HOLLOW_MM0, LIT_HOLLOW_MM1)) / 1000;
    return static_cast<std::int32_t>(l);
}

bool litter_takes(std::uint32_t id) noexcept { return id == 7 || id == 8 || id == 9 || id == 11 || id == 15 || id == 16; }

std::uint32_t insert_soil(std::uint32_t control, std::int64_t soil) noexcept {
    std::uint32_t base = (control >> 27) & 0x1Fu;
    std::uint32_t overlay = (control >> 22) & 0x1Fu;
    std::int64_t blend = (control >> 14) & 0xFFu;
    soil = std::clamp<std::int64_t>(soil, 0, 1000);
    if (soil == 0 || (overlay == 12 && blend >= 128)) {
        return control;
    }
    std::int64_t sb = (255 - blend) * 1000 / 255;
    std::int64_t so = 1000 - sb;
    std::int64_t sf = 0;
    if (litter_takes(base)) {
        sf += sb * soil / 1000;
        sb -= sb * soil / 1000;
    }
    if (litter_takes(overlay) && overlay != base) {
        sf += so * soil / 1000;
        so -= so * soil / 1000;
    }
    if (sf <= 0) {
        return control;
    }
    std::uint32_t nb = base;
    std::uint32_t no = overlay;
    if (base == ALP_SOIL_ID) {
        sb += sf;
    } else if (overlay == ALP_SOIL_ID) {
        so += sf;
    } else if (sf >= sb && sf >= so) {
        // The soil leads: it is the base, the larger of the others the overlay.
        nb = ALP_SOIL_ID;
        no = so > sb ? overlay : base;
        const std::int64_t other = std::max(sb, so);
        sb = sf;
        so = other;
    } else if (sb >= so) {
        if (sf > so) {
            no = ALP_SOIL_ID;
            so = sf;
        }
    } else if (sf > sb) {
        // The overlay leads, then the soil: soil as the base (a base id), the overlay kept.
        nb = ALP_SOIL_ID;
        sb = sf;
    }
    base = nb;
    overlay = no;
    if (base == overlay || sb + so <= 0) {
        overlay = base;
        blend = 0;
    } else {
        blend = (255 * so + (sb + so) / 2) / (sb + so);
    }
    return (control & 0x3FFFu) | (base << 27) | (overlay << 22) | (static_cast<std::uint32_t>(blend) << 14);
}

std::int64_t control_soil_share(std::uint32_t control) noexcept {
    const std::int64_t b8 = (control >> 14) & 0xFFu;
    return ((control >> 27) & 0x1Fu) == ALP_SOIL_ID ? 255 - b8 : ((control >> 22) & 0x1Fu) == ALP_SOIL_ID ? b8 : 0;
}

std::int32_t floor_cover_pm(std::int32_t wide_sum, std::uint64_t seed, std::int64_t xm, std::int64_t zm, std::int32_t m,
                            std::int32_t vertex_slope_pm, std::int32_t hollow_mm) noexcept {
    if (wide_sum <= 0 || m <= 0) {
        return 0;
    }
    const std::int64_t n0 = noise_octave(patch_key(seed, FLOOR_KEY), FLOOR_LAMBDA_M[0], xm, zm);
    const std::int64_t n1 = noise_octave(patch_key(seed, FLOOR_KEY + 1), FLOOR_LAMBDA_M[1], xm, zm);
    const std::int64_t w = wide_sum + fdiv(FLOOR_NOISE * fdiv(2 * n0 + n1, 3), 32768);
    std::int64_t c = ramp(w, FLOOR_W0, FLOOR_W1);
    c = c * std::min<std::int64_t>(1000, static_cast<std::int64_t>(m) * 1000 / LIT_GATE_M) / 1000;
    c = c * (1000 - ramp(vertex_slope_pm, FLOOR_FACE_T0, FLOOR_FACE_T1)) / 1000;
    c = c * (1000 - ramp(hollow_mm, LIT_HOLLOW_MM0, LIT_HOLLOW_MM1)) / 1000;
    return static_cast<std::int32_t>(c);
}

std::int32_t floor_richness(std::int32_t near_sum, std::int32_t cover_pm, std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept {
    const std::int64_t n0 = noise_octave(patch_key(seed, RICH_KEY), RICH_LAMBDA_M[0], xm, zm);
    const std::int64_t n1 = noise_octave(patch_key(seed, RICH_KEY + 1), RICH_LAMBDA_M[1], xm, zm);
    const std::int64_t edge = RICH_EDGE * (1000 - std::clamp<std::int64_t>(cover_pm, 0, 1000)) / 1000;
    return static_cast<std::int32_t>(near_sum + fdiv(RICH_NOISE * fdiv(3 * n0 + n1, 4), 32768) - edge);
}

FloorMix floor_mix(std::int32_t richness, std::int32_t leaf_pm, std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept {
    FloorMix f;
    if (richness < RICH_THIN1) {
        f.a = FLOOR_THIN_ID;
        f.b = FLOOR_MOSS_ID;
        f.b_pm = static_cast<std::int32_t>(ramp(richness, RICH_THIN0, RICH_THIN1));
        f.share_pm = THIN_SHARE_PM + (1000 - THIN_SHARE_PM) * f.b_pm / 1000;
        return f;
    }
    if (richness < RICH_MIX0) {
        return f;
    }
    const std::int64_t n = noise_octave(patch_key(seed, LEAF_KEY), LEAF_LAMBDA_M, xm, zm);
    const bool leaves = leaf_pm + fdiv(LEAF_NOISE * n, 32768) >= 500;
    f.b = leaves ? FLOOR_LEAF_ID : FLOOR_NEEDLE_ID;
    f.b_pm = static_cast<std::int32_t>(ramp(richness, RICH_MIX0, RICH_MIX1) * MIX_LITTER_PM / 1000 +
                                       ramp(richness, RICH_LITTER0, RICH_LITTER1) * (1000 - MIX_LITTER_PM) / 1000);
    return f;
}

int floor_kind(const FloorMix& f) noexcept {
    if (f.a == FLOOR_THIN_ID) {
        return f.b_pm < 500 ? 0 : 1;
    }
    if (f.a == f.b || f.b_pm < 200) {
        return 1;
    }
    return f.b_pm < 800 ? 2 : 3;
}

std::uint32_t insert_floor(std::uint32_t control, std::int64_t cover, const FloorMix& f) noexcept {
    const std::uint32_t base = (control >> 27) & 0x1Fu;
    const std::uint32_t overlay = (control >> 22) & 0x1Fu;
    const std::int64_t blend = (control >> 14) & 0xFFu;
    cover = std::clamp<std::int64_t>(cover, 0, 1000) * std::clamp<std::int64_t>(f.share_pm, 0, 1000) / 1000;
    if (cover == 0 || (overlay == 12 && blend >= 128)) {
        return control;
    }
    // The shares (per mille) by id: at most four ids (base, overlay, a, b).
    std::array<std::uint32_t, 4> ids{};
    std::array<std::int64_t, 4> sh{};
    std::size_t count = 0;
    auto add = [&](std::uint32_t id, std::int64_t share) {
        if (share <= 0) {
            return;
        }
        for (std::size_t k = 0; k < count; ++k) {
            if (ids[k] == id) {
                sh[k] += share;
                return;
            }
        }
        ids[count] = id;
        sh[count] = share;
        ++count;
    };
    const std::int64_t sb = base == overlay ? 1000 : (255 - blend) * 1000 / 255;
    const std::array<std::uint32_t, 2> own = {base, overlay};
    const std::array<std::int64_t, 2> own_share = {sb, 1000 - sb};
    std::int64_t taken = 0;
    for (std::size_t k = 0; k < 2; ++k) {
        const std::int64_t t = litter_takes(own[k]) ? own_share[k] * cover / 1000 : 0;
        taken += t;
        add(own[k], own_share[k] - t);
    }
    if (taken <= 0) {
        return control;
    }
    const std::int64_t tb = taken * std::clamp<std::int64_t>(f.b_pm, 0, 1000) / 1000;
    add(f.a, taken - tb);
    add(f.b, tb);
    // The two largest; on a tie the earlier (the vertex's own ids first).
    std::size_t i0 = 0;
    for (std::size_t k = 1; k < count; ++k) {
        i0 = sh[k] > sh[i0] ? k : i0;
    }
    std::size_t i1 = count;
    for (std::size_t k = 0; k < count; ++k) {
        if (k != i0 && (i1 == count || sh[k] > sh[i1])) {
            i1 = k;
        }
    }
    std::uint32_t nb = ids[i0];
    std::uint32_t no = ids[i0];
    std::int64_t nblend = 0;
    if (i1 < count && sh[i1] * 1000 >= 40 * (sh[i0] + sh[i1])) {
        // The vertex's old base stays the base when it is one of the two (cover reads the base).
        const bool swap = ids[i1] == base;
        nb = swap ? ids[i1] : ids[i0];
        no = swap ? ids[i0] : ids[i1];
        const std::int64_t s_b = swap ? sh[i1] : sh[i0];
        const std::int64_t s_o = swap ? sh[i0] : sh[i1];
        nblend = (255 * s_o + (s_b + s_o) / 2) / (s_b + s_o);
    }
    return (control & 0x3FFFu) | (nb << 27) | (no << 22) | (static_cast<std::uint32_t>(nblend) << 14);
}

std::int64_t floor_colour_scale(std::uint32_t control, std::size_t ch, std::uint32_t own_base) noexcept {
    ch = std::min<std::size_t>(ch, 2);
    auto scale = [&](std::uint32_t id) -> std::int64_t {
        if (id == own_base) {
            return 1000;
        }
        switch (id) {
        case FLOOR_THIN_ID:
            return LICHEN_DIM_PM;
        case FLOOR_MOSS_ID:
            return TURF_DIM_PM;
        case FLOOR_NEEDLE_ID:
        case FLOOR_LEAF_ID:
            return ALP_SOIL_RGB_PM[ch];
        case 15:
            return TONE_RGB_PM[1][ch];
        case 16:
            return TONE_RGB_PM[2][ch];
        default:
            return 1000;
        }
    };
    const std::uint32_t base = (control >> 27) & 0x1Fu;
    const std::uint32_t overlay = (control >> 22) & 0x1Fu;
    const std::int64_t blend = base == overlay ? 0 : (control >> 14) & 0xFFu;
    return (scale(base) * (255 - blend) + scale(overlay) * blend + 127) / 255;
}

std::vector<std::uint16_t> litter_sums(int v, int s, float half, std::span<const LitterTree> trees) {
    std::vector<std::uint16_t> sum(static_cast<std::size_t>(v) * static_cast<std::size_t>(v), 0);
    if (v <= 0 || s <= 0) {
        return sum;
    }
    const float fs = static_cast<float>(s);
    for (const LitterTree& t : trees) {
        if (t.r <= 0.0f) {
            continue;
        }
        const float cx = (t.x + half) / fs;
        const float cz = (t.z + half) / fs;
        const float rv = t.r / fs;
        const int x0 = std::max(0, static_cast<int>(std::ceil(cx - rv)));
        const int x1 = std::min(v - 1, static_cast<int>(std::floor(cx + rv)));
        const int y0 = std::max(0, static_cast<int>(std::ceil(cz - rv)));
        const int y1 = std::min(v - 1, static_cast<int>(std::floor(cz + rv)));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float d = std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cz) / rv;
                if (d >= 1.0f) {
                    continue;
                }
                std::uint16_t& c = sum[idx(v, x, y)];
                const int w = static_cast<int>(static_cast<float>(LIT_KERNEL_PM) * (1.0f - d));
                c = static_cast<std::uint16_t>(std::min(65535, static_cast<int>(c) + w));
            }
        }
    }
    return sum;
}

std::string alpine_quarters_text(const AlpineQuarters& q) {
    return "mountain trees by height quarter (foot to summit): " + std::to_string(q.trees[0]) + ", " + std::to_string(q.trees[1]) +
           ", " + std::to_string(q.trees[2]) + ", " + std::to_string(q.trees[3]) + " (mountain cells " + std::to_string(q.cells) + ")";
}

// --- Rounder summits (spec 20.2, r20) ---------------------------------------------------

std::vector<std::uint8_t> crest_texels(const AlpineFrame& f, const CrestInputs& in, CrestStats* stats) {
    const int n = in.n;
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    std::vector<std::uint8_t> out;
    if (n <= 2 || !f.on() || f.n != n || in.elevation.size() != total) {
        return out;
    }
    auto ok = [total](std::span<const std::uint8_t> s) { return s.size() == total; };
    std::vector<float> h(total);
    std::vector<std::uint8_t> wet(total, 0);
    for (std::size_t k = 0; k < total; ++k) {
        const std::int64_t e = in.elevation[k];
        h[k] = e > 0 ? static_cast<float>(relief_mm(e)) * 0.001f * in.k : 0.0f;
        const bool w = e <= 0 || (ok(in.water) && in.water[k] != 0) || (ok(in.river) && in.river[k] != 0) ||
                       (ok(in.type) && (in.type[k] == 13 || in.type[k] == 14));
        wet[k] = static_cast<std::uint8_t>(w ? 1 : 0);
    }
    // Dry: no wet cell within CREST_DRY_CELLS (a box, separable).
    std::vector<std::uint8_t> near_row(total, 0);
    std::vector<std::uint8_t> near(total, 0);
    const int r = CREST_DRY_CELLS;
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            std::uint8_t v = 0;
            for (int d = std::max(0, x - r); d <= std::min(n - 1, x + r) && v == 0; ++d) {
                v = wet[idx(n, d, y)];
            }
            near_row[idx(n, x, y)] = v;
        }
    }
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            std::uint8_t v = 0;
            for (int d = std::max(0, y - r); d <= std::min(n - 1, y + r) && v == 0; ++d) {
                v = near_row[idx(n, x, d)];
            }
            near[idx(n, x, y)] = v;
        }
    }
    auto H = [&h, n](int x, int y) { return h[idx(n, std::clamp(x, 0, n - 1), std::clamp(y, 0, n - 1))]; };
    std::vector<float> mean(total);
    std::vector<float> weight(total, 0.0f);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            float sum = 0.0f;
            float lo = H(x, y);
            float hi = lo;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const float v = H(x + dx, y + dy);
                    sum += v;
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                }
            }
            const std::size_t k = idx(n, x, y);
            mean[k] = sum / 9.0f;
            const float range = hi - lo;
            if (near[k] != 0 || f.m_pm[k] <= 0 || range <= CREST_RANGE_M[0]) {
                continue;
            }
            const float c = h[k] - (sum - h[k]) / 8.0f;
            const float q = std::clamp((c / range - CREST_Q[0]) / (CREST_Q[1] - CREST_Q[0]), 0.0f, 1.0f);
            const float hr = std::clamp((range - CREST_RANGE_M[0]) / (CREST_RANGE_M[1] - CREST_RANGE_M[0]), 0.0f, 1.0f);
            const float tw = static_cast<float>(ramp(f.t_pm[k], CREST_T[0], CREST_T[1])) / 1000.0f;
            weight[k] = q * hr * tw * static_cast<float>(f.m_pm[k]) / 1000.0f;
        }
    }
    out.assign(total * 4, 0);
    const float span = 2.0f * 16.0f;
    auto M = [&mean, n](int x, int y) { return mean[idx(n, std::clamp(x, 0, n - 1), std::clamp(y, 0, n - 1))]; };
    CrestStats st;
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t k = idx(n, x, y);
            const float gx = (M(x + 1, y) - M(x - 1, y)) / span;
            const float gz = (M(x, y + 1) - M(x, y - 1)) / span;
            const float l = std::sqrt(gx * gx + 1.0f + gz * gz);
            float w = weight[k];
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int xx = x + dx;
                    const int yy = y + dy;
                    if ((dx != 0 || dy != 0) && xx >= 0 && yy >= 0 && xx < n && yy < n && near[k] == 0) {
                        w = std::max(w, 0.5f * weight[idx(n, xx, yy)]);
                    }
                }
            }
            const auto enc = [](float v) { return static_cast<std::uint8_t>(std::clamp(std::lround((v + 1.0f) * 127.5f), 0L, 255L)); };
            out[4 * k + 0] = enc(-gx / l);
            out[4 * k + 1] = enc(-gz / l);
            out[4 * k + 2] = static_cast<std::uint8_t>(std::clamp(std::lround(w * 255.0f), 0L, 255L));
            out[4 * k + 3] = 255;
            st.cells += out[4 * k + 2] > 0 ? 1u : 0u;
            st.full += out[4 * k + 2] == 255 ? 1u : 0u;
        }
    }
    if (stats != nullptr) {
        *stats = st;
    }
    return out;
}

std::string crest_status_text(const CrestStats& s) {
    return "crest rounding: " + std::to_string(s.cells) + " cells, " + std::to_string(s.full) + " full";
}

}  // namespace unmapped::terrain
