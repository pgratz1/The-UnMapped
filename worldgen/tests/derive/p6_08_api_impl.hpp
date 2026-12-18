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
#include "worldgen/history/data_checks.hpp"   // check_history_data: runs plan_kits_races (data_checks.cpp)
#include "worldgen/derive/plans.hpp"        // plan_off, plan_bearing, plan_wet, encode_plan_points, decode_plan_points,
                                            // plans_tuning_from, plans_tuning_from_meta, plan_kits_from_rows (17)
#include "worldgen/inspect/plan_index.hpp"  // PlanIndex, plan_part_word, decay_word, wall_kind_word (17)

namespace p608api {

namespace wp = worldgen::derive;
namespace wi = worldgen::inspect;

// Bound (integration): the fields in the table's order through plans_fields() and plans_field().
template <class T>
inline Tuning from_plans_tuning(const T& r) {
    Tuning t;
    const auto& f = wp::plans_fields();
    for (std::size_t i = 0; i < f.size(); ++i) t[f[i].name] = static_cast<I64>(wp::plans_field(r, i));
    return t;
}
inline Tuning tuning_of(const wd::ContentSet& content) { return from_plans_tuning(wp::plans_tuning_from(content)); }
// Bound: the kits of the content through plan_kit_fields() and plan_kit_field() (size, ray_0 .. ray_15, then the rest).
inline std::map<std::string, p608_f::Kit> kits_of(const wd::ContentSet& content) {
    std::map<std::string, p608_f::Kit> out;
    const auto& f = wp::plan_kit_fields();
    for (const auto& k : wp::plan_kits_from(content)) {
        p608_f::Kit m;
        for (std::size_t i = 0; i < f.size(); ++i) m[f[i].name] = static_cast<I64>(wp::plan_kit_field(k, i));
        out[k.key] = m;
    }
    return out;
}
inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) {   // a data check's message is wrapped: check 'x' failed for 'k': <message>
            const std::size_t at = e.message.find("': ");
            out.push_back(e.message.rfind("check '", 0) == 0 && at != std::string::npos ? e.message.substr(at + 3) : e.message);
        }
    } else {   // the cross-definition checks that need the whole content (plan_kits_races)
        for (const auto& e : worldgen::history::check_history_data(*l.content)) out.push_back(e.message);
    }
    return out;
}
inline std::optional<Tuning> meta_tuning(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return std::nullopt;
    const worldgen::db::WorldReader& w = opened.value();
    const auto t = wp::plans_tuning_from_meta([&w](const std::string& key) { return w.meta(key); });
    if (t.bad_key) return std::nullopt;
    return from_plans_tuning(t.tuning);
}
inline std::string index_problem(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return opened.error().message;
    auto hist = worldgen::history::load_history(opened.value());
    auto idx = wi::PlanIndex::load(opened.value(), hist.ok() ? &hist.value() : nullptr);
    return idx.ok() ? std::string() : idx.error().message;
}
inline std::pair<I64, I64> engine_off(I64 r, I64 k) {
    const auto o = wp::plan_off(r, k);
    return {o.x, o.y};
}
inline int engine_bearing(I64 u, I64 v) { return wp::plan_bearing(wp::PlanVec{u, v}); }
inline std::vector<std::uint8_t> engine_encode(const std::vector<p608_f::Pt>& pts) {
    std::vector<wp::PlanVec> p;
    for (const auto& [u, v] : pts) p.push_back({u, v});
    return wp::encode_plan_points(p);
}
inline std::optional<std::vector<p608_f::Pt>> engine_decode(const std::vector<std::uint8_t>& b) {
    const auto r = wp::decode_plan_points(std::span<const std::uint8_t>(b));
    if (!r) return std::nullopt;
    std::vector<p608_f::Pt> out;
    for (const auto& q : *r) out.push_back({q.x, q.y});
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
            auto hist = worldgen::history::load_history(opened.value());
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
