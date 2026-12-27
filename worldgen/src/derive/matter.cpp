// Stage P6-09b matter (spec docs/specs/p6-09b-great-matter.md 3, 4, 7, 13,
// 14), amended by P6-09e (docs/specs/p6-09e-matter-sides.md 4 to 6, 14, 15:
// fifteen kinds, forty-seven fields, twenty-five counts, the two-sided
// preference of the choice, the four new tables): the kind catalogue, the data and tuning, the shared lookups
// (MatterFacts), the choice and the ladder of 7, the lesser matters, the
// order of rows of 14.2, the meta keys of 14.3, and the stage.

#include "worldgen/derive/matter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <set>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/matter_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/places.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/stages/hooks.hpp"
#include "worldgen/stages/matter.hpp"
#include "worldgen/stages/sites.hpp"
#include "worldgen/stages/structures.hpp"

namespace worldgen::derive {

namespace matter_detail {

void fail(const std::string& what) {
    throw FatalError("matter: " + what);
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

bool same_place(const Loc& a, const Loc& b) noexcept {
    if (a.form != b.form) {
        return false;
    }
    switch (a.form) {
        case MATTER_FORM_SITE: return a.site == b.site;
        case MATTER_FORM_SETTLEMENT: return a.settlement == b.settlement;
        case MATTER_FORM_REGION: return a.region == b.region;
        case MATTER_FORM_CELL: return a.x == b.x && a.y == b.y;
        default: return true;
    }
}

bool cand_before(const Cand& a, const Cand& b) noexcept {
    if (a.score != b.score) {
        return a.score > b.score;
    }
    if (a.kind != b.kind) {
        return a.kind < b.kind;
    }
    if (a.subject_type != b.subject_type) {
        return a.subject_type < b.subject_type;
    }
    return a.subject < b.subject;
}

Thresholds thresholds_of(const MatterTuning& t, bool relaxed) noexcept {
    Thresholds h;
    h.refuge_max_towns = t.refuge_max_towns;
    if (relaxed) {  // 7.2 step 2: compiled constants
        h.relic_min_corruptions = 1;
        h.scourge_min_raids = 1;
        h.refuge_min_lost = 2;
        h.fallen_min_towns = 1;
        h.fallen_min_years = 0;
        h.fallen_min_remnants = 0;
        h.war_min_years = 0;
        h.dominion_min_vassals = 1;
        h.faith_min_towns = 1;
        h.blight_min_strength = 1;
        h.besieged_min_lost = 2;  // P6-09e 4.4
        h.besieged_permille = 334;
        h.enmity_min_wars = 2;
    } else {
        h.relic_min_corruptions = t.relic_min_corruptions;
        h.scourge_min_raids = t.scourge_min_raids;
        h.refuge_min_lost = t.refuge_min_lost;
        h.fallen_min_towns = t.fallen_min_towns;
        h.fallen_min_years = t.fallen_min_years;
        h.fallen_min_remnants = 1;
        h.war_min_years = t.war_min_years;
        h.dominion_min_vassals = t.dominion_min_vassals;
        h.faith_min_towns = t.faith_min_towns;
        h.blight_min_strength = t.blight_min_strength;
        h.besieged_min_lost = t.besieged_min_lost;
        h.besieged_permille = t.besieged_permille;
        h.enmity_min_wars = t.enmity_min_wars;
    }
    return h;
}

// --- MatterFacts -----------------------------------------------------------------------------

namespace {

template <class Row, class KeyFn>
void require_order(std::span<const Row> rows, std::string_view table, bool strict, const KeyFn& key) {
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const auto a = key(rows[i - 1]), b = key(rows[i]);
        if (strict ? !(a < b) : (b < a)) {
            fail("input " + std::string(table) + " rows are not in key order");
        }
    }
}

}  // namespace

MatterFacts::MatterFacts(const MatterInput& input) : in(input), f(input.world) {
    const auto id = [](const auto& r) { return r.id; };
    require_order(in.region_names, "region_name", true,
                  [](const db::RegionNameRow& r) { return std::make_pair(r.region, r.from_year); });
    require_order(in.chronicles, "chronicle", true, id);
    require_order(in.land_marks, "land_mark", true, id);
    require_order(in.quest_hooks, "quest_hook", true, id);
    require_order(in.quest_hook_params, "quest_hook_param", true,
                  [](const db::QuestHookParamRow& r) { return std::make_pair(r.hook, r.seq); });
    require_order(in.quest_template_params, "quest_template_param", true,
                  [](const db::QuestTemplateParamRow& r) { return std::make_pair(r.templ, r.seq); });
    require_order(in.structures, "structure", true, id);
    require_order(in.structure_sites, "structure_site", true, [](const db::StructureSiteTableRow& r) { return r.site; });
    require_order(in.world.region_control, "region_control", true,
                  [](const db::RegionControlRow& r) { return std::make_pair(r.region, r.from_year); });
    if (in.kinds.size() != static_cast<std::size_t>(MATTER_KIND_COUNT)) {
        fail("the kind data holds " + num(static_cast<std::int64_t>(in.kinds.size())) + " kinds, not 15");
    }
    for (const db::StructureSiteTableRow& s : in.structure_sites) {  // ascending site
        if (s.role == 1 || s.role == 2) {
            covering_.emplace(s.site, s.structure);
            covered_[s.structure].push_back(s.site);
        }
    }
    for (const db::StructureTableRow& s : in.structures) {  // ascending id
        if (s.owner_type == STRUCTURE_OWNER_SETTLEMENT) {
            hold_of_.emplace(s.owner_id, s.id);  // the smallest id stays
        }
        if (s.great == 1) {
            greats_.push_back(s.id);
        }
    }
    for (const db::EventSiteTableRow& e : in.event_sites) {
        events_at_site_[e.site].push_back(e.event);
    }
    for (auto& [site, events] : events_at_site_) {
        std::stable_sort(events.begin(), events.end());
        events.erase(std::unique(events.begin(), events.end()), events.end());
    }
    for (std::size_t i = 0; i < in.land_marks.size(); ++i) {  // ascending id: the smallest row stays
        if (in.land_marks[i].event != 0) {
            mark_of_event_.emplace(in.land_marks[i].event, i);
        }
    }
    for (const db::RegionControlRow& r : in.world.region_control) {
        if (!r.to_year) {
            controller_.emplace(r.region, r.civ);
        }
    }
    // --- P6-09e ---
    require_order(in.race_relations, "race_relation", true, [](const db::RaceRelationRow& r) {
        return std::make_tuple(r.race_a, r.race_b, r.year);
    });
    for (const Id e : f.of_kind(HookFacts::kind("war_declared"))) {  // ascending
        const Id a = f.role_first(e, "attacker"), d = f.role_first(e, "defender");
        if (a != 0 && d != 0 && a != d) {
            wars_[{std::min(a, d), std::max(a, d)}].push_back(e);
        }
    }
    for (const db::EventCauseRow& c : in.world.event_causes) {
        causes_[c.event].push_back(c.cause);
    }
    for (auto& [event, causes] : causes_) {
        std::stable_sort(causes.begin(), causes.end());
        causes.erase(std::unique(causes.begin(), causes.end()), causes.end());
    }
    for (const db::RelationRow& r : in.world.relations) {  // table order: the first row of a key stays
        if (r.until) {
            continue;
        }
        in_force_.emplace(r.kind, r.a_type, r.a_id, r.b_type, r.b_id);
        if (r.a_type == T_CIV && r.b_type == T_CIV && (r.kind == "alliance" || r.kind == "vassal")) {
            Id& since = bond_since_[std::make_tuple(r.kind, std::min(r.a_id, r.b_id), std::max(r.a_id, r.b_id))];
            since = std::max(since, r.since_event);
        }
        if (r.a_type == T_CIV && r.b_type == T_CIV &&
            (r.kind == "war" || r.kind == "enmity" || r.kind == "alliance" || r.kind == "trade")) {
            partners_[{r.kind, r.a_id}].push_back(r.b_id);
            partners_[{r.kind, r.b_id}].push_back(r.a_id);
        }
        if (r.kind == "vassal" && r.a_type == T_CIV && r.b_type == T_CIV) {
            vassal_since_.emplace(std::make_pair(r.a_id, r.b_id), r.since_event);
        }
        if (r.kind == "serves" && r.a_type == T_FACTION) {
            serves_.emplace(r.a_id, r.b_id);
        }
    }
    for (auto& [key, list] : partners_) {
        std::stable_sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
    }
    // 0: M(o): the figure named last, by event id, by the order's 136 or a 140.
    std::map<Id, std::pair<Id, Id>> named;  // order -> (event, figure)
    const auto name_master = [&](std::string_view kind, std::string_view role) {
        for (const Id e : f.of_kind(HookFacts::kind(kind))) {
            const Id o = f.role_first(e, "order");
            std::pair<Id, Id>& slot = named[o];
            if (o != 0 && e > slot.first) {
                slot = {e, f.role_first(e, role)};
            }
        }
    };
    name_master("order_founded", "founder");
    name_master("order_master", "figure");
    for (const auto& [o, slot] : named) {
        const db::FigureRow* g = slot.second != 0 ? by_id(in.world.figures, slot.second) : nullptr;
        if (g != nullptr && !g->died && g->status == 1) {
            masters_.emplace(o, g->id);
        }
    }
    // 0 (r3): the latest parting of each pair of realms: the vassal_freed or
    // vassal_rebelled of the largest id naming the two, and its freed realm.
    const auto partings = [&](std::string_view kind, std::string_view freed_role) {
        for (const Id e : f.of_kind(HookFacts::kind(kind))) {  // ascending
            const Id v = f.role_first(e, freed_role), o = f.role_first(e, "overlord");
            if (v == 0 || o == 0 || v == o) {
                continue;
            }
            std::pair<Id, Id>& slot = parted_[{std::min(v, o), std::max(v, o)}];
            if (e > slot.first) {
                slot = {e, v};
            }
        }
    };
    partings("vassal_freed", "vassal");
    partings("vassal_rebelled", "rebel");
    for (const db::QuestHookRow& h : in.quest_hooks) {
        if (h.templ == 19) {  // vassal_grievance (P6-07 5.1)
            if (h.giver_type == T_CIV) grievance_.insert(h.giver_id);
            if (h.target_type == T_CIV) grievance_.insert(h.target_id);
        }
    }
}

Ref MatterFacts::heart_entity(const Loc& heart) {
    switch (heart.form) {
        case MATTER_FORM_SITE: return {T_SITE, heart.site};
        case MATTER_FORM_SETTLEMENT: return {T_SETTLEMENT, heart.settlement};
        case MATTER_FORM_REGION:
        case MATTER_FORM_CELL: return {hooks_detail::T_REGION, heart.region};
        default: return {0, 0};
    }
}

const std::vector<Id>& MatterFacts::war_events(Id p, Id q) const {
    const auto it = wars_.find({std::min(p, q), std::max(p, q)});
    return it == wars_.end() ? empty_ : it->second;
}

const std::vector<Id>& MatterFacts::causes_of(Id event) const {
    const auto it = causes_.find(event);
    return it == causes_.end() ? empty_ : it->second;
}

std::vector<Id> MatterFacts::naming_both(Id p, Id q) const {
    const std::vector<Id>& a = f.of_entity(T_CIV, p);
    const std::vector<Id>& b = f.of_entity(T_CIV, q);
    std::vector<Id> out;
    std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(out));
    return out;
}

bool MatterFacts::in_force(std::string_view kind, Id a_type, Id a, Id b_type, Id b) const {
    // The audit's A7: one key type, so the lookup has one meaning on every compiler.
    return in_force_.find(ForceKey{std::string(kind), a_type, a, b_type, b}) != in_force_.end();
}

Id MatterFacts::bond_since(std::string_view kind, Id p, Id q) const {
    const auto it = bond_since_.find(std::make_tuple(std::string(kind), std::min(p, q), std::max(p, q)));
    return it == bond_since_.end() ? 0 : it->second;
}

Id MatterFacts::realm_of(const Ref& p) const {
    Id realm = 0;
    if (p.first == T_CIV) {
        realm = p.second;
    } else if (p.first == T_FIGURE) {
        const db::FigureRow* g = by_id(in.world.figures, p.second);
        realm = g != nullptr ? g->civ : 0;
    } else if (p.first == T_FACTION) {
        const db::FactionRow* o = by_id(in.world.factions, p.second);
        if (o != nullptr && o->kind == 3) {
            const Id served = serves(o->id);
            realm = served != 0 ? served : o->civ;
        }
    }
    return realm != 0 && f.live(realm) ? realm : 0;
}

Id MatterFacts::freed_of(Id p, Id q) const {
    if (p == 0 || q == 0 || p == q) {
        return 0;
    }
    const auto it = parted_.find({std::min(p, q), std::max(p, q)});
    if (it == parted_.end()) {
        return 0;
    }
    if (in_force("vassal", T_CIV, p, T_CIV, q) || in_force("vassal", T_CIV, q, T_CIV, p)) {
        return 0;
    }
    if (joined("alliance", p, q) && bond_since("alliance", p, q) > it->second.first) {
        return 0;
    }
    return it->second.second;
}

Id MatterFacts::cast_out(Id artifact) const {
    if (artifact == 0 || by_id(in.world.artifacts, artifact) == nullptr) {
        return 0;
    }
    const Id k119 = HookFacts::kind("artifact_cast_out"), k112 = HookFacts::kind("artifact_taken"),
             k115 = HookFacts::kind("artifact_recovered");
    const std::vector<Id>& events = f.of_entity(T_ARTIFACT, artifact);  // ascending
    Id x = 0, k = 0;
    for (auto it = events.rbegin(); it != events.rend(); ++it) {  // the latest first
        const db::EventRow* e = f.event(*it);
        if (e != nullptr && e->kind == k119 && f.names(*e, "artifact", artifact)) {
            x = e->id;
            k = f.role_first(*e, "civilization");
            break;
        }
    }
    if (k == 0 || !f.live(k)) {
        return 0;
    }
    const db::ArtifactHoldingRow* h = f.open_holding(artifact);
    if (h != nullptr && h->holder_type == T_CIV && h->holder == k) {
        return 0;
    }
    for (auto it = std::upper_bound(events.begin(), events.end(), x); it != events.end(); ++it) {
        const db::EventRow* e = f.event(*it);
        if (e == nullptr || !f.names(*e, "artifact", artifact)) {
            continue;
        }
        if ((e->kind == k112 && f.names(*e, "taker", k)) || (e->kind == k115 && f.names(*e, "civilization", k))) {
            return 0;
        }
    }
    return k;
}

std::int64_t MatterFacts::dead(Id event) const {
    const db::EventRow* e = f.event(event);
    if (e == nullptr) {
        return 0;
    }
    return std::max<std::int64_t>(0, f.value(*e, "dead")) + std::max<std::int64_t>(0, f.value(*e, "winner_dead")) +
           std::max<std::int64_t>(0, f.value(*e, "loser_dead"));
}

std::vector<Id> MatterFacts::refuge_wars(const Cand& c) const {
    std::vector<Id> out;
    if (c.kind != MATTER_KIND_LAST_REFUGE) {
        return out;
    }
    Id foe = 0;
    for (const CoreActor& a : c.core) {
        if (a.role == MATTER_ROLE_THREAT && a.type == T_CIV && a.id != 0) {
            foe = a.id;
            break;
        }
    }
    if (foe == 0) {
        return out;
    }
    std::set<Id> kinds;
    for (const std::string_view key :
         {std::string_view("war_declared"), std::string_view("battle"), std::string_view("battle_at_pass"),
          std::string_view("siege"), std::string_view("sacked"), std::string_view("settlement_captured"),
          std::string_view("peace"), std::string_view("truce"), std::string_view("region_ceded"),
          std::string_view("civ_conquered"), std::string_view("war_won"), std::string_view("refuge_held"),
          std::string_view("settlements_ceded"), std::string_view("allied_battle"), std::string_view("battle_led")}) {
        kinds.insert(HookFacts::kind(key));
    }
    for (const db::CivilizationRow& row : in.world.civilizations) {  // ascending id: C_r, ended realms included
        if (row.race != c.subject || row.id == foe) {
            continue;
        }
        for (const Id e : naming_both(foe, row.id)) {
            if (kinds.count(f.event_kind(e)) != 0) {
                out.push_back(e);
            }
        }
    }
    std::stable_sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

bool MatterFacts::joined(std::string_view kind, Id p, Id q) const {
    return in_force(kind, T_CIV, p, T_CIV, q) || in_force(kind, T_CIV, q, T_CIV, p);
}

const std::vector<Id>& MatterFacts::partners(std::string_view kind, Id c) const {
    const auto it = partners_.find(std::make_pair(std::string(kind), c));
    return it == partners_.end() ? empty_ : it->second;
}

Id MatterFacts::vassal_since(Id v, Id o) const {
    const auto it = vassal_since_.find({v, o});
    return it == vassal_since_.end() ? 0 : it->second;
}

Id MatterFacts::serves(Id order) const {
    const auto it = serves_.find(order);
    return it == serves_.end() ? 0 : it->second;
}

Id MatterFacts::master(Id order) const {
    const auto it = masters_.find(order);
    return it == masters_.end() ? 0 : it->second;
}

bool MatterFacts::aggrieved(Id v, Id o) const {
    if (!in_force("vassal", T_CIV, v, T_CIV, o)) {
        return false;
    }
    if (grievance_.count(v) != 0) {
        return true;
    }
    const Id since = vassal_since(v, o);
    const Id k124 = HookFacts::kind("vassal_refused"), k125 = HookFacts::kind("vassal_rebelled");
    const std::vector<Id>& events = f.of_entity(T_CIV, v);  // ascending
    for (auto it = std::upper_bound(events.begin(), events.end(), since); it != events.end(); ++it) {
        const db::EventRow* e = f.event(*it);
        if (e == nullptr) {
            continue;
        }
        if ((e->kind == k125 && f.names(*e, "rebel", v) && f.names(*e, "overlord", o)) ||
            (e->kind == k124 && f.names(*e, "vassal", v) && f.names(*e, "overlord", o))) {
            return true;
        }
    }
    return false;
}

bool MatterFacts::evil_god(Id god) const {
    const db::GodRow* g = god != 0 ? by_id(in.world.gods, god) : nullptr;
    return g != nullptr && g->camp == 2;
}

bool MatterFacts::evil_realm(Id civ) const {
    const db::CivilizationRow* c = civ != 0 ? by_id(in.world.civilizations, civ) : nullptr;
    const db::RaceRow* r = c != nullptr ? by_id(in.world.races, c->race) : nullptr;
    return r != nullptr && r->camp == 2;
}

bool MatterFacts::is_cult(Id faction) const {
    const db::FactionRow* x = faction != 0 ? by_id(in.world.factions, faction) : nullptr;
    return x != nullptr && x->kind == 1 && !x->ended_year;
}

bool MatterFacts::is_order(Id faction) const {
    const db::FactionRow* x = faction != 0 ? by_id(in.world.factions, faction) : nullptr;
    return x != nullptr && x->kind == 3 && !x->ended_year;
}

std::vector<Id> MatterFacts::hidden_towns(Id cult, bool standing_only) const {
    std::vector<Id> out;
    for (const db::RelationRow* r : f.relations("hidden_in")) {
        if (!r->until && r->a_type == T_FACTION && r->a_id == cult && r->b_type == T_SETTLEMENT &&
            by_id(in.world.settlements, r->b_id) != nullptr && (!standing_only || f.stands(r->b_id))) {
            out.push_back(r->b_id);
        }
    }
    std::stable_sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

Id MatterFacts::heart_holder(const Loc& heart) const {
    const db::SettlementRow* u = heart.settlement != 0 ? by_id(in.world.settlements, heart.settlement) : nullptr;
    if (u != nullptr && !u->ruined_year && f.live(u->owner_civ)) {
        return u->owner_civ;
    }
    const Id realm = controller(heart.region);
    return f.live(realm) ? realm : 0;
}

Loc MatterFacts::court_of(Id type, Id id) const {
    switch (type) {
        case T_CIV: return f.live(id) ? seat_place(id) : Loc{};
        case T_FACTION: {
            const db::FactionRow* x = by_id(in.world.factions, id);
            if (x == nullptr) {
                return {};
            }
            if (x->kind == 3) {
                return site_loc(f.last_seat(id));  // its open seat is L(o) when open
            }
            if (x->seat != 0 && f.site_open(x->seat)) {
                return site_loc(x->seat);
            }
            const db::SettlementRow* best = nullptr;
            for (const Id u : hidden_towns(id, false)) {  // ascending id: a tie keeps the smaller
                const db::SettlementRow* row = by_id(in.world.settlements, u);
                if (best == nullptr || row->population > best->population) {
                    best = row;
                }
            }
            return best != nullptr ? settlement_loc(best->id) : Loc{};
        }
        case T_FIGURE: {
            const db::FigureRow* g = by_id(in.world.figures, id);
            return g != nullptr && !g->died && f.live(g->civ) ? seat_place(g->civ) : Loc{};
        }
        default: return {};
    }
}

Ref MatterFacts::holder_of_object(Id type, Id id) const {
    const auto of_settlement = [this](Id u) -> Ref {
        const db::SettlementRow* row = u != 0 ? by_id(in.world.settlements, u) : nullptr;
        return row != nullptr && !row->ruined_year && row->owner_civ != 0 ? Ref{T_CIV, row->owner_civ} : Ref{0, 0};
    };
    switch (type) {
        case T_ARTIFACT: {
            const db::ArtifactHoldingRow* h = f.open_holding(id);
            return h != nullptr && h->state >= 1 && h->state <= 3 && h->holder != 0 ? Ref{h->holder_type, h->holder}
                                                                                   : Ref{0, 0};
        }
        case T_SITE: {
            if (const db::SiteRow* s = by_id(in.world.sites, id)) {
                if (s->monster != 0 && f.living_monster(s->monster)) {
                    return {T_MONSTER, s->monster};
                }
                return of_settlement(s->settlement);
            }
            if (const db::DerivedSiteRow* d = by_id(in.world.derived_sites, id)) {
                return of_settlement(d->settlement);
            }
            return {0, 0};
        }
        case T_SETTLEMENT: return of_settlement(id);
        case hooks_detail::T_REGION: {
            const Id realm = controller(id);
            return realm != 0 ? Ref{T_CIV, realm} : Ref{0, 0};
        }
        default: return {0, 0};
    }
}

std::int64_t MatterFacts::race_band(Id a, Id b) const {
    std::int64_t band = -1, year = 0;
    bool any = false;
    for (const db::RaceRelationRow& r : in.race_relations) {  // ascending: a tie keeps the first
        if (((r.race_a == a && r.race_b == b) || (r.race_a == b && r.race_b == a)) && (!any || r.year > year)) {
            band = r.band;
            year = r.year;
            any = true;
        }
    }
    return band;
}

const MatterKindData& MatterFacts::kind_data(int kind) const {
    return in.kinds[static_cast<std::size_t>(kind - 1)];
}

std::span<const db::EventParticipantRow> MatterFacts::participants(Id event) const {
    const std::span<const db::EventParticipantRow> all = in.world.event_participants;
    const auto lo = std::lower_bound(all.begin(), all.end(), event,
                                     [](const db::EventParticipantRow& p, Id x) { return p.event < x; });
    auto hi = lo;
    while (hi != all.end() && hi->event == event) {
        ++hi;
    }
    return all.subspan(static_cast<std::size_t>(lo - all.begin()), static_cast<std::size_t>(hi - lo));
}

bool MatterFacts::names_entity(Id event, Id type, Id id) const {
    for (const db::EventParticipantRow& p : participants(event)) {
        if (p.entity_type == type && p.entity_id == id) {
            return true;
        }
    }
    return false;
}

Id MatterFacts::first_of_type(Id event, Id type, Id except) const {
    for (const db::EventParticipantRow& p : participants(event)) {
        if (p.entity_type == type && p.entity_id != except) {
            return p.entity_id;
        }
    }
    return 0;
}

Id MatterFacts::latest_naming(std::span<const Id> xs, Id type, Id id) const {
    const std::vector<Id>& of = f.of_entity(type, id);  // ascending
    for (auto it = of.rbegin(); it != of.rend(); ++it) {
        if (std::binary_search(xs.begin(), xs.end(), *it)) {
            return *it;
        }
    }
    return 0;
}

Loc MatterFacts::site_loc(Id site) const {
    if (site == 0) {
        return {};
    }
    if (const db::SiteRow* s = by_id(in.world.sites, site)) {
        return Loc{MATTER_FORM_SITE, s->id, s->settlement, s->region, s->x, s->y};
    }
    if (const db::DerivedSiteRow* d = by_id(in.world.derived_sites, site)) {
        return Loc{MATTER_FORM_SITE, d->id, d->settlement, d->region, d->x, d->y};
    }
    return {};
}

Loc MatterFacts::settlement_loc(Id settlement) const {
    const db::SettlementRow* u = settlement != 0 ? by_id(in.world.settlements, settlement) : nullptr;
    return u != nullptr ? Loc{MATTER_FORM_SETTLEMENT, 0, u->id, u->region, u->x, u->y} : Loc{};
}

Loc MatterFacts::region_loc(Id region) const {
    const db::RegionRow* r = region != 0 ? by_id(in.world.regions, region) : nullptr;
    return r != nullptr ? Loc{MATTER_FORM_REGION, 0, 0, r->id, r->seed_x, r->seed_y} : Loc{};
}

Loc MatterFacts::cell_loc(Id region, Id x, Id y) const {
    const db::RegionRow* r = region != 0 ? by_id(in.world.regions, region) : nullptr;
    return r != nullptr ? Loc{MATTER_FORM_CELL, 0, 0, r->id, x, y} : Loc{};
}

Loc MatterFacts::seat_place(Id civ) const {
    const db::CivilizationRow* c = civ != 0 ? by_id(in.world.civilizations, civ) : nullptr;
    if (c == nullptr) {
        return {};
    }
    if (!c->ended_year) {  // live: cap(c), else the home region
        const Id u = f.cap(civ);
        return u != 0 ? settlement_loc(u) : region_loc(c->home_region);
    }
    const Id u = c->capital;
    if (u == 0 || by_id(in.world.settlements, u) == nullptr) {
        return region_loc(c->home_region);
    }
    if (f.stands(u)) {
        return settlement_loc(u);
    }
    const Id ruin = ruin_site_of(f.place_world(), u);
    return ruin != 0 ? site_loc(ruin) : settlement_loc(u);
}

MatterFacts::ArtLoc MatterFacts::artifact_loc(Id artifact) const {
    const db::ArtifactHoldingRow* h = f.open_holding(artifact);
    if (h == nullptr) {
        return {};
    }
    switch (h->state) {
        case 1: {  // kept by realm k
            const db::CivilizationRow* k =
                h->holder_type == T_CIV ? by_id(in.world.civilizations, h->holder) : nullptr;
            if (k == nullptr) {
                return {};
            }
            const Id u = f.cap(k->id);
            const Loc l = u != 0 ? settlement_loc(u) : region_loc(k->home_region);
            return ArtLoc{l, l.form != 0 ? k->id : 0};
        }
        case 2: {  // borne by figure f
            const db::FigureRow* g = h->holder_type == T_FIGURE ? by_id(in.world.figures, h->holder) : nullptr;
            return g != nullptr && f.live(g->civ) ? ArtLoc{seat_place(g->civ), 0} : ArtLoc{};
        }
        case 3: {  // hoarded by monster m
            const db::MonsterRow* m = h->holder_type == T_MONSTER ? by_id(in.world.monsters, h->holder) : nullptr;
            return m != nullptr ? ArtLoc{site_loc(m->lair_site), 0} : ArtLoc{};
        }
        case 4: {  // lost
            const Id p = f.prize_site(artifact);
            return ArtLoc{p != 0 ? site_loc(p) : cell_loc(h->region, h->x, h->y), 0};
        }
        case 5: {  // buried
            const Id p = f.prize_site(artifact);
            if (p != 0) {
                return ArtLoc{site_loc(p), 0};
            }
            const Id r = h->holder_type == T_FIGURE ? f.rest(h->holder) : 0;
            return ArtLoc{site_loc(r), 0};
        }
        case 6: return ArtLoc{site_loc(h->site), 0};
        default: return {};
    }
}

std::string MatterFacts::region_name_at_end(Id region) const {
    const std::span<const db::RegionNameRow> names = in.region_names;  // ascending (region, from_year)
    auto it = std::lower_bound(names.begin(), names.end(), region + 1,
                               [](const db::RegionNameRow& r, Id x) { return r.region < x; });
    if (it != names.begin()) {
        --it;
        if (it->region == region) {
            return it->name;  // the largest from_year
        }
    }
    const db::RegionRow* r = by_id(in.world.regions, region);
    return r != nullptr ? r->name : std::string();
}

Id MatterFacts::covering(Id site) const {
    const auto it = covering_.find(site);
    return it == covering_.end() ? 0 : it->second;
}

Id MatterFacts::hold_of(Id settlement) const {
    const auto it = hold_of_.find(settlement);
    return it == hold_of_.end() ? 0 : it->second;
}

bool MatterFacts::is_great(Id structure) const {
    return std::binary_search(greats_.begin(), greats_.end(), structure);
}

Id MatterFacts::owner_site(Id structure) const {
    const db::StructureTableRow* s = by_id(in.structures, structure);
    return s != nullptr && s->owner_type == STRUCTURE_OWNER_SITE ? s->owner_id : 0;
}

std::vector<Id> MatterFacts::covered_sites(Id structure) const {
    const auto it = covered_.find(structure);
    return it == covered_.end() ? std::vector<Id>{} : it->second;
}

const std::vector<Id>& MatterFacts::events_at_site(Id site) const {
    const auto it = events_at_site_.find(site);
    return it == events_at_site_.end() ? empty_ : it->second;
}

const db::LandMarkTableRow* MatterFacts::mark_of_event(Id event) const {
    const auto it = mark_of_event_.find(event);
    return it == mark_of_event_.end() ? nullptr : &in.land_marks[it->second];
}

Id MatterFacts::controller(Id region) const {
    const auto it = controller_.find(region);
    return it == controller_.end() ? 0 : it->second;
}

bool MatterFacts::entity_exists(Id type, Id id) const {
    if (id == 0) {
        return false;
    }
    switch (type) {
        case T_RACE: return by_id(in.world.races, id) != nullptr;
        case T_GOD: return by_id(in.world.gods, id) != nullptr;
        case T_CIV: return by_id(in.world.civilizations, id) != nullptr;
        case T_FIGURE: return by_id(in.world.figures, id) != nullptr;
        case T_FACTION: return by_id(in.world.factions, id) != nullptr;
        case T_MONSTER: return by_id(in.world.monsters, id) != nullptr;
        default: return false;
    }
}

// --- the choice (7) --------------------------------------------------------------------------

namespace {

void emit(MatterResult& r, const Composed& m, std::int64_t rank, std::int64_t floor, const MatterFacts& mf) {
    const db::EventRow* ev = mf.f.event(m.cand.event);
    r.matters.push_back(db::MatterRow{rank, m.cand.kind, m.cand.state, floor, m.cand.score, m.cand.subject_type,
                                      m.cand.subject, m.title, ev != nullptr ? ev->year : 0, m.cand.event,
                                      m.origin_event, m.chronicle});
    for (std::size_t i = 0; i < m.places.size(); ++i) {
        const PlaceOut& p = m.places[i];
        Id structure = 0;
        if (p.loc.site != 0) {
            structure = mf.covering(p.loc.site);
        } else if (p.loc.settlement != 0) {
            structure = mf.hold_of(p.loc.settlement);
        }
        r.places.push_back(db::MatterPlaceRow{rank, static_cast<std::int64_t>(i) + 1, p.role, p.loc.form, p.loc.site,
                                              p.loc.settlement, p.loc.region, p.loc.x, p.loc.y, structure,
                                              p.ref_type, p.ref_id});
    }
    for (std::size_t i = 0; i < m.actors.size(); ++i) {
        const ActorOut& a = m.actors[i];
        r.actors.push_back(db::MatterActorRow{rank, static_cast<std::int64_t>(i) + 1, a.role, a.type, a.id, a.event,
                                              a.side, a.stance, a.toward_type, a.toward, a.want, a.want_type,
                                              a.want_ref, a.ending});
    }
    for (const auto& [event, role] : m.events) {
        r.events.push_back(db::MatterEventRow{rank, event, role});
    }
    for (std::size_t i = 0; i < m.keys.size(); ++i) {
        const KeyOut& k = m.keys[i];
        r.keys.push_back(db::MatterKeyRow{rank, static_cast<std::int64_t>(i) + 1, k.type, k.ref, k.cls, k.place,
                                          k.holder, k.reason, k.reason_type, k.reason_ref});
    }
    for (const auto& [hook, tie] : m.hooks) {
        r.hooks.push_back(db::MatterHookRow{rank, hook, tie});
        if (rank == 1) {
            ++r.counts.hooks;
        }
    }
    for (std::size_t i = 0; i < m.sides.size(); ++i) {
        const SideOut& s = m.sides[i];
        r.sides.push_back(db::MatterSideRow{rank, static_cast<std::int64_t>(i) + 1, s.rule, s.lead_seq, s.want,
                                            s.want_type, s.want_ref, s.ending, s.voice, s.open_type, s.open_ref,
                                            s.service, s.service_type, s.service_ref, s.service_hook, s.place});
        for (const int seq : s.co_lead_seqs) {
            r.co_leads.push_back(MatterCoLead{rank, static_cast<std::int64_t>(i) + 1, seq});
        }
    }
    for (std::size_t i = 0; i < m.endings.size(); ++i) {
        const EndingOut& e = m.endings[i];
        r.endings.push_back(db::MatterEndingRow{rank, static_cast<std::int64_t>(i) + 1, e.outcome, e.object_type,
                                                e.object, e.gainer_type, e.gainer, e.loser_type, e.loser, e.seal,
                                                e.side});
    }
    for (std::size_t i = 0; i < m.rumours.size(); ++i) {
        const RumourOut& u = m.rumours[i];
        r.rumours.push_back(db::MatterRumourRow{rank, static_cast<std::int64_t>(i) + 1, u.side, u.source, u.settlement,
                                                u.point_type, u.point_ref, u.place});
    }
    r.counts.title_fallback += m.title_fallback ? 1 : 0;
}

// 7.3: the core set of a candidate: its subject and its core actors of roles
// threat, bearer and heir.
std::vector<Ref> core_set(const Cand& c) {
    std::vector<Ref> out = {{c.subject_type, c.subject}};
    for (const CoreActor& a : c.core) {
        if (a.id != 0 && (a.role == MATTER_ROLE_THREAT || a.role == MATTER_ROLE_BEARER || a.role == MATTER_ROLE_HEIR)) {
            out.emplace_back(a.type, a.id);
        }
    }
    std::stable_sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

bool disjoint(const std::vector<Ref>& a, const std::vector<Ref>& b) {
    for (const Ref& x : a) {
        if (std::binary_search(b.begin(), b.end(), x)) {
            return false;
        }
    }
    return true;
}

// P6-09e 6.2: the choice over the candidates of `list` that `eligible`
// admits, in list order. P is those that pass the floor test; p0 its first.
// p0 two-sided: p0. Else the first two-sided member of P after p0 with
// S >= S(p0) - sides_margin (side_pass). Else p0. When P is empty, `first`
// is the first admitted candidate, composed (7.1 step 4 widens it).
struct Pick {
    std::optional<Composed> taken, first;
    std::size_t index = 0, first_index = 0;
    bool side_pass = false;
};

template <class Eligible>
Pick pick(const MatterFacts& mf, const MatterTuning& t, const std::vector<Cand>& list, const Eligible& eligible) {
    Pick r;
    std::optional<Composed> p0;
    std::size_t p0_index = 0;
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Cand& c = list[i];
        if (!eligible(c) || (p0 && c.score < p0->cand.score - t.sides_margin)) {
            continue;
        }
        Composed m = compose(mf, t, c, true);
        const bool passes = richness(m).ok();
        if (!p0) {
            if (passes && m.two_sided) {
                r.taken = std::move(m);
                r.index = i;
                return r;
            }
            if (passes) {
                p0 = std::move(m);
                p0_index = i;
            } else if (!r.first) {
                r.first = std::move(m);
                r.first_index = i;
            }
        } else if (passes && m.two_sided) {
            r.taken = std::move(m);
            r.index = i;
            r.side_pass = true;
            return r;
        }
    }
    if (p0) {
        r.taken = std::move(p0);
        r.index = p0_index;
    }
    return r;
}

}  // namespace

MatterRun run_matters(const MatterFacts& mf, const MatterTuning& t) {
    MatterRun out;
    MatterResult& r = out.result;
    if (t.enabled == 0) {  // 13.2: the stage writes matter_kind only
        return out;
    }
    std::int64_t skipped = 0;
    const std::vector<Cand> regular = build_candidates(mf, t, false, skipped);
    r.counts.candidates = static_cast<std::int64_t>(regular.size());
    r.counts.skipped = skipped;

    std::optional<Composed> great;
    std::int64_t floor = 0, margin = 0, side_pass = 0;
    const auto margin_at = [&regular](std::size_t i) {
        return i + 1 < regular.size() ? regular[i].score - regular[i + 1].score : std::int64_t{0};
    };
    // 7.1 with lead ruling L-B3 and P6-09e 6.2: the eligible set is walked in
    // the total order; the floor test first, then the two-sided preference
    // within sides_margin. When the set is not empty and none passes, its
    // first candidate is taken and widened by the rules of 7.2
    // (matter.widened 1, floor 0). The ladder is entered only when the
    // eligible set is empty.
    {
        Pick p = pick(mf, t, regular, [&t](const Cand& c) {
            return c.score >= t.worthy_score && (t.allow_unredressed == 1 || c.state != MATTER_STATE_UNREDRESSED);
        });
        if (p.taken) {
            great = std::move(p.taken);
            margin = margin_at(p.index);
            side_pass = p.side_pass ? 1 : 0;
        } else if (p.first) {
            widen(mf, *p.first);
            assign_stances(mf, *p.first);
            great = std::move(p.first);
            margin = margin_at(p.first_index);
        }
    }
    if (!great) {  // 7.2 step 1: below the bar, by 6.2
        Pick p = pick(mf, t, regular, [](const Cand&) { return true; });
        if (p.taken) {
            great = std::move(p.taken);
            floor = 1;
            margin = margin_at(p.index);
            side_pass = p.side_pass ? 1 : 0;
        }
    }
    if (!great) {  // step 2: relaxed; P6-09e 6.3: the candidates with a past first
        std::int64_t unused = 0;
        std::vector<Cand> relaxed = build_candidates(mf, t, true, unused);
        std::stable_partition(relaxed.begin(), relaxed.end(), [&mf](const Cand& c) {
            std::set<std::int64_t> years;
            for (const Id e : c.x) {
                if (const db::EventRow* row = mf.f.event(e)) {
                    years.insert(row->year);
                }
            }
            return years.size() >= 2;
        });
        Pick p = pick(mf, t, relaxed, [](const Cand&) { return true; });
        if (p.taken) {
            great = std::move(p.taken);
            floor = 2;
            side_pass = p.side_pass ? 1 : 0;
        }
    }
    if (!great) {  // step 3: the great delve
        if (const std::optional<Cand> c = floor_candidate(mf, t, MATTER_KIND_GREAT_DELVE)) {
            Composed m = compose(mf, t, *c, true);
            if (richness(m).ok()) {
                great = std::move(m);
                floor = 3;
            }
        }
    }
    if (!great) {  // step 4: the elder seat, widened when it fails the test
        if (const std::optional<Cand> c = floor_candidate(mf, t, MATTER_KIND_ELDER_SEAT)) {
            Composed m = compose(mf, t, *c, true);
            if (!richness(m).ok()) {
                widen(mf, m);
                assign_stances(mf, m);
            }
            great = std::move(m);
            floor = 4;
        }
    }

    std::vector<Composed> lesser;
    if (great) {
        set_title(mf, t, *great);
        // 7.3: the lesser matters, from the candidates of 7.1 step 1.
        std::vector<int> kinds = {great->cand.kind};
        std::vector<std::vector<Ref>> cores = {core_set(great->cand)};
        std::vector<Loc> hearts = {great->cand.heart};
        for (std::size_t i = 0; i < regular.size() && static_cast<std::int64_t>(lesser.size()) < t.lesser_max; ++i) {
            const Cand& q = regular[i];
            if (q.score < t.lesser_min_score || std::find(kinds.begin(), kinds.end(), q.kind) != kinds.end()) {
                continue;
            }
            const std::vector<Ref> core = core_set(q);
            const bool apart =
                std::all_of(cores.begin(), cores.end(), [&core](const std::vector<Ref>& o) { return disjoint(core, o); });
            const bool elsewhere =
                std::none_of(hearts.begin(), hearts.end(), [&q](const Loc& h) { return same_place(q.heart, h); });
            if (!apart || !elsewhere) {
                continue;
            }
            Composed m = compose(mf, t, q, false);
            set_title(mf, t, m);
            kinds.push_back(q.kind);
            cores.push_back(core);
            hearts.push_back(q.heart);
            lesser.push_back(std::move(m));
        }
        r.counts.floor = floor;
        r.counts.kind = great->cand.kind;
        r.counts.score = great->cand.score;
        r.counts.margin = floor <= 1 ? margin : 0;
        r.counts.great_keyless = great->great_keyless;
        r.counts.keys_short = great->keys_short;
        r.counts.widened = great->widened ? 1 : 0;
        r.counts.thin = richness(*great).ok() ? 0 : 1;
        r.counts.lesser = static_cast<std::int64_t>(lesser.size());
        // P6-09e 15.3: the ten counts of matter 1.
        r.counts.side_pass = side_pass;
        r.counts.sides = static_cast<std::int64_t>(great->sides.size());
        r.counts.endings = static_cast<std::int64_t>(great->endings.size());
        r.counts.two_sided = great->two_sided ? 1 : 0;
        r.counts.sideless = great->sideless ? 1 : 0;
        std::set<Id> towns;
        for (const SideOut& s : great->sides) {
            r.counts.dark += s.rule == MATTER_SIDE_RULE_DARK ? 1 : 0;
            r.counts.voices += s.voice != 0 ? 1 : 0;
        }
        for (const RumourOut& u : great->rumours) {
            towns.insert(u.settlement);
        }
        r.counts.rumours = static_cast<std::int64_t>(great->rumours.size());
        r.counts.rumour_towns = static_cast<std::int64_t>(towns.size());
        emit(r, *great, 1, floor, mf);
        for (std::size_t i = 0; i < lesser.size(); ++i) {
            emit(r, lesser[i], static_cast<std::int64_t>(i) + 2, 0, mf);
        }
        // 12.4: the links, after every matter is composed.
        std::vector<const Composed*> all = {&*great};
        for (const Composed& m : lesser) {
            all.push_back(&m);
        }
        r.links = matter_links(mf, all);
        for (const db::MatterLinkRow& l : r.links) {
            r.counts.links += l.a == 1 ? 1 : 0;
        }
    }
    // 11: one row per great structure, ascending id.
    for (const Id x : mf.greats()) {
        db::MatterDungeonRow row{x, 0, 0};
        if (great) {
            for (const auto& [structure, tie] : great->great_ties) {
                if (structure == x && tie != 0) {
                    row.matter = 1;
                    row.tie = tie;
                }
            }
        }
        for (std::size_t i = 0; i < lesser.size() && row.matter == 0; ++i) {
            const Loc& h = lesser[i].cand.heart;
            if (h.form == MATTER_FORM_SITE && mf.covering(h.site) == x) {
                row.matter = static_cast<std::int64_t>(i) + 2;
                row.tie = MATTER_TIE_HEART;
            }
        }
        r.counts.great_tied += row.matter == 1 ? 1 : 0;
        r.counts.great_free += row.matter == 0 ? 1 : 0;
        r.dungeons.push_back(row);
    }
    return out;
}

// --- meta ------------------------------------------------------------------------------------

std::pair<std::int64_t, std::int64_t> meta_range(std::string_view key) {
    if (key.starts_with(META_MATTER_PREFIX)) {
        const std::string_view name = key.substr(META_MATTER_PREFIX.size());
        for (const MatterField& f : matter_fields()) {
            if (name == f.name) {
                return {f.min, f.max};
            }
        }
        if (name == "floor") {
            return {0, 4};
        }
        if (name == "kind") {
            return {0, MATTER_KIND_COUNT};
        }
        if (name == "thin" || name == "widened" || name == "dark" || name == "side_pass" || name == "sideless" ||
            name == "two_sided") {
            return {0, 1};
        }
    }
    return {0, std::numeric_limits<std::int64_t>::max()};
}

void set_meta_field(MatterMeta& m, std::string_view key, std::int64_t v) {
    if (!key.starts_with(META_MATTER_PREFIX)) {
        fail("meta key " + std::string(key) + " has no prefix " + std::string(META_MATTER_PREFIX));
    }
    const std::string_view name = key.substr(META_MATTER_PREFIX.size());
    for (const MatterField& f : matter_fields()) {
        if (name == f.name) {
            m.tuning.*(f.member) = v;
        }
    }
    for (const MatterCountField& f : matter_count_fields()) {
        if (name == f.name) {
            m.counts.*(f.member) = v;
        }
    }
}

}  // namespace matter_detail

using matter_detail::fail;

// --- the catalogue, the data and the tuning (5, 13) ---------------------------------------------

namespace {

constexpr std::array<MatterKind, MATTER_KIND_COUNT> KINDS = {
    MatterKind{1, "horror_awake", false},  MatterKind{2, "horror_sealed", false}, MatterKind{3, "dark_relic", false},
    MatterKind{4, "hoard_regalia", false}, MatterKind{5, "scourge", false},       MatterKind{6, "last_refuge", false},
    MatterKind{7, "fallen_realm", false},  MatterKind{8, "long_war", false},      MatterKind{9, "dominion", false},
    MatterKind{10, "hidden_faith", false}, MatterKind{11, "blighted_land", false}, MatterKind{12, "great_delve", true},
    MatterKind{13, "elder_seat", true},    MatterKind{14, "realm_besieged", false}, MatterKind{15, "old_enmity", false},
};

constexpr std::array<MatterField, 47> FIELDS = {
    MatterField{"enabled", 0, 1, &MatterTuning::enabled},
    MatterField{"allow_unredressed", 0, 1, &MatterTuning::allow_unredressed},
    MatterField{"worthy_score", 0, 10000, &MatterTuning::worthy_score},
    MatterField{"lesser_max", 0, 8, &MatterTuning::lesser_max},
    MatterField{"lesser_min_score", 0, 10000, &MatterTuning::lesser_min_score},
    MatterField{"events_w", 0, 1000, &MatterTuning::events_w},
    MatterField{"events_cap", 0, 5000, &MatterTuning::events_cap},
    MatterField{"realms_w", 0, 1000, &MatterTuning::realms_w},
    MatterField{"realms_cap", 0, 5000, &MatterTuning::realms_cap},
    MatterField{"ruins_w", 0, 1000, &MatterTuning::ruins_w},
    MatterField{"ruins_cap", 0, 5000, &MatterTuning::ruins_cap},
    MatterField{"span_cap", 0, 5000, &MatterTuning::span_cap},
    MatterField{"bonus_cap", 0, 5000, &MatterTuning::bonus_cap},
    MatterField{"relic_min_corruptions", 1, 100, &MatterTuning::relic_min_corruptions},
    MatterField{"scourge_min_raids", 1, 1000, &MatterTuning::scourge_min_raids},
    MatterField{"refuge_max_towns", 1, 100, &MatterTuning::refuge_max_towns},
    MatterField{"refuge_min_lost", 1, 1000, &MatterTuning::refuge_min_lost},
    MatterField{"fallen_min_towns", 0, 1000, &MatterTuning::fallen_min_towns},
    MatterField{"fallen_min_years", 0, 12000, &MatterTuning::fallen_min_years},
    MatterField{"fallen_window_years", 0, 12000, &MatterTuning::fallen_window_years},
    MatterField{"war_min_years", 0, 12000, &MatterTuning::war_min_years},
    MatterField{"dominion_min_vassals", 1, 100, &MatterTuning::dominion_min_vassals},
    MatterField{"faith_min_towns", 1, 100, &MatterTuning::faith_min_towns},
    MatterField{"blight_min_strength", 1, 3, &MatterTuning::blight_min_strength},
    MatterField{"witness_max", 0, 16, &MatterTuning::witness_max},
    MatterField{"seats_max", 0, 16, &MatterTuning::seats_max},
    MatterField{"scars_max", 0, 16, &MatterTuning::scars_max},
    MatterField{"events_max", 1, 64, &MatterTuning::events_max},
    MatterField{"keys_bound_max", 0, 16, &MatterTuning::keys_bound_max},
    MatterField{"keys_floor", 0, 16, &MatterTuning::keys_floor},
    MatterField{"great_reach_permille", 0, 1000, &MatterTuning::great_reach_permille},
    // P6-09e 14.2.
    MatterField{"deaths_div", 1, 100000, &MatterTuning::deaths_div},
    MatterField{"deaths_cap", 0, 5000, &MatterTuning::deaths_cap},
    MatterField{"recent_window_years", 1, 12000, &MatterTuning::recent_window_years},
    MatterField{"recent_cap", 0, 5000, &MatterTuning::recent_cap},
    MatterField{"sides_margin", 0, 10000, &MatterTuning::sides_margin},
    MatterField{"besieged_window_years", 1, 12000, &MatterTuning::besieged_window_years},
    MatterField{"besieged_min_lost", 1, 1000, &MatterTuning::besieged_min_lost},
    MatterField{"besieged_permille", 1, 1000, &MatterTuning::besieged_permille},
    MatterField{"enmity_min_wars", 1, 100, &MatterTuning::enmity_min_wars},
    MatterField{"blight_after_years", 0, 12000, &MatterTuning::blight_after_years},
    MatterField{"orders_max", 0, 16, &MatterTuning::orders_max},
    MatterField{"keepers_max", 0, 16, &MatterTuning::keepers_max},
    MatterField{"sides_max", 2, 8, &MatterTuning::sides_max},
    MatterField{"endings_max", 2, 8, &MatterTuning::endings_max},
    MatterField{"dark_reach_cells", 0, 4096, &MatterTuning::dark_reach_cells},
    MatterField{"rumours_per_side", 0, 3, &MatterTuning::rumours_per_side},
};

constexpr std::array<MatterCountField, 25> COUNTS = {
    MatterCountField{"candidates", &MatterCounts::candidates},
    MatterCountField{"dark", &MatterCounts::dark},
    MatterCountField{"endings", &MatterCounts::endings},
    MatterCountField{"floor", &MatterCounts::floor},
    MatterCountField{"great_free", &MatterCounts::great_free},
    MatterCountField{"great_keyless", &MatterCounts::great_keyless},
    MatterCountField{"great_tied", &MatterCounts::great_tied},
    MatterCountField{"hooks", &MatterCounts::hooks},
    MatterCountField{"keys_short", &MatterCounts::keys_short},
    MatterCountField{"kind", &MatterCounts::kind},
    MatterCountField{"lesser", &MatterCounts::lesser},
    MatterCountField{"links", &MatterCounts::links},
    MatterCountField{"margin", &MatterCounts::margin},
    MatterCountField{"rumour_towns", &MatterCounts::rumour_towns},
    MatterCountField{"rumours", &MatterCounts::rumours},
    MatterCountField{"score", &MatterCounts::score},
    MatterCountField{"side_pass", &MatterCounts::side_pass},
    MatterCountField{"sideless", &MatterCounts::sideless},
    MatterCountField{"sides", &MatterCounts::sides},
    MatterCountField{"skipped", &MatterCounts::skipped},
    MatterCountField{"thin", &MatterCounts::thin},
    MatterCountField{"title_fallback", &MatterCounts::title_fallback},
    MatterCountField{"two_sided", &MatterCounts::two_sided},
    MatterCountField{"voices", &MatterCounts::voices},
    MatterCountField{"widened", &MatterCounts::widened},
};

constexpr std::array<std::string_view, 6> PLACEHOLDERS = {"subject", "heart", "realm", "realm2", "people", "god"};

}  // namespace

std::span<const MatterKind> matter_kinds() noexcept {
    return KINDS;
}

const MatterKind* matter_kind(int number) noexcept {
    return number >= 1 && number <= MATTER_KIND_COUNT ? &KINDS[static_cast<std::size_t>(number - 1)] : nullptr;
}

const MatterKind* matter_kind(std::string_view key) noexcept {
    for (const MatterKind& k : KINDS) {
        if (k.key == key) {
            return &k;
        }
    }
    return nullptr;
}

std::span<const MatterField> matter_fields() noexcept {
    return FIELDS;
}

std::span<const MatterCountField> matter_count_fields() noexcept {
    return COUNTS;
}

bool matter_label_valid(std::string_view label) noexcept {
    if (label.empty() || label.size() > 48) {
        return false;
    }
    return std::all_of(label.begin(), label.end(), [](char ch) { return ch >= 0x20 && ch <= 0x7E; });
}

std::optional<std::string> matter_form_problem(std::string_view form) {
    if (form.empty() || form.size() > MATTER_TITLE_MAX) {
        return "is empty or longer than 96 bytes";
    }
    if (form.find('|') != std::string_view::npos) {
        return "holds '|'";
    }
    for (std::size_t i = 0; i < form.size(); ++i) {
        if (form[i] == '}') {
            return "unbalanced braces";
        }
        if (form[i] != '{') {
            continue;
        }
        const std::size_t close = form.find_first_of("{}", i + 1);
        if (close == std::string_view::npos || form[close] != '}') {
            return "unbalanced braces";
        }
        const std::string_view name = form.substr(i + 1, close - i - 1);
        if (std::find(PLACEHOLDERS.begin(), PLACEHOLDERS.end(), name) == PLACEHOLDERS.end()) {
            return "unknown placeholder '" + std::string(name) + "'";
        }
        i = close;
    }
    return std::nullopt;
}

bool matter_form_heart_only(std::string_view form) {
    for (std::size_t i = 0; i < form.size(); ++i) {
        if (form[i] != '{') {
            continue;
        }
        const std::size_t close = form.find('}', i + 1);
        if (close == std::string_view::npos || form.substr(i + 1, close - i - 1) != "heart") {
            return false;
        }
        i = close;
    }
    return true;
}

std::string matter_forms_joined(std::span<const std::string> forms) {
    std::string out;
    for (std::size_t i = 0; i < forms.size(); ++i) {
        out += (i == 0 ? "" : "|") + forms[i];
    }
    return out;
}

std::vector<std::string> matter_forms_split(std::string_view joined) {
    std::vector<std::string> out;
    std::size_t from = 0;
    for (;;) {
        const std::size_t bar = joined.find('|', from);
        if (bar == std::string_view::npos) {
            out.emplace_back(joined.substr(from));
            return out;
        }
        out.emplace_back(joined.substr(from, bar - from));
        from = bar + 1;
    }
}

std::vector<MatterKindData> matter_kind_data_from(const data::ContentSet& content) {
    const data::KindContent* kind = content.find_kind(data::MATTER_KIND);
    std::vector<MatterKindData> out;
    for (const MatterKind& k : KINDS) {
        const data::Definition* d = kind != nullptr ? kind->find(k.key) : nullptr;
        if (d == nullptr) {
            fail("kind " + std::string(k.key) + " has no data");
        }
        MatterKindData m;
        m.label = d->record.get_string("label");
        m.base = d->record.get_int("base");
        m.enabled = d->record.get_int("enabled");
        for (const data::Value& v : d->record.get_array("forms")) {
            m.forms.push_back(v.as_string());
        }
        out.push_back(std::move(m));
    }
    return out;
}

std::vector<db::MatterKindRow> matter_kind_rows(std::span<const MatterKindData> kinds) {
    std::vector<db::MatterKindRow> out;
    for (const MatterKind& k : KINDS) {
        const MatterKindData& d = kinds[static_cast<std::size_t>(k.number - 1)];
        out.push_back(db::MatterKindRow{k.number, std::string(k.key), d.label, d.base, d.enabled,
                                        k.floor_only ? 1 : 0, matter_forms_joined(d.forms)});
    }
    return out;
}

MatterTuning matter_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_MATTER_ID);
    if (d == nullptr) {
        fatal("matter: tuning: the content has no definition derive.matter");
    }
    MatterTuning t;
    for (const MatterField& f : FIELDS) {
        t.*(f.member) = d->record.get_int(f.name);
    }
    return t;
}

std::vector<std::string> matter_meta_keys() {
    std::vector<std::string> keys;
    for (const MatterField& f : FIELDS) {
        keys.push_back(std::string(META_MATTER_PREFIX) + std::string(f.name));
    }
    for (const MatterCountField& f : COUNTS) {
        keys.push_back(std::string(META_MATTER_PREFIX) + std::string(f.name));
    }
    std::stable_sort(keys.begin(), keys.end());
    return keys;
}

std::int64_t matter_meta_value(const MatterMeta& m, std::string_view key) {
    if (!key.starts_with(META_MATTER_PREFIX)) {
        return 0;
    }
    const std::string_view name = key.substr(META_MATTER_PREFIX.size());
    for (const MatterField& f : FIELDS) {
        if (name == f.name) {
            return m.tuning.*(f.member);
        }
    }
    for (const MatterCountField& f : COUNTS) {
        if (name == f.name) {
            return m.counts.*(f.member);
        }
    }
    return 0;
}

MatterResult derive_matters(const MatterInput& input, const MatterTuning& tuning) {
    const matter_detail::MatterFacts facts(input);
    return matter_detail::run_matters(facts, tuning).result;
}

std::vector<MatterCandidate> matter_candidates(const MatterInput& input, const MatterTuning& tuning, bool relaxed,
                                               bool compose) {
    const matter_detail::MatterFacts facts(input);
    std::int64_t skipped = 0;
    std::vector<MatterCandidate> out;
    for (const matter_detail::Cand& c : matter_detail::build_candidates(facts, tuning, relaxed, skipped)) {
        MatterCandidate row{c.kind, c.state, c.subject_type, c.subject, c.score, c.bonus, c.event, c.n_e,
                            c.n_r, c.n_u, c.span, c.heart.form, c.heart.site, c.heart.settlement,
                            c.heart.region, c.heart.x, c.heart.y, c.n_d, c.age, false, false, 0};
        if (compose) {  // P6-09e 17: the seam of 6.2
            const matter_detail::Composed m = matter_detail::compose(facts, tuning, c, true);
            row.two_sided = m.two_sided;
            row.passes_floor = matter_detail::richness(m).ok();
            row.sides = static_cast<std::int64_t>(m.sides.size());
        }
        out.push_back(row);
    }
    return out;
}

// P6-09e 9.4: MATTER_OPPOSED, the unordered pairs of wants, and the rival claimants.
bool matter_opposed(int want_a, int want_b) noexcept {
    constexpr std::array<std::pair<int, int>, 20> PAIRS = {{
        {MATTER_WANT_DESTROY, MATTER_WANT_KEEP},          {MATTER_WANT_DESTROY, MATTER_WANT_POSSESS},
        {MATTER_WANT_DESTROY, MATTER_WANT_RECOVER},       {MATTER_WANT_DESTROY, MATTER_WANT_RESTORE},
        {MATTER_WANT_DESTROY, MATTER_WANT_KEEP_HIDDEN},   {MATTER_WANT_DESTROY, MATTER_WANT_KEEP_SEALED},
        {MATTER_WANT_KEEP_SEALED, MATTER_WANT_REOPEN},    {MATTER_WANT_KEEP_SEALED, MATTER_WANT_POSSESS},
        {MATTER_WANT_KEEP_SEALED, MATTER_WANT_RECOVER},   {MATTER_WANT_RECOVER, MATTER_WANT_KEEP},
        {MATTER_WANT_RECOVER, MATTER_WANT_POSSESS},       {MATTER_WANT_RESTORE, MATTER_WANT_KEEP},
        {MATTER_WANT_RESTORE, MATTER_WANT_POSSESS},       {MATTER_WANT_THROW_OFF, MATTER_WANT_KEEP},
        {MATTER_WANT_POSSESS, MATTER_WANT_KEEP},          {MATTER_WANT_EXPOSE, MATTER_WANT_KEEP_HIDDEN},
        {MATTER_WANT_UNLEASH, MATTER_WANT_DESTROY},       {MATTER_WANT_UNLEASH, MATTER_WANT_KEEP_SEALED},
        {MATTER_WANT_UNLEASH, MATTER_WANT_RECOVER},       {MATTER_WANT_UNLEASH, MATTER_WANT_RESTORE},
    }};
    for (const auto& [a, b] : PAIRS) {
        if ((want_a == a && want_b == b) || (want_a == b && want_b == a)) {
            return true;
        }
    }
    return want_a == want_b &&
           (want_a == MATTER_WANT_RECOVER || want_a == MATTER_WANT_POSSESS || want_a == MATTER_WANT_RESTORE);
}

}  // namespace worldgen::derive

namespace worldgen::stages {

void run_matter(StageContext& context) {
    if (context.regions().empty()) {
        derive::matter_detail::fail("input precondition: no region rows");
    }
    if (!context.stage_ran(HOOKS_STAGE) || !context.stage_ran(STRUCTURES_STAGE)) {
        derive::matter_detail::fail("input precondition: stages structures and hooks did not run in this run");
    }
    const derive::MatterTuning t = derive::matter_tuning_from(context.content());
    const std::vector<derive::MatterKindData> kinds = derive::matter_kind_data_from(context.content());
    // P6-04's rest(f) through the one function P6-04 uses (resting_places).
    const derive::SitesInput sin = sites_input_from(context);
    const std::vector<std::pair<std::int64_t, std::int64_t>> resting =
        derive::resting_places(sin, context.derived_sites());
    // Spec 2: the committed quest_template_param rows, which the hooks stage
    // wrote from this one function.
    const std::vector<db::QuestTemplateParamRow> template_params = derive::quest_template_param_rows();
    derive::MatterInput in;
    derive::HooksInput& w = in.world;
    w.end_year = context.history_params().span;
    w.regions = context.regions();
    w.races = context.races();
    w.gods = context.gods();
    w.civilizations = context.civilizations();
    w.settlements = context.settlements();
    w.figures = context.figures();
    w.books = context.books();
    w.factions = context.factions();
    w.guild_kinds = context.guild_kinds();
    w.monsters = context.monsters();
    w.monster_kinds = context.monster_kinds();
    w.artifacts = context.artifacts();
    w.artifact_kinds = context.artifact_kinds();
    w.artifact_holdings = context.artifact_holdings();
    w.sites = context.sites();
    w.derived_sites = context.derived_sites();
    w.events = context.events();
    w.event_participants = context.event_participants();
    w.event_values = context.event_values();
    w.event_causes = context.event_causes();
    w.relations = context.relations();
    w.region_control = context.region_controls();
    w.dungeons = context.dungeons();
    w.dungeon_prizes = context.dungeon_prizes();
    w.spellbooks = context.spellbooks();
    w.resting = resting;
    in.region_names = context.region_names();
    in.chronicles = context.chronicles();
    in.land_marks = context.land_marks();
    in.quest_hooks = context.quest_hooks();
    in.quest_hook_params = context.quest_hook_params();
    in.quest_template_params = template_params;
    in.structures = context.structures();
    in.structure_sites = context.structure_sites();
    in.event_sites = context.event_sites();
    in.kinds = kinds;
    in.map_size = context.map_size();
    const std::optional<std::string> great = context.stage_meta("structures.great");
    const std::optional<std::uint64_t> great_id = great ? db::parse_canonical_u64(*great) : std::nullopt;
    if (!great_id) {
        derive::matter_detail::fail("input precondition: meta structures.great is missing");
    }
    in.great_first = static_cast<std::int64_t>(*great_id);
    in.race_relations = context.race_relations();  // P6-09e 2

    const derive::MatterResult res = derive::derive_matters(in, t);
    for (const db::MatterKindRow& row : derive::matter_kind_rows(kinds)) {
        context.write_matter_kind(row);
    }
    for (const db::MatterRow& row : res.matters) {
        context.write_matter(row);
    }
    for (const db::MatterPlaceRow& row : res.places) {
        context.write_matter_place(row);
    }
    for (const db::MatterActorRow& row : res.actors) {
        context.write_matter_actor(row);
    }
    for (const db::MatterEventRow& row : res.events) {
        context.write_matter_event(row);
    }
    for (const db::MatterKeyRow& row : res.keys) {
        context.write_matter_key(row);
    }
    for (const db::MatterDungeonRow& row : res.dungeons) {
        context.write_matter_dungeon(row);
    }
    for (const db::MatterHookRow& row : res.hooks) {
        context.write_matter_hook(row);
    }
    for (const db::MatterSideRow& row : res.sides) {  // P6-09e 15.2
        context.write_matter_side(row);
    }
    for (const db::MatterEndingRow& row : res.endings) {
        context.write_matter_ending(row);
    }
    for (const db::MatterLinkRow& row : res.links) {
        context.write_matter_link(row);
    }
    for (const db::MatterRumourRow& row : res.rumours) {
        context.write_matter_rumour(row);
    }
    // 14.3, P6-09e 15.3: the seventy-two keys in key order.
    derive::MatterMeta meta;
    meta.tuning = t;
    meta.counts = res.counts;
    for (const std::string& key : derive::matter_meta_keys()) {
        context.set_meta_integer(key, derive::matter_meta_value(meta, key));
    }
}

}  // namespace worldgen::stages
