#pragma once

// Private to the P6-03 sources: the reusable search buffers and the trace
// overloads that take them, so that a world's few hundred traces do not each
// allocate and clear n * n cells (only the cells a search touched are reset).

#include <cstdint>
#include <utility>
#include <vector>

#include "worldgen/derive/routes.hpp"

namespace worldgen::derive {

struct SearchScratch {
    std::vector<std::int64_t> d;
    std::vector<std::int32_t> pred;
    std::vector<std::uint8_t> settled;
    std::vector<std::int32_t> touched;
    std::vector<std::pair<std::int64_t, std::int32_t>> heap;
    // Sizes the buffers for `cells` cells (clearing them when the size changes).
    void prepare(std::size_t cells);
    // Restores every touched cell to unreached and empties the heap.
    void reset();
};

[[nodiscard]] TraceResult trace_land(const CostGrid& grid, const LandRule& rule, std::int32_t from, std::int32_t to,
                                     const SharedCells& shared, const RoutesTuning& t, SearchScratch* scratch);
[[nodiscard]] TraceResult trace_sea(const CostGrid& grid, std::int32_t from, std::int32_t to,
                                    const SharedCells& shared, const RoutesTuning& t, SearchScratch* scratch);

}  // namespace worldgen::derive
