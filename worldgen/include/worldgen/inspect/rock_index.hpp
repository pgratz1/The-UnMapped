#pragma once

// P6-07a 10: RockIndex, the one library reader of the rock districts of a
// world (layer and table rock_district). Every consumer (the world report,
// render, the viewer, P6-08, P6-09, the 3D track) loads it through
// RockIndex::load, so every consumer gives the same first error.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/inspect/render.hpp"

namespace worldgen::inspect {

struct RockDistrict {
    std::int64_t id = 0;
    std::int32_t site_x = 0, site_y = 0;
    std::int64_t cells = 0, land_cells = 0, rock_cells = 0;
    int character = 0, rock_type = 0, density = 0, joint = 0;
    friend bool operator==(const RockDistrict&, const RockDistrict&) = default;
};

class RockIndex {
public:
    // Reads the table, the layer, the meta keys of 9.3 (meta_value_invalid
    // for a missing or invalid key, or a tuning that fails rock_shares, in a
    // world that ran rock) and the layers elevation, water and ore; runs
    // rock_tables_problem and returns its first error (corrupt_layer).
    [[nodiscard]] static db::Result<RockIndex> load(const db::WorldReader& world);
    // A test seam: rows already checked, on a map n cells wide; has_rock() is
    // true. Sorts by id. The tuning is the shipped one.
    [[nodiscard]] static RockIndex from_rows(std::vector<RockDistrict> rows, std::vector<std::uint16_t> layer,
                                             std::int32_t n);

    [[nodiscard]] bool has_rock() const noexcept { return has_rock_; }
    [[nodiscard]] std::int32_t lattice() const noexcept { return lattice_; }
    [[nodiscard]] std::int32_t map_size() const noexcept { return n_; }
    // Ascending id.
    [[nodiscard]] const std::vector<RockDistrict>& rows() const noexcept { return rows_; }
    [[nodiscard]] const RockDistrict* row(std::int64_t id) const noexcept;
    // nullptr outside the map (or without rock).
    [[nodiscard]] const RockDistrict* at_cell(std::int32_t x, std::int32_t y) const noexcept;
    [[nodiscard]] std::span<const std::uint16_t> layer() const noexcept { return layer_; }
    // The tuning and the stage keys of 9.3 the world recorded.
    [[nodiscard]] const derive::RockTuning& tuning() const noexcept { return tuning_; }
    [[nodiscard]] std::int64_t speckle_cells() const noexcept { return speckle_cells_; }
    [[nodiscard]] std::int64_t floor_applied() const noexcept { return floor_applied_; }

private:
    std::vector<RockDistrict> rows_;
    std::vector<std::uint16_t> layer_;
    derive::RockTuning tuning_;
    std::int64_t speckle_cells_ = 0, floor_applied_ = 0;
    std::int32_t lattice_ = 0, n_ = 0;
    bool has_rock_ = false;
};

// "bare", "boulder", "buttress", "pavement", "jointed", "scree"; "" otherwise.
[[nodiscard]] std::string_view rock_character_word(int character) noexcept;
// "granite", "basalt", "banded", "limestone"; "" otherwise.
[[nodiscard]] std::string_view rock_type_word(int rock_type) noexcept;
// "district 29: buttress, basalt, density 1168, joints 47 deg"
[[nodiscard]] std::string rock_district_text(const RockDistrict& d);

// P6-07a 13: the section [rock] of the world report v12, with its header line.
[[nodiscard]] db::Result<std::string> rock_section(const db::WorldReader& world);

// P6-07a 14.2: the tint colours of the codes; black for an unknown code.
[[nodiscard]] Rgb rock_character_colour(int character) noexcept;
[[nodiscard]] Rgb rock_type_colour(int rock_type) noexcept;
// 14.2: the legend swatch of "district border" (white darkened by 9/16).
inline constexpr std::uint32_t ROCK_BORDER_SWATCH = 0x8F8F8FU;

// Why the composites rock and rock_type cannot be drawn, or nullopt: the
// checks of the composite map, then a u8 layer water, then an index with
// rock on the same map size.
[[nodiscard]] std::optional<std::string> rock_composite_problem(const db::LayerGrid& elevation,
                                                                const db::LayerGrid* water, const db::LayerGrid* river,
                                                                const db::LayerGrid* flow_dir, const RockIndex& rock);
// 14.2: the composite map at scale 1, each land cell tinted by its
// district's character (Composite::rock) or type (Composite::rock_type),
// alpha 11/16 on rock cells and 5/16 on other land; then a land cell whose
// east or south neighbour is a land cell of another district is darkened
// to 9/16; water keeps the map's colour; then each cell a scale x scale
// block. FatalError when rock_composite_problem reports a problem, the
// composite is not rock or rock_type, or scale is outside 1..16.
[[nodiscard]] std::vector<std::uint8_t> render_rock_composite(const db::LayerGrid& elevation,
                                                              const db::LayerGrid* water, const db::LayerGrid* river,
                                                              const db::LayerGrid* flow_dir, const RockIndex& rock,
                                                              Composite composite, std::uint32_t scale);

}  // namespace worldgen::inspect
