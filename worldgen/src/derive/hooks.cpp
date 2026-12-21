// Stage P6-07 hooks (spec docs/specs/p6-07-quest-hooks.md 3 to 9): the
// shared lookups (HookFacts), the data and tuning, the duplicates and caps of
// 5.6 and 7.1, T25 and the floor of 7.2, the order of 9.2, and the stage,
// which writes the five tables and the meta keys of 9.3.

#include "worldgen/derive/hooks.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/hooks_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/places.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/stages/creatures.hpp"
#include "worldgen/stages/hooks.hpp"
#include "worldgen/stages/sites.hpp"

namespace worldgen::derive {

namespace hooks_detail {

void fail(const std::string& what) {
    throw FatalError("hooks: " + what);
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

// --- HookFacts -------------------------------------------------------------------------------

HookFacts::HookFacts(const HooksInput& input) : in(input) {
    check_place_world(place_world());  // 10.1: the key order before the first lookup
    check_hooks_input(in);             // P6-07b A3
    for (const db::EventRow& e : in.events) {
        of_kind_[e.kind].push_back(e.id);  // ascending id
    }
    for (const db::EventParticipantRow& p : in.event_participants) {  // ascending (event, seq)
        std::vector<std::int64_t>& v = of_entity_[{p.entity_type, p.entity_id}];
        if (v.empty() || v.back() != p.event) {
            v.push_back(p.event);
        }
    }
    for (const db::EventCauseRow& c : in.event_causes) {  // ascending (event, cause)
        caused_by_[c.cause].push_back(c.event);
    }
    for (auto& [cause, events] : caused_by_) {
        std::stable_sort(events.begin(), events.end());
        events.erase(std::unique(events.begin(), events.end()), events.end());
    }
    for (const db::RelationRow& r : in.relations) {  // table order
        relations_[r.kind].push_back(&r);
    }
    for (const db::SettlementRow& u : in.settlements) {
        if (!u.ruined_year) {
            standing_.push_back(u.id);
        }
    }
    for (std::size_t i = 0; i < in.artifact_holdings.size();) {  // ascending (artifact, seq)
        std::size_t j = i;
        while (j < in.artifact_holdings.size() && in.artifact_holdings[j].artifact == in.artifact_holdings[i].artifact) {
            ++j;
        }
        holdings_[in.artifact_holdings[i].artifact] = {i, j};
        i = j;
    }
    std::set<std::int64_t> prize_sites;
    for (const db::DungeonPrizeRow& p : in.dungeon_prizes) {  // ascending id
        prize_sites.insert(p.site);
        if (p.kind == 1) {
            prize_site_.emplace(p.ref, p.site);  // the smallest prize id stays
        }
    }
    prize_sites_.assign(prize_sites.begin(), prize_sites.end());
    const std::int64_t k136 = kind("order_founded"), k138 = kind("order_seat_lost");
    const std::int64_t k132 = kind("guild_founded"), k135 = kind("guild_house_moved");
    std::vector<std::int64_t> learning_kinds;
    for (const db::GuildKindRow& g : in.guild_kinds) {
        if (g.key == "college" || g.key == "coven") {
            learning_kinds.push_back(g.id);
        }
    }
    for (const db::FactionRow& x : in.factions) {
        if (x.kind == 2 && std::find(learning_kinds.begin(), learning_kinds.end(), x.subkind) != learning_kinds.end()) {
            learning_guilds_.push_back(x.id);
        }
    }
    for (const db::SiteRow& s : in.sites) {  // ascending id
        const std::int64_t k = event_kind(s.origin_event);
        if (s.kind == 9 && (k == k136 || k == k138)) {
            const std::int64_t o = role_first(s.origin_event, "order");
            if (o != 0) {
                last_seat_[o] = s.id;  // the largest id stays
            }
        } else if (s.kind == 8 && (k == k132 || k == k135) && site_open(s.id)) {
            const std::int64_t g = role_first(s.origin_event, "guild");
            if (g != 0) {
                houses_.emplace(g, s.id);  // the smallest id stays
            }
        }
    }
    for (const std::int64_t id : of_kind(kind("bearer_corrupted"))) {
        const std::int64_t a = role_first(id, "artifact");
        if (a != 0) {
            ++bearer_corruptions_[a];
        }
    }
}

PlaceWorld HookFacts::place_world() const {
    return PlaceWorld{in.settlements, in.civilizations, in.events, in.event_participants, in.sites, in.derived_sites};
}

std::int64_t HookFacts::kind(std::string_view key) {
    const history::KindDef* d = history::compiled_event_catalogue().find(key);
    if (d == nullptr) {
        fail("the event catalogue has no kind " + std::string(key));
    }
    return d->id;
}

std::int64_t HookFacts::event_kind(std::int64_t id) const {
    const db::EventRow* e = event(id);
    return e != nullptr ? e->kind : 0;
}

std::int64_t HookFacts::role_first(const db::EventRow& e, std::string_view role) const {
    return first_in_role(in.event_participants, e, role);
}

std::int64_t HookFacts::role_first(std::int64_t event_id, std::string_view role) const {
    const db::EventRow* e = event(event_id);
    return e != nullptr ? role_first(*e, role) : 0;
}

bool HookFacts::names(const db::EventRow& e, std::string_view role, std::int64_t id) const {
    const history::KindDef* k = history::compiled_event_catalogue().find_id(e.kind);
    const history::RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
    if (r == nullptr) {
        return false;
    }
    const auto lo = std::lower_bound(in.event_participants.begin(), in.event_participants.end(), e.id,
                                     [](const db::EventParticipantRow& p, std::int64_t x) { return p.event < x; });
    for (auto it = lo; it != in.event_participants.end() && it->event == e.id; ++it) {
        if (it->role == r->seq && it->entity_id == id) {
            return true;
        }
    }
    return false;
}

std::int64_t HookFacts::value(const db::EventRow& e, std::string_view key) const {
    const history::KindDef* k = history::compiled_event_catalogue().find_id(e.kind);
    const std::int64_t seq = k != nullptr ? k->value_seq(key) : 0;
    if (seq == 0) {
        return 0;
    }
    const auto it = std::lower_bound(in.event_values.begin(), in.event_values.end(), std::make_pair(e.id, seq),
                                     [](const db::EventValueRow& v, const std::pair<std::int64_t, std::int64_t>& x) {
                                         return std::make_pair(v.event, v.seq) < x;
                                     });
    return it != in.event_values.end() && it->event == e.id && it->seq == seq ? it->value : 0;
}

const std::vector<std::int64_t>& HookFacts::of_kind(std::int64_t k) const {
    const auto it = of_kind_.find(k);
    return it == of_kind_.end() ? empty_ : it->second;
}

const std::vector<std::int64_t>& HookFacts::of_entity(std::int64_t type, std::int64_t id) const {
    const auto it = of_entity_.find({type, id});
    return it == of_entity_.end() ? empty_ : it->second;
}

const std::vector<std::int64_t>& HookFacts::caused_by(std::int64_t cause) const {
    const auto it = caused_by_.find(cause);
    return it == caused_by_.end() ? empty_ : it->second;
}

const std::vector<const db::RelationRow*>& HookFacts::relations(std::string_view k) const {
    const auto it = relations_.find(k);
    return it == relations_.end() ? empty_rel_ : it->second;
}

bool HookFacts::live(std::int64_t civ) const {
    const db::CivilizationRow* c = by_id(in.civilizations, civ);
    return c != nullptr && !c->ended_year;
}

bool HookFacts::alive(std::int64_t figure) const {
    const db::FigureRow* g = by_id(in.figures, figure);
    return g != nullptr && !g->died;
}

bool HookFacts::not_ended(std::int64_t faction) const {
    const db::FactionRow* x = by_id(in.factions, faction);
    return x != nullptr && !x->ended_year;
}

bool HookFacts::stands(std::int64_t settlement) const {
    const db::SettlementRow* u = by_id(in.settlements, settlement);
    return u != nullptr && !u->ruined_year;
}

bool HookFacts::site_open(std::int64_t site) const {
    return site_open_at_end(place_world(), site);
}

bool HookFacts::living_monster(std::int64_t monster) const {
    const db::MonsterRow* m = by_id(in.monsters, monster);
    return m != nullptr && !m->died;
}

bool HookFacts::giver_ok(std::int64_t type, std::int64_t id) const {
    switch (type) {
        case T_CIV: return live(id);
        case T_SETTLEMENT: return stands(id);
        case T_FIGURE: return alive(id);
        case T_FACTION: return not_ended(id);
        default: return false;
    }
}

std::int64_t HookFacts::cap(std::int64_t civ) const {
    const db::CivilizationRow* c = by_id(in.civilizations, civ);
    return c != nullptr && c->capital != 0 && stands(c->capital) ? c->capital : 0;
}

Place HookFacts::seat(std::int64_t civ) const {
    const std::int64_t u = cap(civ);
    if (u != 0) {
        return settlement_place(u);
    }
    const db::CivilizationRow* c = by_id(in.civilizations, civ);
    return region_place(c != nullptr ? c->home_region : 0);
}

Place HookFacts::site_place(std::int64_t site) const {
    if (const db::SiteRow* s = by_id(in.sites, site)) {
        return Place{s->id, s->settlement, s->region, s->x, s->y};
    }
    if (const db::DerivedSiteRow* d = by_id(in.derived_sites, site)) {
        return Place{d->id, d->settlement, d->region, d->x, d->y};
    }
    fail("site s" + num(site) + " does not exist");
}

Place HookFacts::settlement_place(std::int64_t settlement) const {
    const db::SettlementRow* u = by_id(in.settlements, settlement);
    if (u == nullptr) {
        fail("settlement u" + num(settlement) + " does not exist");
    }
    return Place{0, u->id, u->region, u->x, u->y};
}

Place HookFacts::region_place(std::int64_t region_id) const {
    const db::RegionRow* r = region(region_id);
    if (r == nullptr) {
        fail("region r" + num(region_id) + " does not exist");
    }
    return Place{0, 0, r->id, r->seed_x, r->seed_y};
}

bool HookFacts::site_exists(std::int64_t site) const {
    return by_id(in.sites, site) != nullptr || by_id(in.derived_sites, site) != nullptr;
}

std::int64_t HookFacts::d2(std::int64_t ax, std::int64_t ay, std::int64_t bx, std::int64_t by) {
    const std::int64_t dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}

std::int64_t HookFacts::nearest_town(const Place& p, std::int64_t exclude) const {
    std::int64_t best = 0, best_d = 0;
    for (const std::int64_t id : standing_) {  // ascending id: a tie keeps the smaller
        if (id == exclude) {
            continue;
        }
        const db::SettlementRow* u = by_id(in.settlements, id);
        const std::int64_t dd = d2(u->x, u->y, p.x, p.y);
        if (best == 0 || dd < best_d) {
            best = id;
            best_d = dd;
        }
    }
    return best;
}

std::int64_t HookFacts::ruler_at_end(std::int64_t civ) const {
    for (const db::RelationRow* r : relations("ruled")) {
        if (!r->until && r->a_type == T_FIGURE && r->b_type == T_CIV && r->b_id == civ) {
            return r->a_id;
        }
    }
    return 0;
}

std::span<const db::ArtifactHoldingRow> HookFacts::holdings(std::int64_t artifact) const {
    const auto it = holdings_.find(artifact);
    if (it == holdings_.end()) {
        return {};
    }
    return in.artifact_holdings.subspan(it->second.first, it->second.second - it->second.first);
}

const db::ArtifactHoldingRow* HookFacts::open_holding(std::int64_t artifact) const {
    for (const db::ArtifactHoldingRow& h : holdings(artifact)) {
        if (!h.to_year) {
            return &h;
        }
    }
    return nullptr;
}

std::int64_t HookFacts::artifact_class(std::int64_t artifact) const {
    const db::ArtifactRow* a = by_id(in.artifacts, artifact);
    const db::ArtifactKindRow* k = a != nullptr ? by_id(in.artifact_kinds, a->kind) : nullptr;
    return k != nullptr ? k->artifact_class : 0;
}

std::int64_t HookFacts::prize_site(std::int64_t artifact) const {
    const auto it = prize_site_.find(artifact);
    return it == prize_site_.end() ? 0 : it->second;
}

const db::DungeonTableRow* HookFacts::dungeon(std::int64_t site) const {
    const auto it = std::lower_bound(in.dungeons.begin(), in.dungeons.end(), site,
                                     [](const db::DungeonTableRow& d, std::int64_t s) { return d.site < s; });
    return it != in.dungeons.end() && it->site == site ? &*it : nullptr;
}

std::vector<const db::DungeonPrizeRow*> HookFacts::prizes_of(std::int64_t site) const {
    std::vector<const db::DungeonPrizeRow*> out;
    for (const db::DungeonPrizeRow& p : in.dungeon_prizes) {
        if (p.site == site) {
            out.push_back(&p);
        }
    }
    return out;
}

std::int64_t HookFacts::rest(std::int64_t figure) const {
    const auto it = std::lower_bound(in.resting.begin(), in.resting.end(), std::make_pair(figure, std::int64_t{0}));
    return it != in.resting.end() && it->first == figure ? it->second : 0;
}

std::int64_t HookFacts::last_seat(std::int64_t order) const {
    const auto it = last_seat_.find(order);
    return it == last_seat_.end() ? 0 : it->second;
}

std::int64_t HookFacts::house(std::int64_t guild) const {
    const auto it = houses_.find(guild);
    return it == houses_.end() ? 0 : it->second;
}

std::int64_t HookFacts::race_side(std::int64_t race) const {
    const db::RaceRow* r = by_id(in.races, race);
    if (r == nullptr) {
        return 0;
    }
    return r->camp == 2 ? 2 : 1;
}

std::int64_t HookFacts::bearer_corruptions(std::int64_t artifact) const {
    const auto it = bearer_corruptions_.find(artifact);
    return it == bearer_corruptions_.end() ? 0 : it->second;
}

bool HookFacts::in_force_at(const db::RelationRow& r, std::int64_t x) {
    return r.since_event < x && (!r.until || r.until_event > x);
}

}  // namespace hooks_detail

namespace {

// P6-07b A3: rows ascending by `key` (strictly when `strict`).
template <class Row, class KeyFn>
void require_order(std::span<const Row> rows, std::string_view table, bool strict, const KeyFn& key) {
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const auto a = key(rows[i - 1]), b = key(rows[i]);
        if (strict ? !(a < b) : (b < a)) {
            hooks_detail::fail("input " + std::string(table) + " rows are not in key order");
        }
    }
}

}  // namespace

void check_hooks_input(const HooksInput& in) {
    const auto id = [](const auto& r) { return r.id; };
    require_order(in.figures, "figure", true, id);
    require_order(in.factions, "faction", true, id);
    require_order(in.monsters, "monster", true, id);
    require_order(in.monster_kinds, "monster_kind", true, id);
    require_order(in.artifacts, "artifact", true, id);
    require_order(in.artifact_holdings, "artifact_holding", false,
                  [](const db::ArtifactHoldingRow& r) { return r.artifact; });
    require_order(in.artifact_kinds, "artifact_kind", true, id);
    require_order(in.books, "book", true, id);
    require_order(in.regions, "region", true, id);
    require_order(in.races, "race", true, id);
    require_order(in.gods, "god", true, id);
    require_order(in.roads, "road", true, id);
    require_order(in.dungeons, "dungeon", true, [](const db::DungeonTableRow& r) { return r.site; });
    require_order(in.dungeon_prizes, "dungeon_prize", true, id);
    require_order(in.spellbooks, "spellbook", true, id);
    require_order(in.event_values, "event_value", true,
                  [](const db::EventValueRow& r) { return std::make_pair(r.event, r.seq); });
    require_order(in.creature_kinds, "creature_kind", true, id);    // [r2] P6-08a 12a.1
    require_order(in.creature_places, "creature_place", true, id);
}

namespace hooks_detail {

// --- caps, T25 and the floor -----------------------------------------------------------------

namespace {

using Key = std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t>;

Key giver_target(const Candidate& c) {
    return {c.giver_type, c.giver_id, c.target_type, c.target_id};
}

bool rank_less(const Candidate& a, const Candidate& b) {
    return std::make_tuple(a.rank[0], a.rank[1], a.rank[2], a.target_type, a.target_id, a.giver_type, a.giver_id) <
           std::make_tuple(b.rank[0], b.rank[1], b.rank[2], b.target_type, b.target_id, b.giver_type, b.giver_id);
}

// 5.6: one candidate per (giver, target), the largest event id (the first
// scanned on a tie); smallest: the smallest event id (P6-07b 6.5, T23).
std::vector<Candidate> without_duplicates(std::vector<Candidate> cands, bool smallest = false) {
    std::stable_sort(cands.begin(), cands.end(), [smallest](const Candidate& a, const Candidate& b) {
        const Key ka = giver_target(a), kb = giver_target(b);
        if (ka != kb) return ka < kb;
        return smallest ? a.event < b.event : a.event > b.event;
    });
    std::vector<Candidate> out;
    for (Candidate& c : cands) {
        if (out.empty() || giver_target(out.back()) != giver_target(c)) {
            out.push_back(std::move(c));
        }
    }
    return out;
}

// 2: the sites a candidate points at.
std::vector<std::int64_t> points_of(const Candidate& c, std::span<const db::ChronicleRow> chronicles) {
    db::QuestHookRow row;
    row.templ = c.templ;
    row.target_type = c.target_type;
    row.target_id = c.target_id;
    row.site = c.place.site;
    return hook_points_at(row, c.params, chronicles);
}

// The T25 candidate of prize dungeon s (giver resolved); false when N is 0.
bool prize_candidate(const HookFacts& f, std::int64_t s, Candidate& c) {
    const std::vector<const db::DungeonPrizeRow*> ps = f.prizes_of(s);
    const auto q = [](std::int64_t kind) -> std::int64_t { return kind == 1 || kind == 3 ? 0 : kind == 2 ? 1 : 2; };
    const db::DungeonPrizeRow* p = nullptr;
    for (const db::DungeonPrizeRow* x : ps) {  // ascending id
        if (p == nullptr || std::make_tuple(q(x->kind), -x->worth, x->id) < std::make_tuple(q(p->kind), -p->worth, p->id)) {
            p = x;
        }
    }
    c = Candidate{};
    c.templ = 25;
    c.target_type = T_SITE;
    c.target_id = s;
    c.place = f.site_place(s);
    const db::EventRow* e = f.event(p->source_event);
    c.event = p->source_event;
    c.year = e != nullptr ? e->year : 0;
    c.params = {p->id};
    c.rank = {q(p->kind), -p->worth, s};
    if (e == nullptr) {
        return false;  // P6-07b A1: the event does not resolve (hooks.skipped +1)
    }
    const std::int64_t n = f.nearest_town(c.place, 0);
    if (n == 0) {
        return false;
    }
    c.giver_type = T_SETTLEMENT;
    c.giver_id = n;
    c.fallback = 0;
    return true;
}

// P6-07b 6.3: T21's candidates in rank order, one per ruin and one per event;
// the dropped ones are counted in `capped`.
std::vector<Candidate> one_per_ruin(const HookFacts& f, std::vector<Candidate> cands, std::int64_t& capped) {
    std::set<std::int64_t> ruins, events;
    std::vector<Candidate> out;
    for (Candidate& c : cands) {
        const std::int64_t a = c.params.size() > 0 ? c.params[0] : 0, b = c.params.size() > 1 ? c.params[1] : 0;
        const std::int64_t ruin = !f.stands(a) ? a : (!f.stands(b) ? b : 0);
        if ((ruin != 0 && ruins.count(ruin) != 0) || events.count(c.event) != 0) {
            ++capped;
            continue;
        }
        if (ruin != 0) {
            ruins.insert(ruin);
        }
        events.insert(c.event);
        out.push_back(std::move(c));
    }
    return out;
}

// P6-07b 6.4: the factions a row names (its giver of type 7 and every
// parameter of type 7), sorted and unique.
std::vector<std::int64_t> factions_of(const Candidate& c) {
    std::vector<std::int64_t> out;
    if (c.giver_type == T_FACTION && c.giver_id != 0) {
        out.push_back(c.giver_id);
    }
    const HookTemplate* t = hook_template(c.templ);
    for (std::size_t i = 0; t != nullptr && i < t->params.size() && i < c.params.size(); ++i) {
        if (t->params[i].type == T_FACTION && c.params[i] != 0) {
            out.push_back(c.params[i]);
        }
    }
    std::stable_sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// 7.1 with P6-07b 6.4: the candidates of one template, in rank order, kept up
// to its cap and (faction_cap >= 1) while each faction they name has fewer
// than faction_cap regular rows; the rest are counted in `capped` and
// returned in rank order (for T25's floor, which ignores both caps).
std::vector<Candidate> keep_capped(std::vector<Candidate> cands, std::int64_t cap, const HooksTuning& t,
                                   std::map<std::int64_t, std::int64_t>& named, std::vector<Candidate>& rows,
                                   std::int64_t& capped) {
    std::vector<Candidate> beyond;
    std::int64_t kept = 0;
    for (Candidate& c : cands) {
        if (kept >= cap) {
            ++capped;
            beyond.push_back(std::move(c));
            continue;
        }
        const std::vector<std::int64_t> fs = t.faction_cap >= 1 ? factions_of(c) : std::vector<std::int64_t>{};
        const bool refused = std::any_of(fs.begin(), fs.end(), [&](std::int64_t x) {
            const auto it = named.find(x);
            return it != named.end() && it->second >= t.faction_cap;
        });
        if (refused) {
            ++capped;
            beyond.push_back(std::move(c));  // not a row: the floor (P6-07 7.2) may still take it
            continue;
        }
        for (const std::int64_t x : fs) {
            ++named[x];
        }
        ++kept;
        rows.push_back(std::move(c));
    }
    return beyond;
}

// [r2] P6-08a 12a.2: T26, after the floor and outside its counts. One
// candidate per place of a friendly kind, ascending id (the rank); the giver
// N(cell, 0) with fallback 0 (N = 0: skipped); the event the place's, else
// the giver's founding; kept up to the cap, the rest counted in capped.
// [r4] L-18 (c): every T26 candidate after the first that has a giver takes
// the nearest standing town other than the first's giver (same metric and
// tie rule); with no other standing town it keeps the first's.
void creature_sought(const HookFacts& f, std::int64_t cap, HooksRun& out, std::vector<Candidate>& rows) {
    HooksResult& r = out.result;
    std::int64_t kept = 0;
    std::int64_t first_giver = 0;  // [r4] the first candidate's giver
    for (const db::CreaturePlaceTableRow& p : f.in.creature_places) {  // ascending id
        const db::CreatureKindTableRow* k = by_id(f.in.creature_kinds, p.kind);
        if (k == nullptr) {
            fail("creature place p" + num(p.id) + " names a missing kind " + num(p.kind));
        }
        if (k->temper != 3) {
            continue;
        }
        Candidate c;
        c.templ = HOOK_TEMPLATE_CREATURE;
        c.target_type = HOOK_TYPE_CREATURE;
        c.target_id = p.id;
        c.place = p.site != 0 ? f.site_place(p.site) : Place{0, 0, p.region, p.x, p.y};
        const Place at{0, 0, p.region, p.x, p.y};
        std::int64_t n = first_giver != 0 ? f.nearest_town(at, first_giver) : 0;
        if (n == 0) {
            n = f.nearest_town(at, 0);
        }
        if (n == 0) {
            out.holds[HOOK_TEMPLATE_CREATURE].emplace(c.target_type, c.target_id, p.event);
            ++r.skipped;
            continue;
        }
        c.giver_type = T_SETTLEMENT;
        c.giver_id = n;
        c.fallback = 0;
        if (first_giver == 0) {
            first_giver = n;
        }
        c.event = p.event;
        if (c.event == 0) {
            c.event = by_id(f.in.settlements, n)->founding_event;
        }
        const db::EventRow* e = f.event(c.event);
        if (e == nullptr) {
            fail("creature place p" + num(p.id) + ": event " + num(c.event) + " is missing");
        }
        c.year = e->year;
        c.params = {p.kind, k->quest, p.mood, p.site};
        c.rank = {p.id, 0, 0};
        out.holds[HOOK_TEMPLATE_CREATURE].emplace(c.target_type, c.target_id, c.event);
        if (kept >= cap) {
            ++r.capped;
            continue;
        }
        ++kept;
        rows.push_back(std::move(c));
    }
}

}  // namespace

HooksRun run_hooks(const HookFacts& f, std::span<const db::ChronicleRow> chronicles, const HooksTuning& t) {
    HooksRun out;
    HooksResult& r = out.result;
    if (f.in.templates.size() != static_cast<std::size_t>(HOOK_TEMPLATE_COUNT)) {
        fail("the template data holds " + num(static_cast<std::int64_t>(f.in.templates.size())) + " templates, not 26");
    }
    const auto cap_of = [&f](int n) { return f.in.templates[static_cast<std::size_t>(n - 1)].cap; };
    std::vector<Candidate> rows;
    std::map<std::int64_t, std::int64_t> named;  // P6-07b 6.4: faction -> regular rows naming it
    for (int n = 1; n < 25; ++n) {  // 1 to 24, each capped as soon as complete
        TemplateRun run = template_candidates(f, n, t, chronicles, rows);
        r.skipped += run.skipped;
        out.holds[n] = std::move(run.holds);
        const bool oldest = n == 23 && t.books_oldest_first == 1;  // P6-07b 6.5
        std::vector<Candidate> cands = without_duplicates(std::move(run.candidates), oldest);
        std::stable_sort(cands.begin(), cands.end(), rank_less);
        if (n == 21 && t.road_one_per_ruin == 1) {
            cands = one_per_ruin(f, std::move(cands), r.capped);
        }
        keep_capped(std::move(cands), cap_of(n), t, named, rows, r.capped);
    }
    // T25: prize dungeons not pointed at by templates 1 to 24.
    std::set<std::int64_t> pointed;
    for (const Candidate& c : rows) {
        for (const std::int64_t s : points_of(c, chronicles)) pointed.insert(s);
    }
    std::vector<Candidate> talk;
    for (const std::int64_t s : f.prize_dungeons()) {  // ascending site
        if (pointed.count(s) != 0) continue;
        Candidate c;
        const bool ok = prize_candidate(f, s, c);
        out.holds[25].emplace(c.target_type, c.target_id, c.event);
        if (!ok) {
            ++r.skipped;
            continue;
        }
        talk.push_back(std::move(c));
    }
    std::stable_sort(talk.begin(), talk.end(), rank_less);
    const std::vector<Candidate> beyond = keep_capped(std::move(talk), cap_of(25), t, named, rows, r.capped);
    // H6 for T22's floor rows: every chronicle holds.
    for (const db::ChronicleRow& k : chronicles) out.holds[22].emplace(HOOK_TYPE_CHRONICLE, k.id, k.event);

    const auto templates_present = [&rows] {
        std::set<int> s;
        for (const Candidate& c : rows) s.insert(c.templ);
        return static_cast<std::int64_t>(s.size());
    };
    const auto has_template = [&rows](int n) {
        return std::any_of(rows.begin(), rows.end(), [n](const Candidate& c) { return c.templ == n; });
    };
    r.regular_rows = static_cast<std::int64_t>(rows.size());
    r.regular_templates = templates_present();
    if (t.floor == 1) {
        // The next T25 candidate beyond the cap that no row points at yet.
        const auto next_talk = [&]() -> std::optional<Candidate> {
            std::set<std::int64_t> now;
            std::set<std::int64_t> talked;
            for (const Candidate& c : rows) {
                for (const std::int64_t s : points_of(c, chronicles)) now.insert(s);
                if (c.templ == 25) talked.insert(c.target_id);
            }
            for (const Candidate& c : beyond) {
                if (talked.count(c.target_id) == 0 && now.count(c.target_id) == 0) return c;
            }
            return std::nullopt;
        };
        // Step 3's order: chronicles of state 1, (events descending, id), not yet a hook's target.
        std::vector<const db::ChronicleRow*> kept;
        for (const db::ChronicleRow& k : chronicles) {
            if (k.state == CHRONICLE_KEPT) kept.push_back(&k);
        }
        std::stable_sort(kept.begin(), kept.end(), [](const db::ChronicleRow* a, const db::ChronicleRow* b) {
            return std::make_pair(-a->events, a->id) < std::make_pair(-b->events, b->id);
        });
        const auto next_chronicle = [&]() -> std::optional<Candidate> {
            for (const db::ChronicleRow* k : kept) {
                const bool target = std::any_of(rows.begin(), rows.end(), [k](const Candidate& c) {
                    return c.target_type == HOOK_TYPE_CHRONICLE && c.target_id == k->id;
                });
                Candidate c;
                if (!target && chronicle_candidate(f, *k, c)) return c;
            }
            return std::nullopt;
        };
        const auto add = [&](Candidate c) {
            c.floor = 1;
            rows.push_back(std::move(c));
            ++r.floor_added;
        };
        std::int64_t k_now = r.regular_templates;
        if (k_now < t.floor_templates && !has_template(25)) {  // step 1 (i)
            if (std::optional<Candidate> c = next_talk()) {
                add(std::move(*c));
                ++k_now;
            }
        }
        if (k_now < t.floor_templates && !has_template(22)) {  // step 1 (ii)
            if (std::optional<Candidate> c = next_chronicle()) {
                add(std::move(*c));
                ++k_now;
            }
        }
        r.variety_short = std::max<std::int64_t>(0, t.floor_templates - k_now);
        while (static_cast<std::int64_t>(rows.size()) < t.floor_hooks) {  // step 2
            std::optional<Candidate> c = next_talk();
            if (!c) break;
            add(std::move(*c));
        }
        while (static_cast<std::int64_t>(rows.size()) < t.floor_hooks) {  // step 3
            std::optional<Candidate> c = next_chronicle();
            if (!c) break;
            add(std::move(*c));
        }
        r.floor_short = std::max<std::int64_t>(0, t.floor_hooks - static_cast<std::int64_t>(rows.size()));
    }
    creature_sought(f, cap_of(HOOK_TEMPLATE_CREATURE), out, rows);
    // 9.2: ascending (template, target_type, target_id, giver_type, giver_id), ids from 1.
    std::stable_sort(rows.begin(), rows.end(), [](const Candidate& a, const Candidate& b) {
        return std::make_tuple(a.templ, a.target_type, a.target_id, a.giver_type, a.giver_id) <
               std::make_tuple(b.templ, b.target_type, b.target_id, b.giver_type, b.giver_id);
    });
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Candidate& c = rows[i];
        const auto id = static_cast<std::int64_t>(i) + 1;
        r.rows.push_back(db::QuestHookRow{id, c.templ, c.giver_type, c.giver_id, c.target_type, c.target_id,
                                          c.place.site, c.place.settlement, c.place.region, c.place.x, c.place.y,
                                          c.year, c.event, c.fallback, c.floor});
        r.fallback += c.fallback;
        for (std::size_t s = 0; s < c.params.size(); ++s) {
            r.params.push_back(db::QuestHookParamRow{id, static_cast<std::int64_t>(s) + 1, c.params[s]});
        }
    }
    return out;
}

// --- meta ------------------------------------------------------------------------------------

std::optional<std::int64_t> parse_meta_value(const std::optional<std::string>& text, std::int64_t min,
                                             std::int64_t max) {
    if (!text) {
        return std::nullopt;
    }
    const std::optional<std::uint64_t> v = db::parse_canonical_u64(*text);
    if (!v || *v > static_cast<std::uint64_t>(max)) {
        return std::nullopt;
    }
    const auto x = static_cast<std::int64_t>(*v);
    if (x < min) {
        return std::nullopt;
    }
    return x;
}

bool is_count_key(std::string_view key) noexcept {
    return key == META_HOOKS_CAPPED || key == META_HOOKS_FALLBACK || key == META_HOOKS_FLOOR_ADDED ||
           key == META_HOOKS_FLOOR_SHORT || key == META_HOOKS_SKIPPED || key == META_HOOKS_VARIETY_SHORT;
}

std::string_view field_of_key(std::string_view key) {
    if (!key.starts_with(META_HOOKS_PREFIX)) {  // P6-07b A7: a checked strip of the prefix
        fail("meta key " + std::string(key) + " has no prefix " + std::string(META_HOOKS_PREFIX));
    }
    return key.substr(META_HOOKS_PREFIX.size());
}

std::pair<std::int64_t, std::int64_t> meta_range(std::string_view key) {
    if (key.starts_with(META_HOOKS_PREFIX)) {
        for (const HooksField& f : hooks_fields()) {
            if (field_of_key(key) == f.name) {
                return {f.min, f.max};
            }
        }
    }
    return {0, std::numeric_limits<std::int64_t>::max()};
}

bool is_late_key(std::string_view key) noexcept {
    if (!key.starts_with(META_HOOKS_PREFIX)) {
        return false;
    }
    const std::string_view name = key.substr(META_HOOKS_PREFIX.size());
    return std::any_of(hooks_fields().begin(), hooks_fields().end(),
                       [name](const HooksField& f) { return f.late && f.name == name; });
}

void set_meta_field(HooksMeta& m, std::string_view key, std::int64_t v) {
    if (key == META_CHRONICLES_NO_PLACE) m.no_place = v;
    else if (key == META_CHRONICLES_SURVIVED) m.survived = v;
    else if (key == META_HOOKS_CAPPED) m.capped = v;
    else if (key == META_HOOKS_FALLBACK) m.fallback = v;
    else if (key == META_HOOKS_FLOOR_ADDED) m.floor_added = v;
    else if (key == META_HOOKS_FLOOR_SHORT) m.floor_short = v;
    else if (key == META_HOOKS_SKIPPED) m.skipped = v;
    else if (key == META_HOOKS_VARIETY_SHORT) m.variety_short = v;
    else {
        const std::string_view name = field_of_key(key);
        for (const HooksField& f : hooks_fields()) {
            if (name == f.name) {
                m.tuning.*(f.member) = v;
            }
        }
    }
}

}  // namespace hooks_detail

using hooks_detail::by_id;
using hooks_detail::fail;
using hooks_detail::num;

namespace {

constexpr std::array<HooksField, 15> FIELDS = {
    HooksField{"annals", 0, 1, &HooksTuning::annals, false},
    HooksField{"annals_min_years", 0, 12000, &HooksTuning::annals_min_years, false},
    HooksField{"rolls", 0, 1, &HooksTuning::rolls, false},
    HooksField{"roll_min_battles", 1, 1000, &HooksTuning::roll_min_battles, false},
    HooksField{"plunder", 0, 1, &HooksTuning::plunder, false},
    HooksField{"near_cells", 1, 1024, &HooksTuning::near_cells, false},
    HooksField{"claim_years", 0, 12000, &HooksTuning::claim_years, false},
    HooksField{"floor", 0, 1, &HooksTuning::floor, false},
    HooksField{"floor_hooks", 0, 1000, &HooksTuning::floor_hooks, false},
    HooksField{"floor_templates", 0, 25, &HooksTuning::floor_templates, false},
    // P6-07b 7.2: absent = 0, the 0.51.0 rule.
    HooksField{"relic_cast_out_cult", 0, 1, &HooksTuning::relic_cast_out_cult, true},
    HooksField{"lair_raid_first", 0, 1, &HooksTuning::lair_raid_first, true},
    HooksField{"road_one_per_ruin", 0, 1, &HooksTuning::road_one_per_ruin, true},
    HooksField{"faction_cap", 0, 1000, &HooksTuning::faction_cap, true},
    HooksField{"books_oldest_first", 0, 1, &HooksTuning::books_oldest_first, true},
};

}  // namespace

std::span<const HooksField> hooks_fields() noexcept {
    return FIELDS;
}

HooksTuning hooks_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_HOOKS_ID);
    if (d == nullptr) {
        fatal("hooks: tuning: the content has no definition derive.hooks");
    }
    HooksTuning t;
    for (const HooksField& f : FIELDS) {
        t.*(f.member) = d->record.get_int(f.name);
    }
    return t;
}

std::vector<std::string> hooks_meta_keys() {
    std::vector<std::string> keys = {std::string(META_CHRONICLES_NO_PLACE), std::string(META_CHRONICLES_SURVIVED),
                                     std::string(META_HOOKS_CAPPED),        std::string(META_HOOKS_FALLBACK),
                                     std::string(META_HOOKS_FLOOR_ADDED),   std::string(META_HOOKS_FLOOR_SHORT),
                                     std::string(META_HOOKS_SKIPPED),       std::string(META_HOOKS_VARIETY_SHORT)};
    for (const HooksField& f : FIELDS) {
        keys.push_back(std::string(META_HOOKS_PREFIX) + std::string(f.name));
    }
    std::stable_sort(keys.begin(), keys.end());
    return keys;
}

bool hook_form_valid(std::string_view form) noexcept {
    return form == "recover" || form == "clear" || form == "find" || form == "deliver";
}

bool hook_title_valid(std::string_view title) noexcept {
    if (title.empty() || title.size() > 48) {
        return false;
    }
    return std::all_of(title.begin(), title.end(), [](char ch) { return ch >= 0x20 && ch <= 0x7E; });
}

std::vector<HookTemplateData> hook_template_data_from(const data::ContentSet& content) {
    const data::KindContent* kind = content.find_kind(data::QUEST_HOOK_KIND);
    std::vector<HookTemplateData> out;
    for (const HookTemplate& t : hook_templates()) {
        const data::Definition* d = kind != nullptr ? kind->find(t.key) : nullptr;
        if (d == nullptr) {
            fail("template " + std::string(t.key) + " has no data");
        }
        out.push_back(HookTemplateData{t.number, d->record.get_string("title"), d->record.get_string("form"),
                                       d->record.get_int("cap")});
    }
    return out;
}

std::vector<db::QuestTemplateRow> quest_template_rows(std::span<const HookTemplateData> templates) {
    std::vector<db::QuestTemplateRow> out;
    for (const HookTemplate& t : hook_templates()) {
        const HookTemplateData& d = templates[static_cast<std::size_t>(t.number - 1)];
        out.push_back(db::QuestTemplateRow{t.number, std::string(t.key), d.title, d.form, t.cls, t.target_type, d.cap});
    }
    return out;
}

std::vector<db::QuestTemplateParamRow> quest_template_param_rows() {
    std::vector<db::QuestTemplateParamRow> out;
    for (const HookTemplate& t : hook_templates()) {
        for (std::size_t i = 0; i < t.params.size(); ++i) {
            out.push_back(db::QuestTemplateParamRow{t.number, static_cast<std::int64_t>(i) + 1,
                                                    std::string(t.params[i].key), t.params[i].type});
        }
    }
    return out;
}

std::vector<std::int64_t> hook_points_at(const db::QuestHookRow& row, std::span<const std::int64_t> params,
                                         std::span<const db::ChronicleRow> chronicles) {
    std::set<std::int64_t> out;
    if (row.site != 0) out.insert(row.site);
    if (row.target_type == hooks_detail::T_SITE && row.target_id != 0) out.insert(row.target_id);
    if (row.target_type == HOOK_TYPE_CHRONICLE) {
        const db::ChronicleRow* k = by_id(chronicles, row.target_id);
        if (k != nullptr && k->site != 0) out.insert(k->site);
    }
    const HookTemplate* t = hook_template(static_cast<int>(row.templ));
    for (std::size_t i = 0; t != nullptr && i < t->params.size() && i < params.size(); ++i) {
        if (t->params[i].type == hooks_detail::T_SITE && params[i] != 0) out.insert(params[i]);
    }
    return {out.begin(), out.end()};
}

HooksResult derive_hooks(const HooksInput& input, const ChroniclesResult& chronicles, const HooksTuning& t) {
    const hooks_detail::HookFacts facts(input);
    return hooks_detail::run_hooks(facts, chronicles.rows, t).result;
}

}  // namespace worldgen::derive

namespace worldgen::stages {

void run_hooks(StageContext& context) {
    if (context.regions().empty()) {
        derive::hooks_detail::fail("input precondition: no region rows");
    }
    const derive::HooksTuning t = derive::hooks_tuning_from(context.content());
    const std::vector<derive::HookTemplateData> templates = derive::hook_template_data_from(context.content());
    // P6-04's rest(f) through the one function P6-04 uses (resting_places).
    const derive::SitesInput sin = sites_input_from(context);
    const std::vector<std::pair<std::int64_t, std::int64_t>> resting =
        derive::resting_places(sin, context.derived_sites());
    derive::HooksInput in;
    in.end_year = context.history_params().span;
    in.regions = context.regions();
    in.races = context.races();
    in.gods = context.gods();
    in.civilizations = context.civilizations();
    in.settlements = context.settlements();
    in.figures = context.figures();
    in.books = context.books();
    in.factions = context.factions();
    in.guild_kinds = context.guild_kinds();
    in.monsters = context.monsters();
    in.monster_kinds = context.monster_kinds();
    in.artifacts = context.artifacts();
    in.artifact_kinds = context.artifact_kinds();
    in.artifact_holdings = context.artifact_holdings();
    in.sites = context.sites();
    in.derived_sites = context.derived_sites();
    in.events = context.events();
    in.event_participants = context.event_participants();
    in.event_values = context.event_values();
    in.event_causes = context.event_causes();
    in.relations = context.relations();
    in.region_control = context.region_controls();
    in.roads = context.roads();
    in.dungeons = context.dungeons();
    in.dungeon_prizes = context.dungeon_prizes();
    in.spellbooks = context.spellbooks();
    in.resting = resting;
    in.templates = templates;
    // [r2] P6-08a 12a.1: hooks runs last, after creatures, in the same run.
    if (!context.stage_ran(CREATURES_STAGE)) {
        derive::hooks_detail::fail("input precondition: stage creatures did not run in this run");
    }
    in.creature_kinds = context.creature_kinds();
    in.creature_places = context.creature_places();
    const derive::hooks_detail::HookFacts facts(in);
    const derive::ChroniclesResult ch = derive::hooks_detail::chronicles_of(facts, t);
    const derive::HooksResult hk = derive::hooks_detail::run_hooks(facts, ch.rows, t).result;
    for (const db::QuestTemplateRow& row : derive::quest_template_rows(templates)) {
        context.write_quest_template(row);
    }
    for (const db::QuestTemplateParamRow& row : derive::quest_template_param_rows()) {
        context.write_quest_template_param(row);
    }
    for (const db::ChronicleRow& row : ch.rows) {
        context.write_chronicle(row);
    }
    for (const db::QuestHookRow& row : hk.rows) {
        context.write_quest_hook(row);
    }
    for (const db::QuestHookParamRow& row : hk.params) {
        context.write_quest_hook_param(row);
    }
    // 9.3: the twenty-three keys in key order (P6-07b 8).
    for (const std::string& key : derive::hooks_meta_keys()) {
        derive::HooksMeta m;
        m.tuning = t;
        m.no_place = ch.no_place;
        m.survived = ch.survived;
        m.capped = hk.capped;
        m.fallback = hk.fallback;
        m.floor_added = hk.floor_added;
        m.floor_short = hk.floor_short;
        m.skipped = hk.skipped;
        m.variety_short = hk.variety_short;
        std::int64_t v = 0;
        if (key == derive::META_CHRONICLES_NO_PLACE) v = m.no_place;
        else if (key == derive::META_CHRONICLES_SURVIVED) v = m.survived;
        else if (key == derive::META_HOOKS_CAPPED) v = m.capped;
        else if (key == derive::META_HOOKS_FALLBACK) v = m.fallback;
        else if (key == derive::META_HOOKS_FLOOR_ADDED) v = m.floor_added;
        else if (key == derive::META_HOOKS_FLOOR_SHORT) v = m.floor_short;
        else if (key == derive::META_HOOKS_SKIPPED) v = m.skipped;
        else if (key == derive::META_HOOKS_VARIETY_SHORT) v = m.variety_short;
        else {
            const std::string_view name = derive::hooks_detail::field_of_key(key);
            for (const derive::HooksField& f : derive::hooks_fields()) {
                if (name == f.name) v = t.*(f.member);
            }
        }
        context.set_meta_integer(key, v);
    }
}

}  // namespace worldgen::stages
