#include "terrain/rock_relief.hpp"
#include "terrain/alpine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "terrain/detail.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/water.hpp"

namespace unmapped::terrain {

namespace {

std::size_t at(int n, int x, int y) {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
}

constexpr std::int64_t abs64(std::int64_t v) noexcept { return v < 0 ? -v : v; }

std::int16_t to16(std::int64_t v) noexcept { return static_cast<std::int16_t>(std::clamp<std::int64_t>(v, -32768, 32767)); }

// Bilinear of a coarse field at fine vertex (xf, yf): cell (i, j)'s value at
// vertex (i f, j f), as detail.cpp's bil.
std::int64_t bil16(const std::vector<std::int16_t>& field, int n, int f, int xf, int yf) noexcept {
    const int i0 = std::min(xf / f, n - 1);
    const int j0 = std::min(yf / f, n - 1);
    const int i1 = std::min(i0 + 1, n - 1);
    const int j1 = std::min(j0 + 1, n - 1);
    const std::int64_t a = std::clamp(xf - i0 * f, 0, f);
    const std::int64_t b = std::clamp(yf - j0 * f, 0, f);
    const std::int64_t F = f;
    const std::int64_t s = static_cast<std::int64_t>(field[at(n, i0, j0)]) * (F - a) * (F - b) +
                           static_cast<std::int64_t>(field[at(n, i1, j0)]) * a * (F - b) +
                           static_cast<std::int64_t>(field[at(n, i0, j1)]) * (F - a) * b +
                           static_cast<std::int64_t>(field[at(n, i1, j1)]) * a * b;
    return fdiv(s + F * F / 2, F * F);
}

// The smallest whole number at least 320 tan d, d = 0 to 89 degrees.
constexpr std::array<std::int32_t, 90> TAN320_CEIL = {
    0,   6,   12,  17,  23,  28,  34,  40,  45,  51,  57,  63,   69,   74,   80,   86,   92,   98,   104,  111,  117,  123,
    130, 136, 143, 150, 157, 164, 171, 178, 185, 193, 200, 208,  216,  225,  233,  242,  251,  260,  269,  279,  289,  299,
    310, 320, 332, 344, 356, 369, 382, 396, 410, 425, 441, 458,  475,  493,  513,  533,  555,  578,  602,  629,  657,  687,
    719, 754, 793, 834, 880, 930, 985, 1047, 1116, 1195, 1284, 1387, 1506, 1647, 1815, 2021, 2277, 2607, 3045, 3658, 4577, 6106,
    9164, 18333};

struct Corner4 {
    int i = 0, j = 0;
    float fu = 0.0f, fv = 0.0f;
};

// V3D-06's grid point of terrain_data.cpp, on a field's layout.
Corner4 corner_of(const Layout& layout, float X, float Z) {
    const float half = static_cast<float>(layout.n / 2);
    const float top = static_cast<float>(layout.n - 1);
    const float u = std::clamp(X / layout.spacing + half, 0.0f, top);
    const float v = std::clamp(Z / layout.spacing + half, 0.0f, top);
    Corner4 c;
    c.i = std::min(static_cast<int>(std::floor(u)), layout.n - 2);
    c.j = std::min(static_cast<int>(std::floor(v)), layout.n - 2);
    c.fu = u - static_cast<float>(c.i);
    c.fv = v - static_cast<float>(c.j);
    return c;
}

}  // namespace

// --- Calibration, gates, small functions ---------------------------------------------------

std::int32_t height_cal_pm_for(std::string_view) noexcept { return HEIGHT_CAL_PM_TODAY; }

std::int32_t relief_kq(float k) noexcept {
    return static_cast<std::int32_t>(std::lround(static_cast<double>(k) * 100.0)) * 10;
}

std::int64_t rock_gate(std::int64_t x, std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d) noexcept {
    if (x <= a) {
        return 0;
    }
    if (x < b) {
        return (x - a) * 1000 / (b - a);
    }
    if (x <= c) {
        return 1000;
    }
    if (x < d) {
        return (d - x) * 1000 / (d - c);
    }
    return 0;
}

std::int64_t gate_st(std::int64_t gd) noexcept { return rock_gate(gd, GATE_ST[0], GATE_ST[1], GATE_ST[2], GATE_ST[3]); }

std::int64_t gate_g(std::int64_t gd) noexcept {
    if (gd <= GATE_G[0]) {
        return 0;
    }
    return gd < GATE_G[1] ? (gd - GATE_G[0]) * 1000 / (GATE_G[1] - GATE_G[0]) : 1000;
}

std::int64_t gate_p(std::int64_t p) noexcept {
    if (p <= GATE_P[0]) {
        return 0;
    }
    return p < GATE_P[1] ? (p - GATE_P[0]) * 1000 / (GATE_P[1] - GATE_P[0]) : 1000;
}

std::int64_t ledge_share_h(std::int64_t p, std::int64_t h) noexcept {
    // Rounded to the nearest (r3; the spec's floor left the riser at gdv 56
    // 57 mm short of its 6 m, outside U199's 50).
    const std::int64_t q = 320 * std::max<std::int64_t>(1, h);
    return std::clamp<std::int64_t>(1000 - fdiv(ST_RISER_MM * std::max<std::int64_t>(0, p) * 1000 + q / 2, q), ST_LEDGE_MIN_PM,
                                    ST_LEDGE_MAX_PM);
}

std::int64_t ledge_share(std::int64_t gd) noexcept { return ledge_share_h(gd, ST_STEP_MM); }

std::int64_t bed_rise_pm(std::int64_t h) noexcept {
    return std::max<std::int64_t>(ST_LEDGE_RISE_PM, 1000 - ST_RISE_MAX_MM * 1000 / std::max<std::int64_t>(1, h));
}

std::int64_t strata_t(std::int64_t u, std::int64_t h, std::int64_t e, std::int64_t lv) noexcept {
    const std::int64_t ul = h * lv / 1000;
    if (u <= ul) {
        return fdiv(u * e, lv);
    }
    const std::int64_t base = fdiv(h * e, 1000);
    return base + fdiv((u - ul) * (h - base), std::max<std::int64_t>(1, h - ul));
}

std::int64_t strata_d(std::int64_t u, std::int64_t h, std::int64_t e, std::int64_t lv) noexcept { return strata_t(u, h, e, lv) - u; }

int strata_dip(std::uint64_t seed) noexcept { return static_cast<int>(mix64(seed ^ STRATA_KEY) >> 60); }

std::int64_t strata_dip_pm(std::uint64_t seed) noexcept {
    return ST_DIP_LO_PM + static_cast<std::int64_t>((mix64(seed ^ STRATA_KEY) & 0xFFFFFFFFull) % static_cast<std::uint64_t>(ST_DIP_SPAN_PM + 1));
}

BedBlock bed_block(std::uint64_t seed, std::int64_t j) noexcept {
    const std::uint64_t base = mix64(seed ^ BEDS_KEY ^ (static_cast<std::uint64_t>(j) * 0x9E3779B97F4A7C15ull));
    std::array<std::int64_t, ST_BEDS> wgt{};
    std::int64_t sum = 0;
    BedBlock b;
    for (int k = 0; k < ST_BEDS; ++k) {
        const std::uint64_t h = mix64(base + static_cast<std::uint64_t>(k) + 1);
        const std::int64_t q = static_cast<std::int64_t>(h % 1000);
        wgt[static_cast<std::size_t>(k)] = 100 + 900 * q * q / 1000000;
        sum += wgt[static_cast<std::size_t>(k)];
        if (((h >> 32) % static_cast<std::uint64_t>(ST_WEAK_IN)) == 0) {
            b.weak |= 1u << k;
        }
    }
    const std::int64_t extra = ST_BLOCK_MM - ST_BEDS * ST_BED_MIN_MM;
    std::int64_t acc = 0;
    b.start[0] = 0;
    for (int k = 0; k < ST_BEDS; ++k) {
        acc += wgt[static_cast<std::size_t>(k)];
        b.start[static_cast<std::size_t>(k) + 1] = static_cast<std::int32_t>((k + 1) * ST_BED_MIN_MM + extra * acc / sum);
    }
    return b;
}

int slope_degrees(std::int64_t g) noexcept {
    int d = 0;
    while (d + 1 < static_cast<int>(TAN320_CEIL.size()) && TAN320_CEIL[static_cast<std::size_t>(d + 1)] <= g) {
        ++d;
    }
    return d;
}

std::int64_t lwet_ramp(std::int64_t d) noexcept {
    if (d <= LWET_ZERO) {
        return 0;
    }
    return d >= LWET_FULL ? 1000 : (d - LWET_ZERO) * 1000 / (LWET_FULL - LWET_ZERO);
}

// --- 4.1 ------------------------------------------------------------------------------------

std::int64_t rock_weight(std::int64_t g, std::uint8_t type, bool painted, std::uint8_t water, std::int64_t mw, std::int64_t e_dm,
                         std::int32_t cal_pm) noexcept {
    if (!is_land_type(type) || painted || water != 0 || e_dm <= height_cal(RK_E_MIN_DM, cal_pm)) {
        return 0;
    }
    const std::int64_t lo = height_cal(RK_SLOPE_LO_G, cal_pm);
    const std::int64_t hi = height_cal(RK_SLOPE_HI_G, cal_pm);
    const std::int64_t s_t = std::clamp<std::int64_t>((g - lo) * 1000 / std::max<std::int64_t>(1, hi - lo), 0, 1000);
    const std::int64_t a_t = type == 9 ? RK_ALPINE_PM : 0;
    const std::int64_t m_t = std::max<std::int64_t>(RK_MW_FLOOR_PM, std::clamp<std::int64_t>((mw - RK_MW_LO_PM) * 1000 / RK_MW_SPAN_PM, 0, 1000));
    return std::max(s_t, a_t) * m_t / 1000;
}

RockCells build_rock_cells(const RockCellInputs& in) {
    const int n = in.n;
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    RockCells rc;
    rc.n = n;
    rc.kq = in.kq;
    rc.cal_pm = in.cal_pm;
    rc.rk.assign(total, 0);
    rc.l_wet.assign(total, 0);
    rc.ax.assign(total, 1024);
    rc.az.assign(total, 0);
    rc.g.assign(total, 0);
    rc.gd.assign(total, 0);
    if (n <= 0 || in.elevation.size() != total) {
        return rc;
    }
    const GroundCells* cells = in.cells;
    auto type_of = [&](std::size_t k) -> std::uint8_t {
        return cells != nullptr && cells->type.size() == total ? cells->type[k] : 0;
    };
    auto painted = [&](std::size_t k) { return cells != nullptr && cells->painted.size() == total && cells->painted[k] != 0; };
    auto E = [&](int x, int y) {
        return static_cast<std::int64_t>(in.elevation[at(n, std::clamp(x, 0, n - 1), std::clamp(y, 0, n - 1))]);
    };
    std::vector<std::uint8_t> wet(total, 0);
    for (std::size_t k = 0; k < total; ++k) {
        const std::uint8_t w = in.water.size() == total ? in.water[k] : 0;
        const std::uint8_t t = type_of(k);
        wet[k] = (w == 2 || w == 3 || t == 13 || t == 14) ? 1 : 0;
    }
    const std::vector<std::int32_t> dl = chamfer_distance(wet, n);
    // The 3 x 3 sum of hd (edges clamped), for the aspect.
    const bool have_hd = in.hd.size() == total;
    std::vector<std::int64_t> m3(total, 0);
    if (have_hd) {
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                std::int64_t s = 0;
                for (int b = -1; b <= 1; ++b) {
                    for (int a = -1; a <= 1; ++a) {
                        s += in.hd[at(n, std::clamp(x + a, 0, n - 1), std::clamp(y + b, 0, n - 1))];
                    }
                }
                m3[at(n, x, y)] = s;
            }
        }
    }
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t k = at(n, x, y);
            const std::int64_t dx = E(x + 1, y) - E(x - 1, y);
            const std::int64_t dy = E(x, y + 1) - E(x, y - 1);
            const std::int64_t g = isqrt64(dx * dx + dy * dy);
            const std::int64_t mw = in.mw.size() == total ? in.mw[k] : 0;
            const std::uint8_t w = in.water.size() == total ? in.water[k] : 0;
            rc.rk[k] = to16(rock_weight(g, type_of(k), painted(k), w, mw, in.elevation[k], in.cal_pm));
            rc.l_wet[k] = to16(lwet_ramp(dl[k]));
            rc.g[k] = to16(g);
            rc.gd[k] = to16(g * in.kq / 1000);
            if (have_hd) {
                const std::int64_t gx = m3[at(n, std::min(x + 1, n - 1), y)] - m3[at(n, std::max(x - 1, 0), y)];
                const std::int64_t gz = m3[at(n, x, std::min(y + 1, n - 1))] - m3[at(n, x, std::max(y - 1, 0))];
                const std::int64_t L = isqrt64(gx * gx + gz * gz);
                if (L > 0) {
                    rc.ax[k] = to16(-gx * 1024 / L);
                    rc.az[k] = to16(-gz * 1024 / L);
                }
            }
        }
    }
    return rc;
}

// --- 4.2 ------------------------------------------------------------------------------------

WaterGap build_water_gap(const WaterModel& m, int n) {
    WaterGap gap;
    gap.n = n;
    gap.origin_mm = -8000 * static_cast<std::int64_t>(n);
    gap.pieces = static_cast<std::uint32_t>(m.net.pieces.size());
    gap.ribbon_gap = ribbon_gap_mm(m.grid.s_mm);
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    // The boxes of the level tiles' level vertices (pools, lakes, channels).
    const LevelTiles& lt = m.levels;
    if (lt.tiles > 0 && m.grid.v > 0) {
        for (int ty = 0; ty < lt.tiles; ++ty) {
            for (int tx = 0; tx < lt.tiles; ++tx) {
                if (lt.slot[static_cast<std::size_t>(ty) * static_cast<std::size_t>(lt.tiles) + static_cast<std::size_t>(tx)] < 0) {
                    continue;
                }
                bool any = false;
                WaterGap::Box b{0, 0, 0, 0};
                for (int ly = 0; ly < lt.per; ++ly) {
                    for (int lx = 0; lx < lt.per; ++lx) {
                        const int xf = tx * lt.per + lx;
                        const int yf = ty * lt.per + ly;
                        if (xf >= m.grid.v || yf >= m.grid.v || m.level_at_vertex(xf, yf) == NO_LEVEL) {
                            continue;
                        }
                        const PointMm p = m.vertex_mm(xf, yf);
                        if (!any) {
                            b = {p.x, p.z, p.x, p.z};
                            any = true;
                        } else {
                            b.x0 = std::min(b.x0, p.x);
                            b.z0 = std::min(b.z0, p.z);
                            b.x1 = std::max(b.x1, p.x);
                            b.z1 = std::max(b.z1, p.z);
                        }
                    }
                }
                if (any) {
                    gap.boxes.push_back(b);
                }
            }
        }
    }
    // Squares of influence, then the cells they meet (CSR in id order).
    struct Square {
        std::int64_t x0, z0, x1, z1;
    };
    std::vector<Square> sq;
    sq.reserve(m.net.pieces.size() + gap.boxes.size());
    for (const Piece& p : m.net.pieces) {
        const std::int64_t r = std::max(p.w_in, p.w_out) / 2 + (p.kind == PieceKind::channel ? GAP_MM : gap.ribbon_gap) + GAP_RAMP_MM;
        Square s{p.p[0].x, p.p[0].z, p.p[0].x, p.p[0].z};
        for (const PointMm& q : p.p) {
            s.x0 = std::min(s.x0, q.x);
            s.z0 = std::min(s.z0, q.z);
            s.x1 = std::max(s.x1, q.x);
            s.z1 = std::max(s.z1, q.z);
        }
        sq.push_back({s.x0 - r, s.z0 - r, s.x1 + r, s.z1 + r});
    }
    for (const WaterGap::Box& b : gap.boxes) {
        sq.push_back({b.x0 - GAP_INDEX_MM, b.z0 - GAP_INDEX_MM, b.x1 + GAP_INDEX_MM, b.z1 + GAP_INDEX_MM});
    }
    auto cell_range = [&](std::int64_t lo, std::int64_t hi) {
        const int c0 = static_cast<int>(std::clamp<std::int64_t>(fdiv(lo - gap.origin_mm, 16000), 0, n - 1));
        const int c1 = static_cast<int>(std::clamp<std::int64_t>(fdiv(hi - gap.origin_mm, 16000), 0, n - 1));
        return std::pair<int, int>{c0, c1};
    };
    std::vector<std::uint32_t> count(cells + 1, 0);
    for (const Square& s : sq) {
        const auto [x0, x1] = cell_range(s.x0, s.x1);
        const auto [z0, z1] = cell_range(s.z0, s.z1);
        for (int z = z0; z <= z1; ++z) {
            for (int x = x0; x <= x1; ++x) {
                ++count[at(n, x, z)];
            }
        }
    }
    gap.first.assign(cells + 1, 0);
    for (std::size_t k = 0; k < cells; ++k) {
        gap.first[k + 1] = gap.first[k] + count[k];
    }
    gap.ids.assign(gap.first[cells], 0);
    std::vector<std::uint32_t> fill(gap.first.begin(), gap.first.end() - 1);
    for (std::size_t id = 0; id < sq.size(); ++id) {
        const Square& s = sq[id];
        const auto [x0, x1] = cell_range(s.x0, s.x1);
        const auto [z0, z1] = cell_range(s.z0, s.z1);
        for (int z = z0; z <= z1; ++z) {
            for (int x = x0; x <= x1; ++x) {
                gap.ids[fill[at(n, x, z)]++] = static_cast<std::uint32_t>(id);
            }
        }
    }
    return gap;
}

std::int64_t water_gap_tau(const WaterGap& gap, const WaterModel& m, std::int64_t x_mm, std::int64_t z_mm, std::int64_t gap_mm,
                           std::int64_t ramp_mm) noexcept {
    if (gap.n <= 0 || gap.first.empty()) {
        return 1000;
    }
    const int cx = static_cast<int>(std::clamp<std::int64_t>(fdiv(x_mm - gap.origin_mm, 16000), 0, gap.n - 1));
    const int cz = static_cast<int>(std::clamp<std::int64_t>(fdiv(z_mm - gap.origin_mm, 16000), 0, gap.n - 1));
    const std::size_t k = at(gap.n, cx, cz);
    std::int64_t tau = 1000;
    for (std::uint32_t e = gap.first[k]; e < gap.first[k + 1]; ++e) {
        const std::uint32_t id = gap.ids[e];
        std::int64_t r = 0;
        std::int64_t reach = 0;
        if (id < gap.pieces) {
            const Piece& p = m.net.pieces[id];
            const PieceHit h = piece_hit(p, PointMm{x_mm, z_mm});
            r = h.r;
            // The ribbons' LOD slack is for the drawn ground (R); the kinds (r7) change textures only.
            reach = width_at(p, h) / 2 + (p.kind == PieceKind::channel || gap_mm != GAP_MM ? 0 : gap.ribbon_gap - GAP_MM);
        } else {
            const WaterGap::Box& b = gap.boxes[id - gap.pieces];
            const std::int64_t dx = std::max<std::int64_t>({b.x0 - x_mm, 0, x_mm - b.x1});
            const std::int64_t dz = std::max<std::int64_t>({b.z0 - z_mm, 0, z_mm - b.z1});
            r = isqrt64(dx * dx + dz * dz);
        }
        tau = std::min(tau, std::clamp<std::int64_t>((r - reach - gap_mm) * 1000 / ramp_mm, 0, 1000));
        if (tau == 0) {
            break;
        }
    }
    return tau;
}

// --- 4.3 ------------------------------------------------------------------------------------

RockPlan make_rock_plan(RockCells cells, const WaterModel* water, std::uint64_t seed, Relief relief) {
    RockPlan rp;
    rp.kq = cells.kq;
    rp.cells = std::move(cells);
    rp.water = water;
    if (water != nullptr) {
        rp.gap = build_water_gap(*water, rp.cells.n);
    }
    rp.seed = seed;
    rp.relief = relief;
    rp.dip = strata_dip(seed);
    rp.dx = DIR16[static_cast<std::size_t>(rp.dip)][0];
    rp.dz = DIR16[static_cast<std::size_t>(rp.dip)][1];
    rp.dip_pm = strata_dip_pm(seed);
    rp.warp_keys = {patch_key(seed, 21), patch_key(seed, 26)};
    rp.ledge_keys = {patch_key(seed, 27), patch_key(seed, 28)};
    for (std::size_t i = 0; i < 2; ++i) {
        rp.gul_keys[i] = patch_key(seed, 22 + static_cast<int>(i));
        rp.kn_keys[i] = patch_key(seed, 24 + static_cast<int>(i));
    }
    for (std::size_t i = 0; i < rp.kind_keys.size(); ++i) {
        rp.kind_keys[i] = patch_key(seed, 29 + static_cast<int>(i));
    }
    // Bedding heights within about +-33 km: every sigma of a 2048 map at 20 deg dip and k 1.
    rp.bed_j0 = -256;
    rp.beds.reserve(512);
    for (std::int64_t j = rp.bed_j0; j < rp.bed_j0 + 512; ++j) {
        rp.beds.push_back(bed_block(seed, j));
    }
    return rp;
}

BedAt bed_at(const RockPlan& rp, std::int64_t sigma) noexcept {
    const std::int64_t j = fdiv(sigma, ST_BLOCK_MM);
    const std::int64_t off = sigma - j * ST_BLOCK_MM;
    const std::int64_t i = j - rp.bed_j0;
    const BedBlock blk = i >= 0 && i < static_cast<std::int64_t>(rp.beds.size()) ? rp.beds[static_cast<std::size_t>(i)] : bed_block(rp.seed, j);
    int k = 0;
    while (k + 1 < ST_BEDS && blk.start[static_cast<std::size_t>(k) + 1] <= off) {
        ++k;
    }
    BedAt out;
    out.h = blk.start[static_cast<std::size_t>(k) + 1] - blk.start[static_cast<std::size_t>(k)];
    out.u = off - blk.start[static_cast<std::size_t>(k)];
    out.weak = ((blk.weak >> k) & 1u) != 0;
    out.hash = mix64(mix64(rp.seed ^ BEDS_KEY ^ (static_cast<std::uint64_t>(j) * 0x9E3779B97F4A7C15ull)) + static_cast<std::uint64_t>(k) + 1);
    return out;
}

namespace {

struct ToneGroup {
    std::int64_t lo = 0, hi = 0;  // mm, absolute bedding height
    std::uint8_t tone = 11;
    std::uint8_t angle = 0;
};

// r6 (4.7): the tone groups of block j: runs of beds at least TONE_MIN_MM
// thick (a thinner last run joins the one before), each with the tone and
// angle of its first bed's hash; neighbouring runs of one tone merge.
int block_groups(const RockPlan& rp, std::int64_t j, std::array<ToneGroup, ST_BEDS>& out) noexcept {
    const std::int64_t i = j - rp.bed_j0;
    const BedBlock blk = i >= 0 && i < static_cast<std::int64_t>(rp.beds.size()) ? rp.beds[static_cast<std::size_t>(i)] : bed_block(rp.seed, j);
    const std::uint64_t bh = mix64(rp.seed ^ BEDS_KEY ^ (static_cast<std::uint64_t>(j) * 0x9E3779B97F4A7C15ull));
    const std::int64_t z = j * ST_BLOCK_MM;
    int n = 0;
    std::size_t k0 = 0;
    for (std::size_t k = 0; k < static_cast<std::size_t>(ST_BEDS); ++k) {
        const std::int64_t lo = blk.start[k0];
        const std::int64_t hi = blk.start[k + 1];
        if (hi - lo < TONE_MIN_MM && k + 1 < static_cast<std::size_t>(ST_BEDS)) {
            continue;
        }
        if (hi - lo < TONE_MIN_MM && n > 0) {
            out[static_cast<std::size_t>(n - 1)].hi = z + hi;
        } else {
            const std::uint64_t h = mix64(bh + static_cast<std::uint64_t>(k0) + 1);
            out[static_cast<std::size_t>(n)] = ToneGroup{z + lo, z + hi, bed_rock_id(h), static_cast<std::uint8_t>((h >> 48) & 0xFu)};
            ++n;
        }
        k0 = k + 1;
    }
    int m = 0;
    for (int g = 0; g < n; ++g) {
        if (m > 0 && out[static_cast<std::size_t>(m - 1)].tone == out[static_cast<std::size_t>(g)].tone) {
            out[static_cast<std::size_t>(m - 1)].hi = out[static_cast<std::size_t>(g)].hi;
        } else {
            out[static_cast<std::size_t>(m++)] = out[static_cast<std::size_t>(g)];
        }
    }
    return m;
}

}  // namespace

ToneAt tone_at(const RockPlan& rp, std::int64_t sigma) noexcept {
    const std::int64_t j = fdiv(sigma, ST_BLOCK_MM);
    std::array<ToneGroup, ST_BEDS> g{};
    const int n = block_groups(rp, j, g);
    int i = 0;
    while (i + 1 < n && g[static_cast<std::size_t>(i)].hi <= sigma) {
        ++i;
    }
    const ToneGroup& at_g = g[static_cast<std::size_t>(i)];
    ToneAt out;
    out.tone = at_g.tone;
    out.angle = at_g.angle;
    out.d_lo = sigma - at_g.lo;
    out.d_hi = at_g.hi - sigma;
    std::array<ToneGroup, ST_BEDS> o{};
    if (i > 0) {
        out.below = g[static_cast<std::size_t>(i - 1)].tone;
    } else {
        const int m = block_groups(rp, j - 1, o);
        out.below = o[static_cast<std::size_t>(m - 1)].tone;
    }
    if (i + 1 < n) {
        out.above = g[static_cast<std::size_t>(i + 1)].tone;
    } else {
        block_groups(rp, j + 1, o);
        out.above = o[0].tone;
    }
    return out;
}

std::int64_t strata_rise(const RockPlan& rp, std::int64_t gd, std::int64_t ax, std::int64_t az) noexcept {
    const std::int64_t dipg = 320 * rp.dip_pm / 1000;
    return gd - fdiv(dipg * (rp.dx * ax + rp.dz * az), 1024 * 1024);
}

std::int64_t ledge_noise(const RockPlan& rp, std::int64_t xm, std::int64_t zm) noexcept {
    const std::int64_t n = fdiv(2 * static_cast<std::int64_t>(noise_octave(rp.ledge_keys[0], LEDGE_LAMBDA_M[0], xm, zm)) +
                                    noise_octave(rp.ledge_keys[1], LEDGE_LAMBDA_M[1], xm, zm),
                                3);
    return std::clamp<std::int64_t>((n - LEDGE_T0) * 1000 / (LEDGE_T1 - LEDGE_T0), 0, 1000);
}

std::int64_t ledge_gully_fade(std::int64_t c0) noexcept {
    return std::clamp<std::int64_t>((c0 - LEDGE_GUL_LO) * 1000 / LEDGE_GUL_SPAN, 0, 1000);
}

namespace {

std::int64_t omega_with_gap(const RockPlan& rp, const DetailPlan& dp, int xf, int yf, std::int64_t gap_mm, std::int64_t ramp_mm) noexcept {
    const RockCells& c = rp.cells;
    if (c.n != dp.n || c.rk.empty()) {
        return 0;
    }
    const std::int64_t rk = bil16(c.rk, c.n, dp.f, xf, yf);
    if (rk <= 0) {
        return 0;
    }
    const std::int64_t xm = static_cast<std::int64_t>(xf) * dp.s;
    const std::int64_t zm = static_cast<std::int64_t>(yf) * dp.s;
    const std::int64_t pad = pad_noise_factor(dp, xm, zm);
    if (pad <= 0) {
        return 0;
    }
    std::int64_t tau = bil16(c.l_wet, c.n, dp.f, xf, yf);
    if (tau > 0 && rp.water != nullptr) {
        const std::int64_t origin = -8000 * static_cast<std::int64_t>(dp.n);
        tau = std::min(tau, water_gap_tau(rp.gap, *rp.water, origin + 1000 * xm, origin + 1000 * zm, gap_mm, ramp_mm));
    }
    return rk * pad / 1000 * tau / 1000;
}

}  // namespace

std::int64_t rock_omega(const RockPlan& rp, const DetailPlan& dp, int xf, int yf) noexcept {
    return omega_with_gap(rp, dp, xf, yf, GAP_MM, GAP_RAMP_MM);
}

std::int64_t kind_omega(const RockPlan& rp, const DetailPlan& dp, int xf, int yf) noexcept {
    return omega_with_gap(rp, dp, xf, yf, KIND_GAP_MM, KIND_GAP_RAMP_MM);
}

GullyFrames gully_frames(std::int64_t ax, std::int64_t az) noexcept {
    std::size_t q = 0;
    std::int64_t best = 0;
    for (std::size_t i = 0; i < DIR16.size(); ++i) {
        const std::int64_t d = DIR16[i][0] * ax + DIR16[i][1] * az;
        if (i == 0 || d > best) {
            best = d;
            q = i;
        }
    }
    const auto cross = [ax, az](std::size_t i) { return DIR16[i][0] * az - DIR16[i][1] * ax; };
    const std::int64_t c1 = cross(q);
    const std::size_t q2 = c1 >= 0 ? (q + 1) % 16 : (q + 15) % 16;
    const std::int64_t s1 = abs64(c1);
    const std::int64_t s2 = abs64(cross(q2));
    GullyFrames f;
    f.q = {q, q2};
    const std::int64_t w2 = s1 + s2 > 0 ? s1 * 1000 / (s1 + s2) : 0;
    f.w = {1000 - w2, w2};
    return f;
}

RockParts rock_terms(const RockPlan& rp, std::int64_t w, std::int64_t gdv, std::int64_t ax, std::int64_t az, std::int64_t xm,
                     std::int64_t zm, std::int64_t b_mm) noexcept {
    RockParts out;
    if (w <= 0) {
        return out;
    }
    const std::int64_t bd = b_mm > 0 ? fdiv(b_mm * rp.kq, 1000) : b_mm;
    // Strata ledges (r4): tilted, warped beds of the world's thickness sequence.
    const std::int64_t x_mm = 1000 * xm;
    const std::int64_t z_mm = 1000 * zm;
    const std::int64_t sigma = bd + fdiv(rp.dip_pm * (rp.dx * x_mm + rp.dz * z_mm), 1024 * 1000) +
                               fdiv(ST_WARP_MM[0] * noise_octave(rp.warp_keys[0], ST_WARP_LAMBDA_M[0], xm, zm) +
                                        ST_WARP_MM[1] * noise_octave(rp.warp_keys[1], ST_WARP_LAMBDA_M[1], xm, zm),
                                    32768);
    const BedAt bed = bed_at(rp, sigma);
    const std::int64_t p = strata_rise(rp, gdv, ax, az);
    const std::int64_t e = bed_rise_pm(bed.h);
    const std::int64_t lv = std::max(ledge_share_h(p, bed.h), e + 100);
    const std::int64_t ul = bed.h * lv / 1000;
    const std::int64_t c_off = fdiv(ST_STEP_MM * (ledge_share(std::max<std::int64_t>(0, p)) - ST_LEDGE_RISE_PM), 2000);
    const std::int64_t d_bed = bed.weak ? 0 : strata_d(bed.u, bed.h, e, lv);
    // r5 (4.6): gentle rock outcrops as low tilted slab steps, with grooves and knobs.
    const std::int64_t w_lo = 1000 - gate_g(gdv);
    const std::int64_t w_st = std::max(std::min(gate_st(gdv), gate_p(p)), w_lo * DOME_ST_PM / 1000);
    // Gullies, long down the fall line. r3 (as built): the noise is read in
    // the two DIR16 frames either side of the aspect and blended by angle
    // (the spec's rotation by the vertex's own aspect turns the whole world's
    // coordinates, so on a curved slope neighbouring vertices 4 m apart read
    // the noise up to a wavelength apart: spikes, not gullies).
    const std::int64_t xd = 10 * xm;
    const std::int64_t zd = 10 * zm;
    const GullyFrames fr = gully_frames(ax, az);
    std::array<std::int64_t, 2> c{};
    for (std::size_t i = 0; i < 2; ++i) {
        std::int64_t acc = 0;
        for (std::size_t f = 0; f < 2; ++f) {
            const std::int64_t dx = DIR16[fr.q[f]][0];
            const std::int64_t dz = DIR16[fr.q[f]][1];
            const std::int64_t a = fdiv(-dz * xd + dx * zd, 1024) + (std::int64_t{1} << 20);
            const std::int64_t b = fdiv(fdiv(dx * xd + dz * zd, 1024), GUL_STRETCH) + (std::int64_t{1} << 20);
            acc += fr.w[f] * (2 * abs64(noise_octave(rp.gul_keys[i], GUL_LAMBDA_DM[i], a, b)) - 32768);
        }
        c[i] = fdiv(acc, 1000);
    }
    const std::int64_t gul = fdiv(GUL_AMP_MM[0] * c[0] + GUL_AMP_MM[1] * c[1], 32768);
    const std::int64_t w_g = std::max(gate_g(gdv), w_lo * DOME_GUL_PM / 1000);
    // Knobs.
    std::int64_t ks = 0;
    for (std::size_t i = 0; i < 2; ++i) {
        ks += KN_AMP_MM[i] * (32767 - 2 * abs64(noise_octave(rp.kn_keys[i], KN_LAMBDA_DM[i], xd, zd)));
    }
    const std::int64_t kn = fdiv(fdiv(ks, 32768) * (1000 + w_lo * DOME_KN_PM / 1000), 1000);
    // Ledges start and stop (noise), and die out in gully floors.
    const std::int64_t ls = w_st > 0 ? ledge_noise(rp, xm, zm) * ledge_gully_fade(c[0]) / 1000 : 0;
    const std::int64_t d_st = fdiv(ls * (d_bed + c_off), 1000);
    const std::int64_t sum = fdiv(w_st * d_st, 1000) + fdiv(w_g * gul, 1000) + kn;
    out.r = static_cast<std::int32_t>(std::clamp<std::int64_t>(fdiv(w * sum, 1000), -ROCK_MAX_MM, ROCK_MAX_MM));
    out.w = static_cast<std::int32_t>(w);
    out.w_st = static_cast<std::int32_t>(w_st);
    out.w_g = static_cast<std::int32_t>(w_g);
    out.c0 = static_cast<std::int32_t>(c[0]);
    out.ls = static_cast<std::int32_t>(ls);
    out.weak = bed.weak;
    out.riser = !bed.weak && bed.u > ul;
    out.foot = !bed.weak && w_st >= 300 && ls >= 300 && bed.u <= ul && bed.u >= ul - TALUS_MM;
    out.sigma = sigma;
    out.h = static_cast<std::int32_t>(bed.h);
    out.u = static_cast<std::int32_t>(bed.u);
    out.ul = static_cast<std::int32_t>(ul);
    out.gd = static_cast<std::int32_t>(std::clamp<std::int64_t>(gdv, 0, 1 << 20));
    // |grad sigma|: the drawn base rises against the downslope (ax, az), the dip along (dx, dz).
    const std::int64_t tan_pm = gdv * 1000 / 320;
    const std::int64_t gx = fdiv(-tan_pm * ax + rp.dip_pm * rp.dx, 1024);
    const std::int64_t gz = fdiv(-tan_pm * az + rp.dip_pm * rp.dz, 1024);
    out.grad = static_cast<std::int32_t>(std::clamp<std::int64_t>(isqrt64(gx * gx + gz * gz), GRAD_MIN_PM, 1 << 20));
    out.wk = out.w;
    return out;
}

RockParts rock_at(const RockPlan& rp, const DetailPlan& dp, int xf, int yf, std::int64_t b_mm) noexcept {
    // r7 (4.7): the parts are formed wherever the ground kinds' weight is
    // above 0; R and w stay those of the relief's own weight (0 near water).
    const std::int64_t w = rock_omega(rp, dp, xf, yf);
    const std::int64_t wk = std::max(w, kind_omega(rp, dp, xf, yf));
    if (wk <= 0) {
        return RockParts{};
    }
    const RockCells& c = rp.cells;
    const std::int64_t gdv = bil16(c.gd, c.n, dp.f, xf, yf);
    std::int64_t ax = bil16(c.ax, c.n, dp.f, xf, yf);
    std::int64_t az = bil16(c.az, c.n, dp.f, xf, yf);
    const std::int64_t L = isqrt64(ax * ax + az * az);
    if (L > 0) {
        ax = ax * 1024 / L;
        az = az * 1024 / L;
    } else {
        ax = 1024;
        az = 0;
    }
    RockParts out = rock_terms(rp, wk, gdv, ax, az, static_cast<std::int64_t>(xf) * dp.s, static_cast<std::int64_t>(yf) * dp.s, b_mm);
    out.wk = static_cast<std::int32_t>(wk);
    if (w < wk) {
        // R and the relief's weight from w alone (rock_terms' R is linear in its weight).
        out.r = w <= 0 ? 0 : rock_terms(rp, w, gdv, ax, az, static_cast<std::int64_t>(xf) * dp.s, static_cast<std::int64_t>(yf) * dp.s, b_mm).r;
        out.w = static_cast<std::int32_t>(w);
    }
    out.g = static_cast<std::int32_t>(bil16(c.g, c.n, dp.f, xf, yf));
    return out;
}

float rock_drawn(const Relief& relief, std::int64_t b_mm, std::int64_t r_mm) noexcept {
    const float h = relief.map(static_cast<float>(b_mm) / 1000.0f);
    return r_mm == 0 ? h : h + static_cast<float>(r_mm) / 1000.0f;
}

std::int64_t rock_dark(const RockParts& p) noexcept {
    if (p.w <= 0) {
        return 0;
    }
    const std::int64_t m = std::max<std::int64_t>(0, -static_cast<std::int64_t>(p.c0));
    const std::int64_t gully = GUL_DARK * m * p.w_g / (32768 * 1000);
    const std::int64_t riser = p.riser ? RISER_DARK * p.w_st / 1000 * p.ls / 1000 : 0;
    return static_cast<std::int64_t>(p.w) * (gully + riser) / 1000;
}

// --- 4.7 Ground kinds (r5) ---------------------------------------------------------------------

std::uint8_t bed_rock_id(std::uint64_t bed_hash) noexcept {
    const std::uint64_t q = (bed_hash >> 40) % 20;
    return q < 8 ? SOLID_IDS[0] : q < 14 ? SOLID_IDS[1] : SOLID_IDS[2];
}

bool control_drawable(std::uint32_t control) noexcept {
    const std::uint32_t base = (control >> 27) & 0x1Fu;
    const std::uint32_t overlay = (control >> 22) & 0x1Fu;
    const std::uint32_t blend = (control >> 14) & 0xFFu;
    return base <= 16 && overlay <= SCREE_ID && (control & 0x3FFu) == 0 && !(base == overlay && blend == 255);
}

namespace {

// 0 at or below lo, 1000 from lo + span on.
std::int64_t ramp_pm(std::int64_t x, std::int64_t lo, std::int64_t span) noexcept {
    return std::clamp<std::int64_t>((x - lo) * 1000 / std::max<std::int64_t>(1, span), 0, 1000);
}

std::uint8_t next_tone(std::uint8_t t) noexcept { return t == SOLID_IDS[0] ? SOLID_IDS[1] : t == SOLID_IDS[1] ? SOLID_IDS[2] : SOLID_IDS[0]; }


std::int64_t light_of(std::uint64_t bed_hash) noexcept {
    return BED_LIGHT_MIN + static_cast<std::int64_t>((bed_hash >> 20) % static_cast<std::uint64_t>(1001 - BED_LIGHT_MIN));
}

// A band of bedding (weak bed, talus) as a loose share: 1000 inside, ramped
// over BAND_SOFT_MM (plan) at its edges, faded out where the band is narrower
// (plan) than BAND_FULL_MM, so no band is a lone row of vertices on a wall.
std::int64_t band_pm(std::int64_t e_lo, std::int64_t e_hi, std::int64_t width, std::int64_t grad) noexcept {
    if (e_lo < 0 || e_hi < 0) {
        return 0;
    }
    const std::int64_t edge = std::min(e_lo, e_hi) * 1000 / grad;
    const std::int64_t plan = width * 1000 / grad;
    return ramp_pm(edge, 0, BAND_SOFT_MM) * ramp_pm(plan, BAND_MIN_MM, BAND_FULL_MM - BAND_MIN_MM) / 1000;
}

}  // namespace

std::int64_t bed_light(const RockPlan& rp, std::int64_t sigma, std::int64_t grad) noexcept {
    const BedAt b = bed_at(rp, sigma);
    const bool lower = b.u < b.h - b.u;
    const BedAt o = bed_at(rp, lower ? sigma - b.u - 1 : sigma + (b.h - b.u));
    const std::int64_t d_plan = (lower ? b.u : b.h - b.u) * 1000 / std::max<std::int64_t>(GRAD_MIN_PM, grad);
    const std::int64_t s = 500 + 500 * std::min(d_plan, BED_LIGHT_SOFT_MM) / BED_LIGHT_SOFT_MM;
    return (s * light_of(b.hash) + (1000 - s) * light_of(o.hash)) / 1000;
}

// r6 (4.7): every kind is a share of the vertex (per mille, summing to
// 1000), from fields that are smooth over several vertices: snow (r4's
// overlay), r4's own textures outside the kinds' coverage, scree, the
// gentle-rock patch and the rock tones; the two largest shares are written
// as base and overlay, so a boundary between kinds is a blend that follows
// the fields, not the vertex grid.
KindOut ground_kind(const RockPlan& rp, const RockParts& parts, std::int64_t xm, std::int64_t zm, std::uint32_t cc,
                    std::int64_t snow_near, std::int64_t soil) noexcept {
    KindOut out;
    out.control = cc;
    const std::uint32_t base = (cc >> 27) & 0x1Fu;
    const std::uint32_t overlay = (cc >> 22) & 0x1Fu;
    const std::int64_t blend = (cc >> 14) & 0xFFu;
    if (parts.wk < KIND_W_MIN || base > 10 || (overlay == 12 && blend >= 128)) {
        return out;
    }
    const std::int64_t sn = std::clamp<std::int64_t>(snow_near, 0, 1000);
    const std::int64_t grad = std::max<std::int64_t>(GRAD_MIN_PM, parts.grad);
    const std::int64_t gr = std::min<std::int64_t>(grad, 2000);
    const std::int64_t n12 = noise_octave(rp.kind_keys[0], KIND_LAMBDA_M[0], xm, zm);
    const std::int64_t n24 = noise_octave(rp.kind_keys[1], KIND_LAMBDA_M[1], xm, zm);
    const std::int64_t n96 = noise_octave(rp.kind_keys[2], KIND_LAMBDA_M[2], xm, zm);
    const std::int64_t n10 = noise_octave(rp.kind_keys[3], KIND_LAMBDA_M[3], xm, zm);
    const std::int64_t n9 = noise_octave(rp.kind_keys[4], KIND_LAMBDA_M[4], xm, zm);
    const std::int64_t n5 = noise_octave(rp.kind_keys[5], KIND_LAMBDA_M[5], xm, zm);
    // Rock tones: the tone group at a wandering bedding height, blended across
    // its nearer boundary over TONE_SOFT_MM of plan, and stepped to the next
    // tone where n96 > KIND_SWAP_T (blended over KIND_SWAP_SOFT).
    // r7: the jitter is a plan distance (JITTER_PLAN_MM) turned into bedding by
    // the gradient; r6's bedding amplitude became 8 m of plan at 10 m wavelength
    // on a gentle dome (|grad| 0.05): the boundary was drawn as teeth.
    const std::int64_t jitter = fdiv((JITTER_PLAN_MM[0] * n12 + JITTER_PLAN_MM[1] * n10) / 1000 * gr, 32768);
    const ToneAt ta = tone_at(rp, parts.sigma + jitter);
    const bool lower = ta.d_lo < ta.d_hi;
    const std::uint8_t tb = lower ? ta.below : ta.above;
    const std::int64_t d_plan = (lower ? ta.d_lo : ta.d_hi) * 1000 / grad;
    const std::int64_t s_a = tb == ta.tone ? 1000 : 500 + 500 * std::min(d_plan, TONE_SOFT_MM) / TONE_SOFT_MM;
    const std::int64_t q_sw = ramp_pm(n96 - KIND_SWAP_T, -KIND_SWAP_SOFT, 2 * KIND_SWAP_SOFT);
    // Loose share: gully floors, weak beds and the foot of risers, as bands of plan width.
    std::int64_t loose = ramp_pm(-static_cast<std::int64_t>(parts.c0), GULLY_LOOSE_C0, GULLY_LOOSE_SPAN) * parts.w_g / 1000;
    if (parts.weak) {
        loose = std::max<std::int64_t>(loose, WEAK_LOOSE * band_pm(parts.u, parts.h - parts.u, parts.h, grad) / 1000);
    } else {
        const std::int64_t f_lo = parts.u - (parts.ul - TALUS_MM);
        const std::int64_t f_gate = ramp_pm(std::min(parts.w_st, parts.ls), 300, 300);
        loose = std::max<std::int64_t>(loose, FOOT_LOOSE * band_pm(f_lo, parts.ul - parts.u, TALUS_MM, grad) / 1000 * f_gate / 1000);
    }
    loose = std::clamp<std::int64_t>(loose + fdiv(250 * n24, 32768), 0, 1000);
    // r7: broken up inside, so rock shows through and no tongue is one sheet.
    const std::int64_t brk = ramp_pm(fdiv(2 * n9 + n5, 3), SCREE_BREAK_T0, SCREE_BREAK_SPAN);
    const std::int64_t q_l = ramp_pm(loose, LOOSE_T0, LOOSE_T1 - LOOSE_T0) * brk / 1000 * (1000 - sn) / 1000;
    // Patches on gentle rock.
    const std::int64_t t = fdiv(4 * n96 + n24, 5);
    const std::int64_t shift = LEDGE_PATCH_SHIFT * std::min(parts.w_st, parts.ls) / 1000;
    const std::int64_t lichen = ramp_pm(t, LICHEN_T0 - shift, LICHEN_T1 - LICHEN_T0);
    const std::int64_t turf = ramp_pm(-t, -(TURF_T0 + shift), TURF_SPAN);
    const std::int64_t gentle = 1000 - ramp_pm(parts.g, GENTLE_G0, GENTLE_G1 - GENTLE_G0);
    const std::int64_t p_z = std::max(lichen, turf) * gentle / 1000 * (1000 - sn) / 1000;
    const std::uint32_t patch_id = turf > lichen ? TURF_ID : LICHEN_ID;
    // The shares.
    std::array<std::int64_t, 32> acc{};
    const std::int64_t S = overlay == 12 ? blend * 1000 / 255 : 0;
    const std::int64_t R = 1000 - S;
    const std::int64_t kappa = ramp_pm(parts.wk, KIND_W_MIN, KIND_W_FULL - KIND_W_MIN);
    const std::int64_t U = R * (1000 - kappa) / 1000;
    const std::int64_t K = R - U;
    acc[12] += S;
    if (overlay == 12) {
        acc[base] += U;
    } else {
        acc[overlay] += U * blend / 255;
        acc[base] += U - U * blend / 255;
    }
    const std::int64_t Q = K * q_l / 1000;
    const std::int64_t F = (K - Q) * std::clamp<std::int64_t>(soil, 0, 1000) / 1000;  // 4.10: forest floor
    const std::int64_t P = (K - Q - F) * p_z / 1000;
    const std::int64_t T = K - Q - F - P;
    acc[SCREE_ID] += Q;
    acc[ALP_SOIL_ID] += F;
    acc[patch_id] += P;
    const std::int64_t t_a = T * s_a / 1000;
    const std::int64_t t_b = T - t_a;
    acc[ta.tone] += t_a * (1000 - q_sw) / 1000;
    acc[next_tone(ta.tone)] += t_a - t_a * (1000 - q_sw) / 1000;
    acc[tb] += t_b * (1000 - q_sw) / 1000;
    acc[next_tone(tb)] += t_b - t_b * (1000 - q_sw) / 1000;
    // The two largest shares (ties to the lower id).
    std::size_t i1 = 0;
    for (std::size_t i = 1; i < acc.size(); ++i) {
        if (acc[i] > acc[i1]) {
            i1 = i;
        }
    }
    std::size_t i2 = i1 == 0 ? 1 : 0;
    for (std::size_t i = 0; i < acc.size(); ++i) {
        if (i != i1 && acc[i] > acc[i2]) {
            i2 = i;
        }
    }
    const std::int64_t s1 = acc[i1];
    const std::int64_t s2 = acc[i2] >= PAIR_MIN_PM ? acc[i2] : 0;
    std::uint32_t b_id = 0, o_id = 0;
    std::int64_t o_share = 0;
    if (s2 == 0) {
        b_id = base;
        o_id = static_cast<std::uint32_t>(i1);
        o_share = i1 == base ? 0 : 1000;
    } else if (i2 == base) {
        b_id = base;
        o_id = static_cast<std::uint32_t>(i1);
        o_share = s1 * 1000 / (s1 + s2);
    } else if (i1 == SCREE_ID) {
        // r7: scree is never the base (no ground type 17: cover and the macro read the base).
        b_id = static_cast<std::uint32_t>(i2);
        o_id = SCREE_ID;
        o_share = s1 * 1000 / (s1 + s2);
    } else {
        b_id = i1 == base ? base : static_cast<std::uint32_t>(i1);
        o_id = static_cast<std::uint32_t>(i2);
        o_share = s2 * 1000 / (s1 + s2);
    }
    const std::uint32_t b8 = static_cast<std::uint32_t>((o_share * 255 + 500) / 1000);
    const std::uint32_t angle = kappa >= 500 ? ta.angle : 0u;
    out.control = (b_id << 27) | (o_id << 22) | (b8 << 14) | (angle << 10);
    // The colour map's scale (r7: from the two drawn ids at their drawn
    // shares, so a texture always meets its own scale; r6 took every share,
    // and where a third share was dropped the drawn tone was under-corrected).
    // An id that is also r4's base or overlay has its scale faded in by the
    // coverage kappa, so it is 1000 at kappa 0 (where the control is r4's);
    // an id only the kinds write takes its full scale. The tones also take
    // their beds' lightness.
    const std::int64_t light = bed_light(rp, parts.sigma + jitter, grad) *
                               (1000 - LIGHT_NOISE_PM + LIGHT_NOISE_PM * (fdiv(2 * n12 + n10, 3) + 32768) / 65536) / 1000;
    auto scale = [&](std::uint32_t id, std::size_t ch) -> std::int64_t {
        std::int64_t f = 1000;
        for (std::size_t ti = 0; ti < SOLID_IDS.size(); ++ti) {
            f = id == SOLID_IDS[ti] ? TONE_RGB_PM[ti][ch] * light / 1000 : f;
        }
        f = id == patch_id && P > 0 ? (patch_id == TURF_ID ? TURF_DIM_PM : LICHEN_DIM_PM) : f;
        return id == base || id == overlay ? 1000 - kappa * (1000 - f) / 1000 : f;
    };
    for (std::size_t ch = 0; ch < 3; ++ch) {
        out.dim_rgb[ch] = static_cast<std::int32_t>(
            std::clamp<std::int64_t>(((1000 - o_share) * scale(b_id, ch) + o_share * scale(o_id, ch)) / 1000, 0, 1000));
    }
    out.dim = out.dim_rgb[1];
    out.scree = static_cast<std::int32_t>(Q);
    if (K >= 500) {
        out.kind = Q >= P && Q >= T ? GroundKind::scree : P >= T ? (patch_id == TURF_ID ? GroundKind::turf : GroundKind::lichen) : GroundKind::rock;
    }
    return out;
}

std::int64_t kind_colour_scale(const KindOut& k, std::size_t ch) noexcept {
    return std::clamp<std::int64_t>(k.dim_rgb[std::min<std::size_t>(ch, 2)], 0, 1000);
}

std::optional<bool> parse_on_off(std::string_view v) noexcept {
    if (v == "on") {
        return true;
    }
    if (v == "off") {
        return false;
    }
    return std::nullopt;
}

std::string ground_kinds_status_text(const std::array<std::uint64_t, GROUND_KIND_COUNT>& c) {
    return "ground kinds: " + std::to_string(c[1]) + " rock, " + std::to_string(c[2]) + " scree, " + std::to_string(c[3]) + " lichen, " +
           std::to_string(c[4]) + " turf vertices";
}

// --- Tiles and readers (4.4) ---------------------------------------------------------------

std::int32_t RockTiles::at(int xf, int yf) const noexcept {
    if (pool.empty() || xf < 0 || yf < 0 || xf >= v || yf >= v) {
        return 0;
    }
    const int tx = xf / per;
    const int ty = yf / per;
    const std::int32_t s = slot[static_cast<std::size_t>(ty) * static_cast<std::size_t>(tiles) + static_cast<std::size_t>(tx)];
    if (s < 0) {
        return 0;
    }
    return pool[static_cast<std::size_t>(s) * static_cast<std::size_t>(per) * static_cast<std::size_t>(per) +
                static_cast<std::size_t>(yf % per) * static_cast<std::size_t>(per) + static_cast<std::size_t>(xf % per)];
}

RockTiles rock_tiles_for(int v, int s) {
    RockTiles t;
    t.v = v;
    t.per = std::max(1, 64 / std::max(1, s));
    t.tiles = (v + t.per - 1) / t.per;
    t.slot.assign(static_cast<std::size_t>(t.tiles) * static_cast<std::size_t>(t.tiles), -1);
    return t;
}

void merge_rock_bands(std::span<const RockBandOut> bands, RockTiles& tiles) {
    const std::size_t pp = static_cast<std::size_t>(tiles.per) * static_cast<std::size_t>(tiles.per);
    for (const RockBandOut& b : bands) {
        for (std::size_t i = 0; i < b.tile_ids.size(); ++i) {
            const std::uint32_t t = b.tile_ids[i];
            const std::int32_t* src = b.values.data() + i * pp;
            std::int32_t& s = tiles.slot[t];
            if (s < 0) {
                s = static_cast<std::int32_t>(tiles.pool.size() / pp);
                tiles.pool.insert(tiles.pool.end(), src, src + pp);
            } else {
                std::int32_t* dst = tiles.pool.data() + static_cast<std::size_t>(s) * pp;
                for (std::size_t q = 0; q < pp; ++q) {
                    dst[q] += src[q];
                }
            }
        }
    }
}

float world_equiv_vertex(const GroundField& field, int xf, int yf) noexcept {
    const float h = field.heights[static_cast<std::size_t>(yf) * static_cast<std::size_t>(field.layout.n) + static_cast<std::size_t>(xf)];
    const std::int32_t r = field.rock.at(xf, yf);
    if (r == 0) {
        return field.relief.unmap(h);
    }
    const float rm = static_cast<float>(r) / 1000.0f;
    return field.relief.unmap(h - rm) + rm / field.relief.k;
}

float rock_drawn_m(const GroundField& field, float X, float Z) noexcept {
    if (field.rock.empty() || field.layout.n < 2) {
        return 0.0f;
    }
    const Corner4 c = corner_of(field.layout, X, Z);
    const float h00 = static_cast<float>(field.rock.at(c.i, c.j));
    const float h10 = static_cast<float>(field.rock.at(c.i + 1, c.j));
    const float h01 = static_cast<float>(field.rock.at(c.i, c.j + 1));
    const float h11 = static_cast<float>(field.rock.at(c.i + 1, c.j + 1));
    if (h00 == 0.0f && h10 == 0.0f && h01 == 0.0f && h11 == 0.0f) {
        return 0.0f;
    }
    const float fu = c.fu;
    const float fv = c.fv;
    const float r = fu >= fv ? h00 + fu * (h10 - h00) + fv * (h11 - h10) : h00 + fv * (h01 - h00) + fu * (h11 - h01);
    return r / 1000.0f;
}

float world_equiv(const GroundField& field, float X, float Z) noexcept {
    const float h = ground_height(field, X, Z);
    const float r = rock_drawn_m(field, X, Z);
    if (r == 0.0f) {
        return field.relief.unmap(h);
    }
    return field.relief.unmap(h - r) + r / field.relief.k;
}

// --- Options, status, coverage (6) ---------------------------------------------------------

std::optional<bool> parse_rock_relief(std::string_view v) noexcept {
    if (v == "on") {
        return true;
    }
    if (v == "off") {
        return false;
    }
    return std::nullopt;
}

std::string rock_relief_refusal(std::string_view v) { return "--rock-relief " + std::string(v) + ": on or off"; }

bool parse_look_v3d12(std::string_view v) noexcept { return v == "mountains"; }

std::string look_v3d12_refusal(std::string_view v) { return "--look-v3d12 " + std::string(v) + ": mountains"; }

std::string rock_relief_status_text(const RockReliefStats& s) {
    const double pct = s.total > 0 ? 100.0 * static_cast<double>(s.vertices) / static_cast<double>(s.total) : 0.0;
    char buffer[160];
    std::snprintf(buffer, sizeof buffer, "rock relief: %llu vertices (%.1f%%), rms %.2f m; built in %.0f ms",
                  static_cast<unsigned long long>(s.vertices), pct, s.rms_m, s.build_ms);
    return buffer;
}

RockCover rock_cover(const RockPlan& rp, const GroundCells& cells) {
    const RockCells& rc = rp.cells;
    RockCover out;
    const std::size_t total = static_cast<std::size_t>(rc.n) * static_cast<std::size_t>(rc.n);
    std::vector<std::int16_t> gds;
    std::uint64_t st = 0;
    std::uint64_t le = 0;
    std::uint64_t gu = 0;
    for (std::size_t k = 0; k < total && k < rc.rk.size(); ++k) {
        const std::uint8_t t = cells.type.size() == total ? cells.type[k] : 0;
        if (!is_land_type(t) || rc.rk[k] < COVER_RK_MIN) {
            continue;
        }
        gds.push_back(rc.gd[k]);
        const std::int64_t ws = std::min(gate_st(rc.gd[k]), gate_p(strata_rise(rp, rc.gd[k], rc.ax[k], rc.az[k])));
        st += ws >= 500 ? 1u : 0u;
        if (ws >= 500) {
            const std::int64_t xm = 16 * static_cast<std::int64_t>(k % static_cast<std::size_t>(rc.n));
            const std::int64_t zm = 16 * static_cast<std::int64_t>(k / static_cast<std::size_t>(rc.n));
            le += ws * ledge_noise(rp, xm, zm) / 1000 >= 500 ? 1u : 0u;
        }
        gu += gate_g(rc.gd[k]) >= 500 ? 1u : 0u;
    }
    out.cells = gds.size();
    if (gds.empty()) {
        return out;
    }
    out.strata_pm = static_cast<std::int64_t>(st * 1000 / gds.size());
    out.ledges_pm = static_cast<std::int64_t>(le * 1000 / gds.size());
    out.gullies_pm = static_cast<std::int64_t>(gu * 1000 / gds.size());
    std::sort(gds.begin(), gds.end());
    for (std::size_t d = 1; d <= 9; ++d) {
        out.deciles[d - 1] = slope_degrees(gds[d * gds.size() / 10]);
    }
    return out;
}

std::string rock_cover_text(const RockCover& c) {
    std::string s = "rock cover: " + std::to_string(c.cells) + " cells with rk >= " + std::to_string(COVER_RK_MIN) + "; strata " +
                    std::to_string(c.strata_pm) + " permille, ledges " + std::to_string(c.ledges_pm) + " permille, gullies " +
                    std::to_string(c.gullies_pm) + " permille; drawn slope deciles";
    for (const int d : c.deciles) {
        s += " " + std::to_string(d);
    }
    return s + " deg";
}

std::string rock_cover_status_text(const RockCover& c) {
    return "rock cover: strata " + std::to_string(c.strata_pm) + " permille, ledges " + std::to_string(c.ledges_pm) + " permille, gullies " +
           std::to_string(c.gullies_pm) + " permille";
}

}  // namespace unmapped::terrain
