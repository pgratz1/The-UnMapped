#pragma once

// P6-03 14: RoadIndex, the one library reader of the derived table road.
// Every consumer (world report, render, the viewer, the 3D track) loads it
// through RoadIndex::load, so every consumer gives the same first error.
// The per-cell index is a sorted vector of (cell, id) pairs; no unordered
// container.

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

struct RoadRow {
    std::int64_t id = 0;
    int kind = 0;
    int width = 0;
    std::int64_t from_settlement = 0, to_settlement = 0, from_site = 0, to_site = 0, builder = 0, partner = 0;
    std::int64_t built_year = 0, built_event = 0;
    std::optional<std::int64_t> ended_year;
    std::int64_t ending_event = 0;
    int trace = 0;
    std::vector<std::int32_t> cells;  // decoded, cell indices
    friend bool operator==(const RoadRow&, const RoadRow&) = default;
};

enum class Crossing : std::uint8_t { none = 0, ford = 1, bridge = 2 };

class RoadIndex {
public:
    // Reads the table, the layers water, river and region and, through
    // history, the events of 15; runs road_table_problem and returns its
    // first error (corrupt_layer, "road: ..."). history may be null only
    // when the table is empty; the layers are read only when it has rows.
    [[nodiscard]] static db::Result<RoadIndex> load(const db::WorldReader& world,
                                                    const history::LoadedHistory* history);
    // A test seam (P6-03 24.2 item 11, drawing on a hand-made canvas): an
    // index of rows already checked, in id order, on a map n cells wide. No
    // water or river layer is held, so crossing() gives none everywhere.
    [[nodiscard]] static RoadIndex from_rows(std::vector<RoadRow> rows, std::int32_t n);

    [[nodiscard]] const std::vector<RoadRow>& rows() const noexcept { return rows_; }
    [[nodiscard]] const RoadRow* row(std::int64_t id) const noexcept;
    // 10: rows in force in year Y, ascending id.
    [[nodiscard]] std::vector<std::int64_t> in_force(std::int64_t year) const;
    // Kinds 1 and 2 with ended_year <= year, ascending id.
    [[nodiscard]] std::vector<std::int64_t> old_roads(std::int64_t year) const;
    // Every row through the cell, ever, ascending id.
    [[nodiscard]] std::vector<std::int64_t> at_cell(std::int32_t cell) const;
    // Rows with s as an end, ascending id.
    [[nodiscard]] std::vector<std::int64_t> of_settlement(std::int64_t s) const;
    // The largest width of any row ever through the cell; 0 if none.
    [[nodiscard]] int width_at(std::int32_t cell) const;
    // For a cell of a row of kind 1 to 3: water 1 and the river class decide
    // ford or bridge (BRIDGE_CLASS); water 2 (a lake bridge, lead ruling
    // L-N5) is a bridge; none otherwise.
    [[nodiscard]] Crossing crossing(std::int32_t cell) const;
    // The map side of the layers read (0 when the table is empty).
    [[nodiscard]] std::int32_t map_size() const noexcept { return n_; }

private:
    std::vector<RoadRow> rows_;
    std::vector<std::pair<std::int32_t, std::int64_t>> by_cell_;  // (cell, id), ascending
    std::vector<std::uint8_t> water_;
    std::vector<std::uint8_t> river_;
    std::int32_t n_ = 0;
};

// The layer of a world as int64 values (any integer element type); an empty
// vector with corrupt_layer when the layer is absent or not n * n.
[[nodiscard]] db::Result<std::vector<std::int64_t>> read_layer_values(const db::WorldReader& world,
                                                                       std::string_view name);

}  // namespace worldgen::inspect
