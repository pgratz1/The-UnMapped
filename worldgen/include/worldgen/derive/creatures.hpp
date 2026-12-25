#pragma once

// P6-08a creatures of place (spec docs/specs/p6-08a-creatures-of-place.md,
// Part 1 5 to 7, Part 2 9 to 11): the pure rules of the derivation stage
// `creatures`. Each creature kind (data kind `creature`) names the anchors
// where it dwells (10.2); the stage ties kinds to dungeons, haunted sites,
// wild patches and broken bridges by three passes and a floor, with the
// keyed draws of streams 174 to 176, and writes the tables creature_kind,
// creature_rule and creature_place. Nothing here changes a row of any other
// table; dungeon rows are never changed (1.1).
//
// Determinism (16): integer arithmetic only; keyed draws only; anchors in
// ascending id of their table, patches ascending; the floor's order total;
// sorted vectors only.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"
#include "worldgen/derive/marks.hpp"
#include "worldgen/derive/moods.hpp"

namespace worldgen::derive {

// 9, 13.2: creature_kind.nature and temper.
inline constexpr std::int64_t NATURE_UNDEAD = 3;
inline constexpr std::int64_t TEMPER_HOSTILE = 1;
inline constexpr std::int64_t TEMPER_WARY = 2;
inline constexpr std::int64_t TEMPER_FRIENDLY = 3;  // [r2] 6.5a
// 10.1: the anchors.
inline constexpr std::int64_t ANCHOR_BATTLEFIELD = 1;
inline constexpr std::int64_t ANCHOR_BARROW = 2;
inline constexpr std::int64_t ANCHOR_TOMB = 3;
inline constexpr std::int64_t ANCHOR_FORTRESS = 4;
inline constexpr std::int64_t ANCHOR_MINE = 5;
inline constexpr std::int64_t ANCHOR_LAIR = 6;
inline constexpr std::int64_t ANCHOR_DEN = 7;
inline constexpr std::int64_t ANCHOR_TEMPLE = 8;
inline constexpr std::int64_t ANCHOR_SHRINE = 9;
inline constexpr std::int64_t ANCHOR_SANCTUM = 10;
inline constexpr std::int64_t ANCHOR_TOWER = 11;
inline constexpr std::int64_t ANCHOR_RELIC = 12;
inline constexpr std::int64_t ANCHOR_WILD = 13;
inline constexpr std::int64_t ANCHOR_CROSSING = 14;
inline constexpr std::int64_t ANCHOR_HEART = 15;  // [r2] 6.3a
inline constexpr std::int64_t ANCHOR_COUNT = 15;
// 5.2: creature_place.role.
inline constexpr std::int64_t ROLE_TENANT = 1;
inline constexpr std::int64_t ROLE_SUCCESSOR = 2;
inline constexpr std::int64_t ROLE_HAUNT = 3;
inline constexpr std::int64_t ROLE_WILD = 4;
inline constexpr std::int64_t ROLE_CROSSING = 5;
inline constexpr std::int64_t ROLE_HEART = 6;  // [r2]

// The words of the codes (9, 10.1, 10.2); index code - 1 (code for the
// filter enums, whose 0 is `any`).
[[nodiscard]] const std::array<std::string_view, 8>& creature_nature_words() noexcept;
[[nodiscard]] const std::array<std::string_view, 3>& creature_temper_words() noexcept;
[[nodiscard]] const std::array<std::string_view, 15>& creature_anchor_words() noexcept;
[[nodiscard]] const std::array<std::string_view, 6>& creature_role_words() noexcept;
[[nodiscard]] const std::array<std::string_view, 5>& creature_quest_words() noexcept;   // [r2] none .. token (0 .. 4)
[[nodiscard]] const std::array<std::string_view, 6>& creature_water_words() noexcept;    // any .. coast
[[nodiscard]] const std::array<std::string_view, 6>& creature_mood_words() noexcept;     // any .. blight_core
[[nodiscard]] const std::array<std::string_view, 4>& creature_focus_words() noexcept;    // any .. spring
[[nodiscard]] const std::array<std::string_view, 5>& creature_camp_words() noexcept;     // any .. not_evil
[[nodiscard]] const std::array<std::string_view, 3>& creature_profane_words() noexcept;  // any, no, yes
[[nodiscard]] const std::array<std::string_view, 11>& creature_prize_words() noexcept;   // arms .. hoard (1 .. 11)
[[nodiscard]] const std::array<std::string_view, 6>& creature_rock_words() noexcept;     // bare .. scree

// 11.3: tuning derive.creatures; the defaults equal the shipped file.
struct CreaturesTuning {
    std::int64_t patch_cells = 32, town_clear_cells = 16, kind_gap_cells = 24;
    std::int64_t fill_battlefield = 150, fill_barrow = 300, fill_tomb = 600, fill_fortress = 500, fill_mine = 900,
                 fill_lair = 850, fill_den = 1000, fill_temple = 600, fill_shrine = 300, fill_sanctum = 600,
                 fill_tower = 700, fill_crossing = 300, fill_wild = 60;
    std::int64_t successor_permille = 600, prize_fit_permille = 3000, new_kind_permille = 2000;
    std::int64_t river_class_min = 3, lake_cells_min = 64, bridge_river_class = 4;
    std::int64_t floor_places = 12, floor_kinds = 6, floor_gentle = 1;
    std::int64_t fill_heart_corrupted = 700, fill_heart_enchanted = 650, fill_heart_hallowed = 700;  // [r2] 6.3a (650 after calibration)
    std::int64_t friendly_min = 1, friendly_max = 2;                                                 // [r2] 6.5a
    friend bool operator==(const CreaturesTuning&, const CreaturesTuning&) = default;
};

// 11.3: the fields in the table's order (L-1, r2: 30 fields).
inline constexpr std::size_t CREATURES_FIELD_COUNT = 30;
[[nodiscard]] const std::array<DeriveField, CREATURES_FIELD_COUNT>& creatures_fields() noexcept;
[[nodiscard]] std::int64_t creatures_field(const CreaturesTuning& t, std::size_t k) noexcept;
void set_creatures_field(CreaturesTuning& t, std::size_t k, std::int64_t v) noexcept;
inline constexpr std::string_view CREATURES_META_PREFIX = "creatures.";
[[nodiscard]] std::string creatures_meta_key(std::size_t k);
inline constexpr std::string_view CREATURES_META_FLOOR_ADDED = "creatures.floor_added";
inline constexpr std::string_view CREATURES_META_SHORT_PLACES = "creatures.floor_short_places";
inline constexpr std::string_view CREATURES_META_SHORT_KINDS = "creatures.floor_short_kinds";
inline constexpr std::string_view CREATURES_META_SHORT_GENTLE = "creatures.floor_short_gentle";
inline constexpr std::string_view CREATURES_META_FRIENDLY_SHORT = "creatures.friendly_short";  // [r2]
// P6-09a 10, 14: the kin list as text (`<creature key>:<monster key>` joined
// by `,` in data order; empty without the field) and the anchor instances
// at which a kind gave way. A world file without the keys reads as an empty
// list and 0.
inline constexpr std::string_view CREATURES_META_KIN = "creatures.kin";
inline constexpr std::string_view CREATURES_META_KIN_REMOVED = "creatures.kin_removed";
[[nodiscard]] std::string creatures_kin_text(const data::ContentSet& content);

[[nodiscard]] CreaturesTuning creatures_tuning_from(const data::ContentSet& content);
// [r2] 11.3: the data check creatures_friendly.
[[nodiscard]] std::optional<std::string> creatures_friendly_problem(const CreaturesTuning& t);

struct CreatureFloor {
    std::int64_t added = 0, short_places = 0, short_kinds = 0, short_gentle = 0;
    std::int64_t friendly_short = 0;  // [r2] 6.6
    friend bool operator==(const CreatureFloor&, const CreatureFloor&) = default;
};
struct CreaturesMeta {
    CreaturesTuning tuning;
    CreatureFloor floor;
    std::string kin;                // P6-09a: creatures.kin
    std::int64_t kin_removed = 0;   // P6-09a: creatures.kin_removed
    std::optional<std::string> bad_key;
};
[[nodiscard]] CreaturesMeta creatures_meta_from(const MetaTextFn& meta);

// --- 9, 10: data --------------------------------------------------------------------------------

inline constexpr std::string_view CREATURE_KIND = "creature";
inline constexpr std::string_view CREATURE_DIRECTORY = "creatures";

// 10.4 on a rule as stored (13.3), without the biome-key checks: the first
// message (no prefix), nullopt when it passes. min_cells_given: the field
// was given in the data (false for a stored row).
[[nodiscard]] std::optional<std::string> creature_rule_problem(const db::CreatureRuleTableRow& r,
                                                               bool min_cells_given);
// 9 and 10.4 on a definition record of kind creature: every failing message
// joined by "; " (the data check creature_values), nullopt when it passes.
// The biome keys are checked against the content by
// creature_biome_problems.
[[nodiscard]] std::optional<std::string> creature_values_problem(const data::Record& r);
// 10.4 (biome <key> is not a biome; biome <key> has code <c> above 62): per
// definition of kind creature, the messages, prefixed "places[<i>]: ".
struct CreatureBiomeProblem {
    std::string id, message;
};
[[nodiscard]] std::vector<CreatureBiomeProblem> creature_biome_problems(const data::ContentSet& content);

// 13.1: the rows of creature_kind and creature_rule from the content (kind
// ids 1 .. n in ascending key order, rule seq its 1-based place). biomes: the
// biome rows of the world (code = id). FatalError "creatures: ..." for a
// biome key that is not a biome row.
struct CreatureData {
    std::vector<db::CreatureKindTableRow> kinds;
    std::vector<db::CreatureRuleTableRow> rules;
};
[[nodiscard]] CreatureData creature_data_from(const data::ContentSet& content, std::span<const db::BiomeRow> biomes);

// --- 5, 6: the rules ------------------------------------------------------------------------------

// A road with its decoded chain (cells y * n + x).
struct CreatureRoad {
    std::int64_t id = 0, kind = 0, trace = 0, ending_event = 0;
    std::optional<std::int64_t> ended_year;
    std::vector<std::int32_t> cells;
};

// Everything the rules read (2), rows in key order. history: as MoodsInput
// (events, participants, values, settlements, sites, artifacts, holdings,
// gods). rock_district: the layer, districts the table rows (character).
struct CreaturesInput {
    std::uint64_t seed = 0;
    std::int32_t n = 0;
    std::int64_t end_year = 0;
    std::span<const std::uint16_t> region_layer;
    std::span<const std::uint8_t> biome_layer;
    std::span<const std::uint8_t> water;
    std::span<const std::uint8_t> river;
    std::span<const std::uint32_t> lake;
    std::span<const std::int16_t> elevation;
    std::span<const std::uint8_t> timber;
    std::span<const std::uint8_t> rock_cells;  // 1 a rock cell (P6-07a 2)
    std::span<const std::uint16_t> rock_district;
    std::span<const db::RockDistrictTableRow> districts;
    std::span<const db::RegionRow> regions;
    std::span<const db::BiomeRow> biomes;
    std::span<const std::uint8_t> woodland;  // mood_woodland_table(biomes)
    const MarksInput* history = nullptr;
    std::span<const db::FactionRow> factions;
    std::span<const db::ArtifactKindRow> artifact_kinds;
    std::span<const db::DungeonTableRow> dungeons;
    std::span<const db::DungeonPrizeRow> prizes;
    std::span<const db::DerivedSiteRow> derived_sites;
    std::span<const db::SitePlanRow> plans;
    std::span<const CreatureRoad> roads;
    std::span<const db::LandMoodTableRow> moods;
    std::span<const db::CreatureKindTableRow> kinds;
    std::span<const db::CreatureRuleTableRow> rules;
};

struct CreaturesOutput {
    std::vector<db::CreaturePlaceTableRow> places;  // ids 1, 2, ... (7.2)
    CreatureFloor floor;
    std::int64_t kin_removed = 0;  // P6-09a 14
};
// P6-09a 14: one pair of the kin list, as kind ids of creature_kind and
// monster_kind.
struct CreatureKin {
    std::int64_t creature = 0, monster = 0;
};
// The pairs of a creatures.kin text, in its order; nullopt with `problem`
// set to the first unknown or malformed entry (no prefix).
[[nodiscard]] std::optional<std::vector<CreatureKin>> creature_kin_from(
    std::string_view text, std::span<const db::CreatureKindTableRow> kinds,
    std::span<const db::MonsterKindRow> monster_kinds, std::string& problem);
// 5 and 6: every creature place. FatalError "creatures: ..." for an input
// that names a row that does not exist. kin: the creatures.kin text (P6-09a
// 14: a kind gives way in the region of its living named kin's lair).
[[nodiscard]] CreaturesOutput derive_creatures(const CreaturesInput& input, const CreaturesTuning& t,
                                               std::string_view kin = {});

// [r2] 5, 17: the eligible mine and lair dungeons (sites, ascending), the
// heart instances of 6.3a and the clear cells (2), for the report.
struct CreatureEligibility {
    std::vector<std::int64_t> mines, lairs;
    std::int64_t hearts = 0;
    std::vector<std::uint8_t> clear;  // 1 a clear cell
};
[[nodiscard]] CreatureEligibility creature_eligibility(const CreaturesInput& input, const CreaturesTuning& t);

// 15.2: the reader checks CP0 to CP10 (order CP0 to CP6, CP9, CP10, CP7, CP8), first failure returned (prefix
// "creature: ").
struct CreatureCheckWorld {
    std::int32_t n = 0;
    bool creatures_ran = false;
    bool moods_ran = false;
    CreaturesMeta meta;  // when creatures_ran
};
// input: the recomputation's input (null only when every table is empty).
[[nodiscard]] std::optional<std::string> creature_tables_problem(std::span<const db::CreatureKindTableRow> kinds,
                                                                 std::span<const db::CreatureRuleTableRow> rules,
                                                                 std::span<const db::CreaturePlaceTableRow> places,
                                                                 const CreatureCheckWorld& world,
                                                                 const CreaturesInput* input);

}  // namespace worldgen::derive
