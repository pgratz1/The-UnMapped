// Roads, passes and the sea (P6-02 7): harbours, voyages, landfalls, sea
// routes and harbour closings.

#include <algorithm>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <utility>

#include "chance.hpp"
#include "conflict_internal.hpp"
#include "roads_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/monsters.hpp"
#include "worldgen/history/relations.hpp"
#include "worldgen/history/roads.hpp"

namespace worldgen::history {

using namespace conflict_detail;
using namespace roads_detail;

namespace {

constexpr std::uint8_t WATER_OCEAN = 3;

std::int64_t floor_pm(std::int64_t a, std::int64_t b) {
    return floor_div(checked_mul(a, b), 1000);
}

}  // namespace

// 7.1 Lane list.
std::vector<std::pair<std::int64_t, std::int64_t>> lane_list(std::int64_t n, std::span<const std::uint16_t> region_layer,
                                                             std::span<const std::uint8_t> water_layer,
                                                             std::span<const std::uint8_t> coastal, std::int64_t qx,
                                                             std::int64_t qy, std::int64_t sail_cells) {
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (region_layer.size() != cells || water_layer.size() != cells || qx < 0 || qy < 0 || qx >= n || qy >= n) {
        fail("history: roads: lane_list: layers or quay out of range");
    }
    const auto at = [n](std::int64_t x, std::int64_t y) { return static_cast<std::size_t>(y * n + x); };
    std::vector<std::int64_t> dist(cells, -1);
    std::vector<std::size_t> queue;
    for (std::int64_t dy = -1; dy <= 1; ++dy) {
        for (std::int64_t dx = -1; dx <= 1; ++dx) {
            const std::int64_t x = qx + dx, y = qy + dy;
            if ((dx == 0 && dy == 0) || x < 0 || y < 0 || x >= n || y >= n) {
                continue;
            }
            const std::size_t i = at(x, y);
            if (water_layer[i] == WATER_OCEAN && dist[i] < 0) {
                dist[i] = 1;
                queue.push_back(i);
            }
        }
    }
    std::map<std::int64_t, std::int64_t> reach;
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const std::size_t i = queue[head];
        const std::int64_t d = dist[i];
        const std::int64_t x = static_cast<std::int64_t>(i % static_cast<std::size_t>(n));
        const std::int64_t y = static_cast<std::int64_t>(i / static_cast<std::size_t>(n));
        for (std::int64_t dy = -1; dy <= 1; ++dy) {
            for (std::int64_t dx = -1; dx <= 1; ++dx) {
                const std::int64_t nx = x + dx, ny = y + dy;
                if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= n || ny >= n) {
                    continue;
                }
                const std::size_t j = at(nx, ny);
                const std::int64_t c = region_layer[j];
                if (c != 0) {
                    const auto it = reach.find(c);
                    if (it == reach.end() || d < it->second) {
                        reach[c] = d;
                    }
                }
                if (d < sail_cells && water_layer[j] == WATER_OCEAN && dist[j] < 0) {
                    dist[j] = d + 1;
                    queue.push_back(j);
                }
            }
        }
    }
    const std::int64_t home = region_layer[at(qx, qy)];
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    for (const auto& [c, d] : reach) {
        if (c != home && static_cast<std::size_t>(c) <= coastal.size() && coastal[static_cast<std::size_t>(c - 1)] != 0) {
            out.emplace_back(c, d);
        }
    }
    return out;
}

// 7.1 the quay of a cell: among land cells with an ocean cell among their 8
// neighbours, within Chebyshev distance port_radius + 1, the smallest
// (distance, cell index); -1 none.
std::int64_t harbour_quay(std::int64_t n, std::span<const std::uint8_t> water_layer, std::int64_t cell,
                          std::int64_t port_radius) {
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (water_layer.size() != cells || cell < 0 || cell >= n * n) {
        fail("history: roads: harbour_quay: layer or cell out of range");
    }
    const std::int64_t cx = cell % n, cy = cell / n;
    const std::int64_t r = port_radius + 1;
    std::int64_t best = -1;
    std::pair<std::int64_t, std::int64_t> best_key{0, 0};
    for (std::int64_t y = std::max<std::int64_t>(0, cy - r); y <= std::min(n - 1, cy + r); ++y) {
        for (std::int64_t x = std::max<std::int64_t>(0, cx - r); x <= std::min(n - 1, cx + r); ++x) {
            const std::size_t i = static_cast<std::size_t>(y * n + x);
            if (water_layer[i] != 0) {
                continue;
            }
            bool shore = false;
            for (std::int64_t dy = -1; dy <= 1 && !shore; ++dy) {
                for (std::int64_t dx = -1; dx <= 1 && !shore; ++dx) {
                    const std::int64_t nx = x + dx, ny = y + dy;
                    if ((dx != 0 || dy != 0) && nx >= 0 && ny >= 0 && nx < n && ny < n &&
                        water_layer[static_cast<std::size_t>(ny * n + nx)] == WATER_OCEAN) {
                        shore = true;
                    }
                }
            }
            if (!shore) {
                continue;
            }
            const std::pair<std::int64_t, std::int64_t> key{
                std::max(x >= cx ? x - cx : cx - x, y >= cy ? y - cy : cy - y), static_cast<std::int64_t>(i)};
            if (best < 0 || key < best_key) {
                best = static_cast<std::int64_t>(i);
                best_key = key;
            }
        }
    }
    return best;
}

// 7.1 the quay of a settlement, none when it has none.
std::optional<std::pair<std::int64_t, std::int64_t>> RoadsSubsystem::quay_of(const StepContext& ctx,
                                                                             std::int64_t settlement) const {
    const Settlement& t = ctx.state().settlement(settlement);
    const std::int64_t q = harbour_quay(n_, water_layer_, t.y * n_ + t.x, peoples_tuning_.port_radius);
    if (q < 0) {
        return std::nullopt;
    }
    return std::pair<std::int64_t, std::int64_t>{q % n_, q / n_};
}

const std::vector<std::pair<std::int64_t, std::int64_t>>& RoadsSubsystem::lanes_of(std::int64_t qx, std::int64_t qy) {
    const std::int64_t key = qy * n_ + qx;
    auto it = lane_cache_.find(key);
    if (it == lane_cache_.end()) {
        it = lane_cache_.emplace(key, lane_list(n_, region_layer_, water_layer_, coastal_, qx, qy, tuning_.sail_cells))
                 .first;
    }
    return it->second;
}

// 7.5.
void RoadsSubsystem::harbour_closings(StepContext& ctx) {
    std::vector<std::int64_t> ids;
    for (const auto& [site, h] : harbours_) {
        (void)h;
        ids.push_back(site);
    }
    const State& state = ctx.state();
    for (const std::int64_t site : ids) {
        const Harbour& h = harbours_.at(site);
        std::int64_t ending = 0, event = 0;
        const Civilization& c = state.civ(h.civ);
        const Settlement& t = state.settlement(h.town);
        if (c.ended_year) {
            ending = 5;
            event = c.ending_event;
        } else if (!standing(t)) {
            ending = 4;
            event = t.ruin_event;
        } else if (t.owner_civ != h.civ) {
            ending = 4;
            event = t.owner_event;
        } else if (state.region(h.region).owner != h.civ) {
            ending = 4;
            event = state.region(h.region).owner_event;
        }
        if (ending == 0) {
            continue;
        }
        if (event == 0 || event < h.event) {  // reading R-H1: a closing never cites an event older than the opening
            fail("history: roads: harbour " + db::format_i64(site) + " closed by event " + db::format_i64(event) +
                 " older than its opening " + db::format_i64(h.event));
        }
        if (sites_ != nullptr) {
            sites_->end_site_seam(site, ctx.event_year(event), event, ending);
        }
        harbour_ended_[site] = event;
        harbours_.erase(site);
    }
}

// 7.1's motive table for town t of c with lane list lanes; motive 0 when none holds.
RoadsSubsystem::HarbourMotive RoadsSubsystem::harbour_motive(
    const StepContext& ctx, std::int64_t c, std::int64_t t,
    const std::vector<std::pair<std::int64_t, std::int64_t>>& lanes, bool alone) const {
    const State& state = ctx.state();
    const std::int64_t nc = civ_count(state);
    const Settlement& town = state.settlement(t);
    const std::int64_t home = landmass(town.region);
    bool other_mass = false;
    for (const auto& [reg, d] : lanes) {
        (void)d;
        other_mass = other_mass || landmass(reg) != home;
    }
    const std::int64_t site_cause = std::max(town.founding_event, state.region(town.region).owner_event);
    if (other_mass && alone) {
        return HarbourMotive{1, tuning_.harbour_alone_permille, site_cause};
    }
    for (std::int64_t y = 1; y <= nc; ++y) {
        const std::int64_t te = y != c ? trade_event(ctx, c, y) : 0;
        if (te == 0 || has_route(c, y)) {
            continue;
        }
        for (const auto& [site, h] : harbours_) {
            (void)site;
            if (h.civ != y) {
                continue;
            }
            const bool in =
                std::any_of(lanes.begin(), lanes.end(), [&](const auto& l) { return l.first == h.region; });
            if (in) {
                return HarbourMotive{2, tuning_.harbour_trade_permille, te};
            }
        }
    }
    if (other_mass) {
        return HarbourMotive{3, 1000, site_cause};
    }
    return HarbourMotive{};
}

// 7.1 openings.
void RoadsSubsystem::harbours(StepContext& ctx) {
    if (sites_ == nullptr) {
        return;
    }
    const State& state = ctx.state();
    const std::int64_t nc = civ_count(state);
    const PeoplesGeo& g = peoples_.geo();
    for (std::int64_t c = 1; c <= nc; ++c) {
        if (!free_civ(ctx, c) || race_sea(ctx, c) <= 0 || open_harbours(c) >= tuning_.harbours_max) {
            continue;
        }
        // t: the harbour town of largest population, then the smaller id, among the
        // towns whose quay gives a motive (reading R-H2), in a region c holds (reading R-H1),
        // that have stood at least harbour_min_years (lead ruling L-R14; tested last, before
        // the quay, the motive and the draw).
        std::vector<std::int64_t> cands;
        for (const std::int64_t s : towns_of(ctx, c)) {
            const Settlement& t = state.settlement(s);
            if (static_cast<std::int64_t>(t.kind) >= tuning_.harbour_kind_min && g.near_sea(t.x, t.y) &&
                harbour_towns_.count(s) == 0 && state.region(t.region).owner == c &&
                ctx.year() - t.founded_year >= tuning_.harbour_min_years) {
                cands.push_back(s);
            }
        }
        std::stable_sort(cands.begin(), cands.end(), [&](std::int64_t a, std::int64_t b) {
            const std::int64_t pa = state.settlement(a).population, pb = state.settlement(b).population;
            return pa != pb ? pa > pb : a < b;
        });
        std::int64_t t = 0;
        std::pair<std::int64_t, std::int64_t> q{0, 0};
        std::vector<std::pair<std::int64_t, std::int64_t>> lanes;
        std::int64_t motive = 0, factor = 0, cause = 0;
        const bool alone = realms_on(ctx, home_landmass(ctx, c), c).empty();
        for (const std::int64_t s : cands) {
            const auto qq = quay_of(ctx, s);
            if (!qq) {
                continue;
            }
            const HarbourMotive m = harbour_motive(ctx, c, s, lanes_of(qq->first, qq->second), alone);
            if (m.motive == 0 || m.cause == 0) {
                continue;
            }
            t = s;
            q = *qq;
            lanes = lanes_of(q.first, q.second);  // a copy
            motive = m.motive;
            factor = m.factor;
            cause = m.cause;
            break;
        }
        if (t == 0) {
            continue;
        }
        const Settlement& town = state.settlement(t);
        const std::int64_t p = std::min<std::int64_t>(
            1000, over_step(ctx, std::min<std::int64_t>(
                                     1000, floor_pm(floor_pm(tuning_.harbour_permille, race_sea(ctx, c)), factor))));
        if (p <= 0 || !budget(ctx, c, 1)) {
            continue;
        }
        ++stats_.draws;
        if (!chance_pm(ctx.draw(keys_[HARBOUR], word(c), word(t), 0), p)) {
            continue;
        }
        const std::int64_t id = sites_->next_site_id();
        EventSpec e = point_event(ctx, "harbour_built", town.region, t);
        e.participants = {civ_role("civilization", c), Participant{"settlement", EntityType::settlement, t},
                          Participant{"site", EntityType::site, id}};
        e.values = {motive, (id + ctx.year()) % 3};
        e.causes = {cause};
        const std::int64_t ev = ctx.append(e);
        const std::string& form = tuning_.harbour_forms[static_cast<std::size_t>(
            (id - 1) % static_cast<std::int64_t>(tuning_.harbour_forms.size()))];
        std::string place = state.settlement(t).name;
        std::string name = form;
        const std::size_t at = name.find("{settlement}");
        if (at != 0 && place.rfind("The ", 0) == 0) {  // mid-sentence (P1-06 r3 14.7)
            place[0] = 't';
        }
        if (at != std::string::npos) {
            name.replace(at, std::string_view("{settlement}").size(), place);
        }
        MonstersSubsystem::SiteSpec spec;
        spec.id = id;
        spec.kind = 10;
        spec.name = std::move(name);
        spec.region = state.settlement(t).region;
        spec.x = q.first;
        spec.y = q.second;
        spec.settlement = t;
        spec.founder_civ = c;
        spec.monster = 0;
        spec.origin_year = ctx.year();
        spec.origin_event = ev;
        sites_->open_site(spec);
        Harbour h;
        h.site = id;
        h.civ = c;
        h.town = t;
        h.region = state.settlement(t).region;
        h.x = q.first;
        h.y = q.second;
        h.event = ev;
        h.lanes = lanes;
        h.fresh = true;
        harbours_.emplace(id, std::move(h));
        harbour_towns_.insert(t);
        ++stats_.harbours;
    }
}

// 7.2.
void RoadsSubsystem::voyages(StepContext& ctx) {
    std::vector<std::int64_t> ids;
    for (const auto& [site, h] : harbours_) {
        (void)h;
        ids.push_back(site);
    }
    const State& state = ctx.state();
    for (const std::int64_t site : ids) {
        const Harbour h = harbours_.at(site);  // a copy
        if (state.civ(h.civ).ended_year) {
            continue;
        }
        const std::int64_t home = landmass(h.region);
        // landmass -> (min reach, C* by (reach, id))
        std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> masses;
        for (const auto& [reg, d] : h.lanes) {
            const std::int64_t l = landmass(reg);
            if (l == home || voyaged_.count({h.civ, l}) != 0) {
                continue;
            }
            const auto it = masses.find(l);
            if (it == masses.end() || std::make_pair(d, reg) < it->second) {
                masses[l] = {d, reg};
            }
        }
        std::vector<std::tuple<std::int64_t, std::int64_t, std::int64_t>> order;  // (reach, L, C*)
        for (const auto& [l, best] : masses) {
            order.emplace_back(best.first, l, best.second);
        }
        std::stable_sort(order.begin(), order.end());
        std::size_t take = 0;
        if (h.fresh) {
            take = std::min(order.size(), static_cast<std::size_t>(tuning_.voyages_first));
        } else if (!order.empty()) {
            const std::int64_t p = over_step(ctx, floor_pm(tuning_.voyage_permille, race_sea(ctx, h.civ)));
            if (p > 0 && budget(ctx, h.civ, 1)) {
                ++stats_.draws;
                take = chance_pm(ctx.draw(keys_[VOYAGE], word(site), word(std::get<1>(order.front())), 0), p) ? 1 : 0;
            }
        }
        for (std::size_t k = 0; k < take; ++k) {
            if (!budget(ctx, h.civ, 1)) {
                break;
            }
            const auto [reach, l, region] = order[k];
            std::vector<std::int64_t> met = realms_on(ctx, l, h.civ);
            if (met.size() > 4) {
                met.resize(4);
            }
            EventSpec e = point_event(ctx, "voyage", region, 0);
            e.participants = {civ_role("civilization", h.civ), Participant{"site", EntityType::site, site},
                              Participant{"settlement", EntityType::settlement, h.town}};
            for (const std::int64_t m : met) {
                e.participants.push_back(civ_role("met", m));
            }
            e.values = {l, reach, met.empty() ? 0 : 1, (site + ctx.year()) % 3};
            e.causes = {h.event};
            const std::int64_t ev = ctx.append(e);
            const Voyage v{ev, site, h.civ, home, l};
            voyaged_.emplace(std::make_pair(h.civ, l), v);
            voyages_.push_back(v);
            ++stats_.voyages;
        }
    }
}

// 7.3.
void RoadsSubsystem::landfalls(StepContext& ctx) {
    const State& state = ctx.state();
    std::vector<std::int64_t> todo = std::move(landfall_waiting_);
    landfall_waiting_.clear();
    const std::int64_t ns = settlement_count(state);
    for (std::int64_t s = landfall_cursor_ + 1; s <= ns; ++s) {
        const Settlement& t = state.settlement(s);
        const std::int64_t c = t.founder_civ;
        const std::int64_t l = landmass(t.region);
        if (c < 1) {
            continue;
        }
        std::int64_t& before = founded_on_[{c, l}];
        const bool first = before == 0;
        ++before;
        // Reading I-4: eligibility is fixed at the scan; a waiting landfall only waits for budget.
        if (first && !state.civ(c).ended_year && l != home_landmass(ctx, c) && voyaged_.count({c, l}) != 0) {
            todo.push_back(s);
        }
    }
    landfall_cursor_ = ns;
    for (const std::int64_t s : todo) {
        const Settlement& t = state.settlement(s);
        const std::int64_t c = t.founder_civ;
        const std::int64_t l = landmass(t.region);
        if (state.civ(c).ended_year) {
            continue;
        }
        if (!budget(ctx, c, 1)) {
            landfall_waiting_.push_back(s);
            continue;
        }
        const Voyage& v = voyaged_.at({c, l});
        EventSpec e = point_event(ctx, "landfall", t.region, s);
        e.participants = {civ_role("civilization", c), Participant{"settlement", EntityType::settlement, s},
                          Participant{"site", EntityType::site, v.site}};
        e.values = {l, realms_on(ctx, l, c).empty() ? 0 : 1, (s + ctx.year()) % 3};
        e.causes = {std::min(t.founding_event, v.event), std::max(t.founding_event, v.event)};
        if (e.causes[0] == e.causes[1]) {
            e.causes.pop_back();
        }
        (void)ctx.append(e);
        ++stats_.landfalls;
    }
}

// 7.4.
bool RoadsSubsystem::try_sea(StepContext& ctx, const Candidate& c) {
    std::int64_t hb = 0, hp = 0, dist = 0;
    for (const auto& [site, h] : harbours_) {
        if (h.civ != c.builder) {
            continue;
        }
        for (const auto& [site2, h2] : harbours_) {
            if (h2.civ != c.partner) {
                continue;
            }
            const auto it = std::find_if(h.lanes.begin(), h.lanes.end(),
                                         [&](const auto& l) { return l.first == h2.region; });
            if (it != h.lanes.end()) {
                hb = site;
                hp = site2;
                dist = it->second;
                break;
            }
        }
        if (hb != 0) {
            break;
        }
    }
    if (hb == 0 || !budget(ctx, c.builder, 1)) {
        return false;
    }
    const Harbour& from = harbours_.at(hb);
    const Harbour& to = harbours_.at(hp);
    State& state = ctx.state();
    const RelationKey key{static_cast<std::int64_t>(EntityType::site), hb, static_cast<std::int64_t>(EntityType::site),
                          hp, "sea_route"};
    if (state.relations().count(key) != 0) {
        return false;
    }
    EventSpec e = point_event(ctx, "sea_route_opened", from.region, from.town);
    e.participants = {civ_role("builder", c.builder), civ_role("partner", c.partner),
                      Participant{"from", EntityType::settlement, from.town},
                      Participant{"to", EntityType::settlement, to.town}, Participant{"site", EntityType::site, hb},
                      Participant{"site", EntityType::site, hp}};
    e.values = {dist, (hb + ctx.year()) % 3};
    std::vector<std::int64_t> causes{c.cause, from.event, to.event};
    std::stable_sort(causes.begin(), causes.end());
    causes.erase(std::unique(causes.begin(), causes.end()), causes.end());
    e.causes = causes;
    const std::int64_t ev = ctx.append(e);
    state.open_relation(key, ev);
    Route r;
    r.opened = ev;
    r.year = ctx.year();
    r.way = 2;
    r.motive = 0;
    r.builder = c.builder;
    r.partner = c.partner;
    r.from = from.town;
    r.to = to.town;
    r.from_site = hb;
    r.to_site = hp;
    routes_.emplace(ev, std::move(r));
    ++stats_.sea_routes;
    relations_->credit(state.civ(c.builder).race, state.civ(c.partner).race, tuning_.road_memory, ev);
    return true;
}

}  // namespace worldgen::history
