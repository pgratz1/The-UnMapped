// P6-04 14: the reader checks of tables derived_site, site_layout, dungeon and
// event_site (S1 to S8, D1, D1a, D1b, D2 to D4, E1), in this order, the first failure
// returned. They recompute every value of 5 to 8 but the cell of a searched
// site.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "derive/sites_internal.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/timeline.hpp"

namespace worldgen::derive {

using sites_detail::Battle;
using sites_detail::Facts;
using sites_detail::num;

namespace {

std::string sid(std::int64_t id) {
    return "s" + num(id);
}

// S5: whether a derived row fits its origin as 5.1 says for its kind
// (key: the row's key as DerivedIndex identifies it).
bool fits(const Facts& facts, const db::DerivedSiteRow& d, std::int64_t key) {
    const db::EventRow* e = facts.event(d.origin_event);
    switch (d.kind) {
        case SITE_KIND_BATTLEFIELD:
        case SITE_KIND_BARROW: {
            const Battle* b = facts.battle(d.origin_event);
            return b != nullptr && d.origin_year == b->year && d.settlement == 0 && d.founder_civ == b->winner;
        }
        case SITE_KIND_TOMB: {
            const db::FigureRow* f = key != 0 ? facts.figure(key) : nullptr;
            if (f == nullptr || !f->died || e == nullptr) {
                return false;
            }
            std::int64_t settlement = f->death_settlement;
            if (f->role == 5) {
                const db::SiteRow* tower = facts.site(facts.tower_of(*f));
                settlement = tower != nullptr ? tower->settlement : -1;
            }
            return d.origin_year == *f->died && d.settlement == settlement && d.founder_civ == f->civ;
        }
        case SITE_KIND_GRAVE: {
            // L-S2: the origin is the figure's smallest 116, else its holding's event.
            if (e == nullptr || key == 0) {
                return false;
            }
            return facts.grave_origin(key) == e->id && d.origin_year == e->year && d.settlement == 0 &&
                   d.founder_civ == facts.role_first(*e, "civilization");
        }
        case SITE_KIND_RUIN: {
            const db::SettlementRow* s = facts.settlement(d.settlement);
            return s != nullptr && s->ruined_year && s->ruin_event == d.origin_event &&
                   d.origin_year == *s->ruined_year && d.founder_civ == s->owner_civ;
        }
        default:
            return false;
    }
}

std::optional<std::string> s1_to_s8(const Facts& facts, const sites_detail::DerivedIndex& index,
                                    const SiteTables& t, const SiteCheckWorld& w) {
    const std::int64_t h = t.sites.empty() ? 0 : t.sites.back().id;
    // S1 (P6-04a 14: kinds 11 to 16, every den after every kind 11 to 15)
    bool den_seen = false;
    for (std::size_t k = 0; k < t.derived.size(); ++k) {
        const db::DerivedSiteRow& d = t.derived[k];
        const bool den = d.kind == SITE_KIND_DEN;
        if (d.id != h + 1 + static_cast<std::int64_t>(k) || d.kind < SITE_KIND_BATTLEFIELD || d.kind > SITE_KIND_DEN ||
            (den_seen && !den)) {
            return "derived_site: " + sid(d.id) + " is out of place";
        }
        den_seen = den_seen || den;
    }
    // S2: history's ids, then the derived ones.
    std::vector<std::int64_t> ids;
    for (const db::SiteRow& s : t.sites) {
        ids.push_back(s.id);
    }
    for (const db::DerivedSiteRow& d : t.derived) {
        ids.push_back(d.id);
    }
    for (std::size_t k = 0; k < std::max(ids.size(), t.layouts.size()); ++k) {
        const bool has_id = k < ids.size();
        const bool has_row = k < t.layouts.size();
        if (has_id && has_row && ids[k] == t.layouts[k].site) {
            continue;
        }
        const std::int64_t at = has_id && has_row ? std::min(ids[k], t.layouts[k].site)
                                                  : (has_id ? ids[k] : t.layouts[k].site);
        return "site_layout: rows disagree at " + sid(at);
    }
    // S3
    for (const db::SiteLayoutRow& l : t.layouts) {
        if (l.layout_seed != layout_seed(w.seed, l.site)) {
            return "site_layout: " + sid(l.site) + " has a bad layout seed";
        }
    }
    // S4
    const std::size_t cells = static_cast<std::size_t>(w.n) * static_cast<std::size_t>(w.n);
    for (const db::DerivedSiteRow& d : t.derived) {
        bool ok = d.x >= 0 && d.y >= 0 && d.x < w.n && d.y < w.n && w.region.size() == cells && w.water.size() == cells;
        if (ok) {
            const std::size_t c = static_cast<std::size_t>(d.y * w.n + d.x);
            ok = w.region[c] == d.region && w.water[c] == 0;
        }
        if (ok && d.kind == SITE_KIND_RUIN) {
            const db::SettlementRow* s = facts.settlement(d.settlement);
            ok = s != nullptr && s->x == d.x && s->y == d.y && s->region == d.region;
        }
        if (!ok) {
            return "derived_site: " + sid(d.id) + " has a bad place";
        }
    }
    // S5 (dens: after the plan, in site_tables_problem)
    for (std::size_t k = 0; k < t.derived.size(); ++k) {
        const db::DerivedSiteRow& d = t.derived[k];
        if (d.kind != SITE_KIND_DEN && !fits(facts, d, index.key(k))) {
            return "derived_site: " + sid(d.id) + " does not fit e" + num(d.origin_event);
        }
    }
    // S6: coverage, subjects in ascending id: battles, figures, settlements.
    std::map<std::tuple<int, std::int64_t, std::int64_t>, std::int64_t> count;  // (subject class, id, kind)
    for (std::size_t k = 0; k < t.derived.size(); ++k) {
        const db::DerivedSiteRow& d = t.derived[k];
        if (d.kind == SITE_KIND_DEN) {
            continue;
        }
        const int cls = d.kind <= SITE_KIND_BARROW ? 0 : (d.kind <= SITE_KIND_GRAVE ? 1 : 2);
        const std::int64_t subject = cls == 0 ? d.origin_event : index.key(k);
        ++count[{cls, subject, d.kind}];
    }
    const auto check = [&](int cls, std::int64_t id, std::int64_t kind, std::int64_t want,
                           const std::string& name) -> std::optional<std::string> {
        const auto it = count.find({cls, id, kind});
        const std::int64_t n = it == count.end() ? 0 : it->second;
        if (n != want) {
            return "derived_site: " + name + " has " + num(n) + " sites of kind " + num(kind);
        }
        return std::nullopt;
    };
    for (const Battle& b : facts.battles()) {
        const std::string name = "battle e" + num(b.id);
        if (auto p = check(0, b.id, SITE_KIND_BATTLEFIELD, 1, name)) return p;
        if (auto p = check(0, b.id, SITE_KIND_BARROW, facts.barrow_qualifies(b, w.barrow_min_dead) ? 1 : 0, name))
            return p;
    }
    for (const db::FigureRow& f : facts.in.figures) {
        const std::string name = "figure f" + num(f.id);
        const bool tomb = facts.died_at_home(f);
        const bool grave = !tomb && facts.grave_origin(f.id) != 0 && !facts.rests_in_barrow(f);
        if (auto p = check(1, f.id, SITE_KIND_TOMB, tomb ? 1 : 0, name)) return p;
        if (auto p = check(1, f.id, SITE_KIND_GRAVE, grave ? 1 : 0, name)) return p;
    }
    for (const db::SettlementRow& s : facts.in.settlements) {
        if (auto p = check(2, s.id, SITE_KIND_RUIN, s.ruined_year ? 1 : 0, "settlement t" + num(s.id))) return p;
    }
    // S7
    for (std::size_t k = 1; k < t.derived.size(); ++k) {
        const db::DerivedSiteRow& a = t.derived[k - 1U];
        const db::DerivedSiteRow& b = t.derived[k];
        if (b.kind == SITE_KIND_DEN) {
            break;  // P6-04a: the dens are ordered among themselves (S7 of the dens)
        }
        if (std::make_tuple(a.origin_event, a.kind, index.key(k - 1U)) >=
            std::make_tuple(b.origin_event, b.kind, index.key(k))) {
            return "derived_site: rows out of order at " + sid(b.id);
        }
    }
    // S8 (r3, L-S9): burial grounds; every ruler's tomb on the cell and region
    // of its settlement's first ruler's tomb.
    std::map<std::int64_t, std::size_t> grounds;  // settlement -> first ruler's tomb
    for (std::size_t k = 0; k < t.derived.size(); ++k) {
        const db::DerivedSiteRow& d = t.derived[k];
        const db::FigureRow* f = d.kind == SITE_KIND_TOMB ? facts.figure(index.key(k)) : nullptr;
        if (f == nullptr || f->role != 1) {
            continue;
        }
        const auto [it, fresh] = grounds.emplace(d.settlement, k);
        const db::DerivedSiteRow& first = t.derived[it->second];
        if (!fresh && (d.x != first.x || d.y != first.y || d.region != first.region)) {
            return "derived_site: " + sid(d.id) + " is off its burial ground";
        }
    }
    return std::nullopt;
}

// D1a and D1b (r3): structural checks of type 5 and of hoards.
std::optional<std::string> d1a_d1b(const Facts& facts, const SiteTables& t) {
    const auto derived_kind = [&t](std::int64_t id) -> std::int64_t {
        const db::DerivedSiteRow* d = sites_detail::by_id(t.derived, id);
        return d != nullptr ? d->kind : 0;
    };
    for (const db::DungeonTableRow& d : t.dungeons) {
        if (d.inhabitant_type != INHABITANT_RESTLESS) {
            continue;
        }
        const std::int64_t kind = derived_kind(d.site);
        const db::FigureRow* f = d.inhabitant != 0 ? facts.figure(d.inhabitant) : nullptr;
        const bool ok = (kind == SITE_KIND_BARROW || kind == SITE_KIND_TOMB) &&
                        (d.inhabitant == 0 ? kind == SITE_KIND_BARROW : (f != nullptr && f->died.has_value()));
        if (!ok) {
            return "dungeon: " + sid(d.site) + " has a bad restless dead";
        }
    }
    for (const db::DungeonTableRow& d : t.dungeons) {
        if (d.goal_type != GOAL_HOARD) {
            continue;
        }
        const db::SiteRow* s = sites_detail::by_id(t.sites, d.site);
        const db::MonsterRow* m = facts.monster(d.goal);
        if (s == nullptr || s->kind != 1 || m == nullptr || m->lair_site != d.site) {
            return "dungeon: " + sid(d.site) + " holds the hoard of m" + num(d.goal) + " away from its lair";
        }
    }
    return std::nullopt;
}

template <class Row, class Key>
auto first_difference(std::span<const Row> stored, const std::vector<Row>& expected, const Key& key)
    -> std::optional<std::invoke_result_t<const Key&, const Row&>> {
    for (std::size_t k = 0; k < std::max(stored.size(), expected.size()); ++k) {
        const bool a = k < stored.size(), b = k < expected.size();
        if (a && b && key(stored[k]) == key(expected[k])) {
            continue;
        }
        if (a && b) {
            return std::min(key(stored[k]), key(expected[k]));
        }
        return a ? key(stored[k]) : key(expected[k]);
    }
    return std::nullopt;
}

// P6-04a 14: S5, S6 and S7 of the dens. den_sites receives the site of each
// entry of plan.dens (0 for one no stored den takes).
std::optional<std::string> den_checks(const SiteTables& t, const sites_detail::PrizePlan& plan,
                                      std::vector<std::int64_t>& den_sites) {
    den_sites.assign(plan.dens.size(), 0);
    std::int64_t last_event = 0, last_key = 0;
    bool first = true;
    for (const db::DerivedSiteRow& d : t.derived) {
        if (d.kind != SITE_KIND_DEN) {
            continue;
        }
        std::size_t at = plan.dens.size();
        for (std::size_t k = 0; k < plan.dens.size(); ++k) {
            if (den_sites[k] == 0 && plan.groups[plan.dens[k]].origin_event == d.origin_event) {
                at = k;
                break;
            }
        }
        const sites_detail::DenGroup* g = at < plan.dens.size() ? &plan.groups[plan.dens[at]] : nullptr;
        if (g == nullptr || d.origin_year != g->origin_year || d.region != g->region || d.settlement != 0 ||
            d.founder_civ != 0) {
            return "derived_site: " + sid(d.id) + " does not fit e" + num(d.origin_event);
        }
        den_sites[at] = d.id;
        if (!first && std::make_pair(last_event, last_key) >= std::make_pair(g->origin_event, g->key)) {
            return "derived_site: rows out of order at " + sid(d.id);
        }
        first = false;
        last_event = g->origin_event;
        last_key = g->key;
    }
    std::vector<std::pair<std::int64_t, std::size_t>> by_key;  // S6: ascending artifact
    for (std::size_t k = 0; k < plan.dens.size(); ++k) {
        by_key.emplace_back(plan.groups[plan.dens[k]].key, k);
    }
    std::stable_sort(by_key.begin(), by_key.end());
    for (const auto& [key, k] : by_key) {
        if (den_sites[k] == 0) {
            return "derived_site: artifact a" + num(key) + " has 0 dens";
        }
    }
    return std::nullopt;
}

// P6-04a 14: P1 to P5.
std::optional<std::string> prize_checks(const Facts& facts, const SiteTables& t, const sites_detail::PrizePlan& plan,
                                        const sites_detail::PrizeOutcome& want) {
    const auto rank = [](std::int64_t kind) { return kind <= PRIZE_HOARD ? kind : std::int64_t{3}; };
    for (std::size_t k = 0; k < t.prizes.size(); ++k) {  // P1
        const db::DungeonPrizeRow& p = t.prizes[k];
        bool ok = p.id == static_cast<std::int64_t>(k) + 1 && p.kind >= PRIZE_ARTIFACT && p.kind <= PRIZE_CACHE &&
                  p.civ >= 0 && p.figure >= 0 && p.source_event >= 0 && p.ref >= 0;
        if (ok) {
            const auto d = std::lower_bound(t.dungeons.begin(), t.dungeons.end(), p.site,
                                            [](const db::DungeonTableRow& r, std::int64_t s) { return r.site < s; });
            ok = d != t.dungeons.end() && d->site == p.site;
        }
        if (ok && k > 0) {
            const db::DungeonPrizeRow& q = t.prizes[k - 1U];
            ok = q.site < p.site ||
                 (q.site == p.site && (rank(q.kind) < rank(p.kind) ||
                                       (rank(q.kind) == rank(p.kind) && (p.kind != PRIZE_ARTIFACT || q.ref < p.ref))));
        }
        if (ok) {
            switch (p.kind) {
                case PRIZE_ARTIFACT:
                    ok = p.subkind >= PRIZE_LAID && p.subkind <= PRIZE_DENNED && p.quality == 0 && p.worth == 0;
                    break;
                case PRIZE_HOARD: ok = p.subkind == 0 && p.quality == 0 && p.worth >= 1; break;
                case PRIZE_ITEM:
                    ok = p.subkind >= ITEM_ARMS && p.subkind <= ITEM_STAFF && p.quality >= 1 && p.quality <= 3 &&
                         p.worth == 0;
                    break;
                default:
                    ok = p.subkind >= CACHE_COIN && p.subkind <= CACHE_OFFERINGS && p.quality == 0 && p.worth >= 1;
                    break;
            }
        }
        if (!ok) {
            return "dungeon_prize: p" + num(p.id) + " is out of place";
        }
    }
    std::map<std::int64_t, std::int64_t> refs;  // P2
    for (const std::int64_t a : plan.qualifying) {
        refs.emplace(a, 0);
    }
    for (const db::DungeonPrizeRow& p : t.prizes) {
        if (p.kind == PRIZE_ARTIFACT) {
            ++refs[p.ref];
        }
    }
    for (const auto& [a, n] : refs) {
        const bool qualifies = std::binary_search(plan.qualifying.begin(), plan.qualifying.end(), a);
        // L-P7: a qualifying artifact is a prize exactly once; a laid one of another state (P6-04 8.3 item 1) at
        // most once (its row is checked by P4).
        if (qualifies ? n != 1 : n > 1) {
            return "dungeon_prize: artifact a" + num(a) + " is a prize " + num(n) + " times";
        }
    }
    for (const db::DungeonPrizeRow& p : t.prizes) {  // P3
        if (p.kind != PRIZE_HOARD) {
            continue;
        }
        const db::SiteRow* s = sites_detail::by_id(t.sites, p.site);
        const db::MonsterRow* m = facts.monster(p.ref);
        if (s == nullptr || s->kind != 1 || m == nullptr || m->lair_site != p.site) {
            return "dungeon_prize: p" + num(p.id) + " holds the hoard of m" + num(p.ref) + " away from its lair";
        }
    }
    for (std::size_t k = 0; k < std::max(t.prizes.size(), want.prizes.size()); ++k) {  // P4
        const bool a = k < t.prizes.size(), b = k < want.prizes.size();
        if (a && b && t.prizes[k] == want.prizes[k]) {
            continue;
        }
        const std::int64_t at = a && b ? std::min(t.prizes[k].site, want.prizes[k].site)
                                       : (a ? t.prizes[k].site : want.prizes[k].site);
        return "dungeon_prize: rows disagree at " + sid(at);
    }
    for (const db::DungeonTableRow& d : t.dungeons) {  // P5
        if (d.goal_type != GOAL_ITEM && d.goal_type != GOAL_CACHE) {
            continue;
        }
        const db::DungeonPrizeRow* first = nullptr;
        for (const db::DungeonPrizeRow& p : t.prizes) {
            if (p.site == d.site && (p.kind == PRIZE_ITEM || p.kind == PRIZE_CACHE)) {
                first = &p;
                break;
            }
        }
        const std::int64_t want_kind = d.goal_type == GOAL_ITEM ? PRIZE_ITEM : PRIZE_CACHE;
        if (first == nullptr || first->id != d.goal || first->kind != want_kind) {
            return "dungeon: " + sid(d.site) + " has a bad lesser goal";
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::string> site_tables_problem(const SiteTables& t, const SiteCheckWorld& w,
                                               const history::LoadedHistory* history) {
    if (!w.sites_ran) {
        if (!t.derived.empty()) return "derived_site: rows in a world without sites";
        if (!t.layouts.empty()) return "site_layout: rows in a world without sites";
        if (!t.dungeons.empty()) return "dungeon: rows in a world without sites";
        if (!t.links.empty()) return "event_site: rows in a world without sites";
        if (!t.prizes.empty()) return "dungeon_prize: rows in a world without sites";
        return std::nullopt;
    }
    // F1 (L-P10, P6-07b 9.1): the floor applies only under floor_item 1.
    if (w.prizes.floor_item != 1) {
        const std::pair<std::string_view, std::int64_t> keys[] = {{"floor_added", w.floor_added},
                                                                   {"floor_applied", w.floor_applied},
                                                                   {"floor_guarded", w.floor_guarded},
                                                                   {"floor_unguarded", w.floor_unguarded}};
        for (const auto& [key, v] : keys) {  // key order
            if (v > 0) {
                return "meta: prizes." + std::string(key) + " is " + num(v) + " while prizes.floor_item is " +
                       num(w.prizes.floor_item);
            }
        }
    }
    if (history == nullptr) {
        if (!t.derived.empty() || !t.dungeons.empty() || !t.links.empty() || !t.sites.empty() || !t.prizes.empty()) {
            return "derived_site: the tables have rows but the world has no history";
        }
        if (!t.layouts.empty()) {
            return "site_layout: rows disagree at " + sid(t.layouts.front().site);
        }
        return std::nullopt;
    }
    const SitesHistoryRows rows = sites_history_rows(*history);
    SitesInput in = sites_input_of(*history, rows, w.seed, w.n);
    in.sites = t.sites;
    in.region_borders = w.region_borders;  // L-P11
    const Facts facts(in);
    const sites_detail::DerivedIndex index(facts, t.derived);
    if (std::optional<std::string> p = s1_to_s8(facts, index, t, w)) {
        return p;
    }
    // P6-04a: the plan, the dens' S5 to S7, and the recomputed outcome.
    SitesTuning st;
    st.barrow_min_dead = w.barrow_min_dead;
    const sites_detail::PrizePlan plan = sites_detail::plan_prizes(facts, index, st, w.prizes, t.derived);
    std::vector<std::int64_t> den_sites;
    if (std::optional<std::string> p = den_checks(t, plan, den_sites)) {
        return p;
    }
    const sites_detail::PrizeOutcome outcome =
        sites_detail::finish_prizes(facts, index, st, w.prizes, t.derived, plan, den_sites);
    // Round 2 audit: the stored floor flag must be the recomputed one.
    if (w.floor_applied != (outcome.floor_applied ? 1 : 0)) {
        return "meta: prizes.floor_applied is " + num(w.floor_applied) + " and does not fit the prizes";
    }
    // F3 (P6-07b 9.1): the four counts equal the recomputation, in key order.
    {
        const std::tuple<std::string_view, std::int64_t, std::int64_t> counts[] = {
            {"floor_added", w.floor_added, outcome.floor_added},
            {"floor_guarded", w.floor_guarded, outcome.floor_guarded},
            {"floor_short", w.floor_short, outcome.floor_short},
            {"floor_unguarded", w.floor_unguarded, outcome.floor_unguarded}};
        for (const auto& [key, have, want_v] : counts) {
            if (have != want_v) {
                return "meta: prizes." + std::string(key) + " is " + num(have) + " and does not fit the prizes";
            }
        }
    }
    // D1 to D4
    const std::vector<db::DungeonTableRow>& want = outcome.dungeons;
    if (const auto at = first_difference<db::DungeonTableRow>(
            t.dungeons, want, [](const db::DungeonTableRow& r) { return std::make_pair(r.site, r.origin); })) {
        return "dungeon: " + sid(at->first) + " does not fit its site";
    }
    if (std::optional<std::string> p = d1a_d1b(facts, t)) {
        return p;
    }
    if (std::optional<std::string> p = prize_checks(facts, t, plan, outcome)) {
        return p;
    }
    for (std::size_t k = 0; k < want.size(); ++k) {
        if (t.dungeons[k].inhabitant_type != want[k].inhabitant_type || t.dungeons[k].inhabitant != want[k].inhabitant) {
            return "dungeon: " + sid(want[k].site) + " has a bad inhabitant";
        }
    }
    for (std::size_t k = 0; k < want.size(); ++k) {
        if (t.dungeons[k].goal_type != want[k].goal_type || t.dungeons[k].goal != want[k].goal) {
            return "dungeon: " + sid(want[k].site) + " has a bad goal";
        }
    }
    for (std::size_t k = 0; k < want.size(); ++k) {
        if (t.dungeons[k].levels != want[k].levels) {
            return "dungeon: " + sid(want[k].site) + " has bad levels";
        }
    }
    // E1
    const std::vector<db::EventSiteTableRow>& links = outcome.links;
    if (const auto at = first_difference<db::EventSiteTableRow>(
            t.links, links, [](const db::EventSiteTableRow& r) { return std::make_tuple(r.event, r.site, r.link); })) {
        return "event_site: rows disagree at e" + num(std::get<0>(*at)) + " s" + num(std::get<1>(*at));
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
