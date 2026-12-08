#include "terrain/rock_relief.hpp"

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

std::int64_t water_gap_tau(const WaterGap& gap, const WaterModel& m, std::int64_t x_mm, std::int64_t z_mm) noexcept {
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
            reach = width_at(p, h) / 2 + (p.kind == PieceKind::channel ? 0 : gap.ribbon_gap - GAP_MM);
        } else {
            const WaterGap::Box& b = gap.boxes[id - gap.pieces];
            const std::int64_t dx = std::max<std::int64_t>({b.x0 - x_mm, 0, x_mm - b.x1});
            const std::int64_t dz = std::max<std::int64_t>({b.z0 - z_mm, 0, z_mm - b.z1});
            r = isqrt64(dx * dx + dz * dz);
        }
        tau = std::min(tau, std::clamp<std::int64_t>((r - reach - GAP_MM) * 1000 / GAP_RAMP_MM, 0, 1000));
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
    for (std::size_t i = 0; i < 3; ++i) {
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

std::int64_t rock_omega(const RockPlan& rp, const DetailPlan& dp, int xf, int yf) noexcept {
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
        tau = std::min(tau, water_gap_tau(rp.gap, *rp.water, origin + 1000 * xm, origin + 1000 * zm));
    }
    return rk * pad / 1000 * tau / 1000;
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
    return out;
}

RockParts rock_at(const RockPlan& rp, const DetailPlan& dp, int xf, int yf, std::int64_t b_mm) noexcept {
    const std::int64_t w = rock_omega(rp, dp, xf, yf);
    if (w <= 0) {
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
    return rock_terms(rp, w, gdv, ax, az, static_cast<std::int64_t>(xf) * dp.s, static_cast<std::int64_t>(yf) * dp.s, b_mm);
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
    return q <= 8 ? SOLID_IDS[0] : q <= 15 ? SOLID_IDS[1] : SOLID_IDS[2];
}

namespace {

bool solid_id(std::uint32_t id) noexcept { return id == 11 || id == 15 || id == 16; }

std::int64_t ramp255(std::int64_t x, std::int64_t lo, std::int64_t span) noexcept {
    return std::clamp<std::int64_t>((x - lo) * 255 / std::max<std::int64_t>(1, span), 0, 255);
}

}  // namespace

KindOut ground_kind(const RockPlan& rp, const RockParts& parts, std::int64_t xm, std::int64_t zm, std::uint32_t cc,
                    std::int64_t r0, bool snowy) noexcept {
    KindOut out;
    out.control = cc;
    const std::uint32_t base = (cc >> 27) & 0x1Fu;
    const std::uint32_t overlay = (cc >> 22) & 0x1Fu;
    const std::int64_t blend = (cc >> 14) & 0xFFu;
    if (parts.w < KIND_W_MIN || base > 10 || (overlay == 12 && blend >= 128)) {
        return out;
    }
    // r4's rock: the slope ramp, or a solid overlay it took from the coarse control.
    r0 = std::max<std::int64_t>(r0, solid_id(overlay) ? blend : 0);
    const std::int64_t n12 = noise_octave(rp.kind_keys[0], KIND_LAMBDA_M[0], xm, zm);
    const std::int64_t n24 = noise_octave(rp.kind_keys[1], KIND_LAMBDA_M[1], xm, zm);
    const std::int64_t n96 = noise_octave(rp.kind_keys[2], KIND_LAMBDA_M[2], xm, zm);
    // Solid rock: the bed's tone, read on a wandering bedding height.
    const BedAt kb = bed_at(rp, parts.sigma + fdiv(KIND_SIGMA_JITTER_MM * n12, 32768));
    std::size_t ki = bed_rock_id(kb.hash) == SOLID_IDS[0] ? 0 : bed_rock_id(kb.hash) == SOLID_IDS[1] ? 1 : 2;
    if (n96 > KIND_SWAP_T) {
        ki = (ki + 1) % 3;
    }
    const std::uint32_t rock_id = snowy && solid_id(overlay) ? overlay : SOLID_IDS[ki];
    const std::uint32_t angle = static_cast<std::uint32_t>((kb.hash >> 48) & 0xFu);
    // Loose share: gully floors, weak beds, the foot of risers.
    std::int64_t loose = std::clamp<std::int64_t>((-static_cast<std::int64_t>(parts.c0) - GULLY_LOOSE_C0) * 1000 / GULLY_LOOSE_SPAN, 0, 1000) * parts.w_g / 1000;
    if (parts.weak) {
        loose = std::max<std::int64_t>(loose, WEAK_LOOSE);
    }
    if (parts.foot) {
        loose = std::max<std::int64_t>(loose, FOOT_LOOSE);
    }
    loose = snowy ? 0 : std::clamp<std::int64_t>(loose + fdiv(250 * n24, 32768), 0, 1000);
    const std::int64_t rb = std::clamp<std::int64_t>(r0, 0, 255) * (1000 - loose) / 1000;
    // Patches on gentle rock.
    const std::int64_t snow_b = overlay == 12 ? blend : 0;
    std::int64_t pb = 0;
    std::uint32_t patch_id = LICHEN_ID;
    if (r0 < 128 && !snowy) {
        const std::int64_t t = fdiv(4 * n96 + n24, 5);
        const bool ledge = !parts.riser && parts.w_st >= 500 && parts.ls >= 500;
        const std::int64_t shift = ledge ? LEDGE_PATCH_SHIFT : 0;
        const std::int64_t lichen = ramp255(t, LICHEN_T0 - shift, LICHEN_T1 - LICHEN_T0);
        const std::int64_t turf = snow_b == 0 ? ramp255(-t, -(TURF_T0 + shift), TURF_SPAN) : 0;
        pb = std::max(lichen, turf) * (128 - std::max<std::int64_t>(0, r0)) / 128;
        patch_id = turf > lichen ? TURF_ID : LICHEN_ID;
    }
    // r4's other overlay (a neighbouring biome) keeps its blend as a candidate.
    const std::int64_t other_b = (overlay != base && overlay != 12 && !solid_id(overlay)) ? blend : 0;
    std::uint32_t pick = base;
    std::int64_t pick_b = 0;
    GroundKind kind = loose >= 500 ? GroundKind::scree : GroundKind::none;
    auto offer = [&](std::uint32_t id, std::int64_t b, GroundKind k) {
        if (b > pick_b) {
            pick = id;
            pick_b = b;
            kind = k;
        }
    };
    offer(rock_id, rb, GroundKind::rock);
    // Off alpine ground the scree is an overlay of its own.
    offer(SCREE_ID, base == SCREE_ID ? 0 : std::clamp<std::int64_t>(r0, 0, 255) * loose / 1000, GroundKind::scree);
    offer(12u, snow_b, GroundKind::none);
    offer(patch_id, pb, patch_id == TURF_ID ? GroundKind::turf : GroundKind::lichen);
    offer(overlay, other_b, GroundKind::none);
    if (kind == GroundKind::none && pick_b < 128 && pick != 12u) {
        kind = GroundKind::scree;  // the base (scree on alpine ground) shows
    }
    if (pick == 12u && kind == GroundKind::scree) {
        kind = GroundKind::none;
    }
    if (pick_b == 0) {
        pick = base;
    }
    out.control = (base << 27) | (pick << 22) | (static_cast<std::uint32_t>(pick_b) << 14) | (angle << 10);
    out.kind = kind;
    return out;
}

std::uint8_t kind_dim_byte(std::uint8_t byte, std::uint32_t control) noexcept {
    const std::uint32_t overlay = (control >> 22) & 0x1Fu;
    const std::int64_t blend = (control >> 14) & 0xFFu;
    const std::int64_t dim = overlay == LICHEN_ID ? LICHEN_DIM_PM : overlay == TURF_ID ? TURF_DIM_PM : overlay == 15 ? PALE_DIM_PM : overlay == 16 ? BROWN_DIM_PM : 1000;
    const std::uint32_t base = (control >> 27) & 0x1Fu;
    const std::int64_t scree_w = overlay == SCREE_ID ? blend : base == SCREE_ID ? 255 - blend : 0;
    const std::int64_t f = (1000 - (1000 - dim) * blend / 255) * (1000 - (1000 - SCREE_DIM_PM) * scree_w / 255) / 1000;
    return static_cast<std::uint8_t>((static_cast<std::int64_t>(byte) * f + 500) / 1000);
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
