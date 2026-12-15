#pragma once

// P6-05b (viewer smooth zoom; no world byte): the shapes of the rivers as
// chains of cells, for a viewer that draws them as lines of a constant
// on-screen width over render_composite_map_bare, render_composite_biomes_bare
// or TerritoryBase::build_bare. Nothing here is used by `worldgen-cli render`.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "worldgen/db/layer_blob.hpp"

namespace worldgen::inspect {

// One river line: cell indices (y width + x) from upstream to downstream,
// each the flow_dir step of the one before, and the river class of each
// (the layer river; the last entry of a chain that ends in a lake, the sea
// or another chain repeats the class before it).
struct RiverChain {
    std::vector<std::uint32_t> cells;
    std::vector<std::uint8_t> classes;
};

// Why the layers cannot be used, or std::nullopt: water, river and flow_dir
// must be valid u8 grids of one size.
[[nodiscard]] std::optional<std::string> river_chains_problem(const db::LayerGrid& water, const db::LayerGrid& river,
                                                              const db::LayerGrid& flow_dir);

// The river cells (water 1, river class above 0) as chains. A chain starts
// at a river cell no other river cell flows into (sources, in index order)
// and follows flow_dir downstream; it stops after the first cell that is
// not a river cell (a lake or the sea, included as the chain's end) or that
// an earlier chain already holds (a confluence, included), or when the step
// leaves the map or has no direction (code above 7). River cells no source
// reaches (a loop) start chains of their own afterwards, in index order. A
// chain has at least two cells unless its river is one cell with nowhere
// to flow. Every river cell is in exactly one chain as other than its end.
// FatalError when river_chains_problem reports a problem.
[[nodiscard]] std::vector<RiverChain> river_chains(const db::LayerGrid& water, const db::LayerGrid& river,
                                                   const db::LayerGrid& flow_dir);

}  // namespace worldgen::inspect
