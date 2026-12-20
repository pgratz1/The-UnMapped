// P6-08b (spec docs/specs/p6-08b-richer-race-kits.md) sections 2, 3 and 5 to
// 7: fill, within and fronting; frontage slots, access lanes and tunnels; the
// cut of the main streets at a seat on the square's slot; the square floor
// and civic plots; house lot rows; the fronting counters.
//
// Determinism: integers only, floor division and rounding through plan_div
// and plan_rnd; every choice is a sort on a key that ends in a generation,
// pair or sample index; buckets are only read for boolean "any" tests.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/draw.hpp"
#include "plans_internal.hpp"

namespace worldgen::derive {

namespace {

int sgn(std::int64_t a) noexcept {
    return a > 0 ? 1 : (a < 0 ? -1 : 0);
}

}  // namespace

std::int64_t plan_fill(PlanVec c, std::span<const PlanVec> v, std::int64_t r_s) noexcept {
    if (r_s <= 0 || v.empty()) {
        return 1000;
    }
    std::int64_t area2 = 0;
    for (std::size_t k = 0; k < v.size(); ++k) {
        area2 += plan_cross(v[k] - c, v[(k + 1) % v.size()] - c);
    }
    area2 = std::max<std::int64_t>(0, area2);
    return plan_div(area2 * 1000000, 6284 * r_s * r_s);
}

PlanSliverMeasure plan_sliver_test(std::span<const PlanVec, 16> v, PlanVec c, std::int64_t r_s,
                                   std::int64_t across_kind, std::int64_t fill_min) noexcept {
    PlanSliverMeasure m;
    m.fill = plan_fill(c, v, r_s);
    for (std::size_t k = 0; k < 8; ++k) {
        const std::int64_t a = plan_isqrt(plan_len2(v[k] - v[k + 8]));
        m.across = k == 0 ? a : std::min(m.across, a);
    }
    m.need = std::min(across_kind, r_s);
    m.passes = m.fill >= fill_min && m.across >= m.need;
    return m;
}

bool plan_within(PlanVec p, PlanVec a, PlanVec b, std::int64_t n) noexcept {
    const PlanVec ab = b - a, ap = p - a;
    const std::int64_t l2 = plan_len2(ab);
    const std::int64_t t = ap.x * ab.x + ap.y * ab.y;
    if (t <= 0) {
        return 4 * plan_len2(ap) <= n * n;
    }
    if (t >= l2) {
        return 4 * plan_len2(p - b) <= n * n;
    }
    const std::int64_t c = plan_cross(ab, ap);
    return 4 * c * c <= n * n * l2;
}

bool plan_within_polygon(PlanVec p, std::span<const PlanVec> poly, std::int64_t n) noexcept {
    for (std::size_t i = 0; i < poly.size(); ++i) {
        if (plan_within(p, poly[i], poly[(i + 1) % poly.size()], n)) {
            return true;
        }
    }
    return false;
}

bool plan_in_quad(std::span<const PlanVec> c, PlanVec p) noexcept {
    if (c.size() < 3) {
        return false;
    }
    const int o = sgn(plan_cross(c[1] - c[0], c[2] - c[1]));
    for (std::size_t i = 0; i < c.size(); ++i) {
        const int s = sgn(plan_cross(c[(i + 1) % c.size()] - c[i], p - c[i]));
        if (s != 0 && s != o) {
            return false;
        }
    }
    return true;
}

bool plan_strictly_inside(std::span<const PlanVec> q, PlanVec p) noexcept {
    return plan_in_quad(q, p) && !plan_within_polygon(p, q, 3);
}

bool plan_fronts_line(std::span<const PlanVec> quad, std::span<const PlanVec> samples, std::int64_t width,
                      std::int64_t front_m) noexcept {
    const std::int64_t n = width + 2 * front_m;
    return std::any_of(samples.begin(), samples.end(),
                       [&](PlanVec q) { return plan_within_polygon(q, quad, n); });
}

bool plan_fronts_square(std::span<const PlanVec> quad, std::span<const PlanVec> square,
                        std::int64_t front_m) noexcept {
    const std::int64_t n = 2 * front_m;
    for (const PlanVec v : quad) {
        if (plan_within_polygon(v, square, n)) {
            return true;
        }
    }
    for (const PlanVec v : square) {
        if (plan_within_polygon(v, quad, n)) {
            return true;
        }
    }
    return false;
}

std::vector<PlanVec> plan_samples(std::span<const PlanVec> points) {
    return plans_detail::sample_polyline(points).samples;
}

namespace {

bool is_m(int use) noexcept {  // P6-08c 3: 27 and 30 join M; r4 (D7): and 31
    return use == PLOT_SEAT || use == PLOT_TEMPLE || use == PLOT_GUILD || use == PLOT_OLD_SEAT || use == PLOT_GREAT ||
           use == PLOT_GOV;
}

bool contains(std::span<const PlanVec> s, PlanVec p) noexcept {
    return std::find(s.begin(), s.end(), p) != s.end();
}

}  // namespace

namespace plans_detail {

std::vector<std::vector<PlanVec>> reach_samples(std::span<const PlanShape> parts) {
    std::vector<std::vector<PlanVec>> samples(parts.size());
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].kind == PART_STREET || parts[i].kind == PART_TUNNEL) {
            samples[i] = plan_samples(parts[i].points);
        }
    }
    return samples;
}

PlanReach plot_reach(std::span<const PlanShape> parts, const std::vector<std::vector<PlanVec>>& samples,
                     std::size_t plot, PlanVec c, std::int64_t front_m) {
    const PlanShape& q = parts[plot];
    if (q.kind == PART_LOT_ROW && q.points.size() == 4U) {
        // 3: a lot row fronts the street (P6-08c: or the gallery) its ref names, and is street-clear
        const std::size_t r = static_cast<std::size_t>(q.ref);
        if (q.ref < 1 || r > parts.size() || (parts[r - 1].kind != PART_STREET && parts[r - 1].kind != PART_TUNNEL) ||
            !plan_fronts_line(q.points, samples[r - 1], parts[r - 1].width, front_m)) {
            return PlanReach::none;
        }
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (parts[i].kind != PART_STREET) {
                continue;
            }
            for (const PlanVec s : samples[i]) {
                if (plan_strictly_inside(q.points, s)) {
                    return PlanReach::none;
                }
            }
        }
        return PlanReach::direct;
    }
    if (q.kind != PART_PLOT || q.points.size() != 4U) {
        return PlanReach::none;
    }
    if (q.use == PLOT_SQUARE || q.use == PLOT_BURIAL) {
        return PlanReach::direct;
    }
    const auto seq = static_cast<std::int64_t>(plot) + 1;
    if (q.below) {
        // the tunnel chain: its tunnel, then the tunnel its end lies on, ... to C
        const PlanShape* t = nullptr;
        std::size_t ti = 0;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (parts[i].kind == PART_TUNNEL && parts[i].use == TUNNEL_HALL && parts[i].ref == seq) {
                t = &parts[i];
                ti = i;
                break;
            }
        }
        for (std::size_t guard = 0; t != nullptr && guard <= parts.size(); ++guard) {
            if (t->points.empty()) {
                return PlanReach::none;
            }
            const PlanVec end = t->points.back();
            if (end == c) {
                return PlanReach::tunnel;
            }
            const PlanShape* next = nullptr;
            for (std::size_t i = 0; i < ti; ++i) {
                if (parts[i].kind == PART_TUNNEL && contains(samples[i], end)) {
                    next = &parts[i];
                    ti = i;
                    break;
                }
            }
            t = next;
        }
        return PlanReach::none;
    }
    // street-clear
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].kind != PART_STREET) {
            continue;
        }
        for (const PlanVec s : samples[i]) {
            if (plan_strictly_inside(q.points, s)) {
                return PlanReach::none;
            }
        }
    }
    // Lead ruling L-C16 (fix round reading R-6): the great building and the governing house front by the class of a
    // plot not in M, since the last resort may place them so; a plot placed as a use in M fronts by that class too.
    const bool m = is_m(q.use) && q.use != PLOT_GREAT && q.use != PLOT_GOV;
    const PlanShape* square = nullptr;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i != plot && parts[i].kind == PART_PLOT && parts[i].use == PLOT_SQUARE && parts[i].points.size() == 4U) {
            square = &parts[i];
            break;
        }
    }
    if (square != nullptr && plan_fronts_square(q.points, square->points, front_m)) {
        return PlanReach::direct;
    }
    const auto direct_use = [m](int u) {
        return m ? u == STREET_MAIN
                 : (u == STREET_MAIN || u == STREET_RING || u == STREET_GRID || u == STREET_LANE || u == STREET_ACCESS ||
                    u == STREET_ARC);
    };
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].kind == PART_STREET && direct_use(parts[i].use) &&
            !(parts[i].use == STREET_ACCESS && parts[i].ref == seq) &&
            plan_fronts_line(q.points, samples[i], parts[i].width, front_m)) {
            return PlanReach::direct;
        }
    }
    const auto target_use = [m](int u) { return m ? u == STREET_MAIN : (u == STREET_MAIN || u == STREET_RING); };
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const PlanShape& l = parts[i];
        if (l.kind != PART_STREET || l.use != STREET_ACCESS || l.ref != seq || l.points.size() < 2U) {
            continue;
        }
        const PlanVec far = l.points.back();
        if (square != nullptr && plan_within_polygon(far, square->points, 3)) {
            return PlanReach::access;
        }
        for (std::size_t j = 0; j < parts.size(); ++j) {
            if (parts[j].kind == PART_STREET && target_use(parts[j].use) && contains(samples[j], far)) {
                return PlanReach::access;
            }
        }
    }
    return PlanReach::none;
}

}  // namespace plans_detail

PlanReach plan_plot_reach(std::span<const PlanShape> parts, std::size_t plot, PlanVec c, std::int64_t front_m) {
    return plans_detail::plot_reach(parts, plans_detail::reach_samples(parts), plot, c, front_m);
}

}  // namespace worldgen::derive

namespace worldgen::derive::plans_detail {

namespace {

constexpr unsigned bit(int use) noexcept {
    return 1U << static_cast<unsigned>(use);
}
constexpr unsigned MAIN_ONLY = bit(STREET_MAIN);
constexpr unsigned MAIN_RING = bit(STREET_MAIN) | bit(STREET_RING);
// 3: the streets a plot not in M fronts (L-C16: the last resort of the governing building fronts as such a plot)
constexpr unsigned ANY_FRONT = bit(STREET_MAIN) | bit(STREET_RING) | bit(STREET_GRID) | bit(STREET_LANE) |
                               bit(STREET_ACCESS) | bit(STREET_ARC);

std::int64_t cyc(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t d = plan_mod(a - b, 16);
    return std::min(d, 16 - d);
}

std::vector<std::int64_t> sizes_of(std::int64_t a) {
    std::vector<std::int64_t> out;
    for (const std::int64_t side : {a, a * 3 / 4 / 2 * 2, a / 2 / 2 * 2}) {
        if (side >= 6) {
            out.push_back(side);
        }
    }
    return out;
}

void sort_slots(std::vector<Slot>& v) {
    std::stable_sort(v.begin(), v.end(), [](const Slot& a, const Slot& b) {
        return a.key != b.key ? a.key < b.key : a.index < b.index;
    });
}

constexpr std::array<std::int64_t, 17> WIDE = {100, 150, 200, 250, 300, 350, 400, 450, 500,
                                               550, 600, 650, 700, 750, 800, 850, 900};

}  // namespace

// --- street sample buckets ------------------------------------------------------------------------

void Builder::index_streets() {
    sb_half_ = plan_div(2 * m2_ + 64, 16) + 1;
    sb_side_ = 2 * sb_half_ + 1;
    sbuckets_.assign(static_cast<std::size_t>(sb_side_ * sb_side_), {});
    for (const Line& l : streets_) {
        index_line(l);
    }
    for (const Line& l : access_) {
        index_line(l);
    }
}

void Builder::index_line(const Line& l) {
    for (const PlanVec q : sample_polyline(l.points).samples) {
        const std::int64_t bx = std::clamp<std::int64_t>(plan_div(q.x - c_.x, 16) + sb_half_, 0, sb_side_ - 1);
        const std::int64_t by = std::clamp<std::int64_t>(plan_div(q.y - c_.y, 16) + sb_half_, 0, sb_side_ - 1);
        sbuckets_[static_cast<std::size_t>(by * sb_side_ + bx)].push_back(StreetSample{q, l.use, l.width});
    }
}

namespace {

template <class Fn>
bool any_sample(const std::vector<std::vector<StreetSample>>& buckets, std::int64_t half, std::int64_t side,
                PlanVec c, PlanVec lo, PlanVec hi, const Fn& fn) {
    const std::int64_t bx0 = std::clamp<std::int64_t>(plan_div(lo.x - c.x, 16) + half, 0, side - 1);
    const std::int64_t bx1 = std::clamp<std::int64_t>(plan_div(hi.x - c.x, 16) + half, 0, side - 1);
    const std::int64_t by0 = std::clamp<std::int64_t>(plan_div(lo.y - c.y, 16) + half, 0, side - 1);
    const std::int64_t by1 = std::clamp<std::int64_t>(plan_div(hi.y - c.y, 16) + half, 0, side - 1);
    for (std::int64_t by = by0; by <= by1; ++by) {
        for (std::int64_t bx = bx0; bx <= bx1; ++bx) {
            for (const StreetSample& s : buckets[static_cast<std::size_t>(by * side + bx)]) {
                if (fn(s)) {
                    return true;
                }
            }
        }
    }
    return false;
}

std::pair<PlanVec, PlanVec> box_of(const std::array<PlanVec, 4>& q, std::int64_t margin) {
    PlanVec lo = q[0], hi = q[0];
    for (const PlanVec v : q) {
        lo = PlanVec{std::min(lo.x, v.x), std::min(lo.y, v.y)};
        hi = PlanVec{std::max(hi.x, v.x), std::max(hi.y, v.y)};
    }
    return {lo - PlanVec{margin, margin}, hi + PlanVec{margin, margin}};
}

}  // namespace

bool Builder::street_clear(const std::array<PlanVec, 4>& q) const {
    const auto [lo, hi] = box_of(q, 0);
    return !any_sample(sbuckets_, sb_half_, sb_side_, c_, lo, hi,
                       [&q](const StreetSample& s) { return plan_strictly_inside(q, s.p); });
}

bool Builder::dry_1m(const std::array<PlanVec, 4>& q) const {
    const auto [lo, hi] = box_of(q, 0);
    for (std::int64_t y = lo.y; y <= hi.y; ++y) {
        for (std::int64_t x = lo.x; x <= hi.x; ++x) {
            const PlanVec p{x, y};
            if (plan_in_quad(q, p) && wet(p)) {
                return false;
            }
        }
    }
    return true;
}

bool Builder::fronts_uses(const std::array<PlanVec, 4>& q, unsigned mask) const {
    const std::int64_t f = in_.tuning.front_m;
    const auto [lo, hi] = box_of(q, 8 + f);  // street width at most 12: (12 + 2f)/2 < 8 + f
    return any_sample(sbuckets_, sb_half_, sb_side_, c_, lo, hi, [&](const StreetSample& s) {
        return (mask & bit(s.use)) != 0U && plan_within_polygon(s.p, q, s.width + 2 * f);
    });
}

const Plot* Builder::square_now() const noexcept {
    if (square_owner_ == 0) {
        return nullptr;
    }
    for (const Plot& p : plots_) {
        if (p.owner == square_owner_) {
            return &p;
        }
    }
    return nullptr;
}

// 5.2.1: a street-front slot fronts the piece it was made from.
bool Builder::fronts_piece(const Slot& s) const {
    const Line& l = streets_[s.piece];
    return plan_fronts_line(s.plot.c, sample_polyline(l.points).samples, l.width, in_.tuning.front_m);
}

bool Builder::fronts_square_now(const std::array<PlanVec, 4>& q) const {
    const Plot* sq = square_now();
    return sq != nullptr && plan_fronts_square(q, sq->c, in_.tuning.front_m);
}

bool Builder::fronts_class(const std::array<PlanVec, 4>& q, int use) const {
    const unsigned mask = is_m(use) ? MAIN_ONLY
                                    : (bit(STREET_MAIN) | bit(STREET_RING) | bit(STREET_GRID) | bit(STREET_LANE) |
                                       bit(STREET_ACCESS) | bit(STREET_ARC));
    return fronts_square_now(q) || fronts_uses(q, mask);
}

// 5.2: the slot fit. With frontage the corners are built (surface) or, for a
// kit with halls below, inside the footprint (below); every raster point is
// free; the plot is street-clear. Without frontage, P6-08 11.2's test.
bool Builder::slot_fits(Plot& p, bool below_ok) const {
    bool all_built = true, all_inside = true;
    for (const PlanVec v : p.c) {
        all_built = all_built && built(v);
        all_inside = all_inside && inside(v);
    }
    if (!frontage_) {
        if (!(f_.above == 1000 ? all_built : all_inside)) {
            return false;
        }
        p.below = !all_built;
        return plot_points_all(p, [this](std::size_t r, PlanVec) { return free_at(r); });
    }
    if (!all_built && !(below_ok && all_inside)) {
        return false;
    }
    p.below = !all_built;
    // L-C16: a below plot placed after the galleries (10.10.1) holds no gallery sample (invariant 19)
    return plot_points_all(p, [this](std::size_t r, PlanVec) { return free_at(r); }) && street_clear(p.c) &&
           dry_1m(p.c) && (!p.below || gallery_clear(p));
}

bool Builder::gallery_clear(const Plot& p) const {
    for (const Line& g : galleries_) {
        for (const PlanVec s : sample_polyline(g.points).samples) {
            if (plan_strictly_inside(p.c, s)) {
                return false;
            }
        }
    }
    return true;
}

std::int64_t Builder::gate_dist(std::int64_t beta) const noexcept {
    std::int64_t d = 8;
    for (const Gate& g : gates_) {
        if (!g.field) {
            d = std::min(d, cyc(beta, g.ray));
        }
    }
    return d;
}

// 5.2.2 and 6.2: the keys of a frontage slot (and of floor step (ii), use 10).
// P6-08c 10.7.3: the band of a candidate of uses 11, 27 and 30.
std::int64_t Builder::band(PlanVec s, bool square_front) const noexcept {
    const std::int64_t n = in_.tuning.seat_near_permille;
    if (n == 0 || square_front) {
        return 0;
    }
    const std::int64_t nr = n * ps_.r;
    return plan_len2(s - c_) * 1000000 <= nr * nr ? 1 : 2;
}

std::array<std::int64_t, 4> Builder::frontage_key(int use, PlanVec s, bool square_front, std::int64_t index) const {
    const std::int64_t d2 = plan_len2(s - c_);
    const std::int64_t beta = s == c_ ? 0 : plan_bearing(s - c_);
    const std::int64_t sqf = square_front ? 0 : 1;
    switch (use) {
        case PLOT_SEAT:
        case PLOT_OLD_SEAT:
        case PLOT_GREAT:
        case PLOT_GOV: return {band(s, square_front), -h(s), d2, index};
        case PLOT_SHRINE: return {d2, index, 0, 0};
        case PLOT_SANCTUM: return {-d2, index, 0, 0};
        case PLOT_HARBOUR: return {cyc(beta, key_kg_), plan_len2(s - key_g_), index, 0};
        case PLOT_MINE: return {cyc(beta, key_km_), -d2, index, 0};
        case PLOT_CHAPTER: return {gate_dist(beta), d2, index, 0};
        case PLOT_TEMPLE: return {d2, index, 0, 0};
        case PLOT_GUILD: return {gate_dist(beta), d2, index, 0};
        case PLOT_ORDER: return {gate_dist(beta), -d2, index, 0};
        case PLOT_LIBRARY: return {-d2, index, 0, 0};
        case PLOT_MARKET:
        case PLOT_WELL:
        case PLOT_GUILD_HALL: return {sqf, d2, index, 0};  // r4 10.14: the market's keys
        case PLOT_HALL: return {sqf, -h(s), index, 0};
        case PLOT_INN:
        case PLOT_SMITHY:
        case PLOT_WAYSHRINE: return {gate_dist(beta), -d2, index, 0};
        case PLOT_GRANARY: return {-d2, index, 0, 0};
        default: return {d2, index, 0, 0};  // the square of 6.1 (ii)
    }
}

// P6-08 11.2 (landmarks) and 6.2 (civic plots, rho for |S - C|^2 and k for
// beta, then k); use 10: floor step (iii), (|S - C|^2, k).
std::array<std::int64_t, 4> Builder::ray_key(int use, PlanVec s, std::int64_t rho, int k) const {
    const std::int64_t d2 = plan_len2(s - c_);
    switch (use) {
        case PLOT_SEAT:
        case PLOT_OLD_SEAT:
        case PLOT_GREAT:
        case PLOT_GOV: {
            // P6-08c 10.7.3: ray slots get band 1 or 2 (0 with n = 0); with n = 0 the 0.55.0 keys
            const std::int64_t b = band(s, false);
            return in_.tuning.seat_near_permille == 0 ? std::array<std::int64_t, 4>{-h(s), rho, k, 0}
                                                      : std::array<std::int64_t, 4>{b, -h(s), rho, k};
        }
        case PLOT_SHRINE: return {rho, k, 0, 0};
        case PLOT_SANCTUM: return {-rho, k, 0, 0};
        case PLOT_HARBOUR: return {cyc(k, key_kg_), plan_len2(s - key_g_), k, 0};
        case PLOT_MINE: return {cyc(k, key_km_), -rho, k, 0};
        case PLOT_CHAPTER: return {gate_dist(k), rho, k, 0};
        case PLOT_TEMPLE: return {d2, k, 0, 0};
        case PLOT_GUILD: return {gate_dist(k), d2, k, 0};
        case PLOT_ORDER: return {gate_dist(k), -rho, k, 0};
        case PLOT_LIBRARY: return {-rho, k, 0, 0};
        case PLOT_MARKET:
        case PLOT_WELL:
        case PLOT_GUILD_HALL: return {1, rho, k, 0};
        case PLOT_HALL: return {1, -h(s), k, 0};
        case PLOT_INN:
        case PLOT_SMITHY:
        case PLOT_WAYSHRINE: return {gate_dist(k), -rho, k, 0};
        case PLOT_GRANARY: return {-rho, k, 0, 0};
        default: return {d2, k, 0, 0};
    }
}

// 5.2.1: square-front slots (when a square is placed and asked for), then
// street-front slots of the pieces whose use is in mask, in seq order. Not
// yet tested for fit; Slot::index is the candidate index, key the use's.
std::vector<Slot> Builder::frontage_slots(int use, std::int64_t a, unsigned mask, bool square_front) const {
    std::vector<Slot> out;
    std::int64_t index = 0;
    const std::int64_t step = in_.tuning.front_step_m;
    if (const Plot* sq = square_now(); square_front && sq != nullptr) {
        const std::int64_t sp = sq->side;
        const std::int64_t lim = std::max<std::int64_t>(0, (sp - a) / 2);
        for (std::int64_t j = 0; j < 4; ++j) {
            const std::int64_t sj = sq->axis + 4 * j;
            for (std::int64_t m = 0;; ++m) {
                const std::int64_t tau = m == 0 ? 0 : (m % 2 == 1 ? (m + 1) / 2 * step : -(m / 2) * step);
                if ((tau < 0 ? -tau : tau) > lim) {
                    break;
                }
                const PlanVec s = sq->centre + plan_off(sp / 2 + 1 + a / 2, sj) + plan_off(tau, sj + 4);
                Slot slot;
                slot.plot = square_plot(s, a, sq->axis);
                slot.index = index;
                slot.square_front = true;
                slot.key = frontage_key(use, s, true, index);
                out.push_back(slot);
                ++index;
            }
        }
    }
    for (std::size_t li = 0; li < streets_.size(); ++li) {
        const Line& l = streets_[li];
        if ((mask & bit(l.use)) == 0U) {
            continue;
        }
        const std::vector<PlanVec> q = sample_polyline(l.points).samples;
        if (q.size() < 5U) {
            continue;  // m >= 4
        }
        const auto m = static_cast<std::int64_t>(q.size()) - 1;
        const std::int64_t e = (l.width + 1) / 2 + 1 + a / 2;
        for (std::int64_t t = 0; t <= m; t += step) {
            const PlanVec dv = q[static_cast<std::size_t>(std::min(t + 2, m))] - q[static_cast<std::size_t>(std::max<std::int64_t>(t - 2, 0))];
            if (dv == PlanVec{}) {
                index += 2;
                continue;
            }
            const int d = plan_bearing(dv);
            for (const int sigma : {4, -4}) {
                const PlanVec s = q[static_cast<std::size_t>(t)] + plan_off(e, d + sigma);
                Slot slot;
                slot.plot = square_plot(s, a, d);
                slot.index = index;
                slot.piece = li;
                slot.key = frontage_key(use, s, false, index);
                out.push_back(slot);
                ++index;
            }
        }
    }
    sort_slots(out);
    return out;
}

// 5.3: an access lane from an edge midpoint of p to a target sample.
std::optional<Line> Builder::find_access(const Plot& p, unsigned mask, bool square_target) const {
    const std::int64_t amax = in_.tuning.access_max_m;
    if (amax <= 0) {
        return std::nullopt;
    }
    std::array<PlanVec, 4> mids{};
    for (std::size_t j = 0; j < 4; ++j) {
        mids[j] = PlanVec{plan_rnd(p.c[j].x + p.c[(j + 1) % 4].x, 2), plan_rnd(p.c[j].y + p.c[(j + 1) % 4].y, 2)};
    }
    struct Pair {
        std::int64_t d2 = 0, j = 0, piece = 0, sample = 0;
        PlanVec q;
    };
    std::vector<Pair> pairs;
    const auto consider = [&](std::int64_t piece, const std::vector<PlanVec>& samples) {
        for (std::size_t si = 0; si < samples.size(); ++si) {
            for (std::size_t j = 0; j < 4; ++j) {
                const std::int64_t d2 = plan_len2(samples[si] - mids[j]);
                if (d2 > 0 && d2 <= amax * amax) {
                    pairs.push_back(Pair{d2, static_cast<std::int64_t>(j), piece, static_cast<std::int64_t>(si), samples[si]});
                }
            }
        }
    };
    if (const Plot* sq = square_now(); square_target && sq != nullptr) {
        const std::vector<PlanVec> ring{sq->c[0], sq->c[1], sq->c[2], sq->c[3], sq->c[0]};
        consider(0, sample_polyline(ring).samples);
    }
    for (std::size_t i = 0; i < streets_.size(); ++i) {
        if ((mask & bit(streets_[i].use)) != 0U) {
            consider(static_cast<std::int64_t>(i) + 1, sample_polyline(streets_[i].points).samples);
        }
    }
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) {
        return std::array<std::int64_t, 4>{a.d2, a.j, a.piece, a.sample} <
               std::array<std::int64_t, 4>{b.d2, b.j, b.piece, b.sample};
    });
    for (const Pair& pr : pairs) {
        const std::vector<PlanVec> seg{mids[static_cast<std::size_t>(pr.j)], pr.q};
        const Sampled sm = sample_polyline(seg);
        // Integration reading R-4: the lane does not pass strictly inside the plot it serves either (invariant 10
        // binds every plot); it starts on that plot's edge midpoint, which is not strictly inside.
        const bool ok = std::all_of(sm.samples.begin(), sm.samples.end(), [this, &p](PlanVec s) {
            if (!built(s) || wet(s) || reserved_cell_at(s) || plan_strictly_inside(p.c, s)) {
                return false;
            }
            return std::none_of(plots_.begin(), plots_.end(),
                                [s](const Plot& o) { return plan_strictly_inside(o.c, s); }) &&
                   std::none_of(towers_.begin(), towers_.end(),  // P6-08c invariant 10: no street inside a tower
                                [s](const Tower& o) { return plan_strictly_inside(o.plot.c, s); }) &&
                   std::none_of(lots_.begin(), lots_.end(),  // L-C16: a lane laid after the lots crosses none
                                [s](const LotRow& o) { return plan_strictly_inside(o.c, s); });
        });
        if (ok) {
            return Line{seg, STREET_ACCESS, std::max<std::int64_t>(2, f_.street - 2), 0, ps_.founder_race};
        }
    }
    return std::nullopt;
}

// 5.4: a tunnel from an edge midpoint of the below plot p to C or to a laid tunnel.
std::optional<Line> Builder::find_tunnel(const Plot& p) const {
    std::array<PlanVec, 4> mids{};
    for (std::size_t j = 0; j < 4; ++j) {
        mids[j] = PlanVec{plan_rnd(p.c[j].x + p.c[(j + 1) % 4].x, 2), plan_rnd(p.c[j].y + p.c[(j + 1) % 4].y, 2)};
    }
    std::vector<PlanVec> targets{c_};
    for (const Line& t : tunnels_) {
        for (const PlanVec q : sample_polyline(t.points).samples) {
            targets.push_back(q);
        }
    }
    struct Pair {
        std::int64_t d2 = 0, j = 0, t = 0;
    };
    std::vector<Pair> pairs;
    for (std::size_t t = 0; t < targets.size(); ++t) {
        for (std::size_t j = 0; j < 4; ++j) {
            pairs.push_back(Pair{plan_len2(targets[t] - mids[j]), static_cast<std::int64_t>(j), static_cast<std::int64_t>(t)});
        }
    }
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) {
        return std::array<std::int64_t, 3>{a.d2, a.j, a.t} < std::array<std::int64_t, 3>{b.d2, b.j, b.t};
    });
    for (const Pair& pr : pairs) {
        const std::vector<PlanVec> seg{mids[static_cast<std::size_t>(pr.j)], targets[static_cast<std::size_t>(pr.t)]};
        const Sampled sm = sample_polyline(seg);
        const bool ok = std::all_of(sm.samples.begin(), sm.samples.end(), [this](PlanVec s) {
            if (!(inside(s) || plan_within_polygon(s, v_, 3)) || open_water(s)) {
                return false;
            }
            return std::none_of(plots_.begin(), plots_.end(),
                                [s](const Plot& o) { return o.below && plan_strictly_inside(o.c, s); });
        });
        if (ok) {
            return Line{seg, TUNNEL_HALL, f_.tunnel, 0, ps_.founder_race};
        }
    }
    return std::nullopt;
}

void Builder::commit_plot(Plot p, int use, std::int64_t ref, std::int64_t race, std::optional<Line> lane,
                          std::optional<Line> tunnel) {
    p.use = use;
    p.ref = ref;
    p.race = race;
    p.owner = next_owner_++;
    mark_plot(p, p.owner);
    plots_.push_back(p);
    if (use == PLOT_SQUARE) {
        square_owner_ = p.owner;
    }
    if (lane) {
        lane->ref = p.owner;
        for (const PlanVec q : sample_polyline(lane->points).samples) {
            mark_disc(q, lane->width);
        }
        access_.push_back(*lane);
        index_line(access_.back());
    }
    if (tunnel) {
        tunnel->ref = p.owner;
        tunnels_.push_back(*tunnel);
    }
}

// 5.2 stage 1: frontage slots at each size; surface plots that fit and front
// the piece or the square they were made from.
bool Builder::place_frontage(int use, std::int64_t a, std::int64_t ref, std::int64_t race) {
    const unsigned mask = is_m(use) ? MAIN_ONLY : MAIN_RING;
    for (const std::int64_t side : sizes_of(a)) {
        std::vector<Slot> slots = frontage_slots(use, side, mask, true);
        for (Slot& s : slots) {
            if (!slot_fits(s.plot, false) || s.plot.below) {
                continue;
            }
            const bool fronts = s.square_front ? fronts_square_now(s.plot.c) : fronts_piece(s);
            if (!fronts) {
                continue;
            }
            commit_plot(s.plot, use, ref, race, std::nullopt, std::nullopt);
            return true;
        }
    }
    return false;
}

// 5.2 stage 2 (and P6-08 11.2 stages 1 and 2 without frontage): ray slots at
// each size in key order; with frontage a fitting slot is taken when it
// fronts by its class, or an access lane (to the pieces of lane_mask or the
// square) or, below, a tunnel is found.
bool Builder::place_rays(int use, std::int64_t a, std::int64_t ref, std::int64_t race,
                         std::span<const std::int64_t> rhos, unsigned lane_mask) {
    for (const std::int64_t side : sizes_of(a)) {
        std::vector<Slot> slots;
        std::int64_t index = 0;
        for (const std::int64_t rho : rhos) {
            for (int k = 0; k < 16; ++k) {
                const PlanVec s = c_ + plan_off(r_[static_cast<std::size_t>(k)] * rho / 1000, k);
                Slot slot;
                slot.plot = square_plot(s, side, k);
                slot.index = index++;
                slot.key = ray_key(use, s, rho, k);
                slots.push_back(slot);
            }
        }
        sort_slots(slots);
        for (Slot& s : slots) {
            if (!slot_fits(s.plot, below_kit_)) {
                continue;
            }
            if (!frontage_) {   // integration R-10: a below plot's tunnel when one is found
                std::optional<Line> tunnel = below_kit_ && s.plot.below ? find_tunnel(s.plot) : std::nullopt;
                commit_plot(s.plot, use, ref, race, std::nullopt, std::move(tunnel));
                return true;
            }
            if (s.plot.below) {
                if (std::optional<Line> t = find_tunnel(s.plot)) {
                    commit_plot(s.plot, use, ref, race, std::nullopt, std::move(t));
                    return true;
                }
                continue;
            }
            if (fronts_class(s.plot.c, use)) {
                commit_plot(s.plot, use, ref, race, std::nullopt, std::nullopt);
                return true;
            }
            if (std::optional<Line> l = find_access(s.plot, lane_mask, true)) {
                commit_plot(s.plot, use, ref, race, std::move(l), std::nullopt);
                return true;
            }
        }
    }
    return false;
}

// --- 6.1: the square floor ------------------------------------------------------------------------

bool Builder::floor_steps(std::span<const std::int64_t> sizes, bool at_centre) {
    const std::int64_t race = ps_.founder_race;
    if (at_centre) {  // (i)
        for (const std::int64_t side : sizes) {
            Plot p = square_plot(c_, side, k0_);
            if (square_fits(p)) {
                commit_plot(p, PLOT_SQUARE, 0, race, std::nullopt, std::nullopt);
                return true;
            }
        }
    }
    for (const std::int64_t side : sizes) {  // (ii)
        std::vector<Slot> slots = frontage_slots(PLOT_SQUARE, side, MAIN_ONLY, false);
        for (Slot& s : slots) {
            if (slot_fits(s.plot, false) && !s.plot.below && fronts_piece(s)) {
                commit_plot(s.plot, PLOT_SQUARE, 0, race, std::nullopt, std::nullopt);
                return true;
            }
        }
    }
    for (const std::int64_t side : sizes) {  // (iii)
        std::vector<Slot> slots;
        std::int64_t index = 0;
        for (const std::int64_t rho : WIDE) {
            for (int k = 0; k < 16; ++k) {
                const PlanVec s = c_ + plan_off(r_[static_cast<std::size_t>(k)] * rho / 1000, k);
                Slot slot;
                slot.plot = square_plot(s, side, k);
                slot.index = index++;
                slot.key = {plan_len2(s - c_), k, 0, 0};
                slots.push_back(slot);
            }
        }
        sort_slots(slots);
        for (Slot& s : slots) {
            if (try_floor_slot(s)) {
                return true;
            }
        }
    }
    {  // (iv) side 6 at every raster point
        std::vector<Slot> slots;
        std::int64_t index = 0;
        for (std::int64_t j = -m2_; j <= m2_; ++j) {
            for (std::int64_t i = -m2_; i <= m2_; ++i) {
                const PlanVec p = c_ + PlanVec{2 * i, 2 * j};
                Slot slot;
                slot.plot = square_plot(p, 6, k0_);
                slot.index = index;
                slot.key = {plan_len2(p - c_), index, 0, 0};
                ++index;
                if (r_inside_[ri(i, j)] != 0U) {
                    slots.push_back(slot);
                }
            }
        }
        sort_slots(slots);
        for (Slot& s : slots) {
            if (try_floor_slot(s)) {
                return true;
            }
        }
    }
    return false;
}

// 6.1 steps (iii) and (iv): a surface slot with an access lane to a main
// street; P6-08c 10.2 (c): for a below kit with frontage, a slot inside the
// footprint but not all built is a below square with a tunnel.
bool Builder::try_floor_slot(Slot& s) {
    const bool below_ok = below_kit_ && frontage_;
    if (!slot_fits(s.plot, below_ok)) {
        return false;
    }
    if (s.plot.below) {
        if (!below_ok) {
            return false;
        }
        if (std::optional<Line> t = find_tunnel(s.plot)) {
            commit_plot(s.plot, PLOT_SQUARE, 0, ps_.founder_race, std::nullopt, std::move(t));
            return true;
        }
        return false;
    }
    if (std::optional<Line> l = find_access(s.plot, MAIN_ONLY, false)) {
        commit_plot(s.plot, PLOT_SQUARE, 0, ps_.founder_race, std::move(l), std::nullopt);
        return true;
    }
    return false;
}

void Builder::floor_square(bool after_cut) {
    const std::int64_t fl = in_.tuning.square_floor[static_cast<std::size_t>(ps_.kind - 1)];
    if (square_owner_ != 0 || (!after_cut && fl < 6)) {
        return;
    }
    std::vector<std::int64_t> sizes;
    const std::int64_t a0 = std::max(sq_, fl);
    if (a0 >= 6) {
        sizes.push_back(a0);
    }
    for (const std::int64_t s : {a0 * 3 / 4 / 2 * 2, a0 / 2 / 2 * 2}) {
        if (s >= 6 && 2 * s >= fl && std::find(sizes.begin(), sizes.end(), s) == sizes.end()) {
            sizes.push_back(s);
        }
    }
    if (std::find(sizes.begin(), sizes.end(), std::int64_t{6}) == sizes.end()) {
        sizes.push_back(6);
    }
    if (!floor_steps(sizes, !after_cut)) {
        out_.floor_missed += fl >= 6 ? 1 : 0;
    }
}

// --- 5.5: a seat on the square's slot cuts the main streets ---------------------------------------

void Builder::cut_main_streets(const Plot& seat) {
    std::vector<Line> kept;
    for (Line& l : streets_) {
        if (l.use != STREET_MAIN) {
            kept.push_back(std::move(l));
            continue;
        }
        const Sampled s = sample_polyline(l.points);
        std::size_t i = 0;
        while (i < s.samples.size() && !plan_in_quad(seat.c, s.samples[i])) {
            ++i;
        }
        if (i == s.samples.size()) {
            kept.push_back(std::move(l));
            continue;
        }
        std::vector<PlanVec> pts;
        if (i >= 1) {
            for (std::size_t v = 0; v < l.points.size(); ++v) {
                if (s.vertex_index[v] + 1 < i && (pts.empty() || pts.back() != l.points[v])) {
                    pts.push_back(l.points[v]);
                }
            }
            if (pts.empty() || pts.back() != s.samples[i - 1]) {
                pts.push_back(s.samples[i - 1]);
            }
        }
        if (pts.size() >= 2U) {
            l.points = std::move(pts);
            kept.push_back(std::move(l));
        }
    }
    streets_ = std::move(kept);
}

// --- 11.2 with frontage (5.2 to 5.5) -------------------------------------------------------------

void Builder::landmarks_b() {
    const PlansTuning& t = in_.tuning;
    const std::int64_t y = ps_.year;
    const bool wide = t.landmark_search == 1;
    const auto lane_mask = [](int use) { return is_m(use) ? MAIN_ONLY : MAIN_RING; };
    const auto place = [&](int use, std::int64_t side, std::int64_t ref, std::int64_t race) {
        return place_frontage(use, side, ref, race) ||
               place_rays(use, side, ref, race, t.slot, lane_mask(use)) ||
               (wide && place_rays(use, side, ref, race, WIDE, lane_mask(use)));
    };
    // the burial ground: on its tomb's cell, without search; an access lane when one is valid
    if (burial_tomb_ != 0) {
        const auto d = std::lower_bound(in_.derived_sites.begin(), in_.derived_sites.end(), burial_tomb_,
                                        [](const db::DerivedSiteRow& r, std::int64_t v) { return r.id < v; });
        const PlanVec centre = PlanVec{16 * d->x + 8, 16 * d->y + 8} - o_;
        if (d->origin_year <= y && inside(centre)) {
            // invariant 10 (lead ruling L-B1): no street through it. Integration reading R-2: when the plot on the
            // tomb's cell is crossed (or wet, R-3), it moves by off(r, k), r = 2, 4, ..., 16, k = 0..15, to the first
            // place with built corners, street-clear, dry and on no other plot's raster point: at or beside its tomb.
            // Integration reading R-6: the bridges of the streets laid so far count as streets here (the burial
            // ground has no raster test, and a bridge is a chord that may leave its street's samples).
            // With R-3 (L-B6) it is also dry at every integer point.
            const auto clear = [this](const std::array<PlanVec, 4>& c) {
                if (!street_clear(c) || !dry_1m(c)) {
                    return false;
                }
                // P6-08c (impl note): nor on a tower
                Plot probe;
                probe.c = c;
                if (!plot_points_all(probe, [this](std::size_t ri0, PlanVec) {
                        return std::none_of(towers_.begin(), towers_.end(),
                                            [this, ri0](const Tower& tw) { return r_plot_[ri0] == tw.plot.owner; });
                    })) {
                    return false;
                }
                return std::none_of(bridges_.begin(), bridges_.end(), [&c](const Line& b) {
                    const std::vector<PlanVec> bs = sample_polyline(b.points).samples;
                    return std::any_of(bs.begin(), bs.end(), [&c](PlanVec s) { return plan_strictly_inside(c, s); });
                });
            };
            Plot p = square_plot(centre, 16, 0);
            bool ok = clear(p.c);
            for (std::int64_t r = 2; !ok && r <= 16; r += 2) {
                for (int k = 0; !ok && k < 16; ++k) {
                    Plot q = square_plot(centre + plan_off(r, k), 16, 0);
                    if (std::all_of(q.c.begin(), q.c.end(), [this](PlanVec v) { return built(v); }) &&
                        clear(q.c) &&
                        plot_points_all(q, [this](std::size_t ri0, PlanVec) { return r_plot_[ri0] == 0; })) {
                        p = q;
                        ok = true;
                    }
                }
            }
            if (ok) {
                std::optional<Line> lane = find_access(p, MAIN_RING, true);
                commit_plot(p, PLOT_BURIAL, burial_tomb_, ps_.founder_race, std::move(lane), std::nullopt);
            } else {
                ++out_.unplaced;
            }
        }
    }
    std::int64_t seat_civ = 0;
    for (const db::CivilizationRow& c : in_.civilizations) {
        if (c.capital == ps_.id && (!ps_.standing || (!c.ended_year && c.id == ps_.owner))) {
            seat_civ = c.id;
            break;
        }
    }
    const auto kind = static_cast<std::size_t>(ps_.kind - 1);
    if (seat_civ != 0 && !place(PLOT_SEAT, t.seat[kind], seat_civ, ps_.owner_race)) {
        bool placed = false;
        std::optional<std::pair<std::size_t, Plot>> old;
        // P6-08c 17 (A4): the square's access lane and tunnel leave with it (their raster marks stay)
        std::vector<std::pair<std::size_t, Line>> old_lanes, old_tunnels;
        if (square_owner_ != 0) {
            for (std::size_t i = 0; i < plots_.size(); ++i) {
                if (plots_[i].owner == square_owner_) {
                    old = std::make_pair(i, plots_[i]);
                    plots_.erase(plots_.begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
            }
            const auto take = [this](std::vector<Line>& v, std::vector<std::pair<std::size_t, Line>>& out) {
                for (std::size_t i = v.size(); i-- > 0;) {
                    if (v[i].ref == square_owner_) {
                        out.emplace_back(i, v[i]);
                        v.erase(v.begin() + static_cast<std::ptrdiff_t>(i));
                    }
                }
                std::reverse(out.begin(), out.end());
            };
            take(access_, old_lanes);
            take(tunnels_, old_tunnels);
            unmark_plot(square_owner_);
            square_owner_ = 0;
            placed = place_at_square(t.seat[kind], seat_civ, ps_.owner_race);
        } else if (wide) {
            placed = place_at_square(t.seat[kind], seat_civ, ps_.owner_race);
        }
        if (placed) {
            cut_main_streets(plots_.back());
            index_streets();
            if (old) {
                floor_square(true);
            }
        } else if (old) {
            plots_.insert(plots_.begin() + static_cast<std::ptrdiff_t>(old->first), old->second);
            mark_plot(old->second, old->second.owner);
            square_owner_ = old->second.owner;
            for (auto& [i, l] : old_lanes) {
                access_.insert(access_.begin() + static_cast<std::ptrdiff_t>(i), l);
            }
            for (auto& [i, l] : old_tunnels) {
                tunnels_.insert(tunnels_.begin() + static_cast<std::ptrdiff_t>(i), l);
            }
            if (!old_lanes.empty()) {
                index_streets();
            }
        } else if (!old_lanes.empty()) {
            index_streets();
        }
        out_.unplaced += placed ? 0 : 1;
    }
    const std::array<std::pair<int, int>, 4> kinds{{{6, PLOT_TEMPLE}, {8, PLOT_GUILD}, {9, PLOT_ORDER}, {4, PLOT_LIBRARY}}};
    const std::array<std::int64_t, 4> sides{t.temple_m, t.guild_m, t.order_m, t.library_m};
    for (std::size_t q = 0; q < kinds.size(); ++q) {
        for (const db::SiteRow& s : in_.sites) {
            if (s.kind != kinds[q].first || s.settlement != ps_.id || !(s.origin_year <= y && (!s.ended_year || y < *s.ended_year))) {
                continue;
            }
            if (!place(kinds[q].second, sides[q], s.id, ps_.owner_race)) {
                ++out_.unplaced;
            }
        }
    }
    // P6-08c 10.7.2: the extended list, then 10.7.4 the great building
    for (const ExtraLandmark& e : extra_landmarks(seat_civ)) {
        key_kg_ = e.kg;
        key_g_ = e.g;
        key_km_ = e.km;
        if (!place(e.use, e.side, e.ref, e.race)) {
            ++out_.unplaced;
        }
    }
    great_and_gov();
}

// --- P6-08c r4 10.7.4 to 10.7.6: the great building and the governing house -------------------------

bool Builder::has_governing() const noexcept {
    return std::any_of(plots_.begin(), plots_.end(),
                       [](const Plot& p) { return p.use == PLOT_SEAT || p.use == PLOT_OLD_SEAT; });
}

// 10.7.6 step 3: side 6 at every raster point inside the footprint, keys (band, |p - C|^2, raster order); the
// first slot that fits and gets an access lane to a main street or the square, or below a tunnel.
bool Builder::governing_last_resort(int use, std::int64_t ref, std::int64_t race) {
    std::vector<Slot> slots;
    std::int64_t index = 0;
    for (std::int64_t j = -m2_; j <= m2_; ++j) {
        for (std::int64_t i = -m2_; i <= m2_; ++i) {
            const PlanVec p = c_ + PlanVec{2 * i, 2 * j};
            if (r_inside_[ri(i, j)] != 0U) {
                Slot slot;
                slot.plot = square_plot(p, 6, k0_);
                slot.index = index;
                slot.key = {band(p, false), plan_len2(p - c_), index, 0};
                slots.push_back(slot);
            }
            ++index;
        }
    }
    sort_slots(slots);
    for (Slot& s : slots) {
        if (!slot_fits(s.plot, below_kit_)) {
            continue;
        }
        if (s.plot.below) {
            if (std::optional<Line> t = find_tunnel(s.plot)) {
                commit_plot(s.plot, use, ref, race, std::nullopt, std::move(t));
                return true;
            }
            continue;
        }
        if (std::optional<Line> l = find_access(s.plot, MAIN_ONLY, true)) {
            commit_plot(s.plot, use, ref, race, std::move(l), std::nullopt);
            return true;
        }
    }
    return false;
}

// 10.7.6 (frontage 1): 5.2 stage 1 at each size, 5.2 stage 2 at each size, then the last resort.
bool Builder::governing_search(int use, std::int64_t a, std::int64_t ref, std::int64_t race) {
    const PlansTuning& t = in_.tuning;
    const bool wide = t.landmark_search == 1;
    return place_frontage(use, a, ref, race) || place_rays(use, a, ref, race, t.slot, MAIN_ONLY) ||
           (wide && place_rays(use, a, ref, race, WIDE, MAIN_ONLY)) || governing_last_resort(use, ref, race);
}

// 10.7.4 and 10.7.5, after the landmark list; with frontage 0 the search is P6-08 11.2's stages 1 and 2
// (impl note r4-2).
void Builder::great_and_gov() {
    const PlansTuning& t = in_.tuning;
    const auto kind = static_cast<std::size_t>(ps_.kind - 1);
    if (f_.great <= 0 || has_governing()) {
        return;
    }
    const bool wide = t.landmark_search == 1;
    const auto search = [&](int use, std::int64_t a) {
        if (frontage_) {
            return governing_search(use, a, f_.great, ps_.founder_race);
        }
        return place_slot(use, a, f_.great, ps_.founder_race, t.slot) ||
               (wide && place_slot(use, a, f_.great, ps_.founder_race, WIDE));
    };
    // L-C16: with frontage 1 a miss waits for 10.0 step 13 (floors_with_room), which counts it if it stays
    const auto miss = [this](int use, std::int64_t& counter) {
        if (frontage_) {
            gov_pending_ = use;
        } else {
            ++counter;
        }
    };
    if (t.great[kind] == 1) {
        if (!search(PLOT_GREAT, f_.great_m)) {
            miss(PLOT_GREAT, out_.great_missed);
        }
    } else if (t.gov[kind] == 1) {
        if (!search(PLOT_GOV, f_.gov_m)) {
            miss(PLOT_GOV, out_.gov_missed);
        }
    }
}

// Lead ruling L-C16, the last resort of the governing building: side 6 at every raster point inside the footprint,
// keys (|p - C_q|^2, raster order) with C_q the placed square's centre (10.15) or C; the first slot that fits and
// fronts any street or the square as a plot not in M (3), or gets an access lane to a main or ring street or the
// square (6.2), or below a tunnel (5.4), is taken.
bool Builder::governing_room_resort(int use, std::int64_t ref, std::int64_t race) {
    const Plot* sq = square_now();
    const PlanVec cq = sq == nullptr ? c_
                                     : PlanVec{plan_rnd(sq->c[0].x + sq->c[2].x, 2), plan_rnd(sq->c[0].y + sq->c[2].y, 2)};
    std::vector<Slot> slots;
    std::int64_t index = 0;
    for (std::int64_t j = -m2_; j <= m2_; ++j) {
        for (std::int64_t i = -m2_; i <= m2_; ++i) {
            const PlanVec p = c_ + PlanVec{2 * i, 2 * j};
            if (r_inside_[ri(i, j)] != 0U) {
                Slot slot;
                slot.plot = square_plot(p, 6, k0_);
                slot.index = index;
                slot.key = {plan_len2(p - cq), index, 0, 0};
                slots.push_back(slot);
            }
            ++index;
        }
    }
    sort_slots(slots);
    for (Slot& s : slots) {
        if (!slot_fits(s.plot, below_kit_)) {
            continue;
        }
        if (s.plot.below) {
            if (std::optional<Line> t = find_tunnel(s.plot)) {
                commit_plot(s.plot, use, ref, race, std::nullopt, std::move(t));
                return true;
            }
            continue;
        }
        if (fronts_square_now(s.plot.c) || fronts_uses(s.plot.c, ANY_FRONT)) {
            commit_plot(s.plot, use, ref, race, std::nullopt, std::nullopt);
            return true;
        }
        if (std::optional<Line> l = find_access(s.plot, MAIN_RING, true)) {
            commit_plot(s.plot, use, ref, race, std::move(l), std::nullopt);
            return true;
        }
    }
    return false;
}

// --- P6-08c r4 10.14: local guild halls --------------------------------------------------------------

void Builder::guild_halls() {
    const PlansTuning& t = in_.tuning;
    if (f_.guild_halls == 0) {
        return;
    }
    const auto kind = static_cast<std::size_t>(ps_.kind - 1);
    const std::int64_t n_g = std::min(t.guild_halls_max[kind],
                                      t.guild_halls[kind] + ps_.population / std::max<std::int64_t>(1, t.guild_hall_pop));
    const bool wide = t.landmark_search == 1;
    const std::int64_t a = t.guild_hall_m;
    for (std::int64_t i = 1; i <= n_g; ++i) {
        const bool placed = (frontage_ && place_frontage(PLOT_GUILD_HALL, a, i, ps_.founder_race)) ||
                            place_rays(PLOT_GUILD_HALL, a, i, ps_.founder_race, t.slot, MAIN_RING) ||
                            (wide && place_rays(PLOT_GUILD_HALL, a, i, ps_.founder_race, WIDE, MAIN_RING));
        out_.guild_hall_unplaced += placed ? 0 : 1;
    }
}

// --- P6-08c r4 10.15: shop rows -----------------------------------------------------------------------

void Builder::shop_rows() {
    const PlansTuning& t = in_.tuning;
    const auto kind = static_cast<std::size_t>(ps_.kind - 1);
    const std::int64_t f = t.shops[kind];
    if (f_.shops != 1 || t.shop_m <= 0 || f < 1) {
        return;
    }
    const Plot* sq = square_now();
    const PlanVec cq = sq == nullptr ? c_
                                     : PlanVec{plan_rnd(sq->c[0].x + sq->c[2].x, 2), plan_rnd(sq->c[0].y + sq->c[2].y, 2)};
    struct Cand {
        std::int64_t cls = 0, d2 = 0;
        std::size_t pos = 0;
    };
    std::vector<Cand> rest;
    std::int64_t n_s = 0;
    for (std::size_t i = 0; i < lots_.size(); ++i) {
        LotRow& r = lots_[i];
        const PlanVec m{plan_rnd(r.c[0].x + r.c[1].x, 2), plan_rnd(r.c[0].y + r.c[1].y, 2)};
        const std::int64_t d2 = plan_len2(m - cq);
        const bool main = r.below || streets_[r.street].use == STREET_MAIN;  // a below row's ref is a gallery
        const bool s1 = !r.below && sq != nullptr && plan_fronts_square(r.c, sq->c, t.front_m);
        const bool s2 = main && d2 <= t.shop_m * t.shop_m;
        r.shop = s1 || s2;
        if (r.shop) {
            ++n_s;
        } else {
            rest.push_back(Cand{main ? 0 : 1, d2, i});
        }
    }
    if (n_s < f) {
        std::stable_sort(rest.begin(), rest.end(), [](const Cand& a, const Cand& b) {
            return std::array<std::int64_t, 2>{a.cls, a.d2} < std::array<std::int64_t, 2>{b.cls, b.d2} ||
                   (std::array<std::int64_t, 2>{a.cls, a.d2} == std::array<std::int64_t, 2>{b.cls, b.d2} &&
                    a.pos < b.pos);
        });
        for (std::size_t q = 0; q < rest.size() && n_s < f; ++q) {
            lots_[rest[q].pos].shop = true;
            ++n_s;
        }
    }
    out_.shop_missed = n_s < f ? 1 : 0;
}

// --- 6.2: civic plots -----------------------------------------------------------------------------

void Builder::civic() {
    const PlansTuning& t = in_.tuning;
    std::vector<int> uses;
    for (const std::int64_t u : f_.civic) {
        if (u != 0) {
            uses.push_back(static_cast<int>(u));
        }
    }
    const auto n_c = static_cast<std::size_t>(
        std::min<std::int64_t>(t.civic[static_cast<std::size_t>(ps_.kind - 1)], static_cast<std::int64_t>(uses.size())));
    const bool wide = t.landmark_search == 1;
    for (std::size_t i = 0; i < n_c; ++i) {
        const int u = uses[i];
        const std::int64_t a = t.civic_m[static_cast<std::size_t>(u - PLOT_MARKET)];
        const bool placed = (frontage_ && place_frontage(u, a, 0, ps_.founder_race)) ||
                            place_rays(u, a, 0, ps_.founder_race, t.slot, MAIN_RING) ||
                            (wide && place_rays(u, a, 0, ps_.founder_race, WIDE, MAIN_RING));
        out_.civic_unplaced += placed ? 0 : 1;
    }
}

// --- 12 and 7: district races and house lots ------------------------------------------------------

void Builder::sector_races() {
    const std::int64_t n = in_.tuning.sectors[static_cast<std::size_t>(ps_.kind - 1)];
    sectors_ = n;
    sector_race_.clear();
    if (n == 0) {
        return;
    }
    const std::vector<std::pair<std::int64_t, std::int64_t>>& shares = ps_.shares;
    std::vector<std::int64_t> count(shares.size(), 0);
    std::int64_t given = 0;
    for (std::size_t i = 0; i < shares.size(); ++i) {
        count[i] = shares[i].second * n / 1000;
        given += count[i];
    }
    std::vector<std::size_t> by_rem(shares.size());
    for (std::size_t i = 0; i < by_rem.size(); ++i) {
        by_rem[i] = i;
    }
    std::stable_sort(by_rem.begin(), by_rem.end(), [&shares, n](std::size_t a, std::size_t b) {
        return (shares[a].second * n) % 1000 > (shares[b].second * n) % 1000;
    });
    for (std::size_t q = 0; given < n && !by_rem.empty(); q = (q + 1) % by_rem.size()) {
        ++count[by_rem[q]];
        ++given;
    }
    for (std::size_t i = 0; i < shares.size(); ++i) {
        for (std::int64_t c = 0; c < count[i]; ++c) {
            sector_race_.push_back(shares[i].first);
        }
    }
    while (static_cast<std::int64_t>(sector_race_.size()) < n) {
        sector_race_.push_back(ps_.founder_race);
    }
}

std::int64_t Builder::district_race(PlanVec p) const {
    if (sectors_ == 0 || in_core(p)) {
        return ps_.founder_race;
    }
    const std::int64_t w = 16 / sectors_;
    const std::int64_t j = plan_mod(plan_bearing(p - c_) - k0_, 16) / w;
    return sector_race_[static_cast<std::size_t>(j)];
}

void Builder::lots() {
    if (f_.lot_w <= 0) {
        return;
    }
    for (std::size_t si = 0; si < streets_.size(); ++si) {
        const int u = streets_[si].use;
        if (u != STREET_MAIN && u != STREET_RING && u != STREET_GRID && u != STREET_LANE && u != STREET_ARC) {
            continue;
        }
        // P6-08c 10.11: the line key is the piece's position among the kind-5 parts (streets_ comes first)
        lay_rows(streets_[si].points, streets_[si].width, static_cast<std::int64_t>(si), false, si);
    }
}

// 7 step 3 (surface) or P6-08c 10.10.2 (below): the acceptance of a lot
// quadrilateral; cur is the raster owner of the current run (0 none).
bool Builder::lot_fits(const Plot& lot, int cur, bool below, const std::vector<PlanVec>& line_samples,
                       std::int64_t width) const {
    for (const PlanVec v : lot.c) {
        if (below ? !inside(v) : !built(v)) {
            return false;
        }
    }
    if (!street_clear(lot.c)) {
        return false;
    }
    if (!plot_points_all(lot, [this, cur, below](std::size_t r, PlanVec q) {
            return r_inside_[r] != 0U && (!below || !built(q)) && r_dry_[r] != 0U && r_reserved_[r] == 0U &&
                   r_mark_[r] == 0U && (r_plot_[r] == 0 || (cur != 0 && r_plot_[r] == cur));
        })) {
        return false;
    }
    // R-3 (L-B6); R-7: the row fronts its line (a gallery at n = tunnel + 2 front_m)
    return dry_1m(lot.c) && plan_fronts_line(lot.c, line_samples, width, in_.tuning.front_m);
}

// 7 steps 1 to 4 on one line (a street piece, or P6-08c a gallery).
void Builder::lay_rows(const std::vector<PlanVec>& points, std::int64_t width, std::int64_t line_key, bool below,
                       std::size_t line) {
    const std::int64_t run_max = in_.tuning.lot_run_max;
    const std::int64_t v = f_.lot_vary;
    const std::uint64_t lot_key = v > 0 ? stream_key(in_.seed, streams::derive_plans_lot) : 0U;
    // Integration reading R-7: a chord of equal D16 bearing may leave its street (a kinked run), so the row as
    // stored must also front the street piece (3), as invariant 12 asks.
    const std::vector<PlanVec> line_samples = sample_polyline(points).samples;
    // chords: maximal runs of non-zero segments of equal bearing
    std::vector<std::pair<PlanVec, PlanVec>> chords;
    int bearing = -1;
    for (std::size_t q = 0; q + 1 < points.size(); ++q) {
        const PlanVec d = points[q + 1] - points[q];
        if (d == PlanVec{}) {
            continue;
        }
        const int b = plan_bearing(d);
        if (!chords.empty() && b == bearing) {
            chords.back().second = points[q + 1];
        } else {
            chords.emplace_back(points[q], points[q + 1]);
            bearing = b;
        }
    }
    const std::int64_t e = (width + 1) / 2 + 1;
    for (std::size_t ci = 0; ci < chords.size(); ++ci) {
        const auto& [a, b] = chords[ci];
        const PlanVec ab = b - a;
        const std::int64_t len = plan_isqrt(plan_len2(ab));
        const int d = plan_bearing(ab);
        for (const int sigma : {4, -4}) {
            std::int64_t lw = f_.lot_w, ld = f_.lot_d;
            if (v > 0) {  // P6-08c 10.11
                const std::uint64_t x = history::draw(lot_key, encode_i64(ps_.id), encode_i64(line_key),
                                                      static_cast<std::uint64_t>(ci), sigma == 4 ? 0U : 1U);
                const auto span = static_cast<std::uint64_t>(2 * v + 1);
                lw = std::max<std::int64_t>(4, f_.lot_w + static_cast<std::int64_t>(x % span) - v);
                ld = std::max<std::int64_t>(4, f_.lot_d + static_cast<std::int64_t>((x / span) % span) - v);
            }
            const std::int64_t ns = len / lw;
            if (ns == 0) {
                continue;
            }
            const auto f_at = [&](std::int64_t l) {
                return a + PlanVec{plan_rnd(ab.x * l * lw, len), plan_rnd(ab.y * l * lw, len)};
            };
            const PlanVec near = plan_off(e, d + sigma), far = plan_off(e + ld, d + sigma);
            int run = 0;  // raster owner of the current run (0: none)
            std::int64_t run_first = 0, run_len = 0;
            const auto flush = [&]() {
                for (std::int64_t l0 = run_first; l0 < run_first + run_len; l0 += run_max) {
                    const std::int64_t last = std::min(run_first + run_len, l0 + run_max) - 1;
                    LotRow row;
                    row.c = {f_at(l0) + near, f_at(last + 1) + near, f_at(last + 1) + far, f_at(l0) + far};
                    row.n = last - l0 + 1;
                    row.street = line;
                    row.below = below;
                    row.race = district_race(
                        PlanVec{plan_rnd(row.c[0].x + row.c[1].x, 2), plan_rnd(row.c[0].y + row.c[1].y, 2)});
                    lots_.push_back(row);
                }
                run = 0;
                run_len = 0;
            };
            for (std::int64_t l = 0; l < ns; ++l) {
                // Integration reading R-5: the tests are made on the row as it would be stored if it ended with
                // lot l (from the first lot of its row, F_rs, to F_{l+1}).
                const std::int64_t rs = run_len > 0 ? run_first + run_len / run_max * run_max : l;
                Plot lot;
                lot.c = {f_at(rs) + near, f_at(l + 1) + near, f_at(l + 1) + far, f_at(rs) + far};
                if (!lot_fits(lot, run, below, line_samples, width)) {
                    if (run_len > 0) {
                        flush();
                    }
                    continue;
                }
                if (run == 0) {
                    run = next_owner_++;
                    run_first = l;
                }
                mark_plot(lot, run);
                ++run_len;
            }
            if (run_len > 0) {
                flush();
            }
        }
    }
}

// --- 3: the counters ------------------------------------------------------------------------------

void Builder::reach_counts() {
    std::vector<PlanShape> shapes;
    shapes.reserve(out_.parts.size());
    for (const db::PlanPartRow& r : out_.parts) {
        PlanShape s;
        s.kind = static_cast<int>(r.kind);
        s.use = static_cast<int>(r.use);
        s.width = r.width;
        s.ref = r.ref;
        if (std::optional<std::vector<PlanVec>> pts = decode_plan_points(r.points)) {
            s.points = std::move(*pts);
        }
        if (s.kind == PART_PLOT) {
            s.below = !std::all_of(s.points.begin(), s.points.end(), [this](PlanVec v) { return built(v); });
        }
        shapes.push_back(std::move(s));
    }
    const std::vector<std::vector<PlanVec>> samples = reach_samples(shapes);
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const int u = shapes[i].use;
        // P6-08c 3: uses 24 to 30 join both counters; r4 (D7): to 32
        const bool lm = (u >= PLOT_SEAT && u <= PLOT_LIBRARY) || (u >= PLOT_SHRINE && u <= PLOT_GUILD_HALL);
        if (shapes[i].kind != PART_PLOT || !(lm || (u >= PLOT_MARKET && u <= PLOT_WAYSHRINE))) {
            continue;
        }
        const PlanReach reach = plot_reach(shapes, samples, i, c_, in_.tuning.front_m);
        out_.unreached += reach == PlanReach::none ? 1 : 0;
        out_.by_access += reach == PlanReach::access && lm ? 1 : 0;
    }
}

}  // namespace worldgen::derive::plans_detail
