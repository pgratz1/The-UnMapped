// P6-09b 15 and 16: MatterIndex, the one reader path of the matter tables,
// the words of the codes and the rings of render --markers --matter.

#include "worldgen/inspect/matter_index.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/matter.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

namespace {

bool stage_ran(const db::WorldReader& world) {
    const std::vector<std::string> stages = world.stages();
    return std::find(stages.begin(), stages.end(), "matter") != stages.end();
}

template <class T>
std::optional<db::Error> take(db::Result<std::vector<T>> r, std::vector<T>& out) {
    if (!r.ok()) {
        return r.error();
    }
    out = std::move(r).value();
    return std::nullopt;
}

// The stored rows behind the recomputation (spec 2).
struct InputHolder {
    std::vector<db::RegionRow> regions;
    std::vector<db::DerivedSiteRow> derived;
    std::vector<db::DungeonTableRow> dungeons;
    std::vector<db::DungeonPrizeRow> prizes;
    std::vector<db::SpellbookTableRow> spellbooks;
    std::vector<std::pair<std::int64_t, std::int64_t>> resting;
    std::vector<db::ChronicleRow> chronicles;
    std::vector<db::LandMarkTableRow> land_marks;
    std::vector<db::QuestHookRow> hooks;
    std::vector<db::QuestHookParamRow> hook_params;
    std::vector<db::QuestTemplateParamRow> template_params;
    std::vector<db::StructureTableRow> structures;
    std::vector<db::StructureSiteTableRow> structure_sites;
    std::vector<db::EventSiteTableRow> event_sites;
    derive::SitesHistoryRows hrows;
    derive::MatterInput in;
};

std::optional<db::Error> fill(InputHolder& h, const db::WorldReader& world, const history::LoadedHistory& hist,
                              const SiteIndex& sites) {
    if (auto e = take(db::read_region_rows(world), h.regions)) return e;
    if (auto e = take(db::read_derived_site_rows(world), h.derived)) return e;
    if (auto e = take(db::read_dungeon_rows(world), h.dungeons)) return e;
    if (auto e = take(db::read_dungeon_prize_rows(world), h.prizes)) return e;
    if (auto e = take(db::read_spellbook_rows(world), h.spellbooks)) return e;
    if (auto e = take(db::read_chronicle_rows(world), h.chronicles)) return e;
    if (auto e = take(db::read_land_mark_rows(world), h.land_marks)) return e;
    if (auto e = take(db::read_quest_hook_rows(world), h.hooks)) return e;
    if (auto e = take(db::read_quest_hook_param_rows(world), h.hook_params)) return e;
    if (auto e = take(db::read_quest_template_param_rows(world), h.template_params)) return e;
    if (auto e = take(db::read_structure_rows(world), h.structures)) return e;
    if (auto e = take(db::read_structure_site_rows(world), h.structure_sites)) return e;
    if (auto e = take(db::read_event_site_rows(world), h.event_sites)) return e;
    for (const db::FigureRow& f : hist.tables.figures) {  // P6-04's rest(f), as SiteIndex holds it
        const std::int64_t r = sites.resting_place(f.id);
        if (r != 0) {
            h.resting.emplace_back(f.id, r);
        }
    }
    h.hrows = derive::sites_history_rows(hist);
    const history::HistoryTables& t = hist.tables;
    derive::HooksInput& w = h.in.world;
    w.end_year = t.end_year;
    w.regions = h.regions;
    w.races = t.races;
    w.gods = t.gods;
    w.civilizations = t.civilizations;
    w.settlements = t.settlements;
    w.figures = t.figures;
    w.books = t.books;
    w.factions = t.factions;
    w.guild_kinds = t.guild_kinds;
    w.monsters = t.monsters;
    w.monster_kinds = t.monster_kinds;
    w.artifacts = t.artifacts;
    w.artifact_kinds = t.artifact_kinds;
    w.artifact_holdings = t.artifact_holdings;
    w.sites = t.sites;
    w.derived_sites = h.derived;
    w.events = h.hrows.events;
    w.event_participants = h.hrows.event_participants;
    w.event_values = h.hrows.event_values;
    w.event_causes = h.hrows.event_causes;
    w.relations = t.relations;
    w.region_control = t.region_control;
    w.dungeons = h.dungeons;
    w.dungeon_prizes = h.prizes;
    w.spellbooks = h.spellbooks;
    w.resting = h.resting;
    h.in.region_names = t.region_names;
    h.in.chronicles = h.chronicles;
    h.in.land_marks = h.land_marks;
    h.in.quest_hooks = h.hooks;
    h.in.quest_hook_params = h.hook_params;
    h.in.quest_template_params = h.template_params;
    h.in.structures = h.structures;
    h.in.structure_sites = h.structure_sites;
    h.in.event_sites = h.event_sites;
    h.in.race_relations = t.race_relations;
    // meta structures.great (P6-09 17.3; checked by the structures reader) and n.
    const std::optional<std::string> great = world.meta("structures.great");
    const std::optional<std::uint64_t> great_id = great ? db::parse_canonical_u64(*great) : std::nullopt;
    h.in.great_first = great_id ? static_cast<std::int64_t>(*great_id) : 0;
    const std::optional<std::string> size = world.meta(db::META_PARAM_MAP_SIZE);
    const std::optional<std::uint64_t> n = size ? db::parse_canonical_u64(*size) : std::nullopt;
    h.in.map_size = n ? static_cast<std::int64_t>(*n) : 0;
    return std::nullopt;
}

}  // namespace

db::Result<MatterIndex> MatterIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                          const SiteIndex* sites, const HookIndex* hooks) {
    try {
        const bool ran = stage_ran(world);
        std::vector<db::MatterKindRow> kinds;
        std::vector<db::MatterRow> matters;
        std::vector<db::MatterPlaceRow> places;
        std::vector<db::MatterActorRow> actors;
        std::vector<db::MatterEventRow> events;
        std::vector<db::MatterKeyRow> keys;
        std::vector<db::MatterDungeonRow> dungeons;
        std::vector<db::MatterHookRow> links;
        if (auto e = take(db::read_matter_kind_rows(world), kinds)) return *e;
        if (auto e = take(db::read_matter_rows(world), matters)) return *e;
        if (auto e = take(db::read_matter_place_rows(world), places)) return *e;
        if (auto e = take(db::read_matter_actor_rows(world), actors)) return *e;
        if (auto e = take(db::read_matter_event_rows(world), events)) return *e;
        if (auto e = take(db::read_matter_key_rows(world), keys)) return *e;
        if (auto e = take(db::read_matter_dungeon_rows(world), dungeons)) return *e;
        if (auto e = take(db::read_matter_hook_rows(world), links)) return *e;
        std::vector<db::MatterSideRow> sides;
        std::vector<db::MatterEndingRow> endings;
        std::vector<db::MatterLinkRow> crosses;
        std::vector<db::MatterRumourRow> rumours;
        if (auto e = take(db::read_matter_side_rows(world), sides)) return *e;
        if (auto e = take(db::read_matter_ending_rows(world), endings)) return *e;
        if (auto e = take(db::read_matter_link_rows(world), crosses)) return *e;
        if (auto e = take(db::read_matter_rumour_rows(world), rumours)) return *e;
        const derive::MatterTables tables{kinds,    matters, places, actors,  events,  keys,
                                          dungeons, links,   sides,  endings, crosses, rumours};
        derive::MatterMeta meta;
        std::optional<InputHolder> holder;
        if (ran) {
            // GM0 cannot fail here; GM1 before the row checks.
            meta = derive::matter_meta_from([&world](const std::string& key) { return world.meta(key); });
            if (meta.bad_key) {
                return db::Error{db::ErrorCode::meta_value_invalid, "meta: " + *meta.bad_key + " is missing or not valid"};
            }
            if (history != nullptr && sites != nullptr && hooks != nullptr) {
                holder.emplace();
                if (std::optional<db::Error> e = fill(*holder, world, *history, *sites)) {
                    return *e;
                }
            }
        }
        std::vector<derive::MatterCoLead> co_leads;
        try {
            if (const std::optional<std::string> bad =
                    derive::matter_tables_problem(tables, ran, meta, holder ? &holder->in : nullptr, &co_leads)) {
                return db::Error{db::ErrorCode::corrupt_layer, *bad};
            }
        } catch (const FatalError& e) {  // P6-07 10.3: places: ... (and the input order checks)
            const std::string what = e.what();
            return db::Error{db::ErrorCode::corrupt_layer, what.rfind("matter: ", 0) == 0 ? what : "matter: " + what};
        }
        MatterIndex ix;
        ix.ran_ = ran;
        for (const db::MatterKindRow& k : kinds) {
            ix.kinds_.push_back(MatterKindEntry{static_cast<int>(k.id), k.key, k.label});
        }
        for (const db::MatterRow& m : matters) {
            MatterEntry e;
            e.id = static_cast<int>(m.id);
            e.kind = static_cast<int>(m.kind);
            e.state = static_cast<int>(m.state);
            e.floor = static_cast<int>(m.floor);
            e.score = m.score;
            e.subject_type = static_cast<int>(m.subject_type);
            e.subject = m.subject;
            e.title = m.title;
            e.year = m.year;
            e.event = m.event;
            e.origin_event = m.origin_event;
            e.chronicle = m.chronicle;
            ix.rows_.push_back(std::move(e));
        }
        const auto entry = [&ix](std::int64_t matter) -> MatterEntry& {
            return ix.rows_[static_cast<std::size_t>(matter - 1)];  // GM3: ids 1, 2, ...
        };
        for (const db::MatterPlaceRow& p : places) {
            entry(p.matter).places.push_back(MatterPlace{static_cast<int>(p.seq), static_cast<int>(p.role),
                                                         static_cast<int>(p.form), p.site, p.settlement, p.region, p.x,
                                                         p.y, p.structure, static_cast<int>(p.ref_type), p.ref_id});
        }
        for (const db::MatterActorRow& a : actors) {
            entry(a.matter).actors.push_back(
                MatterActor{static_cast<int>(a.seq), static_cast<int>(a.role), static_cast<int>(a.type), a.ref, a.event,
                            static_cast<int>(a.side), static_cast<int>(a.stance), static_cast<int>(a.toward_type),
                            a.toward, static_cast<int>(a.want), static_cast<int>(a.want_type), a.want_ref,
                            static_cast<int>(a.ending)});
        }
        for (const db::MatterEventRow& v : events) {
            entry(v.matter).events.push_back(MatterEvent{v.event, static_cast<int>(v.role)});
        }
        for (const db::MatterKeyRow& k : keys) {
            entry(k.matter).keys.push_back(MatterKey{static_cast<int>(k.seq), static_cast<int>(k.type), k.ref,
                                                     static_cast<int>(k.cls), static_cast<int>(k.place), k.holder_civ,
                                                     static_cast<int>(k.reason), static_cast<int>(k.reason_type),
                                                     k.reason_ref});
        }
        for (const db::MatterHookRow& l : links) {
            entry(l.matter).hooks.emplace_back(l.hook, static_cast<int>(l.tie));
        }
        for (const db::MatterSideRow& d : sides) {
            entry(d.matter).sides.push_back(
                MatterSide{static_cast<int>(d.seq), static_cast<int>(d.rule), static_cast<int>(d.lead),
                           static_cast<int>(d.want), static_cast<int>(d.want_type), d.want_ref,
                           static_cast<int>(d.ending), static_cast<int>(d.voice), static_cast<int>(d.open_type),
                           d.open_ref, static_cast<int>(d.service), static_cast<int>(d.service_type), d.service_ref,
                           d.service_hook, static_cast<int>(d.place), {}});
        }
        for (const derive::MatterCoLead& c : co_leads) {  // r3 17: ascending (matter, side), in the order merged
            entry(c.matter).sides[static_cast<std::size_t>(c.side - 1)].co_leads.push_back(static_cast<int>(c.actor));
        }
        for (const db::MatterEndingRow& d : endings) {
            entry(d.matter).endings.push_back(
                MatterEnding{static_cast<int>(d.seq), static_cast<int>(d.outcome), static_cast<int>(d.object_type),
                             d.object, static_cast<int>(d.gainer_type), d.gainer, static_cast<int>(d.loser_type),
                             d.loser, static_cast<int>(d.seal), static_cast<int>(d.side)});
        }
        for (const db::MatterRumourRow& d : rumours) {
            entry(d.matter).rumours.push_back(
                MatterRumour{static_cast<int>(d.matter), static_cast<int>(d.seq), static_cast<int>(d.side),
                             static_cast<int>(d.source), d.settlement, static_cast<int>(d.point_type), d.point_ref,
                             static_cast<int>(d.place)});
        }
        for (const db::MatterLinkRow& d : crosses) {
            ix.links_.push_back(MatterLink{static_cast<int>(d.a), static_cast<int>(d.b), static_cast<int>(d.tie),
                                           static_cast<int>(d.type), d.ref});
        }
        for (const db::MatterDungeonRow& d : dungeons) {
            ix.dungeons_.push_back(MatterDungeon{d.structure, static_cast<int>(d.matter), static_cast<int>(d.tie)});
        }
        ix.build();
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the great matter"};
    }
}

MatterIndex MatterIndex::from_rows(std::vector<MatterEntry> rows, std::vector<MatterDungeon> dungeons,
                                   std::vector<MatterLink> links) {
    MatterIndex ix;
    std::stable_sort(links.begin(), links.end(), [](const MatterLink& a, const MatterLink& b) {
        return std::tie(a.a, a.b, a.tie, a.type, a.ref) < std::tie(b.a, b.b, b.tie, b.type, b.ref);
    });
    ix.links_ = std::move(links);
    std::stable_sort(rows.begin(), rows.end(), [](const MatterEntry& a, const MatterEntry& b) { return a.id < b.id; });
    std::stable_sort(dungeons.begin(), dungeons.end(),
                     [](const MatterDungeon& a, const MatterDungeon& b) { return a.structure < b.structure; });
    ix.rows_ = std::move(rows);
    ix.dungeons_ = std::move(dungeons);
    ix.ran_ = true;
    ix.build();
    return ix;
}

void MatterIndex::build() {
    by_entity_.clear();
    by_site_.clear();
    by_settlement_.clear();
    by_town_.clear();
    for (const MatterEntry& m : rows_) {
        for (const MatterRumour& r : m.rumours) {
            by_town_.push_back(r);
            by_town_.back().matter = m.id;
        }
        by_entity_.emplace_back(m.subject_type, m.subject, m.id, 0);
        for (const MatterActor& a : m.actors) {
            by_entity_.emplace_back(a.type, a.ref, m.id, a.role);
        }
        for (const MatterPlace& p : m.places) {
            if (p.site != 0) {
                by_site_.emplace_back(p.site, 0, m.id, p.role);
            } else if (p.settlement != 0) {
                by_settlement_.emplace_back(p.settlement, 0, m.id, p.role);
            }
        }
    }
    std::stable_sort(by_entity_.begin(), by_entity_.end());
    std::stable_sort(by_site_.begin(), by_site_.end());
    std::stable_sort(by_settlement_.begin(), by_settlement_.end());
    std::stable_sort(by_town_.begin(), by_town_.end(), [](const MatterRumour& a, const MatterRumour& b) {
        return std::tie(a.settlement, a.matter, a.seq) < std::tie(b.settlement, b.matter, b.seq);
    });
}

std::vector<MatterRumour> MatterIndex::heard_in(std::int64_t settlement) const {
    std::vector<MatterRumour> out;
    for (auto it = std::lower_bound(by_town_.begin(), by_town_.end(), settlement,
                                    [](const MatterRumour& r, std::int64_t s) { return r.settlement < s; });
         it != by_town_.end() && it->settlement == settlement; ++it) {
        out.push_back(*it);
    }
    return out;
}

std::vector<MatterLink> MatterIndex::links_of(int matter) const {
    std::vector<MatterLink> out;
    for (const MatterLink& l : links_) {
        if (l.a == matter || l.b == matter) {
            out.push_back(l);
        }
    }
    return out;
}

const MatterSide* dark_side(const MatterEntry& m) noexcept {
    for (const MatterSide& s : m.sides) {
        if (s.rule == derive::MATTER_SIDE_RULE_DARK) {
            return &s;
        }
    }
    return nullptr;
}

bool two_sided(const MatterEntry& m) noexcept {
    using Ref = std::pair<int, std::int64_t>;
    Ref heart{0, 0};
    if (!m.places.empty()) {
        const MatterPlace& h = m.places.front();
        heart = h.form == derive::MATTER_FORM_SITE         ? Ref{9, h.site}
                : h.form == derive::MATTER_FORM_SETTLEMENT ? Ref{4, h.settlement}
                                                           : Ref{5, h.region};
    }
    const Ref subject{m.subject_type, m.subject};
    const auto prize = [&](const Ref& r) { return r == subject || r == heart; };
    for (std::size_t a = 0; a < m.sides.size(); ++a) {
        for (std::size_t b = a + 1; b < m.sides.size(); ++b) {
            const MatterSide& s = m.sides[a];
            const MatterSide& t = m.sides[b];
            const Ref os{s.want_type, s.want_ref}, ot{t.want_type, t.want_ref};
            if (s.open_type != 0 && t.open_type != 0 && (os == ot || (prize(os) && prize(ot))) &&
                derive::matter_opposed(s.want, t.want)) {
                return true;
            }
        }
    }
    return false;
}

const MatterDungeon* MatterIndex::dungeon(std::int64_t structure) const {
    const auto it = std::lower_bound(dungeons_.begin(), dungeons_.end(), structure,
                                     [](const MatterDungeon& d, std::int64_t x) { return d.structure < x; });
    return it != dungeons_.end() && it->structure == structure ? &*it : nullptr;
}

std::vector<std::pair<int, int>> MatterIndex::of_entity(int type, std::int64_t id) const {
    std::vector<std::pair<int, int>> out;
    for (auto it = std::lower_bound(by_entity_.begin(), by_entity_.end(), Key{type, id, 0, 0});
         it != by_entity_.end() && std::get<0>(*it) == type && std::get<1>(*it) == id; ++it) {
        out.emplace_back(std::get<2>(*it), std::get<3>(*it));
    }
    return out;
}

std::vector<std::pair<int, int>> MatterIndex::at_site(std::int64_t site) const {
    std::vector<std::pair<int, int>> out;
    for (auto it = std::lower_bound(by_site_.begin(), by_site_.end(), Key{site, 0, 0, 0});
         site != 0 && it != by_site_.end() && std::get<0>(*it) == site; ++it) {
        out.emplace_back(std::get<2>(*it), std::get<3>(*it));
    }
    return out;
}

std::vector<std::pair<int, int>> MatterIndex::at_settlement(std::int64_t s) const {
    std::vector<std::pair<int, int>> out;
    for (auto it = std::lower_bound(by_settlement_.begin(), by_settlement_.end(), Key{s, 0, 0, 0});
         s != 0 && it != by_settlement_.end() && std::get<0>(*it) == s; ++it) {
        out.emplace_back(std::get<2>(*it), std::get<3>(*it));
    }
    return out;
}

std::string_view matter_kind_word(int kind) noexcept {
    const derive::MatterKind* k = derive::matter_kind(kind);
    return k != nullptr ? k->key : std::string_view();
}

std::string_view matter_state_word(int state) noexcept {
    switch (state) {
        case 1: return "at large";
        case 2: return "contained";
        case 3: return "unredressed";
        default: return "";
    }
}

std::string_view matter_state_text(const MatterEntry& m, bool subject_asleep) noexcept {
    if (m.state == 1 && subject_asleep &&
        (m.kind == derive::MATTER_KIND_HORROR_AWAKE || m.kind == derive::MATTER_KIND_SCOURGE)) {
        return "asleep";
    }
    return matter_state_word(m.state);
}

std::string matter_want_text(const MatterEntry& m, int want) {
    if (want == derive::MATTER_WANT_UNLEASH && m.kind == derive::MATTER_KIND_SCOURGE) {
        return "wake";  // lead ruling L-E10
    }
    return std::string(matter_want_word(want));
}

std::pair<int, std::int64_t> matter_object_entity(const MatterEntry& m, int type, std::int64_t ref) {
    if (type != 1 || m.kind != derive::MATTER_KIND_LAST_REFUGE) {
        return {type, ref};
    }
    for (const MatterActor& a : m.actors) {  // the heir realm: the first realm in actor order
        if (a.type == 3) {
            return {3, a.ref};
        }
    }
    if (!m.places.empty()) {
        const MatterPlace& h = m.places.front();
        if (h.site != 0) {
            return {9, h.site};
        }
        if (h.settlement != 0) {
            return {4, h.settlement};
        }
        return {5, h.region};
    }
    return {type, ref};
}

std::string matter_object_phrase(const MatterEntry& m, int want, int object_type, std::int64_t object, int who_type,
                                 std::int64_t who, const std::function<std::string(int, std::int64_t)>& name,
                                 bool as_ending) {
    const bool keep = want == derive::MATTER_WANT_KEEP;
    // W1: a realm that would keep itself.
    if (keep && object_type == 3 && who_type == 3 && who == object && object != 0) {
        const bool dominion = m.kind == derive::MATTER_KIND_DOMINION;
        if (as_ending) {
            return name(3, object) + (dominion ? " keeps its vassals" : " keeps what it holds");
        }
        return dominion ? "keep its vassals" : "keep what it holds";
    }
    // W2: a people as the object of a last refuge is printed as its realm.
    const std::pair<int, std::int64_t> shown = matter_object_entity(m, object_type, object);
    if (keep && object_type == 1 && m.kind == derive::MATTER_KIND_LAST_REFUGE) {
        return "leave " + name(shown.first, shown.second) + " as it is";
    }
    // Lead ruling L-E35 (W2): a realm that would restore itself.
    if (want == derive::MATTER_WANT_RESTORE && !as_ending && shown.first == 3 && who_type == 3 && who == shown.second &&
        who != 0) {
        return "be restored";
    }
    return matter_want_text(m, want) + " " + name(shown.first, shown.second);
}

std::string_view matter_seal_text(int seal, int object_type) noexcept {
    const bool thing = object_type == 8 || object_type == 9 || object_type == 10 || object_type == 24;
    if (seal == derive::MATTER_SEAL_CONTAINED) {
        return thing ? "; sealed" : (object_type == 7 ? "; hidden" : "");
    }
    if (seal == derive::MATTER_SEAL_LOOSED) {
        return thing ? "; loosed" : (object_type == 7 ? "; exposed" : "");
    }
    return "";
}

std::string_view matter_actor_word(int role) noexcept {
    switch (role) {
        case 1: return "threat";
        case 2: return "bearer";
        case 3: return "heir";
        case 4: return "warden";
        case 5: return "witness";
        case 6: return "patron";
        case 7: return "fallen";
        case 8: return "people";
        case 9: return "party";
        case 10: return "voice";
        case 11: return "holder";
        case 12: return "keeper";
        case 13: return "host";
        case 14: return "order";
        default: return "";
    }
}

std::string_view matter_place_word(int role) noexcept {
    switch (role) {
        case 1: return "heart";
        case 2: return "approach";
        case 3: return "stronghold";
        case 4: return "key place";
        case 5: return "record";
        case 6: return "seat";
        case 7: return "scar";
        case 8: return "court";
        default: return "";
    }
}

namespace {
template <std::size_t N>
std::string_view word_of(const std::array<std::string_view, N>& words, int code) noexcept {
    return code >= 0 && static_cast<std::size_t>(code) < N ? words[static_cast<std::size_t>(code)] : std::string_view();
}
}  // namespace

std::string_view matter_stance_word(int stance) noexcept {
    static constexpr std::array<std::string_view, 11> WORDS = {
        "",        "ally of", "enemy of", "vassal of",  "refused",  "sheltering",
        "holding", "hunting", "victim of", "speaks for", "patron of"};
    return word_of(WORDS, stance);
}

std::string_view matter_want_word(int want) noexcept {
    static constexpr std::array<std::string_view, 13> WORDS = {
        "none", "destroy",   "keep sealed", "reopen", "recover",     "restore",   "keep",
        "throw off", "possess", "expose", "keep hidden", "reconcile", "unleash"};
    return word_of(WORDS, want);
}

std::string_view matter_reason_word(int reason) noexcept {
    static constexpr std::array<std::string_view, 9> WORDS = {
        "", "forged for", "taken from", "buried with", "named in", "held by", "lies at", "prize of", "near"};
    return word_of(WORDS, reason);
}

std::string_view matter_service_word(int service) noexcept {
    static constexpr std::array<std::string_view, 8> WORDS = {
        "standing only",      "its own work",     "against its foe", "against a monster",
        "a relic to recover", "a town to retake", "its god's work",  "its part in the matter"};
    return word_of(WORDS, service);
}

std::string_view matter_side_rule_word(int rule) noexcept {
    static constexpr std::array<std::string_view, 12> WORDS = {
        "",          "first party",         "named opponent",     "faithful of a god", "shielded realm",
        "claimant",  "holder of the heart", "keeper of the seal", "enemy or expeller", "successor",
        "fallback",  "dark party"};
    return word_of(WORDS, rule);
}

std::string_view matter_link_word(int tie) noexcept {
    static constexpr std::array<std::string_view, 6> WORDS = {"",         "shares",          "meets at",
                                                              "turns on", "shares the hook", "is bound to"};
    return word_of(WORDS, tie);
}

std::string_view matter_rumour_word(int source) noexcept {
    static constexpr std::array<std::string_view, 4> WORDS = {"", "seat", "border", "approach"};
    return word_of(WORDS, source);
}

std::string_view matter_tie_word(int tie) noexcept {
    switch (tie) {
        case 1: return "heart";
        case 2: return "holds a key";
        case 3: return "near";
        case 4: return "on its land";
        case 5: return "kin";
        default: return "free";
    }
}

void draw_matter_rings(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                       const MatterIndex& matters) {
    if (scale < 1U || scale > 16U ||
        rgb.size() != static_cast<std::size_t>(width) * scale * static_cast<std::size_t>(height) * scale * 3U) {
        fatal("draw_matter_rings: the buffer does not fit the image");
    }
    const MatterEntry* m = matters.great();
    if (m == nullptr) {
        return;
    }
    const std::size_t row_bytes = static_cast<std::size_t>(width) * scale * 3U;
    const auto fill_cell = [&](std::int64_t cx, std::int64_t cy) {
        if (cx < 0 || cy < 0 || cx >= static_cast<std::int64_t>(width) || cy >= static_cast<std::int64_t>(height)) {
            return;
        }
        for (std::uint32_t dy = 0; dy < scale; ++dy) {
            for (std::uint32_t dx = 0; dx < scale; ++dx) {
                const std::size_t at = (static_cast<std::size_t>(cy) * scale + dy) * row_bytes +
                                       (static_cast<std::size_t>(cx) * scale + dx) * 3U;
                rgb[at] = MARKER_MATTER.r;
                rgb[at + 1U] = MARKER_MATTER.g;
                rgb[at + 2U] = MARKER_MATTER.b;
            }
        }
    };
    for (auto it = m->places.rbegin(); it != m->places.rend(); ++it) {  // the heart last, above the others
        const std::int64_t r = it->role == derive::MATTER_PLACE_HEART ? 2 : 1;
        for (std::int64_t dy = -r; dy <= r; ++dy) {
            for (std::int64_t dx = -r; dx <= r; ++dx) {
                if (std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy) == r) {  // the square ring at distance r
                    fill_cell(it->x + dx, it->y + dy);
                }
            }
        }
    }
}

}  // namespace worldgen::inspect
