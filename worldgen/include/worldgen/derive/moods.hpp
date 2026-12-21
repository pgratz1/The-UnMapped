#pragma once

// P6-08a land moods (spec docs/specs/p6-08a-creatures-of-place.md, Part 1
// 4): the pure rules of the derivation stage `moods`. From the frozen
// history, the land marks and the dungeon records it derives one row of table
// land_mood for every source C1 to H3 of 4.1: corrupted, enchanted and
// hallowed ground, each with a place, a radius or a whole region, a core (C1
// only), years, a strength and its cause, and the foci (rings, groves,
// springs) of the fae woods. Nothing here changes a row of any other table.
//
// Determinism (16): integer arithmetic only; the one stream 173
// (derive.moods.focus), keyed by region and focus index; sources visited in
// ascending id of their own table; intents sorted by (source, cause, k) on a
// total order; sorted vectors only.

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"
#include "worldgen/derive/marks.hpp"

namespace worldgen::derive {

// 4.1: land_mood.mood.
inline constexpr std::int64_t MOOD_CORRUPTED = 1;
inline constexpr std::int64_t MOOD_ENCHANTED = 2;
inline constexpr std::int64_t MOOD_HALLOWED = 3;

// 4.1: land_mood.source.
inline constexpr std::int64_t MOOD_SRC_BLIGHT = 1;         // C1
inline constexpr std::int64_t MOOD_SRC_HORROR = 2;         // C2
inline constexpr std::int64_t MOOD_SRC_DARK_SANCTUM = 3;   // C3
inline constexpr std::int64_t MOOD_SRC_HOLD_LOST = 4;      // C4
inline constexpr std::int64_t MOOD_SRC_CURSED_RELIC = 5;   // C5
inline constexpr std::int64_t MOOD_SRC_RELIC_REST = 6;     // C6
inline constexpr std::int64_t MOOD_SRC_RESTLESS = 7;       // C7
inline constexpr std::int64_t MOOD_SRC_FAE_WOOD = 8;       // N1
inline constexpr std::int64_t MOOD_SRC_FAE_TOWN = 9;       // N2
inline constexpr std::int64_t MOOD_SRC_FAE_REFUGE = 10;    // N3
inline constexpr std::int64_t MOOD_SRC_TOWER = 11;         // N4
inline constexpr std::int64_t MOOD_SRC_FAIR_RELIC = 12;    // N5
inline constexpr std::int64_t MOOD_SRC_RING = 13;          // F1
inline constexpr std::int64_t MOOD_SRC_GROVE = 14;         // F2
inline constexpr std::int64_t MOOD_SRC_SPRING = 15;        // F3
inline constexpr std::int64_t MOOD_SRC_SHRINE = 16;        // H1
inline constexpr std::int64_t MOOD_SRC_TEMPLE = 17;        // H2
inline constexpr std::int64_t MOOD_SRC_BLESSING = 18;      // H3
// [r2] the dark sources C8 to C14 and the corrupted floor C15.
inline constexpr std::int64_t MOOD_SRC_DARK_SACK = 19;       // C8
inline constexpr std::int64_t MOOD_SRC_BUTCHER = 20;         // C9
inline constexpr std::int64_t MOOD_SRC_OVERRUN = 21;         // C10
inline constexpr std::int64_t MOOD_SRC_DARK_TEMPLE = 22;     // C11
inline constexpr std::int64_t MOOD_SRC_PROFANE_SHRINE = 23;  // C12
inline constexpr std::int64_t MOOD_SRC_CURSE = 24;           // C13
inline constexpr std::int64_t MOOD_SRC_DARK_COURT = 25;      // C14
inline constexpr std::int64_t MOOD_SRC_LINGERING = 26;       // C15
inline constexpr std::int64_t MOOD_SOURCE_COUNT = 26;
inline constexpr std::int64_t MOOD_RADIUS_MAX = 128;

// 4.1: the mood of a source (0 outside 1 to 26).
[[nodiscard]] std::int64_t mood_of_source(std::int64_t source) noexcept;
[[nodiscard]] constexpr bool is_focus_source(std::int64_t source) noexcept {
    return source >= MOOD_SRC_RING && source <= MOOD_SRC_SPRING;
}

// 11.2: tuning derive.moods; the defaults equal the shipped file.
struct MoodsTuning {
    std::int64_t blight_core_permille_1 = 250, blight_core_permille_2 = 350, blight_core_permille_3 = 450;
    std::int64_t relic_rest_radius = 4, restless_radius = 3;
    std::int64_t fae_wood_years = 400, fae_wood_cells = 64;
    std::int64_t fae_town_years = 100, fae_town_base = 4, fae_town_unit = 50, fae_town_max = 16;
    std::int64_t fae_refuge = 1;
    std::int64_t tower_radius = 5, relic_fair_radius = 3;
    std::int64_t focus_cells = 400, focus_max = 4, focus_gap_cells = 12, focus_radius = 2;
    std::int64_t grove_timber_min = 180, ring_rise_mm = 1500;
    std::int64_t shrine_radius = 6;
    std::int64_t temple_years = 300, temple_base = 4, temple_unit = 100, temple_max = 12;
    std::int64_t bless_radius = 6;
    // [r2] C11 to C14 and the corrupted floor (4.8).
    std::int64_t dark_temple_years = 300, profane_radius = 5, curse_radius = 6, court_radius = 4;
    std::int64_t corrupt_floor = 3;
    friend bool operator==(const MoodsTuning&, const MoodsTuning&) = default;
};

// One integer field of a derive tuning: its name and loader range.
struct DeriveField {
    std::string_view name;
    std::int64_t min = 0, max = 0;
};

// 11.2: the fields in the table's order (L-1, r2: 31 fields).
inline constexpr std::size_t MOODS_FIELD_COUNT = 31;
[[nodiscard]] const std::array<DeriveField, MOODS_FIELD_COUNT>& moods_fields() noexcept;
[[nodiscard]] std::int64_t moods_field(const MoodsTuning& t, std::size_t k) noexcept;
void set_moods_field(MoodsTuning& t, std::size_t k, std::int64_t v) noexcept;
inline constexpr std::string_view MOODS_META_PREFIX = "moods.";
// 13.3: "moods.<field>".
[[nodiscard]] std::string moods_meta_key(std::size_t k);
inline constexpr std::string_view MOODS_META_FOCI_SHORT = "moods.foci_short";
inline constexpr std::string_view MOODS_META_BLESS_UNPLACED = "moods.bless_unplaced";
inline constexpr std::string_view MOODS_META_CURSE_UNPLACED = "moods.curse_unplaced";            // [r2]
inline constexpr std::string_view MOODS_META_COURT_UNPLACED = "moods.court_unplaced";            // [r2]
inline constexpr std::string_view MOODS_META_FLOOR_ADDED = "moods.corrupt_floor_added";          // [r2]
inline constexpr std::string_view MOODS_META_FLOOR_SHORT = "moods.corrupt_floor_short";          // [r2]

// The definition derive.moods of the content; FatalError when absent.
[[nodiscard]] MoodsTuning moods_tuning_from(const data::ContentSet& content);
// 11.2: the data check moods_radii (every failing message joined by "; ").
[[nodiscard]] std::optional<std::string> moods_radii_problem(const MoodsTuning& t);

// The text of a meta key, nullopt when absent.
using MetaTextFn = std::function<std::optional<std::string>(const std::string&)>;
// 13.3: the tuning and the six counters echoed in meta; bad_key names the
// first missing or invalid key (not canonical decimal, outside the field's
// range).
struct MoodsMeta {
    MoodsTuning tuning;
    std::int64_t foci_short = 0, bless_unplaced = 0;
    std::int64_t curse_unplaced = 0, court_unplaced = 0, corrupt_floor_added = 0, corrupt_floor_short = 0;  // [r2]
    std::optional<std::string> bad_key;
};
[[nodiscard]] MoodsMeta moods_meta_from(const MetaTextFn& meta);
// A canonical decimal integer (as the meta keys of every derive stage).
[[nodiscard]] std::optional<std::int64_t> parse_meta_integer(const std::optional<std::string>& text);

// 2: the woodland table, index biome code (0 to 255), 1 for the codes whose
// key is temperate_forest or wet_woodland.
[[nodiscard]] std::vector<std::uint8_t> mood_woodland_table(std::span<const db::BiomeRow> biomes);

// Everything the rules read (2, 4), rows in key order. history holds the
// events with their participants, values and causes, the settlements and
// census, the sites, artifacts, holdings and gods (its region_layer is not
// read). marks: the land marks with their sources and keys (derive_marks
// over the same history), in id order.
struct MoodsInput {
    std::uint64_t seed = 0;
    std::int32_t n = 0;
    std::int64_t end_year = 0;
    std::span<const std::uint16_t> region_layer;
    std::span<const std::uint8_t> biome_layer;
    std::span<const std::uint8_t> water;
    std::span<const std::uint8_t> timber;
    std::span<const std::int16_t> elevation;
    std::span<const db::RegionRow> regions;
    std::span<const db::BiomeRow> biomes;
    const MarksInput* history = nullptr;
    std::span<const MarkIntent> marks;
    std::span<const db::CivilizationRow> civilizations;
    std::span<const db::RaceRow> races;
    std::span<const db::RegionControlRow> region_control;
    std::span<const db::FactionRow> factions;
    std::span<const db::DungeonTableRow> dungeons;
    std::span<const db::DungeonPrizeRow> prizes;
    std::span<const db::DerivedSiteRow> derived_sites;
};

struct MoodsOutput {
    std::vector<db::LandMoodTableRow> rows;  // ids 1, 2, ... (4.6)
    std::int64_t foci_short = 0;
    std::int64_t bless_unplaced = 0;
    std::int64_t curse_unplaced = 0, court_unplaced = 0;            // [r2] 4.1, 4.5
    std::int64_t corrupt_floor_added = 0, corrupt_floor_short = 0;  // [r2] 4.8
};
// 4: every mood row. FatalError "moods: ..." for a duplicate key (4.6) or a
// cause whose place does not exist.
[[nodiscard]] MoodsOutput derive_moods(const MoodsInput& input, const MoodsTuning& t);

// 4.7: the cover rule. woodland: the table of mood_woodland_table.
[[nodiscard]] bool land_mood_covers(const db::LandMoodTableRow& m, std::int32_t x, std::int32_t y,
                                    std::span<const std::uint16_t> region_layer,
                                    std::span<const std::uint8_t> biome_layer, std::span<const std::uint8_t> woodland,
                                    std::int32_t n);
[[nodiscard]] bool land_mood_core_covers(const db::LandMoodTableRow& m, std::int32_t x, std::int32_t y);
// 4.1: the row holds in year Y.
[[nodiscard]] bool land_mood_holds(const db::LandMoodTableRow& m, std::int64_t year) noexcept;

// 15.1: the reader checks LD0 to LD7, first failure returned (prefix
// "land_mood: ").
struct MoodCheckWorld {
    std::int32_t n = 0;
    bool moods_ran = false;   // meta.stages holds moods
    bool history = false;     // the world has a history
    bool marks_ran = false;   // meta.stages holds marks
    MoodsMeta meta;           // when moods_ran
    std::span<const db::RegionRow> regions;
    std::span<const std::uint16_t> region_layer;
};
// input: the recomputation's input (null only when rows is empty or the
// world has no history).
[[nodiscard]] std::optional<std::string> land_mood_tables_problem(std::span<const db::LandMoodTableRow> rows,
                                                                  const MoodCheckWorld& world,
                                                                  const MoodsInput* input);

// 14.1: the words of the codes; "" otherwise.
[[nodiscard]] std::string_view mood_word_of(std::int64_t mood) noexcept;
[[nodiscard]] std::string_view mood_source_word_of(std::int64_t source) noexcept;
// [r2] 10.2: the data key of a source ("blight" .. "lingering_evil"); "" otherwise.
[[nodiscard]] std::string_view mood_source_key_of(std::int64_t source) noexcept;
[[nodiscard]] const std::array<std::string_view, 26>& mood_source_keys() noexcept;

}  // namespace worldgen::derive
