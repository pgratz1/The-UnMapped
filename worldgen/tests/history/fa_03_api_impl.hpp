#pragma once

// FA-03 integration: the functions fa_03_api.hpp declares under "Integration", written against the spec's names
// (docs/specs/fa-03-guilds.md r1, 13.2, 13.3, 3.2, 15 item 12). Compiled only with UNMAPPED_FA03_API. A compile error
// here names a signature that differs from the spec: report it, then adapt this file only.

#include <array>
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
    // 13.3: the [guilds] line with its chapter lines. The implementation serves a guild faction through cult_block
    // (impl notes F-I15), not a separate guild_block.
    for (const auto& t : idx.value().cult_block(h, guild)) s += t.text + "\n";
    return s;
}
// 13.3, P4-05 4.4: (event id, kind, group code) of every browser entry, and the browser's search.
inline std::vector<std::array<std::int64_t, 3>> browser_groups(const std::string& path) {
    const auto& h = impl::loaded(path);
    auto idx = worldgen::inspect::BrowserIndex::build(h);
    REQUIRE(idx.ok());
    std::vector<std::array<std::int64_t, 3>> out;
    for (const auto& e : idx.value().events()) out.push_back({e.id, e.kind, static_cast<std::int64_t>(e.group)});
    return out;
}
inline std::string group_word(std::int64_t group) {
    return std::string(worldgen::inspect::event_group_word(static_cast<worldgen::inspect::EventGroup>(group)));
}
inline std::vector<std::pair<std::int64_t, std::int64_t>> search(const std::string& path, const std::string& query) {
    const auto& h = impl::loaded(path);
    auto idx = worldgen::inspect::BrowserIndex::build(h);
    REQUIRE(idx.ok());
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    for (const auto& m : idx.value().search(h, query, 1000)) out.emplace_back(m.type, m.id);
    return out;
}
// (id, kind, name) of every faction row.
inline std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::string>> factions(const std::string& path) {
    std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::string>> out;
    for (const auto& f : impl::loaded(path).tables.factions) out.push_back({{f.id, f.kind}, f.name});
    return out;
}
inline std::string world_without_guilds(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                        const std::string& tag) {
    // 15 item 12: the history stage with GuildsSubsystem not installed, through FA-01's stage wiring (Config::guilds).
    static std::map<std::string, std::string> cache;
    const std::string key = tag + "-" + std::to_string(seed) + "-" + std::to_string(size);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    fa01api::impl::Config cfg;
    cfg.guilds = false;
    const std::string path = fa01api::impl::generate_with(seed, size, content, "fa03-off-" + key + ".db", cfg, "");
    cache[key] = path;
    return path;
}
inline std::vector<std::string> seam_problems(const wd::ContentSet&) {
    // 3.2: raise_founder, add_faction_seam, open_site and end_site_seam for kind 8, living_figures and standing are
    // engine members with no test seam in the spec; the reference's checks of G2, G7, G8 and G12 on every generated
    // world (whose rows these seams write) stand in. Replace with a test seam's check if the engineer adds one.
    return {"not testable: the seams of 3.2 have no test entry (18.2 item 11 is covered by the rows checks)"};
}
}  // namespace fa03api
