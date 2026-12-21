#pragma once

// P6-08a 14.1: the reader of table land_mood (the land moods: corrupted,
// enchanted and hallowed ground, with cores and foci). Sorted vectors only.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

class SiteIndex;
class LandMarkIndex;

struct LandMoodRow {
    std::int64_t id = 0;
    int mood = 0, source = 0;
    std::int64_t parent = 0, region = 0;
    std::int32_t x = 0, y = 0, radius = 0, core = 0;
    int ground = 0;
    std::int64_t from_year = 0;
    std::optional<std::int64_t> to_year;
    std::int64_t event = 0, cause = 0, strength = 0;
    friend bool operator==(const LandMoodRow&, const LandMoodRow&) = default;
};

// focus: the smallest focus row id covering, 0 none.
struct MoodAt {
    bool corrupted = false, enchanted = false, hallowed = false, core = false;
    std::int64_t focus = 0;
    friend bool operator==(const MoodAt&, const MoodAt&) = default;
};

class LandMoodIndex {
public:
    // Reads land_mood and the meta keys of 13.3 and runs
    // land_mood_tables_problem (corrupt_layer; meta_value_invalid for a
    // missing or invalid key). history may be null only when land_mood has
    // no rows; sites and marks are not read (the marks are recomputed from
    // the history and meta, as the stage does).
    [[nodiscard]] static db::Result<LandMoodIndex> load(const db::WorldReader& world,
                                                        const history::LoadedHistory* history, const SiteIndex* sites,
                                                        const LandMarkIndex* marks);
    [[nodiscard]] static LandMoodIndex from_rows(std::vector<LandMoodRow> rows, std::vector<std::uint16_t> region_layer,
                                                 std::vector<std::uint8_t> biome_layer,
                                                 std::vector<std::uint8_t> woodland, std::int32_t n);
    [[nodiscard]] bool has_moods() const noexcept { return has_moods_; }
    [[nodiscard]] const std::vector<LandMoodRow>& rows() const noexcept { return rows_; }
    [[nodiscard]] const LandMoodRow* row(std::int64_t id) const noexcept;
    // Rows holding at year and covering (x, y), ascending id.
    [[nodiscard]] std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y, std::int64_t year) const;
    [[nodiscard]] MoodAt mood_at(std::int32_t x, std::int32_t y, std::int64_t year) const;
    // F1 to F3 rows, ascending id.
    [[nodiscard]] std::vector<std::int64_t> foci() const;
    [[nodiscard]] std::vector<std::int64_t> of_cause(int source, std::int64_t cause) const;
    [[nodiscard]] std::int32_t map_size() const noexcept { return n_; }
    [[nodiscard]] std::span<const std::uint16_t> region_layer() const noexcept { return region_layer_; }
    [[nodiscard]] std::span<const std::uint8_t> biome_layer() const noexcept { return biome_layer_; }
    [[nodiscard]] std::span<const std::uint8_t> woodland() const noexcept { return woodland_; }

private:
    bool has_moods_ = false;
    std::int32_t n_ = 0;
    std::vector<LandMoodRow> rows_;
    std::vector<std::uint16_t> region_layer_;
    std::vector<std::uint8_t> biome_layer_;
    std::vector<std::uint8_t> woodland_;
    [[nodiscard]] bool covers(const LandMoodRow& m, std::int32_t x, std::int32_t y) const;
};

[[nodiscard]] bool mood_covers(const LandMoodRow& m, std::int32_t x, std::int32_t y,
                               std::span<const std::uint16_t> region_layer, std::span<const std::uint8_t> biome_layer,
                               std::span<const std::uint8_t> woodland, std::int32_t n);
[[nodiscard]] bool mood_core_covers(const LandMoodRow& m, std::int32_t x, std::int32_t y);
[[nodiscard]] std::string_view mood_word(int mood) noexcept;
[[nodiscard]] std::string_view mood_source_word(int source) noexcept;
[[nodiscard]] std::string_view mood_source_key(int source) noexcept;  // [r2] the data keys of 10.2

// P6-08a 17: the section [moods] of a world whose meta.stages holds moods.
[[nodiscard]] db::Result<std::string> moods_section(const db::WorldReader& world);

}  // namespace worldgen::inspect
