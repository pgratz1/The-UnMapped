#pragma once

// P6-05 10: LandMarkIndex, the one library reader of the land marks of a
// world (table land_mark). Every consumer (world report, render, the viewer,
// the 3D track, P6-07) loads it through LandMarkIndex::load, so every
// consumer gives the same first error. Indexes are sorted vectors; no
// unordered container. Cover (10): a point mark covers (x, y) when
// (x - mx)^2 + (y - my)^2 <= radius^2 inside the map; a region mark covers
// every cell whose region layer value is its region.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

class SiteIndex;

struct LandMarkRow {
    std::int64_t id = 0;
    int kind = 0;
    std::int64_t region = 0, x = 0, y = 0;
    std::int32_t radius = 0;
    std::int64_t year = 0, event = 0, strength = 0;
    int source = 0;  // 1..15, decided at load (4.2); 0 in a from_rows index that gives none
    friend bool operator==(const LandMarkRow&, const LandMarkRow&) = default;
};

class LandMarkIndex {
public:
    // Reads land_mark, the meta keys of 9.3 (meta_value_invalid for a missing
    // or invalid key in a world that ran marks), the region layer and table
    // region (when land_mark has rows), and through history and sites the
    // inputs of 2; runs land_mark_tables_problem and returns its first error
    // (corrupt_layer). history and sites may be null only when land_mark is
    // empty.
    [[nodiscard]] static db::Result<LandMarkIndex> load(const db::WorldReader& world,
                                                        const history::LoadedHistory* history,
                                                        const SiteIndex* sites);
    // A test seam: rows already checked, on a map n cells wide with its
    // region layer (n * n). Sorts by id; has_marks() is true.
    [[nodiscard]] static LandMarkIndex from_rows(std::vector<LandMarkRow> rows,
                                                 std::vector<std::uint16_t> region_layer, std::int32_t n);

    // The stage marks ran.
    [[nodiscard]] bool has_marks() const noexcept { return has_marks_; }
    // Ascending id.
    [[nodiscard]] const std::vector<LandMarkRow>& rows() const noexcept { return rows_; }
    [[nodiscard]] const LandMarkRow* row(std::int64_t id) const noexcept;
    // year <= Y, ascending id.
    [[nodiscard]] std::vector<std::int64_t> in_year(std::int64_t year) const;
    // The marks covering the cell (cover above) with year <= Y, ascending id.
    [[nodiscard]] std::vector<std::int64_t> at_cell(std::int32_t cell, std::int64_t year) const;
    // Ascending id.
    [[nodiscard]] std::vector<std::int64_t> of_event(std::int64_t event) const;
    // Region marks only, ascending id.
    [[nodiscard]] std::vector<std::int64_t> of_region(std::int64_t region) const;
    // The map side and the region layer the index holds (empty when it has
    // no rows).
    [[nodiscard]] std::int32_t map_size() const noexcept { return n_; }
    [[nodiscard]] std::span<const std::uint16_t> region_layer() const noexcept { return region_layer_; }

private:
    std::vector<LandMarkRow> rows_;
    std::vector<std::uint16_t> region_layer_;
    std::vector<std::pair<std::int64_t, std::int64_t>> by_top_;     // (y - radius, id) of point marks, ascending
    std::vector<std::pair<std::int64_t, std::int64_t>> by_event_;   // (event, id), ascending
    std::vector<std::pair<std::int64_t, std::int64_t>> by_region_;  // (region, id) of region marks, ascending
    std::int64_t max_radius_ = 0;
    std::int32_t n_ = 0;
    bool has_marks_ = false;

    void build();
};

// 10: the words of the codes; "" otherwise.
[[nodiscard]] std::string_view land_mark_word(int kind) noexcept;
[[nodiscard]] std::string_view land_mark_source_word(int source) noexcept;
// 10: the cover rule.
[[nodiscard]] bool mark_covers(const LandMarkRow& m, std::int32_t x, std::int32_t y,
                               std::span<const std::uint16_t> region_layer, std::int32_t n);

// P6-05 13: the section [land_marks] of the world report v6.
[[nodiscard]] db::Result<std::string> land_marks_section(const db::WorldReader& world);

}  // namespace worldgen::inspect
