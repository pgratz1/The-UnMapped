// P6-04 7 and 8: resting places, the links of event_site and the dungeon
// records, by integers alone (no draw).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/sites_internal.hpp"
#include "worldgen/derive/sites.hpp"

namespace worldgen::derive {

namespace sites_detail {

DerivedIndex::DerivedIndex(const Facts& facts, std::span<const db::DerivedSiteRow> derived)
    : facts_(facts), derived_(derived), keys_(derived.size(), 0) {
    const std::int64_t k_buried = facts.kind_id("artifact_buried");
    for (std::size_t k = 0; k < derived.size(); ++k) {
        by_origin_.push_back({{derived[k].origin_event, derived[k].kind}, k});
    }
    std::stable_sort(by_origin_.begin(), by_origin_.end());
    for (std::size_t k = 0; k < derived.size(); ++k) {
        const db::DerivedSiteRow& d = derived[k];
        if (d.kind == SITE_KIND_RUIN) {
            keys_[k] = d.settlement;
        } else if (d.kind == SITE_KIND_GRAVE) {
            const db::EventRow* e = facts.event(d.origin_event);
            keys_[k] = e != nullptr && e->kind == k_buried ? facts.role_first(*e, "figure") : 0;
        }
    }
    // Tombs: the tombs of one death event, ascending id, are the figures that
    // died at home with it, ascending id (5.2).
    for (std::size_t a = 0; a < by_origin_.size();) {
        std::size_t b = a;
        while (b < by_origin_.size() && by_origin_[b].first == by_origin_[a].first) {
            ++b;
        }
        if (by_origin_[a].first.second == SITE_KIND_TOMB) {
            const std::vector<std::int64_t> figures = facts.home_deaths(by_origin_[a].first.first);
            for (std::size_t k = a; k < b && k - a < figures.size(); ++k) {
                keys_[by_origin_[k].second] = figures[k - a];
            }
        } else if (by_origin_[a].first.second == SITE_KIND_GRAVE) {
            // L-S2: the graves of a holding's event (no 116), ascending id, are
            // its figures with no 116, ascending id.
            const db::EventRow* e = facts.event(by_origin_[a].first.first);
            if (e != nullptr && e->kind != k_buried) {
                const std::vector<std::int64_t> figures = facts.holding_graves(e->id);
                for (std::size_t k = a; k < b && k - a < figures.size(); ++k) {
                    keys_[by_origin_[k].second] = figures[k - a];
                }
            }
        }
        a = b;
    }
    // 8.2a: F(s) for every site s.
    for (const db::FigureRow& f : facts.in.figures) {
        const std::int64_t r = rest(f);
        if (r != 0) {
            resting_.emplace_back(r, f.id);
        }
    }
    std::stable_sort(resting_.begin(), resting_.end());
}

std::vector<std::int64_t> DerivedIndex::resting_in(std::int64_t site) const {
    std::vector<std::int64_t> out;
    auto it = std::lower_bound(resting_.begin(), resting_.end(), std::make_pair(site, std::int64_t{0}));
    for (; it != resting_.end() && it->first == site; ++it) {
        out.push_back(it->second);
    }
    return out;
}

std::vector<const db::DerivedSiteRow*> DerivedIndex::of(std::int64_t event, std::int64_t kind) const {
    std::vector<const db::DerivedSiteRow*> out;
    const std::pair<std::int64_t, std::int64_t> key{event, kind};
    auto it = std::lower_bound(by_origin_.begin(), by_origin_.end(), key,
                               [](const auto& e, const std::pair<std::int64_t, std::int64_t>& k) { return e.first < k; });
    for (; it != by_origin_.end() && it->first == key; ++it) {
        out.push_back(&derived_[it->second]);
    }
    return out;
}

const db::DerivedSiteRow* DerivedIndex::row(std::int64_t id) const {
    return by_id(derived_, id);
}

std::int64_t DerivedIndex::key_of(std::int64_t id) const {
    const db::DerivedSiteRow* r = by_id(derived_, id);
    return r == nullptr ? 0 : keys_[static_cast<std::size_t>(r - derived_.data())];
}

std::int64_t DerivedIndex::rest(const db::FigureRow& f) const {
    // 1. the tomb whose origin_event is f's death event (f's own when several).
    if (f.death_event != 0) {
        const std::vector<const db::DerivedSiteRow*> tombs = of(f.death_event, SITE_KIND_TOMB);
        for (const db::DerivedSiteRow* t : tombs) {
            if (keys_[static_cast<std::size_t>(t - derived_.data())] == f.id) {
                return t->id;
            }
        }
        if (!tombs.empty()) {
            return tombs.front()->id;
        }
    }
    // 2. fell in battle: the barrow of the battle of its death event.
    if (f.status == 4) {
        const std::int64_t b = facts_.battle_of_fell(f.death_event);
        if (b != 0) {
            const std::vector<const db::DerivedSiteRow*> barrows = of(b, SITE_KIND_BARROW);
            if (!barrows.empty()) {
                return barrows.front()->id;
            }
        }
    }
    // 3. its grave.
    const std::int64_t origin = facts_.grave_origin(f.id);  // L-S2: a 116, else a holding's event
    if (origin != 0) {
        for (const db::DerivedSiteRow* g : of(origin, SITE_KIND_GRAVE)) {
            if (keys_[static_cast<std::size_t>(g - derived_.data())] == f.id) {
                return g->id;
            }
        }
    }
    return 0;
}

std::int64_t DerivedIndex::rest_of(std::int64_t figure) const {
    const db::FigureRow* f = facts_.figure(figure);
    return f == nullptr ? 0 : rest(*f);
}

std::optional<db::DungeonTableRow> dungeon_for(const Facts& facts, const DerivedIndex& index,
                                               std::int64_t barrow_min_dead, std::int64_t site, std::int64_t kind,
                                               std::int64_t settlement, std::int64_t origin_event, std::int64_t key,
                                               std::int64_t site_monster) {
    db::DungeonTableRow d;
    d.site = site;
    const db::SettlementRow* town = settlement > 0 ? facts.settlement(settlement) : nullptr;
    // 8.1
    if (kind == SITE_KIND_TOMB || kind == SITE_KIND_BARROW) {
        d.origin = ORIGIN_TOMB;
    } else if (kind == 3) {
        d.origin = ORIGIN_MINE;
    } else if (kind == 1) {
        d.origin = settlement > 0 ? ORIGIN_FALLEN_FORTRESS : ORIGIN_LAIR;
    } else if (kind == SITE_KIND_RUIN && town != nullptr && town->kind >= 3 && !facts.lair_on(settlement)) {
        d.origin = ORIGIN_FALLEN_FORTRESS;
    } else if (kind == 7) {
        d.origin = ORIGIN_CULT_SANCTUM;
    } else {
        return std::nullopt;
    }
    // 8.2
    std::int64_t seal = 0;
    if (kind == 1) {
        const std::int64_t m = facts.lair_dweller(site);
        if (m != 0) {
            const db::MonsterRow* mr = facts.monster(m);
            const std::int64_t s = facts.seal_of(m);
            const db::EventRow* se = s != 0 ? facts.event(s) : nullptr;
            d.inhabitant = m;
            if (se != nullptr && facts.role_first(*se, "lair") == site) {
                d.inhabitant_type = INHABITANT_HORROR_SEALED;
                seal = s;
            } else if (mr != nullptr && facts.horror(*mr)) {
                d.inhabitant_type = INHABITANT_HORROR_AWAKE;
            } else {
                d.inhabitant_type = INHABITANT_MONSTER;
            }
        }
    } else if (kind == 3) {
        const std::int64_t e = facts.mine_event(site);
        const db::EventRow* er = e != 0 ? facts.event(e) : nullptr;
        if (er != nullptr) {
            const std::int64_t m = facts.role_first(*er, "monster");
            const db::MonsterRow* mr = facts.monster(m);
            if (mr != nullptr && Facts::alive_at_end(*mr) && facts.last_deep_event(m) == e) {
                d.inhabitant = m;
                if (er->kind == facts.kind_id("deep_sealed")) {
                    d.inhabitant_type = INHABITANT_HORROR_SEALED;
                    seal = e;
                } else {
                    d.inhabitant_type = INHABITANT_HORROR_AWAKE;
                }
            }
        }
    } else if (kind == SITE_KIND_TOMB || kind == SITE_KIND_BARROW) {
        // 8.2a: the restless dead, rules a, b, c, first match.
        const std::vector<std::int64_t> resting = index.resting_in(site);
        const auto first_of = [&resting](const auto& pred) -> std::int64_t {
            for (const std::int64_t f : resting) {
                if (pred(f)) {
                    return f;
                }
            }
            return 0;
        };
        const std::int64_t walker = first_of([&facts](std::int64_t f) { return facts.walks(f); });
        const std::int64_t evil = walker != 0 ? 0 : first_of([&facts](std::int64_t f) {
            return facts.buried_with_evil(f);
        });
        if (walker != 0 || evil != 0) {
            d.inhabitant_type = INHABITANT_RESTLESS;
            d.inhabitant = walker != 0 ? walker : evil;
        } else if (kind == SITE_KIND_BARROW && facts.butcher_battle(origin_event)) {
            d.inhabitant_type = INHABITANT_RESTLESS;
            d.inhabitant = facts.first_fallen(origin_event);
        }
    } else if (kind == 7) {
        const db::EventRow* er = facts.event(origin_event);
        const std::int64_t f = er != nullptr ? facts.role_first(*er, "faction") : 0;
        const db::FactionRow* fr = facts.faction(f);
        if (fr != nullptr && (fr->status == 1 || fr->status == 2)) {
            d.inhabitant_type = INHABITANT_CULT;
            d.inhabitant = f;
        }
    }
    // 8.3
    const bool monster_inside = d.inhabitant_type >= INHABITANT_MONSTER && d.inhabitant_type <= INHABITANT_HORROR_SEALED;
    for (const db::ArtifactHoldingRow* h : facts.open_holdings()) {
        const bool here = ((h->state == 6 || h->state == 4) && h->site == site) ||
                          (h->state == 4 && h->holder_type == 4 && settlement > 0 && h->holder == settlement &&
                           (kind == 1 || kind == SITE_KIND_RUIN)) ||
                          (h->state == 3 && monster_inside && h->holder == d.inhabitant) ||
                          (h->state == 5 && index.rest_of(h->holder) == site);
        if (here) {
            d.goal_type = GOAL_ARTIFACT;
            d.goal = h->artifact;
            break;
        }
    }
    if (d.goal_type == GOAL_NONE && d.inhabitant_type == INHABITANT_HORROR_SEALED) {
        d.goal_type = GOAL_SEAL;
        d.goal = seal;
    }
    if (d.goal_type == GOAL_NONE && kind == SITE_KIND_TOMB) {
        const db::FigureRow* f = facts.figure(key);
        const std::int64_t book = f != nullptr && f->role == 5 ? facts.last_book(f->id) : 0;
        if (book != 0) {
            d.goal_type = GOAL_BOOK;
            d.goal = book;
        }
    }
    if (d.goal_type == GOAL_NONE && kind == 1) {
        // r3, L-S10: one hoard, one dungeon: only at the monster's lair_site.
        const db::MonsterRow* hoarder = nullptr;
        if (monster_inside) {
            hoarder = facts.monster(d.inhabitant);
        } else {
            const db::MonsterRow* m = facts.monster(site_monster);
            if (m != nullptr && m->status == 4) {
                hoarder = m;
            }
        }
        if (hoarder != nullptr && hoarder->lair_site == site && hoarder->hoard > 0) {
            d.goal_type = GOAL_HOARD;
            d.goal = hoarder->id;
        }
    }
    // 8.1 (r3, L-S7): a tomb or barrow has a row only with something inside.
    const bool inhabited = d.inhabitant_type != INHABITANT_NONE;
    if ((kind == SITE_KIND_TOMB || kind == SITE_KIND_BARROW) && !inhabited && d.goal_type == GOAL_NONE) {
        return std::nullopt;
    }
    // 8.4 (r3, L-S11), every value capped at LEVELS_MAX.
    const auto bit = [](bool b) -> std::int64_t { return b ? 1 : 0; };
    if (kind == SITE_KIND_TOMB) {
        d.levels = 1 + bit(d.goal_type != GOAL_NONE) + bit(inhabited);
    } else if (kind == SITE_KIND_BARROW) {
        const Battle* b = facts.battle(origin_event);
        d.levels = 1 + bit(b != nullptr && b->dead >= 2 * barrow_min_dead) + bit(inhabited);
    } else if (d.origin == ORIGIN_MINE) {
        d.levels = 1 + facts.mine_depth(site);
    } else if (d.origin == ORIGIN_FALLEN_FORTRESS) {
        d.levels = 1 + bit(town != nullptr && town->kind >= 4) + bit(d.inhabitant_type != INHABITANT_NONE);
    } else if (d.origin == ORIGIN_CULT_SANCTUM) {
        d.levels = 1 + bit(d.inhabitant_type != INHABITANT_NONE);
    } else {
        d.levels = 1 + 2 * bit(d.inhabitant_type == INHABITANT_HORROR_AWAKE ||
                                d.inhabitant_type == INHABITANT_HORROR_SEALED);
    }
    d.levels = std::min<std::int64_t>(d.levels, LEVELS_MAX);
    return d;
}

std::vector<db::DungeonTableRow> all_dungeons(const Facts& facts, const DerivedIndex& index,
                                              std::int64_t barrow_min_dead, std::span<const db::DerivedSiteRow> derived) {
    std::vector<db::DungeonTableRow> out;
    for (const db::SiteRow& s : facts.in.sites) {
        if (const std::optional<db::DungeonTableRow> d =
                dungeon_for(facts, index, barrow_min_dead, s.id, s.kind, s.settlement, s.origin_event, 0, s.monster)) {
            out.push_back(*d);
        }
    }
    for (std::size_t k = 0; k < derived.size(); ++k) {
        const db::DerivedSiteRow& s = derived[k];
        if (const std::optional<db::DungeonTableRow> d = dungeon_for(facts, index, barrow_min_dead, s.id, s.kind,
                                                                     s.settlement, s.origin_event, index.key(k), 0)) {
            out.push_back(*d);
        }
    }
    return out;
}

std::vector<db::EventSiteTableRow> all_links(const Facts& facts, const DerivedIndex& index,
                                             std::span<const db::DerivedSiteRow> derived) {
    std::vector<db::EventSiteTableRow> out;
    for (const db::DerivedSiteRow& d : derived) {
        if (d.origin_event != 0) {
            out.push_back(db::EventSiteTableRow{d.origin_event, d.id, LINK_ORIGIN});
        }
    }
    for (const db::FigureRow& f : facts.in.figures) {
        const std::int64_t r = index.rest(f);
        const db::DerivedSiteRow* row = r != 0 ? index.row(r) : nullptr;
        if (row != nullptr && f.death_event != 0 && (row->kind == SITE_KIND_BARROW || row->kind == SITE_KIND_GRAVE)) {
            out.push_back(db::EventSiteTableRow{f.death_event, r, LINK_RESTING});
        }
    }
    for (const auto& [e, f] : facts.burials()) {
        const std::int64_t r = index.rest_of(f);
        if (r != 0) {
            out.push_back(db::EventSiteTableRow{e, r, LINK_LAID});
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const db::EventSiteTableRow& a, const db::EventSiteTableRow& b) {
        return std::make_tuple(a.event, a.site, a.link) < std::make_tuple(b.event, b.site, b.link);
    });
    out.erase(std::unique(out.begin(), out.end(),
                          [](const db::EventSiteTableRow& a, const db::EventSiteTableRow& b) {
                              return a.event == b.event && a.site == b.site;
                          }),
              out.end());
    return out;
}

}  // namespace sites_detail

std::int64_t resting_place(const SitesInput& input, std::span<const db::DerivedSiteRow> derived, std::int64_t figure) {
    const sites_detail::Facts facts(input);
    const sites_detail::DerivedIndex index(facts, derived);
    return index.rest_of(figure);
}

std::vector<std::pair<std::int64_t, std::int64_t>> resting_places(const SitesInput& input,
                                                                  std::span<const db::DerivedSiteRow> derived) {
    const sites_detail::Facts facts(input);
    const sites_detail::DerivedIndex index(facts, derived);
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    for (const db::FigureRow& f : input.figures) {
        const std::int64_t r = index.rest(f);
        if (r != 0) {
            out.emplace_back(f.id, r);
        }
    }
    return out;
}

std::optional<db::DungeonTableRow> dungeon_of(const SitesInput& input, const SitesTuning& t,
                                              std::span<const db::DerivedSiteRow> derived, std::int64_t site) {
    const sites_detail::Facts facts(input);
    const sites_detail::DerivedIndex index(facts, derived);
    if (const db::SiteRow* s = facts.site(site)) {
        return sites_detail::dungeon_for(facts, index, t.barrow_min_dead, s->id, s->kind, s->settlement,
                                         s->origin_event, 0, s->monster);
    }
    for (std::size_t k = 0; k < derived.size(); ++k) {
        if (derived[k].id == site) {
            const db::DerivedSiteRow& d = derived[k];
            return sites_detail::dungeon_for(facts, index, t.barrow_min_dead, d.id, d.kind, d.settlement,
                                             d.origin_event, index.key(k), 0);
        }
    }
    return std::nullopt;
}

std::vector<db::DungeonTableRow> dungeon_rows(const SitesInput& input, const SitesTuning& t,
                                              std::span<const db::DerivedSiteRow> derived) {
    const sites_detail::Facts facts(input);
    const sites_detail::DerivedIndex index(facts, derived);
    return sites_detail::all_dungeons(facts, index, t.barrow_min_dead, derived);
}

std::vector<db::EventSiteTableRow> event_site_rows(const SitesInput& input,
                                                   std::span<const db::DerivedSiteRow> derived) {
    const sites_detail::Facts facts(input);
    const sites_detail::DerivedIndex index(facts, derived);
    return sites_detail::all_links(facts, index, derived);
}

std::vector<std::int64_t> derived_site_keys(const SitesInput& input, std::span<const db::DerivedSiteRow> derived) {
    const sites_detail::Facts facts(input);
    const sites_detail::DerivedIndex index(facts, derived);
    return index.keys();
}

}  // namespace worldgen::derive
