#pragma once

// FA-04 integration: the functions fa_04_api.hpp declares under "Integration", written against the spec's names
// (docs/specs/fa-04-knightly-orders.md r1, 14.2, 14.3, 16 item 14, 19.2 item 10). Compiled only with UNMAPPED_FA04_API.
// A compile error here names a signature that differs from the spec: report it, then adapt this file only.

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "p3_04_engine_api.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/history_browser.hpp"

namespace fa04api {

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

inline std::vector<std::int64_t> timeline_orders_at(const std::string& path, std::int64_t year) {
    return impl::loaded(path).timeline.orders_at(year);
}
inline std::int64_t timeline_order_charge_of(const std::string& path, std::int64_t faction) {
    return impl::loaded(path).timeline.order_charge_of(faction);
}
inline std::int64_t timeline_order_seat_at(const std::string& path, std::int64_t order, std::int64_t year) {
    return impl::loaded(path).timeline.order_seat_at(order, year);
}
inline std::int64_t timeline_order_serves_at(const std::string& path, std::int64_t order, std::int64_t year) {
    return impl::loaded(path).timeline.order_serves_at(order, year);
}
inline std::int64_t timeline_order_master_at(const std::string& path, std::int64_t order, std::int64_t year) {
    return impl::loaded(path).timeline.order_master_at(order, year);
}
inline std::vector<std::int64_t> timeline_order_chapters_at(const std::string& path, std::int64_t order,
                                                            std::int64_t year) {
    return impl::loaded(path).timeline.order_chapters_at(order, year);
}
inline std::vector<std::int64_t> timeline_orders_in(const std::string& path, std::int64_t settlement, std::int64_t year) {
    return impl::loaded(path).timeline.orders_in(settlement, year);
}
inline std::string charge_word(std::int64_t charge) { return std::string(worldgen::history::order_charge_word(charge)); }
inline std::string state_word(std::int64_t status) { return std::string(worldgen::history::order_state_word(status)); }
inline std::string faction_block(const std::string& path, std::int64_t faction) {
    const auto& h = impl::loaded(path);
    auto idx = worldgen::inspect::BrowserIndex::build(h);
    REQUIRE(idx.ok());
    std::string s;
    for (const auto& t : idx.value().faction_block(h, faction)) s += t.text + "\n";   // 14.3
    return s;
}
inline std::string world_without_orders(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                        const std::string& tag) {
    // 16 item 14: the history stage with OrdersSubsystem not installed, through FA-01's stage wiring (Config::orders).
    static std::map<std::string, std::string> cache;
    const std::string key = tag + "-" + std::to_string(seed) + "-" + std::to_string(size);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    fa01api::impl::Config cfg;
    cfg.orders = false;
    const std::string path = fa01api::impl::generate_with(seed, size, content, "fa04-off-" + key + ".db", cfg, "");
    cache[key] = path;
    return path;
}
inline std::vector<std::string> seam_problems(const wd::ContentSet&) {
    // 3.4: found_order, add_faction_seam (kind 3), order_state_seam, open_site and end_site_seam (kind 9),
    // artifact_class and figure_death_event are engine members with no test entry in the spec; the reference port's
    // checks O1 to O13 and the invariants on every generated world (whose rows these seams write) stand in. Replace
    // with a test seam's check when the engineer adds one (reading R-T19).
    return {"not testable: the seams of 3.4 have no test entry (19.2 item 10 is covered by the rows checks)"};
}

}  // namespace fa04api
