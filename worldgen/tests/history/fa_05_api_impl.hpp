#pragma once

// FA-05 integration: the functions fa_05_api.hpp declares under "Integration", written against the spec's names
// (docs/specs/fa-05-stage-close.md r1, 7 items 2, 4 and 8; 16.1's span-12000 case). Compiled only with
// UNMAPPED_FA05_API. A compile error here names a signature that differs from the spec: report it, then adapt this file
// only.

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "../p3_03_chronology_support.hpp"
#include "worldgen/history/figures.hpp"
#include "worldgen/history/orders.hpp"
#include "worldgen/history/pantheon.hpp"
#include "worldgen/pipeline.hpp"

namespace fa05api {

// 16.1 (item 42 of 0): a world of the shipped pipeline with --history-span `span` (every race, auto civilizations).
inline std::string generated_span(std::uint64_t seed, std::int64_t size, std::int64_t span, const wd::ContentSet& content,
                                  const std::string& tag) {
    static std::map<std::string, std::string> cache;
    const std::string key = tag + "-" + std::to_string(seed) + "-" + std::to_string(size) + "-" + std::to_string(span);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    const chrono_api::Params p = chrono_test::params_with(span, chrono_test::races_of_text("all"));
    const std::string path = chrono_test::world_dir().file("fa05-span-" + key + ".db");
    const worldgen::WorldParams wp = chrono_test::world_params(seed, size, p, content, std::nullopt, 1);
    REQUIRE(worldgen::generate_world(wp, content, path, worldgen::db::Overwrite::refuse).ok());
    cache[key] = path;
    return path;
}

// 7 items 2 and 4 are signatures (checked at compile time); 8 is one function in orders.hpp.
namespace seam_detail {
using HiddenIn = decltype(std::declval<const worldgen::history::DivineView&>().hidden_in(std::int64_t{0}));
using FigureName = decltype(std::declval<const worldgen::history::FiguresSubsystem&>().figure_name(std::int64_t{0}));
}  // namespace seam_detail

inline std::vector<std::pair<std::string, std::string>> seam_checks() {
    std::vector<std::pair<std::string, std::string>> out;
    out.emplace_back("7 item 2: DivineView::hidden_in returns std::vector<std::int64_t> by value",
                     std::is_same_v<seam_detail::HiddenIn, std::vector<std::int64_t>> ? "" : "returns another type");
    out.emplace_back("7 item 4: FiguresSubsystem::figure_name returns std::string",
                     std::is_same_v<seam_detail::FigureName, std::string> ? "" : "returns another type");
    return out;
}

inline std::int64_t vacancy_of(std::string_view kind) { return worldgen::history::vacancy_of(kind); }

}  // namespace fa05api
