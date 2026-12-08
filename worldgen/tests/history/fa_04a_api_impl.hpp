#pragma once

// FA-04a integration: the functions fa_04a_api.hpp declares under "Integration", written against the spec's names
// (docs/specs/fa-04a-orders-in-battle.md r1, 1.8, 5, 6 items 1 and 12). Compiled only with UNMAPPED_FA04A_API.
// A compile error here names a signature that differs from the spec: report it, then adapt this file only.

#include <cstdint>
#include <map>
#include <string>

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

inline std::string hunt_seam_message(const wd::ContentSet&) {
    // 5: the test-seam constructor OrdersSubsystem(PeoplesSubsystem&, OrdersTuning, std::vector<OrderCultureForms>)
    // with founders.hunt = ["ruler"] must fail with "history: orders: orders founders hunt word ruler is unknown".
    // Bind it here once the engineer names how a test builds an OrdersTuning (e.g. a tuning reader over a content
    // set) and how the fatal surfaces (a thrown error's message): return that message.
    return "not testable: the seam of 5 is not bound yet (integration item 3 of fa_04a_api.hpp)";
}

}  // namespace fa04aapi
