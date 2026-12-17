#pragma once

// Private to the P6-03 sources: the reusable search buffers and the trace
// overloads that take them, so that a world's few hundred traces do not each
// allocate and clear n * n cells (only the cells a search touched are reset).

#include <cstddef>
#include <cstdint>
#include <span>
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

// L-N6: per-cell buffers of smooth_land, reset by the cells it touched.
struct SmoothScratch {
    std::vector<std::int32_t> orig;  // position in the traced chain, -1 off it
    std::vector<std::uint8_t> occ;   // 1 while the cell is on the chain being built
    std::vector<std::int32_t> pos;   // position in the piece being rasterised, -1 off it
    std::vector<std::int32_t> touched;
    std::vector<std::int32_t> pos_touched;
    void prepare(std::size_t cells);
    void reset();
};

// a + b for path and piece costs (spec 11): a FatalError
// "routes: path cost overflow" instead of the generic checked_add message.
[[nodiscard]] std::int64_t path_add(std::int64_t a, std::int64_t b);

[[nodiscard]] std::vector<std::int32_t> smooth_land(const CostGrid& grid, const LandRule& rule,
                                                    std::span<const std::int32_t> cells, const SharedCells& shared,
                                                    const RoutesTuning& t, std::uint64_t key, SmoothScratch* scratch,
                                                    SmoothStats* stats);

[[nodiscard]] TraceResult trace_land(const CostGrid& grid, const LandRule& rule, std::int32_t from, std::int32_t to,
                                     const SharedCells& shared, const RoutesTuning& t, SearchScratch* scratch);
[[nodiscard]] TraceResult trace_ferry(const CostGrid& grid, const LandRule& rule,
                                      const std::vector<std::uint32_t>& body, std::int32_t from, std::int32_t to,
                                      const SharedCells& shared, const RoutesTuning& t, SearchScratch* scratch);
[[nodiscard]] TraceResult trace_sea(const CostGrid& grid, std::int32_t from, std::int32_t to,
                                    const SharedCells& shared, const RoutesTuning& t, SearchScratch* scratch);

}  // namespace worldgen::derive
