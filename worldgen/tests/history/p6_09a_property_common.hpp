#pragma once

// Shared by the P6-09a golden, property and control tests: a world's rows, kinds, layers and the scans of
// p6_09a_checks.hpp run together. Not compiled by the test writer (p6_09a_api.hpp).

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "../timeline_support.hpp"
#include "p6_09a_checks.hpp"

namespace p609a_prop {

using I64 = std::int64_t;
using p508_check::I;
using p508_check::Row;
using p508_check::S;

inline std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (std::size_t i = 0; i < ms.size() && i < 12U; ++i) s += "\n  " + ms[i];
    if (ms.size() > 12U) s += "\n  ... " + std::to_string(ms.size() - 12U) + " more";
    return s;
}

// Everything 17 asks of one world: the reader port (N1 to N8) and invariants 2 to 9 and 12. `shipped_ids`: the
// world's data is the shipped root (invariant 12 names its thirteen kinds).
inline void scan(const std::string& path, const worldgen::data::ContentSet& content, bool shipped_ids) {
    CAPTURE(path);
    const p602_check::World W = p602_check::rows_of(path);
    const p609a_check::Kinds K = p609a_check::kinds_of(path, content);
    const auto reader = p609a_check::reader_problems(W);
    CHECK_MESSAGE(reader.empty(), all(reader));
    const I64 E = std::stoll(p609a_check::meta_of(path, "param.history_span"));
    const auto tuning = p609aapi::monsters_tuning(content);
    const auto bad = p609a_check::violations(W, K, E, tuning.at("floor_after_permille"), shipped_ids);
    CHECK_MESSAGE(bad.empty(), all(bad));
    // 3, 4, 9: the layers
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    const p609a_f::Grid g = p609a_check::grid_of(r);
    std::map<std::string, I64> biome_id;
    std::map<I64, std::string> biome_key;
    for (const Row& b : p609a_check::table_rows(path, "biome")) {
        biome_id[S(b, 1)] = I(b, 0);
        biome_key[I(b, 0)] = S(b, 1);
    }
    std::map<std::string, std::map<std::string, I64>> weights;
    for (const worldgen::data::KindContent& k : content.kinds) {
        if (k.kind != "monster") continue;
        for (const worldgen::data::Definition& def : k.definitions) weights[def.id] = p609aapi::biome_weights(def);
    }
    const auto lay = p609a_check::layer_violations(W, K, g, biome_id, weights, p609a_check::table_rows(path, "region_biome"),
                                                   biome_key, tuning.at("prey_shore_cells"));
    CHECK_MESSAGE(lay.empty(), all(lay));
}

// The [stats] lines of 12 in a report text against the rows.
inline void stats_match(const std::string& path, const worldgen::data::ContentSet& content, const std::string& report) {
    const p602_check::World W = p602_check::rows_of(path);
    const auto want = p609a_check::stats(W, p609a_check::kinds_of(path, content));
    for (const std::string& key : p609aapi::stats_keys()) {
        CAPTURE(key);
        CHECK_MESSAGE(("\n" + report).find("\n" + key + " = " + want.at(key) + "\n") != std::string::npos, want.at(key));
    }
}

}  // namespace p609a_prop
