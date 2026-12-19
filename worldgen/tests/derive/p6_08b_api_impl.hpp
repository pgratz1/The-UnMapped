#pragma once

// P6-08b integration (docs/specs/p6-08b-richer-race-kits.md r1, 16): the only file of the P6-08b tests that names the
// engineer's new functions. Compiled only with UNMAPPED_P608B_API (p6_08b_api.hpp). The names are the spec's (16); the
// exact signatures are marked GUESS where the spec does not give them. Adapt this file only. The PlanIndex goes through
// p608api::idx (one load per file state).

#include <optional>
#include <string>
#include <vector>

#include "p6_08_api_impl.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/inspect/plan_index.hpp"

namespace p608bapi {

namespace wp = worldgen::derive;
namespace wi = worldgen::inspect;

inline std::vector<wp::PlanVec> vecs(const std::vector<Pt>& p) {
    std::vector<wp::PlanVec> out;
    for (const auto& [u, v] : p) out.push_back({u, v});
    return out;
}
// bound: plan_fill(PlanVec c, span<const PlanVec> v, int64 r_s).
inline I64 engine_fill(Pt C, const std::vector<Pt>& V, I64 R) {
    const auto v = vecs(V);
    return static_cast<I64>(wp::plan_fill(wp::PlanVec{C.first, C.second}, v, R));
}
// bound: plan_within(PlanVec p, PlanVec a, PlanVec b, int64 n), n = 2D.
inline bool engine_within(Pt P, Pt A, Pt B, I64 n) {
    return wp::plan_within(wp::PlanVec{P.first, P.second}, wp::PlanVec{A.first, A.second}, wp::PlanVec{B.first, B.second}, n);
}
// bound: plan_fronts_line(quad, samples, width, front_m) with spans of PlanVec.
inline bool engine_fronts_line(const std::vector<Pt>& quad, const std::vector<Pt>& samples, I64 width, I64 front_m) {
    const auto q = vecs(quad), s = vecs(samples);
    return wp::plan_fronts_line(q, s, width, front_m);
}
inline bool engine_fronts_square(const std::vector<Pt>& quad, const std::vector<Pt>& square, I64 front_m) {
    const auto q = vecs(quad), s = vecs(square);
    return wp::plan_fronts_square(q, s, front_m);
}
// bound: plans_end_year(meta lookup) -> optional<int64>, with the lookup form of plans_tuning_from_meta.
inline std::optional<I64> engine_end_year(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return std::nullopt;
    const worldgen::db::WorldReader& w = opened.value();
    const auto e = wp::plans_end_year([&w](const std::string& key) { return w.meta(key); });
    if (!e) return std::nullopt;
    return static_cast<I64>(*e);
}
// plan_split_runs (the stage's split_runs as a seam), every sample bad: one closed sample comes back unchanged (9 A2).
inline bool engine_split_closed_one_sample() {
    const std::vector<wp::PlanVec> p = {{3, 3}, {3, 3}};
    const auto runs = wp::plan_split_runs(p, true, true);
    return runs.size() == 1U && runs[0].size() == 2U && runs[0][0].x == 3 && runs[0][1].y == 3;
}
// lot_quads(const PlanPart&) (16): the part is built by hand from the corners and the lot count.
inline std::vector<std::vector<Pt>> engine_lot_quads(const std::vector<Pt>& row, I64 n) {
    wi::PlanPart part{};   // PlanPart's points are PlanPoint {u, v}
    part.kind = 12;
    part.use = static_cast<decltype(part.use)>(n);
    for (const auto& [u, v] : row) part.points.push_back(wi::PlanPoint{static_cast<std::int32_t>(u), static_cast<std::int32_t>(v)});
    std::vector<std::vector<Pt>> out;
    for (const auto& q : wi::lot_quads(part)) {
        std::vector<Pt> c;
        for (const auto& x : q) c.push_back({static_cast<I64>(x.u), static_cast<I64>(x.v)});
        out.push_back(c);
    }
    return out;
}
inline I64 index_lots(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).lots(plan)); }
inline I64 index_tunnel_of(const std::string& path, I64 plan, I64 seq) {
    const auto* t = p608api::idx(path).tunnel_of(plan, static_cast<int>(seq));
    return t == nullptr ? 0 : static_cast<I64>(t->seq);
}
inline bool index_fronts(const std::string& path, I64 plan, I64 seq) { return p608api::idx(path).fronts(plan, static_cast<int>(seq)); }
inline std::vector<I64> decay_style(int decay) {
    const wi::PlanDecayStyle s = wi::plan_decay_style(decay);
    return {s.fill16, s.plot16, s.wall_mod, s.wall_keep_lt, s.street_dotted ? 1 : 0, s.streets ? 1 : 0, s.plots_filled ? 1 : 0};
}
inline std::vector<std::string> part_words() {
    std::vector<std::string> out;
    for (int k = 1; k <= 12; ++k) out.emplace_back(wi::plan_part_word(k));
    return out;
}
// bound: plan_use_word(kind, use).
inline std::vector<std::string> use_words() {
    std::vector<std::string> out = {std::string(wi::plan_use_word(5, 6))};
    for (int u = 17; u <= 23; ++u) out.emplace_back(wi::plan_use_word(7, u));
    return out;
}
// bound: plan_legend() and plan_plot_legend() give rows with a `label`.
inline std::vector<std::string> legend_labels() {
    std::vector<std::string> out;
    for (const auto& r : wi::plan_legend()) out.emplace_back(r.label);
    for (const auto& r : wi::plan_plot_legend()) out.emplace_back(r.label);
    return out;
}
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&) { return std::nullopt; }

}  // namespace p608bapi
