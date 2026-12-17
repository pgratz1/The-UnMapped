// Stage P6-04 sites (spec docs/specs/p6-04-sites-dungeon-records.md 3 to 5,
// 9): the shared indexes, the intents of 5.1 in the order of 5.2, the layout
// seeds of 4, and the stage, which places the intents in id order (6) and
// writes the four tables in the orders of 12.1.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "derive/sites_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/stages/sites.hpp"

namespace worldgen::derive {

namespace sites_detail {

void fail(const std::string& what) {
    throw FatalError("sites: " + what);
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

namespace {

template <class Row>
std::pair<std::size_t, std::size_t> event_range(std::span<const Row> rows, std::int64_t event) {
    const auto lo = std::lower_bound(rows.begin(), rows.end(), event,
                                     [](const Row& r, std::int64_t id) { return r.event < id; });
    auto hi = lo;
    while (hi != rows.end() && hi->event == event) {
        ++hi;
    }
    return {static_cast<std::size_t>(lo - rows.begin()), static_cast<std::size_t>(hi - rows.begin())};
}

constexpr const char* KINDS[] = {
    "battle",          "battle_at_pass", "allied_battle", "battle_led",   "fell_in_battle", "hero_slain",
    "tower_founded",   "tower_taken_up", "delving_deepened", "deep_woken", "deep_sealed",   "hold_lost",
    "ally_aided_hold", "warren_delved",  "warren_sealed", "artifact_buried", "road_built",  "cult_suppressed",
    "cult_uncovered",  "artifact_corrupted", "bearer_corrupted", "artifact_cast_out",
};

}  // namespace

Facts::Facts(const SitesInput& input) : in(input), catalogue_(history::compiled_event_catalogue()) {
    for (const char* k : KINDS) {
        const history::KindDef* d = catalogue_.find(k);
        if (d == nullptr) {
            fail(std::string("the event catalogue has no kind ") + k);
        }
        kind_ids_.emplace(k, d->id);
    }
    battle_kinds_ = {kind_id("battle"), kind_id("battle_at_pass"), kind_id("allied_battle"), kind_id("battle_led")};
    std::stable_sort(battle_kinds_.begin(), battle_kinds_.end());
    const std::int64_t k_pass = kind_id("battle_at_pass");
    const std::int64_t k_fell = kind_id("fell_in_battle");
    const std::int64_t k_tower_a = kind_id("tower_founded"), k_tower_b = kind_id("tower_taken_up");
    const std::int64_t k_buried = kind_id("artifact_buried");
    const std::int64_t k_delve = kind_id("delving_deepened");
    const std::int64_t k_woken = kind_id("deep_woken"), k_sealed = kind_id("deep_sealed");
    const std::int64_t k_corrupt = kind_id("artifact_corrupted"), k_bearer = kind_id("bearer_corrupted");
    const std::int64_t k_cast = kind_id("artifact_cast_out");
    const std::int64_t deep[6] = {kind_id("deep_woken"),      kind_id("deep_sealed"),   kind_id("hold_lost"),
                                  kind_id("ally_aided_hold"), kind_id("warren_delved"), kind_id("warren_sealed")};
    for (const db::EventRow& e : in.events) {
        if (is_battle_kind(e.kind)) {
            Battle b;
            b.id = e.id;
            b.year = e.year;
            b.region = e.region;
            const std::int64_t p = value(e, "pass");
            b.pass = e.kind == k_pass ? p : (p != 0 ? p : 0);
            b.dead = value(e, "winner_dead") + value(e, "loser_dead");
            b.landing = value(e, "landing");
            b.gate = value(e, "gate");
            b.winner = role_first(e, "winner");
            b.loser = role_first(e, "loser");
            battles_.push_back(b);
            for (const std::int64_t c : causes(e.id)) {  // 8.2a rule c: a cause of kind 118
                const db::EventRow* ce = event(c);
                if (ce != nullptr && ce->kind == k_bearer) {
                    butcher_battles_.push_back(e.id);
                    break;
                }
            }
        } else if (e.kind == k_fell) {
            std::int64_t b = 0;
            for (const std::int64_t c : causes(e.id)) {
                const db::EventRow* ce = event(c);
                if (ce != nullptr && is_battle_kind(ce->kind)) {
                    b = c;
                    break;
                }
            }
            fell_battle_.emplace(e.id, b);
            if (b != 0) {
                fell_battles_.push_back(b);
            }
        } else if (e.kind == k_tower_a || e.kind == k_tower_b) {
            const std::int64_t f = role_first(e, "figure");
            if (f != 0) {
                towers_.emplace_back(f, e.id);
            }
        } else if (e.kind == k_buried) {
            const std::int64_t f = role_first(e, "figure");
            if (f != 0) {
                burials_.emplace_back(e.id, f);
                burials_by_figure_.emplace_back(f, e.id);
            }
        } else if (e.kind == k_delve) {
            const std::int64_t s = role_first(e, "site");
            if (s != 0) {
                const std::int64_t d = value(e, "depth");
                auto [it, fresh] = mine_depth_.emplace(s, d);
                if (!fresh && d > it->second) {
                    it->second = d;
                }
            }
        }
        if (e.kind == k_corrupt || e.kind == k_bearer) {  // 2: corruptions (events ascend)
            const std::int64_t f = e.kind == k_bearer ? role_first(e, "figure") : ruler_of_corruption(e);
            if (f != 0) {
                auto [it, fresh] = last_corruption_.emplace(f, e.id);  // P6-04 audit A5: the largest
                if (!fresh) {
                    it->second = std::max(it->second, e.id);
                }
            }
        } else if (e.kind == k_cast) {
            const std::int64_t f = role_first(e, "figure");
            if (f != 0) {
                last_cast_out_[f] = e.id;
            }
        }
        if (std::find(std::begin(deep), std::end(deep), e.kind) != std::end(deep)) {
            const std::int64_t m = role_first(e, "monster");
            if (m != 0) {
                deep_last_[m] = e.id;  // events ascend: the last write is the largest id
            }
            if (e.kind == k_woken || e.kind == k_sealed) {
                const std::int64_t s = role_first(e, "site");
                if (s != 0) {
                    mine_last_[s] = e.id;
                }
            }
        }
    }
    std::stable_sort(fell_battles_.begin(), fell_battles_.end());
    fell_battles_.erase(std::unique(fell_battles_.begin(), fell_battles_.end()), fell_battles_.end());
    std::stable_sort(towers_.begin(), towers_.end());
    std::stable_sort(burials_.begin(), burials_.end());
    std::stable_sort(burials_by_figure_.begin(), burials_by_figure_.end());
    for (const db::FigureRow& f : in.figures) {
        if (f.death_event != 0 && died_at_home(f)) {
            home_deaths_.emplace_back(f.death_event, f.id);
        }
    }
    std::stable_sort(home_deaths_.begin(), home_deaths_.end());
    for (const db::FigureRow& f : in.figures) {  // ascending id: the first is the smallest
        if (f.status == 4) {
            const std::int64_t b = battle_of_fell(f.death_event);
            if (b != 0) {
                auto [it, fresh] = first_fallen_.emplace(b, f.id);  // P6-04 audit A5: the smallest
                if (!fresh) {
                    it->second = std::min(it->second, f.id);
                }
            }
        }
    }
    for (const db::ArtifactRow& a : in.artifacts) {
        const db::GodRow* g = a.god != 0 ? by_id(in.gods, a.god) : nullptr;
        if (g != nullptr && g->camp == 2) {
            evil_artifacts_.push_back(a.id);
        }
    }
    std::stable_sort(evil_artifacts_.begin(), evil_artifacts_.end());
    for (const db::MonsterRow& m : in.monsters) {  // ascending id: the first is the smallest
        if (m.lair_site != 0 && alive_at_end(m)) {
            lair_dweller_.emplace(m.lair_site, m.id);
        }
        if (living_near(m)) {
            living_lairs_.push_back(m.lair_site);
        }
    }
    std::stable_sort(living_lairs_.begin(), living_lairs_.end());
    living_lairs_.erase(std::unique(living_lairs_.begin(), living_lairs_.end()), living_lairs_.end());
    for (const db::RegionBorderRow& b : in.region_borders) {  // P6-04a audit A3: a sorted vector, never a hash set
        borders_.emplace_back(b.a, b.b);
        borders_.emplace_back(b.b, b.a);
    }
    std::stable_sort(borders_.begin(), borders_.end());
    borders_.erase(std::unique(borders_.begin(), borders_.end()), borders_.end());
    for (const db::ArtifactHoldingRow& h : in.artifact_holdings) {  // ascending (artifact, seq)
        if (!h.to_year) {
            open_holdings_.push_back(&h);
        }
        if (h.state == 5 && h.event != 0) {
            burial_holding_.emplace(h.event, &h);  // the first is the smallest artifact
        }
    }
    // L-S2: a figure buried with an artifact (an open state-5 holding) that no
    // 116 names; holdings ascend by artifact, so the first is the smallest.
    for (const db::ArtifactHoldingRow* h : open_holdings_) {
        if (h->state == 5 && h->holder != 0 && buried_events(h->holder).empty()) {
            holding_grave_.emplace(h->holder, h->event);
        }
    }
    for (const db::ArtifactHoldingRow* h : open_holdings_) {
        if (h->state == 5 && h->holder != 0 && evil(h->artifact)) {
            evil_buried_.push_back(h->holder);
        }
    }
    std::stable_sort(evil_buried_.begin(), evil_buried_.end());
    evil_buried_.erase(std::unique(evil_buried_.begin(), evil_buried_.end()), evil_buried_.end());
    for (const auto& [f, e] : holding_grave_) {
        holding_graves_.emplace_back(e, f);
    }
    std::stable_sort(holding_graves_.begin(), holding_graves_.end());
    for (const db::BookRow& b : in.books) {  // ascending id: the last write is the largest
        last_book_[b.author] = b.id;
    }
    for (const db::SiteRow& s : in.sites) {
        if (s.kind == 1 && s.settlement > 0) {
            lair_settlements_.push_back(s.settlement);
        }
    }
    std::stable_sort(lair_settlements_.begin(), lair_settlements_.end());
    lair_settlements_.erase(std::unique(lair_settlements_.begin(), lair_settlements_.end()), lair_settlements_.end());
}

const db::EventRow* Facts::event(std::int64_t id) const {
    return by_id(in.events, id);
}

std::int64_t Facts::role_first(const db::EventRow& e, std::string_view role) const {
    const history::KindDef* k = catalogue_.find_id(e.kind);
    const history::RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
    if (r == nullptr) {
        return 0;
    }
    const auto [lo, hi] = event_range(in.event_participants, e.id);
    for (std::size_t i = lo; i < hi; ++i) {
        if (in.event_participants[i].role == r->seq) {
            return in.event_participants[i].entity_id;
        }
    }
    return 0;
}

std::int64_t Facts::value(const db::EventRow& e, std::string_view key) const {
    const history::KindDef* k = catalogue_.find_id(e.kind);
    const std::int64_t seq = k != nullptr ? k->value_seq(key) : 0;
    if (seq < 1) {
        return 0;
    }
    const auto [lo, hi] = event_range(in.event_values, e.id);
    for (std::size_t i = lo; i < hi; ++i) {
        if (in.event_values[i].seq == seq) {
            return in.event_values[i].value;
        }
    }
    return 0;
}

std::vector<std::int64_t> Facts::causes(std::int64_t id) const {
    std::vector<std::int64_t> out;
    const auto [lo, hi] = event_range(in.event_causes, id);
    for (std::size_t i = lo; i < hi; ++i) {
        out.push_back(in.event_causes[i].cause);
    }
    std::stable_sort(out.begin(), out.end());
    return out;
}

bool Facts::is_battle_kind(std::int64_t kind) const {
    return std::binary_search(battle_kinds_.begin(), battle_kinds_.end(), kind);
}

const Battle* Facts::battle(std::int64_t id) const {
    const auto it = std::lower_bound(battles_.begin(), battles_.end(), id,
                                     [](const Battle& b, std::int64_t key) { return b.id < key; });
    return it != battles_.end() && it->id == id ? &*it : nullptr;
}

std::int64_t Facts::battle_of_fell(std::int64_t event) const {
    const auto it = fell_battle_.find(event);
    return it == fell_battle_.end() ? 0 : it->second;
}

bool Facts::fell_at(std::int64_t battle) const {
    return std::binary_search(fell_battles_.begin(), fell_battles_.end(), battle);
}

bool Facts::barrow_qualifies(const Battle& b, std::int64_t barrow_min_dead) const {
    return b.dead >= barrow_min_dead || fell_at(b.id);
}

std::int64_t Facts::tower_of(const db::FigureRow& f) const {
    if (!f.died) {
        return 0;
    }
    std::int64_t best = 0;
    const auto lo = std::lower_bound(towers_.begin(), towers_.end(), std::make_pair(f.id, std::int64_t{0}));
    for (auto it = lo; it != towers_.end() && it->first == f.id; ++it) {
        const db::EventRow* e = event(it->second);
        if (e != nullptr && e->year <= *f.died) {
            best = it->second;  // ascending: the last that qualifies is the largest id
        }
    }
    if (best == 0) {
        return 0;
    }
    return role_first(*event(best), "site");
}

bool Facts::died_at_home(const db::FigureRow& f) const {
    if (f.status != 3) {
        return false;
    }
    if (f.role == 1) {
        return f.death_settlement > 0;
    }
    if (f.role == 5) {
        return tower_of(f) != 0;
    }
    return false;
}

std::vector<std::int64_t> Facts::buried_events(std::int64_t figure) const {
    std::vector<std::int64_t> out;
    const auto lo =
        std::lower_bound(burials_by_figure_.begin(), burials_by_figure_.end(), std::make_pair(figure, std::int64_t{0}));
    for (auto it = lo; it != burials_by_figure_.end() && it->first == figure; ++it) {
        out.push_back(it->second);
    }
    return out;
}

std::int64_t Facts::grave_origin(std::int64_t figure) const {
    const auto lo =
        std::lower_bound(burials_by_figure_.begin(), burials_by_figure_.end(), std::make_pair(figure, std::int64_t{0}));
    if (lo != burials_by_figure_.end() && lo->first == figure) {
        return lo->second;
    }
    const auto it = holding_grave_.find(figure);
    return it == holding_grave_.end() ? 0 : it->second;
}

std::vector<std::int64_t> Facts::holding_graves(std::int64_t event) const {
    std::vector<std::int64_t> out;
    const auto lo =
        std::lower_bound(holding_graves_.begin(), holding_graves_.end(), std::make_pair(event, std::int64_t{0}));
    for (auto it = lo; it != holding_graves_.end() && it->first == event; ++it) {
        out.push_back(it->second);
    }
    return out;
}

bool Facts::rests_in_barrow(const db::FigureRow& f) const {
    return f.status == 4 && battle_of_fell(f.death_event) != 0;
}

std::vector<std::int64_t> Facts::home_deaths(std::int64_t event) const {
    std::vector<std::int64_t> out;
    const auto lo = std::lower_bound(home_deaths_.begin(), home_deaths_.end(), std::make_pair(event, std::int64_t{0}));
    for (auto it = lo; it != home_deaths_.end() && it->first == event; ++it) {
        out.push_back(it->second);
    }
    return out;
}

bool Facts::horror(const db::MonsterRow& m) const {
    for (const db::MonsterKindRow& k : in.monster_kinds) {
        if (k.id == m.kind) {
            return k.wake == 3;
        }
    }
    return false;
}

std::int64_t Facts::last_deep_event(std::int64_t monster) const {
    const auto it = deep_last_.find(monster);
    return it == deep_last_.end() ? 0 : it->second;
}

std::int64_t Facts::seal_of(std::int64_t monster) const {
    const std::int64_t e = last_deep_event(monster);
    if (e == 0) {
        return 0;
    }
    const db::EventRow* row = event(e);
    return row != nullptr && (row->kind == kind_id("deep_sealed") || row->kind == kind_id("warren_sealed")) ? e : 0;
}

std::int64_t Facts::mine_event(std::int64_t site) const {
    const auto it = mine_last_.find(site);
    return it == mine_last_.end() ? 0 : it->second;
}

std::int64_t Facts::mine_depth(std::int64_t site) const {
    const auto it = mine_depth_.find(site);
    return it == mine_depth_.end() ? 0 : it->second;
}

std::int64_t Facts::lair_dweller(std::int64_t site) const {
    const auto it = lair_dweller_.find(site);
    return it == lair_dweller_.end() ? 0 : it->second;
}

bool Facts::living_near(const db::MonsterRow& m) const {
    if (!alive_at_end(m) || m.lair_site == 0 || horror(m)) {
        return false;
    }
    const db::SiteRow* s = site(m.lair_site);
    return s != nullptr && s->kind == 1 && !s->ended_year;
}

bool Facts::living_lair(std::int64_t site_id) const {
    return std::binary_search(living_lairs_.begin(), living_lairs_.end(), site_id);
}

bool Facts::borders(std::int64_t a, std::int64_t b) const {
    return std::binary_search(borders_.begin(), borders_.end(), std::make_pair(a, b));
}

const db::ArtifactHoldingRow* Facts::burial_holding(std::int64_t event) const {
    const auto it = burial_holding_.find(event);
    return it == burial_holding_.end() ? nullptr : it->second;
}

std::int64_t Facts::last_book(std::int64_t figure) const {
    const auto it = last_book_.find(figure);
    return it == last_book_.end() ? 0 : it->second;
}

std::vector<const db::SettlementRow*> Facts::region_settlements(std::int64_t region) const {
    std::vector<const db::SettlementRow*> out;
    for (const db::SettlementRow& s : in.settlements) {
        if (s.region == region) {
            out.push_back(&s);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const db::SettlementRow* a, const db::SettlementRow* b) {
        return std::make_pair(a->founded_year, a->id) < std::make_pair(b->founded_year, b->id);
    });
    return out;
}

bool Facts::lair_on(std::int64_t settlement) const {
    return std::binary_search(lair_settlements_.begin(), lair_settlements_.end(), settlement);
}

bool Facts::evil(std::int64_t artifact) const {
    return std::binary_search(evil_artifacts_.begin(), evil_artifacts_.end(), artifact);
}

bool Facts::walks(std::int64_t figure) const {
    const auto c = last_corruption_.find(figure);
    if (c == last_corruption_.end()) {
        return false;
    }
    const auto x = last_cast_out_.find(figure);
    return x == last_cast_out_.end() || x->second < c->second;
}

bool Facts::buried_with_evil(std::int64_t figure) const {
    return std::binary_search(evil_buried_.begin(), evil_buried_.end(), figure);
}

std::int64_t Facts::ruler_of_corruption(const db::EventRow& e) const {
    constexpr auto fig_type = static_cast<std::int64_t>(history::EntityType::figure);
    constexpr auto civ_type = static_cast<std::int64_t>(history::EntityType::civilization);
    const std::int64_t c = role_first(e, "civilization");
    std::int64_t best = 0;
    for (const db::RelationRow& r : in.relations) {
        if (r.kind == "ruled" && r.a_type == fig_type && r.b_type == civ_type && r.b_id == c &&
            r.since_event <= e.id && (!r.until || r.until_event > e.id) && (best == 0 || r.a_id < best)) {
            best = r.a_id;
        }
    }
    return best;
}

bool Facts::butcher_battle(std::int64_t battle) const {
    return std::binary_search(butcher_battles_.begin(), butcher_battles_.end(), battle);
}

std::int64_t Facts::first_fallen(std::int64_t battle) const {
    const auto it = first_fallen_.find(battle);
    return it == first_fallen_.end() ? 0 : it->second;
}

}  // namespace sites_detail

using sites_detail::Battle;
using sites_detail::Facts;
using sites_detail::fail;
using sites_detail::num;

SitesTuning sites_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_SITES_ID);
    if (d == nullptr) {
        fatal("sites: tuning: the content has no definition derive.sites");
    }
    const data::Record& r = d->record;
    SitesTuning t;
    t.field_min_cells = r.get_int("field_min_cells");
    t.field_max_cells = r.get_int("field_max_cells");
    t.pass_field_cells = r.get_int("pass_field_cells");
    t.road_permille = r.get_int("road_permille");
    t.barrow_min_dead = r.get_int("barrow_min_dead");
    t.barrow_max_cells = r.get_int("barrow_max_cells");
    t.tomb_min_cells = r.get_int("tomb_min_cells");
    t.tomb_max_cells = r.get_int("tomb_max_cells");
    t.caster_tomb_max_cells = r.get_int("caster_tomb_max_cells");
    t.grave_max_cells = r.get_int("grave_max_cells");
    t.settlement_gap_cells = r.get_int("settlement_gap_cells");
    t.fallback_factor = r.get_int("fallback_factor");
    return t;
}

std::int64_t layout_seed(std::uint64_t seed, std::int64_t id) {
    const std::uint64_t key = stream_key(seed, streams::derive_sites_layout);
    const std::uint64_t u = history::draw(key, 0, encode_i64(id), 0, 0);
    // as_i64: the two's-complement value of the 64 bits.
    return u < (std::uint64_t{1} << 63U) ? static_cast<std::int64_t>(u)
                                         : -static_cast<std::int64_t>(~u) - 1;
}

std::vector<SiteIntent> sites_detail::intents_of(const Facts& facts, const SitesTuning& t) {
    const SitesInput& input = facts.in;
    std::vector<SiteIntent> out;
    // 5.1: battlefields and barrows.
    for (const Battle& b : facts.battles()) {
        SiteIntent field{0, SITE_KIND_BATTLEFIELD, 0, b.region, 0, b.winner, b.year, b.id};
        out.push_back(field);
        if (facts.barrow_qualifies(b, t.barrow_min_dead)) {
            field.kind = SITE_KIND_BARROW;
            out.push_back(field);
        }
    }
    // Tombs and graves.
    for (const db::FigureRow& f : input.figures) {
        const bool tomb = facts.died_at_home(f);
        if (tomb) {
            SiteIntent i{0, SITE_KIND_TOMB, f.id, 0, 0, f.civ, f.died.value_or(0), f.death_event};
            if (f.role == 1) {
                const db::SettlementRow* s = facts.settlement(f.death_settlement);
                if (s == nullptr) {
                    fail("figure f" + num(f.id) + " died at settlement " + num(f.death_settlement) +
                         ", which does not exist");
                }
                i.region = s->region;
                i.settlement = s->id;
            } else {
                const db::SiteRow* tower = facts.site(facts.tower_of(f));
                if (tower == nullptr) {
                    fail("figure f" + num(f.id) + " has a tower that does not exist");
                }
                i.region = tower->region;
                i.settlement = tower->settlement;
            }
            out.push_back(i);
        }
        const std::int64_t origin = facts.grave_origin(f.id);  // L-S2: a 116, else a holding's event
        if (!tomb && origin != 0 && !facts.rests_in_barrow(f)) {
            const db::EventRow* e = facts.event(origin);
            if (e == nullptr) {
                fail("the grave of figure f" + num(f.id) + " has an origin event e" + num(origin) +
                     " that does not exist");
            }
            SiteIntent i{0, SITE_KIND_GRAVE, f.id, 0, 0, facts.role_first(*e, "civilization"), e->year, e->id};
            out.push_back(i);
        }
    }
    // Ruins.
    for (const db::SettlementRow& s : input.settlements) {
        if (s.ruined_year) {
            out.push_back(SiteIntent{0, SITE_KIND_RUIN, s.id, s.region, s.id, s.owner_civ, *s.ruined_year,
                                     s.ruin_event});
        }
    }
    // 5.2: ascending (origin_event, kind, key), ids from H + 1.
    std::stable_sort(out.begin(), out.end(), [](const SiteIntent& a, const SiteIntent& b) {
        return std::make_tuple(a.origin_event, a.kind, a.key) < std::make_tuple(b.origin_event, b.kind, b.key);
    });
    const std::int64_t h = input.sites.empty() ? 0 : input.sites.back().id;
    for (std::size_t k = 0; k < out.size(); ++k) {
        out[k].id = h + 1 + static_cast<std::int64_t>(k);
    }
    return out;
}

std::vector<SiteIntent> site_intents(const SitesInput& input, const SitesTuning& t) {
    const Facts facts(input);
    return sites_detail::intents_of(facts, t);
}

SitesResult derive_sites(const SitesInput& input, const SitesTuning& t, const PrizesTuning& pt) {
    SitesResult r;
    const Facts facts(input);
    const std::vector<SiteIntent> intents = sites_detail::intents_of(facts, t);
    sites_detail::Placed placed = sites_detail::place_all(facts, t, intents);
    r.derived = std::move(placed.rows);
    r.levels = std::move(placed.levels);
    r.anchors = std::move(placed.anchors);
    r.fallbacks = placed.fallbacks;
    // P6-04a 3 steps 2 to 5: the plan on P6-04's rows, then the dens.
    const std::int64_t h = input.sites.empty() ? 0 : input.sites.back().id;
    const std::int64_t l = h + static_cast<std::int64_t>(r.derived.size());
    sites_detail::PrizePlan plan;
    {
        const sites_detail::DerivedIndex first(facts, r.derived);
        plan = sites_detail::plan_prizes(facts, first, t, pt, r.derived);
    }
    sites_detail::Placed dens = sites_detail::place_dens(facts, t, pt, r.derived, plan, l + 1);
    std::vector<std::int64_t> den_sites;
    for (const db::DerivedSiteRow& d : dens.rows) {
        den_sites.push_back(d.id);
        r.derived.push_back(d);
    }
    r.levels.insert(r.levels.end(), dens.levels.begin(), dens.levels.end());
    r.anchors.insert(r.anchors.end(), dens.anchors.begin(), dens.anchors.end());
    r.den_fallbacks = dens.fallbacks;
    for (const db::SiteRow& s : input.sites) {
        r.layouts.push_back(db::SiteLayoutRow{s.id, layout_seed(input.seed, s.id)});
    }
    for (const db::DerivedSiteRow& d : r.derived) {
        r.layouts.push_back(db::SiteLayoutRow{d.id, layout_seed(input.seed, d.id)});
    }
    const sites_detail::DerivedIndex index(facts, r.derived);
    sites_detail::PrizeOutcome o = sites_detail::finish_prizes(facts, index, t, pt, r.derived, plan, den_sites);
    r.dungeons = std::move(o.dungeons);
    r.links = std::move(o.links);
    r.prizes = std::move(o.prizes);
    r.floor_applied = o.floor_applied;
    r.floor_added = o.floor_added;
    r.floor_short = o.floor_short;
    r.floor_guarded = o.floor_guarded;
    r.floor_unguarded = o.floor_unguarded;
    return r;
}

SitesResult derive_sites(const SitesInput& input, const SitesTuning& t) {
    return derive_sites(input, t, PrizesTuning{});
}

SitesHistoryRows sites_history_rows(const history::LoadedHistory& history) {
    SitesHistoryRows out;
    for (const history::HistoryView::Event& e : history.view.events()) {
        out.events.push_back(e.row);
        for (const db::EventParticipantRow& p : e.participants) {
            out.event_participants.push_back(p);
        }
        for (std::size_t k = 0; k < e.values.size(); ++k) {
            out.event_values.push_back(db::EventValueRow{e.row.id, static_cast<std::int64_t>(k) + 1, e.values[k]});
        }
        std::vector<std::int64_t> causes = e.causes;
        std::stable_sort(causes.begin(), causes.end());
        for (const std::int64_t c : causes) {
            out.event_causes.push_back(db::EventCauseRow{e.row.id, c});
        }
    }
    return out;
}

SitesInput sites_input_of(const history::LoadedHistory& history, const SitesHistoryRows& rows, std::uint64_t seed,
                          std::int32_t n) {
    SitesInput in;
    in.seed = seed;
    in.n = n;
    in.end_year = history.tables.end_year;
    in.events = rows.events;
    in.event_participants = rows.event_participants;
    in.event_values = rows.event_values;
    in.event_causes = rows.event_causes;
    in.settlements = history.tables.settlements;
    in.sites = history.tables.sites;
    in.figures = history.tables.figures;
    in.monsters = history.tables.monsters;
    in.monster_kinds = history.tables.monster_kinds;
    in.artifact_holdings = history.tables.artifact_holdings;
    in.books = history.tables.books;
    in.factions = history.tables.factions;
    in.artifacts = history.tables.artifacts;
    in.gods = history.tables.gods;
    in.relations = history.tables.relations;
    in.beasts = history.tables.beasts;
    in.beast_populations = history.tables.beast_populations;
    in.settlement_census = history.tables.census;
    return in;
}

}  // namespace worldgen::derive

namespace worldgen::stages {

namespace {

std::vector<std::int64_t> layer_values(const StageContext& context, std::string_view name) {
    const db::LayerGrid& g = context.layer(name);
    std::vector<std::int64_t> out;
    std::visit(
        [&out](const auto& v) {
            out.reserve(v.size());
            for (const auto x : v) {
                out.push_back(static_cast<std::int64_t>(x));
            }
        },
        g.values);
    return out;
}

}  // namespace

derive::SitesInput sites_input_from(StageContext& context) {
    derive::SitesInput in;
    in.seed = context.seed();
    in.n = static_cast<std::int32_t>(context.map_size());
    in.end_year = context.history_params().span;
    in.regions = context.regions();
    in.passes = context.passes();
    in.roads = context.roads();
    in.events = context.events();
    in.event_participants = context.event_participants();
    in.event_values = context.event_values();
    in.event_causes = context.event_causes();
    in.settlements = context.settlements();
    in.sites = context.sites();
    in.figures = context.figures();
    in.monsters = context.monsters();
    in.monster_kinds = context.monster_kinds();
    in.artifact_holdings = context.artifact_holdings();
    in.books = context.books();
    in.factions = context.factions();
    in.artifacts = context.artifacts();
    in.gods = context.gods();
    in.relations = context.relations();
    in.beasts = context.beasts();
    in.beast_populations = context.beast_populations();
    in.settlement_census = context.settlement_census();
    in.region_borders = context.region_borders();
    return in;
}

void run_sites(StageContext& context) {
    if (context.regions().empty()) {
        derive::sites_detail::fail("input precondition: no region rows");
    }
    const derive::SitesTuning t = derive::sites_tuning_from(context.content());
    const derive::PrizesTuning pt = derive::prizes_tuning_from(context.content());
    const std::vector<std::int64_t> water = layer_values(context, "water");
    const std::vector<std::int64_t> walk = layer_values(context, "walk_area");
    const std::vector<std::int64_t> region = layer_values(context, "region");
    const std::vector<std::int64_t> elevation = layer_values(context, "elevation");
    derive::SitesInput in = sites_input_from(context);
    in.water = water;
    in.walk_area = walk;
    in.region = region;
    in.elevation = elevation;
    const derive::SitesResult r = derive::derive_sites(in, t, pt);
    for (const db::DerivedSiteRow& row : r.derived) {
        context.write_derived_site(row);
    }
    for (const db::SiteLayoutRow& row : r.layouts) {
        context.write_site_layout(row);
    }
    for (const db::DungeonTableRow& row : r.dungeons) {
        context.write_dungeon(row);
    }
    for (const db::EventSiteTableRow& row : r.links) {
        context.write_event_site(row);
    }
    for (const db::DungeonPrizeRow& row : r.prizes) {
        context.write_dungeon_prize(row);
    }
    context.set_meta_integer(derive::META_SITES_BARROW_MIN_DEAD, t.barrow_min_dead);
    context.set_meta_integer(derive::META_SITES_DEN_FALLBACKS, r.den_fallbacks);
    context.set_meta_integer(derive::META_SITES_FALLBACKS, r.fallbacks);
    for (const derive::PrizesField& f : derive::prizes_fields()) {  // reading: the tuning for the reader checks
        context.set_meta_integer(std::string(derive::META_PRIZES_PREFIX) + std::string(f.name), pt.*(f.member));
    }
    context.set_meta_integer(derive::META_PRIZES_FLOOR_APPLIED, r.floor_applied ? 1 : 0);
    // P6-07b 4.8 and 8: the counts of the floor of findables.
    context.set_meta_integer(derive::META_PRIZES_FLOOR_ADDED, r.floor_added);
    context.set_meta_integer(derive::META_PRIZES_FLOOR_SHORT, r.floor_short);
    context.set_meta_integer(derive::META_PRIZES_FLOOR_GUARDED, r.floor_guarded);
    context.set_meta_integer(derive::META_PRIZES_FLOOR_UNGUARDED, r.floor_unguarded);
}

}  // namespace worldgen::stages
