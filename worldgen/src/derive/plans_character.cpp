// P6-08c (spec docs/specs/p6-08b-richer-race-kits.md r3, Part 2): kit
// character. Wall towers (10.5), the extended landmark list (10.7.2) and the
// great building's test (10.7.4), warren arcs (10.3), galleries (10.10.1),
// faerie trunk rings (10.4), the dwelling floor (10.12), warren loops (10.8)
// and elven terraces (10.1).
//
// Determinism: integers only, floor division and rounding through plan_div
// and plan_rnd; every choice is a scan in a fixed order or a sort on a key
// that ends in an index; the only draws are the keyed draws of stream 171
// (trunk keep) here and stream 172 (lot sizes) in plans_access.cpp.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/history/draw.hpp"
#include "plans_internal.hpp"

namespace worldgen::derive::plans_detail {

namespace {

constexpr std::int64_t FACTION_TYPE = 7;
constexpr std::int64_t SETTLEMENT_TYPE = 4;

bool in_force(std::int64_t origin, const std::optional<std::int64_t>& ended, std::int64_t y) noexcept {
    return origin <= y && (!ended || y < *ended);
}

template <class Row>
const Row* find_id(std::span<const Row> rows, std::int64_t id) {
    const auto it =
        std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t v) { return r.id < v; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

std::array<PlanVec, 4> mids_of(const Plot& p) {
    std::array<PlanVec, 4> m{};
    for (std::size_t j = 0; j < 4; ++j) {
        m[j] = PlanVec{plan_rnd(p.c[j].x + p.c[(j + 1) % 4].x, 2), plan_rnd(p.c[j].y + p.c[(j + 1) % 4].y, 2)};
    }
    return m;
}

}  // namespace

// --- 10.5: wall towers ----------------------------------------------------------------------------

bool Builder::try_tower(Plot p, int use, std::size_t ref, int own_gate) {
    // r4 (lead ruling L-C1): the tower is centred on its wall vertex and may project past the footprint; every
    // integer metre point of the closed tower is inside the map and dry. The raster tests below see only the
    // tower's raster points that lie on the plan's raster (plot_points_all clamps to it).
    std::int64_t lx = p.c[0].x, hx = lx, ly = p.c[0].y, hy = ly;
    for (const PlanVec v : p.c) {
        lx = std::min(lx, v.x);
        hx = std::max(hx, v.x);
        ly = std::min(ly, v.y);
        hy = std::max(hy, v.y);
    }
    for (std::int64_t y = ly; y <= hy; ++y) {
        for (std::int64_t x = lx; x <= hx; ++x) {
            if (plan_in_quad(p.c, PlanVec{x, y}) && !in_map(PlanVec{x, y})) {
                return false;
            }
        }
    }
    if (!dry_1m(p.c) || !street_clear(p.c)) {
        return false;
    }
    if (!plot_points_all(p, [this](std::size_t r, PlanVec) { return r_reserved_[r] == 0U && r_plot_[r] == 0; })) {
        return false;
    }
    const std::int64_t tm = w_kit_.tower_m;
    for (std::size_t gi = 0; gi < gates_.size(); ++gi) {
        if (static_cast<int>(gi) == own_gate) {
            continue;
        }
        const Gate& g = gates_[gi];
        const std::int64_t half = main_width(g.cls) / 2 + 1;
        const PlanVec gk = w_[static_cast<std::size_t>(g.ray)];
        if (plan_within(p.centre, gk - plan_off(half, g.ray + 4), gk + plan_off(half, g.ray + 4), 2 * tm)) {
            return false;
        }
    }
    p.use = use;
    p.owner = next_owner_++;
    mark_plot(p, p.owner);
    towers_.push_back(Tower{p, use, ref});
    return true;
}

void Builder::towers() {
    const std::int64_t n = w_kit_.tower_every;
    if (n <= 0 || walls_.empty()) {
        return;
    }
    const std::int64_t tm = w_kit_.tower_m;
    std::vector<std::vector<PlanVec>> wall_samples;
    for (const Line& l : walls_) {
        wall_samples.push_back(sample_polyline(l.points).samples);
    }
    // gate towers: gates by ray, + then -
    for (std::size_t gi = 0; gi < gates_.size(); ++gi) {
        const Gate& g = gates_[gi];
        const PlanVec gk = w_[static_cast<std::size_t>(g.ray)];
        bool near = false;
        for (const std::vector<PlanVec>& ws : wall_samples) {
            near = near || std::any_of(ws.begin(), ws.end(), [gk](PlanVec s) { return 4 * plan_len2(gk - s) <= 9; });
        }
        if (!near) {
            continue;
        }
        const std::int64_t half = main_width(g.cls) / 2 + 1;
        const PlanVec off = plan_off(half + tm / 2, g.ray + 4);
        (void)try_tower(square_plot(gk + off, tm, g.ray), TOWER_GATE, gi, static_cast<int>(gi));
        (void)try_tower(square_plot(gk - off, tm, g.ray), TOWER_GATE, gi, static_cast<int>(gi));
    }
    // wall towers by ray
    for (int k = 0; k < 16; ++k) {
        const auto ku = static_cast<std::size_t>(k);
        if (plan_mod(k - k0_, n) != 0 || b_[ku] <= 0 ||
            std::any_of(gates_.begin(), gates_.end(), [k](const Gate& g) { return g.ray == k; })) {
            continue;
        }
        const PlanVec wk = w_[ku];
        for (std::size_t wi = 0; wi < wall_samples.size(); ++wi) {
            if (std::find(wall_samples[wi].begin(), wall_samples[wi].end(), wk) != wall_samples[wi].end()) {
                (void)try_tower(square_plot(wk, tm, k), TOWER_WALL, wi, -1);
                break;
            }
        }
    }
}

// --- 10.7.2 and 10.7.4 ------------------------------------------------------------------------------

std::vector<ExtraLandmark> Builder::extra_landmarks(std::int64_t seat_civ) const {
    const PlansTuning& t = in_.tuning;
    const std::int64_t y = ps_.year;
    std::vector<ExtraLandmark> out;
    const auto sites_of = [&](std::int64_t kind, int use, std::int64_t side) {
        for (const db::SiteRow& s : in_.sites) {  // ascending id
            if (s.kind == kind && s.settlement == ps_.id && in_force(s.origin_year, s.ended_year, y)) {
                ExtraLandmark e;
                e.use = use;
                e.side = side;
                e.ref = s.id;
                e.race = ps_.owner_race;
                if (use == PLOT_MINE) {
                    e.km = plan_bearing(PlanVec{16 * s.x + 8, 16 * s.y + 8} - (o_ + c_));
                }
                out.push_back(e);
            }
        }
    };
    sites_of(5, PLOT_SHRINE, t.more_m[0]);
    sites_of(7, PLOT_SANCTUM, t.more_m[1]);
    {  // 26: each harbour merged into an entry gate, ascending site id
        std::vector<ExtraLandmark> hs;
        for (const Gate& g : gates_) {
            if (g.field) {
                continue;
            }
            for (const auto& [site, quay] : g.harbours) {
                ExtraLandmark e;
                e.use = PLOT_HARBOUR;
                e.side = t.more_m[2];
                e.ref = site;
                e.race = ps_.owner_race;
                e.kg = g.ray;
                e.g = w_[static_cast<std::size_t>(g.ray)];
                hs.push_back(e);
            }
        }
        std::stable_sort(hs.begin(), hs.end(),
                         [](const ExtraLandmark& a, const ExtraLandmark& b) { return a.ref < b.ref; });
        out.insert(out.end(), hs.begin(), hs.end());
    }
    // 27: the old seat, the smallest-id realm with capital s that does not get the seat
    for (const db::CivilizationRow& c : in_.civilizations) {  // ascending id
        if (c.capital != ps_.id || c.id == seat_civ) {
            continue;
        }
        const bool ended = c.ended_year && *c.ended_year <= y;
        if (ended || (ps_.standing && c.id != ps_.owner)) {
            ExtraLandmark e;
            e.use = PLOT_OLD_SEAT;
            e.side = t.seat[static_cast<std::size_t>(ps_.kind - 1)] * 3 / 4 / 2 * 2;
            e.ref = c.id;
            e.race = c.race;
            out.push_back(e);
            break;
        }
    }
    sites_of(3, PLOT_MINE, t.more_m[3]);
    {  // 29: chapter houses, ascending faction id, at most chapter_max
        std::vector<std::int64_t> fs;
        for (const db::RelationRow& r : in_.relations) {
            if (r.kind != "chapter" || r.a_type != FACTION_TYPE || r.b_type != SETTLEMENT_TYPE || r.b_id != ps_.id ||
                !in_force(r.since, r.until, y)) {
                continue;
            }
            const db::FactionRow* f = find_id(in_.factions, r.a_id);
            if (f == nullptr || (f->kind != 2 && f->kind != 3)) {
                continue;
            }
            const db::SiteRow* seat = find_id(in_.sites, f->seat);
            if (seat != nullptr && seat->settlement == ps_.id) {
                continue;  // its house plot stands for it
            }
            fs.push_back(f->id);
        }
        std::stable_sort(fs.begin(), fs.end());
        fs.erase(std::unique(fs.begin(), fs.end()), fs.end());
        for (std::size_t i = 0; i < fs.size() && static_cast<std::int64_t>(i) < t.chapter_max; ++i) {
            ExtraLandmark e;
            e.use = PLOT_CHAPTER;
            e.side = t.more_m[4];
            e.ref = fs[i];
            e.race = ps_.owner_race;
            out.push_back(e);
        }
    }
    return out;
}

// --- 10.3: warren arcs ------------------------------------------------------------------------------

void Builder::arcs() {
    std::vector<int> spokes;
    for (const Gate& g : gates_) {
        spokes.push_back(g.ray);
    }
    spokes.insert(spokes.end(), lane_rays_.begin(), lane_rays_.end());
    std::stable_sort(spokes.begin(), spokes.end());
    spokes.erase(std::unique(spokes.begin(), spokes.end()), spokes.end());
    std::vector<Line> laid;
    if (spokes.size() >= 2U) {
        const std::int64_t w = std::max<std::int64_t>(2, f_.street - 2);
        for (const std::int64_t alpha : {f_.arc, f_.arc_2}) {
            if (alpha <= 0) {
                continue;
            }
            for (std::size_t i = 0; i < spokes.size(); ++i) {
                const int ka = spokes[i], kb = spokes[(i + 1) % spokes.size()];
                const std::int64_t gap = plan_mod(kb - ka, 16);
                if (gap < 1 || gap > 4) {
                    continue;
                }
                std::vector<PlanVec> pts;
                for (std::int64_t k = ka; k <= ka + gap; ++k) {
                    const PlanVec p = c_ + plan_off(b_[plan_dir(k)] * alpha / 1000 / 2 * 2, k);
                    if (pts.empty() || pts.back() != p) {
                        pts.push_back(p);
                    }
                }
                const Sampled sm = sample_polyline(pts);
                const std::size_t ns = sm.samples.size();
                std::vector<std::uint8_t> ok(ns, 0);
                for (std::size_t q = 0; q < ns; ++q) {
                    const PlanVec s = sm.samples[q];
                    ok[q] = built(s) && !wet(s) && plot_clear(s, w) ? 1U : 0U;
                }
                std::size_t p = 0;
                while (p < ns) {
                    if (ok[p] == 0U) {
                        ++p;
                        continue;
                    }
                    std::size_t q = p;
                    while (q + 1 < ns && ok[q + 1] != 0U) {
                        ++q;
                    }
                    if (q - p + 1 >= 4U) {
                        std::vector<PlanVec> piece{sm.samples[p]};
                        for (std::size_t v = 0; v < pts.size(); ++v) {
                            if (sm.vertex_index[v] > p && sm.vertex_index[v] < q) {
                                piece.push_back(pts[v]);
                            }
                        }
                        piece.push_back(sm.samples[q]);
                        Line l{std::move(piece), STREET_ARC, w, 0, ps_.founder_race};
                        // P6-09a (L-A28): an arc is dry (10.3: no bridge). The run p..q was tested at the arc's
                        // samples, but a reader samples the stored piece, whose first point is a sample inside
                        // a chord, so its samples can round onto other metres. A piece with a river sample
                        // among its own samples is not laid.
                        const std::vector<PlanVec> own = sample_polyline(l.points).samples;
                        if (std::any_of(own.begin(), own.end(), [this](PlanVec m) { return river(m); })) {
                            p = q + 1;
                            continue;
                        }
                        // 10.3 step 4: the piece's samples are marked (integration reading R-2: the samples of the
                        // stored piece, as a reader recomputes them, not the arc's samples p..q)
                        for (const PlanVec m : own) {
                            mark_disc(m, w);
                        }
                        index_line(l);
                        laid.push_back(std::move(l));
                    }
                    p = q + 1;
                }
            }
        }
    }
    // 14: arcs follow the main and ring pieces and come before the grid
    streets_.insert(streets_.begin() + static_cast<std::ptrdiff_t>(grid_first_), laid.begin(), laid.end());
    grid_first_ += laid.size();
}

// --- 10.10.1: galleries -----------------------------------------------------------------------------

void Builder::galleries() {
    const std::int64_t n = f_.galleries;
    if (n <= 0 || !below_kit_ || f_.lot_w <= 0) {
        return;
    }
    const std::int64_t w = 16 / n;
    for (std::int64_t j = 0; j < n; ++j) {
        std::int64_t best_len = -1;
        std::vector<PlanVec> best;
        for (std::int64_t o = 0; o < w; ++o) {
            const std::int64_t k = k0_ + j * w + o;
            const std::size_t ku = plan_dir(k);
            const std::int64_t e = plan_div(r_[ku] - 2, 2) * 2;
            if (e <= b_[ku] + f_.lot_w) {
                continue;  // void
            }
            const PlanVec a = w_[ku];
            const std::vector<PlanVec> seg{a, c_ + plan_off(e, k)};
            const Sampled sm = sample_polyline(seg);
            const auto bad = [this](PlanVec s) {
                return (!inside(s) && !plan_within_polygon(s, v_, 3)) || open_water(s) ||
                       std::any_of(plots_.begin(), plots_.end(),
                                   [s](const Plot& q) { return q.below && plan_strictly_inside(q.c, s); });
            };
            std::size_t good = 0;  // samples before the first bad one
            while (good < sm.samples.size() && !bad(sm.samples[good])) {
                ++good;
            }
            // Integration reading R-4: the stored gallery (A_k, end) is sampled anew by its readers (invariant 19), and
            // those samples may differ from the long segment's; the end steps back to the farthest good sample whose
            // stored segment has only good samples.
            std::optional<PlanVec> end;
            for (std::size_t i = good; i-- > 0;) {
                const std::vector<PlanVec> own = sample_polyline(std::vector<PlanVec>{a, sm.samples[i]}).samples;
                if (std::none_of(own.begin(), own.end(), bad)) {
                    end = sm.samples[i];
                    break;
                }
            }
            if (!end) {
                continue;
            }
            const std::int64_t len = plan_isqrt(plan_len2(*end - a));
            if (len > best_len) {
                best_len = len;
                best = {a, *end};
            }
        }
        if (best_len >= f_.lot_w) {
            galleries_.push_back(Line{best, TUNNEL_GALLERY, f_.tunnel, 0, ps_.founder_race});
        }
    }
}

// --- 10.4: faerie trunk rings -------------------------------------------------------------------------

bool Builder::trunk_free(PlanVec p) const {
    if (!built(p) || wet(p) || reserved_cell_at(p)) {
        return false;
    }
    const std::int64_t tm = f_.trunk_m;
    const auto clear_at = [this](std::int64_t i, std::int64_t j) {
        if (i < -m2_ || i > m2_ || j < -m2_ || j > m2_) {
            return true;  // no raster point there
        }
        const std::size_t r = ri(i, j);
        return r_mark_[r] == 0U && r_plot_[r] == 0;
    };
    const PlanVec d = p - c_;
    for (std::int64_t j = plan_div(d.y - tm, 2) - 1; j <= plan_div(d.y + tm, 2) + 1; ++j) {
        for (std::int64_t i = plan_div(d.x - tm, 2) - 1; i <= plan_div(d.x + tm, 2) + 1; ++i) {
            if (4 * plan_len2(c_ + PlanVec{2 * i, 2 * j} - p) <= tm * tm && !clear_at(i, j)) {
                return false;
            }
        }
    }
    return clear_at(plan_rnd(d.x, 2), plan_rnd(d.y, 2));
}

void Builder::trunk_mark(PlanVec p) {
    mark_disc(p, f_.trunk_m);
    const PlanVec d = p - c_;
    const std::int64_t i = plan_rnd(d.x, 2), j = plan_rnd(d.y, 2);
    if (i >= -m2_ && i <= m2_ && j >= -m2_ && j <= m2_) {
        r_mark_[ri(i, j)] = 1U;
    }
}

namespace {

std::vector<PlanVec> trunk_positions(PlanVec c, std::int64_t radius, std::int64_t j) {
    std::vector<PlanVec> out;
    std::array<PlanVec, 16> a{};
    for (std::size_t i = 0; i < 16; ++i) {
        a[i] = c + plan_off(radius, static_cast<std::int64_t>(i));
    }
    for (std::size_t i = 0; i < 16; ++i) {
        out.push_back(a[i]);
        if (j >= 3) {
            const PlanVec b = a[(i + 1) % 16];
            out.push_back(PlanVec{plan_rnd(a[i].x + b.x, 2), plan_rnd(a[i].y + b.y, 2)});
        }
    }
    return out;
}

}  // namespace

void Builder::trunk_rings() {
    const std::int64_t g = f_.trunk_gap_m;
    if (g <= 0) {
        return;
    }
    const std::uint64_t key = stream_key(in_.seed, streams::derive_plans_trunk);
    const std::int64_t maxb = *std::max_element(b_.begin(), b_.end());
    for (std::int64_t j = 1; j * g <= maxb; ++j) {
        const std::vector<PlanVec> pos = trunk_positions(c_, j * g, j);
        std::vector<PlanVec> kept;
        for (std::size_t i = 0; i < pos.size(); ++i) {
            if (!trunk_free(pos[i])) {
                continue;
            }
            const std::uint64_t u = history::draw(key, encode_i64(ps_.id), static_cast<std::uint64_t>(j),
                                                  static_cast<std::uint64_t>(i), 0);
            if (static_cast<std::int64_t>(u % 1000U) < in_.tuning.trunk_keep) {
                kept.push_back(pos[i]);
                trunk_mark(pos[i]);
            }
        }
        if (!kept.empty()) {
            trunks_.push_back(TrunkRing{j, std::move(kept)});
        }
    }
}

std::int64_t Builder::dwellings_now() const noexcept {
    std::int64_t n = 0;
    for (const LotRow& r : lots_) {
        n += r.n;
    }
    for (const TrunkRing& t : trunks_) {
        n += static_cast<std::int64_t>(t.points.size());
    }
    return n;
}

// --- 10.12: the dwelling floor ----------------------------------------------------------------------

// Lead ruling L-C16 (10.0 step 13). After the ordinary dwelling floor, a plan short of its governing building (a
// 10.7.4 or 10.7.5 miss, frontage 1) or of a dwelling gives room, retrying the missing floor after each removal: 1.
// local guild halls, last placed first (L-C13); for a town, city or hold also 2. civic plots, last placed first, down
// to one; 3. landmark plots that are not seat, old seat or temple, last placed first. Never the square, the
// governing building, walls, gates or streets. The governing building comes first; if it still misses, its last
// resort (governing_room_resort). Without frontage only step 1 applies, to the dwelling floor (L-C13 as built).
void Builder::floors_with_room() {
    const bool dwelling_kit = f_.lot_w > 0 || f_.trunk_gap_m > 0;
    const bool dw_due = in_.tuning.dwelling_floor == 1 && ps_.kind >= 2 && ps_.kind <= 5 && dwelling_kit;
    const bool dw_short = dw_due && dwellings_now() == 0 && !dwelling_floor_once();
    const bool full = frontage_ && ps_.kind >= 3 && ps_.kind <= 5;
    if (gov_pending_ != 0) {
        const int use = gov_pending_;
        const std::int64_t a = use == PLOT_GREAT ? f_.great_m : f_.gov_m;
        bool placed = false;
        while (!placed && room_victim(full)) {
            placed = governing_search(use, a, f_.great, ps_.founder_race);
        }
        if (!placed) {
            placed = governing_room_resort(use, f_.great, ps_.founder_race);
        }
        if (!placed) {
            ++(use == PLOT_GREAT ? out_.great_missed : out_.gov_missed);
        }
    }
    if (dw_short) {
        while (!dwelling_floor_once()) {
            if (!room_victim(full)) {
                ++out_.dwelling_missed;
                return;
            }
        }
    }
}

// L-C16: a plot is passed over while a plot that stays fronts its access lane or a tunnel that stays ends on its
// tunnel (fix round reading R-7), so a removal never leaves another plot without its access (invariants 11, 14).
bool Builder::removable(const Plot& v) const {
    std::vector<PlanVec> mine;
    for (const Line& t : tunnels_) {
        if (t.ref == v.owner) {
            const std::vector<PlanVec> q = sample_polyline(t.points).samples;
            mine.insert(mine.end(), q.begin(), q.end());
        }
    }
    for (const Line& t : tunnels_) {
        if (t.ref == v.owner || t.points.empty() || t.points.back() == c_) {
            continue;
        }
        if (std::find(mine.begin(), mine.end(), t.points.back()) != mine.end()) {
            return false;
        }
    }
    for (const Line& l : access_) {
        if (l.ref != v.owner) {
            continue;
        }
        const std::vector<PlanVec> q = sample_polyline(l.points).samples;
        for (const Plot& p : plots_) {
            if (p.owner != v.owner && !p.below && plan_fronts_line(p.c, q, l.width, in_.tuning.front_m)) {
                return false;
            }
        }
    }
    return true;
}

// A removed plot's access lane and tunnel leave with it; their raster marks stay (as for the square, P6-08c 17 (A4)),
// and the street index is rebuilt from the pieces that stay (fix round reading R-8).
void Builder::remove_plot(std::size_t at) {
    const int owner = plots_[at].owner;
    plots_.erase(plots_.begin() + static_cast<std::ptrdiff_t>(at));
    const auto drop = [owner](std::vector<Line>& v) {
        v.erase(std::remove_if(v.begin(), v.end(), [owner](const Line& l) { return l.ref == owner; }), v.end());
    };
    drop(access_);
    drop(tunnels_);
    unmark_plot(owner);
    index_streets();
}

bool Builder::room_victim(bool full) {
    const auto take_last = [this](const auto& pred, std::int64_t& counter) {
        for (std::size_t i = plots_.size(); i-- > 0;) {
            if (pred(plots_[i].use) && removable(plots_[i])) {
                remove_plot(i);
                ++counter;
                return true;
            }
        }
        return false;
    };
    const auto civic_use = [](int u) { return u >= PLOT_MARKET && u <= PLOT_WAYSHRINE; };
    if (take_last([](int u) { return u == PLOT_GUILD_HALL; }, out_.guild_hall_unplaced)) {
        return true;
    }
    if (!full) {
        return false;
    }
    if (std::count_if(plots_.begin(), plots_.end(), [&civic_use](const Plot& p) { return civic_use(p.use); }) > 1 &&
        take_last(civic_use, out_.civic_unplaced)) {
        return true;
    }
    return take_last(
        [](int u) {
            return u == PLOT_GUILD || u == PLOT_ORDER || u == PLOT_LIBRARY || u == PLOT_BURIAL ||
                   (u >= PLOT_SHRINE && u <= PLOT_CHAPTER && u != PLOT_OLD_SEAT);
        },
        out_.unplaced);
}

bool Builder::dwelling_floor_once() {
    if (f_.lot_w > 0) {
        const std::array<std::pair<std::int64_t, std::int64_t>, 2> sizes{
            {{f_.lot_w, f_.lot_d}, {std::max<std::int64_t>(4, f_.lot_w / 2 / 2 * 2), std::max<std::int64_t>(4, f_.lot_d / 2)}}};
        struct LineRef {
            const Line* line;
            bool gallery;
            std::size_t index;
        };
        std::vector<LineRef> lines;
        for (std::size_t i = 0; i < streets_.size(); ++i) {
            const int u = streets_[i].use;
            if (u == STREET_MAIN || u == STREET_RING || u == STREET_GRID || u == STREET_LANE || u == STREET_ARC) {
                lines.push_back(LineRef{&streets_[i], false, i});
            }
        }
        for (std::size_t i = 0; i < galleries_.size(); ++i) {
            lines.push_back(LineRef{&galleries_[i], true, i});
        }
        for (const auto& [lw, ld] : sizes) {
            for (const LineRef& lr : lines) {
                const std::vector<PlanVec> q = sample_polyline(lr.line->points).samples;
                if (q.size() < 5U) {
                    continue;  // m >= 4
                }
                const auto m = static_cast<std::int64_t>(q.size()) - 1;
                const std::int64_t e = (lr.line->width + 1) / 2 + 1;
                for (std::int64_t t = 0; t <= m; t += 2) {
                    const PlanVec dv = q[static_cast<std::size_t>(std::min(t + 2, m))] -
                                       q[static_cast<std::size_t>(std::max<std::int64_t>(t - 2, 0))];
                    if (dv == PlanVec{}) {
                        continue;
                    }
                    const int d = plan_bearing(dv);
                    for (const int sigma : {4, -4}) {
                        const PlanVec fa = q[static_cast<std::size_t>(t)] + plan_off(-(lw / 2), d);
                        const PlanVec fb = fa + plan_off(lw, d);
                        Plot lot;
                        lot.c = {fa + plan_off(e, d + sigma), fb + plan_off(e, d + sigma), fb + plan_off(e + ld, d + sigma),
                                 fa + plan_off(e + ld, d + sigma)};
                        if (!lot_fits(lot, 0, lr.gallery, q, lr.line->width)) {
                            continue;
                        }
                        LotRow row;
                        row.c = lot.c;
                        row.n = 1;
                        row.street = lr.index;
                        row.below = lr.gallery;
                        row.race = district_race(
                            PlanVec{plan_rnd(row.c[0].x + row.c[1].x, 2), plan_rnd(row.c[0].y + row.c[1].y, 2)});
                        mark_plot(lot, next_owner_++);
                        lots_.push_back(row);
                        return true;
                    }
                }
            }
        }
    } else {
        const std::int64_t g = f_.trunk_gap_m;
        const std::int64_t maxb = *std::max_element(b_.begin(), b_.end());
        for (std::int64_t j = 1; j * g <= maxb; ++j) {
            std::vector<PlanVec> kept;
            for (const PlanVec p : trunk_positions(c_, j * g, j)) {
                if (trunk_free(p)) {
                    kept.push_back(p);
                    trunk_mark(p);
                }
            }
            if (!kept.empty()) {
                trunks_.push_back(TrunkRing{j, std::move(kept)});
                return true;
            }
        }
    }
    return false;
}

// --- 10.8: warren loops ---------------------------------------------------------------------------

void Builder::loops() {
    if (f_.tunnel_loops != 1 || !below_kit_) {
        return;
    }
    std::vector<std::size_t> below;
    for (std::size_t i = 0; i < plots_.size(); ++i) {
        if (plots_[i].below) {
            below.push_back(i);
        }
    }
    if (below.size() < 3U) {
        return;
    }
    const std::int64_t amax = in_.tuning.access_max_m;
    const auto hall_of = [this](int owner) -> const Line* {
        for (const Line& t : tunnels_) {
            if (t.ref == owner) {
                return &t;
            }
        }
        return nullptr;
    };
    const auto ends_on = [](const Line* a, const Line* b) {
        if (a == nullptr || b == nullptr || a->points.empty()) {
            return false;
        }
        const std::vector<PlanVec> s = sample_polyline(b->points).samples;
        return std::find(s.begin(), s.end(), a->points.back()) != s.end();
    };
    std::vector<std::pair<std::size_t, std::size_t>> joined;  // plot index pairs, smaller first
    for (const std::size_t pi : below) {
        const Plot& p = plots_[pi];
        const Line* hp = hall_of(p.owner);
        struct Pair {
            std::int64_t d2 = 0, q = 0, j = 0, i = 0;
            PlanVec a, b;
            std::size_t qi = 0;
        };
        std::vector<Pair> pairs;
        const std::array<PlanVec, 4> mp = mids_of(p);
        for (const std::size_t qi : below) {
            if (qi == pi) {
                continue;
            }
            const std::pair<std::size_t, std::size_t> key{std::min(pi, qi), std::max(pi, qi)};
            if (std::find(joined.begin(), joined.end(), key) != joined.end()) {
                continue;
            }
            const Line* hq = hall_of(plots_[qi].owner);
            if (ends_on(hq, hp) || ends_on(hp, hq)) {
                continue;
            }
            const std::array<PlanVec, 4> mq = mids_of(plots_[qi]);
            for (std::size_t j = 0; j < 4; ++j) {
                for (std::size_t i = 0; i < 4; ++i) {
                    const std::int64_t d2 = plan_len2(mp[j] - mq[i]);
                    if (d2 > 0 && d2 <= amax * amax) {
                        pairs.push_back(Pair{d2, static_cast<std::int64_t>(qi), static_cast<std::int64_t>(j),
                                             static_cast<std::int64_t>(i), mp[j], mq[i], qi});
                    }
                }
            }
        }
        std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) {
            return std::array<std::int64_t, 4>{a.d2, a.q, a.j, a.i} < std::array<std::int64_t, 4>{b.d2, b.q, b.j, b.i};
        });
        for (const Pair& pr : pairs) {
            const std::vector<PlanVec> seg{pr.a, pr.b};
            const Sampled sm = sample_polyline(seg);
            const bool ok = std::all_of(sm.samples.begin(), sm.samples.end(), [&](PlanVec s) {
                if (!(inside(s) || plan_within_polygon(s, v_, 3)) || open_water(s)) {
                    return false;
                }
                for (std::size_t o = 0; o < plots_.size(); ++o) {
                    if (o != pi && o != pr.qi && plots_[o].below && plan_strictly_inside(plots_[o].c, s)) {
                        return false;
                    }
                }
                return true;
            });
            if (ok) {
                loops_.push_back(Line{seg, TUNNEL_LOOP, f_.tunnel, p.owner, ps_.founder_race});
                joined.emplace_back(std::min(pi, pr.qi), std::max(pi, pr.qi));
                break;
            }
        }
    }
}

// --- 10.1: elven terraces ---------------------------------------------------------------------------

void Builder::terraces() {
    const std::int64_t tt = f_.terrace_mm;
    const std::int64_t cap = in_.tuning.terrace_max;
    if (tt <= 0 || cap <= 0) {
        return;
    }
    const std::int64_t hc = h(c_);
    // level j -> the crossing point of each ray (first crossing)
    std::map<std::int64_t, std::array<std::optional<PlanVec>, 16>> cross;
    for (std::size_t k = 0; k < 16; ++k) {
        if (b_[k] <= 0) {
            continue;
        }
        std::int64_t prev = hc;
        for (std::int64_t r = 2; r <= b_[k]; r += 2) {
            const PlanVec p = c_ + plan_off(r, static_cast<std::int64_t>(k));
            const std::int64_t cur = h(p);
            std::int64_t lo = 1, hi = 0;  // the levels j crossed in (prev, cur]
            if (cur > prev) {
                lo = plan_div(prev - hc, tt) + 1;
                hi = plan_div(cur - hc, tt);
            } else if (cur < prev) {
                lo = -plan_div(-(cur - hc), tt);           // ceil((cur - hc) / tt)
                hi = -plan_div(-(prev - hc), tt) - 1;      // ceil((prev - hc) / tt) - 1
            }
            for (std::int64_t j = lo; j <= hi; ++j) {
                if (j == 0) {
                    continue;
                }
                std::optional<PlanVec>& slot = cross[j][k];
                if (!slot) {
                    slot = p;
                }
            }
            prev = cur;
        }
    }
    struct Run {
        std::int64_t j = 0;
        int first = 0;
        std::vector<PlanVec> pts;
    };
    std::vector<Run> runs;
    for (const auto& [j, rays] : cross) {
        std::array<bool, 16> has{};
        int count = 0;
        for (std::size_t k = 0; k < 16; ++k) {
            has[k] = rays[k].has_value();
            count += has[k] ? 1 : 0;
        }
        const auto distinct_ok = [](const std::vector<PlanVec>& v) {
            std::vector<PlanVec> d;
            for (const PlanVec p : v) {
                if (std::find(d.begin(), d.end(), p) == d.end()) {
                    d.push_back(p);
                }
            }
            return d.size() >= 3U;
        };
        const auto push = [](std::vector<PlanVec>& v, PlanVec p) {
            if (v.empty() || v.back() != p) {
                v.push_back(p);
            }
        };
        if (count == 16) {
            std::vector<PlanVec> pts;
            for (std::size_t k = 0; k <= 16; ++k) {
                push(pts, *rays[k % 16]);
            }
            if (distinct_ok(pts)) {
                runs.push_back(Run{j, 0, std::move(pts)});
            }
            continue;
        }
        std::size_t start = 0;
        while (has[start]) {
            ++start;
        }
        // scan from the ray after a gap, cyclically
        std::size_t k = 0;
        while (k < 16) {
            const std::size_t at = (start + 1 + k) % 16;
            if (!has[at]) {
                ++k;
                continue;
            }
            std::size_t len = 0;
            while (k + len < 16 && has[(start + 1 + k + len) % 16]) {
                ++len;
            }
            if (len >= 3U) {
                std::vector<PlanVec> pts;
                for (std::size_t q = 0; q < len; ++q) {
                    push(pts, *rays[(start + 1 + k + q) % 16]);
                }
                if (distinct_ok(pts)) {
                    runs.push_back(Run{j, static_cast<int>(at), std::move(pts)});
                }
            }
            k += len;
        }
    }
    std::stable_sort(runs.begin(), runs.end(), [](const Run& a, const Run& b) {
        const std::int64_t aa = a.j < 0 ? -a.j : a.j, bb = b.j < 0 ? -b.j : b.j;
        const std::array<std::int64_t, 3> ka{aa, a.j < 0 ? 0 : 1, a.first}, kb{bb, b.j < 0 ? 0 : 1, b.first};
        return ka < kb;
    });
    for (std::size_t i = 0; i < runs.size() && static_cast<std::int64_t>(i) < cap; ++i) {
        terraces_.emplace_back(runs[i].j, std::move(runs[i].pts));
    }
}

}  // namespace worldgen::derive::plans_detail
