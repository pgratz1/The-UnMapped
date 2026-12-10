#pragma once

// FA-04a integration: the functions fa_04a_api.hpp declares under "Integration", written against the spec's names
// (docs/specs/fa-04a-orders-in-battle.md r1, 1.8, 5, 6 items 1 and 12). Compiled only with UNMAPPED_FA04A_API.
// A compile error here names a signature that differs from the spec: report it, then adapt this file only.

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "fa_01_api_impl.hpp"

namespace fa04aapi {

inline std::string world_without_order_view(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                            const std::string& tag) {
    // 6 items 1 and 12: the history stage with conflict.set_orders(nullptr) (every T = 0), through FA-01's stage
    // wiring (impl::Config::order_view, integration item 2 of fa_04a_api.hpp).
    static std::map<std::string, std::string> cache;
    const std::string key = tag + "-" + std::to_string(seed) + "-" + std::to_string(size);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    fa01api::impl::Config cfg;
    cfg.order_view = false;
    const std::string path = fa01api::impl::generate_with(seed, size, content, "fa04a-noview-" + key + ".db", cfg, "");
    cache[key] = path;
    return path;
}

inline std::string hunt_seam_message(const wd::ContentSet& content) {
    // 5: the test-seam constructor OrdersSubsystem(PeoplesSubsystem&, OrdersTuning, std::vector<OrderCultureForms>)
    // with founders.hunt = ["ruler"] (fit code 0) fails at construction with the data check's message.
    worldgen::history::PeoplesSubsystem peoples;
    worldgen::history::OrdersTuning t = worldgen::history::orders_tuning_from(content);
    t.founders[static_cast<std::size_t>(worldgen::history::HUNT_ORDER - 1)] = std::vector<std::int64_t>{0};
    try {
        worldgen::history::OrdersSubsystem o(peoples, t, worldgen::history::order_culture_forms_from(content));
    } catch (const worldgen::FatalError& e) {
        return e.what();
    }
    return "<no error>";
}

}  // namespace fa04aapi
