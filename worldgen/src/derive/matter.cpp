// Stage P6-09b matter (spec docs/specs/p6-09b-great-matter.md 3, 4, 7, 13,
// 14): the kind catalogue, the data and tuning, the shared lookups
// (MatterFacts), the choice and the ladder of 7, the lesser matters, the
// order of rows of 14.2, the meta keys of 14.3, and the stage.

#include "worldgen/derive/matter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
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
        fail("the kind data holds " + num(static_cast<std::int64_t>(in.kinds.size())) + " kinds, not 13");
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
        r.actors.push_back(db::MatterActorRow{rank, static_cast<std::int64_t>(i) + 1, a.role, a.type, a.id, a.event});
    }
    for (const auto& [event, role] : m.events) {
        r.events.push_back(db::MatterEventRow{rank, event, role});
    }
    for (std::size_t i = 0; i < m.keys.size(); ++i) {
        const KeyOut& k = m.keys[i];
        r.keys.push_back(db::MatterKeyRow{rank, static_cast<std::int64_t>(i) + 1, k.type, k.ref, k.cls, k.place,
                                          k.holder});
    }
    for (const auto& [hook, tie] : hook_links(mf, m)) {
        r.hooks.push_back(db::MatterHookRow{rank, hook, tie});
        if (rank == 1) {
            ++r.counts.hooks;
        }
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
    std::int64_t floor = 0, margin = 0;
    const auto margin_at = [&regular](std::size_t i) {
        return i + 1 < regular.size() ? regular[i].score - regular[i + 1].score : std::int64_t{0};
    };
    // 7.1 with lead ruling L-B3: the eligible set is walked in the total
    // order and the first candidate that passes the floor test of 7.2 is
    // taken; when the set is not empty and none passes, its first candidate
    // is taken and widened by the rules of 7.2 (matter.widened 1, floor 0).
    // The ladder is entered only when the eligible set is empty.
    bool any_eligible = false;
    std::optional<Composed> first_eligible;
    std::size_t first_index = 0;
    for (std::size_t i = 0; i < regular.size() && !great; ++i) {
        const Cand& c = regular[i];
        if (c.score < t.worthy_score || (t.allow_unredressed != 1 && c.state == MATTER_STATE_UNREDRESSED)) {
            continue;
        }
        Composed m = compose(mf, t, c, true);
        if (richness(m).ok()) {
            great = std::move(m);
            margin = margin_at(i);
        } else if (!any_eligible) {
            first_eligible = std::move(m);
            first_index = i;
        }
        any_eligible = true;
    }
    if (!great && first_eligible) {
        widen(mf, *first_eligible);
        great = std::move(first_eligible);
        margin = margin_at(first_index);
    }
    // 7.2 step 1: below the bar, the first that passes the floor test.
    for (std::size_t i = 0; i < regular.size() && !great; ++i) {
        Composed m = compose(mf, t, regular[i], true);
        if (richness(m).ok()) {
            great = std::move(m);
            floor = 1;
            margin = margin_at(i);
        }
    }
    if (!great) {  // step 2: relaxed
        std::int64_t unused = 0;
        const std::vector<Cand> relaxed = build_candidates(mf, t, true, unused);
        for (std::size_t i = 0; i < relaxed.size() && !great; ++i) {
            Composed m = compose(mf, t, relaxed[i], true);
            if (richness(m).ok()) {
                great = std::move(m);
                floor = 2;
            }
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
        emit(r, *great, 1, floor, mf);
        for (std::size_t i = 0; i < lesser.size(); ++i) {
            emit(r, lesser[i], static_cast<std::int64_t>(i) + 2, 0, mf);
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
        if (name == "thin" || name == "widened") {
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
    MatterKind{13, "elder_seat", true},
};

constexpr std::array<MatterField, 31> FIELDS = {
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
};

constexpr std::array<MatterCountField, 15> COUNTS = {
    MatterCountField{"candidates", &MatterCounts::candidates},
    MatterCountField{"floor", &MatterCounts::floor},
    MatterCountField{"great_free", &MatterCounts::great_free},
    MatterCountField{"great_keyless", &MatterCounts::great_keyless},
    MatterCountField{"great_tied", &MatterCounts::great_tied},
    MatterCountField{"hooks", &MatterCounts::hooks},
    MatterCountField{"keys_short", &MatterCounts::keys_short},
    MatterCountField{"kind", &MatterCounts::kind},
    MatterCountField{"lesser", &MatterCounts::lesser},
    MatterCountField{"margin", &MatterCounts::margin},
    MatterCountField{"score", &MatterCounts::score},
    MatterCountField{"skipped", &MatterCounts::skipped},
    MatterCountField{"thin", &MatterCounts::thin},
    MatterCountField{"title_fallback", &MatterCounts::title_fallback},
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

std::vector<MatterCandidate> matter_candidates(const MatterInput& input, const MatterTuning& tuning, bool relaxed) {
    const matter_detail::MatterFacts facts(input);
    std::int64_t skipped = 0;
    std::vector<MatterCandidate> out;
    for (const matter_detail::Cand& c : matter_detail::build_candidates(facts, tuning, relaxed, skipped)) {
        out.push_back(MatterCandidate{c.kind, c.state, c.subject_type, c.subject, c.score, c.bonus, c.event, c.n_e,
                                      c.n_r, c.n_u, c.span, c.heart.form, c.heart.site, c.heart.settlement,
                                      c.heart.region, c.heart.x, c.heart.y});
    }
    return out;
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
    // 14.3: the forty-six keys in key order.
    derive::MatterMeta meta;
    meta.tuning = t;
    meta.counts = res.counts;
    for (const std::string& key : derive::matter_meta_keys()) {
        context.set_meta_integer(key, derive::matter_meta_value(meta, key));
    }
}

}  // namespace worldgen::stages
