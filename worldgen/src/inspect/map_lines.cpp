// P6-05b: river shapes as chains of cells (see map_lines.hpp).
#include "worldgen/inspect/map_lines.hpp"

#include <cstddef>
#include <cstdint>

#include "worldgen/core/error.hpp"

namespace worldgen::inspect {

namespace {

// D8 offsets (P1-00 2.3): 0 E, 1 SE, 2 S, 3 SW, 4 W, 5 NW, 6 N, 7 NE.
constexpr std::int64_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr std::int64_t DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

std::optional<std::string> u8_problem(const db::LayerGrid& grid, const char* name, const db::LayerGrid& first) {
    if (!db::is_valid_layer_grid(grid)) {
        return std::string("layer '") + name + "' is not a valid grid";
    }
    if (grid.type() != db::ElementType::u8) {
        return std::string("layer '") + name + "' is " + std::string(db::element_type_name(grid.type())) +
               ", expected u8";
    }
    if (grid.width != first.width || grid.height != first.height) {
        return std::string("layer '") + name + "' is not the size of layer 'water'";
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::string> river_chains_problem(const db::LayerGrid& water, const db::LayerGrid& river,
                                                const db::LayerGrid& flow_dir) {
    if (auto p = u8_problem(water, "water", water)) {
        return p;
    }
    if (auto p = u8_problem(river, "river", water)) {
        return p;
    }
    return u8_problem(flow_dir, "flow_dir", water);
}

std::vector<RiverChain> river_chains(const db::LayerGrid& water, const db::LayerGrid& river,
                                     const db::LayerGrid& flow_dir) {
    if (river_chains_problem(water, river, flow_dir)) {
        fatal("river_chains: unsuitable layers");
    }
    const std::vector<std::uint8_t>& wc = *water.get_if<std::uint8_t>();
    const std::vector<std::uint8_t>& rc = *river.get_if<std::uint8_t>();
    const std::vector<std::uint8_t>& fd = *flow_dir.get_if<std::uint8_t>();
    const auto w = static_cast<std::int64_t>(water.width);
    const auto h = static_cast<std::int64_t>(water.height);
    const std::size_t count = wc.size();
    const auto is_river = [&](std::size_t i) { return wc[i] == 1U && rc[i] != 0U; };
    // The cell a cell flows to, or count when none.
    const auto down = [&](std::size_t i) -> std::size_t {
        const std::uint8_t d = fd[i];
        if (d > 7U) {
            return count;
        }
        const std::int64_t x = static_cast<std::int64_t>(i) % w + DX[d];
        const std::int64_t y = static_cast<std::int64_t>(i) / w + DY[d];
        if (x < 0 || y < 0 || x >= w || y >= h) {
            return count;
        }
        return static_cast<std::size_t>(y * w + x);
    };
    std::vector<std::uint8_t> fed(count, 0U);
    for (std::size_t i = 0; i < count; ++i) {
        if (is_river(i)) {
            const std::size_t j = down(i);
            if (j < count && is_river(j)) {
                fed[j] = 1U;
            }
        }
    }
    std::vector<std::uint8_t> held(count, 0U);
    std::vector<RiverChain> out;
    const auto walk = [&](std::size_t start) {
        RiverChain chain;
        std::size_t i = start;
        while (true) {
            chain.cells.push_back(static_cast<std::uint32_t>(i));
            chain.classes.push_back(rc[i]);
            held[i] = 1U;
            const std::size_t j = down(i);
            if (j >= count) {
                break;
            }
            if (!is_river(j) || held[j] != 0U) {
                chain.cells.push_back(static_cast<std::uint32_t>(j));
                chain.classes.push_back(rc[i]);
                break;
            }
            i = j;
        }
        out.push_back(std::move(chain));
    };
    for (std::size_t i = 0; i < count; ++i) {
        if (is_river(i) && fed[i] == 0U) {
            walk(i);
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        if (is_river(i) && held[i] == 0U) {
            walk(i);
        }
    }
    return out;
}

}  // namespace worldgen::inspect
