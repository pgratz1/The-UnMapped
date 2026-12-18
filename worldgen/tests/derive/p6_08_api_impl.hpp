#pragma once

// P6-08 integration (docs/specs/p6-08-settlement-plans.md r3a): the only file of the P6-08 tests that names the engineer's
// headers and functions. Compiled only with UNMAPPED_P608A_API (p6_08_api.hpp). Every library name below is taken from
// the spec (15, 17) and marked GUESS where the spec does not give the exact signature; adapt this file only. Keep the
// per-file-state cache of the index (P6-03: a reload per query cost a CI timeout).

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/derive/plans.hpp"        // plan_off, plan_bearing, plan_wet, encode_plan_points, decode_plan_points,
                                            // plans_tuning_from, plans_tuning_from_meta, plan_kits_from_rows (17)
#include "worldgen/inspect/plan_index.hpp"  // PlanIndex, plan_part_word, decay_word, wall_kind_word (17)

namespace p608api {

namespace wp = worldgen::derive;
namespace wi = worldgen::inspect;

// GUESS: PlansTuning has one int64 member per field of 15, named as the field; port order of p608_f::tuning_fields().
#define P608A_PLAN_FIELDS(X)                                                                                                   \
    X(r_min_hamlet) X(r_min_village) X(r_min_town) X(r_min_city) X(r_min_fortress) X(r_max_hamlet) X(r_max_village)          \
    X(r_max_town) X(r_max_city) X(r_max_fortress) X(area_m2) X(ray_cap) X(gap_m) X(step_m) X(sectors_hamlet) X(sectors_village) \
    X(sectors_town) X(sectors_city) X(sectors_fortress) X(square_hamlet) X(square_village) X(square_town) X(square_city)     \
    X(square_fortress) X(seat_hamlet) X(seat_village) X(seat_town) X(seat_city) X(seat_fortress) X(temple_m) X(guild_m)     \
    X(order_m) X(library_m) X(slot_1) X(slot_2) X(slot_3) X(wall_m) X(ring_min_m) X(grid_min_run) X(reach_m) X(river_hw_1)   \
    X(river_hw_2) X(river_hw_3) X(river_hw_4) X(river_hw_5) X(river_hw_6) X(river_hw_7) X(river_hw_8) X(river_hw_9)          \
    X(river_hw_10) X(river_hw_11) X(decay_years_1) X(decay_years_2) X(decay_years_3) X(decay_inner_1) X(decay_inner_2)      \
    X(decay_inner_3) X(decay_inner_4) X(decay_outer_1) X(decay_outer_2) X(decay_outer_3) X(decay_outer_4) X(floor_walled)   \
    X(gates_min_hamlet) X(gates_min_village) X(gates_min_town) X(gates_min_city) X(gates_min_fortress) X(river_step_mm)      \
    X(turn_mm) X(straight_m) X(spike) X(grid_river_stop) X(landmark_search)

template <class T>
inline Tuning from_plans_tuning(const T& r) {
    Tuning t;
#define P608A_PUT(f) t[#f] = static_cast<I64>(r.f);
    P608A_PLAN_FIELDS(P608A_PUT)
#undef P608A_PUT
    return t;
}
inline Tuning tuning_of(const wd::ContentSet& content) { return from_plans_tuning(wp::plans_tuning_from(content)); }   // GUESS
// GUESS: plan_kits_from(content) gives a map or vector of PlanKit with a `key`, `rays` (16 values) and the other fields of
// 14 as members named as the fields.
inline std::map<std::string, p608_f::Kit> kits_of(const wd::ContentSet& content) {
    std::map<std::string, p608_f::Kit> out;
    for (const auto& k : wp::plan_kits_from(content)) {
        p608_f::Kit m;
        m["size"] = k.size;
        for (std::size_t i = 0; i < 16; ++i) m["ray_" + std::to_string(i)] = k.rays[i];
#define P608A_K(f) m[#f] = static_cast<I64>(k.f);
        P608A_K(jitter) P608A_K(max_grade) P608A_K(above) P608A_K(weave) P608A_K(ring) P608A_K(grid) P608A_K(street)
        P608A_K(wall_kind) P608A_K(walled) P608A_K(wall_inset) P608A_K(core) P608A_K(home_use) P608A_K(clear) P608A_K(thin)
        P608A_K(square) P608A_K(lanes)   // GUESS: r3 adds `lanes` (14) as a member
#undef P608A_K
        out[std::string(k.key)] = m;
    }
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
inline std::optional<Tuning> meta_tuning(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return std::nullopt;
    const worldgen::db::WorldReader& w = opened.value();
    const auto t = wp::plans_tuning_from_meta([&w](const std::string& key) { return w.meta(key); });   // GUESS: as rock
    if (t.bad_key) return std::nullopt;
    return from_plans_tuning(t.tuning);
}
inline std::string index_problem(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return opened.error().message;
    auto hist = worldgen::history::load_history(opened.value());   // GUESS: the LoadedHistory PlanIndex::load takes
    auto idx = wi::PlanIndex::load(opened.value(), hist.ok() ? &hist.value() : nullptr);
    return idx.ok() ? std::string() : idx.error().message;
}
inline std::pair<I64, I64> engine_off(I64 r, I64 k) {
    const auto o = wp::plan_off(static_cast<std::int32_t>(r), static_cast<int>(k));   // GUESS: a PlanPoint
    return {o.u, o.v};
}
inline int engine_bearing(I64 u, I64 v) { return wp::plan_bearing(static_cast<std::int32_t>(u), static_cast<std::int32_t>(v)); }
inline std::vector<std::uint8_t> engine_encode(const std::vector<p608_f::Pt>& pts) {
    std::vector<wi::PlanPoint> p;
    for (const auto& [u, v] : pts) p.push_back({static_cast<std::int32_t>(u), static_cast<std::int32_t>(v)});
    return wp::encode_plan_points(p);   // GUESS: span in, bytes out
}
inline std::optional<std::vector<p608_f::Pt>> engine_decode(const std::vector<std::uint8_t>& b) {
    const auto r = wp::decode_plan_points(std::span<const std::uint8_t>(b));   // GUESS: optional<vector<PlanPoint>>
    if (!r) return std::nullopt;
    std::vector<p608_f::Pt> out;
    for (const auto& q : *r) out.push_back({q.u, q.v});
    return out;
}
// GUESS: a ground view over a world file's layers (as P6-03's tests build one); left to the engineer.
inline bool engine_wet(const std::string&, I64, I64) { return false; }
// The hand grids need PlanInputs built from a grid; bind here once the seam exists (the reference's grid_world shows
// what a grid holds). nullopt: the case reports that the grids are checked by the reference only.
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&) { return std::nullopt; }

struct Loaded {
    std::optional<wi::PlanIndex> index;
    std::string error;
};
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
    if (entry.path != path || entry.size != size || entry.time != time) {
        Loaded l;
        auto opened = worldgen::db::WorldReader::open(path);
        if (opened.ok()) {
            auto hist = worldgen::history::load_history(opened.value());   // GUESS
            auto idx = wi::PlanIndex::load(opened.value(), hist.ok() ? &hist.value() : nullptr);
            if (idx.ok())
                l.index = std::move(idx.value());
            else
                l.error = idx.error().message;
        } else {
            l.error = opened.error().message;
        }
        entry = Entry{path, size, time, std::move(l)};
    }
    return entry.loaded;
}
inline const wi::PlanIndex& idx(const std::string& path) {
    const Loaded& l = cached_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), "PlanIndex::load: " << l.error);
    return *l.index;
}
inline bool index_inside(const std::string& path, I64 plan, I64 X, I64 Y) {
    return idx(path).inside(plan, static_cast<std::int32_t>(X), static_cast<std::int32_t>(Y));
}
inline std::vector<I64> index_at_cell(const std::string& path, I64 x, I64 y) {
    const auto v = idx(path).at_cell(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y));
    return std::vector<I64>(v.begin(), v.end());
}
inline std::vector<std::string> words() {
    std::vector<std::string> out;
    for (int k = 1; k <= 10; ++k) out.emplace_back(wi::plan_part_word(k));
    for (int k = 0; k <= 4; ++k) out.emplace_back(wi::decay_word(k));
    for (int k = 0; k <= 4; ++k) out.emplace_back(wi::wall_kind_word(k));
    return out;
}

}  // namespace p608api
