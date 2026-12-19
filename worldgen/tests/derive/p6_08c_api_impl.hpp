#pragma once

// P6-08c integration (docs/specs/p6-08b-richer-race-kits.md r4, 16 and 17): the only file of the P6-08c tests that names
// the engineer's new functions. Compiled only with UNMAPPED_P608C_API (p6_08c_api.hpp). The names are the spec's (16); the
// exact signatures are marked GUESS where the spec does not give them. Adapt this file only.

#include <optional>
#include <string>
#include <vector>

#include "p6_08_api_impl.hpp"
#include "p6_08b_api_impl.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/plan_index.hpp"

namespace p608capi {

namespace wp = worldgen::derive;
namespace wi = worldgen::inspect;

// 17: PlanIndex::verify(const db::WorldReader&, const history::LoadedHistory*) after a successful load; L-C3: it returns
// db::Status (Result<Ok>), so ok() and error().message are its whole use here.
inline std::string index_verify(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return opened.error().message;
    auto hist = worldgen::history::load_history(opened.value());
    auto idx = wi::PlanIndex::load(opened.value(), hist.ok() ? &hist.value() : nullptr);
    if (!idx.ok()) return idx.error().message;
    auto v = idx.value().verify(opened.value(), hist.ok() ? &hist.value() : nullptr);
    return v.ok() ? std::string() : v.error().message;
}
inline I64 index_veil(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).veil(plan)); }
inline I64 index_veil_welcome(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).veil_welcome(plan)); }
inline I64 index_lots_below(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).lots_below(plan)); }
inline I64 index_dwellings(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).dwellings(plan)); }
inline bool index_below_lot(const std::string& path, I64 plan, I64 seq) { return p608api::idx(path).below_lot(plan, static_cast<int>(seq)); }
inline std::string great_word(int code) { return std::string(wi::plan_great_word(code)); }   // GUESS: namespace inspect
inline std::string gov_word(int code) { return std::string(wi::plan_gov_word(code)); }        // r4 16
inline std::string form_word(int form) { return std::string(wi::plan_form_word(form)); }      // r4 16
inline I64 index_form(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).form(plan)); }   // GUESS: PlanIndex::form
inline I64 index_guild_halls(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).guild_halls(plan)); }
inline I64 index_shops(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).shops(plan)); }
inline std::vector<std::string> use_words_c() {
    std::vector<std::string> out = {std::string(wi::plan_use_word(5, 7))};
    for (int u = 1; u <= 3; ++u) out.emplace_back(wi::plan_use_word(11, u));
    for (int u = 24; u <= 32; ++u) out.emplace_back(wi::plan_use_word(7, u));   // r4: 31, 32
    return out;
}
inline std::vector<std::string> part_words_c() {
    std::vector<std::string> out;
    for (int k = 13; k <= 15; ++k) out.emplace_back(wi::plan_part_word(k));
    return out;
}
// GUESS: PlanIndex::text(plan) is plan_text of 16 (P6-08's name for it in the viewer); adapt.
inline std::string plan_text_of(const std::string& path, I64 plan) { return std::string(wi::plan_text(p608api::idx(path), plan)); }
inline std::vector<std::string> field_names(const std::string& kind) {
    std::vector<std::string> out;
    if (kind == "derive") {
        for (const auto& f : wp::plans_fields()) out.push_back(f.name);
    } else {
        for (const auto& f : wp::plan_kit_fields()) out.push_back(f.name);
    }
    return out;
}
// derive_plan_on_grid (16): map GridSpec to PlanGrid, run the seam and print the reference's grid_facts lines (at least
// those the expects of grids-p608c.txt use: R, C, b, gates, count kind, has kind, plot, floor_step, a_s, gate_only,
// needle_capped, great_missed, dwelling_missed, veil, present, dwellings, towers, tower, arcs, lot_sizes, seat, lstreet,
// meta). nullopt: the case reports that the grids are checked by the reference only.
inline std::optional<std::vector<std::string>> engine_grid_facts(const GridSpec&) { return std::nullopt; }

}  // namespace p608capi
