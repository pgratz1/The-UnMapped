#pragma once

// P6-08a (r2): the bindings of p6_08a_api.hpp's seams to the engineer's API. Included only when UNMAPPED_P608A_API is
// defined. Every library name below comes from the spec (sections 11, 14, 15, 17) and is a guess until integration;
// each is marked GUESS. Adapt this file only.

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "worldgen/derive/creatures.hpp"            // bound: CreaturesTuning, creatures_tuning_from(_meta) (11.3)
#include "worldgen/derive/moods.hpp"                // bound: MoodsTuning, moods_tuning_from(_meta) (11.2)
#include "worldgen/history/timeline.hpp"            // load_history
#include "worldgen/inspect/creature_index.hpp"      // bound: CreatureIndex, words, creature_why_text (14.2)
#include "worldgen/inspect/land_mark_index.hpp"
#include "worldgen/inspect/land_mood_index.hpp"     // bound: LandMoodIndex, mood_covers, words (14.1)
#include "worldgen/inspect/plan_index.hpp"
#include "worldgen/inspect/report.hpp"
#include "worldgen/inspect/rock_index.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace p608aapi {

namespace wv = worldgen::derive;    // bound: the namespace of MoodsTuning and CreaturesTuning
namespace wi = worldgen::inspect;

// bound: the field names of MoodsTuning and CreaturesTuning are those of 11.2 and 11.3.
inline std::map<std::string, I64> from_moods(const wv::MoodsTuning& t) {
    return {{"blight_core_permille_1", t.blight_core_permille_1}, {"blight_core_permille_2", t.blight_core_permille_2},
            {"blight_core_permille_3", t.blight_core_permille_3}, {"relic_rest_radius", t.relic_rest_radius},
            {"restless_radius", t.restless_radius}, {"fae_wood_years", t.fae_wood_years}, {"fae_wood_cells", t.fae_wood_cells},
            {"fae_town_years", t.fae_town_years}, {"fae_town_base", t.fae_town_base}, {"fae_town_unit", t.fae_town_unit},
            {"fae_town_max", t.fae_town_max}, {"fae_refuge", t.fae_refuge}, {"tower_radius", t.tower_radius},
            {"relic_fair_radius", t.relic_fair_radius}, {"focus_cells", t.focus_cells}, {"focus_max", t.focus_max},
            {"focus_gap_cells", t.focus_gap_cells}, {"focus_radius", t.focus_radius}, {"grove_timber_min", t.grove_timber_min},
            {"ring_rise_mm", t.ring_rise_mm}, {"shrine_radius", t.shrine_radius}, {"temple_years", t.temple_years},
            {"temple_base", t.temple_base}, {"temple_unit", t.temple_unit}, {"temple_max", t.temple_max}, {"bless_radius", t.bless_radius},
#if defined(UNMAPPED_P608A_R2)
            // [r2] 11.2
            {"dark_temple_years", t.dark_temple_years}, {"profane_radius", t.profane_radius}, {"curse_radius", t.curse_radius},
            {"court_radius", t.court_radius}, {"corrupt_floor", t.corrupt_floor},
#endif
    };
}
inline std::map<std::string, I64> from_creatures(const wv::CreaturesTuning& t) {
    return {{"patch_cells", t.patch_cells}, {"town_clear_cells", t.town_clear_cells}, {"kind_gap_cells", t.kind_gap_cells},
            {"fill_battlefield", t.fill_battlefield}, {"fill_barrow", t.fill_barrow}, {"fill_tomb", t.fill_tomb},
            {"fill_fortress", t.fill_fortress}, {"fill_mine", t.fill_mine}, {"fill_lair", t.fill_lair}, {"fill_den", t.fill_den},
            {"fill_temple", t.fill_temple}, {"fill_shrine", t.fill_shrine}, {"fill_sanctum", t.fill_sanctum}, {"fill_tower", t.fill_tower},
            {"fill_crossing", t.fill_crossing}, {"fill_wild", t.fill_wild}, {"successor_permille", t.successor_permille},
            {"prize_fit_permille", t.prize_fit_permille}, {"new_kind_permille", t.new_kind_permille}, {"river_class_min", t.river_class_min},
            {"lake_cells_min", t.lake_cells_min}, {"bridge_river_class", t.bridge_river_class}, {"floor_places", t.floor_places},
            {"floor_kinds", t.floor_kinds}, {"floor_gentle", t.floor_gentle},
#if defined(UNMAPPED_P608A_R2)
            // [r2] 11.3
            {"fill_heart_corrupted", t.fill_heart_corrupted}, {"fill_heart_enchanted", t.fill_heart_enchanted},
            {"fill_heart_hallowed", t.fill_heart_hallowed}, {"friendly_min", t.friendly_min}, {"friendly_max", t.friendly_max},
#endif
    };
}
inline std::map<std::string, I64> moods_tuning(const wd::ContentSet& content) { return from_moods(wv::moods_tuning_from(content)); }          // bound
inline std::map<std::string, I64> creatures_tuning(const wd::ContentSet& content) { return from_creatures(wv::creatures_tuning_from(content)); }  // bound
inline std::map<std::string, I64> default_moods() { return from_moods(wv::MoodsTuning{}); }
inline std::map<std::string, I64> default_creatures() { return from_creatures(wv::CreaturesTuning{}); }
inline std::optional<std::map<std::string, I64>> meta_moods(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return std::nullopt;
    const worldgen::db::WorldReader& w = opened.value();
    const auto t = wv::moods_meta_from([&w](const std::string& key) { return w.meta(key); });   // bound: as marks_tuning_from_meta
    if (t.bad_key) return std::nullopt;
    return from_moods(t.tuning);
}
inline std::optional<std::map<std::string, I64>> meta_creatures(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return std::nullopt;
    const worldgen::db::WorldReader& w = opened.value();
    const auto t = wv::creatures_meta_from([&w](const std::string& key) { return w.meta(key); });   // bound
    if (t.bad_key) return std::nullopt;
    return from_creatures(t.tuning);
}
inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;
}

// --- The indexes, loaded once per file state (as P6-05's adapter) -----------------------------------------------------------
using History = std::decay_t<decltype(worldgen::history::load_history(std::declval<const worldgen::db::WorldReader&>()).value())>;
struct Loaded {
    std::string error;
    std::shared_ptr<History> history;          // [r2] kept for the why text's names (14.3)
    std::optional<wi::LandMoodIndex> moods;
    std::optional<wi::CreatureIndex> creatures;
    std::optional<wi::SiteIndex> sites;
    std::optional<wi::RoadIndex> roads;
};
inline Loaded load_index(const std::string& path) {
    Loaded out;
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) {
        out.error = opened.error().message;
        return out;
    }
    const worldgen::db::WorldReader& r = opened.value();
    auto hl = worldgen::history::load_history(r);
    REQUIRE(hl.ok());
    out.history = std::make_shared<History>(std::move(hl.value()));
    struct {
        History& v;
        History& value() { return v; }
    } h{*out.history};
    auto sites = wi::SiteIndex::load(r, &h.value());           // bound: as the P6-05 adapter
    REQUIRE(sites.ok());
    auto marks = wi::LandMarkIndex::load(r, &h.value(), &sites.value());
    REQUIRE(marks.ok());
    auto moods = wi::LandMoodIndex::load(r, &h.value(), &sites.value(), &marks.value());
    if (!moods.ok()) {
        out.error = moods.error().message;
        return out;
    }
    auto roads = wi::RoadIndex::load(r, &h.value());                        // bound: the loader signatures of RoadIndex, RockIndex, PlanIndex
    auto rock = wi::RockIndex::load(r);
    auto plans = wi::PlanIndex::load(r, &h.value());
    REQUIRE(roads.ok());
    REQUIRE(rock.ok());
    REQUIRE(plans.ok());
    auto creatures = wi::CreatureIndex::load(r, &h.value(), &sites.value(), &moods.value(), &roads.value(), &rock.value(), &plans.value());
    if (!creatures.ok()) {
        out.error = creatures.error().message;
        return out;
    }
    out.moods = std::move(moods.value());
    out.creatures = std::move(creatures.value());
    out.sites = std::move(sites.value());
    out.roads = std::move(roads.value());
    return out;
}
inline const Loaded& cached(const std::string& path) {
    static std::map<std::string, std::pair<std::filesystem::file_time_type, Loaded>> cache;
    const auto stamp = std::filesystem::last_write_time(path);
    auto it = cache.find(path);
    if (it == cache.end() || it->second.first != stamp) it = cache.insert_or_assign(path, std::make_pair(stamp, load_index(path))).first;
    return it->second.second;
}
inline std::string index_problem(const std::string& path) { return load_index(path).error; }
inline const wi::LandMoodIndex& moods_of(const std::string& path) {
    const Loaded& l = cached(path);
    REQUIRE_MESSAGE(l.moods.has_value(), l.error);
    return *l.moods;
}
inline const wi::CreatureIndex& creatures_of(const std::string& path) {
    const Loaded& l = cached(path);
    REQUIRE_MESSAGE(l.creatures.has_value(), l.error);
    return *l.creatures;
}
inline std::vector<I64> ids(const std::vector<std::int64_t>& v) { return std::vector<I64>(v.begin(), v.end()); }
inline p608a_f::MoodRow to_port(const wi::LandMoodRow& r) {
    p608a_f::MoodRow m;
    m.id = r.id;
    m.mood = r.mood;
    m.source = r.source;
    m.parent = r.parent;
    m.region = r.region;
    m.x = r.x;
    m.y = r.y;
    m.radius = r.radius;
    m.core = r.core;
    m.ground = r.ground;
    m.from_year = r.from_year;
    m.to_year = r.to_year;
    m.event = r.event;
    m.cause = r.cause;
    m.strength = r.strength;
    return m;
}
inline wi::LandMoodRow to_engine(const p608a_f::MoodRow& m) {
    wi::LandMoodRow r{};
    r.id = m.id;
    r.mood = m.mood;
    r.source = m.source;
    r.parent = m.parent;
    r.region = m.region;
    r.x = static_cast<std::int32_t>(m.x);
    r.y = static_cast<std::int32_t>(m.y);
    r.radius = static_cast<std::int32_t>(m.radius);
    r.core = static_cast<std::int32_t>(m.core);
    r.ground = m.ground;
    r.from_year = m.from_year;
    r.to_year = m.to_year;
    r.event = m.event;
    r.cause = m.cause;
    r.strength = m.strength;
    return r;
}
inline std::vector<p608a_f::MoodRow> index_moods(const std::string& path) {
    std::vector<p608a_f::MoodRow> out;
    for (const wi::LandMoodRow& r : moods_of(path).rows()) out.push_back(to_port(r));
    return out;
}
inline std::vector<I64> index_mood_at(const std::string& path, std::int32_t x, std::int32_t y, I64 year) { return ids(moods_of(path).at_cell(x, y, year)); }
inline std::vector<I64> index_foci(const std::string& path) { return ids(moods_of(path).foci()); }
inline std::vector<I64> index_of_cause(const std::string& path, int source, I64 cause) { return ids(moods_of(path).of_cause(source, cause)); }
inline std::vector<Place> index_places(const std::string& path) {
    std::vector<Place> out;
    for (const wi::CreaturePlaceRow& p : creatures_of(path).places())
        out.push_back({p.id, p.kind, p.role, p.anchor, p.rule, p.site, p.ref, p.region, p.x, p.y, p.count, p.event, p.mood, p.floor});
    return out;
}
inline I64 index_of_site(const std::string& path, I64 site) {
    const wi::CreaturePlaceRow* p = creatures_of(path).of_site(site);
    return p == nullptr ? 0 : p->id;
}
inline std::pair<int, I64> index_occupant(const std::string& path, I64 site) {
    const wi::Occupant o = creatures_of(path).occupant_of(site);
    return {o.type, o.id};
}
inline std::string index_why(const std::string& path, I64 place) {
    const Loaded& l = cached(path);
    REQUIRE(l.creatures.has_value());
    const wi::CreaturePlaceRow* p = l.creatures->place(place);
    REQUIRE(p != nullptr);
#if defined(UNMAPPED_P608A_R2)
    // GUESS [r2] 14.3: the why text names regions, settlements, artifacts and roads, so it also reads the road index
    // and the history.
    return wi::creature_why_text(*l.creatures, *l.sites, *l.moods, *l.roads, *l.history, *p);
#else
    return wi::creature_why_text(*l.creatures, *l.sites, *l.moods, *p);   // r1
#endif
}
inline std::map<std::string, I64> index_kind_quest(const std::string& path) {
    std::map<std::string, I64> out;
#if defined(UNMAPPED_P608A_R2)
    for (const wi::CreatureKindRow& k : creatures_of(path).kinds()) out[k.key] = k.quest;   // GUESS [r2]: CreatureKindRow::quest
#else
    (void)path;   // r1 has no quest: the [r2] cases fail until integration
#endif
    return out;
}
// 17.1 [r2]: `report --creatures` (bound: wi::creatures_listing).
inline std::vector<std::string> creatures_lines(const std::string& path) {
    std::vector<std::string> out;
#if defined(UNMAPPED_P608A_R2)
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto text = wi::creatures_listing(opened.value());   // bound: creatures_listing (17.1)
    REQUIRE(text.ok());
    std::istringstream in(text.value());
    for (std::string l; std::getline(in, l);) out.push_back(l);
#else
    (void)path;
#endif
    return out;
}
inline std::vector<std::string> index_kind_keys(const std::string& path) {
    std::vector<std::string> out;
    for (const wi::CreatureKindRow& k : creatures_of(path).kinds()) out.push_back(k.key);
    return out;
}
inline bool engine_covers(const p608a_f::MoodRow& m, std::int32_t x, std::int32_t y, const std::vector<I64>& region, const std::vector<I64>& biome,
                          const std::vector<I64>& woodland, std::int32_t n) {
    // Element by element with a cast: MSVC refuses the implicit int64 narrowing of the iterator-pair constructor (C4244).
    std::vector<std::uint16_t> r;
    r.reserve(region.size());
    for (const I64 v : region) r.push_back(static_cast<std::uint16_t>(v));
    // The engine reads woodland as a table by biome code (mood_woodland_table), the port per cell: build the table
    // from the cells (the test's grids give every woodland cell its own biome code).
    std::vector<std::uint8_t> b, w(256, 0);
    b.reserve(biome.size());
    for (const I64 v : biome) b.push_back(static_cast<std::uint8_t>(v));
    for (std::size_t i = 0; i < woodland.size() && i < biome.size(); ++i) {
        if (woodland[i] != 0) w[static_cast<std::size_t>(biome[i]) & 255U] = 1;
    }
    return wi::mood_covers(to_engine(m), x, y, std::span<const std::uint16_t>(r), std::span<const std::uint8_t>(b), std::span<const std::uint8_t>(w), n);
}
inline bool engine_core_covers(const p608a_f::MoodRow& m, std::int32_t x, std::int32_t y) { return wi::mood_core_covers(to_engine(m), x, y); }
inline std::string word_mood(int v) { return std::string(wi::mood_word(v)); }
inline std::string word_source(int v) { return std::string(wi::mood_source_word(v)); }
inline std::string word_nature(int v) { return std::string(wi::creature_nature_word(v)); }
inline std::string word_temper(int v) { return std::string(wi::creature_temper_word(v)); }
inline std::string word_anchor(int v) { return std::string(wi::creature_anchor_word(v)); }
inline std::string word_role(int v) { return std::string(wi::creature_role_word(v)); }

// 17: the lines from `[moods]` to the end of `[creatures]` (or of `[moods]` when creatures did not run).
inline std::vector<std::string> report_block(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto text = wi::build_report(opened.value());
    REQUIRE(text.ok());
    std::istringstream in(text.value());
    std::vector<std::string> out;
    bool on = false;
    for (std::string l; std::getline(in, l);) {
        if (l == "[moods]" || l == "[creatures]") on = true;
        else if (!l.empty() && l[0] == '[') on = false;
        if (on) out.push_back(l);
    }
    return out;
}

}  // namespace p608aapi
