// P6-03 8.1: the trail candidates, ascending (o, s, t).

#include <algorithm>
#include <cstdint>
#include <tuple>
#include <utility>
#include <vector>

#include "worldgen/derive/routes.hpp"

namespace worldgen::derive {

std::vector<TrailPair> trail_candidates(const RouteInputs& inputs, const RoutesTuning& t) {
    std::vector<TrailPair> out;
    const std::int64_t far = 5 * t.trail_max_cells;
    const std::vector<RouteSettlement>& s = inputs.settlements;
    const auto until = [&inputs](const RouteSettlement& r) { return r.ruined ? *r.ruined : inputs.end_year + 1; };
    const auto neighbours = [&inputs](std::int64_t a, std::int64_t b) {
        if (a == b) {
            return true;
        }
        const std::pair<std::int64_t, std::int64_t> key{std::min(a, b), std::max(a, b)};
        return std::binary_search(inputs.walk_borders.begin(), inputs.walk_borders.end(), key);
    };
    for (std::size_t i = 0; i < s.size(); ++i) {
        for (std::size_t j = i + 1; j < s.size(); ++j) {
            const RouteSettlement& a = s[i];
            const RouteSettlement& b = s[j];
            if (std::max(a.founded, b.founded) >= std::min(until(a), until(b))) {
                continue;  // 1
            }
            if (!neighbours(a.region, b.region)) {
                continue;  // 2
            }
            const std::int64_t o = octile5(b.x - a.x, b.y - a.y);
            if (o > far) {
                continue;  // 3
            }
            const std::pair<std::int64_t, std::int64_t> ends{std::min(a.id, b.id), std::max(a.id, b.id)};
            if (std::binary_search(inputs.road_ends.begin(), inputs.road_ends.end(), ends)) {
                continue;  // 4
            }
            out.push_back(TrailPair{o, ends.first, ends.second});
        }
    }
    // (o, s, t) is a strict total order on distinct pairs (s < t ids are unique per pair).
    std::stable_sort(out.begin(), out.end(), [](const TrailPair& x, const TrailPair& y) {
        return std::tie(x.o, x.s, x.t) < std::tie(y.o, y.s, y.t);
    });
    return out;
}

}  // namespace worldgen::derive
