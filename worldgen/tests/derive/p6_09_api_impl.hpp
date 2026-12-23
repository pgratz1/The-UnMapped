#pragma once

// P6-09 integration (docs/specs/p6-09-site-plans.md r2): the only file of the P6-09 tests that names the engineer's
// headers and functions. Compiled only with UNMAPPED_P609_API (p6_09_api.hpp). Every library name below is taken from
// the spec (13 to 15, 17.5, 18, 21, 22) and marked GUESS where the spec does not give the exact signature or member;
// adapt this file only. Keep the per-file-state cache of the index (P6-03: a reload per query cost a CI timeout).

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/derive/structures.hpp"          // StructureKit, StructureStyle, StructuresTuning, structure_* (17.5)
#include "worldgen/history/timeline.hpp"           // load_history
#include "worldgen/inspect/plan_index.hpp"
#include "worldgen/inspect/report.hpp"             // build_report
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/structure_index.hpp"    // StructureIndex, structure_text, the word functions, render_structure (18, 22)

namespace p609api {

namespace wr = worldgen::derive;
namespace wi = worldgen::inspect;

// --- data ---------------------------------------------------------------------------------------------------------------------
// Sets integer fields of every definition of `kind` whose id is `id` ("" = every definition).
inline void set_record_fields(wd::ContentSet& c, const std::string& kind, const std::string& id, const p607bapi::Fields& edits) {
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != kind) continue;
        for (wd::Definition& def : k.definitions) {
            if (!id.empty() && def.id != id) continue;
            wd::Record r;
            std::vector<bool> used(edits.size(), false);
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const std::string name(def.record.name_at(i));
                std::size_t e = 0;
                while (e < edits.size() && edits[e].first != name) ++e;
                if (e < edits.size()) used[e] = true;
                r.add(name, e < edits.size() ? wd::Value::integer(edits[e].second) : def.record.value_at(i));
            }
            for (std::size_t e = 0; e < edits.size(); ++e) {
                if (!used[e]) r.add(edits[e].first, wd::Value::integer(edits[e].second));
            }
            def.record = std::move(r);
        }
    }
}
inline wd::ContentSet with_fixture(const wd::ContentSet& base, const std::string& name) {
    wd::ContentSet c = p607bapi::set_fields(base, "structures", p609_f::read_fields(p609_f::tuning_path(name)));
    for (std::size_t ty = 1; ty < p609_f::type_words().size(); ++ty) {
        const std::string& word = p609_f::type_words()[ty];
        set_record_fields(c, "structure_kit", word, p609_f::read_fields(p609_f::kit_path(name, word)));   // GUESS: a kit's id is its type word
    }
    const std::string digs = p609_f::fixture_digs(name);
    if (digs != "shipped") {
        for (const char* kind : {"creature", "beast", "monster"}) set_record_fields(c, kind, "", {{"digs", digs == "all" ? 1 : 0}});
    }
    return c;
}

// GUESS: StructuresTuning, StructureKit and StructureStyle each have `static const std::span<const FieldInfo> fields()`
// style tables; the spec says "with their field tables". Until the names are known the three maps are read through the
// library's own field tables: structures_fields(), structure_kit_fields(), structure_style_fields(), each a span of
// {name, lo, hi, std::int64_t T::*member}.
template <typename T, typename Table>
Map to_map(const T& v, const Table& table) {
    Map m;
    for (const auto& f : table) m[std::string(f.name)] = static_cast<I64>(v.*(f.member));
    return m;
}
template <typename T, typename Table>
T from_map(const Map& m, const Table& table) {
    T v{};
    for (const auto& f : table) v.*(f.member) = static_cast<std::remove_reference_t<decltype(v.*(f.member))>>(m.at(std::string(f.name)));
    return v;
}
inline Map engine_default_tuning() { return to_map(wr::StructuresTuning{}, wr::structures_fields()); }
inline Map structures_tuning(const wd::ContentSet& content) {
    return to_map(wr::structures_tuning_from(content), wr::structures_fields());   // GUESS: the `*_from` of 17.5
}
inline Map kit_of(const wd::ContentSet& content, const std::string& word) {
    const std::vector<wr::StructureKit> kits = wr::structure_kits_from(content);   // GUESS: types 1 to 13 in order
    return to_map(kits.at(static_cast<std::size_t>(p609_f::type_of(word) - 1)), wr::structure_kit_fields());
}
inline Map style_of(const wd::ContentSet& content, const std::string& race_key) {
    if (race_key.empty()) return to_map(wr::StructureStyle{}, wr::structure_style_fields());   // race 0: the constants of 14
    for (const wr::StructureStyle& s : wr::structure_styles_from(content)) {                     // GUESS: has `key`
        if (s.key == race_key) return to_map(s, wr::structure_style_fields());
    }
    return {};
}
inline std::string engine_kit_problem(const std::string& word, const Map& kit) {
    wr::StructureKit k = from_map<wr::StructureKit>(kit, wr::structure_kit_fields());
    k.type = static_cast<int>(p609_f::type_of(word));                                             // GUESS: member `type`
    return wr::structure_kit_values(k);                                                           // GUESS: "" when it passes
}
inline std::vector<std::string> engine_order(const Map& tuning) {
    return wr::structures_order(from_map<wr::StructuresTuning>(tuning, wr::structures_fields()));   // GUESS: every message
}
inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;
}

// --- pure rules ---------------------------------------------------------------------------------------------------------------
inline int engine_card(Pt v) { return wr::structure_card(wi::PlanPoint{static_cast<std::int32_t>(v.first), static_cast<std::int32_t>(v.second)}); }
inline Pt engine_local_to_plan(Pt en, int facing, I64 a, I64 b) {
    const auto p = wr::structure_local_to_plan(wi::PlanPoint{static_cast<std::int32_t>(en.first), static_cast<std::int32_t>(en.second)}, facing, a, b);
    return {p.u, p.v};
}
inline Rect engine_room_rect(Pt en, int facing, const Rect& steps) {   // GUESS: returns {u0, v0, u1, v1}
    const auto r = wr::structure_room_rect(wi::PlanPoint{static_cast<std::int32_t>(en.first), static_cast<std::int32_t>(en.second)}, facing,
                                           steps[0], steps[1], steps[2], steps[3]);
    return {r.u0, r.v0, r.u1, r.v1};
}
inline std::string engine_stream_name(int stream) {
    switch (stream) {   // GUESS: the constants' names
        case 181: return std::string(worldgen::streams::DERIVE_STRUCTURES_SHAPE);
        case 182: return std::string(worldgen::streams::DERIVE_STRUCTURES_GROW);
        case 183: return std::string(worldgen::streams::DERIVE_STRUCTURES_WEAR);
        case 184: return std::string(worldgen::streams::DERIVE_STRUCTURES_ROUGH);
        default: return "";
    }
}
inline std::vector<Pt> engine_outline(const Rect& steps, const std::array<I64, 4>& cuts) {   // GUESS: the injected-draw form
    std::vector<Pt> out;
    for (const auto& p : wr::structure_outline(steps[0], steps[1], steps[2], steps[3],
                                               [&cuts](int c, int axis, std::int64_t n) { return (cuts[static_cast<std::size_t>(c)] + axis) % n; }))
        out.emplace_back(p.u, p.v);
    return out;
}
inline std::vector<Pt> engine_winding(const Rect& parent, int sigma, I64 m, I64 gamma) {
    std::vector<Pt> out;
    for (const auto& p : wr::structure_winding(parent[0], parent[1], parent[2], parent[3], sigma, m, gamma,
                                               [](std::int64_t j) { return (j % 3) - 1; }))
        out.emplace_back(p.u, p.v);
    return out;
}
inline std::pair<I64, I64> engine_catacomb(const Map& tuning, I64 tombs, I64 pop, I64 age, I64 levels) {   // GUESS: {flag, levels}
    const auto c = wr::structure_catacomb(from_map<wr::StructuresTuning>(tuning, wr::structures_fields()), tombs, pop, age, levels);
    return {c.catacomb ? 1 : 0, c.levels};
}
// derive_structure_on_grid(const StructureGrid&) (17.5). The grid's lines are those of
// worldgen/tests/data/structures/grids.txt (format in the file's head; the reference's grid_inp() is the model: shipped
// kits, styles and tuning unless a `kit` or `tuning` line changes them; ground through P6-08's height port with
// elevation 100 stored units, open water code 2 at -10). GUESS: the whole body. It must return, in this order,
// `table <t> <rows> <hash>` and one `row <t> <text>` per row (p609_f::row_text: integers decimal, blobs as hex, joined
// by `|`) for structure, structure_site, structure_level, structure_room, structure_link and structure_item, then
// `meta structures.<counter> <value>` for the eleven counters of 17.3 in p609_f::counters() order.
inline std::vector<std::string> engine_grid(const Grid& grid) {
    wr::StructureGrid g{};
    wr::fill_structure_grid_from_lines(g, grid.lines);   // GUESS: does not exist; write the mapping here
    const wr::StructureGridResult res = wr::derive_structure_on_grid(g);
    return wr::structure_grid_lines(res);                // GUESS: does not exist; format as described above
}

// --- StructureIndex on a world file, loaded once per file state -----------------------------------------------------------------
struct Loaded {
    std::optional<worldgen::db::WorldReader> reader;
    std::optional<worldgen::history::LoadedHistory> history;
    std::optional<wi::SiteIndex> sites;
    std::optional<wi::PlanIndex> plans;
    std::optional<wi::StructureIndex> index;
    std::string error, code;
};
inline void load_into(Loaded& l, const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) {
        l.error = opened.error().message;
        return;
    }
    l.reader.emplace(std::move(opened.value()));
    auto h = worldgen::history::load_history(*l.reader);   // GUESS: the signature
    if (h.ok()) l.history.emplace(std::move(h.value()));
    auto s = wi::SiteIndex::load(*l.reader);
    if (s.ok()) l.sites.emplace(std::move(s.value()));
    auto p = wi::PlanIndex::load(*l.reader);
    if (p.ok()) l.plans.emplace(std::move(p.value()));
    auto idx = wi::StructureIndex::load(*l.reader, l.history ? &*l.history : nullptr, l.sites ? &*l.sites : nullptr, l.plans ? &*l.plans : nullptr);
    if (!idx.ok()) {
        l.error = idx.error().message;
        l.code = worldgen::db::error_code_name(idx.error().code);
        return;
    }
    l.index.emplace(std::move(idx.value()));
}
inline const Loaded& cached(const std::string& path) {
    struct Entry {
        std::string path;
        std::uintmax_t size = 0;
        std::filesystem::file_time_type time{};
        Loaded loaded;
    };
    static Entry entry;
    const auto size = std::filesystem::file_size(path);
    const auto time = std::filesystem::last_write_time(path);
    if (entry.path != path || entry.size != size || entry.time != time) {
        entry.path = path;
        entry.size = size;
        entry.time = time;
        entry.loaded = Loaded{};
        load_into(entry.loaded, path);
    }
    return entry.loaded;
}
inline const wi::StructureIndex& idx(const std::string& path) {
    const Loaded& l = cached(path);
    REQUIRE_MESSAGE(l.index.has_value(), "StructureIndex::load: " << l.error);
    return *l.index;
}
inline std::string index_problem(const std::string& path) { return cached(path).error; }
inline std::string index_code(const std::string& path) { return cached(path).code; }
inline std::string report_problem(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return opened.error().message;
    auto text = wi::build_report(opened.value());
    return text.ok() ? "" : text.error().message;
}
inline std::string verify_problem(const std::string& path) {
    Loaded l;
    load_into(l, path);
    if (!l.index) return l.error;
    const auto st = l.index->verify(*l.reader, l.history ? &*l.history : nullptr);
    return st.ok() ? "" : st.error().message;
}
inline bool idx_has_structures(const std::string& path) { return idx(path).has_structures(); }
inline I64 idx_site_role(const std::string& path, I64 site) {
    const auto* r = idx(path).of_site(site);
    return r == nullptr ? 0 : r->role;
}
inline I64 idx_structure_of_site(const std::string& path, I64 site) {
    const auto* r = idx(path).structure_of_site(site);
    return r == nullptr ? 0 : r->id;
}
inline I64 idx_hold_of(const std::string& path, I64 settlement) {
    const auto* r = idx(path).hold_of(settlement);
    return r == nullptr ? 0 : r->id;
}
inline std::vector<I64> idx_children(const std::string& path, I64 id) { return idx(path).children(id); }
inline std::vector<I64> idx_at_cell(const std::string& path, I64 x, I64 y) {
    return idx(path).at_cell(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y));
}
inline I64 idx_room_count(const std::string& path, I64 id) { return idx(path).room_count(id); }
inline I64 idx_main_levels(const std::string& path, I64 id) { return idx(path).main_levels(id); }
inline I64 idx_tree_link(const std::string& path, I64 id, I64 room) { return idx(path).tree_link(id, static_cast<int>(room)); }
inline bool idx_level_rough(const std::string& path, I64 id, I64 level) { return idx(path).level_rough(id, static_cast<int>(level)); }
inline std::vector<I64> idx_burrows(const std::string& path, I64 id) {
    std::vector<I64> out;
    for (const int s : idx(path).burrows(id)) out.push_back(s);
    return out;
}
inline Pt idx_entrance_metres(const std::string& path, I64 id) {
    const auto p = idx(path).entrance_metres(id);
    return {p.u, p.v};
}
inline I64 idx_occupant_room(const std::string& path, I64 site) {
    const auto* r = idx(path).occupant_room(site);
    return r == nullptr ? 0 : r->seq;
}
inline I64 idx_goal_room(const std::string& path, I64 site) {
    const auto* r = idx(path).goal_room(site);
    return r == nullptr ? 0 : r->seq;
}
inline bool idx_digs(const std::string& path, I64 occupant_type, I64 occupant_id) { return idx(path).digs(static_cast<int>(occupant_type), occupant_id); }
inline std::string structure_text_of(const std::string& path, I64 id) {
    const auto* r = idx(path).row(id);
    REQUIRE(r != nullptr);
    return wi::structure_text(*r, idx(path));
}
inline std::string word(const std::string& table, int code) {
    if (table == "type") return std::string(wi::structure_type_word(code));
    if (table == "family") return std::string(wi::structure_family_word(code));
    if (table == "state") return std::string(wi::structure_state_word(code));
    if (table == "shape") return std::string(wi::structure_shape_word(code));
    if (table == "entry") return std::string(wi::structure_entry_word(code));
    if (table == "level") return std::string(wi::structure_level_word(code));
    if (table == "room") return std::string(wi::structure_room_word(code));
    if (table == "room_state") return std::string(wi::structure_room_state_word(code));
    if (table == "link") return std::string(wi::structure_link_word(code));
    if (table == "link_state") return std::string(wi::structure_link_state_word(code));
    if (table == "item") return std::string(wi::structure_item_word(code));
    return "";
}
inline std::optional<Picture> engine_render(const std::string& path, I64 id, int level_or_all, int scale) {
    // GUESS: the value of `level_or_all` that means every level (ALL_LEVELS here).
    wi::StructurePicture p = wi::render_structure(idx(path), id, level_or_all, scale);
    return Picture{p.width, p.height, std::move(p.rgba)};
}
inline std::string world_report(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto text = wi::build_report(opened.value());
    REQUIRE(text.ok());
    return text.value();
}

}  // namespace p609api
