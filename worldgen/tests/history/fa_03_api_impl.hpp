#pragma once

// FA-03 integration: the functions fa_03_api.hpp declares under "Integration", written against the spec's names
// (docs/specs/fa-03-guilds.md r1, 13.2, 13.3, 3.2, 15 item 12). Compiled only with UNMAPPED_FA03_API. A compile error
// here names a signature that differs from the spec: report it, then adapt this file only.

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "p3_04_engine_api.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/history_browser.hpp"
#include "worldgen/inspect/history_report.hpp"

namespace fa03api {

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

inline std::vector<std::int64_t> timeline_guilds_at(const std::string& path, std::int64_t year) {
    return impl::loaded(path).timeline.guilds_at(year);
}
inline std::int64_t timeline_guild_kind_of(const std::string& path, std::int64_t faction) {
    return impl::loaded(path).timeline.guild_kind_of(faction);
}
inline std::vector<std::int64_t> timeline_chapters_at(const std::string& path, std::int64_t settlement,
                                                      std::int64_t year) {
    return impl::loaded(path).timeline.chapters_at(settlement, year);
}
inline std::vector<std::int64_t> timeline_chapter_places_at(const std::string& path, std::int64_t guild,
                                                            std::int64_t year) {
    return impl::loaded(path).timeline.chapter_places_at(guild, year);
}
inline std::int64_t timeline_guild_house_at(const std::string& path, std::int64_t guild, std::int64_t year) {
    return impl::loaded(path).timeline.guild_house_at(guild, year);
}
inline std::string side_word(std::int64_t side) { return std::string(worldgen::history::guild_side_word(side)); }
inline std::string guild_block(const std::string& path, std::int64_t guild) {
    const auto& h = impl::loaded(path);
    auto idx = worldgen::inspect::BrowserIndex::build(h);
    REQUIRE(idx.ok());
    std::string s;
    for (const auto& t : idx.value().guild_block(h, guild)) s += t.text + "\n";   // 13.3: the [guilds] line
    return s;
}
inline std::string world_without_guilds(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                        const std::string& tag) {
    // 15 item 12: the history stage with GuildsSubsystem not installed. The engineer gives the seam (as
    // fa01api::world_without_vassalage does for the vassalage); until then the case reports it.
    (void)seed;
    (void)size;
    (void)content;
    (void)tag;
    return {};
}
inline std::vector<std::string> seam_problems(const wd::ContentSet&) {
    // 3.2: raise_founder, add_faction_seam, open_site and end_site_seam for kind 8, living_figures and standing are
    // engine members with no test seam in the spec; the reference's checks of G2, G7, G8 and G12 on every generated
    // world (whose rows these seams write) stand in. Replace with a test seam's check if the engineer adds one.
    return {"not testable: the seams of 3.2 have no test entry (18.2 item 11 is covered by the rows checks)"};
}
}  // namespace fa03api
