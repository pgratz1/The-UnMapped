#pragma once

// P6-06a (docs/specs/p6-06a-ferries-and-mark-sizes.md r1): the test writer's helpers over the ports p6_03_checks.hpp
// and p6_05_checks.hpp. Needs no new library API. The ferry search itself is not ported: rows of the ferry grids come
// from the golden file (p6_06a_ferries_reference.py), whose hand values are restated in the unit tests.
//
//   - golden_rows(grid): the golden's `row <grid> ...` lines as the port's rows;
//   - ferry_corruptions: the reference's corrupt copies (W1-ferry-off, W1-trace5, W1-trail-trace4, W7-two-runs,
//     W7-pinch, W7-no-run), each with its routes.ferry_permille;
//   - Index: RoadIndex's ferry(id), crossing(cell) and width_at(cell) of 2.7 on rows and the water layer (readings
//     F-T6 and F-T7 of docs/reviews/p6-06a-tests-notes.md).

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_checks.hpp"

namespace p606a_f {

using p603_f::I32;
using p603_f::I64;
using p603_f::Row;

inline std::vector<std::string> words(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> out;
    for (std::string w; in >> w;) out.push_back(w);
    return out;
}

// A `row` line of the routes references: `row <grid> id kind width from to fsite tsite builder partner built_year
// built_event ended_year|NULL ending trace cells points_hex`.
inline Row row_of_words(const std::vector<std::string>& w, std::size_t at) {
    REQUIRE(w.size() >= at + 16);
    const auto n = [&](std::size_t k) { return static_cast<I64>(std::stoll(w[at + k])); };
    Row r;
    r.id = n(0);
    r.kind = n(1);
    r.width = n(2);
    r.from_settlement = n(3);
    r.to_settlement = n(4);
    r.from_site = n(5);
    r.to_site = n(6);
    r.builder = n(7);
    r.partner = n(8);
    r.built_year = n(9);
    r.built_event = n(10);
    if (w[at + 11] != "NULL") r.ended_year = n(11);
    r.ending_event = n(12);
    r.trace = n(13);
    r.cells = n(14);
    r.points = p603_f::unhex(w[at + 15]);
    return r;
}
inline std::vector<Row> rows_from_lines(const std::vector<std::string>& lines, const std::string& grid) {
    std::vector<Row> out;
    for (const std::string& l : lines) {
        const auto w = words(l);
        if (w.size() >= 2 && w[0] == "row" && w[1] == grid) out.push_back(row_of_words(w, 2));
    }
    return out;
}

inline const p603_f::GridDef& grid_def(const std::string& name) {
    static const std::vector<p603_f::GridDef> all = p603_f::parse_grids();
    for (const auto& g : all) {
        if (g.name == name) return g;
    }
    FAIL("grids.txt has no grid " << name);
    return all.front();
}
inline p603_f::Inputs grid(const std::string& name) { return p603_f::grid_inputs(grid_def(name)); }
inline std::vector<std::pair<I64, I64>> xy_of(const std::vector<I32>& cs, I64 N) {
    std::vector<std::pair<I64, I64>> out;
    for (const I32 c : cs) out.emplace_back(c % N, c / N);
    return out;
}
inline std::string xy(I64 c, I64 N) { return std::to_string(c % N) + "," + std::to_string(c / N); }

// --- 2.7 RoadIndex on rows: ferry, crossing, width_at --------------------------------------------------------------
struct Index {
    const p603_f::Grid* g = nullptr;
    I64 N = 0;
    std::map<I64, Row> rows;
    std::set<I32> xing;                  // crossing cells of trace-4 rows
    std::map<I32, std::vector<Row>> land;   // rows of kinds 1 to 3 holding the cell outside their own crossing
    Index(const p603_f::Grid& grid, const std::vector<Row>& rs, I64 n) : g(&grid), N(n) {
        for (const Row& r : rs) {
            rows[r.id] = r;
            if (r.kind < 1 || r.kind > 3) continue;
            const std::set<I32> own = p603_f::crossing_cells(grid, r, N);
            xing.insert(own.begin(), own.end());
            for (const I32 c : p603_f::cells_of(r, N)) {
                if (own.count(c) == 0U) land[c].push_back(r);
            }
        }
    }
    [[nodiscard]] std::optional<std::array<I32, 4>> ferry(I64 id) const {
        const auto it = rows.find(id);
        if (it == rows.end() || (it->second.kind != 1 && it->second.kind != 2) || it->second.trace != p603_f::TRACE_FERRY) return std::nullopt;
        const auto cs = p603_f::cells_of(it->second, N);
        const auto sp = p603_f::crossing_span(*g, cs);
        if (!sp) return std::nullopt;
        return std::array<I32, 4>{cs[sp->first - 1], cs[sp->first], cs[sp->second], cs[sp->second + 1]};
    }
    [[nodiscard]] int before(I32 c) const {   // P6-03 13.5
        const I64 w = g->water[p603_f::sz(c)];
        if (w >= p603_f::LAKE || (w == 1 && g->river[p603_f::sz(c)] >= p603_f::BRIDGE_CLASS)) return 2;
        return w == 1 ? 1 : 0;
    }
    [[nodiscard]] int crossing(I32 c) const {
        const auto it = land.find(c);
        const bool on = it != land.end();
        if (on && before(c) == 2 && std::any_of(it->second.begin(), it->second.end(), [](const Row& r) { return r.trace >= 1 && r.trace <= 3; })) return 2;
        if (xing.count(c) != 0U) return 3;
        return on ? before(c) : 0;
    }
    [[nodiscard]] int width_at(I32 c) const {
        const auto it = land.find(c);
        if (it == land.end()) return 0;
        I64 m = 0;
        for (const Row& r : it->second) m = std::max(m, r.width);
        return static_cast<int>(m);
    }
};
inline const char* crossing_word(int c) { return c == 3 ? "ferry" : c == 2 ? "bridge" : c == 1 ? "ford" : "none"; }

// --- the reader's ferry corruptions (the reference's ferry_corruptions) --------------------------------------------
struct Corruption {
    std::string label;
    std::vector<Row> rows;
    I64 ferry_limit = 0;
};
inline p603_f::Bytes chain(I64 N, const std::vector<std::pair<I64, I64>>& pts) {
    std::vector<I32> cs;
    for (const auto& [x, y] : pts) cs.push_back(static_cast<I32>(y * N + x));
    return p603_f::encode_points(cs, N);
}
inline std::vector<Corruption> ferry_corruptions(const std::string& name, const p603_f::Inputs& w, const std::vector<Row>& rows) {
    const I64 N = w.N;
    std::vector<Corruption> out;
    std::vector<std::size_t> ferry_rows;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].trace == p603_f::TRACE_FERRY) ferry_rows.push_back(i);
    }
    if (name == "ferry-lake" && !ferry_rows.empty()) {
        out.push_back({"W1-ferry-off", rows, 0});
        std::vector<Row> c = rows;
        c[ferry_rows[0]].trace = 5;
        out.push_back({"W1-trace5", c, w.ferry_limit});
    }
    if (name == "ferry-twice") {
        std::vector<Row> c = rows;
        for (Row& r : c) {
            if (r.kind == 3) {
                r.trace = p603_f::TRACE_FERRY;
                break;
            }
        }
        out.push_back({"W1-trail-trace4", c, w.ferry_limit});
    }
    if (name == "ferry-ties" && !ferry_rows.empty()) {
        std::vector<Row> c = rows;
        const std::vector<std::pair<I64, I64>> pts = {{3, 4}, {4, 4}, {5, 4}, {6, 4}, {7, 4}, {8, 4}, {9, 4}};
        c[ferry_rows[0]].cells = static_cast<I64>(pts.size());
        c[ferry_rows[0]].points = chain(N, pts);
        out.push_back({"W7-two-runs", c, w.ferry_limit});
    }
    if (name == "ferry-none") {
        std::vector<Row> c = rows;
        const std::vector<std::pair<I64, I64>> pts = {{0, 3}, {1, 3}, {2, 3}, {3, 3}, {4, 4}, {5, 4}, {6, 4}, {7, 3}};
        c[0].trace = p603_f::TRACE_FERRY;
        c[0].cells = static_cast<I64>(pts.size());
        c[0].points = chain(N, pts);
        out.push_back({"W7-pinch", c, w.ferry_limit});
    }
    if (name == "ferry-land") {
        std::vector<Row> c = rows;
        c[0].trace = p603_f::TRACE_FERRY;
        out.push_back({"W7-no-run", c, w.ferry_limit});
    }
    return out;
}

}  // namespace p606a_f
