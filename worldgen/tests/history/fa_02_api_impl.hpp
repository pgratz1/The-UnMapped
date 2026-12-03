#pragma once

// FA-02 integration: the functions fa_02_api.hpp declares under "Integration", written against the spec's names
// (docs/specs/fa-02-faiths.md r2, 13.2, 13.3, 2.2). Compiled only with UNMAPPED_FA02_API. A compile error here names a
// signature that differs from the spec: report it, then adapt this file only.

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "p3_04_engine_api.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/history_browser.hpp"
#include "worldgen/inspect/history_report.hpp"
#include "worldgen/inspect/layer_catalogue.hpp"   // 13.2: following_word (or timeline.hpp, the engineer's choice)

namespace fa02api {

namespace impl {
inline const worldgen::history::LoadedHistory& loaded(const std::string& path) {
    static std::map<std::string, worldgen::history::LoadedHistory> cache;
    if (const auto it = cache.find(path); it != cache.end()) return it->second;
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    auto h = worldgen::history::load_history(r);
    REQUIRE_MESSAGE(h.ok(), "load_history failed: " << (h.ok() ? std::string() : h.error().message));
    return cache.emplace(path, std::move(h).value()).first->second;
}
}  // namespace impl

inline std::vector<std::int64_t> timeline_hidden_at(const std::string& path, std::int64_t settlement,
                                                    std::int64_t year) {
    return impl::loaded(path).timeline.hidden_at(settlement, year);
}
inline std::vector<std::int64_t> timeline_hidden_places_at(const std::string& path, std::int64_t faction,
                                                           std::int64_t year) {
    return impl::loaded(path).timeline.hidden_places_at(faction, year);
}
inline std::int64_t timeline_worship_at(const std::string& path, std::int64_t faction, std::int64_t civ,
                                        std::int64_t year) {
    return impl::loaded(path).timeline.worship_at(faction, civ, year);
}
inline std::int64_t timeline_following_word_at(const std::string& path, std::int64_t faction, std::int64_t year) {
    return impl::loaded(path).timeline.following_word_at(faction, year);
}
inline std::string following_word(std::int64_t code) { return std::string(worldgen::inspect::following_word(code)); }
inline std::string faith_block(const std::string& path, std::int64_t faction) {
    const auto& h = impl::loaded(path);
    auto idx = worldgen::inspect::BrowserIndex::build(h);
    REQUIRE(idx.ok());
    std::string s;
    for (const auto& t : idx.value().cult_block(h, faction)) s += t.text + "\n";   // 13.3: the [faiths] line
    return s;
}
inline std::vector<std::string> godstate_problems(const wd::ContentSet&) {
    // 2.2: GodState::def is private and the spec gives no seam; the reference's replay (which equals the engine table
    // for table) is the check of item 11. Replace with a test seam's check if the engineer adds one.
    return {"not testable: GodState has no public seam (17.2 item 11 is covered by the replay)"};
}

}  // namespace fa02api
