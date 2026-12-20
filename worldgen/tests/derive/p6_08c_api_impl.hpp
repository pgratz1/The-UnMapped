#pragma once

// P6-08c integration (docs/specs/p6-08b-richer-race-kits.md r4, 16 and 17): the only file of the P6-08c tests that names
// the engineer's new functions. Compiled only with UNMAPPED_P608C_API (p6_08c_api.hpp). The names are the spec's (16); the
// exact signatures are marked GUESS where the spec does not give them. Adapt this file only.

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <sstream>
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
inline std::string great_word(int code) { return std::string(wi::plan_great_word(code)); }   // namespace inspect
inline std::string gov_word(int code) { return std::string(wi::plan_gov_word(code)); }        // r4 16
inline std::string form_word(int form) { return std::string(wi::plan_form_word(form)); }      // r4 16
inline I64 index_form(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).form(plan)); }   // PlanIndex::form
inline I64 index_guild_halls(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).guild_halls(plan)); }
inline I64 index_shops(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).shops(plan)); }
inline I64 index_sliver(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).sliver(plan)); }   // r5
inline bool index_has_link(const std::string& path, I64 plan) { return p608api::idx(path).link_of(plan) != nullptr; }
inline I64 index_moved_m(const std::string& path, I64 plan) { return static_cast<I64>(p608api::idx(path).moved_m(plan)); }
inline std::string sliver_word(int v) { return std::string(wi::plan_sliver_word(v)); }
inline std::string link_word(int kind) { return std::string(wi::plan_use_word(kind, 8)); }
inline std::array<I64, 4> sliver_test(const std::vector<std::pair<I64, I64>>& v, std::pair<I64, I64> c, I64 r, I64 across_kind, I64 fill_min) {
    REQUIRE(v.size() == 16U);
    std::array<wp::PlanVec, 16> pts{};
    for (std::size_t k = 0; k < 16; ++k) pts[k] = wp::PlanVec{v[k].first, v[k].second};
    const wp::PlanSliverMeasure m = wp::plan_sliver_test(std::span<const wp::PlanVec, 16>(pts), wp::PlanVec{c.first, c.second}, r, across_kind, fill_min);
    return {m.fill, m.across, m.need, m.passes ? 1 : 0};
}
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
// plan_text(const PlanRow&, const PlanIndex&) of 16; the plan is a site_plan id.
inline std::string plan_text_of(const std::string& path, I64 plan) {
    const auto& index = p608api::idx(path);
    const wi::PlanRow* row = index.row(plan);
    return row == nullptr ? std::string() : wi::plan_text(*row, index);
}
inline std::vector<std::string> field_names(const std::string& kind) {
    std::vector<std::string> out;
    if (kind == "derive") {
        for (const auto& f : wp::plans_fields()) out.push_back(f.name);
    } else {
        for (const auto& f : wp::plan_kit_fields()) out.push_back(f.name);
    }
    return out;
}
// derive_plan_on_grid (16): map GridSpec to PlanGrid, run the seam and print those of the reference's grid_facts lines
// that the seam's result holds (the stored row and parts and the counters; integration: the reference's internal logs,
// lanes, plots, rays and towers by ray, are not part of the library's result). engine_grid_fact says which golden lines
// these are; the golden test compares exactly those.
inline bool engine_grid_fact(const std::string& fact) {
    if (fact.rfind("meta ", 0) == 0) return true;
    const std::size_t sp = fact.find(' ');
    if (fact.empty() || fact[0] != 's' || sp == std::string::npos) return false;
    const std::string rest = fact.substr(sp + 1);
    for (const char* k : {"part ", "row ", "count kind ", "veil ", "dwellings ", "towers ", "arcs ", "sliver ", "link "}) {
        if (rest.rfind(k, 0) == 0) return true;
    }
    return false;
}
namespace grid_detail {
inline std::int64_t tok_i(const std::vector<std::string>& t, std::size_t i) { return std::stoll(t.at(i)); }
inline std::optional<std::int64_t> tok_opt(const std::vector<std::string>& t, std::size_t i) {
    return t.at(i) == "-" ? std::nullopt : std::optional<std::int64_t>(std::stoll(t.at(i)));
}
inline std::string d(std::int64_t v) { return std::to_string(v); }
}  // namespace grid_detail
inline std::optional<std::vector<std::string>> engine_grid_facts(const GridSpec& g) {
    using namespace grid_detail;
    namespace db = worldgen::db;
    wp::PlanGrid pg;
    pg.seed = 0;
    pg.n = g.n;
    pg.end_year = g.E;
    const auto n2 = static_cast<std::size_t>(g.n * g.n);
    const auto layer = [&](const std::string& name, std::int64_t dflt) {
        std::vector<std::int64_t> v(n2, g.fill.count(name) ? g.fill.at(name) : dflt);
        const auto it = g.rows.find(name);
        if (it != g.rows.end()) {
            REQUIRE(it->second.size() == static_cast<std::size_t>(g.n));
            for (std::size_t y = 0; y < it->second.size(); ++y) {
                REQUIRE(it->second[y].size() == static_cast<std::size_t>(g.n));
                for (std::size_t x = 0; x < it->second[y].size(); ++x) v[y * static_cast<std::size_t>(g.n) + x] = it->second[y][x];
            }
        }
        return v;
    };
    for (const std::int64_t e : layer("elevation", 0)) pg.elevation.push_back(static_cast<std::int16_t>(e));
    for (const std::int64_t e : layer("water", 0)) pg.water.push_back(static_cast<std::uint8_t>(e));
    for (const std::int64_t e : layer("river", 0)) pg.river.push_back(static_cast<std::uint8_t>(e));
    for (const std::int64_t e : layer("flow_dir", 8)) pg.flow_dir.push_back(static_cast<std::uint8_t>(e));
    for (const std::int64_t e : layer("region", 0)) pg.region_layer.push_back(static_cast<std::uint16_t>(e));   // r5
    wd::ContentSet content = p608api::shipped();
    for (const auto& [key, edits] : g.kits) content = p608api::with_fields(content, "plan_kit", key, edits);
    if (!g.tuning.empty()) content = p608api::with_fields(content, "derive", "plans", g.tuning);
    pg.tuning = wp::plans_tuning_from(content);
    const char* keys[6] = {"dwarf", "elf", "faerie", "goblin", "human", "orc"};
    std::vector<std::pair<std::int64_t, std::string>> races;
    for (const auto& t : g.lines) {
        if (t[0] == "race") races.emplace_back(tok_i(t, 1), t.at(2));
    }
    if (races.empty()) {
        for (std::int64_t i = 0; i < 6; ++i) races.emplace_back(i + 1, keys[i]);
    }
    for (const auto& [id, key] : races) {
        db::RaceRow r;
        r.id = id;
        r.key = key;
        r.present = 1;
        pg.races.push_back(r);
    }
    pg.kits = wp::plan_kits_for_races(wp::plan_kits_from(content), pg.races);
    std::vector<std::int64_t> ids;
    for (const auto& t : g.lines) {
        if (t[0] == "settlement") {   // id x y founder_civ founded_year owner kind pop ruined_year|- ending
            db::SettlementRow r;
            r.id = tok_i(t, 1);
            r.x = tok_i(t, 2);
            r.y = tok_i(t, 3);
            r.founder_civ = tok_i(t, 4);
            r.founded_year = tok_i(t, 5);
            r.owner_civ = tok_i(t, 6);
            r.kind = tok_i(t, 7);
            r.population = tok_i(t, 8);
            r.ruined_year = tok_opt(t, 9);
            r.ending = tok_i(t, 10);
            r.status = r.ruined_year ? 3 : 1;
            pg.settlements.push_back(r);
            ids.push_back(r.id);
        } else if (t[0] == "census") {   // settlement year owner kind population
            db::SettlementCensusRow r;
            r.settlement = tok_i(t, 1);
            r.year = tok_i(t, 2);
            r.owner_civ = tok_i(t, 3);
            r.kind = tok_i(t, 4);
            r.population = tok_i(t, 5);
            pg.census.push_back(r);
        } else if (t[0] == "share") {   // settlement race year share
            db::SettlementRaceRow r;
            r.settlement = tok_i(t, 1);
            r.race = tok_i(t, 2);
            r.year = tok_i(t, 3);
            r.share = tok_i(t, 4);
            pg.settlement_races.push_back(r);
        } else if (t[0] == "civ") {   // id race capital ended|-
            db::CivilizationRow r;
            r.id = tok_i(t, 1);
            r.race = tok_i(t, 2);
            r.capital = tok_i(t, 3);
            r.ended_year = tok_opt(t, 4);
            pg.civilizations.push_back(r);
        } else if (t[0] == "site") {   // id kind x y settlement origin ended|-
            db::SiteRow r;
            r.id = tok_i(t, 1);
            r.kind = tok_i(t, 2);
            r.x = tok_i(t, 3);
            r.y = tok_i(t, 4);
            r.settlement = tok_i(t, 5);
            r.origin_year = tok_i(t, 6);
            r.ended_year = tok_opt(t, 7);
            pg.sites.push_back(r);
        } else if (t[0] == "road") {   // id kind width from to built ended|- trace x,y;x,y;...
            wp::PlanRoad r;
            r.id = tok_i(t, 1);
            r.kind = static_cast<int>(tok_i(t, 2));
            r.width = static_cast<int>(tok_i(t, 3));
            r.from_settlement = tok_i(t, 4);
            r.to_settlement = tok_i(t, 5);
            r.built_year = tok_i(t, 6);
            r.ended_year = tok_opt(t, 7);
            r.trace = static_cast<int>(tok_i(t, 8));
            if (t.size() > 9) {
                std::stringstream cells(t[9]);
                for (std::string c; std::getline(cells, c, ';');) {
                    const std::size_t comma = c.find(',');
                    const std::int64_t x = std::stoll(c.substr(0, comma)), y = std::stoll(c.substr(comma + 1));
                    r.cells.push_back(static_cast<std::int32_t>(y * g.n + x));
                }
            }
            pg.roads.push_back(r);
        } else if (t[0] == "race") {
        } else {
            FAIL("grid " << g.name << ": the seam does not read line kind " << t[0]);
        }
    }
    std::sort(ids.begin(), ids.end());
    std::vector<std::string> out;
    std::array<std::int64_t, wp::PLANS_COUNTER_COUNT> sum{};
    std::int64_t floor_applied = 0;
    for (const std::int64_t id : ids) {
        pg.settlement = id;
        const wp::PlanGridResult res = wp::derive_plan_on_grid(pg);
        if (!res.found) continue;
        const std::string s = "s" + d(id);
        std::vector<std::vector<wp::PlanVec>> pts;
        for (const db::PlanPartRow& p : res.parts) {
            auto dec = wp::decode_plan_points(p.points);
            REQUIRE(dec.has_value());
            pts.push_back(*dec);
        }
        for (int kind = 1; kind <= 15; ++kind) {
            std::int64_t c = 0;
            for (const db::PlanPartRow& p : res.parts) c += p.kind == kind ? 1 : 0;
            out.push_back(s + " count kind " + d(kind) + " " + d(c));
        }
        for (std::size_t i = 0; i < res.parts.size(); ++i) {
            const db::PlanPartRow& p = res.parts[i];
            std::string ps;
            for (std::size_t j = 0; j < pts[i].size(); ++j) ps += (j ? ";" : "") + d(pts[i][j].x) + "," + d(pts[i][j].y);
            out.push_back(s + " part " + d(static_cast<std::int64_t>(i) + 1) + " kind " + d(p.kind) + " use " + d(p.use) + " race " +
                          d(p.race) + " width " + d(p.width) + " ref " + d(p.ref) + " pts " + ps);
        }
        const db::SitePlanRow& r = res.row;
        const std::int64_t rv[19] = {r.id,   r.owner_type, r.owner_id, r.kit,  r.owner_kit, r.year,  r.anchor_x,
                                     r.anchor_y, r.unit, r.cx,       r.cy,   r.radius,    r.axis,  r.walled,
                                     r.decay, r.ruin,  r.stone,    r.clear_inner, r.clear_outer};
        std::string row = s + " row";
        for (const std::int64_t v : rv) row += " " + d(v);
        out.push_back(row);
        out.push_back(s + " veil " + d(r.veil) + " " + d(r.veil_welcome));
        std::int64_t links = 0;
        for (const db::PlanPartRow& p : res.parts) links += p.kind == 5 && p.use == 8 ? 1 : 0;
        out.push_back(s + " sliver " + d(r.sliver));   // r5
        out.push_back(s + " link " + d(links));
        std::int64_t dwell = 0, tg = 0, tw = 0, arcs = 0;
        for (std::size_t i = 0; i < res.parts.size(); ++i) {
            const db::PlanPartRow& p = res.parts[i];
            if (p.kind == 12) dwell += p.use;
            if (p.kind == 14) dwell += static_cast<std::int64_t>(pts[i].size());
            if (p.kind == 15 && p.use == 2) ++tg;
            if (p.kind == 15 && p.use == 1) ++tw;
            if (p.kind == 5 && p.use == 7) ++arcs;
        }
        out.push_back(s + " dwellings " + d(dwell));
        out.push_back(s + " towers gate " + d(tg) + " wall " + d(tw));
        out.push_back(s + " arcs " + d(arcs));
        const wp::PlansCounters& c = res.counters;
        const std::int64_t cv[wp::PLANS_COUNTER_COUNT] = {
            c.empty, c.landmarks_unplaced, 0, c.rays_cut, c.recentred, c.landmarks_by_access, c.landmarks_unreached,
            c.civic_unplaced, c.floor_missed, c.gate_only, c.needle_capped, c.great_missed, c.dwelling_missed,
            c.gov_missed, c.guild_hall_unplaced, c.shop_missed, c.needle_undone, c.sliver[0], c.sliver[1], c.sliver[2], c.sliver[3],
            c.sliver[4]};
        for (std::size_t k = 0; k < wp::PLANS_COUNTER_COUNT; ++k) sum[k] += cv[k];
        floor_applied = c.floor_applied;
    }
    out.push_back("meta empty " + d(sum[0]) + " landmarks_unplaced " + d(sum[1]) + " floor_applied " + d(floor_applied) +
                  " rays_cut " + d(sum[3]));
    out.push_back("meta recentred " + d(sum[4]) + " landmarks_by_access " + d(sum[5]) + " landmarks_unreached " + d(sum[6]) +
                  " civic_unplaced " + d(sum[7]) + " floor_missed " + d(sum[8]));
    out.push_back("meta gate_only " + d(sum[9]) + " needle_capped " + d(sum[10]) + " great_missed " + d(sum[11]) +
                  " dwelling_missed " + d(sum[12]) + " gov_missed " + d(sum[13]) + " guild_hall_unplaced " + d(sum[14]) +
                  " shop_missed " + d(sum[15]) + " needle_undone " + d(sum[16]) + " sliver_moved " + d(sum[17]) + " sliver_steep " +
                  d(sum[18]) + " sliver_ruin " + d(sum[19]) + " sliver_forced " + d(sum[20]) + " sliver_failed " + d(sum[21]));
    return out;
}

}  // namespace p608capi
