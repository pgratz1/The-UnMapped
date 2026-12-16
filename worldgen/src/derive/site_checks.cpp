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
    // S1
    for (std::size_t k = 0; k < t.derived.size(); ++k) {
        const db::DerivedSiteRow& d = t.derived[k];
        if (d.id != h + 1 + static_cast<std::int64_t>(k) || d.kind < SITE_KIND_BATTLEFIELD || d.kind > SITE_KIND_RUIN) {
            return "derived_site: " + sid(d.id) + " is out of place";
        }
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
    // S5
    for (std::size_t k = 0; k < t.derived.size(); ++k) {
        const db::DerivedSiteRow& d = t.derived[k];
        if (!fits(facts, d, index.key(k))) {
            return "derived_site: " + sid(d.id) + " does not fit e" + num(d.origin_event);
        }
    }
    // S6: coverage, subjects in ascending id: battles, figures, settlements.
    std::map<std::tuple<int, std::int64_t, std::int64_t>, std::int64_t> count;  // (subject class, id, kind)
    for (std::size_t k = 0; k < t.derived.size(); ++k) {
        const db::DerivedSiteRow& d = t.derived[k];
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

}  // namespace

std::optional<std::string> site_tables_problem(const SiteTables& t, const SiteCheckWorld& w,
                                               const history::LoadedHistory* history) {
    if (!w.sites_ran) {
        if (!t.derived.empty()) return "derived_site: rows in a world without sites";
        if (!t.layouts.empty()) return "site_layout: rows in a world without sites";
        if (!t.dungeons.empty()) return "dungeon: rows in a world without sites";
        if (!t.links.empty()) return "event_site: rows in a world without sites";
        return std::nullopt;
    }
    if (history == nullptr) {
        if (!t.derived.empty() || !t.dungeons.empty() || !t.links.empty() || !t.sites.empty()) {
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
    const Facts facts(in);
    const sites_detail::DerivedIndex index(facts, t.derived);
    if (std::optional<std::string> p = s1_to_s8(facts, index, t, w)) {
        return p;
    }
    // D1 to D4
    const std::vector<db::DungeonTableRow> want = sites_detail::all_dungeons(facts, index, w.barrow_min_dead, t.derived);
    if (const auto at = first_difference<db::DungeonTableRow>(
            t.dungeons, want, [](const db::DungeonTableRow& r) { return std::make_pair(r.site, r.origin); })) {
        return "dungeon: " + sid(at->first) + " does not fit its site";
    }
    if (std::optional<std::string> p = d1a_d1b(facts, t)) {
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
    const std::vector<db::EventSiteTableRow> links = sites_detail::all_links(facts, index, t.derived);
    if (const auto at = first_difference<db::EventSiteTableRow>(
            t.links, links, [](const db::EventSiteTableRow& r) { return std::make_tuple(r.event, r.site, r.link); })) {
        return "event_site: rows disagree at e" + num(std::get<0>(*at)) + " s" + num(std::get<1>(*at));
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
