// P6-08 10 to 13 (spec docs/specs/p6-08-settlement-plans.md): the raster of
// 2 m points, the square and the landmark plots, districts, quays and landing
// stages, the row values and the assembly of one plan's parts in seq order.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/geo/grid.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/db/schema.hpp"
#include "plans_internal.hpp"

namespace worldgen::derive::plans_detail {

namespace {

int sgn(std::int64_t a) noexcept {
    return a > 0 ? 1 : (a < 0 ? -1 : 0);
}

bool in_plot(const std::array<PlanVec, 4>& c, PlanVec p) noexcept {
    const int o = sgn(plan_cross(c[1] - c[0], c[2] - c[1]));
    for (std::size_t i = 0; i < 4; ++i) {
        const int s = sgn(plan_cross(c[(i + 1) % 4] - c[i], p - c[i]));
        if (s != 0 && s != o) {
            return false;
        }
    }
    return true;
}

bool in_force(std::int64_t origin, const std::optional<std::int64_t>& ended, std::int64_t y) noexcept {
    return origin <= y && (!ended || y < *ended);
}

std::int64_t cyc(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t d = plan_mod(a - b, 16);
    return std::min(d, 16 - d);
}

}  // namespace

// --- 10 ---------------------------------------------------------------------------------------------

std::size_t Builder::ri(std::int64_t i, std::int64_t j) const noexcept {
    return static_cast<std::size_t>((j + m2_) * side_ + (i + m2_));
}

bool Builder::free_at(std::size_t r) const noexcept {
    return r_inside_[r] != 0U && r_dry_[r] != 0U && r_reserved_[r] == 0U && r_mark_[r] == 0U && r_plot_[r] == 0;
}

void Builder::mark_disc(PlanVec q, std::int64_t w) {
    const PlanVec d = q - c_;
    const std::int64_t lo_i = std::max(-m2_, plan_div(d.x - w, 2) - 1), hi_i = std::min(m2_, plan_div(d.x + w, 2) + 1);
    const std::int64_t lo_j = std::max(-m2_, plan_div(d.y - w, 2) - 1), hi_j = std::min(m2_, plan_div(d.y + w, 2) + 1);
    for (std::int64_t j = lo_j; j <= hi_j; ++j) {
        for (std::int64_t i = lo_i; i <= hi_i; ++i) {
            const PlanVec p = c_ + PlanVec{2 * i, 2 * j};
            if (4 * plan_len2(p - q) <= w * w) {
                r_mark_[ri(i, j)] = 1U;
            }
        }
    }
}

bool Builder::reserved_cell_at(PlanVec p) const noexcept {
    const std::int64_t n = in_.n;
    const PlanVec m = o_ + p;
    const std::int64_t cx = plan_div(m.x, 16), cy = plan_div(m.y, 16);
    if (cx < 0 || cy < 0 || cx >= n || cy >= n) {
        return false;
    }
    const std::int64_t cell = cy * n + cx;
    if (cell == burial_cell_) {
        return true;
    }
    auto it = std::lower_bound(pre_.reserved.begin(), pre_.reserved.end(),
                               std::make_pair(cell, std::numeric_limits<std::int64_t>::min()));
    for (; it != pre_.reserved.end() && it->first == cell; ++it) {
        if (it->second != ps_.id) {
            return true;
        }
    }
    return false;
}

bool Builder::in_any_plot(PlanVec p) const noexcept {
    return std::any_of(plots_.begin(), plots_.end(), [p](const Plot& q) { return in_plot(q.c, p); }) ||
           std::any_of(towers_.begin(), towers_.end(), [p](const Tower& q) { return in_plot(q.plot.c, p); });
}

// 10 (1): the samples of streets_[first_street..] and bridges_[first_bridge..].
void Builder::mark_lines(std::size_t first_street, std::size_t first_bridge) {
    for (std::size_t i = first_street; i < streets_.size(); ++i) {
        for (const PlanVec q : sample_polyline(streets_[i].points).samples) {
            mark_disc(q, streets_[i].width);
        }
    }
    for (std::size_t i = first_bridge; i < bridges_.size(); ++i) {
        for (const PlanVec q : sample_polyline(bridges_[i].points).samples) {
            mark_disc(q, bridges_[i].width);
        }
    }
}

void Builder::raster() {
    m2_ = (*std::max_element(r_.begin(), r_.end()) + 8) / 2;
    side_ = 2 * m2_ + 1;
    const auto count = static_cast<std::size_t>(side_ * side_);
    r_inside_.assign(count, 0);
    r_dry_.assign(count, 0);
    r_reserved_.assign(count, 0);
    r_mark_.assign(count, 0);
    r_plot_.assign(count, 0);
    // The river channels of each cell the raster covers, gathered once per
    // cell: plan_river at a point is "some channel of its cell's 7 x 7
    // neighbourhood holds it", so the result is the same.
    const PlanVec lo = o_ + c_ + PlanVec{-2 * m2_, -2 * m2_};
    const std::int64_t cx0 = plan_div(lo.x, 16), cy0 = plan_div(lo.y, 16);
    const std::int64_t cw = plan_div(lo.x + 4 * m2_, 16) - cx0 + 1, chh = plan_div(lo.y + 4 * m2_, 16) - cy0 + 1;
    std::vector<std::vector<PlanChannel>> chans(static_cast<std::size_t>(cw * chh));
    for (std::int64_t yy = 0; yy < chh; ++yy) {
        for (std::int64_t xx = 0; xx < cw; ++xx) {
            plan_river_channels(in_.ground, cx0 + xx, cy0 + yy, chans[static_cast<std::size_t>(yy * cw + xx)]);
        }
    }
    std::int64_t rmax2 = 0;
    for (const PlanVec v : v_) {
        rmax2 = std::max(rmax2, plan_len2(v - c_));
    }
    for (std::int64_t j = -m2_; j <= m2_; ++j) {
        for (std::int64_t i = -m2_; i <= m2_; ++i) {
            const std::size_t r = ri(i, j);
            const PlanVec p = c_ + PlanVec{2 * i, 2 * j};
            // Every triangle of the star lies within max |V_k - C| of C.
            r_inside_[r] = (4 * (i * i + j * j) <= rmax2 && inside(p)) ? 1U : 0U;
            const PlanVec q = o_ + p;
            bool wet_p = open_water(p);
            if (!wet_p) {
                const std::size_t nc = static_cast<std::size_t>((plan_div(q.y, 16) - cy0) * cw + (plan_div(q.x, 16) - cx0));
                for (const PlanChannel& ch : chans[nc]) {
                    if (plan_on_channel(ch, q.x, q.y)) {
                        wet_p = true;
                        break;
                    }
                }
            }
            r_dry_[r] = wet_p ? 0U : 1U;
            r_reserved_[r] = reserved_cell_at(p) ? 1U : 0U;
        }
    }
    mark_lines(0, 0);
    for (const Line& s : walls_) {
        for (const PlanVec q : sample_polyline(s.points).samples) {
            mark_disc(q, in_.tuning.wall_m);
        }
    }
}

void Builder::mark_plot(const Plot& p, int owner) {
    (void)plot_points_all(p, [this, owner](std::size_t r, PlanVec) {
        r_plot_[r] = owner;
        return true;
    });
}

void Builder::unmark_plot(int owner) {
    for (int& v : r_plot_) {
        if (v == owner) {
            v = 0;
        }
    }
}

// --- 11 --------------------------------------------------------------------------------------------

Plot Builder::square_plot(PlanVec centre, std::int64_t side, int axis) {
    const std::int64_t hh = side / 2;
    const PlanVec a = plan_off(hh, axis), b = plan_off(hh, axis + 4);
    Plot p;
    p.c = {centre + a + b, centre + a - b, centre - a - b, centre - a + b};
    p.centre = centre;
    p.axis = axis;
    p.side = side;
    return p;
}

bool Builder::square_fits(const Plot& p) const {
    for (const PlanVec v : p.c) {
        if (!built(v)) {
            return false;
        }
    }
    return plot_points_all(p, [this](std::size_t r, PlanVec q) {
               return built(q) && r_dry_[r] != 0U && r_reserved_[r] == 0U && r_plot_[r] == 0;
           }) &&
           (!frontage_ || dry_1m(p.c));  // R-3 (L-B6)
}

void Builder::square() {
    if (sq_ == 0) {
        return;
    }
    for (const std::int64_t side : {sq_, sq_ * 3 / 4 / 2 * 2, sq_ / 2 / 2 * 2}) {
        if (side < 6) {
            continue;
        }
        Plot p = square_plot(c_, side, k0_);
        if (square_fits(p)) {
            commit_plot(p, PLOT_SQUARE, 0, ps_.founder_race, std::nullopt, std::nullopt);
            return;
        }
    }
}

bool Builder::place_slot(int use, std::int64_t a, std::int64_t ref, std::int64_t race,
                         std::span<const std::int64_t> rhos) {
    for (const std::int64_t side : {a, a * 3 / 4 / 2 * 2, a / 2 / 2 * 2}) {
        if (side < 6) {
            continue;
        }
        bool found = false;
        std::array<std::int64_t, 4> best_key{};
        Plot best;
        for (const std::int64_t rho : rhos) {
            for (int k = 0; k < 16; ++k) {
                const PlanVec s = c_ + plan_off(r_[static_cast<std::size_t>(k)] * rho / 1000, k);
                Plot p = square_plot(s, side, k);
                bool corners = true;
                for (const PlanVec v : p.c) {
                    corners = corners && (f_.above == 1000 ? built(v) : inside(v));
                }
                if (!corners || !plot_points_all(p, [this](std::size_t r, PlanVec) { return free_at(r); })) {
                    continue;
                }
                std::int64_t gate_d = 8;  // entry gates only (11.2)
                for (const Gate& g : gates_) {
                    if (!g.field) {
                        gate_d = std::min(gate_d, cyc(k, g.ray));
                    }
                }
                std::array<std::int64_t, 4> key{};
                switch (use) {
                    case PLOT_SEAT: key = {-h(s), rho, k, 0}; break;
                    case PLOT_TEMPLE: key = {plan_len2(s - c_), k, 0, 0}; break;
                    case PLOT_GUILD: key = {gate_d, plan_len2(s - c_), k, 0}; break;
                    case PLOT_ORDER: key = {gate_d, -rho, k, 0}; break;
                    case PLOT_LIBRARY:
                    case PLOT_BURIAL: key = {-rho, k, 0, 0}; break;
                    default: key = ray_key(use, s, rho, k); break;  // P6-08c 10.7.2 and 10.7.4
                }
                if (use == PLOT_SEAT && in_.tuning.seat_near_permille > 0) {  // 10.7.3
                    key = {band(s, false), -h(s), rho, k};
                }
                if (!found || key < best_key) {
                    found = true;
                    best_key = key;
                    best = p;
                }
            }
        }
        if (found) {
            // P6-08b 5.4 with frontage 0 (integration R-10): a below plot of a tunnel kit gets its tunnel at
            // placement when one is found; the placement does not depend on it
            best.below = !std::all_of(best.c.begin(), best.c.end(), [this](PlanVec v) { return built(v); });
            std::optional<Line> tunnel = below_kit_ && best.below ? find_tunnel(best) : std::nullopt;
            commit_plot(best, use, ref, race, std::nullopt, std::move(tunnel));
            return true;
        }
    }
    return false;
}

// 11.2 stage 3: the seat at the square's slot, by the square test of 11.1.
bool Builder::place_at_square(std::int64_t a, std::int64_t ref, std::int64_t race) {
    for (const std::int64_t side : {a, a * 3 / 4 / 2 * 2, a / 2 / 2 * 2}) {
        if (side < 6) {
            continue;
        }
        Plot p = square_plot(c_, side, k0_);
        if (square_fits(p)) {
            p.use = PLOT_SEAT;
            p.ref = ref;
            p.race = race;
            p.owner = next_owner_++;
            mark_plot(p, p.owner);
            plots_.push_back(p);
            return true;
        }
    }
    return false;
}

void Builder::landmarks() {
    const PlansTuning& t = in_.tuning;
    const std::int64_t y = ps_.year;
    const std::array<std::int64_t, 3> slots = t.slot;
    static constexpr std::array<std::int64_t, 17> WIDE = {100, 150, 200, 250, 300, 350, 400, 450, 500,
                                                          550, 600, 650, 700, 750, 800, 850, 900};
    const bool wide = t.landmark_search == 1;
    const auto place = [&](int use, std::int64_t side, std::int64_t ref, std::int64_t race) {
        return place_slot(use, side, ref, race, slots) || (wide && place_slot(use, side, ref, race, WIDE));
    };
    // 16: the burial ground
    if (burial_tomb_ != 0) {
        const auto d = std::lower_bound(in_.derived_sites.begin(), in_.derived_sites.end(), burial_tomb_,
                                        [](const db::DerivedSiteRow& r, std::int64_t v) { return r.id < v; });
        const PlanVec centre = PlanVec{16 * d->x + 8, 16 * d->y + 8} - o_;
        if (d->origin_year <= y && inside(centre)) {
            Plot p = square_plot(centre, 16, 0);
            p.use = PLOT_BURIAL;
            p.ref = burial_tomb_;
            p.race = ps_.founder_race;
            p.owner = next_owner_++;
            mark_plot(p, p.owner);
            plots_.push_back(p);
        }
    }
    // 11: the seat (R-15: the smallest-id civilization)
    std::int64_t seat_civ = 0;
    for (const db::CivilizationRow& c : in_.civilizations) {  // ascending id
        if (c.capital == ps_.id && (!ps_.standing || (!c.ended_year && c.id == ps_.owner))) {
            seat_civ = c.id;
            break;
        }
    }
    const auto kind = static_cast<std::size_t>(ps_.kind - 1);
    if (seat_civ != 0 && !place(PLOT_SEAT, t.seat[kind], seat_civ, ps_.owner_race)) {
        bool placed = false;
        if (square_owner_ != 0) {
            // stage 3: the square is removed first and stays removed if the seat fails
            unmark_plot(square_owner_);
            plots_.erase(std::remove_if(plots_.begin(), plots_.end(),
                                        [this](const Plot& p) { return p.owner == square_owner_; }),
                         plots_.end());
            square_owner_ = 0;
            placed = place_at_square(t.seat[kind], seat_civ, ps_.owner_race);
        } else if (wide) {
            placed = place_at_square(t.seat[kind], seat_civ, ps_.owner_race);
        }
        out_.unplaced += placed ? 0 : 1;
    }
    // 12 to 15: temples, guild houses, order houses, libraries
    const std::array<std::pair<int, int>, 4> kinds{{{6, PLOT_TEMPLE}, {8, PLOT_GUILD}, {9, PLOT_ORDER}, {4, PLOT_LIBRARY}}};
    const std::array<std::int64_t, 4> sides{t.temple_m, t.guild_m, t.order_m, t.library_m};
    for (std::size_t q = 0; q < kinds.size(); ++q) {
        for (const db::SiteRow& s : in_.sites) {
            if (s.kind != kinds[q].first || s.settlement != ps_.id || !in_force(s.origin_year, s.ended_year, y)) {
                continue;
            }
            if (!place(kinds[q].second, sides[q], s.id, ps_.owner_race)) {
                ++out_.unplaced;
            }
        }
    }
    // P6-08c 10.7.2 and 10.7.4 (frontage 0: P6-08 11.2's stages 1 and 2)
    for (const ExtraLandmark& e : extra_landmarks(seat_civ)) {
        key_kg_ = e.kg;
        key_g_ = e.g;
        key_km_ = e.km;
        if (!place(e.use, e.side, e.ref, e.race)) {
            ++out_.unplaced;
        }
    }
    great_and_gov();  // r4 10.7.4, 10.7.5
}

// --- 9.4 lanes (L-P6) --------------------------------------------------------------------------------

bool Builder::plot_clear(PlanVec q, std::int64_t w) const noexcept {
    const PlanVec d = q - c_;
    const std::int64_t lo_i = std::max(-m2_, plan_div(d.x - w, 2) - 1), hi_i = std::min(m2_, plan_div(d.x + w, 2) + 1);
    const std::int64_t lo_j = std::max(-m2_, plan_div(d.y - w, 2) - 1), hi_j = std::min(m2_, plan_div(d.y + w, 2) + 1);
    for (std::int64_t j = lo_j; j <= hi_j; ++j) {
        for (std::int64_t i = lo_i; i <= hi_i; ++i) {
            if (r_plot_[ri(i, j)] != 0 && 4 * plan_len2(c_ + PlanVec{2 * i, 2 * j} - q) <= w * w) {
                return false;
            }
        }
    }
    return true;
}

namespace {

// The samples of the laid streets in buckets of 16 m about the centre, for
// the meet test of 9.4 (a boolean "any", so the bucket order is immaterial).
class LaidSamples {
public:
    explicit LaidSamples(std::int64_t half) : half_(plan_div(half, 16) + 1), side_(2 * half_ + 1) {
        buckets_.resize(static_cast<std::size_t>(side_ * side_));
    }
    void add(PlanVec rel, std::int64_t w) {
        const std::int64_t bx = plan_div(rel.x, 16) + half_, by = plan_div(rel.y, 16) + half_;
        if (bx < 0 || by < 0 || bx >= side_ || by >= side_) {
            return;  // too far from every built point to meet a lane
        }
        buckets_[static_cast<std::size_t>(by * side_ + bx)].push_back({rel, w});
    }
    [[nodiscard]] bool meets(PlanVec rel) const {
        const std::int64_t bx = plan_div(rel.x, 16) + half_, by = plan_div(rel.y, 16) + half_;
        for (std::int64_t y = by - 1; y <= by + 1; ++y) {
            for (std::int64_t x = bx - 1; x <= bx + 1; ++x) {
                if (x < 0 || y < 0 || x >= side_ || y >= side_) {
                    continue;
                }
                for (const auto& [p, w] : buckets_[static_cast<std::size_t>(y * side_ + x)]) {
                    if (4 * plan_len2(rel - p) <= (w + 3) * (w + 3)) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

private:
    std::int64_t half_, side_;
    std::vector<std::vector<std::pair<PlanVec, std::int64_t>>> buckets_;
};

}  // namespace

void Builder::lanes() {
    const std::int64_t n = f_.lanes;
    if (n <= 0) {
        return;
    }
    const PlansTuning& t = in_.tuning;
    const std::int64_t w = std::max<std::int64_t>(2, f_.street - 2);
    const std::int64_t step = t.step_m;
    const bool warren = f_.ring == 0;
    LaidSamples laid(*std::max_element(r_.begin(), r_.end()) + 32);
    const auto lay = [&laid, this](const Line& l) {
        for (const PlanVec q : sample_polyline(l.points).samples) {
            laid.add(q - c_, l.width);
        }
    };
    for (const Line& l : streets_) {
        if (l.use != STREET_LINK) {  // P6-08c r5 10.16.4: the link is not a laid street for lanes
            lay(l);
        }
    }
    const auto meets = [&laid, this](PlanVec q) { return laid.meets(q - c_); };
    const auto clear_seg = [this, w](PlanVec a, PlanVec b) {
        const std::vector<PlanVec> seg{a, b};
        const Sampled sm = sample_polyline(seg);
        return std::all_of(sm.samples.begin(), sm.samples.end(),
                           [this, w](PlanVec q) { return built(q) && !wet(q) && plot_clear(q, w); });
    };
    for (std::int64_t i = 0; i < 16; ++i) {
        const int k = static_cast<int>(plan_mod(k0_ + i, 16));
        const auto ku = static_cast<std::size_t>(k);
        if (i % n != 0 || b_[ku] <= 0 ||
            std::any_of(gates_.begin(), gates_.end(), [k](const Gate& g) { return g.ray == k; })) {
            continue;
        }
        const std::int64_t r0 = plan_div(b_[ku] - t.wall_m - w, 2) * 2;
        if (r0 <= 0) {
            continue;
        }
        const PlanVec p0 = c_ + plan_off(r0, k);
        if (!built(p0) || wet(p0) || !plot_clear(p0, w) || meets(p0) || (warren && in_core(p0))) {
            continue;
        }
        std::vector<PlanVec> pts{p0};
        PlanVec p = p0;
        std::int64_t d = k + 8;
        bool joined = false;
        std::optional<PlanVec> end;
        for (std::int64_t it = 0; it < ps_.rcap / 4 + 8; ++it) {
            PlanVec e{};
            std::int64_t kd = d;
            if (t.straight_m > 0 && plan_len2(c_ - p) <= t.straight_m * t.straight_m && clear_seg(p, c_)) {
                e = c_;
            } else {
                const int ks = plan_bearing(c_ - p);
                const std::array<int, 3> cand{ks, ks - 1, ks + 1};
                const int count = f_.weave == 1 ? 3 : 1;
                const std::int64_t limit = plan_len2(c_ - p) - step * step / 4;
                const std::int64_t hp = h(p);
                bool found = false;
                std::int64_t best_key = 0;
                for (int c = 0; c < count; ++c) {
                    const int kc = cand[static_cast<std::size_t>(c)];
                    const PlanVec q = p + plan_off(step, kc);
                    if (plan_len2(c_ - q) > limit || !clear_seg(p, q)) {
                        continue;
                    }
                    const std::int64_t dh = h(q) - hp;
                    const std::int64_t key = (dh < 0 ? -dh : dh) + t.turn_mm * cyc(kc, d);
                    if (!found || key < best_key) {
                        found = true;
                        best_key = key;
                        e = q;
                        kd = kc;
                    }
                }
                if (!found) {
                    break;
                }
            }
            const std::vector<PlanVec> seg{p, e};
            const Sampled sm = sample_polyline(seg);
            // One pass in sample order (test notes' reading of 9.4, integration notes R-i1): the first
            // sample that meets a laid street ends the lane joined; else, for a warren, the first sample
            // inside the core ends it blind.
            for (std::size_t q = 1; q < sm.samples.size(); ++q) {
                if (meets(sm.samples[q])) {
                    end = sm.samples[q];
                    joined = true;
                    break;
                }
                if (warren && in_core(sm.samples[q])) {
                    end = sm.samples[q];
                    break;
                }
            }
            if (end) {
                break;
            }
            p = e;
            d = kd;
            pts.push_back(e);
            if (e == c_) {
                break;
            }
        }
        if (end) {
            // P6-09a (L-A28): a lane is dry (P6-08 9.3). The closing piece (p, end) ends on a sample of the
            // tested step (p, e), and a reader samples the stored piece, whose samples can round onto other
            // metres. When one of them is river, the lane ends at its last point p and has not joined.
            const std::vector<PlanVec> closing{p, *end};
            const Sampled cs = sample_polyline(closing);
            if (std::any_of(cs.samples.begin(), cs.samples.end(), [this](PlanVec q) { return river(q); })) {
                joined = false;
            } else {
                pts.push_back(*end);
            }
        }
        if (plan_len2(pts.back() - p0) < (2 * step) * (2 * step)) {
            ++out_.lanes_short;
            continue;
        }
        if (!(joined || warren)) {
            ++out_.lanes_blind;
            continue;
        }
        ++out_.lanes_kept;
        lane_rays_.push_back(k);  // P6-08c 10.3: a spoke
        streets_.push_back(Line{std::move(pts), STREET_LANE, w, 0, ps_.founder_race});
        lay(streets_.back());
        mark_lines(streets_.size() - 1, bridges_.size());
    }
}

// --- 12 --------------------------------------------------------------------------------------------

void Builder::districts() {
    const std::int64_t n = in_.tuning.sectors[static_cast<std::size_t>(ps_.kind - 1)];
    const auto kit_home = [this](std::int64_t race) {
        const auto it = std::lower_bound(in_.kits.begin(), in_.kits.end(), race,
                                         [](const PlanKit& k, std::int64_t v) { return k.race < v; });
        return it != in_.kits.end() && it->race == race ? it->home_use : f_.home_use;
    };
    if (n == 0) {
        add_part(PART_DISTRICT, static_cast<int>(f_.home_use), ps_.founder_race, 0, 0, v_);
        return;
    }
    const std::array<PlanVec, 16>& core = k_;
    add_part(PART_DISTRICT, ps_.kind == 5 ? DISTRICT_KEEP : DISTRICT_OLD_TOWN, ps_.founder_race, 0, 0, core);
    sector_races();  // races of the sectors (largest remainder)
    const std::int64_t w = 16 / n;
    for (std::int64_t j = 0; j < n; ++j) {
        const std::int64_t a = k0_ + j * w;
        std::vector<PlanVec> poly;
        for (std::int64_t k = a; k <= a + w; ++k) {
            poly.push_back(v_[plan_dir(k)]);
        }
        for (std::int64_t k = a + w; k >= a; --k) {
            poly.push_back(core[plan_dir(k)]);
        }
        const std::int64_t race = sector_race_[static_cast<std::size_t>(j)];
        bool craft = false;
        for (const Gate& g : gates_) {
            craft = craft || (!g.field && plan_mod(g.ray - a, 16) < w);
        }
        add_part(PART_DISTRICT, craft ? DISTRICT_CRAFT : static_cast<int>(kit_home(race)), race, 0, 0, poly);
    }
}

// --- 13 --------------------------------------------------------------------------------------------

void Builder::quays_and_landings() {
    const std::int64_t n = in_.n;
    std::vector<std::pair<std::int64_t, PlanVec>> harbours;
    for (const Gate& g : gates_) {
        harbours.insert(harbours.end(), g.harbours.begin(), g.harbours.end());
    }
    std::stable_sort(harbours.begin(), harbours.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    {
        for (const auto& [site, q] : harbours) {
            const PlanVec qm = q + o_;
            const std::int64_t cx = plan_div(qm.x, 16), cy = plan_div(qm.y, 16);
            for (std::size_t d = 0; d < 8; ++d) {
                const std::int64_t x = cx + geo::D8_DX[d], yy = cy + geo::D8_DY[d];
                if (x < 0 || yy < 0 || x >= n || yy >= n || in_.ground.water[static_cast<std::size_t>(yy * n + x)] != 3U) {
                    continue;
                }
                const std::vector<PlanVec> pts{q, q + PlanVec{8 * geo::D8_DX[d], 8 * geo::D8_DY[d]}};
                add_part(PART_QUAY, 0, ps_.owner_race, 0, site, pts);
                break;
            }
        }
    }
    const std::int64_t reach = *std::max_element(r_.begin(), r_.end()) + in_.tuning.reach_m;
    for (const PlanRoad& r : in_.roads) {
        if ((r.from_settlement != ps_.id && r.to_settlement != ps_.id) || r.trace != 4 || !r.ferry ||
            !in_force(r.built_year, r.ended_year, ps_.year)) {
            continue;
        }
        const bool from = r.from_settlement == ps_.id;
        const std::int64_t l = from ? (*r.ferry)[0] : (*r.ferry)[3];
        const std::int64_t wcell = from ? (*r.ferry)[1] : (*r.ferry)[2];
        const PlanVec lc{16 * (l % n) + 8, 16 * (l / n) + 8};
        if (plan_len2(lc - (o_ + c_)) > reach * reach) {
            continue;
        }
        const PlanVec dw{wcell % n - l % n, wcell / n - l / n};
        const std::vector<PlanVec> pts{lc - o_, lc - o_ + PlanVec{8 * dw.x, 8 * dw.y}};
        add_part(PART_LANDING, 0, ps_.owner_race, 0, r.id, pts);
    }
}

// --- 13: the row and the assembly ------------------------------------------------------------------

void Builder::add_part(int kind, int use, std::int64_t race, std::int64_t width, std::int64_t ref,
                       std::span<const PlanVec> pts) {
    if (pts.empty()) {
        return;
    }
    if (kind == PART_DISTRICT || kind == PART_FOOTPRINT || kind == PART_SURFACE) {
        if (std::all_of(pts.begin(), pts.end(), [&pts](PlanVec p) { return p == pts[0]; })) {
            return;  // a polygon whose points are all equal is not stored
        }
    }
    db::PlanPartRow row;
    row.plan = ps_.plan;
    row.seq = static_cast<std::int64_t>(out_.parts.size()) + 1;
    row.kind = kind;
    row.use = use;
    row.race = race;
    row.width = (kind >= PART_WALL && kind <= PART_BRIDGE) || kind == PART_TUNNEL || kind == PART_TRUNK ||
                        kind == PART_LOT_ROW  // r4 10.15: width 1 a shop row
                    ? width
                    : 0;
    row.ref = ref;
    row.points = encode_plan_points(pts);
    out_.parts.push_back(std::move(row));
}

void Builder::row_values() {
    db::SitePlanRow& r = out_.row;
    const PlansTuning& t = in_.tuning;
    r.id = ps_.plan;
    r.owner_type = PLAN_OWNER_SETTLEMENT;
    r.owner_id = ps_.id;
    r.kit = ps_.founder_race;
    r.owner_kit = ps_.owner_race;
    r.year = ps_.year;
    r.anchor_x = ps_.x;
    r.anchor_y = ps_.y;
    r.unit = PLAN_UNIT_MM;
    r.cx = c_.x;
    r.cy = c_.y;
    r.radius = ps_.r;
    r.axis = k0_;
    r.walled = ps_.walled ? 1 : 0;
    std::int64_t decay = 0, ruin = 0;
    for (const db::SettlementRow& s : in_.settlements) {
        if (s.id != ps_.id) {
            continue;
        }
        if (s.ruined_year) {
            const std::int64_t age = in_.end_year - *s.ruined_year;
            decay = 1;
            for (const std::int64_t y : t.decay_years) {
                decay += y <= age ? 1 : 0;
            }
            ruin = s.ending;
        }
        break;
    }
    r.decay = decay;
    r.ruin = ruin;
    const std::int64_t at = ps_.y * in_.n + ps_.x;
    const std::uint16_t d = at >= 0 && static_cast<std::size_t>(at) < in_.rock_layer.size()
                                ? in_.rock_layer[static_cast<std::size_t>(at)]
                                : 0;
    r.stone = d >= 1 && d <= in_.rock_type.size() ? in_.rock_type[d - 1U] : 0;
    const std::int64_t inner = decay == 0 ? 1000 : t.decay_inner[static_cast<std::size_t>(decay - 1)];
    const std::int64_t outer = decay == 0 ? 1000 : t.decay_outer[static_cast<std::size_t>(decay - 1)];
    r.clear_inner = w_kit_.clear * inner / 1000;
    r.clear_outer = w_kit_.thin * outer / 1000;
    const std::uint64_t u = history::draw(stream_key(in_.seed, streams::derive_plans_layout), 0, encode_i64(ps_.id), 0, 0);
    r.layout_seed = u < (std::uint64_t{1} << 63U) ? static_cast<std::int64_t>(u) : -static_cast<std::int64_t>(~u) - 1;
    // P6-08c 11: the veil of the owner kit while the plan stands at E
    r.veil = !out_.empty && decay == 0 && w_kit_.veil_m > 0 ? w_kit_.veil_m : 0;
    r.veil_welcome = r.veil > 0 ? std::max(r.veil, w_kit_.veil_welcome_m) : 0;
    r.form = out_.empty ? FORM_NONE : form_;  // r4 10.2 (d)
    r.sliver = out_.empty ? SLIVER_NONE : out_.sliver;  // r5 10.16.6
}

PlanResult Builder::build() {
    frontage_ = in_.tuning.frontage == 1;
    below_kit_ = f_.above < 1000 && f_.tunnel > 0;
    has_centre_ = find_centre();
    if (has_centre_) {
        entries();
        rays();
    }
    bool empty = !has_centre_ || std::all_of(r_.begin(), r_.end(), [](std::int64_t r) { return r == 0; });
    if (!empty) {
        recentre();  // P6-08b 4.1
        empty = std::all_of(r_.begin(), r_.end(), [](std::int64_t r) { return r == 0; });
    }
    if (empty) {
        out_.empty = true;
        out_.spike_emptied =
            has_centre_ && std::any_of(wk_.begin(), wk_.end(), [](std::int64_t r) { return r > 0; });
        if (!has_centre_) {
            c_ = PlanVec{};
        }
        row_values();
        return std::move(out_);
    }
    // P6-08c 10.0: the order within a plan
    needle_cap();         // 2
    sliver_ladder();      // 2: r5 10.16
    build_ring();         // 3: with the court (10.2 a) and gate-only (10.2 b)
    field_gates();
    walls();
    streets();            // 4: with L-streets (10.6)
    bridges_from(0);
    raster();             // 5
    index_streets();
    towers();             // 10.5
    square();             // 6
    floor_square(false);  // P6-08b 6.1 with 10.2 (c)
    if (frontage_) {
        landmarks_b();    // 7: P6-08b 5.2 to 5.5, 10.7
    } else {
        landmarks();
    }
    civic();              // 8: P6-08b 6.2
    guild_halls();        // r4 10.14
    {                     // 9
        const std::size_t first_bridge = bridges_.size();
        grid();
        bridges_from(grid_first_);
        mark_lines(grid_first_, first_bridge);
        for (std::size_t i = grid_first_; i < streets_.size(); ++i) {
            index_line(streets_[i]);
        }
    }
    lanes();
    for (std::size_t i = grid_first_; i < streets_.size(); ++i) {
        if (streets_[i].use == STREET_LANE) {
            index_line(streets_[i]);
        }
    }
    arcs();               // 10.3
    galleries();          // 10: 10.10.1
    sector_races();
    lots();               // 11: P6-08b 7 with 10.11
    for (std::size_t g = 0; g < galleries_.size(); ++g) {  // 10.10.2
        lay_rows(galleries_[g].points, galleries_[g].width, 4096 + static_cast<std::int64_t>(g), true, g);
    }
    trunk_rings();        // 12: 10.4
    floors_with_room();   // 13: 10.12 with lead ruling L-C16 (the governing building first)
    shop_rows();          // r4 10.15
    loops();              // 14: 10.8
    terraces();           // 10.1
    // P6-08b 5.1: bridges from the final street pieces (their raster marks
    // were made from the streets of 9.1 to 9.3 and the grid, as before).
    bridges_.clear();
    bridges_from(0);
    // assembly in seq order (13, P6-08b 14, P6-08c 14)
    std::vector<std::int64_t> plot_seq;  // by plot index
    const auto seq_of_owner = [this, &plot_seq](std::int64_t owner) {
        for (std::size_t i = 0; i < plots_.size(); ++i) {
            if (plots_[i].owner == owner) {
                return plot_seq[i];
            }
        }
        throw FatalError("plans: part of a removed plot");  // P6-08c 17 (A4)
    };
    add_part(PART_FOOTPRINT, 0, ps_.founder_race, 0, 0, v_);
    if (f_.above < 1000) {
        std::array<PlanVec, 16> s{};
        for (std::size_t k = 0; k < 16; ++k) {
            // P6-08c 10.2: the court a_s; a gate-only plan's surface is its build ring
            s[k] = gate_only_ ? w_[k] : c_ + plan_off(r_[k] * above_ / 1000 / 2 * 2, static_cast<std::int64_t>(k));
        }
        add_part(PART_SURFACE, 0, ps_.founder_race, 0, 0, s);
    }
    const std::int64_t first_wall = static_cast<std::int64_t>(out_.parts.size()) + 1;
    for (const Line& l : walls_) {
        add_part(PART_WALL, l.use, l.race, l.width, 0, l.points);
    }
    const std::int64_t first_gate = static_cast<std::int64_t>(out_.parts.size()) + 1;
    gates();
    const std::int64_t first_street = static_cast<std::int64_t>(out_.parts.size()) + 1;
    {
        const std::int64_t next = first_street + static_cast<std::int64_t>(streets_.size()) +
                                  static_cast<std::int64_t>(access_.size()) + static_cast<std::int64_t>(bridges_.size());
        for (std::size_t i = 0; i < plots_.size(); ++i) {
            plot_seq.push_back(next + static_cast<std::int64_t>(i));
        }
    }
    for (const Line& l : streets_) {
        add_part(PART_STREET, l.use, l.race, l.width, l.ref, l.points);
    }
    for (const Line& l : access_) {
        add_part(PART_STREET, l.use, l.race, l.width, seq_of_owner(l.ref), l.points);
    }
    for (const Line& l : bridges_) {
        if (!plan_use_valid(PART_BRIDGE, static_cast<int>(l.use))) {  // P6-09a (L-A28): lanes and arcs are dry
            throw FatalError("plans: a bridge on a dry street in plan " + db::format_i64(ps_.plan));
        }
        add_part(PART_BRIDGE, l.use, l.race, l.width, first_street + l.ref, l.points);
    }
    if (!plots_.empty() && static_cast<std::int64_t>(out_.parts.size()) + 1 != plot_seq.front()) {
        throw FatalError("plans: plot seq out of step in plan " + db::format_i64(ps_.plan));
    }
    for (const Plot& p : plots_) {
        add_part(PART_PLOT, p.use, p.race, 0, p.ref, p.c);
    }
    districts();
    quays_and_landings();
    for (const Line& l : tunnels_) {
        add_part(PART_TUNNEL, l.use, l.race, l.width, seq_of_owner(l.ref), l.points);
    }
    for (const Line& l : loops_) {
        add_part(PART_TUNNEL, l.use, l.race, l.width, seq_of_owner(l.ref), l.points);
    }
    const std::int64_t first_gallery = static_cast<std::int64_t>(out_.parts.size()) + 1;
    for (const Line& l : galleries_) {
        add_part(PART_TUNNEL, l.use, l.race, l.width, 0, l.points);
    }
    for (const LotRow& r : lots_) {
        const std::int64_t ref = (r.below ? first_gallery : first_street) + static_cast<std::int64_t>(r.street);
        add_part(PART_LOT_ROW, static_cast<int>(r.n), r.race, r.shop ? 1 : 0, ref, r.c);  // r4: width 1 a shop row
    }
    for (const auto& [j, pts] : terraces_) {
        add_part(PART_TERRACE, 1, ps_.founder_race, 0, j, pts);
    }
    for (const TrunkRing& t : trunks_) {
        add_part(PART_TRUNK, static_cast<int>(t.j), ps_.founder_race, f_.trunk_m, 0, t.points);
    }
    for (const Tower& t : towers_) {
        const std::int64_t ref = (t.use == TOWER_GATE ? first_gate : first_wall) + static_cast<std::int64_t>(t.ref);
        add_part(PART_TOWER, t.use, ps_.owner_race, 0, ref, t.plot.c);
    }
    reach_counts();
    row_values();
    return std::move(out_);
}

}  // namespace worldgen::derive::plans_detail

namespace worldgen::derive {

PlanResult plan_for(const PlanInputs& in, const PlanPrepass& pre, std::size_t k) {
    plans_detail::Builder b(in, pre, k);
    return b.build();
}

}  // namespace worldgen::derive
