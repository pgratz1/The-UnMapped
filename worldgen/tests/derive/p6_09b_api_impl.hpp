#pragma once

// P6-09b integration (docs/specs/p6-09b-great-matter.md r2): the only file of the P6-09b tests that names the engineer's
// headers and functions. Compiled only with UNMAPPED_P609B_API (p6_09b_api.hpp). It was written without a build and
// without sight of the implementation: every library name below is taken from the spec (13, 14, 16) and marked GUESS
// where the spec does not give the exact signature or member. Adapt this file only; the line formats it must produce are
// in p6_09b_api.hpp and in the header of worldgen/tests/data/matter/grids.txt.
// Keep the per-file-state cache of the index (P6-03: a reload per query cost a CI timeout).

#include <algorithm>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/db/writer.hpp"
#include "worldgen/derive/matter.hpp"          // 16
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/matter_index.hpp"   // 16
#include "worldgen/inspect/report.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace p609bapi {

namespace wdv = worldgen::derive;   // GUESS: the namespace of worldgen/derive/matter.hpp
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;
namespace wh = worldgen::history;
using p609b_f::d;

// GUESS: MatterTuning has one integer member per field of 13.2, named as the field.
#define P609B_FIELDS(X)                                                                                                    \
    X(enabled) X(allow_unredressed) X(worthy_score) X(lesser_max) X(lesser_min_score) X(events_w) X(events_cap) X(realms_w)  \
    X(realms_cap) X(ruins_w) X(ruins_cap) X(span_cap) X(bonus_cap) X(relic_min_corruptions) X(scourge_min_raids)            \
    X(refuge_max_towns) X(refuge_min_lost) X(fallen_min_towns) X(fallen_min_years) X(fallen_window_years) X(war_min_years)  \
    X(dominion_min_vassals) X(faith_min_towns) X(blight_min_strength) X(witness_max) X(seats_max) X(scars_max) X(events_max) \
    X(keys_bound_max) X(keys_floor) X(great_reach_permille)                                                                  \
    /* P6-09e 14.2 */                                                                                                        \
    X(deaths_div) X(deaths_cap) X(recent_window_years) X(recent_cap) X(sides_margin) X(besieged_window_years)                \
    X(besieged_min_lost) X(besieged_permille) X(enmity_min_wars) X(blight_after_years) X(orders_max) X(keepers_max)          \
    X(sides_max) X(endings_max) X(dark_reach_cells) X(rumours_per_side)
// GUESS: MatterResult::counts has one integer member per count of 14.3, named as the count.
#define P609B_COUNTS(X)                                                                                                    \
    X(candidates) X(floor) X(great_free) X(great_keyless) X(great_tied) X(hooks) X(keys_short) X(kind) X(lesser) X(margin)  \
    X(score) X(skipped) X(thin) X(title_fallback) X(widened)
// P6-09e 15.3: the ten counts of the grids' `counts2` line, in key order.
#define P609E_COUNTS(X)                                                                                                    \
    X(dark) X(endings) X(links) X(rumour_towns) X(rumours) X(side_pass) X(sideless) X(sides) X(two_sided) X(voices)

inline Tuning from_tuning(const wdv::MatterTuning& r) {
    Tuning t;
#define P609B_GET(f) t[#f] = static_cast<I64>(r.f);
    P609B_FIELDS(P609B_GET)
#undef P609B_GET
    return t;
}
inline wdv::MatterTuning to_tuning(const Tuning& t) {
    wdv::MatterTuning r{};
#define P609B_SET(f) r.f = static_cast<decltype(r.f)>(t.at(#f));
    P609B_FIELDS(P609B_SET)
#undef P609B_SET
    return r;
}

inline std::vector<std::string> engine_kinds() {
    std::vector<std::string> out;
    for (const wdv::MatterKind& k : wdv::matter_kinds()) {   // MatterKind {number, key, floor_only}
        out.push_back(d(static_cast<I64>(k.number)) + " " + std::string(k.key) + " " + d(k.floor_only ? 1 : 0));
    }
    return out;
}
inline std::vector<std::string> engine_fields() {
    std::vector<std::string> out;
    for (const auto& f : wdv::matter_fields()) out.emplace_back(f.name);   // GUESS: an entry has `name`, as hooks_fields()
    return out;
}
inline Tuning engine_default_tuning() { return from_tuning(wdv::MatterTuning{}); }
inline Tuning matter_tuning(const wd::ContentSet& content) { return from_tuning(wdv::matter_tuning_from(content)); }
inline std::vector<std::string> engine_kind_data(const wd::ContentSet& content) {
    // GUESS: matter_kind_data_from(content) gives the thirteen MatterKindData in kind order (as hook_template_data_from).
    const std::vector<wdv::MatterKindData> data = wdv::matter_kind_data_from(content);
    std::vector<std::string> out;
    for (const wdv::MatterKind& k : wdv::matter_kinds()) {
        const wdv::MatterKindData& x = data.at(static_cast<std::size_t>(k.number - 1));
        std::string forms;
        for (const auto& f : x.forms) forms += (forms.empty() ? "" : "|") + std::string(f);
        out.push_back("kind " + d(static_cast<I64>(k.number)) + " " + std::string(k.key) + " floor_only " + d(k.floor_only ? 1 : 0) +
                      " base " + d(static_cast<I64>(x.base)) + " label " + std::string(x.label) + " | " + forms);
    }
    return out;
}
inline std::vector<std::string> engine_meta_keys() {
    std::vector<std::string> out;
    for (const auto& k : wdv::matter_meta_keys()) out.emplace_back(k);
    return out;
}
inline std::vector<std::pair<std::string, I64>> engine_constants() {
    // GUESS: the spelling of the MATTER_STATE_*, MATTER_ROLE_*, MATTER_PLACE_* and MATTER_TIE_* constants (16 names the
    // families only); the words are those of the word functions.
    return {{"kind_count", static_cast<I64>(wdv::MATTER_KIND_COUNT)},
            {"type_structure", static_cast<I64>(wdv::TYPE_STRUCTURE)},
            {"state_at_large", static_cast<I64>(wdv::MATTER_STATE_AT_LARGE)},
            {"state_contained", static_cast<I64>(wdv::MATTER_STATE_CONTAINED)},
            {"state_unredressed", static_cast<I64>(wdv::MATTER_STATE_UNREDRESSED)},
            {"role_threat", static_cast<I64>(wdv::MATTER_ROLE_THREAT)},
            {"role_party", static_cast<I64>(wdv::MATTER_ROLE_PARTY)},
            {"place_heart", static_cast<I64>(wdv::MATTER_PLACE_HEART)},
            {"place_scar", static_cast<I64>(wdv::MATTER_PLACE_SCAR)},
            {"tie_free", static_cast<I64>(wdv::MATTER_TIE_FREE)},
            {"tie_kin", static_cast<I64>(wdv::MATTER_TIE_KIN)}};
}
inline std::vector<std::string> words() {
    std::vector<std::string> out(5);
    for (int k = 0; k <= 3; ++k) out[0] += (k != 0 ? "|" : "") + std::string(wi::matter_state_word(k));
    for (int k = 0; k <= 14; ++k) out[1] += (k != 0 ? "|" : "") + std::string(wi::matter_actor_word(k));
    for (int k = 0; k <= 8; ++k) out[2] += (k != 0 ? "|" : "") + std::string(wi::matter_place_word(k));
    for (int k = 0; k <= 5; ++k) out[3] += (k != 0 ? "|" : "") + std::string(wi::matter_tie_word(k));
    for (int k = 1; k <= 15; ++k) out[4] += (k != 1 ? "|" : "") + std::string(wi::matter_kind_word(k));
    return out;
}
inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;
}

// --- grids ------------------------------------------------------------------------------------------------------------------
namespace grid_detail {
// The rows of a grid as the db row structs (as the reference's grid_world; the heads are in the header of grids.txt).
struct Rows {
    std::vector<wdb::RegionRow> regions;
    std::vector<wdb::RegionNameRow> region_names;
    std::vector<wdb::RaceRow> races;
    std::vector<wdb::GodRow> gods;
    std::vector<wdb::CivilizationRow> civs;
    std::vector<wdb::SettlementRow> settlements;
    std::vector<wdb::FigureRow> figures;
    std::vector<wdb::BookRow> books;
    std::vector<wdb::FactionRow> factions;
    std::vector<wdb::MonsterRow> monsters;
    std::vector<wdb::MonsterKindRow> monster_kinds;
    std::vector<wdb::ArtifactRow> artifacts;
    std::vector<wdb::ArtifactKindRow> artifact_kinds;
    std::vector<wdb::ArtifactHoldingRow> holdings;
    std::vector<wdb::SiteRow> sites;
    std::vector<wdb::DerivedSiteRow> dsites;
    std::vector<wdb::EventRow> events;
    std::vector<wdb::EventParticipantRow> parts;
    std::vector<wdb::EventValueRow> values;
    std::vector<wdb::EventCauseRow> causes;
    std::vector<wdb::EventSiteTableRow> event_sites;
    std::vector<wdb::RelationRow> relations;
    std::vector<wdb::RegionControlRow> control;
    std::vector<wdb::DungeonTableRow> dungeons;
    std::vector<wdb::DungeonPrizeRow> prizes;
    std::vector<wdb::SpellbookTableRow> copies;
    std::vector<wdb::ChronicleRow> chronicles;
    std::vector<wdb::LandMarkTableRow> marks;
    std::vector<wdb::QuestHookRow> hooks;
    std::vector<wdb::QuestHookParamRow> hook_params;
    std::vector<wdb::QuestTemplateParamRow> template_params;
    std::vector<wdb::StructureTableRow> structures;
    std::vector<wdb::StructureSiteTableRow> structure_sites;
    std::vector<std::pair<std::int64_t, std::int64_t>> resting;   // (figure, rest(f))
    std::vector<wdb::RaceRelationRow> race_relations;            // P6-09e 2
    std::vector<wdv::MatterKindData> kind_data;                  // kind order
    std::int64_t great_first = 0;                                // meta structures.great
};
inline Rows rows_of(const p609b_f::Grid& g) {
    using p609b_f::tilde;
    const wh::EventCatalogue& cat = wh::compiled_event_catalogue();
    Rows o;
    for (const p609b_f::GridRec& r : g.recs) {
        const auto i = [&](const char* k, std::int64_t dflt = 0) { return r.i(k, dflt); };
        const auto s = [&](const char* k, const std::string& dflt) { return tilde(r.get(k).value_or(dflt)); };
        const std::string id = r.get("id").value_or("");
        if (r.head == "region") {
            wdb::RegionRow x{};
            x.id = i("id");
            x.name = s("name", "Region " + id);
            x.seed_x = i("x");
            x.seed_y = i("y");
            o.regions.push_back(x);
        } else if (r.head == "rname") {
            wdb::RegionNameRow x{};
            x.region = i("region");
            x.from_year = i("from");
            x.name = s("name", "");
            o.region_names.push_back(x);
        } else if (r.head == "race") {
            wdb::RaceRow x{};
            x.id = i("id");
            x.key = "race" + id;
            x.name = s("name", "Race " + id);
            x.plural = s("plural", "Folk " + id);
            x.camp = i("camp");
            x.present = i("present", 1);
            o.races.push_back(x);
        } else if (r.head == "god") {
            wdb::GodRow x{};
            x.id = i("id");
            x.name = s("name", "God " + id);
            x.camp = i("camp");
            o.gods.push_back(x);
        } else if (r.head == "civ") {
            wdb::CivilizationRow x{};
            x.id = i("id");
            x.name = s("name", "Realm " + id);
            x.race = i("race", 1);
            x.home_region = i("home", 1);
            x.capital = i("capital");
            x.founded_year = i("founded");
            x.founding_event = i("founding_event");
            x.ended_year = r.opt("ended");
            x.ending_event = i("ending_event");
            o.civs.push_back(x);
        } else if (r.head == "town") {
            wdb::SettlementRow x{};
            x.id = i("id");
            x.name = s("name", "Town " + id);
            x.x = i("x");
            x.y = i("y");
            x.region = i("region", 1);
            x.owner_civ = i("owner");
            x.founder_civ = i("founder", x.owner_civ);
            x.founding_event = i("founding_event");   // P6-09e (grids-sides.txt)
            x.population = i("pop", 100);
            x.ruined_year = r.opt("ruined");
            x.ruin_event = i("ruin_event");
            o.settlements.push_back(x);
        } else if (r.head == "figure") {
            wdb::FigureRow x{};
            x.id = i("id");
            x.name = s("name", "Figure " + id);
            x.race = i("race", 1);
            x.civ = i("civ");
            x.died = r.opt("died");
            x.status = i("status", x.died ? 3 : 1);   // P6-09e: 1 alive, 2 in exile, 3 dead
            o.figures.push_back(x);
        } else if (r.head == "book") {
            wdb::BookRow x{};
            x.id = i("id");
            x.author = i("author");
            o.books.push_back(x);
        } else if (r.head == "faction") {
            wdb::FactionRow x{};
            x.id = i("id");
            x.name = s("name", "Faction " + id);
            x.kind = i("kind");
            x.civ = i("civ");
            x.god = i("god");
            x.seat = i("seat");
            x.founding_event = i("founding_event");
            x.ended_year = r.opt("ended");
            x.status = i("status", 1);
            x.founder = i("founder");   // P6-09e
            o.factions.push_back(x);
        } else if (r.head == "monster") {
            wdb::MonsterRow x{};
            x.id = i("id");
            x.name = s("name", "Monster " + id);
            x.kind = i("kind", 1);
            x.lair_site = i("lair");
            x.born_event = i("born_event");
            x.died = r.opt("died");
            x.status = i("status", x.died ? 3 : 1);   // P6-09e: 1 awake, 2 asleep, 3 slain
            o.monsters.push_back(x);
        } else if (r.head == "mkind") {
            wdb::MonsterKindRow x{};
            x.id = i("id");
            x.key = "m" + id;
            x.wake = i("wake");
            x.might = i("might");
            o.monster_kinds.push_back(x);
        } else if (r.head == "artifact") {
            wdb::ArtifactRow x{};
            x.id = i("id");
            x.name = s("name", "Artifact " + id);
            x.kind = i("kind", 1);
            x.civ = i("civ");
            x.maker_kind = i("mkind");
            x.maker = i("maker");
            x.god = i("god");
            x.occasion_event = i("occasion");   // P6-09e
            o.artifacts.push_back(x);
        } else if (r.head == "akind") {
            wdb::ArtifactKindRow x{};
            x.id = i("id");
            x.key = "a" + id;
            x.artifact_class = i("class");
            o.artifact_kinds.push_back(x);
        } else if (r.head == "hold") {
            wdb::ArtifactHoldingRow x{};
            x.artifact = i("artifact");
            x.seq = i("seq", 1);
            x.to_year = r.opt("to");
            x.state = i("state");
            x.holder_type = i("htype");
            x.holder = i("holder");
            x.region = i("region");
            x.settlement = i("settlement");
            x.site = i("site");
            x.x = i("x");
            x.y = i("y");
            x.event = i("event");
            o.holdings.push_back(x);
        } else if (r.head == "site") {
            wdb::SiteRow x{};
            x.id = i("id");
            x.name = s("name", "Site " + id);
            x.kind = i("kind");
            x.region = i("region", 1);
            x.x = i("x");
            x.y = i("y");
            x.settlement = i("settlement");
            x.founder_civ = i("founder");
            x.monster = i("monster");
            x.origin_event = i("origin_event");
            x.ended_year = r.opt("ended");
            o.sites.push_back(x);
        } else if (r.head == "dsite") {
            wdb::DerivedSiteRow x{};
            x.id = i("id");
            x.kind = i("kind");
            x.region = i("region", 1);
            x.x = i("x");
            x.y = i("y");
            x.settlement = i("settlement");
            x.founder_civ = i("founder");
            x.origin_event = i("origin_event");
            o.dsites.push_back(x);
        } else if (r.head == "event") {
            const std::string kind_key = r.get("kind").value_or("");
            const wh::KindDef* k = cat.find(kind_key);
            const std::string where = "grid " + g.name + ": event " + id + " (" + kind_key + ")";
            REQUIRE_MESSAGE(k != nullptr, where);
            wdb::EventRow e{};
            e.id = i("id");
            e.year = i("year");
            e.kind = k->id;
            e.region = i("region");
            e.settlement = i("settlement");
            e.salience = i("sal");
            o.events.push_back(e);
            std::int64_t seq = 0;
            for (const auto& item : r.kv) {
                const std::string& key = item.first;
                const std::string& v = item.second;
                if (key.rfind("r.", 0) == 0) {
                    const wh::RoleDef* role = k->find_role(key.substr(2));
                    REQUIRE_MESSAGE(role != nullptr, where << ": role " << key);
                    for (const std::string& one : p609b_f::split(v, ',')) {
                        const auto colon = one.find(':');
                        wdb::EventParticipantRow p{};
                        p.event = e.id;
                        p.seq = ++seq;
                        p.role = role->seq;
                        p.entity_type = colon != std::string::npos ? std::stoll(one.substr(0, colon)) : static_cast<std::int64_t>(role->type);
                        p.entity_id = std::stoll(colon != std::string::npos ? one.substr(colon + 1) : one);
                        o.parts.push_back(p);
                    }
                } else if (key.rfind("v.", 0) == 0) {
                    wdb::EventValueRow x{};
                    x.event = e.id;
                    x.seq = k->value_seq(key.substr(2));
                    REQUIRE_MESSAGE(x.seq != 0, where << ": value " << key);
                    x.value = std::stoll(v);
                    o.values.push_back(x);
                } else if (key == "c") {
                    for (const std::string& one : p609b_f::split(v, ',')) o.causes.push_back({e.id, std::stoll(one)});
                }
            }
        } else if (r.head == "esite") {
            wdb::EventSiteTableRow x{};
            x.event = i("event");
            x.site = i("site");
            x.link = i("link", 1);
            o.event_sites.push_back(x);
        } else if (r.head == "rel") {
            wdb::RelationRow x{};
            x.a_type = i("at", 3);
            x.a_id = i("a");
            x.b_type = i("bt", 3);
            x.b_id = i("b");
            x.kind = r.get("kind").value_or("");
            x.since = i("since");
            x.until = r.opt("until");
            x.since_event = i("se");
            x.until_event = i("ue");
            o.relations.push_back(x);
        } else if (r.head == "control") {
            o.control.push_back({i("region"), i("from"), r.opt("to"), i("civ"), i("event")});
        } else if (r.head == "dungeon") {
            wdb::DungeonTableRow x{};
            x.site = i("site");
            x.inhabitant_type = i("itype");
            x.inhabitant = i("inh");
            o.dungeons.push_back(x);
        } else if (r.head == "prize") {
            wdb::DungeonPrizeRow x{};
            x.id = i("id");
            x.site = i("site");
            x.kind = i("kind");
            x.ref = i("ref");
            x.worth = i("worth");
            x.civ = i("civ");   // P6-09e
            x.figure = i("figure");
            o.prizes.push_back(x);
        } else if (r.head == "copy") {
            wdb::SpellbookTableRow x{};
            x.id = i("id");
            x.book = i("book");
            x.place = i("place", 1);
            x.site = i("site");
            x.settlement = i("settlement");
            o.copies.push_back(x);
        } else if (r.head == "chron") {
            wdb::ChronicleRow x{};
            x.id = i("id");
            x.kind = i("kind", 1);
            x.subject_type = i("stype", 3);
            x.subject = i("subject");
            x.from_year = i("from");
            x.state = i("state", 1);
            x.site = i("site");
            x.settlement = i("settlement");
            o.chronicles.push_back(x);
        } else if (r.head == "mark") {
            wdb::LandMarkTableRow x{};
            x.id = i("id");
            x.region = i("region", 1);
            x.x = i("x");
            x.y = i("y");
            x.event = i("event");
            x.radius = i("radius");   // P6-09e
            o.marks.push_back(x);
        } else if (r.head == "racerel") {   // P6-09e 2: race_relation (race_a < race_b)
            wdb::RaceRelationRow x{};
            x.race_a = std::min(i("a"), i("b"));
            x.race_b = std::max(i("a"), i("b"));
            x.year = i("year");
            x.band = i("band");
            o.race_relations.push_back(x);
        } else if (r.head == "tkey") {
            // quest_template.key: the stage reads no template key (the compiled templates are its own); nothing to build
        } else if (r.head == "hook") {
            wdb::QuestHookRow x{};
            x.id = i("id");
            x.templ = i("template", 1);
            x.giver_type = i("gt");
            x.giver_id = i("g");
            x.target_type = i("tt");
            x.target_id = i("t");
            x.site = i("site");
            x.settlement = i("settlement");
            o.hooks.push_back(x);
        } else if (r.head == "hparam") {
            o.hook_params.push_back({i("hook"), i("seq"), i("value")});
        } else if (r.head == "tparam") {
            wdb::QuestTemplateParamRow x{};
            x.templ = i("template");
            x.seq = i("seq");
            x.key = "p" + d(x.seq);
            x.type = i("type");
            o.template_params.push_back(x);
        } else if (r.head == "struct") {
            wdb::StructureTableRow x{};
            x.id = i("id");
            x.owner_type = i("otype", 9);
            x.owner_id = i("owner");
            x.great = i("great");
            o.structures.push_back(x);
        } else if (r.head == "ssite") {
            wdb::StructureSiteTableRow x{};
            x.site = i("site");
            x.structure = i("struct");
            x.role = i("role", 1);
            o.structure_sites.push_back(x);
        } else if (r.head == "rest") {
            o.resting.emplace_back(i("figure"), i("site"));
        } else if (r.head == "great") {
            o.great_first = i("id");   // [integration] meta structures.great: K12's G (spec 5, K12)
        } else {
            FAIL("grid " << g.name << ": unknown head " << r.head);
        }
    }
    const auto by_id = [](auto& v) { std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.id < b.id; }); };
    by_id(o.regions), by_id(o.races), by_id(o.gods), by_id(o.civs), by_id(o.settlements), by_id(o.figures), by_id(o.books);
    by_id(o.factions), by_id(o.monsters), by_id(o.monster_kinds), by_id(o.artifacts), by_id(o.artifact_kinds), by_id(o.sites);
    by_id(o.dsites), by_id(o.events), by_id(o.prizes), by_id(o.copies), by_id(o.chronicles), by_id(o.marks), by_id(o.hooks);
    by_id(o.structures);
    const auto by2 = [](auto& v, auto key) { std::sort(v.begin(), v.end(), [&](const auto& a, const auto& b) { return key(a) < key(b); }); };
    by2(o.parts, [](const auto& a) { return std::pair(a.event, a.seq); });
    by2(o.values, [](const auto& a) { return std::pair(a.event, a.seq); });
    by2(o.causes, [](const auto& a) { return std::pair(a.event, a.cause); });
    by2(o.event_sites, [](const auto& a) { return std::pair(a.event, a.site); });
    by2(o.holdings, [](const auto& a) { return std::pair(a.artifact, a.seq); });
    by2(o.dungeons, [](const auto& a) { return std::pair(a.site, a.site); });
    by2(o.region_names, [](const auto& a) { return std::pair(a.region, a.from_year); });
    by2(o.control, [](const auto& a) { return std::pair(a.region, a.from_year); });
    by2(o.hook_params, [](const auto& a) { return std::pair(a.hook, a.seq); });
    by2(o.template_params, [](const auto& a) { return std::pair(a.templ, a.seq); });
    by2(o.structure_sites, [](const auto& a) { return std::pair(a.site, a.structure); });
    std::sort(o.relations.begin(), o.relations.end(), [](const auto& a, const auto& b) {
        return std::tie(a.a_type, a.a_id, a.b_type, a.b_id, a.kind, a.since) < std::tie(b.a_type, b.a_id, b.b_type, b.b_id, b.kind, b.since);
    });
    std::sort(o.resting.begin(), o.resting.end());
    std::sort(o.race_relations.begin(), o.race_relations.end(), [](const auto& a, const auto& b) {
        return std::tie(a.race_a, a.race_b, a.year) < std::tie(b.race_a, b.race_b, b.year);
    });
    for (const p609b_f::Kind& k : p609b_f::kinds()) {
        const p609b_f::KindData& x = g.data.at(k.number);
        wdv::MatterKindData kd{};   // MatterKindData {label, base, enabled, forms}
        kd.label = x.label;
        kd.base = static_cast<decltype(kd.base)>(x.base);
        kd.enabled = static_cast<decltype(kd.enabled)>(x.enabled);
        for (const std::string& f : x.forms) kd.forms.emplace_back(f);
        o.kind_data.push_back(std::move(kd));
    }
    return o;
}
// [integration] MatterInput as built (worldgen/derive/matter.hpp): the rows the hooks stage reads are in `world` (a
// HooksInput, with E in world.end_year), the further spans beside it; `great_first` is meta structures.great.
inline wdv::MatterInput input_of(const Rows& o, const p609b_f::Grid& g) {
    wdv::MatterInput in{};
    wdv::HooksInput& w = in.world;
    w.end_year = g.end;
    w.regions = o.regions;
    w.region_control = o.control;
    w.races = o.races;
    w.gods = o.gods;
    w.civilizations = o.civs;
    w.settlements = o.settlements;
    w.figures = o.figures;
    w.books = o.books;
    w.factions = o.factions;
    w.monsters = o.monsters;
    w.monster_kinds = o.monster_kinds;
    w.artifacts = o.artifacts;
    w.artifact_kinds = o.artifact_kinds;
    w.artifact_holdings = o.holdings;
    w.sites = o.sites;
    w.derived_sites = o.dsites;
    w.events = o.events;
    w.event_participants = o.parts;
    w.event_values = o.values;
    w.event_causes = o.causes;
    w.relations = o.relations;
    w.dungeons = o.dungeons;
    w.dungeon_prizes = o.prizes;
    w.spellbooks = o.copies;
    w.resting = o.resting;
    in.region_names = o.region_names;
    in.event_sites = o.event_sites;
    in.chronicles = o.chronicles;
    in.land_marks = o.marks;
    in.quest_hooks = o.hooks;
    in.quest_hook_params = o.hook_params;
    in.quest_template_params = o.template_params;
    in.structures = o.structures;
    in.structure_sites = o.structure_sites;
    in.kinds = o.kind_data;
    in.great_first = o.great_first;
    in.map_size = g.size;
    in.race_relations = o.race_relations;
    return in;
}
// `cand k<kind> <type>:<subject> state <s> score <S>`: the first six tokens of the golden's line. GUESS: the candidate's
// member names (16 says only "every candidate with its score, in the total order").
template <typename C>
inline std::string cand_line(const C& c) {
    return "cand k" + d(static_cast<I64>(c.kind)) + " " + d(static_cast<I64>(c.subject_type)) + ":" + d(static_cast<I64>(c.subject)) +
           " state " + d(static_cast<I64>(c.state)) + " score " + d(static_cast<I64>(c.score));
}
}  // namespace grid_detail

// The lines of a grid (of grids.txt or, P6-09e, of grids-sides.txt), in the order of the reference's grid_result_lines:
// `cand`, `relaxed cand`, `candx`, then the rows (the lines of 09b keep their form: the first six columns of an actor
// row, the first seven of a key row, the fifteen counts of 09b; the columns and tables of 09e are lines of their own).
inline std::vector<std::string> grid_lines_of(const p609b_f::Grid& g, bool relaxed) {
    using namespace grid_detail;
    const Rows o = rows_of(g);
    const wdv::MatterInput in = input_of(o, g);
    const wdv::MatterTuning t = to_tuning(g.tuning);
    std::vector<std::string> out;
    const auto cands = wdv::matter_candidates(in, t, false);
    for (const auto& c : cands) out.push_back(cand_line(c));
    if (relaxed) {
        for (const auto& c : wdv::matter_candidates(in, t, true)) out.push_back("relaxed " + cand_line(c));
    }
    for (const auto& c : cands) {   // P6-09e 5: the two new terms
        out.push_back("candx k" + d(static_cast<I64>(c.kind)) + " " + d(c.subject_type) + ":" + d(c.subject) + " dead " + d(c.n_dead) + " age " +
                      d(c.age));
    }
    const wdv::MatterResult res = wdv::derive_matters(in, t);
    for (const auto& r : res.matters) {
        out.push_back("matter m" + d(r.id) + " kind " + d(r.kind) + " state " + d(r.state) + " floor " + d(r.floor) + " score " + d(r.score) +
                      " subject " + d(r.subject_type) + ":" + d(r.subject) + " y" + d(r.year) + " e" + d(r.event) + " o" + d(r.origin_event) +
                      " k" + d(r.chronicle) + " title " + std::string(r.title));
    }
    for (const auto& r : res.places) {
        out.push_back("place m" + d(r.matter) + " " + d(r.seq) + " role " + d(r.role) + " form " + d(r.form) + " site " + d(r.site) + " town " +
                      d(r.settlement) + " cell " + d(r.region) + "," + d(r.x) + "," + d(r.y) + " x" + d(r.structure) + " ref " + d(r.ref_type) +
                      ":" + d(r.ref_id));
    }
    for (const auto& r : res.actors) {
        out.push_back("actor m" + d(r.matter) + " " + d(r.seq) + " role " + d(r.role) + " " + d(r.type) + ":" + d(r.ref) + " e" + d(r.event));
    }
    for (const auto& r : res.actors) {
        out.push_back("stance m" + d(r.matter) + " " + d(r.seq) + " side " + d(r.side) + " stance " + d(r.stance) + " toward " + d(r.toward_type) +
                      ":" + d(r.toward) + " want " + d(r.want) + " " + d(r.want_type) + ":" + d(r.want_ref) + " ending " + d(r.ending));
    }
    for (const auto& r : res.events) out.push_back("event m" + d(r.matter) + " e" + d(r.event) + " role " + d(r.role));
    for (const auto& r : res.keys) {
        out.push_back("key m" + d(r.matter) + " " + d(r.seq) + " " + d(r.type) + ":" + d(r.ref) + " class " + d(r.cls) + " place " + d(r.place) +
                      " holder " + d(r.holder_civ));
    }
    for (const auto& r : res.keys) {
        out.push_back("reason m" + d(r.matter) + " " + d(r.seq) + " reason " + d(r.reason) + " " + d(r.reason_type) + ":" + d(r.reason_ref));
    }
    for (const auto& r : res.dungeons) out.push_back("dungeon x" + d(r.structure) + " m" + d(r.matter) + " tie " + d(r.tie));
    for (const auto& r : res.hooks) out.push_back("hook m" + d(r.matter) + " h" + d(r.hook) + " tie " + d(r.tie));
    for (const auto& r : res.sides) {
        out.push_back("side m" + d(r.matter) + " " + d(r.seq) + " rule " + d(r.rule) + " lead " + d(r.lead) + " want " + d(r.want) + " " +
                      d(r.want_type) + ":" + d(r.want_ref) + " ending " + d(r.ending) + " voice " + d(r.voice) + " open " + d(r.open_type) + ":" +
                      d(r.open_ref) + " service " + d(r.service) + " " + d(r.service_type) + ":" + d(r.service_ref) + " hook " +
                      d(r.service_hook) + " place " + d(r.place));
    }
    for (const auto& r : res.endings) {
        out.push_back("ending m" + d(r.matter) + " " + d(r.seq) + " outcome " + d(r.outcome) + " object " + d(r.object_type) + ":" + d(r.object) +
                      " gainer " + d(r.gainer_type) + ":" + d(r.gainer) + " loser " + d(r.loser_type) + ":" + d(r.loser) + " seal " + d(r.seal) +
                      " side " + d(r.side));
    }
    for (const auto& r : res.links) {
        out.push_back("link m" + d(r.a) + " m" + d(r.b) + " tie " + d(r.tie) + " " + d(r.type) + ":" + d(r.ref));
    }
    for (const auto& r : res.rumours) {
        out.push_back("rumour m" + d(r.matter) + " " + d(r.seq) + " side " + d(r.side) + " source " + d(r.source) + " town " + d(r.settlement) +
                      " point " + d(r.point_type) + ":" + d(r.point_ref) + " place " + d(r.place));
    }
    std::string counts = "counts", counts2 = "counts2";
#define P609B_COUNT(f) counts += std::string(" ") + #f + " " + d(static_cast<I64>(res.counts.f));
    P609B_COUNTS(P609B_COUNT)
#undef P609B_COUNT
#define P609E_COUNT(f) counts2 += std::string(" ") + #f + " " + d(static_cast<I64>(res.counts.f));
    P609E_COUNTS(P609E_COUNT)
#undef P609E_COUNT
    out.push_back(counts);
    out.push_back(counts2);
    return out;
}
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& name, bool relaxed) {
    return grid_lines_of(p609b_f::grid(name), relaxed);
}

// --- MatterIndex on a world file, loaded once per file state ----------------------------------------------------------------
namespace detail {
struct Loaded {
    std::optional<wi::MatterIndex> index;
    std::string error;
    int code = 0;
};
inline int code_of(wdb::ErrorCode c) {
    if (c == wdb::ErrorCode::meta_value_invalid) return 1;
    if (c == wdb::ErrorCode::corrupt_layer) return 2;
    return 3;
}
inline Loaded load(const std::string& path) {
    auto opened = wdb::WorldReader::open(path);
    if (!opened.ok()) return {std::nullopt, opened.error().message, code_of(opened.error().code)};
    const wdb::WorldReader& r = opened.value();
    auto lh = wh::load_history(r);
    if (!lh.ok()) return {std::nullopt, lh.error().message, code_of(lh.error().code)};
    auto sites = wi::SiteIndex::load(r, &lh.value());
    if (!sites.ok()) return {std::nullopt, sites.error().message, code_of(sites.error().code)};
    auto roads = wi::RoadIndex::load(r, &lh.value());
    if (!roads.ok()) return {std::nullopt, roads.error().message, code_of(roads.error().code)};
    auto books = wi::SpellbookIndex::load(r, &lh.value(), &sites.value());
    if (!books.ok()) return {std::nullopt, books.error().message, code_of(books.error().code)};
    auto hooks = wi::HookIndex::load(r, &lh.value(), &sites.value(), &roads.value(), &books.value());
    if (!hooks.ok()) return {std::nullopt, hooks.error().message, code_of(hooks.error().code)};
    auto idx = wi::MatterIndex::load(r, &lh.value(), &sites.value(), &hooks.value());   // 16
    if (!idx.ok()) return {std::nullopt, idx.error().message, code_of(idx.error().code)};
    return {std::move(idx.value()), "", 0};
}
inline const Loaded& cached(const std::string& path) {
    struct Entry {
        std::string path;
        std::uintmax_t size = 0;
        std::filesystem::file_time_type time{};
        Loaded loaded;
        bool filled = false;
    };
    static Entry entry;
    const auto size = std::filesystem::file_size(path);
    const auto time = std::filesystem::last_write_time(path);
    if (!entry.filled || entry.path != path || entry.size != size || entry.time != time) {
        entry = Entry{path, size, time, load(path), true};
    }
    return entry.loaded;
}
inline std::vector<std::string> lines_of(const wi::MatterIndex& x) {
    std::vector<std::string> out;
    out.push_back("ran " + d(x.ran() ? 1 : 0));
    out.push_back("great " + d(x.great() != nullptr ? static_cast<I64>(x.great()->id) : 0));
    for (const wi::MatterEntry& m : x.rows()) {
        out.push_back("matter " + d(m.id) + " " + d(m.kind) + " " + d(m.state) + " " + d(m.floor) + " " + d(m.score) + " " + d(m.subject_type) +
                      " " + d(m.subject) + " " + d(m.year) + " " + d(m.event) + " " + d(m.origin_event) + " " + d(m.chronicle) + " " + m.title);
        const std::string M = d(m.id);
        for (const wi::MatterPlace& p : m.places) {
            out.push_back("place " + M + " " + d(p.seq) + " " + d(p.role) + " " + d(p.form) + " " + d(p.site) + " " + d(p.settlement) + " " +
                          d(p.region) + " " + d(p.x) + " " + d(p.y) + " " + d(p.structure) + " " + d(p.ref_type) + " " + d(p.ref_id));
        }
        for (const wi::MatterActor& a : m.actors) {
            // P6-09e: the fourteen columns of matter_actor
            out.push_back("actor " + M + " " + d(a.seq) + " " + d(a.role) + " " + d(a.type) + " " + d(a.ref) + " " + d(a.event) + " " + d(a.side) +
                          " " + d(a.stance) + " " + d(a.toward_type) + " " + d(a.toward) + " " + d(a.want) + " " + d(a.want_type) + " " +
                          d(a.want_ref) + " " + d(a.ending));
        }
        for (const wi::MatterEvent& e : m.events) out.push_back("event " + M + " " + d(e.event) + " " + d(e.role));
        for (const wi::MatterKey& k : m.keys) {
            out.push_back("key " + M + " " + d(k.seq) + " " + d(k.type) + " " + d(k.ref) + " " + d(k.cls) + " " + d(k.place) + " " + d(k.holder_civ) +
                          " " + d(k.reason) + " " + d(k.reason_type) + " " + d(k.reason_ref));
        }
        for (const auto& h : m.hooks) out.push_back("hook " + M + " " + d(h.first) + " " + d(h.second));
    }
    for (const wi::MatterDungeon& g : x.dungeons()) {
        out.push_back("dungeon " + d(g.structure) + " " + d(g.matter) + " " + d(g.tie));
        const wi::MatterDungeon* one = x.dungeon(g.structure);
        out.push_back("dungeon_of " + d(g.structure) + " " + (one != nullptr ? d(one->matter) + " " + d(one->tie) : std::string("null")));
    }
    return out;
}
inline std::string pairs_text(const std::vector<std::pair<int, int>>& v) {
    std::string out;
    for (const auto& p : v) out += " " + d(p.first) + ":" + d(p.second);
    return out;
}
}  // namespace detail

inline Index index(const std::string& path) {
    const detail::Loaded& l = detail::cached(path);
    Index out;
    out.error = l.error;
    out.code = l.code;
    if (l.index) out.lines = detail::lines_of(*l.index);
    return out;
}
inline std::vector<std::string> index_queries(const std::string& path) {
    const detail::Loaded& l = detail::cached(path);
    REQUIRE_MESSAGE(l.index.has_value(), "MatterIndex::load: " << l.error);
    const wi::MatterIndex& x = *l.index;
    std::vector<std::string> out;
    for (const wi::MatterEntry& m : x.rows()) {
        out.push_back("of_entity " + d(m.subject_type) + ":" + d(m.subject) + detail::pairs_text(x.of_entity(m.subject_type, m.subject)));
        for (const wi::MatterActor& a : m.actors) {
            out.push_back("of_entity " + d(a.type) + ":" + d(a.ref) + detail::pairs_text(x.of_entity(a.type, a.ref)));
        }
        for (const wi::MatterPlace& p : m.places) {
            if (p.site != 0) {
                out.push_back("at_site " + d(p.site) + detail::pairs_text(x.at_site(p.site)));
            } else if (p.settlement != 0) {
                out.push_back("at_settlement " + d(p.settlement) + detail::pairs_text(x.at_settlement(p.settlement)));
            }
        }
    }
    out.push_back("of_entity 3:999999999" + detail::pairs_text(x.of_entity(3, 999999999)));
    out.push_back("at_site 999999999" + detail::pairs_text(x.at_site(999999999)));
    out.push_back("dungeon_of 999999999 " + std::string(x.dungeon(999999999) == nullptr ? "null" : "row"));
    return out;
}
inline std::vector<std::string> from_rows_lines() {
    // two hand entries: a great matter with two places, one actor, one event, one key and one hook; a lesser matter
    wi::MatterEntry a{};
    a.id = 1, a.kind = 5, a.state = 1, a.floor = 0;
    a.score = 700;
    a.subject_type = 8;
    a.subject = 4;
    a.title = "The Terror of Alda";
    a.year = 950, a.event = 30, a.origin_event = 12, a.chronicle = 0;
    a.places = {wi::MatterPlace{1, 1, 1, 60, 0, 2, 510, 500, 7, 8, 4}, wi::MatterPlace{2, 2, 2, 0, 10, 1, 100, 100, 0, 0, 0}};
    a.actors = {wi::MatterActor{1, 1, 8, 4, 12, 0, 0, 0, 0, 0, 0, 0, 0}};
    a.events = {wi::MatterEvent{30, 1}};
    a.keys = {wi::MatterKey{1, 21, 2, 3, 2, 0, 0, 0, 0}};
    a.hooks = {{9, 2}};
    wi::MatterEntry b{};
    b.id = 2, b.kind = 10, b.state = 2, b.floor = 0;
    b.score = 560;
    b.subject_type = 7;
    b.subject = 1;
    b.title = "The Hidden Fire of Zul";
    b.year = 600, b.event = 32, b.origin_event = 30, b.chronicle = 0;
    b.places = {wi::MatterPlace{1, 1, 2, 0, 30, 3, 900, 900, 0, 0, 0}};
    b.actors = {wi::MatterActor{1, 1, 7, 1, 32, 0, 0, 0, 0, 0, 0, 0, 0}};
    b.events = {wi::MatterEvent{32, 1}};
    const wi::MatterIndex x = wi::MatterIndex::from_rows({a, b}, {wi::MatterDungeon{7, 1, 1}, wi::MatterDungeon{9, 0, 0}});
    std::vector<std::string> out = detail::lines_of(x);
    out.push_back("of_entity 8:4" + detail::pairs_text(x.of_entity(8, 4)));
    out.push_back("of_entity 7:1" + detail::pairs_text(x.of_entity(7, 1)));
    out.push_back("at_site 60" + detail::pairs_text(x.at_site(60)));
    out.push_back("at_settlement 10" + detail::pairs_text(x.at_settlement(10)));
    out.push_back("at_settlement 30" + detail::pairs_text(x.at_settlement(30)));
    return out;
}
inline std::optional<std::string> section_text(const std::string& path) {
    auto opened = wdb::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto s = wi::great_matter_section(opened.value());
    if (!s.ok()) return std::nullopt;
    return s.value();
}
inline std::pair<std::string, std::string> dossier(const std::string& path) {
    auto opened = wdb::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto s = wi::matter_dossier(opened.value());
    if (!s.ok()) return {"", s.error().message};
    return {s.value(), ""};
}
inline std::string world_report(const std::string& path) {
    auto opened = wdb::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto text = wi::build_report(opened.value());
    REQUIRE(text.ok());
    return text.value();
}

#undef P609B_FIELDS
#undef P609B_COUNTS
#undef P609E_COUNTS

}  // namespace p609bapi
