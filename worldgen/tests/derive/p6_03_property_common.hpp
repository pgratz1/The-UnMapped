#pragma once

// P6-03 road network (docs/specs/p6-03-road-network.md r1) 21, 24.2 item 12: the checks every property world runs.
// Invariants 1 to 6 and 8 (p603_f::invariants, through the port's W1 to W8 first), 7 as L-N6 restates it (the port's
// network, the search of 5 then the smoothing of L-N6, replayed on the world equals the stored rows byte for byte; and
// per row, p603_f::smoothing_per_row), the meta keys of L-N2 and L-N5, 9 (every table but `road` and `meta` and every layer equal the
// same build's --until history world), 10 (Timeline::roads_at), and RoadIndex::load accepting the world with the
// port's rows.

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_api.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/reader.hpp"

namespace p603_prop {

using namespace p603_f;

// Every table but `road` and `meta`, and every layer, as name -> sha256 of its rows or values.
inline std::map<std::string, std::string> content_hashes(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const worldgen::db::WorldReader& r = opened.value();
    std::map<std::string, std::string> out;
    auto ts = r.tables();
    REQUIRE(ts.ok());
    for (const auto& t : ts.value()) {
        if (t.name == "road" || t.name == "meta") continue;
        // P6-04 (0.46.0): the stage sites after routes fills four tables of its own (empty under --until history)
        if (t.name == "derived_site" || t.name == "site_layout" || t.name == "dungeon" || t.name == "event_site") continue;
        if (t.name == "land_mark" || t.name == "rock_district" || t.name == "plan_kit" || t.name == "plan_part" || t.name == "land_mood" || t.name == "creature_kind" || t.name == "creature_rule" || t.name == "creature_place" || (t.name.rfind("sky_", 0) == 0 || t.name.rfind("structure", 0) == 0) || t.name == "site_plan" || t.name == "layer") continue;   // P6-07a: the new layer and its table
        if (t.name == "dungeon_prize" || t.name == "spellbook") continue;
        if (t.name == "chronicle" || t.name.rfind("quest_", 0) == 0 || t.name.rfind("matter", 0) == 0) continue;   // P6-07 (0.51.0): the stage hooks after spellbooks;   // P6-06 (0.49.0): the stage spellbooks after marks;
        // P6-04a (0.48.0): the stage sites' fifth table   // P6-05 (0.47.0): the stage marks after sites (its battles' places are derived sites)
        auto rows = r.table_rows(t.name);
        REQUIRE(rows.ok());
        std::string s;
        for (const auto& row : rows.value()) {
            for (const auto& c : row) {
                s += std::to_string(static_cast<int>(c.type)) + ":" + std::to_string(c.integer) + ":" + std::to_string(c.bytes.size()) + ":" +
                     c.bytes + "|";
            }
            s += "\n";
        }
        out["table " + t.name] = worldgen::sha256_hex(s);
    }
    for (const char* name : {"elevation", "water", "river", "walk_area", "region", "biome", "temperature", "rainfall"}) {
        auto l = r.read_layer(name);
        if (!l.ok()) continue;
        std::string s;
        std::visit([&](const auto& v) {
            for (const auto x : v) s += std::to_string(static_cast<long long>(x)) + ",";
        }, l.value().grid.values);
        out[std::string("layer ") + name] = worldgen::sha256_hex(s);
    }
    return out;
}

// The whole property check of one world; `history_path` is the same build's --until history world or "".
inline void check_world(const std::string& name, const std::string& path, const Tuning& t, const std::string& history_path) {
    CAPTURE(name);
    const Inputs w = load_world(path, t);
    REQUIRE_MESSAGE(w.stored.has_value(), name << " has no road table");
    const std::vector<Row>& rows = *w.stored;
    // reader and invariants 1 to 6, 8
    const auto bad = invariants(w, rows);
    CHECK_MESSAGE(bad.empty(), name << ": " << (bad.empty() ? "" : bad.front()) << " (" << bad.size() << ")");
    CHECK(p603api::index_problem(path).empty());
    // 7: the replay
    const Network net = network(w);
    CHECK(net.rows.size() == rows.size());
    CHECK(rows_hash(net.rows) == rows_hash(rows));
    if (rows_hash(net.rows) != rows_hash(rows)) {
        for (std::size_t k = 0; k < std::min(rows.size(), net.rows.size()); ++k) {
            if (!(rows[k] == net.rows[k])) {
                FAIL_CHECK("first differing row: stored " << row_line(rows[k]).substr(0, 160) << " port " << row_line(net.rows[k]).substr(0, 160));
                break;
            }
        }
    }
    // L-N2, L-N5: the meta keys the stage writes (the port's untraced count, the tuning's bridge limit)
    CHECK(w.meta.count("routes.trails_untraced") == 1U);
    CHECK((w.meta.count("routes.trails_untraced") != 0U && w.meta.at("routes.trails_untraced") == d(net.untraced)));
    CHECK((w.meta.count("routes.bridge_cells") != 0U && w.meta.at("routes.bridge_cells") == d(t.at("bridge_cells"))));
    CHECK((w.meta.count("routes.shared_ground") != 0U && w.meta.at("routes.shared_ground") == d(t.at("shared_ground"))));
    CHECK(w.meta.count("routes.lake_bridge_cells") == 0U);
    // L-N6 per row: the search replayed on the stored rows before each row; fixed cells (fords, bridges, works, shared
    // ground) unmoved and in order; the port's and the library's smoothing give the stored chain
    const RowSmoothing sm = smoothing_per_row(
        w, rows, [&](const LandRule& rule, const std::vector<I32>& c, const std::vector<U8>& mask, const std::vector<U8>* near, bool trail) {
            return p603api::engine_smooth(w.grid, rule, c, mask, near, trail);
        });
    CHECK_MESSAGE(sm.problems.empty(), name << ": " << (sm.problems.empty() ? "" : sm.problems.front()) << " (" << sm.problems.size() << ")");
    if (t.at("smooth_cells") == 0) CHECK(sm.changed == 0);
    // 10
    for (const I64 y : draw_years(w.E)) {
        std::vector<I64> want;
        for (const Row& r : rows) {
            if (r.kind != 3 && in_force(r, y)) want.push_back(r.built_event);
        }
        std::sort(want.begin(), want.end());
        auto got = p603api::timeline_roads_at(path, y);
        std::sort(got.begin(), got.end());
        CHECK_MESSAGE(got == want, "year " << y);
    }
    // 9
    if (!history_path.empty()) {
        const auto a = content_hashes(path), b = content_hashes(history_path);
        CHECK(a.size() == b.size());
        for (const auto& [k, v] : b) {
            CAPTURE(k);
            CHECK((a.count(k) != 0U && a.at(k) == v));
        }
    }
}

// The witnesses of 24.4 (a tier-2 and a tier-3 road, a shared cell, a bridge, a trail, a sea route, an old road).
inline std::set<std::string> witnesses(const std::string& path, const Tuning& t) {
    const Inputs w = load_world(path, t);
    std::set<std::string> s;
    if (!w.stored) return s;
    std::map<I64, I64> on;
    for (const Row& r : *w.stored) {
        s.insert("kind " + d(r.kind));
        if (r.kind == 1 || r.kind == 2) {
            s.insert("tier " + d(r.trace));
            for (const I32 c : cells_of(r, w.N)) {
                ++on[c];
                if (w.grid.water[sz(c)] == 1) s.insert(w.grid.river[sz(c)] >= BRIDGE_CLASS ? "bridge" : "ford");
            }
            if (old_road(r, w.E)) s.insert("old road");
        }
    }
    for (const auto& [c, n] : on) {
        if (n >= 2) s.insert("shared");
    }
    return s;
}

}  // namespace p603_prop
