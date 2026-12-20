#include "terrain/vegetation.hpp"
#include "terrain/rock_footprint.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace unmapped::terrain {

const std::array<VegetationKindInfo, VEGETATION_KINDS> VEGETATION_KINDS_INFO = {{
    {"broadleaf", 2, 600.0f, 6000.0f, 700, 1300},
    {"conifer", 2, 600.0f, 6000.0f, 700, 1400},
    {"shrub", 1, 1000.0f, 0.0f, 600, 1400},
    {"reed clump", 1, 800.0f, 0.0f, 700, 1300},
    {"snag", 1, 3000.0f, 0.0f, 800, 1200},
}};

// Columns: fallback t, c0 %, trees Q8 at t = 255, shrub, reed, snag Q8.
// The two forest types (forest floor, carr) carry 150 trees per hectare at
// t = 255 (983 = 150 * 256 / 39.0625) and 100 shrubs per hectare of
// undergrowth (655) on top of their open-ground shrubs (Paul, 2026-11-27);
// every other type keeps 60 trees per hectare (393).
const std::array<VegetationDensity, 11> VEGETATION_DENSITY = {{
    {0, 0, 393, 0, 0, 0},          // 0 unknown
    {38, 20, 393, 52, 0, 0},       // 1 grassland
    {255, 30, 983, 66 + 655, 0, 0}, // 2 forest floor
    {179, 10, 983, 98 + 655, 66, 0}, // 3 carr
    {77, 0, 393, 66, 393, 0},      // 4 marsh
    {51, 10, 393, 66, 262, 0},     // 5 fen
    {13, 40, 393, 98, 0, 0},       // 6 steppe
    {13, 80, 393, 262, 0, 0},      // 7 heath
    {26, 70, 393, 164, 0, 0},      // 8 moor
    {0, 100, 393, 26, 0, 0},       // 9 scree
    {0, 0, 393, 0, 0, 52},         // 10 waste
}};

std::array<std::uint32_t, VEGETATION_KINDS> expected_counts(std::uint8_t type, int timber, std::int64_t elevation_dm) {
    std::array<std::uint32_t, VEGETATION_KINDS> e{};
    if (type > 10) {
        return e;
    }
    const VegetationDensity& d = VEGETATION_DENSITY[type];
    const std::int64_t eT = (static_cast<std::int64_t>(d.tree_q8) * static_cast<std::int64_t>(timber) + 127) / 255;
    const std::int64_t conifer_pct = std::min<std::int64_t>(100, d.conifer_c0 + std::max<std::int64_t>(0, elevation_dm - 3000) / 100);
    const std::int64_t eConifer = (eT * conifer_pct + 50) / 100;
    e[0] = static_cast<std::uint32_t>(eT - eConifer);
    e[1] = static_cast<std::uint32_t>(eConifer);
    e[2] = static_cast<std::uint32_t>(d.shrub_q8);
    e[3] = static_cast<std::uint32_t>(d.reed_q8);
    e[4] = static_cast<std::uint32_t>(d.snag_q8);
    return e;
}

std::uint64_t mix64(std::uint64_t z) noexcept {
    z += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

std::uint64_t scatter_key(std::uint64_t seed) noexcept { return mix64(seed ^ 0x7633642D73636174ull); }

float cell_jitter(std::uint64_t draw) noexcept {
    return static_cast<float>(2 * (draw >> 54) + 1) / 128.0f - 8.0f;
}

namespace {

template <class T>
void require(std::span<const T> span, std::size_t cells, const char* name, bool optional) {
    if ((optional && span.empty()) || span.size() == cells) {
        return;
    }
    throw std::invalid_argument(std::string("place_vegetation: ") + name + " has " + std::to_string(span.size()) +
                                " cells, expected " + std::to_string(cells));
}

void check_inputs(const VegetationInputs& in) {
    if (in.layout == nullptr || in.cells == nullptr) {
        throw std::invalid_argument("place_vegetation: no layout or ground cells");
    }
    const int n = in.layout->n;
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    require(in.heights, total, "heights", false);
    require(in.elevation, total, "elevation", false);
    require(in.timber, total, "timber", true);
    require(in.water, total, "water", true);
    require(std::span<const std::uint8_t>(in.cells->type), total, "ground type", false);
    if (!in.control.empty() && in.control.size() != static_cast<std::size_t>(in.control_v) * static_cast<std::size_t>(in.control_v)) {
        throw std::invalid_argument("place_vegetation: control is not control_v squared");
    }
}

// V3D-13 4.10: the drawn slope a tree stands on (rise per metre x 1000): the
// steeper of its own triangle and the central differences 3 m each way, so a
// riser beside a ledge counts. Without the field, the world's slope of the
// 16 m heights.
std::int32_t candidate_slope_pm(const VegetationInputs& in, float X, float Z) {
    if (in.ground != nullptr) {
        const GroundField& f = *in.ground;
        const float sx = (ground_drawn(f, X + 3.0f, Z) - ground_drawn(f, X - 3.0f, Z)) / 6.0f;
        const float sz = (ground_drawn(f, X, Z + 3.0f) - ground_drawn(f, X, Z - 3.0f)) / 6.0f;
        const float s = std::max(ground_drawn_slope(f, X, Z), std::sqrt(sx * sx + sz * sz));
        return static_cast<std::int32_t>(std::min(s, 100.0f) * 1000.0f);
    }
    const float sx = (ground_low(*in.layout, in.heights, X + 16.0f, Z) - ground_low(*in.layout, in.heights, X - 16.0f, Z)) / 32.0f;
    const float sz = (ground_low(*in.layout, in.heights, X, Z + 16.0f) - ground_low(*in.layout, in.heights, X, Z - 16.0f)) / 32.0f;
    return static_cast<std::int32_t>(std::min(std::sqrt(sx * sx + sz * sz), 100.0f) * 1000.0f);
}

// The drawn control at the fine vertex nearest (X, Z).
std::uint32_t control_near(const VegetationInputs& in, float X, float Z) {
    const int v = in.control_v;
    const float s = static_cast<float>(in.control_s);
    const float half = 8.0f * static_cast<float>(in.layout->n);
    const int xf = std::clamp(static_cast<int>(std::lround((X + half) / s)), 0, v - 1);
    const int yf = std::clamp(static_cast<int>(std::lround((Z + half) / s)), 0, v - 1);
    return in.control[static_cast<std::size_t>(yf) * static_cast<std::size_t>(v) + static_cast<std::size_t>(xf)];
}

// Appends the candidates of terrain cells [x0, x1) x [y0, y1) (already
// clamped) to out, in placement order. visit(cand) is called for each.
template <class Visit>
void for_each_candidate(const VegetationInputs& in, int x0, int y0, int x1, int y1, Visit&& visit) {
    const Layout& layout = *in.layout;
    const GroundCells& cells = *in.cells;
    const int n = layout.n;
    const std::uint64_t key0 = scatter_key(in.seed);
    const float lo = -8.0f * static_cast<float>(n);
    const float hi = 8.0f * static_cast<float>(n) - 16.0f;
    // Headset feedback 3 (O): the boulders of rows y - 1 to y + 1 (cells x0 - 1
    // to x1), one index per row, rolled as y advances and made only for a
    // row with a candidate.
    const bool rocks = in.rocks != nullptr && in.rocks->on();
    const bool alpine = in.alpine != nullptr && in.alpine->on() && in.alpine->n == n;
    std::array<RockIndex, 3> rows;
    int rows_y = -2;
    auto rock_rows = [&](int row) {
        if (rows_y == row) {
            return;
        }
        if (rows_y == row - 1) {
            rows[0] = std::move(rows[1]);
            rows[1] = std::move(rows[2]);
            rows[2] = RockIndex(*in.rocks, x0 - 1, row + 1, x1 + 1, row + 2);
        } else {
            for (int k = 0; k < 3; ++k) {
                rows[static_cast<std::size_t>(k)] = RockIndex(*in.rocks, x0 - 1, row - 1 + k, x1 + 1, row + k);
            }
        }
        rows_y = row;
    };
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            const std::uint8_t type = cells.type[c];
            if (type < 1 || type > 10 || cells.painted[c] > 0 || cells.snow[c] >= 128 ||
                (!in.water.empty() && in.water[c] != 0 && !(in.river_cells && in.water[c] == 1)) || in.elevation[c] <= 0) {
                continue;
            }
            // V3D-13 4.10: the mountain gate of the cell; V3D-11's rock rule
            // holds off the mountains (and in part where the gate is partial).
            const std::int32_t gate = alpine ? alpine_at(*in.alpine, 16 * static_cast<std::int64_t>(x), 16 * static_cast<std::int64_t>(y)).m : 0;
            const bool old_ok = cells.rock[c] < 128;
            if (!old_ok && gate <= 0) {
                continue;
            }
            const int t = in.timber.empty() ? VEGETATION_DENSITY[type].fallback_timber : in.timber[c];
            auto e = expected_counts(type, t, in.elevation[c]);
            if (gate > 0) {
                const std::int64_t g = static_cast<std::int64_t>(gate) * ALP_TYPE_PM[type] / 1000;
                const std::uint32_t trees = static_cast<std::uint32_t>(static_cast<std::int64_t>(ALP_TREE_Q8) * g / 1000);
                if (trees > e[0] + e[1]) {
                    e[1] = trees - e[0];
                }
                e[2] = std::max(e[2], static_cast<std::uint32_t>(static_cast<std::int64_t>(ALP_SHRUB_Q8) * g / 1000));
            }
            const std::uint64_t hb = mix64(key0 ^ ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) |
                                                   static_cast<std::uint64_t>(static_cast<std::uint32_t>(y))));
            InstancePlace place;
            bool placed = false;  // the place is read only when the cell has a candidate
            for (std::uint64_t j = 0; j < VEGETATION_KINDS; ++j) {
                const std::uint32_t ej = e[j];
                if (ej == 0) {
                    continue;
                }
                const std::uint64_t hc = mix64(hb + 64 * j);
                const std::uint32_t count = (ej >> 8) + ((hc & 0xFF) < (ej & 0xFF) ? 1u : 0u);
                const VegetationKindInfo& info = VEGETATION_KINDS_INFO[j];
                for (std::uint64_t k = 0; k < count; ++k) {
                    const std::uint64_t h = mix64(hb + 64 * j + 1 + k);
                    const float jx = cell_jitter(mix64(h ^ JITTER_KEY_X));
                    const float jz = cell_jitter(mix64(h ^ JITTER_KEY_Z));
                    const float X = 16.0f * static_cast<float>(x - n / 2) + jx;
                    const float Z = 16.0f * static_cast<float>(y - n / 2) + jz;
                    if (X < lo || X > hi || Z < lo || Z > hi) {
                        continue;
                    }
                    std::int32_t te = 0;
                    std::int32_t alp_scale = 1000;
                    if (gate > 0 && j != 3) {
                        // V3D-13 4.10: kept by height and slope on the mountain, blended
                        // with V3D-11's rule by the gate.
                        const std::int64_t xm = static_cast<std::int64_t>(std::floor(X)) + 8 * static_cast<std::int64_t>(n);
                        const std::int64_t zm = static_cast<std::int64_t>(std::floor(Z)) + 8 * static_cast<std::int64_t>(n);
                        const AlpineAt a = alpine_at(*in.alpine, xm, zm);
                        te = alpine_t_eff(a, in.seed, xm, zm);
                        const bool shrub = j == 2;
                        const std::int64_t keep_new = static_cast<std::int64_t>(alpine_height_pm(te, a.shelter, shrub)) *
                                                      alpine_slope_pm(candidate_slope_pm(in, X, Z), shrub) / 1000;
                        const std::int64_t keep = old_ok ? ((1000 - a.m) * 1000 + a.m * keep_new) / 1000 : keep_new;
                        if (static_cast<std::int64_t>(mix64(h ^ ALP_KEEP_KEY) % 1000) >= keep) {
                            continue;
                        }
                        if (!in.control.empty() && in.control_v > 0 && in.control_s > 0) {
                            // r15: the rock the forest floor of r14 took is discounted, not drawn.
                            const std::int32_t vs = in.ground != nullptr
                                                        ? static_cast<std::int32_t>(std::min(ground_drawn_slope(*in.ground, X, Z), 100.0f) * 1000.0f)
                                                        : 0;
                            const std::int32_t soil = alpine_soil_pm(*in.alpine, in.seed, xm, zm, in.alpine_kq, vs);
                            if (control_bare_pm(control_near(in, X, Z), soil) >= ALP_BARE_PM) {
                                continue;
                            }
                        }
                        if (j != 2) {
                            alp_scale = static_cast<std::int32_t>(1000 - static_cast<std::int64_t>(a.m) * (1000 - alpine_scale_pm(te)) / 1000);
                        }
                    }
                    if (rocks && TREE_ROCK_MARGIN_M[j] >= 0.0f) {
                        rock_rows(y);
                        const std::uint64_t range = static_cast<std::uint64_t>(info.scale_max_pm - info.scale_min_pm);
                        const auto scale_pm = static_cast<float>((static_cast<std::uint64_t>(info.scale_min_pm) + (range * ((h >> 30) & 0x3FF) + 511) / 1023) *
                                                                 static_cast<std::uint64_t>(alp_scale) / 1000);
                        const float margin = TREE_ROCK_MARGIN_M[j] * scale_pm / 1000.0f;
                        if (rows[0].covers(X, Z, margin) || rows[1].covers(X, Z, margin) || rows[2].covers(X, Z, margin)) {
                            continue;
                        }
                    }
                    if (in.water_filter != nullptr &&
                        !in.water_filter->keep(j == 3 ? FilterKind::reed : FilterKind::tree, X, Z)) {
                        continue;
                    }
                    Candidate cand{};
                    cand.kind = static_cast<std::uint8_t>(j);
                    cand.instance.x = X;
                    cand.instance.z = Z;
                    cand.instance.yaw1024 = static_cast<std::uint16_t>((h >> 20) & 0x3FF);
                    const std::uint64_t range = static_cast<std::uint64_t>(info.scale_max_pm - info.scale_min_pm);
                    cand.instance.scale_pm = static_cast<std::uint16_t>(
                        (static_cast<std::uint64_t>(info.scale_min_pm) + (range * ((h >> 30) & 0x3FF) + 511) / 1023) *
                        static_cast<std::uint64_t>(alp_scale) / 1000);
                    if (gate >= ALP_CLASS_GATE && j != 3) {
                        cand.instance.alpine = static_cast<std::int16_t>(std::clamp(te, 0, 2000) + 1);
                    }
                    cand.instance.tint = static_cast<std::uint8_t>((h >> 40) & 0xFF);
                    cand.instance.ground = type;
                    cand.instance.hash = h;
                    if (!placed) {
                        place = instance_place(in, x, y);
                        placed = true;
                    }
                    cand.instance.elevation_dm = place.elevation_dm;
                    cand.instance.north = place.north;
                    cand.instance.steep = place.steep;
                    cand.instance.river = place.river;
                    cand.instance.poor = place.poor;
                    cand.instance.stand = place.stand;
                    cand.thin = static_cast<std::uint32_t>(mix64(h ^ 0xD1B54A32D192ED03ull) >> 32);
                    if (in.ground != nullptr) {
                        cand.instance.drawn = ground_drawn(*in.ground, X, Z);
                        cand.instance.slope = ground_drawn_slope(*in.ground, X, Z);
                        cand.instance.y = cand.instance.drawn - foot_sink(static_cast<int>(j), cand.instance.scale_pm, cand.instance.slope);
                    } else {
                        cand.instance.y = ground_low(layout, in.heights, X, Z);
                        cand.instance.drawn = cand.instance.y;
                    }
                    visit(cand);
                }
            }
        }
    }
}

}  // namespace

InstancePlace instance_place(const VegetationInputs& in, int x, int y) {
    const int n = in.layout->n;
    auto at = [n](int i, int j) {
        return static_cast<std::size_t>(std::clamp(j, 0, n - 1)) * static_cast<std::size_t>(n) +
               static_cast<std::size_t>(std::clamp(i, 0, n - 1));
    };
    InstancePlace p;
    const std::size_t c = at(x, y);
    p.elevation_dm = in.elevation[c];
    // The gradient over the two neighbours each way (16 m cells).
    const double gx = (static_cast<double>(in.heights[at(x + 1, y)]) - static_cast<double>(in.heights[at(x - 1, y)])) / 32.0;
    const double gz = (static_cast<double>(in.heights[at(x, y + 1)]) - static_cast<double>(in.heights[at(x, y - 1)])) / 32.0;
    p.steep = static_cast<std::uint8_t>(std::clamp(std::lround(std::hypot(gx, gz) * 255.0 / 0.8), 0L, 255L));
    // North is -Z: a slope rising towards +Z faces north.
    p.north = static_cast<std::uint8_t>(std::clamp(std::lround(gz * 255.0 / 0.4), 0L, 255L));
    int near = 0;
    if (!in.water.empty()) {
        // The nearest water cell within three (Chebyshev), ring by ring.
        const std::uint8_t* w = in.water.data();
        for (int r = 1; r <= 3 && near == 0; ++r) {
            const int j0 = std::max(y - r, 0);
            const int j1 = std::min(y + r, n - 1);
            const int i0 = std::max(x - r, 0);
            const int i1 = std::min(x + r, n - 1);
            for (int j = j0; j <= j1 && near == 0; ++j) {
                const std::uint8_t* row = w + static_cast<std::size_t>(j) * static_cast<std::size_t>(n);
                const bool edge = j == y - r || j == y + r;
                for (int i = i0; i <= i1; i += (edge || i == x + r) ? 1 : std::max(1, x + r - i)) {
                    if (row[i] != 0) {
                        near = 4 - r;
                        break;
                    }
                }
            }
        }
    }
    p.river = static_cast<std::uint8_t>(85 * near);
    p.poor = in.timber.empty() ? 0 : static_cast<std::uint8_t>(255 - in.timber[c]);
    // The stand: the nearest of the jittered sites of the 3 x 3 blocks around the cell's block.
    const std::uint64_t key = mix64(in.seed ^ STAND_KEY);
    const int bx = x >= 0 ? x / STAND_CELLS : -1;
    const int by = y >= 0 ? y / STAND_CELLS : -1;
    std::int64_t best = std::numeric_limits<std::int64_t>::max();
    for (int j = by - 1; j <= by + 1; ++j) {
        for (int i = bx - 1; i <= bx + 1; ++i) {
            const std::uint64_t hs = mix64(key ^ ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(i)) << 32) |
                                                  static_cast<std::uint64_t>(static_cast<std::uint32_t>(j))));
            const std::int64_t sx = static_cast<std::int64_t>(i) * STAND_CELLS + static_cast<std::int64_t>(hs % STAND_CELLS);
            const std::int64_t sy = static_cast<std::int64_t>(j) * STAND_CELLS + static_cast<std::int64_t>((hs >> 16) % STAND_CELLS);
            const std::int64_t d = (sx - x) * (sx - x) + (sy - y) * (sy - y);
            if (d < best) {
                best = d;
                p.stand = static_cast<std::uint32_t>(hs >> 32);
            }
        }
    }
    return p;
}

std::vector<Candidate> place_candidates(const VegetationInputs& in, int x0, int y0, int x1, int y1) {
    check_inputs(in);
    const int n = in.layout->n;
    x0 = std::clamp(x0, 0, n);
    x1 = std::clamp(x1, 0, n);
    y0 = std::clamp(y0, 0, n);
    y1 = std::clamp(y1, 0, n);
    std::vector<Candidate> out;
    for_each_candidate(in, x0, y0, x1, y1, [&out](const Candidate& c) { out.push_back(c); });
    return out;
}

Placement place_vegetation(const Layout& layout, std::span<const float> heights, std::span<const std::int16_t> elevation,
                           std::span<const std::uint8_t> timber, std::span<const std::uint8_t> water,
                           const GroundCells& cells, std::uint64_t seed, std::uint64_t cap, const GroundField* ground) {
    VegetationInputs in;
    in.ground = ground;
    in.layout = &layout;
    in.heights = heights;
    in.elevation = elevation;
    in.timber = timber;
    in.water = water;
    in.cells = &cells;
    in.seed = seed;
    const std::vector<Candidate> list = place_candidates(in, 0, 0, layout.n, layout.n);

    Placement out;
    out.candidates = list.size();
    out.cap = cap;
    auto key = [](const Candidate& c, std::size_t p) {
        return (static_cast<std::uint64_t>(c.thin) << 32) | static_cast<std::uint64_t>(p);
    };
    std::uint64_t limit = UINT64_MAX;  // keep keys <= limit
    if (out.candidates > cap) {
        if (cap == 0) {
            return out;
        }
        std::vector<std::uint64_t> keys(list.size());
        for (std::size_t p = 0; p < list.size(); ++p) {
            keys[p] = key(list[p], p);
        }
        const auto nth = keys.begin() + static_cast<std::ptrdiff_t>(cap - 1);
        std::nth_element(keys.begin(), nth, keys.end());
        limit = *nth;
    }
    for (std::size_t p = 0; p < list.size(); ++p) {
        if (key(list[p], p) <= limit) {
            out.kinds[list[p].kind].push_back(list[p].instance);
        }
    }
    return out;
}

FarTier place_far_tier(const VegetationInputs& in, std::uint64_t budget) {
    check_inputs(in);
    const int n = in.layout->n;
    FarTier tier;
    tier.budget = budget;
    tier.placement.cap = budget;
    // One pass: keep the far-kind candidates (instance and thin), in
    // placement order, and count every candidate.
    struct Far {
        Instance instance;
        std::uint32_t thin;
        std::uint8_t kind;
    };
    std::vector<Far> far;
    std::uint64_t all = 0;
    for_each_candidate(in, 0, 0, n, n, [&](const Candidate& c) {
        ++all;
        if (FAR_KIND[c.kind]) {
            far.push_back({c.instance, c.thin, c.kind});
        }
        if (c.kind <= 1 && c.instance.alpine > 0) {
            tier.litter_trees.push_back(
                {c.instance.x, c.instance.z, LIT_RADIUS_M * static_cast<float>(c.instance.scale_pm) / 1000.0f, static_cast<std::uint8_t>(c.kind)});
        }
    });
    tier.placement.candidates = all;
    tier.far_candidates = far.size();
    // T = sorted_thin(F)[B], or 2^32 when every far candidate fits.
    if (far.size() > budget) {
        std::vector<std::uint32_t> thins(far.size());
        for (std::size_t p = 0; p < far.size(); ++p) {
            thins[p] = far[p].thin;
        }
        const auto nth = thins.begin() + static_cast<std::ptrdiff_t>(budget);
        std::nth_element(thins.begin(), nth, thins.end());
        tier.threshold = *nth;
    } else {
        tier.threshold = THIN_ALL;
    }
    for (const Far& f : far) {
        if (static_cast<std::uint64_t>(f.thin) < tier.threshold) {
            tier.placement.kinds[f.kind].push_back(f.instance);
        }
    }
    return tier;
}

std::array<std::vector<Instance>, VEGETATION_KINDS> near_instances(const VegetationInputs& in, int i, int j,
                                                                    std::uint64_t threshold) {
    check_inputs(in);
    std::array<std::vector<Instance>, VEGETATION_KINDS> out;
    const int x0 = 16 * i;
    const int y0 = 16 * j;
    const int n = in.layout->n;
    for_each_candidate(in, std::clamp(x0, 0, n), std::clamp(y0, 0, n), std::clamp(x0 + 16, 0, n),
                       std::clamp(y0 + 16, 0, n), [&out, threshold](const Candidate& c) {
                           if (!is_far(c, threshold)) {
                               out[c.kind].push_back(c.instance);
                           }
                       });
    return out;
}

std::vector<float> instance_buffer(std::span<const Instance> instances, std::uint8_t tint_mode) {
    std::vector<float> out(16 * instances.size());
    float* p = out.data();
    for (const Instance& in : instances) {
        const float s = static_cast<float>(in.scale_pm) / 1000.0f;
        const float a = static_cast<float>(in.yaw1024) * (6.28318530717958647692f / 1024.0f);
        const float c = std::cos(a);
        const float sn = std::sin(a);
        const float v = static_cast<float>(200 + static_cast<int>(in.tint) * 55 / 255) / 255.0f;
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
        p[12] = v;
        p[13] = tint_mode == 1 ? 0.45f * v : v;
        p[14] = tint_mode == 1 ? 0.45f * v : v;
        p[15] = 1.0f;
        p += 16;
    }
    return out;
}

float foot_sink_r(float radius_m, float slope) noexcept {
    return std::max(radius_m, 0.0f) * std::clamp(slope, 0.0f, FOOT_SLOPE_MAX);
}

float foot_sink(int kind, std::uint16_t scale_pm, float slope) noexcept {
    if (kind < 0 || kind >= VEGETATION_KINDS) {
        return 0.0f;
    }
    return foot_sink_r(FOOT_RADIUS_M[static_cast<std::size_t>(kind)] * static_cast<float>(scale_pm) / 1000.0f, slope);
}

float foot_y(const GroundField& field, int kind, std::uint16_t scale_pm, float X, float Z) {
    return ground_drawn(field, X, Z) - foot_sink(kind, scale_pm, ground_drawn_slope(field, X, Z));
}

std::vector<std::array<float, 3>> model_foot(std::span<const std::array<float, 3>> points) {
    std::vector<std::array<float, 3>> out;
    if (points.empty()) {
        return out;
    }
    float lo = std::numeric_limits<float>::max();
    for (const auto& p : points) {
        lo = std::min(lo, p[1]);
    }
    std::array<int, FOOT_BINS> best{};
    best.fill(-1);
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& p = points[i];
        if (p[1] > lo + FOOT_BAND_M) {
            continue;
        }
        const float a = std::atan2(p[2], p[0]);  // -pi to pi
        int b = static_cast<int>(std::floor((a + 3.14159265f) / (6.2831853f / static_cast<float>(FOOT_BINS))));
        b = std::clamp(b, 0, FOOT_BINS - 1);
        int& k = best[static_cast<std::size_t>(b)];
        if (k < 0 || p[1] < points[static_cast<std::size_t>(k)][1]) {
            k = static_cast<int>(i);
        }
    }
    for (const int k : best) {
        if (k >= 0) {
            out.push_back(points[static_cast<std::size_t>(k)]);
        }
    }
    return out;
}

namespace {

using P3 = std::array<float, 3>;

struct Slice {
    float footprint = 0.0f;  // median of the per-direction farthest radii
    float cx = 0.0f;
    float cz = 0.0f;
    int points = 0;
};

// The slice of points with lo + a <= y < lo + b.
Slice slice_of(std::span<const P3> points, float y0, float y1) {
    Slice s;
    double sx = 0.0;
    double sz = 0.0;
    for (const P3& p : points) {
        if (p[1] >= y0 && p[1] < y1) {
            sx += static_cast<double>(p[0]);
            sz += static_cast<double>(p[2]);
            ++s.points;
        }
    }
    if (s.points < 8) {
        return s;
    }
    s.cx = static_cast<float>(sx / s.points);
    s.cz = static_cast<float>(sz / s.points);
    std::array<float, FOOT_BINS> far{};
    std::array<bool, FOOT_BINS> seen{};
    for (const P3& p : points) {
        if (p[1] >= y0 && p[1] < y1) {
            const float dx = p[0] - s.cx;
            const float dz = p[2] - s.cz;
            const float a = std::atan2(dz, dx);
            const auto b = static_cast<std::size_t>(
                std::clamp(static_cast<int>(std::floor((a + 3.14159265f) / (6.2831853f / static_cast<float>(FOOT_BINS)))), 0, FOOT_BINS - 1));
            far[b] = std::max(far[b], std::hypot(dx, dz));
            seen[b] = true;
        }
    }
    std::vector<float> r;
    for (std::size_t b = 0; b < far.size(); ++b) {
        if (seen[b]) {
            r.push_back(far[b]);
        }
    }
    if (r.size() < FOOT_BINS / 2) {
        s.points = 0;  // too thin a slice to judge
        return s;
    }
    std::sort(r.begin(), r.end());
    s.footprint = r[r.size() / 2];
    return s;
}

std::vector<P3> ring_at(std::span<const P3> points, float y, const Slice& at) {
    std::array<int, FOOT_BINS> best{};
    best.fill(-1);
    std::array<float, FOOT_BINS> far{};
    for (std::size_t i = 0; i < points.size(); ++i) {
        const P3& p = points[i];
        if (std::abs(p[1] - y) > 0.5f * ROOT_SLICE_M) {
            continue;
        }
        const float dx = p[0] - at.cx;
        const float dz = p[2] - at.cz;
        const float a = std::atan2(dz, dx);
        const auto b = static_cast<std::size_t>(
            std::clamp(static_cast<int>(std::floor((a + 3.14159265f) / (6.2831853f / static_cast<float>(FOOT_BINS)))), 0, FOOT_BINS - 1));
        const float d = std::hypot(dx, dz);
        if (best[b] < 0 || d > far[b]) {
            best[b] = static_cast<int>(i);
            far[b] = d;
        }
    }
    std::vector<P3> out;
    for (const int k : best) {
        if (k >= 0) {
            out.push_back(points[static_cast<std::size_t>(k)]);
        }
    }
    return out;
}

}  // namespace

std::vector<std::array<float, 3>> lower_surface_points(std::span<const std::array<float, 3>> vertices,
                                                       std::span<const std::int32_t> indices, float height, float step) {
    std::vector<P3> out(vertices.begin(), vertices.end());
    if (vertices.empty() || !(step > 0.0f)) {
        return out;
    }
    float lo = std::numeric_limits<float>::max();
    for (const P3& p : vertices) {
        lo = std::min(lo, p[1]);
    }
    const std::size_t count = indices.empty() ? vertices.size() : indices.size();
    auto vertex = [&](std::size_t i) -> const P3* {
        const std::size_t k = indices.empty() ? i : static_cast<std::size_t>(indices[i]);
        return k < vertices.size() ? &vertices[k] : nullptr;
    };
    for (std::size_t t = 0; t + 3 <= count; t += 3) {
        const P3* v[3] = {vertex(t), vertex(t + 1), vertex(t + 2)};
        if (v[0] == nullptr || v[1] == nullptr || v[2] == nullptr) {
            continue;
        }
        if (std::min({(*v[0])[1], (*v[1])[1], (*v[2])[1]}) > lo + height) {
            continue;
        }
        for (int e = 0; e < 3; ++e) {
            const P3& a = *v[e];
            const P3& b = *v[(e + 1) % 3];
            const float len = std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
            const int pieces = std::min(200, static_cast<int>(std::ceil(len / step)));
            for (int k = 1; k < pieces; ++k) {
                const float w = static_cast<float>(k) / static_cast<float>(pieces);
                out.push_back({a[0] + w * (b[0] - a[0]), a[1] + w * (b[1] - a[1]), a[2] + w * (b[2] - a[2])});
            }
        }
    }
    return out;
}

BranchProfile branch_profile(std::span<const std::array<float, 3>> vertices, std::span<const std::int32_t> indices, float trunk_r,
                             float lift) {
    BranchProfile out;
    if (vertices.empty()) {
        return out;
    }
    float lo = std::numeric_limits<float>::max();
    for (const P3& p : vertices) {
        lo = std::min(lo, p[1]);
    }
    out.base = lo;
    const float r_min = std::max(BRANCH_MIN_R_M, 2.5f * trunk_r);
    const float y_min = lo + std::max(0.0f, lift) + BRANCH_MIN_H_M;
    const float y_max = lo + BRANCH_MAX_H_M;
    constexpr int RINGS = 64;
    std::vector<P3> bin(static_cast<std::size_t>(BRANCH_DIRS * RINGS), P3{0.0f, std::numeric_limits<float>::max(), 0.0f});
    auto add = [&](const P3& p) {
        if (p[1] < y_min || p[1] > y_max) {
            return;
        }
        const float r = std::hypot(p[0], p[2]);
        if (r < r_min) {
            return;
        }
        constexpr float PI = 3.14159265358979323846f;
        int d = static_cast<int>(std::floor((std::atan2(p[2], p[0]) + PI) / (2.0f * PI) * static_cast<float>(BRANCH_DIRS)));
        d = std::clamp(d, 0, BRANCH_DIRS - 1);
        const int ring = std::min(RINGS - 1, static_cast<int>(r / BRANCH_RING_M));
        P3& b = bin[static_cast<std::size_t>(d * RINGS + ring)];
        if (p[1] < b[1]) {
            b = p;
        }
    };
    for (const P3& p : vertices) {
        add(p);
    }
    const std::size_t count = indices.empty() ? vertices.size() : indices.size();
    auto vertex = [&](std::size_t i) -> const P3* {
        const std::size_t k = indices.empty() ? i : static_cast<std::size_t>(indices[i]);
        return k < vertices.size() ? &vertices[k] : nullptr;
    };
    for (std::size_t t = 0; t + 3 <= count; t += 3) {
        const P3* v[3] = {vertex(t), vertex(t + 1), vertex(t + 2)};
        if (v[0] == nullptr || v[1] == nullptr || v[2] == nullptr || std::min({(*v[0])[1], (*v[1])[1], (*v[2])[1]}) > y_max) {
            continue;
        }
        for (int e = 0; e < 3; ++e) {
            const P3& a = *v[e];
            const P3& b = *v[(e + 1) % 3];
            const float len = std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
            const int pieces = std::min(200, static_cast<int>(std::ceil(len / BRANCH_STEP_M)));
            for (int k = 1; k < pieces; ++k) {
                const float w = static_cast<float>(k) / static_cast<float>(pieces);
                add({a[0] + w * (b[0] - a[0]), a[1] + w * (b[1] - a[1]), a[2] + w * (b[2] - a[2])});
            }
        }
    }
    for (const P3& b : bin) {
        if (b[1] == std::numeric_limits<float>::max()) {
            continue;
        }
        out.points.push_back(b);
        out.low = std::min(out.low, b[1] - lo);
        out.reach = std::max(out.reach, std::hypot(b[0], b[2]));
    }
    return out;
}

std::vector<std::array<float, 3>> stem_feet(std::span<const std::array<float, 3>> vertices, std::span<const std::int32_t> indices, int* stems,
                                           std::vector<int>* counts) {
    std::vector<P3> out;
    if (counts != nullptr) {
        counts->clear();
    }
    if (stems != nullptr) {
        *stems = 0;
    }
    const std::size_t n = vertices.size();
    if (n == 0) {
        return out;
    }
    // Weld by position (1 mm), in a fixed order: sort the vertex ids by
    // their quantised position, equal runs share one representative.
    const auto q = [&](std::size_t i, std::size_t a) { return static_cast<std::int64_t>(std::llround(static_cast<double>(vertices[i][a]) * 1000.0)); };
    std::vector<std::size_t> order(n);
    for (std::size_t i = 0; i < n; ++i) {
        order[i] = i;
    }
    const auto key_less = [&](std::size_t a, std::size_t b) {
        for (std::size_t c = 0; c < 3; ++c) {
            if (q(a, c) != q(b, c)) {
                return q(a, c) < q(b, c);
            }
        }
        return a < b;
    };
    std::sort(order.begin(), order.end(), key_less);
    std::vector<std::size_t> parent(n);
    for (std::size_t i = 0; i < n; ++i) {
        parent[i] = i;
    }
    const auto find = [&parent](std::size_t x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];
            x = parent[x];
        }
        return x;
    };
    const auto join = [&](std::size_t a, std::size_t b) {
        a = find(a);
        b = find(b);
        if (a != b) {
            parent[std::max(a, b)] = std::min(a, b);
        }
    };
    for (std::size_t k = 1; k < n; ++k) {
        const std::size_t a = order[k - 1], b = order[k];
        if (q(a, 0) == q(b, 0) && q(a, 1) == q(b, 1) && q(a, 2) == q(b, 2)) {
            join(a, b);
        }
    }
    const std::size_t count = indices.empty() ? n : indices.size();
    for (std::size_t t = 0; t + 3 <= count; t += 3) {
        std::size_t v[3];
        bool ok = true;
        for (std::size_t e = 0; e < 3; ++e) {
            const std::size_t k = indices.empty() ? t + e : static_cast<std::size_t>(indices[t + e]);
            ok = ok && k < n;
            v[e] = k;
        }
        if (ok) {
            join(v[0], v[1]);
            join(v[1], v[2]);
        }
    }
    float lo = std::numeric_limits<float>::max();
    for (const P3& p : vertices) {
        lo = std::min(lo, p[1]);
    }
    // Each piece's lowest point; the stems' points, piece by piece (pieces in
    // the order of their representative, the least vertex id).
    std::vector<float> piece_lo(n, std::numeric_limits<float>::max());
    for (std::size_t i = 0; i < n; ++i) {
        float& l = piece_lo[find(i)];
        l = std::min(l, vertices[i][1]);
    }
    for (std::size_t r = 0; r < n; ++r) {
        if (find(r) != r || piece_lo[r] > lo + STEM_BASE_M) {
            continue;
        }
        if (stems != nullptr) {
            ++*stems;
        }
        // model_foot about the stem's own axis (the centre of its lowest band),
        // so a stem away from the origin keeps every direction of its cut.
        std::vector<P3> pts;
        double cx = 0.0, cz = 0.0;
        int band = 0;
        for (std::size_t i = 0; i < n; ++i) {
            if (find(i) == r) {
                pts.push_back(vertices[i]);
                if (vertices[i][1] <= piece_lo[r] + FOOT_BAND_M) {
                    cx += static_cast<double>(vertices[i][0]);
                    cz += static_cast<double>(vertices[i][2]);
                    ++band;
                }
            }
        }
        const auto ox = static_cast<float>(cx / std::max(band, 1)), oz = static_cast<float>(cz / std::max(band, 1));
        for (P3& p : pts) {
            p[0] -= ox;
            p[2] -= oz;
        }
        const std::size_t before = out.size();
        for (P3 p : model_foot(pts)) {
            p[0] += ox;
            p[2] += oz;
            out.push_back(p);
        }
        if (counts != nullptr) {
            counts->push_back(static_cast<int>(out.size() - before));  // V3D-15 6.4
        }
    }
    return out;
}

GroundLine ground_line_at(std::span<const std::array<float, 3>> points, float lift) {
    GroundLine g;
    if (points.empty() || !(lift > 0.0f)) {
        return g;
    }
    float lo = std::numeric_limits<float>::max();
    for (const P3& p : points) {
        lo = std::min(lo, p[1]);
    }
    const float y = lo + lift;
    Slice at = slice_of(points, y - ROOT_SLICE_M, y + ROOT_SLICE_M);
    if (at.points == 0) {
        // Too few points to centre on: the axis through the origin.
        at.cx = 0.0f;
        at.cz = 0.0f;
    }
    g.ring = ring_at(points, y, at);
    if (!g.ring.empty()) {
        g.lift = lift;
        g.trunk_r = at.footprint;
    }
    return g;
}

GroundLine model_ground_line(std::span<const std::array<float, 3>> points, std::span<const std::array<float, 3>> vertices) {
    GroundLine g;
    if (points.empty()) {
        return g;
    }
    float lo = std::numeric_limits<float>::max();
    float hi = std::numeric_limits<float>::lowest();
    for (const P3& p : points) {
        lo = std::min(lo, p[1]);
        hi = std::max(hi, p[1]);
    }
    const float H = hi - lo;
    const float ref0 = std::min(1.3f, 0.12f * H);
    const float ref1 = std::min(2.0f, 0.20f * H);
    if (ref1 - ref0 < ROOT_SLICE_M) {
        return g;
    }
    float trunk = std::numeric_limits<float>::max();
    for (float a = ref0; a + ROOT_SLICE_M <= ref1 + 1e-4f; a += ROOT_SLICE_M) {
        const Slice s = slice_of(points, lo + a, lo + a + ROOT_SLICE_M);
        if (s.points > 0 && s.footprint > 0.0f) {
            trunk = std::min(trunk, s.footprint);
        }
    }
    if (trunk == std::numeric_limits<float>::max()) {
        return g;
    }
    g.trunk_r = trunk;
    // From the top of the root zone down: the highest slice wider than
    // ROOT_TRUNK_RATIO times the trunk; the line is its top.
    const float top = std::min(ROOT_LIFT_MAX_M, ref0);
    float line = 0.0f;
    for (float a = top - ROOT_SLICE_M; a >= -1e-4f; a -= ROOT_SLICE_M) {
        const Slice s = slice_of(points, lo + a, lo + a + ROOT_SLICE_M);
        if (s.points > 0 && s.footprint > ROOT_TRUNK_RATIO * trunk) {
            line = a + ROOT_SLICE_M;
            break;
        }
    }
    for (float a = 0.0f; a + ROOT_SLICE_M <= line + 1e-4f; a += ROOT_SLICE_M) {
        const Slice s = slice_of(points, lo + a, lo + a + ROOT_SLICE_M);
        g.base_r = std::max(g.base_r, s.points > 0 ? s.footprint : 0.0f);
    }
    if (line < 2.0f * ROOT_SLICE_M || g.base_r < ROOT_FLARE_MIN * trunk) {
        return g;
    }
    if (!vertices.empty()) {
        // Modelled roots are detail: more vertices per metre of height under
        // the line than in the reference band (a tapering trunk of rings,
        // such as the LOLIPOP oaks and maples, has about as many).
        float vlo = std::numeric_limits<float>::max();
        for (const P3& p : vertices) {
            vlo = std::min(vlo, p[1]);
        }
        double below = 0.0;
        double ref = 0.0;
        for (const P3& p : vertices) {
            const float h = p[1] - vlo;
            below += h < line ? 1.0 : 0.0;
            ref += h >= ref0 && h < ref1 ? 1.0 : 0.0;
        }
        g.detail = static_cast<float>((below / static_cast<double>(line)) / std::max(ref / static_cast<double>(ref1 - ref0), 1.0));
        if (g.detail < ROOT_DETAIL_MIN) {
            return g;
        }
    }
    // Owner (headset feedback 3): the ground just exposes the roots' tops.
    const float lift = ROOT_EXPOSE * line;
    const Slice at = slice_of(points, lo + lift - ROOT_SLICE_M, lo + lift + ROOT_SLICE_M);
    g.ring = ring_at(points, lo + lift, at.points > 0 ? at : Slice{});
    if (!g.ring.empty()) {
        g.lift = lift;
    }
    return g;
}

}  // namespace unmapped::terrain
