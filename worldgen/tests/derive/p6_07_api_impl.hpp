#pragma once

// P6-07 integration (docs/specs/p6-07-quest-hooks.md r2): the only file of the P6-07 tests that calls the new library
// API. Compiled only with UNMAPPED_P607_API (p6_07_api.hpp). Every library name is the spec's (8, 10, 11); where the
// spec leaves the spelling open it was marked GUESS and is now adapted to the 0.51.0 API. The db row structs are those of 0.50.0.

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/places.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace p607api {

namespace wdv = worldgen::derive;
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;
using p607_f::d;

inline p607_f::Tuning hooks_tuning(const wd::ContentSet& content) {
    p607_f::Tuning t = p607_f::shipped_tuning();
    for (const wd::KindContent& k : content.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != "hooks") continue;
            for (const p607_f::Field& f : p607_f::fields()) {
                if (const wd::Value* v = def.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
        }
    }
    return t;
}
inline p607_f::Tuning engine_default_tuning() {
    const wdv::HooksTuning r{};
    p607_f::Tuning t;
    for (const auto& f : wdv::hooks_fields()) t[std::string(f.name)] = r.*(f.member);
    return t;
}
inline std::vector<std::string> engine_fields() {
    std::vector<std::string> out;
    for (const auto& f : wdv::hooks_fields()) out.emplace_back(f.name);
    return out;
}
inline std::vector<std::string> engine_catalogue() {
    std::vector<std::string> out;
    // The form is data (8.1), not part of the compiled HookTemplate: read it from the shipped content.
    const std::vector<wdv::HookTemplateData> data = wdv::hook_template_data_from(shipped());
    for (const wdv::HookTemplate& t : wdv::hook_templates()) {
        const std::string form = data.at(static_cast<std::size_t>(t.number - 1)).form;
        std::string ps;
        for (const auto& p : t.params) ps += (ps.empty() ? "" : ",") + std::string(p.key) + ":" + d(p.type);   
        out.push_back("template " + d(t.number) + " " + std::string(t.key) + " class " + d(t.cls) + " form " + form + " target " +
                      d(t.target_type) + " params " + ps);   // the golden's line without " cap N" (the cap is data)
    }
    return out;
}
inline std::vector<std::string> engine_meta_keys() {
    std::vector<std::string> out;
    for (const auto& k : wdv::hooks_meta_keys()) out.emplace_back(k);
    return out;
}
inline std::vector<std::string> data_messages(const std::string& root) { return p604api::data_messages(root); }

namespace detail {
struct Loaded {
    std::optional<wi::HookIndex> index;
    std::string error;
};
inline Loaded load(const std::string& path) {
    auto opened = wdb::WorldReader::open(path);
    if (!opened.ok()) return {std::nullopt, opened.error().message};
    const wdb::WorldReader& r = opened.value();
    auto lh = worldgen::history::load_history(r);
    if (!lh.ok()) return {std::nullopt, lh.error().message};
    auto sites = wi::SiteIndex::load(r, &lh.value());
    if (!sites.ok()) return {std::nullopt, sites.error().message};
    auto roads = wi::RoadIndex::load(r, &lh.value());
    if (!roads.ok()) return {std::nullopt, roads.error().message};
    auto books = wi::SpellbookIndex::load(r, &lh.value(), &sites.value());
    if (!books.ok()) return {std::nullopt, books.error().message};
    auto idx = wi::HookIndex::load(r, &lh.value(), &sites.value(), &roads.value(), &books.value());
    if (!idx.ok()) return {std::nullopt, idx.error().message};
    return {std::move(idx.value()), ""};
}
inline const Loaded& cached(const std::string& path) {
    static std::map<std::string, std::shared_ptr<Loaded>> cache;
    auto& slot = cache[path];
    if (!slot) slot = std::make_shared<Loaded>(load(path));
    return *slot;
}
}  // namespace detail

inline std::string index_problem(const std::string& path) { return detail::cached(path).error; }

// Lines that p607_f::index_summary_from_rows recomputes from the stored rows: every accessor of 11 on every row.
inline std::vector<std::string> index_summary(const std::string& path) {
    const auto& slot = detail::cached(path);
    REQUIRE_MESSAGE(slot.index.has_value(), "HookIndex::load: " << slot.error);
    const wi::HookIndex& h = *slot.index;
    std::vector<std::string> out;
    out.push_back("ran " + d(h.ran() ? 1 : 0) + " " + d(h.chronicles().ran() ? 1 : 0));
    for (const auto& t : h.templates()) out.push_back("template " + d(t.id) + " " + t.key + " " + t.form + " " + d(t.cls) + " " + d(t.target_type) + " " + d(t.cap));
    for (const auto& c : h.chronicles().rows()) {
        const auto* s = h.chronicles().of_subject(c.kind, c.subject);
        out.push_back("chronicle " + d(c.id) + " " + d(c.kind) + " " + d(c.subject) + " " + d(c.state) + " " + d(c.site) + " " + d(c.settlement) +
                      " of_subject " + d(s != nullptr ? s->id : 0));
    }
    for (const auto& e : h.rows()) {
        std::string ps;
        for (const auto& p : e.params) ps += (ps.empty() ? "" : ",") + p.key + ":" + d(p.type) + ":" + d(p.value);
        out.push_back("hook " + d(e.id) + " " + d(e.templ) + " " + d(e.giver_type) + ":" + d(e.giver_id) + " " + d(e.target_type) + ":" +
                      d(e.target_id) + " " + d(e.site) + " " + d(e.year) + " " + d(e.fallback ? 1 : 0) + d(e.floor ? 1 : 0) + " " + ps);
    }
    for (int t = 1; t <= p607_f::TEMPLATE_MAX; ++t) {   // P6-08a [r2]: T26
        std::string ids;
        for (const auto* e : h.of_template(t)) ids += " " + d(e->id);
        out.push_back("of_template " + d(t) + ids);
    }
    return out;
}
inline std::string words() {
    std::string s;
    for (int k = 0; k <= 2; ++k) s += std::string(wi::chronicle_kind_word(k)) + "|";
    for (int k = 0; k <= 4; ++k) s += std::string(wi::chronicle_state_word(k)) + "|";
    for (int k = 0; k <= 3; ++k) s += std::string(wi::hook_class_word(k)) + "|";
    return s;
}
inline std::optional<std::string> section_text(const std::string& path) {
    auto opened = wdb::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto s = wi::quest_hooks_section(opened.value());
    if (!s.ok()) return std::nullopt;
    return s.value();
}

// --- grids ------------------------------------------------------------------------------------------------------------------
namespace grid_detail {
namespace wh = worldgen::history;
// The rows of a grid as the db row structs of the history tables (as the reference's grid_world).
struct Rows {
    std::vector<wdb::RegionRow> regions;
    std::vector<wdb::RaceRow> races;
    std::vector<wdb::GodRow> gods;
    std::vector<wdb::CivilizationRow> civs;
    std::vector<wdb::SettlementRow> settlements;
    std::vector<wdb::FigureRow> figures;
    std::vector<wdb::BookRow> books;
    std::vector<wdb::FactionRow> factions;
    std::vector<wdb::GuildKindRow> guild_kinds;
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
    std::vector<wdb::RelationRow> relations;
    std::vector<wdb::RegionControlRow> control;
    std::vector<wdb::RoadTableRow> roads;
    std::vector<wdb::DungeonTableRow> dungeons;
    std::vector<wdb::DungeonPrizeRow> prizes;
    std::vector<wdb::SpellbookTableRow> copies;
    std::vector<std::pair<std::int64_t, std::int64_t>> resting;   // (figure, rest(f))
};
inline std::optional<std::int64_t> opt(const p607_f::GridRec& r, const char* k) { return r.opt(k); }
inline Rows rows_of(const p607_f::Grid& g) {
    static const std::map<std::string, std::int64_t> kinds = {
        {"claim", 20}, {"war_declared", 21}, {"battle", 22}, {"sacked", 25}, {"claim_settlements", 39}, {"claim_dropped", 41},
        {"monster_appeared", 44}, {"monster_raid", 48}, {"settlement_overrun", 49}, {"monster_slain", 50}, {"people_expelled", 62},
        {"alliance_formed", 63}, {"alliance_betrayed", 67}, {"ally_joined_war", 68}, {"exiled", 82}, {"hero_slain", 89},
        {"tower_founded", 90}, {"book_written", 91}, {"deep_woken", 94}, {"deep_sealed", 95}, {"hold_lost", 96}, {"warren_sealed", 99},
        {"cult_suppressed", 108}, {"artifact_made", 111}, {"artifact_taken", 112}, {"artifact_lost", 113}, {"artifact_hoarded", 114},
        {"artifact_buried", 116}, {"artifact_corrupted", 117}, {"bearer_corrupted", 118}, {"artifact_cast_out", 119},
        {"vassal_submitted", 121}, {"vassal_tribute", 122}, {"vassal_refused", 124}, {"vassal_rebelled", 125}, {"cult_hidden", 129},
        {"cult_uncovered", 131}, {"guild_founded", 132}, {"chapter_opened", 133}, {"guild_driven_out", 134}, {"guild_house_moved", 135},
        {"order_founded", 136}, {"order_fought", 137}, {"order_seat_lost", 138}, {"order_bereft", 139}, {"order_master", 140},
        {"road_built", 142}, {"road_abandoned", 148}, {"civ_founded", 2}, {"settlement_founded", 3}, {"settlement_abandoned", 16},
        {"civ_ended", 18}, {"civ_conquered", 30}, {"came_to_rule", 79}, {"figure_died", 80}, {"succession_disputed", 81}};
    const wh::EventCatalogue& cat = wh::compiled_event_catalogue();
    Rows o;
    for (const p607_f::GridRec& r : g.recs) {
        const auto i = [&](const char* k, std::int64_t dflt = 0) { return r.i(k, dflt); };
        if (r.head == "region") {
            wdb::RegionRow x{};
            x.id = i("id");
            x.seed_x = i("x");
            x.seed_y = i("y");
            o.regions.push_back(x);
        } else if (r.head == "race") {
            wdb::RaceRow x{};
            x.id = i("id");
            x.camp = i("camp");
            o.races.push_back(x);
        } else if (r.head == "god") {
            wdb::GodRow x{};
            x.id = i("id");
            o.gods.push_back(x);
        } else if (r.head == "civ") {
            wdb::CivilizationRow x{};
            x.id = i("id");
            x.race = i("race", 1);
            x.home_region = i("home", 1);
            x.capital = i("capital");
            x.founded_year = i("founded");
            x.founding_event = i("founding_event");
            x.ended_year = opt(r, "ended");
            x.ending_event = i("ending_event");
            o.civs.push_back(x);
        } else if (r.head == "town") {
            wdb::SettlementRow x{};
            x.id = i("id");
            x.x = i("x");
            x.y = i("y");
            x.region = i("region", 1);
            x.owner_civ = i("owner");
            x.ruined_year = opt(r, "ruined");
            x.ruin_event = i("ruin_event");
            o.settlements.push_back(x);
        } else if (r.head == "figure") {
            wdb::FigureRow x{};
            x.id = i("id");
            x.role = i("role");
            x.race = i("race", 1);
            x.civ = i("civ");
            x.start_event = i("start_event");
            x.died = opt(r, "died");
            x.death_event = i("death_event");
            x.status = i("status", 1);
            o.figures.push_back(x);
        } else if (r.head == "book") {
            wdb::BookRow x{};
            x.id = i("id");
            x.author = i("author");
            x.site = i("site");
            x.year = i("year");
            x.event = i("event");
            o.books.push_back(x);
        } else if (r.head == "faction") {
            wdb::FactionRow x{};
            x.id = i("id");
            x.kind = i("kind");
            x.civ = i("civ");
            x.god = i("god");
            x.founder = i("founder");
            x.seat = i("seat");
            x.founded_year = i("founded");
            x.founding_event = i("founding_event");
            x.ended_year = opt(r, "ended");
            x.ending_event = i("ending_event");
            x.ending = i("ending");
            x.status = i("status", 1);
            x.subkind = i("subkind");
            o.factions.push_back(x);
        } else if (r.head == "guildkind") {
            wdb::GuildKindRow x{};
            x.id = i("id");
            x.key = r.get("key").value_or("");
            x.side = i("side");
            o.guild_kinds.push_back(x);
        } else if (r.head == "monster") {
            wdb::MonsterRow x{};
            x.id = i("id");
            x.kind = i("kind", 1);
            x.lair_site = i("lair");
            x.died = opt(r, "died");
            o.monsters.push_back(x);
        } else if (r.head == "mkind") {
            wdb::MonsterKindRow x{};
            x.id = i("id");
            x.key = r.get("key").value_or("m" + d(x.id));
            x.wake = i("wake");
            o.monster_kinds.push_back(x);
        } else if (r.head == "artifact") {
            wdb::ArtifactRow x{};
            x.id = i("id");
            x.kind = i("kind", 1);
            x.civ = i("civ");
            x.god = i("god");
            o.artifacts.push_back(x);
        } else if (r.head == "akind") {
            wdb::ArtifactKindRow x{};
            x.id = i("id");
            x.artifact_class = i("class");
            o.artifact_kinds.push_back(x);
        } else if (r.head == "hold") {
            wdb::ArtifactHoldingRow x{};
            x.artifact = i("artifact");
            x.seq = i("seq");
            x.from_year = i("from");
            x.to_year = opt(r, "to");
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
            x.kind = i("kind");
            x.region = i("region", 1);
            x.x = i("x");
            x.y = i("y");
            x.settlement = i("settlement");
            x.founder_civ = i("founder");
            x.monster = i("monster");
            x.origin_event = i("origin_event");
            x.ended_year = opt(r, "ended");
            x.ending_event = i("ending_event");
            x.ending = i("ending");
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
            wdb::EventRow e{};
            e.id = i("id");
            e.year = i("year");
            e.kind = kinds.at(r.get("kind").value());
            e.region = i("region");
            e.settlement = i("settlement");
            o.events.push_back(e);
            const wh::KindDef* k = cat.find_id(e.kind);
            REQUIRE_MESSAGE(k != nullptr, "grid " << g.name << ": kind " << e.kind);
            std::int64_t seq = 0;
            for (const auto& [key, v] : r.kv) {
                if (key.rfind("r.", 0) == 0) {
                    const wh::RoleDef* role = k->find_role(key.substr(2));
                    REQUIRE_MESSAGE(role != nullptr, "grid " << g.name << ": role " << key);
                    for (std::size_t a = 0, b = 0; a <= v.size(); a = b + 1) {
                        b = v.find(',', a);
                        if (b == std::string::npos) b = v.size();
                        const std::string item = v.substr(a, b - a);
                        const auto colon = item.find(':');
                        wdb::EventParticipantRow p{};
                        p.event = e.id;
                        p.seq = ++seq;
                        p.role = role->seq;
                        p.entity_type = colon != std::string::npos ? std::stoll(item.substr(0, colon)) : static_cast<std::int64_t>(role->type);
                        p.entity_id = std::stoll(colon != std::string::npos ? item.substr(colon + 1) : item);
                        o.parts.push_back(p);
                    }
                } else if (key.rfind("v.", 0) == 0) {
                    wdb::EventValueRow x{};
                    x.event = e.id;
                    x.seq = k->value_seq(key.substr(2));
                    REQUIRE_MESSAGE(x.seq != 0, "grid " << g.name << ": value " << key);
                    x.value = std::stoll(v);
                    o.values.push_back(x);
                } else if (key == "c") {
                    for (std::size_t a = 0, b = 0; a <= v.size(); a = b + 1) {
                        b = v.find(',', a);
                        if (b == std::string::npos) b = v.size();
                        o.causes.push_back({e.id, std::stoll(v.substr(a, b - a))});
                    }
                }
            }
        } else if (r.head == "rel") {
            wdb::RelationRow x{};
            x.a_type = i("at", 3);
            x.a_id = i("a");
            x.b_type = i("bt", 3);
            x.b_id = i("b");
            x.kind = r.get("kind").value();
            x.since = i("since");
            x.until = opt(r, "until");
            x.since_event = i("se");
            x.until_event = i("ue");
            o.relations.push_back(x);
        } else if (r.head == "control") {
            o.control.push_back({i("region"), i("from"), opt(r, "to"), i("civ"), i("event")});
        } else if (r.head == "road") {
            wdb::RoadTableRow x{};
            x.id = i("id");
            x.kind = i("kind", 1);
            x.from_settlement = i("from");
            x.to_settlement = i("to");
            x.built_event = i("built");
            x.ended_year = opt(r, "ended");
            x.ending_event = i("ending_event");
            o.roads.push_back(x);
        } else if (r.head == "dungeon") {
            wdb::DungeonTableRow x{};
            x.site = i("site");
            x.origin = i("origin");
            x.inhabitant_type = i("itype");
            x.inhabitant = i("inh");
            x.goal_type = i("gtype");
            x.goal = i("goal");
            o.dungeons.push_back(x);
        } else if (r.head == "prize") {
            wdb::DungeonPrizeRow x{};
            x.id = i("id");
            x.site = i("site");
            x.kind = i("kind");
            x.ref = i("ref");
            x.worth = i("worth");
            x.source_event = i("event");
            o.prizes.push_back(x);
        } else if (r.head == "copy") {
            wdb::SpellbookTableRow x{};
            x.id = i("id");
            x.book = i("book");
            x.place = i("place", 1);
            x.state = i("state");
            x.site = i("site");
            x.settlement = i("settlement");
            x.event = i("event");
            o.copies.push_back(x);
        } else if (r.head == "rest") {
            o.resting.emplace_back(i("figure"), i("site"));
        } else {
            FAIL("grid " << g.name << ": unknown head " << r.head);
        }
    }
    const auto by_id = [](auto& v) { std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.id < b.id; }); };
    by_id(o.regions), by_id(o.races), by_id(o.gods), by_id(o.civs), by_id(o.settlements), by_id(o.figures), by_id(o.books);
    by_id(o.factions), by_id(o.guild_kinds), by_id(o.monsters), by_id(o.monster_kinds), by_id(o.artifacts), by_id(o.artifact_kinds);
    by_id(o.sites), by_id(o.dsites), by_id(o.events), by_id(o.roads), by_id(o.prizes), by_id(o.copies);
    std::sort(o.parts.begin(), o.parts.end(), [](const auto& a, const auto& b) { return std::pair(a.event, a.seq) < std::pair(b.event, b.seq); });
    std::sort(o.values.begin(), o.values.end(), [](const auto& a, const auto& b) { return std::pair(a.event, a.seq) < std::pair(b.event, b.seq); });
    std::sort(o.causes.begin(), o.causes.end(), [](const auto& a, const auto& b) { return std::pair(a.event, a.cause) < std::pair(b.event, b.cause); });
    std::sort(o.holdings.begin(), o.holdings.end(), [](const auto& a, const auto& b) { return std::pair(a.artifact, a.seq) < std::pair(b.artifact, b.seq); });
    std::sort(o.dungeons.begin(), o.dungeons.end(), [](const auto& a, const auto& b) { return a.site < b.site; });
    std::sort(o.relations.begin(), o.relations.end(), [](const auto& a, const auto& b) {
        return std::tie(a.a_type, a.a_id, a.b_type, a.b_id, a.kind, a.since) < std::tie(b.a_type, b.a_id, b.b_type, b.b_id, b.kind, b.since);
    });
    std::sort(o.control.begin(), o.control.end(), [](const auto& a, const auto& b) { return std::pair(a.region, a.from_year) < std::pair(b.region, b.from_year); });
    std::sort(o.resting.begin(), o.resting.end());
    return o;
}
inline wdv::HooksTuning tuning_of(const p607_f::Tuning& t) {
    wdv::HooksTuning r{};
    for (const auto& f : wdv::hooks_fields()) r.*(f.member) = t.count(std::string(f.name)) != 0U ? t.at(std::string(f.name)) : 0;   // P6-07b 7.2: the five new fields read 0 when a grid or fixture lacks them
    return r;
}
inline wdv::HooksInput input_of(const Rows& o, const p607_f::Grid& g, std::vector<wdv::HookTemplateData>& templ) {
    for (const p607_f::Template& t : p607_f::catalogue()) {
        // P6-08a [r2]: the grids are P6-07's 25 templates; the engine wants all 26, and T26 (computed from creature
        // rows, which a hook grid has none of) gets the grid's cap when it names one, else 1
        const auto cap = g.caps.find(t.number);
        templ.push_back({t.number, "Title " + d(t.number), t.form, cap != g.caps.end() ? cap->second : 1});
    }
    wdv::HooksInput in{};
    in.regions = o.regions;
    in.races = o.races;
    in.gods = o.gods;
    in.civilizations = o.civs;
    in.settlements = o.settlements;
    in.figures = o.figures;
    in.books = o.books;
    in.factions = o.factions;
    in.guild_kinds = o.guild_kinds;
    in.monsters = o.monsters;
    in.monster_kinds = o.monster_kinds;
    in.artifacts = o.artifacts;
    in.artifact_kinds = o.artifact_kinds;
    in.artifact_holdings = o.holdings;
    in.sites = o.sites;
    in.derived_sites = o.dsites;
    in.events = o.events;
    in.event_participants = o.parts;
    in.event_values = o.values;
    in.event_causes = o.causes;
    in.relations = o.relations;
    in.region_control = o.control;
    in.roads = o.roads;
    in.dungeons = o.dungeons;
    in.dungeon_prizes = o.prizes;
    in.spellbooks = o.copies;
    in.resting = o.resting;
    in.templates = templ;
    in.end_year = g.end;
    return in;
}
inline std::string chronicle_line(const wdb::ChronicleRow& c) {
    return "chronicle k" + d(c.id) + " kind " + d(c.kind) + " subject " + d(c.subject) + " years " + d(c.from_year) + "-" + d(c.to_year) +
           " events " + d(c.events) + " state " + d(c.state) + " site " + d(c.site) + " town " + d(c.settlement) + " from " + d(c.from_site) +
           " e" + d(c.event);
}
}  // namespace grid_detail

inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& name) {
    using namespace grid_detail;
    static const std::vector<p607_f::Grid> grids = p607_f::parse_grids();
    const auto it = std::find_if(grids.begin(), grids.end(), [&](const p607_f::Grid& x) { return x.name == name; });
    REQUIRE_MESSAGE(it != grids.end(), "no grid " << name);
    const Rows o = rows_of(*it);
    std::vector<wdv::HookTemplateData> templ;
    const wdv::HooksInput in = input_of(o, *it, templ);
    const wdv::HooksTuning t = tuning_of(it->tuning);
    const auto ch = wdv::derive_chronicles(in, t);
    const auto hk = wdv::derive_hooks(in, ch, t);
    std::vector<std::string> out;
    for (const auto& c : ch.rows) out.push_back(chronicle_line(c));
    std::map<std::int64_t, std::string> ps;
    for (const auto& p : hk.params) ps[p.hook] += (ps[p.hook].empty() ? "" : ",") + d(p.value);
    for (const auto& h : hk.rows) {
        out.push_back("hook t" + d(h.templ) + " g" + d(h.giver_type) + ":" + d(h.giver_id) + " t" + d(h.target_type) + ":" + d(h.target_id) +
                      " site " + d(h.site) + " town " + d(h.settlement) + " cell " + d(h.region) + "," + d(h.x) + "," + d(h.y) + " y" + d(h.year) +
                      " e" + d(h.event) + " fb" + d(h.fallback) + " fl" + d(h.floor) + " p " + (ps[h.id].empty() ? "-" : ps[h.id]));
    }
    out.push_back("counts capped " + d(hk.capped) + " fallback " + d(hk.fallback) + " floor_added " + d(hk.floor_added) + " floor_short " +
                  d(hk.floor_short) + " skipped " + d(hk.skipped) + " variety_short " + d(hk.variety_short) + " no_place " + d(ch.no_place) +
                  " survived " + d(ch.survived));
    return out;
}
inline std::optional<std::vector<std::string>> engine_fate_lines() {
    using namespace grid_detail;
    static const std::vector<p607_f::Grid> grids = p607_f::parse_grids();
    const auto it = std::find_if(grids.begin(), grids.end(), [](const p607_f::Grid& x) { return x.name == "fate"; });
    REQUIRE(it != grids.end());
    const Rows o = rows_of(*it);
    wdv::PlaceWorld w{o.settlements, o.civs, o.events, o.parts, o.sites, o.dsites};
    wdv::check_place_world(w);
    std::vector<std::string> out;
    for (const auto& u : o.settlements) {
        for (const int plunder : {1, 0}) {
            wdv::FateOptions fo{};
            fo.plunder = plunder == 1;
            const wdv::PlaceFate f = wdv::settlement_fate(w, u.id, 1, fo);
            out.push_back("fate u" + d(u.id) + " plunder " + d(plunder) + " rule S" + d(f.rule) + " state " + d(f.state) + " site " +
                          d(f.site) + " town " + d(f.settlement) + " from " + d(f.from_site) + " e" + d(f.event) + " lost " + d(f.lost ? 1 : 0));
        }
        out.push_back("ruin_site_of u" + d(u.id) + " " + d(wdv::ruin_site_of(w, u.id)));
    }
    return out;
}
inline std::string engine_place_message(const std::string& table) {
    using namespace grid_detail;
    static const std::vector<p607_f::Grid> grids = p607_f::parse_grids();
    const auto it = std::find_if(grids.begin(), grids.end(), [](const p607_f::Grid& x) { return x.name == "fate"; });
    REQUIRE(it != grids.end());
    Rows o = rows_of(*it);
    const auto swap_front = [](auto& v) {
        REQUIRE(v.size() >= 2U);
        std::swap(v[0], v[1]);
    };
    if (table == "settlement") swap_front(o.settlements);
    if (table == "civilization") swap_front(o.civs);
    if (table == "event") swap_front(o.events);
    if (table == "event_participant") swap_front(o.parts);
    if (table == "site") {
        o.sites.push_back(wdb::SiteRow{});
        o.sites.back().id = 900;
        o.sites.push_back(wdb::SiteRow{});
        o.sites.back().id = 899;
    }
    if (table == "derived_site") swap_front(o.dsites);
    const wdv::PlaceWorld w{o.settlements, o.civs, o.events, o.parts, o.sites, o.dsites};
    try {
        wdv::check_place_world(w);
    } catch (const worldgen::FatalError& e) {
        return e.what();
    }
    return "";
}

}  // namespace p607api
