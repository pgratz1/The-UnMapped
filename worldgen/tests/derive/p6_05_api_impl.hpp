#pragma once

// P6-05 integration (docs/specs/p6-05-land-marks.md r1): the only file of the P6-05 tests that names the engineer's
// headers and functions. Compiled only with UNMAPPED_P605_API (p6_05_api.hpp). Every library name below is taken from
// the spec (9.4, 10, 14, 15) and marked GUESS where the spec does not give the exact signature; adapt this file only.
// Keep the per-file-state cache of the index (P6-03: a reload per query cost a CI timeout).

#include <algorithm>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/derive/marks.hpp"               // MarksTuning, mark_radius, isqrt_u64, marks_tuning_from(_meta) (9.4)
#include "worldgen/history/timeline.hpp"           // load_history
#include "worldgen/inspect/land_mark_index.hpp"    // LandMarkIndex, LandMarkRow, mark_covers, land_mark_word (10)
#include "worldgen/inspect/markers.hpp"            // MarkerOptions, draw_site_markers, draw_land_marks, site_groups
#include "worldgen/inspect/site_index.hpp"

namespace p605api {

namespace wm = worldgen::derive;
namespace wi = worldgen::inspect;

inline p605_f::Tuning from_tuning(const wm::MarksTuning& r) {   // P6-06a 3.2: with the raid group (35 fields)
    return {{"battle_base", r.battle_base},       {"battle_unit", r.battle_unit},       {"battle_max", r.battle_max},
            {"plague_base", r.plague_base},       {"plague_unit", r.plague_unit},       {"plague_max", r.plague_max},
            {"famine_base", r.famine_base},       {"famine_unit", r.famine_unit},       {"famine_max", r.famine_max},
            {"sack_base", r.sack_base},           {"sack_unit", r.sack_unit},           {"sack_max", r.sack_max},
            {"ruin_base", r.ruin_base},           {"ruin_unit", r.ruin_unit},           {"ruin_max", r.ruin_max},
            {"raid_min_dead", r.raid_min_dead},   {"raid_base", r.raid_base},           {"raid_unit", r.raid_unit},
            {"raid_max", r.raid_max},             {"ravage_base", r.ravage_base},       {"ravage_unit", r.ravage_unit},
            {"ravage_max", r.ravage_max},         {"refuge_base", r.refuge_base},       {"refuge_unit", r.refuge_unit},
            {"refuge_max", r.refuge_max},         {"blight_radius_1", r.blight_radius_1}, {"blight_radius_2", r.blight_radius_2},
            {"blight_radius_3", r.blight_radius_3}, {"dark_base", r.dark_base},         {"dark_unit", r.dark_unit},
            {"dark_max", r.dark_max},             {"horror_base", r.horror_base},       {"horror_unit", r.horror_unit},
            {"horror_max", r.horror_max},         {"relic_radius", r.relic_radius}};
}
inline p605_f::Tuning engine_default_tuning() { return from_tuning(wm::MarksTuning{}); }
inline p605_f::Tuning marks_tuning(const wd::ContentSet& content) { return from_tuning(wm::marks_tuning_from(content)); }
inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;
}
inline I64 engine_isqrt(I64 n) { return static_cast<I64>(wm::isqrt_i64(n)); }
inline I64 engine_mark_radius(I64 base, I64 unit, I64 mx, I64 s) { return static_cast<I64>(wm::mark_radius(base, unit, mx, s)); }
inline std::optional<p605_f::Tuning> engine_meta_tuning(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return std::nullopt;
    const worldgen::db::WorldReader& w = opened.value();
    const auto t = wm::marks_tuning_from_meta([&w](const std::string& key) { return w.meta(key); });
    if (t.bad_key) return std::nullopt;
    return from_tuning(t.tuning);
}
inline I64 engine_constant(const std::string& name) {
    if (name == "MARK_RADIUS_MAX") return wm::MARK_RADIUS_MAX;
    if (name == "SITE_GROUP_RADIUS") return wi::SITE_GROUP_RADIUS;
    if (name == "SITE_GROUP_MIN") return wi::SITE_GROUP_MIN;
    if (name == "BURIAL_CLEAR") return wi::burial_clear();
    if (name == "OLD_RUIN_YEARS") return wi::OLD_RUIN_YEARS;
    return -1;
}

// --- LandMarkIndex on a world file, loaded once per file state ----------------------------------------------------------
struct Loaded {
    std::optional<wi::LandMarkIndex> index;
    std::string error;
};
inline Loaded load_index(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return {std::nullopt, opened.error().message};
    const worldgen::db::WorldReader& r = opened.value();
    std::optional<worldgen::history::LoadedHistory> h;
    if (auto lh = worldgen::history::load_history(r); lh.ok()) h = std::move(lh.value());
    std::optional<wi::SiteIndex> s;
    if (auto si = wi::SiteIndex::load(r, h ? &*h : nullptr); si.ok()) s = std::move(si.value());
    auto idx = wi::LandMarkIndex::load(r, h ? &*h : nullptr, s ? &*s : nullptr);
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
inline const wi::LandMarkIndex& idx(const std::string& path) {
    const Loaded& l = cached_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), "LandMarkIndex::load: " << l.error);
    return *l.index;
}
inline std::vector<I64> ids(const std::vector<std::int64_t>& v) { return std::vector<I64>(v.begin(), v.end()); }
inline bool index_has_marks(const std::string& path) { return idx(path).has_marks(); }
inline std::vector<IndexRow> index_rows(const std::string& path) {
    std::vector<IndexRow> out;
    for (const wi::LandMarkRow& r : idx(path).rows()) out.push_back({r.id, r.kind, r.region, r.x, r.y, r.radius, r.year, r.event, r.strength, r.source});
    return out;
}
inline std::vector<I64> index_in_year(const std::string& path, I64 year) { return ids(idx(path).in_year(year)); }
inline std::vector<I64> index_at_cell(const std::string& path, std::int32_t cell, I64 year) { return ids(idx(path).at_cell(cell, year)); }
inline std::vector<I64> index_of_event(const std::string& path, I64 event) { return ids(idx(path).of_event(event)); }
inline std::vector<I64> index_of_region(const std::string& path, I64 region) { return ids(idx(path).of_region(region)); }

inline wi::LandMarkRow to_row(const p605_f::Row& m) {
    wi::LandMarkRow r{};
    r.id = m[0];
    r.kind = static_cast<int>(m[1]);
    r.region = m[2];
    r.x = m[3];
    r.y = m[4];
    r.radius = static_cast<std::int32_t>(m[5]);
    r.year = m[6];
    r.event = m[7];
    r.strength = m[8];
    return r;
}
inline std::vector<std::uint16_t> u16(const std::vector<I64>& v) {
    std::vector<std::uint16_t> out;
    for (const I64 x : v) out.push_back(static_cast<std::uint16_t>(x));
    return out;
}
inline wi::LandMarkIndex from_rows(const std::vector<p605_f::Row>& rows, const std::vector<I64>& region, I64 n) {
    std::vector<wi::LandMarkRow> rs;
    for (const auto& m : rows) rs.push_back(to_row(m));
    return wi::LandMarkIndex::from_rows(std::move(rs), u16(region), static_cast<std::int32_t>(n));
}
inline std::vector<I64> rows_at_cell(const std::vector<p605_f::Row>& rows, const std::vector<I64>& region, I64 n, std::int32_t cell, I64 year) {
    return ids(from_rows(rows, region, n).at_cell(cell, year));
}
inline std::vector<I64> rows_in_year(const std::vector<p605_f::Row>& rows, const std::vector<I64>& region, I64 n, I64 year) {
    return ids(from_rows(rows, region, n).in_year(year));
}
inline bool engine_covers(const p605_f::Row& m, I64 x, I64 y, const std::vector<I64>& region, I64 n) {
    const auto r = u16(region);
    return wi::mark_covers(to_row(m), static_cast<std::int32_t>(x), static_cast<std::int32_t>(y), std::span<const std::uint16_t>(r),
                           static_cast<std::int32_t>(n));
}
inline bool engine_draw_rows(std::vector<std::uint8_t>& rgb, I64 width, I64 height, I64 scale, const std::vector<p605_f::Row>& rows,
                             const std::vector<I64>& region, I64 year, bool on) {
    const wi::LandMarkIndex index = from_rows(rows, region, width);
    const auto r = u16(region);
    wi::MarkerOptions o;
    o.land_marks = on;
    try {
        wi::draw_land_marks(rgb, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), static_cast<std::uint32_t>(scale), index,
                            std::span<const std::uint16_t>(r), year, o);
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}
inline bool engine_draw_world(std::vector<std::uint8_t>& rgb, const std::string& path, I64 scale, I64 year, bool on) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const auto n = opened.value().map_size();
    auto layer = opened.value().read_layer("region");
    REQUIRE(layer.ok());
    std::vector<std::uint16_t> region;
    std::visit([&](const auto& v) { for (const auto x : v) region.push_back(static_cast<std::uint16_t>(x)); }, layer.value().grid.values);
    wi::MarkerOptions o;
    o.land_marks = on;
    try {
        wi::draw_land_marks(rgb, n, n, static_cast<std::uint32_t>(scale), idx(path), std::span<const std::uint16_t>(region), year, o);
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}
inline wi::SiteIndex site_index(const std::vector<p605_f::GRow>& rows, I64 n) {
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
    return wi::SiteIndex::from_rows(std::move(sr), {}, {}, static_cast<std::int32_t>(n));
}
inline std::vector<p605_f::Group> engine_site_groups(const std::vector<p605_f::GRow>& rows, I64 n, I64 year, bool battlefields, bool tombs) {
    wi::MarkerOptions o;
    o.battlefields = battlefields;
    o.tombs = tombs;
    std::vector<p605_f::Group> out;
    for (const auto& g : wi::site_groups(site_index(rows, n), year, o)) {   
        out.push_back(p605_f::Group{g.seed, g.x, g.y, std::vector<I64>(g.members.begin(), g.members.end())});
    }
    return out;
}
inline bool engine_draw_sites(std::vector<std::uint8_t>& rgb, I64 width, I64 height, I64 scale, const std::vector<p605_f::GRow>& rows, I64 year,
                              bool battlefields, bool tombs, bool grouped) {
    wi::MarkerOptions o;
    o.battlefields = battlefields;
    o.tombs = tombs;
    o.site_groups = grouped;
    try {
        wi::draw_site_markers(rgb, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), static_cast<std::uint32_t>(scale),
                              site_index(rows, width), year, o);
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}
inline std::pair<I64, I64> engine_burial_offset(std::pair<I64, I64> tomb, std::pair<I64, I64> settlement) {
    const auto r = wi::burial_glyph_offset({tomb.first, tomb.second}, {settlement.first, settlement.second});
    return {r[0], r[1]};
}
inline std::string word_kind(int kind) { return std::string(wi::land_mark_word(kind)); }
inline std::string word_source(int source) { return std::string(wi::land_mark_source_word(source)); }

}  // namespace p605api
