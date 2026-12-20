#include "terrain/bog.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>

#include "terrain/corruption.hpp"
#include "terrain/cover.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/water.hpp"

namespace unmapped::terrain {

//                                                 0  1    2  3    4     5     6    7    8    9  10   11 12 13   14   15 16
const std::array<int, 17> BOG_REED_GROUND = {{0, 450, 0, 0, 1000, 1000, 150, 350, 850, 0, 80, 0, 0, 700, 450, 0, 0}};
const std::array<int, 17> BOG_SEDGE_GROUND = {{0, 550, 250, 600, 900, 1000, 250, 550, 1000, 0, 120, 0, 0, 0, 350, 0, 0}};

namespace {

float smooth(float e0, float e1, float x) noexcept {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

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

std::size_t at(int n, int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x); }

int coarse_index(double p, double origin, int n) {
    return std::clamp(static_cast<int>(std::floor((p - origin) / 16.0 + 0.5)), 0, n - 1);
}

}  // namespace

float bog_ribbon_margin(float wet_half_m) noexcept { return std::min(BOG_RIBBON_IN_M, BOG_RIBBON_IN_SHARE * std::max(0.0f, wet_half_m)); }

namespace {

bool hard_ground(int base) noexcept { return base == 9 || base == 11 || base == 12 || base == 15 || base == 16; }

}  // namespace

BogWeight bog_weight(const BogPoint& p) noexcept {
    BogWeight w;
    if (!p.land || p.painted || p.rocky || p.base > 16 || hard_ground(p.base)) {
        return w;
    }
    const bool rock_or_snow = p.overlay == 11 || p.overlay == 12 || p.overlay == 15 || p.overlay == 16;
    if (rock_or_snow && p.blend >= 128) {
        return w;
    }
    if (p.rock_mm >= BOG_ROCK_RELIEF_MM) {
        return w;
    }
    // Rock cover (a rock band or bare rock overlay) from a quarter blend.
    if ((p.overlay == 11 || p.overlay == 15 || p.overlay == 16) && p.blend >= BOG_ROCK_BLEND) {
        return w;
    }
    const float wet = static_cast<float>(std::clamp(p.wet_pm, 0, 1000)) / 1000.0f;
    const float reach = BOG_REACH_M + BOG_REACH_WET_M * wet;
    // r10: the belt's distances stretched by the place (1 as r9).
    const float st = static_cast<float>(std::clamp(p.stretch_pm, 500, 1600)) / 1000.0f;
    // Fast or white water near: nothing extra (a ramp between the two q).
    float fast = 1.0f;
    for (const auto* pc : {&p.ribbon, &p.channel}) {
        if (*pc && (**pc)[0] < reach && (**pc)[1] >= BOG_SLOW_Q) {
            fast = std::min(fast, 1.0f - smooth(BOG_SLOW_Q, BOG_FAST_Q, (**pc)[1]));
        }
    }
    if (!(fast > 0.0f)) {
        return w;
    }
    // In water: level water by its depth, a slow stream by how far in.
    float reed_in = -1.0f;   // < 0: not in water
    float sedge_in = -1.0f;
    if (p.depth && *p.depth > 0.0f) {
        reed_in = 1.0f - smooth(BOG_REED_FULL_M, BOG_REED_MAX_M, *p.depth);
        sedge_in = 1.0f - smooth(BOG_SEDGE_FULL_M, BOG_SEDGE_MAX_M, *p.depth);
    } else if (p.ribbon && (*p.ribbon)[0] < 0.0f) {
        if ((*p.ribbon)[1] >= BOG_SLOW_Q) {
            return w;
        }
        const float mg = bog_ribbon_margin((*p.ribbon)[2]);
        const float t = -(*p.ribbon)[0];
        reed_in = t > mg ? 0.0f : 1.0f - smooth(0.5f * mg, mg, t);
        sedge_in = t > BOG_SEDGE_IN_SHARE * mg ? 0.0f : 1.0f - smooth(0.25f * mg, BOG_SEDGE_IN_SHARE * mg, t);
    }
    const bool in_water = reed_in >= 0.0f;
    // Dry: the distance past the nearest still or slow water's edge.
    float past = 1.0e9f;
    float known = BOG_REACH_M + BOG_REACH_WET_M;  // r10: the distances are known this far
    if (p.still) {
        past = std::max(0.0f, *p.still);
    }
    for (const auto* pc : {&p.ribbon, &p.channel}) {
        if (*pc && (**pc)[1] < BOG_SLOW_Q && (**pc)[0] < BOG_PIECE_REACH_M) {
            if (std::max(0.0f, (**pc)[0]) < past) {
                past = std::max(0.0f, (**pc)[0]);
                known = BOG_PIECE_REACH_M;
            }
        }
    }
    const float reach_st = std::min(reach * st, known);
    // r9: the place weight falls with the distance from the waterline in
    // both directions (line: 1 on the line, 0 at the outer limit).
    float place = 0.0f;
    float line = 0.0f;
    if (in_water) {
        w.margin = true;
        line = p.depth && *p.depth > 0.0f && p.inward ? 1.0f - smooth(BOG_IN_FULL_M * st, BOG_IN_END_M * st, *p.inward)
               : p.depth && *p.depth > 0.0f      ? 0.0f
                                                 : 1.0f;
        place = static_cast<float>(BOG_MARGIN_PM) / 1000.0f * line;
    } else if (past < reach_st) {
        w.margin = past <= BOG_MARGIN_DRY_M;
        line = 1.0f - smooth(BOG_LINE_FULL_M * st, BOG_LINE_END_M * st, past);
        const float bank = static_cast<float>(BOG_BANK_PM) / 1000.0f * (1.0f - smooth(std::min(BOG_FULL_M * st, 0.5f * reach_st), reach_st, past));
        place = static_cast<float>(BOG_MARGIN_PM) / 1000.0f * line + bank * (1.0f - line);
    }
    if (!(place > 0.0f)) {
        w.margin = false;
        return w;
    }
    const float slope = w.margin ? 1.0f - smooth(BOG_MARGIN_SLOPE_FULL, BOG_MARGIN_SLOPE_END, p.slope)
                                 : 1.0f - smooth(BOG_SLOPE_FULL, BOG_SLOPE_END, p.slope);
    const float snow = p.overlay == 12 ? static_cast<float>(255 - p.blend) / 255.0f : 1.0f;
    const float boost = 1.0f + static_cast<float>(BOG_WET_BOOST_PM) / 1000.0f * wet;
    const float common = fast * place * slope * snow * boost;
    // The floors: in full in the water, on the dry side by the line.
    const float fl = in_water ? 1.0f : line;
    const int floor_r = static_cast<int>(std::lround(static_cast<float>(in_water ? BOG_WET_FLOOR_REED : BOG_EDGE_FLOOR_REED) * fl));
    const int floor_s = static_cast<int>(std::lround(static_cast<float>(in_water ? BOG_WET_FLOOR_SEDGE : BOG_EDGE_FLOOR_SEDGE) * fl));
    // r10: a dry tile in a water cell takes the larger factor of the land around.
    const std::size_t tb = !in_water && p.base == 13 && p.tint < 17 ? p.tint : p.base;
    const float gr = static_cast<float>(std::max({floor_r, BOG_REED_GROUND[p.base], BOG_REED_GROUND[tb]})) / 1000.0f;
    const float gs = static_cast<float>(std::max({floor_s, BOG_SEDGE_GROUND[p.base], BOG_SEDGE_GROUND[tb]})) / 1000.0f;
    const auto pm = [](float f) { return static_cast<int>(std::lround(f * 1000.0f)); };
    w.reed = pm(common * gr * (in_water ? reed_in : 1.0f));
    w.sedge = pm(common * gs * (in_water ? sedge_in : 1.0f));
    const float near = place / (static_cast<float>(BOG_MARGIN_PM) / 1000.0f);
    w.reed_near = std::clamp(pm(near * (in_water ? reed_in : 1.0f)), 0, 1000);
    w.sedge_near = std::clamp(pm(near * (in_water ? sedge_in : 1.0f)), 0, 1000);
    return w;
}

int bog_stretch_pm(int patch) noexcept {
    return BOG_STRETCH_MIN_PM + (BOG_STRETCH_MAX_PM - BOG_STRETCH_MIN_PM) * std::clamp(patch, 0, 1000) / 1000;
}

int bog_patch_factor(int patch) noexcept { return ramp(std::clamp(patch, 0, 1000), {{300, 250}, {520, 1000}, {850, 1800}}); }

int bog_clump_factor(int coarse, int fine, int near) noexcept {
    near = std::clamp(near, 0, 1000);
    const int patch = (near * std::clamp(coarse, 0, 1000) + (1000 - near) * std::clamp(fine, 0, 1000)) / 1000;
    return 1000 + (bog_patch_factor(patch) - 1000) * near / 1000;
}

std::vector<BogPoint> bog_points(const CoverInputs& in, int i, int j) {
    std::vector<BogPoint> pts;
    if (in.water_filter == nullptr || !in.water_filter->on() || in.layout == nullptr) {
        return pts;
    }
    const WaterModel& m = *in.water_filter->model;
    const GroundField& field = *in.water_filter->field;
    const int N = in.layout->n;
    const float lo = -8.0f * static_cast<float>(N);
    const int u0 = COVER_CELL_TILES * i;
    const int v0 = COVER_CELL_TILES * j;
    const float X0 = 2.0f * static_cast<float>(u0) + lo;
    const float Z0 = 2.0f * static_cast<float>(v0) + lo;
    const float side = 2.0f * static_cast<float>(COVER_CELL_TILES);
    const float reach = BOG_REACH_M + BOG_REACH_WET_M;
    // Still water (any level grid vertex with water over its drawn ground,
    // not a pool's outlet) in the cell and the reach around it; a chamfer
    // distance (3-4) on that grid.
    std::vector<float> dist;
    std::vector<float> inward;
    int gx0 = 0, gy0 = 0, gw = 0, gh = 0;
    float s = 0.0f;
    if (m.grid.v > 1) {
        s = static_cast<float>(m.grid.s_mm) / 1000.0f;
        const float half = static_cast<float>(m.grid.v / 2);
        gx0 = std::max(0, static_cast<int>(std::floor((X0 - reach) / s + half)));
        gy0 = std::max(0, static_cast<int>(std::floor((Z0 - reach) / s + half)));
        const int gx1 = std::min(m.grid.v - 1, static_cast<int>(std::ceil((X0 + side + reach) / s + half)));
        const int gy1 = std::min(m.grid.v - 1, static_cast<int>(std::ceil((Z0 + side + reach) / s + half)));
        gw = gx1 - gx0 + 1;
        gh = gy1 - gy0 + 1;
        if (gw > 0 && gh > 0) {
            constexpr float FAR = 1.0e9f;
            dist.assign(static_cast<std::size_t>(gw) * static_cast<std::size_t>(gh), FAR);
            // r9: and the distance in from the edge (to the nearest vertex
            // with no water over its drawn ground; an outlet counts as water).
            inward.assign(dist.size(), FAR);
            bool any = false;
            bool any_dry = false;
            for (int y = 0; y < gh; ++y) {
                for (int x = 0; x < gw; ++x) {
                    const std::int32_t lv = m.level_at_vertex(gx0 + x, gy0 + y);
                    const bool outlet = lv != NO_LEVEL && m.pool_outlet_at_vertex(gx0 + x, gy0 + y);
                    bool wet = false;
                    if (lv != NO_LEVEL) {
                        const float X = (static_cast<float>(gx0 + x) - half) * s;
                        const float Z = (static_cast<float>(gy0 + y) - half) * s;
                        wet = m.relief.map(static_cast<float>(lv) / 1000.0f) - ground_drawn(field, X, Z) > 0.02f;
                    }
                    if (wet && !outlet) {
                        dist[at(gw, x, y)] = 0.0f;
                        any = true;
                    }
                    if (!wet && !outlet) {
                        inward[at(gw, x, y)] = 0.0f;
                        any_dry = true;
                    }
                }
            }
            const auto chamfer = [&](std::vector<float>& g) {
                const float a = s;
                const float d = s * 1.41421356f;
                for (int y = 0; y < gh; ++y) {
                    for (int x = 0; x < gw; ++x) {
                        float& c = g[at(gw, x, y)];
                        if (x > 0) c = std::min(c, g[at(gw, x - 1, y)] + a);
                        if (y > 0) c = std::min(c, g[at(gw, x, y - 1)] + a);
                        if (x > 0 && y > 0) c = std::min(c, g[at(gw, x - 1, y - 1)] + d);
                        if (x + 1 < gw && y > 0) c = std::min(c, g[at(gw, x + 1, y - 1)] + d);
                    }
                }
                for (int y = gh - 1; y >= 0; --y) {
                    for (int x = gw - 1; x >= 0; --x) {
                        float& c = g[at(gw, x, y)];
                        if (x + 1 < gw) c = std::min(c, g[at(gw, x + 1, y)] + a);
                        if (y + 1 < gh) c = std::min(c, g[at(gw, x, y + 1)] + a);
                        if (x + 1 < gw && y + 1 < gh) c = std::min(c, g[at(gw, x + 1, y + 1)] + d);
                        if (x > 0 && y + 1 < gh) c = std::min(c, g[at(gw, x - 1, y + 1)] + d);
                    }
                }
            };
            if (!any) {
                dist.clear();
                inward.clear();
            } else {
                chamfer(dist);
                if (any_dry) {
                    chamfer(inward);
                } else {
                    inward.clear();
                }
            }
        }
    }
    const Layout& L = *in.layout;
    pts.resize(static_cast<std::size_t>(COVER_CELL_TILES * COVER_CELL_TILES));
    for (int v = 0; v < COVER_CELL_TILES; ++v) {
        for (int u = 0; u < COVER_CELL_TILES; ++u) {
            BogPoint& p = pts[at(COVER_CELL_TILES, u, v)];
            const float Xc = X0 + 2.0f * static_cast<float>(u) + 1.0f;
            const float Zc = Z0 + 2.0f * static_cast<float>(v) + 1.0f;
            const CoverGround g = cover_ground_at(in, static_cast<double>(Xc), static_cast<double>(Zc));
            p.land = g.land;
            p.painted = g.painted != 0;
            p.base = g.base;
            p.overlay = g.overlay;
            p.blend = g.blend;
            if (!p.land || p.painted) {
                continue;
            }
            p.rocky = m.rocky_at(Xc, Zc);
            p.slope = ground_drawn_slope(field, Xc, Zc);
            if (!field.rock.empty()) {
                const int fv = field.layout.n;
                const auto fs = static_cast<double>(field.layout.spacing);
                const auto fo = static_cast<double>(field.layout.origin);
                p.rock_mm = field.rock.at(std::clamp(static_cast<int>(std::floor((static_cast<double>(Xc) - fo) / fs + 0.5)), 0, fv - 1),
                                          std::clamp(static_cast<int>(std::floor((static_cast<double>(Zc) - fo) / fs + 0.5)), 0, fv - 1));
            }
            if (!dist.empty()) {
                const float half = static_cast<float>(m.grid.v / 2);
                const int x = static_cast<int>(std::floor(Xc / s + half + 0.5f)) - gx0;
                const int y = static_cast<int>(std::floor(Zc / s + half + 0.5f)) - gy0;
                if (x >= 0 && y >= 0 && x < gw && y < gh) {
                    const float dd = dist[at(gw, x, y)];
                    if (dd < reach + s) {
                        p.still = std::max(0.0f, dd - 0.5f * s);
                    }
                }
            }
            p.ribbon = in.water_filter->piece_edge(Xc, Zc, false);
            p.channel = in.water_filter->piece_edge(Xc, Zc, true);
            if (!p.still && !p.ribbon && !p.channel) {
                continue;
            }
            if (const std::optional<float> lv = m.water_level(field, Xc, Zc)) {
                p.depth = *lv - ground_drawn(field, Xc, Zc);
            }
            if (p.depth && *p.depth > 0.0f && !inward.empty()) {
                const float half = static_cast<float>(m.grid.v / 2);
                const int x = static_cast<int>(std::floor(Xc / s + half + 0.5f)) - gx0;
                const int y = static_cast<int>(std::floor(Zc / s + half + 0.5f)) - gy0;
                if (x >= 0 && y >= 0 && x < gw && y < gh) {
                    const float dd = inward[at(gw, x, y)];
                    if (dd < reach) {
                        p.inward = std::max(0.0f, dd - 0.5f * s);
                    }
                }
            }
            const int cx = coarse_index(static_cast<double>(Xc), static_cast<double>(L.origin), N);
            const int cy = coarse_index(static_cast<double>(Zc), static_cast<double>(L.origin), N);
            int wet = 0;
            std::array<int, GROUND_TYPE_COUNT> seen{};
            for (int dy = -2; dy <= 2; ++dy) {
                for (int dx = -2; dx <= 2; ++dx) {
                    const int x = std::clamp(cx + dx, 0, N - 1);
                    const int y = std::clamp(cy + dy, 0, N - 1);
                    const std::uint8_t t = in.cells->type[at(N, x, y)];
                    wet += t == 4 || t == 5 || t == 8 ? 1 : 0;
                    if (t < GROUND_TYPE_COUNT) {
                        ++seen[t];
                    }
                }
            }
            p.wet_pm = wet * 1000 / 25;
            if (!in.bog_r9) {
                p.stretch_pm = bog_stretch_pm(cover_patch_keyed(in.seed, BOG_STRETCH_KEY, BOG_STRETCH_M, Xc, Zc));
            }
            p.tint = p.base;
            if (p.base == 13) {
                p.tint = 14;
                int best = 0;
                for (int t = 1; t < GROUND_TYPE_COUNT; ++t) {
                    if (t != 13 && seen[static_cast<std::size_t>(t)] > best) {
                        best = seen[static_cast<std::size_t>(t)];
                        p.tint = static_cast<std::uint8_t>(t);
                    }
                }
            }
        }
    }
    return pts;
}

void append_bog_plants(const CoverInputs& in, int i, int j, const CoverV9& v9, const std::function<bool(float, float)>& under_canopy,
                       std::array<std::vector<CoverInstance>, 12>& out) {
    if (!in.bog) {
        return;
    }
    const std::vector<BogPoint> pts = bog_points(in, i, j);
    if (pts.empty()) {
        return;
    }
    const WaterModel& m = *in.water_filter->model;
    const GroundField& wfield = *in.water_filter->field;
    const int N = in.layout->n;
    const Layout& L = *in.layout;
    const float lo = -8.0f * static_cast<float>(N);
    const float hi = 8.0f * static_cast<float>(N) - 16.0f;
    for (int v = 0; v < COVER_CELL_TILES; ++v) {
        for (int u = 0; u < COVER_CELL_TILES; ++u) {
            const BogWeight w = bog_weight(pts[at(COVER_CELL_TILES, u, v)]);
            if (w.reed <= 0 && w.sedge <= 0) {
                continue;
            }
            const int tu = COVER_CELL_TILES * i + u;
            const int tv = COVER_CELL_TILES * j + v;
            const float Xc = 2.0f * static_cast<float>(tu) + 1.0f + lo;
            const float Zc = 2.0f * static_cast<float>(tv) + 1.0f + lo;
            int c = 0;
            if (!v9.corruption.empty()) {
                const std::size_t ci = at(N, coarse_index(static_cast<double>(Xc), static_cast<double>(L.origin), N),
                                          coarse_index(static_cast<double>(Zc), static_cast<double>(L.origin), N));
                c = ci < v9.corruption.size() ? v9.corruption[ci] : 0;
            }
            const std::uint64_t ht = mix64(cover_tile_hash(in.seed, tu, tv) ^ BOG_KEY);
            const std::uint8_t ground = pts[at(COVER_CELL_TILES, u, v)].base;
            for (int pass = 0; pass < 2; ++pass) {
                const bool reed = pass == 0;
                const int wk = reed ? w.reed : w.sedge;
                if (wk <= 0) {
                    continue;
                }
                const int near = reed ? w.reed_near : w.sedge_near;
                const int patch = cover_patch_keyed(in.seed, reed ? BOG_REED_PATCH_KEY : BOG_SEDGE_PATCH_KEY,
                                                    reed ? BOG_REED_PATCH_M : BOG_SEDGE_PATCH_M, Xc, Zc);
                const int fine = near >= 1000 ? 0
                                              : cover_patch_keyed(in.seed, reed ? BOG_REED_FINE_KEY : BOG_SEDGE_FINE_KEY,
                                                                  reed ? BOG_REED_FINE_M : BOG_SEDGE_FINE_M, Xc, Zc);
                std::uint64_t e = reed ? BOG_REED_Q8 : BOG_SEDGE_Q8;
                e = e * static_cast<std::uint64_t>(wk) / 1000u;
                e = e * static_cast<std::uint64_t>(bog_clump_factor(patch, fine, near)) / 1000u;
                e = e * static_cast<std::uint64_t>(std::clamp(in.density_pm, 0, 2000)) / 1000u;
                if (e == 0) {
                    continue;
                }
                const std::size_t kind = reed ? 10 : 7;
                const std::uint64_t hk = ht + 64u * kind;
                const std::uint64_t count = (e >> 8) + ((mix64(hk) & 0xFF) < (e & 0xFF) ? 1u : 0u);
                const CoverSize sz = COVER_SIZE_V9[kind];
                std::vector<int> allowed;
                if (reed) {
                    allowed = cover_cells_allowed(10, ground, v9.cells[10]);
                }
                const float mg_kind = reed ? 1.0f : BOG_SEDGE_IN_SHARE;
                // The instance's own water: level water no deeper than its
                // kind's maximum; in a stream no further in than its margin,
                // never in a fast one. on_line: also no further than
                // BOG_LINE_DRY_M from the water.
                auto check = [&](float X, float Z, bool on_line) {
                    bool wet_near = false;
                    if (const std::optional<float> lv = m.water_level(wfield, X, Z)) {
                        const float depth = *lv - ground_drawn(wfield, X, Z);
                        if (depth > (reed ? BOG_REED_MAX_M : BOG_SEDGE_MAX_M)) {
                            return false;
                        }
                        wet_near = depth > 0.0f;
                    }
                    if (const std::optional<std::array<float, 3>> rb = in.water_filter->piece_edge(X, Z, false)) {
                        if ((*rb)[0] < 0.0f && ((*rb)[1] >= BOG_SLOW_Q || -(*rb)[0] > bog_ribbon_margin((*rb)[2]) * mg_kind)) {
                            return false;
                        }
                        wet_near = wet_near || ((*rb)[1] < BOG_SLOW_Q && (*rb)[0] <= BOG_LINE_DRY_M);
                    }
                    if (!on_line || wet_near) {
                        return true;
                    }
                    for (const auto& o : {std::array<float, 2>{BOG_LINE_DRY_M, 0.0f}, {-BOG_LINE_DRY_M, 0.0f}, {0.0f, BOG_LINE_DRY_M}, {0.0f, -BOG_LINE_DRY_M}}) {
                        if (const std::optional<float> lv = m.water_level(wfield, X + o[0], Z + o[1])) {
                            if (*lv - ground_drawn(wfield, X + o[0], Z + o[1]) > 0.0f) {
                                return true;
                            }
                        }
                    }
                    return false;
                };
                for (std::uint64_t k = 0; k < count; ++k) {
                    const std::uint64_t h = mix64(hk + 1 + k);
                    float X = 0.0f;
                    float Z = 0.0f;
                    bool found = false;
                    for (int t = 0; t < (w.margin ? BOG_LINE_TRIES : 1) && !found; ++t) {
                        const std::uint64_t ht2 = t == 0 ? h : mix64(h + static_cast<std::uint64_t>(t) * std::uint64_t{0x9E3779B97F4A7C15u});
                        X = Xc + cover_jitter(mix64(ht2 ^ JITTER_KEY_X));
                        Z = Zc + cover_jitter(mix64(ht2 ^ JITTER_KEY_Z));
                        found = X >= lo && X <= hi && Z >= lo && Z <= hi && check(X, Z, w.margin);
                    }
                    if (!found) {
                        continue;
                    }
                    if (reed && !w.margin && under_canopy && under_canopy(X, Z)) {
                        continue;
                    }
                    CoverInstance ci;
                    ci.x = X;
                    ci.z = Z;
                    ci.yaw1024 = static_cast<std::uint16_t>((h >> 20) & 0x3FF);
                    const auto range = static_cast<std::uint64_t>(sz.max_pm - sz.min_pm);
                    std::uint64_t scale = static_cast<std::uint64_t>(sz.min_pm) + (range * ((h >> 30) & 0x3FF) + 511) / 1023;
                    if (!reed) {
                        scale = scale * BOG_SEDGE_SIZE_PM / 1000u;
                    }
                    // r9: smaller away from the waterline.
                    scale = scale * static_cast<std::uint64_t>(BOG_FAR_SIZE_PM + (1000 - BOG_FAR_SIZE_PM) * near / 1000) / 1000u;
                    ci.tint = static_cast<std::uint8_t>((h >> 40) & 0xFF);
                    ci.fade = static_cast<std::uint8_t>((h >> 48) & 0xFF);
                    ci.ground = pts[at(COVER_CELL_TILES, u, v)].tint;  // r9: the land's colour, not the water's
                    ci.blight = static_cast<std::uint8_t>(std::clamp(c / 4, 0, 250));
                    if (!allowed.empty()) {
                        ci.cell = static_cast<std::uint8_t>(allowed[static_cast<std::size_t>((h >> 56) % allowed.size())]);
                    }
                    if (c > 0) {
                        // Corrupted water: sparse, stunted, dull and brown.
                        const int dry = corruption_dry_share(c);
                        if (corruption_draw(h, CORRUPT_THIN) < static_cast<std::uint32_t>(dry * BOG_CORRUPT_THIN_PM / 1000)) {
                            continue;
                        }
                        ci.brown = static_cast<std::uint8_t>(std::min(1000, dry + BOG_CORRUPT_DULL) * 255 / 1000);
                        scale = scale * static_cast<std::uint64_t>(1000 - dry / 4) / 1000u;
                    }
                    ci.scale_pm = static_cast<std::uint16_t>(scale);
                    ci.y = ground_height(*in.field, X, Z) - 0.05f;
                    out[kind].push_back(ci);
                }
            }
        }
    }
}

}  // namespace unmapped::terrain
