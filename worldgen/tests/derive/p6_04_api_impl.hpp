#pragma once

// P6-04 integration (docs/specs/p6-04-sites-dungeon-records.md r2): the only file of the P6-04 tests that calls the new
// library API. Compiled only with UNMAPPED_P604_API (p6_04_api.hpp). Written before the implementation: every library
// name below is a GUESS from the spec's 12.5, 13 and 16 and must be mapped to the real API by the lead's integrator
// (adapt this file only). Keep the per-file-state cache of the index (P6-03: a reload per query cost a CI timeout).

#include <algorithm>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/derive/sites.hpp"          // GUESS: SitesTuning, layout_seed, place_site, battle_anchor, resting_place, dungeon_of
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/markers.hpp"       // draw_site_markers, MarkerOptions::{battlefields, tombs}
#include "worldgen/inspect/site_index.hpp"    // spec 13

namespace p604api {

namespace ws = worldgen::derive;
namespace wi = worldgen::inspect;

inline p604_f::Tuning from_tuning(const ws::SitesTuning& r) {   // GUESS: field names as 10
    return {{"field_min_cells", r.field_min_cells}, {"field_max_cells", r.field_max_cells}, {"pass_field_cells", r.pass_field_cells},
            {"road_permille", r.road_permille}, {"barrow_min_dead", r.barrow_min_dead}, {"barrow_max_cells", r.barrow_max_cells},
            {"tomb_min_cells", r.tomb_min_cells}, {"tomb_max_cells", r.tomb_max_cells}, {"caster_tomb_max_cells", r.caster_tomb_max_cells},
            {"grave_max_cells", r.grave_max_cells}, {"settlement_gap_cells", r.settlement_gap_cells}, {"fallback_factor", r.fallback_factor}};
}
inline ws::SitesTuning to_tuning(const p604_f::Tuning& t) {
    ws::SitesTuning r;
    r.field_min_cells = t.at("field_min_cells");
    r.field_max_cells = t.at("field_max_cells");
    r.pass_field_cells = t.at("pass_field_cells");
    r.road_permille = t.at("road_permille");
    r.barrow_min_dead = t.at("barrow_min_dead");
    r.barrow_max_cells = t.at("barrow_max_cells");
    r.tomb_min_cells = t.at("tomb_min_cells");
    r.tomb_max_cells = t.at("tomb_max_cells");
    r.caster_tomb_max_cells = t.at("caster_tomb_max_cells");
    r.grave_max_cells = t.at("grave_max_cells");
    r.settlement_gap_cells = t.at("settlement_gap_cells");
    r.fallback_factor = t.at("fallback_factor");
    return r;
}
inline p604_f::Tuning engine_default_tuning() { return from_tuning(ws::SitesTuning{}); }

inline p604_f::Tuning sites_tuning(const wd::ContentSet& content) {
    p604_f::Tuning t = p604_f::shipped_tuning();
    for (const wd::KindContent& k : content.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != "sites") continue;
            for (const p604_f::Field& f : p604_f::fields()) {
                if (const wd::Value* v = def.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
        }
    }
    return t;
}

inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;   // `sites_rings` is a named check of the kind's schema, so the loader reports it (GUESS)
}

inline I64 engine_layout_seed(std::uint64_t seed, I64 id) { return ws::layout_seed(seed, id); }

// GUESS: the library's in-memory inputs of the stage (ws::SitesInputs) built from the port's World, and a whole-stage
// pure function ws::derive_sites(inputs, tuning) giving rows, levels, fallbacks, layout, dungeons, links and rest. If the
// library has only the piecewise functions of 12.5, assemble the same result here from place_site, battle_anchor,
// resting_place and dungeon_of in the order of 5.2.
inline ws::SitesInputs to_inputs(const p604_f::World& w);
inline p604_f::Derived engine_derive(const p604_f::World& w, const p604_f::Tuning& t) {
    p604_f::Derived out;
    try {
        const ws::SitesResult r = ws::derive_sites(to_inputs(w), to_tuning(t));
        for (const auto& x : r.derived) out.rows.push_back({x.id, x.kind, x.region, x.x, x.y, x.settlement, x.founder_civ, x.origin_year, x.origin_event});
        for (const auto& x : r.layout) out.layout.push_back({x.site, x.layout_seed});
        for (const auto& x : r.dungeons) out.dungeons.push_back({x.site, x.origin, x.inhabitant_type, x.inhabitant, x.goal_type, x.goal, x.levels});
        for (const auto& x : r.links) out.links.push_back({x.event, x.site, x.link});
        for (std::size_t k = 0; k < r.derived.size(); ++k) out.level[r.derived[k].id] = r.levels[k];
        out.fallbacks = r.fallbacks;
        for (const auto& [f, s] : r.rest) out.rest[f] = s;
    } catch (const worldgen::FatalError& e) {
        out = p604_f::Derived{};
        out.fatal = e.what();
    }
    return out;
}
inline std::optional<p604_f::Placed> engine_place(const p604_f::World& w, const p604_f::Tuning& t, const p604_f::Search& s, std::string& fatal) {
    try {
        const p604_f::Masks m(w, t);
        ws::PlaceArgs a;   // GUESS
        a.kind = static_cast<int>(s.kind);
        a.key = s.key;
        a.region = s.R;
        a.anchor = static_cast<std::int32_t>(s.A);
        a.rmin = s.rmin;
        a.rmax = s.rmax;
        a.walk = s.walk;
        a.beach = s.extra == "beach";
        a.weight = s.f == "road" ? ws::Weight::road : s.f == "rise" ? ws::Weight::rise : ws::Weight::flat;
        a.year = s.year;
        const auto r = ws::place_site(to_inputs(w), m.taken, m.near, a, to_tuning(t));
        return p604_f::Placed{r.cell, r.level};
    } catch (const worldgen::FatalError& e) {
        fatal = e.what();
        return std::nullopt;
    }
}

// --- SiteIndex on a world file, loaded once per file state --------------------------------------------------------
struct Loaded {
    std::optional<wi::SiteIndex> index;
    std::string error;
};
inline Loaded load_index(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return {std::nullopt, opened.error().message};
    const worldgen::db::WorldReader& r = opened.value();
    std::optional<worldgen::history::LoadedHistory> h;
    if (auto lh = worldgen::history::load_history(r); lh.ok()) h = std::move(lh.value());
    auto idx = wi::SiteIndex::load(r, h ? &*h : nullptr);
    if (!idx.ok()) return {std::nullopt, idx.error().message};
    return {std::move(idx.value()), ""};
}
inline const Loaded& cached_index(const std::string& path) {
    struct Entry {
        std::string path;
        std::uintmax_t size = 0;
        std::filesystem::file_time_type time{};
        Loaded loaded;
    };
    static Entry entry;
    const auto size = std::filesystem::file_size(path);
    const auto time = std::filesystem::last_write_time(path);
    if (entry.path != path || entry.size != size || entry.time != time || (!entry.loaded.index && entry.loaded.error.empty())) {
        entry = Entry{path, size, time, load_index(path)};
    }
    return entry.loaded;
}
inline std::string index_problem(const std::string& path) { return load_index(path).error; }
inline const wi::SiteIndex& idx(const std::string& path) {
    const Loaded& l = cached_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), "SiteIndex::load: " << l.error);
    return *l.index;
}
inline std::vector<IndexRow> index_rows(const std::string& path) {
    std::vector<IndexRow> out;
    for (const wi::SiteRow& r : idx(path).rows()) {
        out.push_back({r.id, r.name, r.kind, r.region, r.x, r.y, r.settlement, r.founder_civ, r.monster, r.origin_year, r.origin_event, r.ended_year,
                       r.ending_event, r.ending, r.layout_seed});
    }
    return out;
}
inline bool index_has_layouts(const std::string& path) { return idx(path).has_layouts(); }
inline std::vector<I64> index_derived(const std::string& path, I64 year) { return idx(path).derived(year); }
inline std::vector<I64> index_at_cell(const std::string& path, std::int32_t cell) { return idx(path).at_cell(cell); }
inline std::optional<p604_f::GRow> index_dungeon(const std::string& path, I64 site) {
    const wi::DungeonRow* r = idx(path).dungeon(site);
    if (r == nullptr) return std::nullopt;
    return p604_f::GRow{r->site, r->origin, r->inhabitant_type, r->inhabitant, r->goal_type, r->goal, r->levels};
}
inline std::vector<p604_f::ERow> to_rows(const std::vector<wi::EventSiteRow>& v) {
    std::vector<p604_f::ERow> out;
    for (const auto& r : v) out.push_back({r.event, r.site, r.link});
    return out;
}
inline std::vector<p604_f::ERow> index_of_event(const std::string& path, I64 event) { return to_rows(idx(path).of_event(event)); }
inline std::vector<p604_f::ERow> index_of_site(const std::string& path, I64 site) { return to_rows(idx(path).of_site(site)); }
inline I64 index_battlefield_of(const std::string& path, I64 battle) { return idx(path).battlefield_of(battle); }
inline I64 index_resting_place(const std::string& path, I64 figure) { return idx(path).resting_place(figure); }

inline bool engine_draw(std::vector<std::uint8_t>& rgb, const std::string& path, std::uint32_t scale, I64 year, bool battlefields, bool tombs) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const auto n = opened.value().map_size();
    wi::MarkerOptions o;
    o.battlefields = battlefields;
    o.tombs = tombs;
    try {
        wi::draw_site_markers(rgb, n, n, scale, idx(path), year, o);
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}
inline bool engine_draw_rows(std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                             const std::vector<p604_f::CanvasRow>& rows, I64 year, bool battlefields, bool tombs) {
    std::vector<wi::SiteRow> sr;
    for (const auto& r : rows) {
        wi::SiteRow x{};
        x.id = r.id;
        x.kind = static_cast<int>(r.kind);
        x.x = r.x;
        x.y = r.y;
        x.origin_year = r.origin_year;
        sr.push_back(x);
    }
    const wi::SiteIndex index = wi::SiteIndex::from_rows(std::move(sr), {}, {}, static_cast<std::int32_t>(width));
    wi::MarkerOptions o;
    o.battlefields = battlefields;
    o.tombs = tombs;
    try {
        wi::draw_site_markers(rgb, width, height, scale, index, year, o);
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}
inline std::string word_site_kind(int kind) { return std::string(wi::site_kind_word(kind)); }
inline std::string word_origin(int origin) { return std::string(wi::dungeon_origin_word(origin)); }
inline std::string word_inhabitant(int type) { return std::string(wi::inhabitant_word(type)); }
inline std::string word_goal(int type) { return std::string(wi::goal_word(type)); }

// GUESS: the library's inputs from the port's World (layers, regions, passes, events with roles, values and causes,
// settlements, sites, figures, monsters, wake, holdings, books, factions, roads with decoded cells).
inline ws::SitesInputs to_inputs(const p604_f::World& w) {
    ws::SitesInputs in;
    static_cast<void>(w);
    FAIL("p6_04_api_impl.hpp: to_inputs is to be written at integration against the library's inputs");
    return in;
}

}  // namespace p604api
