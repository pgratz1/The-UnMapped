// The faiths of the pantheon (spec docs/specs/fa-02-faiths.md): the spread
// links (4), the vassal's lean to its overlord's faith (5.1), the change of
// faith (5.2), hidden worship in towns opened by a suppression (6), its
// endings (7.1) and its uncovering (7.2).
//
// The open hidden_in rows are mirrored in hidden_ (an ordered map); keys are
// copied before any row is closed, and relations are opened and closed
// outside loops over State::relations() (16).

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "conflict_internal.hpp"
#include "pantheon_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/monsters.hpp"
#include "worldgen/history/pantheon.hpp"

namespace worldgen::history {

using namespace conflict_detail;
using namespace pantheon_detail;

namespace {

constexpr std::int64_t FACTION_TYPE = static_cast<std::int64_t>(EntityType::faction);
constexpr std::int64_t CIV_TYPE = static_cast<std::int64_t>(EntityType::civilization);
constexpr std::int64_t SETTLEMENT_TYPE = static_cast<std::int64_t>(EntityType::settlement);

RelationKey faith_key(std::int64_t k, std::int64_t c) {
    return RelationKey{FACTION_TYPE, k, CIV_TYPE, c, "faith_of"};
}

RelationKey hidden_key(std::int64_t k, std::int64_t u) {
    return RelationKey{FACTION_TYPE, k, SETTLEMENT_TYPE, u, "hidden_in"};
}

bool quiet(const StepContext& ctx) noexcept {
    return ctx.step() == Step::q4;
}

// Q4: min(1000, p x L).
std::int64_t over_step(const StepContext& ctx, std::int64_t p) {
    return quiet(ctx) ? std::min<std::int64_t>(1000, checked_mul(p, ctx.years())) : p;
}

// 1: one link of the factor chain.
std::int64_t factor(std::int64_t p, std::int64_t f) {
    return std::min<std::int64_t>(1000000, floor_div(checked_mul(p, f), 1000));
}

// FA-05 7 item 1: FA-02's fallback, the `steady` entry t[0].
std::int64_t temper_factor(std::int64_t tau, const std::array<std::int64_t, 5>& t) {
    return temper_or(tau, t, t[0]);  // -1: steady
}

}  // namespace

// --- 4: the link list --------------------------------------------------------------------------------------

std::vector<PantheonSubsystem::Link> PantheonSubsystem::links(std::int64_t a) const {
    std::vector<Link> out;
    if (alliances_ != nullptr) {
        for (const auto& [c, ev] : alliances_->partners(a)) {  // ascending, the alliance's event first
            out.push_back(Link{c, ev});
        }
    }
    if (vassals_ != nullptr && tuning_.vassal_faith == 1) {
        const auto add_link = [&out](std::int64_t c, std::int64_t ev) {
            if (c == 0 || std::any_of(out.begin(), out.end(), [c](const Link& l) { return l.civ == c; })) {
                return;  // a partner keeps the partner's event
            }
            out.push_back(Link{c, ev});
        };
        if (const std::int64_t o = vassals_->overlord(a); o != 0) {
            add_link(o, vassals_->bond_event(a));
        }
        for (const std::int64_t v : vassals_->vassals(a)) {
            add_link(v, vassals_->bond_event(v));
        }
        std::stable_sort(out.begin(), out.end(), [](const Link& x, const Link& y) { return x.civ < y.civ; });
    }
    return out;
}

std::int64_t PantheonSubsystem::overlord_faith(std::int64_t c) const {
    if (vassals_ == nullptr || tuning_.vassal_faith != 1) {
        return 0;
    }
    const std::int64_t o = vassals_->overlord(c);
    if (o == 0) {
        return 0;
    }
    const auto f = faith_of_.find(o);
    return f != faith_of_.end() ? f->second.first : 0;
}

// 1: hostile(k, c).
bool PantheonSubsystem::hostile(const StepContext& ctx, std::int64_t k, std::int64_t c) const {
    const std::int64_t g = cults_[static_cast<std::size_t>(k - 1)].god;
    if (opposed_camps(god(g).camp, civ_camp(ctx, c))) {
        return true;
    }
    const auto f = faith_of_.find(c);
    if (f == faith_of_.end()) {
        return false;
    }
    const std::int64_t other_god = cults_[static_cast<std::size_t>(f->second.first - 1)].god;
    return opposed_camps(god(other_god).camp, god(g).camp);
}

// P5-08 6.9, FA-02 5.2 item 5: every god of the camp opposed to g's,
// ascending, then c's creator when its camp differs from g's and it was not
// in that list, each -rival_faith_points.
void PantheonSubsystem::creator_and_rivals(const StepContext& ctx, std::int64_t g, std::int64_t c, std::int64_t ev) {
    const std::int64_t y = ctx.event_year(ev);
    const std::int64_t camp_g = god(g).camp;
    std::int64_t creator = 0;
    for (const GodState& x : gods_) {
        creator = x.race == ctx.state().civ(c).race ? x.id : creator;
    }
    bool creator_done = false;
    std::vector<std::int64_t> rivals;
    for (const GodState& x : gods_) {
        if (opposed_camps(x.camp, camp_g)) {
            rivals.push_back(x.id);
            creator_done = creator_done || x.id == creator;
        }
    }
    for (const std::int64_t x : rivals) {
        add(x, c, -tuning_.rival_faith_points, ev, y);
    }
    if (creator != 0 && !creator_done && god(creator).camp != camp_g) {
        add(creator, c, -tuning_.rival_faith_points, ev, y);
    }
}

// --- 5.2: the change of faith ----------------------------------------------------------------------------

bool PantheonSubsystem::change_faith(StepContext& ctx, std::int64_t k, std::int64_t c) {
    if (tuning_.convert_permille == 0 || sites_ == nullptr) {
        return false;  // 0: no change of faith (no draw)
    }
    const auto f = faith_of_.find(c);
    if (f == faith_of_.end()) {
        return false;
    }
    const std::int64_t former = f->second.first;
    if (former == k || faith_moved_.count(c) != 0) {
        return false;  // condition 1
    }
    const std::int64_t y = ctx.year();
    const auto since = faith_since_.find(c);
    if (since == faith_since_.end() || y - since->second < tuning_.convert_min_years) {
        return false;  // condition 2
    }
    const State& state = ctx.state();
    const std::int64_t capital = state.civ(c).capital;
    if (capital == 0 || !standing(state.settlement(capital)) || !ctx.visible(state.settlement(capital))) {
        return false;  // condition 3
    }
    const std::int64_t g = cults_[static_cast<std::size_t>(k - 1)].god;
    const std::int64_t g_former = cults_[static_cast<std::size_t>(former - 1)].god;
    const std::int64_t r = regard(g, c);
    if (r < tuning_.convert_regard || r < checked_add(regard(g_former, c), tuning_.convert_margin)) {
        return false;  // condition 4
    }
    const bool lean = overlord_faith(c) == k;
    std::int64_t p = factor(tuning_.convert_permille, temper_factor(temper_of(c), tuning_.temper_convert_permille));
    if (lean) {
        p = factor(p, tuning_.overlord_faith_permille);
    }
    p = over_step(ctx, std::min<std::int64_t>(p, 1000));
    if (!chance_pm(ctx.draw(keys_[CONVERT], word(k), word(c), 0), p)) {
        return false;
    }
    // 1. The temple at the capital when it has none.
    const Settlement& t = state.settlement(capital);
    const std::int64_t s = has_open_temple(capital) ? 0 : sites_->next_site_id();
    std::string temple;
    if (s != 0) {
        temple = place_name(ctx, state.civ(c).culture, "temple_forms", keys_[SITE_NAME], s, g);
    }
    // 2. The event.
    const std::int64_t bond = lean ? vassals_->bond_event(c) : 0;
    EventSpec e = point_event(ctx, "faith_changed", t.region, capital);
    e.participants = {civ_role("civilization", c), Participant{"faction", EntityType::faction, k},
                      Participant{"god", EntityType::god, g}, Participant{"former", EntityType::faction, former},
                      Participant{"former_god", EntityType::god, g_former}};
    if (s != 0) {
        e.participants.push_back(Participant{"site", EntityType::site, s});
    }
    e.values = {lean ? 1 : 0, (c + k) % 3};
    e.causes = {cult_in_.at({k, c}), f->second.second};
    if (bond != 0) {
        e.causes.push_back(bond);
    }
    std::stable_sort(e.causes.begin(), e.causes.end());
    e.causes.erase(std::unique(e.causes.begin(), e.causes.end()), e.causes.end());
    const std::int64_t ev = ctx.append(e);
    // 3. The rows: the former faith stays a cult in c.
    ctx.state().close_relation(faith_key(former, c), ev);
    faith_of_[c] = {k, ev};
    faith_since_[c] = ctx.event_year(ev);
    latest_[{k, c}] = ev;
    latest_[{former, c}] = ev;
    ctx.state().open_relation(faith_key(k, c), ev);
    // 4. The temple.
    if (s != 0) {
        MonstersSubsystem::SiteSpec spec;
        spec.id = s;
        spec.kind = 6;
        spec.name = std::move(temple);
        spec.region = t.region;
        spec.x = t.x;
        spec.y = t.y;
        spec.settlement = capital;
        spec.founder_civ = c;
        spec.origin_year = y;
        spec.origin_event = ev;
        sites_->open_site(spec);
        temples_.push_back(Temple{s, k, capital, c, ev, true});
    }
    // 5. Regard.
    add(g, c, tuning_.faith_points, ev, y);
    creator_and_rivals(ctx, g, c, ev);
    add(g_former, c, -tuning_.forsake_points, ev, y);
    // 6. Moved.
    faith_moved_.insert(c);
    stats_.changed += 1;
    return true;
}

// --- 6: going under ---------------------------------------------------------------------------------------

void PantheonSubsystem::go_under(StepContext& ctx, std::int64_t k, std::int64_t c, std::int64_t event,
                                 const std::vector<std::int64_t>& temple_towns) {
    const Cult& cult = cults_[static_cast<std::size_t>(k - 1)];
    if (cult.status == 3 || tuning_.hidden_towns_max == 0) {
        return;
    }
    if (!chance_pm(ctx.draw(keys_[GO_UNDER], word(k), word(c), 0), tuning_.hidden_permille)) {
        return;
    }
    const State& state = ctx.state();
    const auto eligible = [&](std::int64_t u) {
        const Settlement& s = state.settlement(u);
        return s.owner_civ == c && standing(s) && ctx.visible(s) && hidden_.count({k, u}) == 0;
    };
    std::vector<std::int64_t> towns;
    for (const std::int64_t u : temple_towns) {  // ascending temple site
        if (eligible(u) && std::find(towns.begin(), towns.end(), u) == towns.end()) {
            towns.push_back(u);
        }
    }
    std::vector<std::int64_t> rest;
    const std::int64_t ns = settlement_count(state);
    for (std::int64_t u = 1; u <= ns; ++u) {
        if (eligible(u) && std::find(towns.begin(), towns.end(), u) == towns.end()) {
            rest.push_back(u);
        }
    }
    std::stable_sort(rest.begin(), rest.end(), [&state](std::int64_t a, std::int64_t b) {
        const std::int64_t pa = state.settlement(a).population;
        const std::int64_t pb = state.settlement(b).population;
        return pa != pb ? pa > pb : a < b;
    });
    towns.insert(towns.end(), rest.begin(), rest.end());
    const std::int64_t g = cult.god;
    std::int64_t n = 0;
    for (const std::int64_t u : towns) {
        if (n >= tuning_.hidden_towns_max) {
            break;
        }
        if (quiet(ctx) && ctx.quiet_events_left(c) <= 0) {
            break;
        }
        const Settlement& s = state.settlement(u);
        EventSpec e = point_event(ctx, "cult_hidden", s.region, u);
        e.participants = {Participant{"faction", EntityType::faction, k}, Participant{"god", EntityType::god, g},
                          civ_role("civilization", c), Participant{"settlement", EntityType::settlement, u}};
        e.values = {(k + u) % 3};
        e.causes = {event};
        const std::int64_t ev = ctx.append(e);
        hidden_[{k, u}] = ev;
        ctx.state().open_relation(hidden_key(k, u), ev);
        stats_.gone_under += 1;
        ++n;
    }
    rebuild_hidden_index();
}

// --- 7.1: hidden endings -------------------------------------------------------------------------------------

void PantheonSubsystem::close_hidden(StepContext& ctx, std::int64_t k, std::int64_t u, std::int64_t event) {
    ctx.state().close_relation(hidden_key(k, u), event);
    hidden_.erase({k, u});
    rebuild_hidden_index();
}

void PantheonSubsystem::rebuild_hidden_index() {
    hidden_by_settlement_.clear();
    for (const auto& [key, ev] : hidden_) {  // ascending (k, u): each list ascends
        (void)ev;
        hidden_by_settlement_[key.second].push_back(key.first);
    }
}

void PantheonSubsystem::hidden_endings(StepContext& ctx) {
    if (hidden_.empty()) {
        return;
    }
    std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::int64_t>> rows(hidden_.begin(), hidden_.end());
    const State& state = ctx.state();
    for (const auto& [key, opened] : rows) {
        const auto [k, u] = key;
        const Settlement& s = state.settlement(u);
        std::int64_t ev = 0;
        if (!standing(s)) {
            ev = s.ruin_event;  // 1. the town fell
            if (ev == 0) {  // FA-05 7 item 3 (FA-02 audit A3)
                throw FatalError("history: pantheon: hidden row in a fallen town with no ruin event");
            }
        } else if (const std::int64_t o = s.owner_civ; o != 0 && cult_in(k, o)) {
            ev = std::max(s.owner_event, cult_in_.at({k, o}));  // 2. open worship
        }
        if (ev == 0 || ev < opened) {
            continue;  // stays, or an ending event older than the row waits
        }
        close_hidden(ctx, k, u, ev);
    }
}

// --- 7.2: uncovering -----------------------------------------------------------------------------------------

void PantheonSubsystem::uncoverings(StepContext& ctx) {
    if (hidden_.empty() || tuning_.uncover_permille == 0 || sites_ == nullptr) {
        return;  // 0: none (no draw)
    }
    std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::int64_t>> rows(hidden_.begin(), hidden_.end());
    const State& state = ctx.state();
    const std::int64_t y = ctx.year();
    for (const auto& [key, opened] : rows) {
        const auto [k, u] = key;
        const Settlement& s = state.settlement(u);
        const std::int64_t o = s.owner_civ;
        if (!alive_visible(ctx, o) || !standing(s) || !ctx.visible(s) || !hostile(ctx, k, o) ||
            y - ctx.event_year(opened) < tuning_.uncover_min_years) {
            continue;
        }
        if (quiet(ctx) && ctx.quiet_events_left(o) <= 0) {
            continue;  // no draw
        }
        const std::int64_t p = over_step(
            ctx, std::min<std::int64_t>(1000, factor(tuning_.uncover_permille,
                                                     temper_factor(temper_of(o), tuning_.temper_suppress_permille))));
        if (!chance_pm(ctx.draw(keys_[UNCOVER], word(k), word(u), 0), p)) {
            continue;
        }
        const Cult& cult = cults_[static_cast<std::size_t>(k - 1)];
        const std::int64_t g = cult.god;
        const std::int64_t r = s.region;
        // r2: the faithful join the following's open kind 7 site of smallest
        // id in r (its sanctum or a refuge), else make a new refuge at r's
        // free height cell (no draw), else scatter.
        std::int64_t joined = 0;
        if (cult.status == 2 && cult.sanctum != 0) {
            if (const auto b = sites_->site_brief(cult.sanctum); b && b->open && b->region == r) {
                joined = cult.sanctum;
            }
        }
        for (const auto& [site, f] : refuges_) {  // ascending site
            if (f != k || (joined != 0 && site > joined)) {
                continue;
            }
            if (const auto b = sites_->site_brief(site); b && b->open && b->region == r) {
                joined = site;
                break;
            }
        }
        std::int64_t refuge = joined != 0 ? 2 : 0;
        std::int64_t site_id = joined;
        std::optional<MonstersSubsystem::HeightCell> cell;
        std::string name;
        if (joined == 0) {
            cell = sites_->height_cell(ctx, r);
            if (cell) {
                refuge = 1;
                site_id = sites_->next_site_id();
                name = place_name(ctx, state.civ(o).culture, "sanctum_forms", keys_[SITE_NAME], site_id, g);
            }
        }
        EventSpec e = point_event(ctx, "cult_uncovered", r, u);
        e.participants = {Participant{"faction", EntityType::faction, k}, Participant{"god", EntityType::god, g},
                          civ_role("civilization", o), Participant{"settlement", EntityType::settlement, u}};
        if (site_id != 0) {
            e.participants.push_back(Participant{"site", EntityType::site, site_id});
        }
        e.values = {(u + o) % 3, refuge};
        e.causes = {opened};
        const std::int64_t ev = ctx.append(e);
        close_hidden(ctx, k, u, ev);
        if (refuge == 1) {
            MonstersSubsystem::SiteSpec spec;
            spec.id = site_id;
            spec.kind = 7;
            spec.name = std::move(name);
            spec.region = r;
            spec.x = cell->x;
            spec.y = cell->y;
            spec.settlement = 0;
            spec.founder_civ = o;
            spec.origin_year = y;
            spec.origin_event = ev;
            sites_->open_site(spec);
            refuges_[site_id] = k;
        }
        add(g, o, -tuning_.suppress_points, ev, y);
        stats_.uncovered += 1;
    }
}

// --- 2.2: the hidden reads -----------------------------------------------------------------------------------

std::vector<std::int64_t> PantheonSubsystem::hidden_in(std::int64_t settlement) const {
    const auto it = hidden_by_settlement_.find(settlement);
    if (it == hidden_by_settlement_.end()) {
        return {};
    }
    return it->second;
}

}  // namespace worldgen::history
