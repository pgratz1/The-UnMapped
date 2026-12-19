#pragma once

// P6-07a integration (docs/specs/p6-07a-rock-character.md r1): the only file of the P6-07a tests that names the engineer's
// headers and functions. Compiled only with UNMAPPED_P607A_API (p6_07a_api.hpp). Every library name below is taken from
// the spec (8, 10, 14) and marked GUESS where the spec does not give the exact signature; adapt this file only. Keep the
// per-file-state cache of the index (P6-03: a reload per query cost a CI timeout).

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/derive/rock.hpp"          // RockTuning, rock_lattice, rock_warp, rock_site, rock_field_district, rock_layer,
                                             // rock_mid_rank, rock_pick, rock_tuning_from, rock_tuning_from_meta (10)
#include "worldgen/inspect/render.hpp"       // Composite::rock, Composite::rock_type, ALL_COMPOSITES (14.2)
#include "worldgen/inspect/rock_index.hpp"   // RockIndex, RockDistrict, rock_character_word, rock_type_word, rock_district_text

namespace p607aapi {

namespace wr = worldgen::derive;
namespace wi = worldgen::inspect;

inline Tuning from_tuning(const wr::RockTuning& r) {
    Tuning t;
    for (std::size_t k = 0; k < wr::ROCK_FIELD_COUNT; ++k) t[wr::rock_fields()[k].name] = static_cast<I64>(wr::rock_field(r, k));
    return t;
}
inline Tuning engine_default_tuning() { return from_tuning(wr::RockTuning{}); }
inline Tuning rock_tuning(const wd::ContentSet& content) { return from_tuning(wr::rock_tuning_from(content)); }   
inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;
}
inline I64 engine_lattice(I64 n) { return static_cast<I64>(wr::rock_lattice(n)); }   // GUESS: int32 size
inline I64 engine_warp(std::uint64_t seed, int f, I64 X, I64 Y) { return static_cast<I64>(wr::rock_warp(seed, f, X, Y)); }
inline std::pair<I64, I64> engine_site(std::uint64_t seed, I64 i, I64 j) {
    const auto s = wr::rock_site(seed, i, j);
    return {static_cast<I64>(s.x), static_cast<I64>(s.y)};
}
inline I64 engine_field_district(std::uint64_t seed, I64 n, I64 X, I64 Y) {
    return static_cast<I64>(wr::rock_field_district(seed, n, X, Y));
}
inline std::vector<I64> engine_layer(std::uint64_t seed, I64 n) {
    const auto l = wr::rock_layer(seed, n);
    return std::vector<I64>(l.values.begin(), l.values.end());
}
inline I64 engine_mid_rank(const std::vector<I64>& values, I64 v) {
    const std::vector<std::int64_t> x(values.begin(), values.end());
    return static_cast<I64>(wr::rock_mid_rank(std::span<const std::int64_t>(x), v));   
}
inline I64 engine_pick(const std::vector<I64>& w, std::uint64_t h) {
    const std::vector<std::int64_t> x(w.begin(), w.end());
    return static_cast<I64>(wr::rock_pick(std::span<const std::int64_t>(x), h));   
}
inline std::optional<Tuning> engine_meta_tuning(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return std::nullopt;
    const worldgen::db::WorldReader& w = opened.value();
    const auto t = wr::rock_tuning_from_meta([&w](const std::string& key) { return w.meta(key); });
    if (t.bad_key) return std::nullopt;
    return from_tuning(t.tuning);
}

// --- RockIndex on a world file, loaded once per file state ----------------------------------------------------------------
struct Loaded {
    std::optional<wi::RockIndex> index;
    std::string error;
};
inline Loaded load_index(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return {std::nullopt, opened.error().message};
    auto idx = wi::RockIndex::load(opened.value());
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
inline const wi::RockIndex& idx(const std::string& path) {
    const Loaded& l = cached_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), "RockIndex::load: " << l.error);
    return *l.index;
}
inline p607a_f::Row row_of(const wi::RockDistrict& r) {
    return {r.id, r.site_x, r.site_y, r.cells, r.land_cells, r.rock_cells, r.character, r.rock_type, r.density, r.joint};
}
inline bool index_has_rock(const std::string& path) { return idx(path).has_rock(); }
inline I64 index_lattice(const std::string& path) { return idx(path).lattice(); }
inline std::vector<p607a_f::Row> index_rows(const std::string& path) {
    std::vector<p607a_f::Row> out;
    for (const wi::RockDistrict& r : idx(path).rows()) out.push_back(row_of(r));
    return out;
}
inline std::vector<I64> index_layer(const std::string& path) {
    const auto l = idx(path).layer();
    return std::vector<I64>(l.begin(), l.end());
}
inline I64 index_at_cell(const std::string& path, I64 x, I64 y) {
    const wi::RockDistrict* r = idx(path).at_cell(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y));
    return r ? r->id : -1;
}
inline I64 index_row_id(const std::string& path, I64 id) {
    const wi::RockDistrict* r = idx(path).row(id);
    return r ? r->id : -1;
}
inline I64 rows_at_cell(const std::vector<p607a_f::Row>& rows, const std::vector<I64>& layer, I64 n, I64 x, I64 y) {
    std::vector<wi::RockDistrict> rs;
    for (const auto& r : rows) {
        rs.push_back({r[0], static_cast<std::int32_t>(r[1]), static_cast<std::int32_t>(r[2]), r[3], r[4], r[5], static_cast<int>(r[6]),
                      static_cast<int>(r[7]), static_cast<int>(r[8]), static_cast<int>(r[9])});
    }
    std::vector<std::uint16_t> l;
    for (const I64 v : layer) l.push_back(static_cast<std::uint16_t>(v));
    const wi::RockIndex ix = wi::RockIndex::from_rows(std::move(rs), std::move(l), static_cast<std::int32_t>(n));
    const wi::RockDistrict* r = ix.at_cell(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y));
    return r ? r->id : -1;
}
inline std::string word_character(int c) { return std::string(wi::rock_character_word(c)); }
inline std::string word_type(int t) { return std::string(wi::rock_type_word(t)); }
inline std::string district_text(const p607a_f::Row& r) {
    const wi::RockDistrict x{r[0], static_cast<std::int32_t>(r[1]), static_cast<std::int32_t>(r[2]), r[3], r[4], r[5], static_cast<int>(r[6]),
                             static_cast<int>(r[7]), static_cast<int>(r[8]), static_cast<int>(r[9])};
    return wi::rock_district_text(x);
}
inline std::optional<std::vector<std::uint8_t>> engine_composite(const std::string& path, bool by_type, std::uint32_t scale) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return std::nullopt;
    const worldgen::db::WorldReader& w = opened.value();
    auto elevation = w.read_layer("elevation");
    auto water = w.read_layer("water");
    auto river = w.read_layer("river");
    auto flow = w.read_layer("flow_dir");
    auto ri = wi::RockIndex::load(w);
    if (!elevation.ok() || !ri.ok()) return std::nullopt;
    try {
        return wi::render_rock_composite(elevation.value().grid, water.ok() ? &water.value().grid : nullptr,
                                         river.ok() ? &river.value().grid : nullptr, flow.ok() ? &flow.value().grid : nullptr,
                                         ri.value(), by_type ? wi::Composite::rock_type : wi::Composite::rock, scale);
    } catch (...) {
        return std::nullopt;
    }
}
inline std::vector<std::string> composite_names() {
    std::vector<std::string> out;
    for (const wi::Composite c : wi::ALL_COMPOSITES) out.emplace_back(wi::composite_name(c));
    return out;
}

#undef P607A_ROCK_FIELDS

}  // namespace p607aapi
