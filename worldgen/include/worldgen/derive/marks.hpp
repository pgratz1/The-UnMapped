#pragma once

// P6-05 land marks (spec docs/specs/p6-05-land-marks.md): the pure rules of
// the derivation stage `marks`. From the frozen history it derives one row of
// table land_mark for every cause of 4.2 (sources M1 to M15): its kind,
// region, centre cell, radius (0: the whole region), year, causing event and
// strength. Nothing here changes a row of any other table.
//
// Determinism (12): integer arithmetic only (isqrt_u64 of the core); no
// random draw and no stream; sources visited in ascending id of their own
// table; intents sorted by (event, kind, key) on a total order; every "first"
// by id or seq; sorted vectors only.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::derive {

// 9.2: land_mark.kind.
inline constexpr std::int64_t MARK_BATTLEFIELD = 1;
inline constexpr std::int64_t MARK_PLAGUE = 2;
inline constexpr std::int64_t MARK_FAMINE = 3;
inline constexpr std::int64_t MARK_SACKED = 4;
inline constexpr std::int64_t MARK_RUIN = 5;
inline constexpr std::int64_t MARK_RAVAGED = 6;
inline constexpr std::int64_t MARK_REFUGE = 7;
inline constexpr std::int64_t MARK_CORRUPTED = 8;
// 8: the bound of every radius field.
inline constexpr std::int64_t MARK_RADIUS_MAX = 128;

// 4.2: the sources M1 to M15 (not stored; LandMarkIndex decides them at load).
inline constexpr int SOURCE_M1 = 1;    // battle
inline constexpr int SOURCE_M2 = 2;    // plague
inline constexpr int SOURCE_M3 = 3;    // famine
inline constexpr int SOURCE_M4 = 4;    // sack
inline constexpr int SOURCE_M5 = 5;    // ruin
inline constexpr int SOURCE_M6 = 6;    // raid
inline constexpr int SOURCE_M7 = 7;    // overrun
inline constexpr int SOURCE_M8 = 8;    // ravaged land (region renamed, rule 7)
inline constexpr int SOURCE_M9 = 9;    // hidden refuge (kind 42)
inline constexpr int SOURCE_M10 = 10;  // sanctum (kind-7 site, god not evil)
inline constexpr int SOURCE_M11 = 11;  // blight
inline constexpr int SOURCE_M12 = 12;  // horror's land (region renamed, rule 8)
inline constexpr int SOURCE_M13 = 13;  // dark sanctum
inline constexpr int SOURCE_M14 = 14;  // hold lost
inline constexpr int SOURCE_M15 = 15;  // cursed relic
inline constexpr int SOURCE_COUNT = 15;

// 8: tuning derive.marks; the defaults equal the shipped file.
struct MarksTuning {
    std::int64_t battle_base = 1, battle_unit = 50, battle_max = 12;
    std::int64_t plague_base = 1, plague_unit = 20, plague_max = 8;
    std::int64_t famine_base = 1, famine_unit = 20, famine_max = 8;
    std::int64_t sack_base = 2, sack_unit = 50, sack_max = 10;
    std::int64_t ruin_base = 2, ruin_unit = 50, ruin_max = 12;
    std::int64_t raid_min_dead = 1;
    std::int64_t raid_base = 1, raid_unit = 4, raid_max = 12;  // P6-06a 3.2: M6 by its dead
    std::int64_t ravage_base = 2, ravage_unit = 100, ravage_max = 12;
    std::int64_t refuge_base = 6, refuge_unit = 25, refuge_max = 20;
    std::int64_t blight_radius_1 = 30, blight_radius_2 = 50, blight_radius_3 = 80;
    std::int64_t dark_base = 6, dark_unit = 50, dark_max = 24;
    std::int64_t horror_base = 4, horror_unit = 100, horror_max = 20;
    std::int64_t relic_radius = 4;
    friend bool operator==(const MarksTuning&, const MarksTuning&) = default;
};

// 8: the fields in the table's order (32 fields at P6-05; 9.3 says "29
// keys", which miscounts the table: impl notes); P6-06a 3.2 adds raid_base,
// raid_unit and raid_max after raid_min_dead: 35.
inline constexpr std::size_t MARKS_FIELD_COUNT = 35;
[[nodiscard]] const std::array<std::string_view, MARKS_FIELD_COUNT>& marks_field_names() noexcept;
// The value of field k (order of marks_field_names) and its setter.
[[nodiscard]] std::int64_t marks_field(const MarksTuning& t, std::size_t k) noexcept;
void set_marks_field(MarksTuning& t, std::size_t k, std::int64_t v) noexcept;
// 9.3: the meta key of field k, "marks.<field>".
[[nodiscard]] std::string marks_meta_key(std::size_t k);
inline constexpr std::string_view MARKS_META_PREFIX = "marks.";

// The definition derive.marks of the content; FatalError when absent.
[[nodiscard]] MarksTuning marks_tuning_from(const data::ContentSet& content);
// 9.3: the tuning echoed in meta (meta(key) gives the text of a key, nullopt
// when absent). The key of the first missing or invalid field (not
// canonical, or outside the field's loader range) when one is; the tuning
// otherwise.
struct MarksMetaResult {
    MarksTuning tuning;
    std::optional<std::string> bad_key;
};
template <class MetaFn>
[[nodiscard]] MarksMetaResult marks_tuning_from_meta(const MetaFn& meta);

// floor(sqrt(n)) of a non-negative value, exact (the core's isqrt_u64).
[[nodiscard]] std::int64_t isqrt_i64(std::int64_t n);
// 4.2: rad(g, s) = min(max, base + isqrt(s div unit)), s >= 0 (s < 0 reads 0).
[[nodiscard]] std::int64_t mark_radius(std::int64_t base, std::int64_t unit, std::int64_t max, std::int64_t s);

// Everything the rules read (2), rows in key order. region_layer is n * n
// (the region layer), regions the rows of table region (seed cells);
// battlefields the (battle, x, y) of each battle's battlefield (P6-04
// battlefield_of), ascending battle.
struct BattlefieldCell {
    std::int64_t battle = 0, x = 0, y = 0;
};
struct MarksInput {
    std::int32_t n = 0;
    std::int64_t end_year = 0;  // E, from the history tables
    std::span<const std::int64_t> region_layer;
    std::span<const db::RegionRow> regions;
    std::span<const db::EventRow> events;
    std::span<const db::EventParticipantRow> event_participants;
    std::span<const db::EventValueRow> event_values;
    std::span<const db::EventCauseRow> event_causes;
    std::span<const db::SettlementRow> settlements;
    std::span<const db::SettlementCensusRow> census;
    std::span<const db::SiteRow> sites;
    std::span<const db::MonsterRow> monsters;
    std::span<const db::MonsterKindRow> monster_kinds;
    std::span<const db::ArtifactRow> artifacts;
    std::span<const db::ArtifactHoldingRow> artifact_holdings;
    std::span<const db::GodRow> gods;
    std::span<const BattlefieldCell> battlefields;
};

// One derived mark with its source (1..15) and key (5).
struct MarkIntent {
    db::LandMarkTableRow row;
    int source = 0;
    std::int64_t key = 0;
};
// 4.2 and 5: every mark, numbered 1, 2, ... in the order of 5. FatalError
// "marks: ..." for a cause whose place does not exist (4.2).
[[nodiscard]] std::vector<MarkIntent> derive_marks(const MarksInput& input, const MarksTuning& t);

// The history rows of a loaded world flattened into the row form of
// MarksInput (events, participants, values and causes from HistoryView; the
// other tables from HistoryTables). The owner must outlive the input.
struct MarksHistoryRows {
    std::vector<db::EventRow> events;
    std::vector<db::EventParticipantRow> event_participants;
    std::vector<db::EventValueRow> event_values;
    std::vector<db::EventCauseRow> event_causes;
};
[[nodiscard]] MarksHistoryRows marks_history_rows(const history::LoadedHistory& history);
// MarksInput over a loaded history; the caller sets region_layer, regions
// and battlefields.
[[nodiscard]] MarksInput marks_input_of(const history::LoadedHistory& history, const MarksHistoryRows& rows,
                                        std::int32_t n);

// 11: the reader checks L0 to L5, first failure returned.
struct MarkCheckWorld {
    std::int32_t n = 0;
    bool marks_ran = false;  // meta.stages holds marks
    MarksTuning tuning;      // from meta (9.3), when marks_ran
};
// input: the recomputation's input (may be null only when rows is empty or
// the world has no history).
[[nodiscard]] std::optional<std::string> land_mark_tables_problem(std::span<const db::LandMarkTableRow> rows,
                                                                  const MarkCheckWorld& world,
                                                                  const MarksInput* input);

// The word of a mark kind (1..8) and of a source (1..15); "" otherwise.
[[nodiscard]] std::string_view mark_kind_word(std::int64_t kind) noexcept;
[[nodiscard]] std::string_view mark_source_word(int source) noexcept;

// --- template definition ---------------------------------------------------------------

namespace marks_detail {
[[nodiscard]] std::optional<std::int64_t> parse_marks_value(const std::optional<std::string>& text, std::size_t k);
}

template <class MetaFn>
MarksMetaResult marks_tuning_from_meta(const MetaFn& meta) {
    MarksMetaResult r;
    for (std::size_t k = 0; k < MARKS_FIELD_COUNT; ++k) {
        const std::string key = marks_meta_key(k);
        const std::optional<std::int64_t> v = marks_detail::parse_marks_value(meta(key), k);
        if (!v) {
            r.bad_key = key;
            return r;
        }
        set_marks_field(r.tuning, k, *v);
    }
    return r;
}

}  // namespace worldgen::derive
