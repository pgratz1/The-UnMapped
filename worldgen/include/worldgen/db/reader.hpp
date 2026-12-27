#pragma once

// World database read API, P0 part (spec P0-02 section 9).
//
// Used by worldgen-cli render, report and hash --detail, and later by the
// GDExtension. Every operation returns errors as values; no exception
// escapes the API (std::bad_alloc is caught and reported as
// out_of_memory). A reader is used by one thread at a time; open one
// reader per thread. Every result is a copy owned by the caller, and only
// integers are returned.

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::db {

namespace detail {
struct ReaderState;  // the read-only connection and the loaded meta rows
}

// One meta row (P0-02 5.5).
struct MetaEntry {
    std::string key;
    std::string value;
};

// One row of the layer list, read without reading or decoding the payload
// (P0-02 9, "Layer list"). type comes from the `format` column; codec from
// the blob header, of which only the 24 header bytes are read.
struct LayerInfo {
    std::int64_t id = 0;
    std::string name;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    ElementType type = ElementType::u8;
    Codec codec = Codec::delta_varint;
    std::uint64_t encoded_size = 0;  // bytes of the whole blob, header included
};

// A decoded layer (P0-02 9, "Layer read").
struct Layer {
    std::int64_t id = 0;
    std::string name;
    Codec codec = Codec::delta_varint;
    LayerGrid grid;  // contiguous row-major buffer of the element type
};

// --- Tables and raw rows (P0-02 14.10; P0-04 sections 7, 8) -----------------

// Storage class of a column value. The enumerator value is the tag byte of
// the column-value encoding of P0-04 section 8 (NULL 0x00, INTEGER 0x01,
// TEXT 0x03, BLOB 0x04). There is no REAL alternative: a REAL value is the
// error real_value (P0-02 5.3, 14.10).
enum class ValueType : std::uint8_t {
    null = 0x00,
    integer = 0x01,
    text = 0x03,
    blob = 0x04,
};

// One column value of a row, as stored (P0-02 14.10). `integer` is set for
// INTEGER and 0 otherwise; `bytes` holds the stored bytes of TEXT (UTF-8,
// not validated) or BLOB and is empty otherwise.
struct ColumnValue {
    ValueType type = ValueType::null;
    std::int64_t integer = 0;
    std::string bytes;

    friend bool operator==(const ColumnValue&, const ColumnValue&) = default;
};

// A table name and its row count (P0-04 section 7, "[tables]").
struct TableSummary {
    std::string name;
    std::uint64_t row_count = 0;
};

// Called once per row, in order, with the row's columns in declared order.
// The span is valid only during the call.
using RowVisitor = std::function<void(std::span<const ColumnValue> row)>;

// The sqlite_schema columns visited by visit_schema_rows, in this order
// (P0-04 section 8, "schema": rootpage is excluded).
inline constexpr std::array<std::string_view, 4> SCHEMA_ROW_COLUMNS = {"type", "name", "tbl_name", "sql"};

// The version string of the linked SQLite library, sqlite3_libversion()
// (P0-04 4.1, --version), so that callers need not include SQLite.
[[nodiscard]] const char* sqlite_library_version() noexcept;

class WorldReader {
public:
    // Opens a world file read-only (SQLITE_OPEN_READONLY): never writes,
    // never creates a file, never leaves a journal (P0-02 9, "Open").
    // Validates in this order, returning the first failure:
    //   1. file_unreadable: the path is empty, not strict UTF-8 or holds a
    //      NUL byte (is_valid_utf8_path), or the file is missing, not a
    //      regular file, or unreadable;
    //   2. not_sqlite: no SQLite header;
    //   3. not_world: application_id != APPLICATION_ID, the file is in WAL
    //      mode, the SQLite header is followed by garbage, no meta table,
    //      or meta.format missing or wrong (P0-02 14.2);
    //   4. unsupported_schema_version: user_version or meta.schema_version
    //      != SCHEMA_VERSION ("world schema version X, this build reads Y");
    //   5. meta_key_missing: a key of REQUIRED_META_KEYS absent;
    //   6. meta_value_invalid: a required value not in canonical form, keys
    //      checked in ascending order (the eight history keys of P3-03 4.2
    //      by is_canonical_history_meta_value; param.races by syntax only;
    //      history_end_year canonical decimal in its place, and, after
    //      every other key, equal to param.history_span, P3-04 9.4).
    // The meta table is read once here; the meta accessors below do no I/O.
    [[nodiscard]] static Result<WorldReader> open(std::string_view path_utf8);

    WorldReader(WorldReader&& other) noexcept;
    WorldReader& operator=(WorldReader&& other) noexcept;
    WorldReader(const WorldReader&) = delete;
    WorldReader& operator=(const WorldReader&) = delete;
    ~WorldReader();

    // Closes the file now; the destructor does the same. Afterwards the
    // meta accessors still work and layer calls return sqlite_error.
    void close() noexcept;

    // --- Meta (P0-02 9, "Meta") ---------------------------------------------

    // The value of key, or std::nullopt if absent (a normal result).
    [[nodiscard]] std::optional<std::string> meta(std::string_view key) const;
    // Every meta row, in ascending key byte order.
    [[nodiscard]] std::vector<MetaEntry> meta_entries() const;

    // Typed accessors; the values were validated by open().
    [[nodiscard]] std::uint64_t seed() const noexcept;           // meta.seed
    [[nodiscard]] std::int64_t schema_version() const noexcept;  // meta.schema_version
    [[nodiscard]] std::string generator_version() const;         // meta.generator_version
    [[nodiscard]] std::string seed_phrase() const;               // meta.seed_phrase, may be empty
    [[nodiscard]] std::uint32_t map_size() const noexcept;       // meta.param.map_size
    [[nodiscard]] std::vector<std::string> stages() const;       // meta.stages split at ','
    [[nodiscard]] std::string content_hash() const;              // meta.content_hash
    // The path as given to open(), as the reader's messages print it.
    [[nodiscard]] const std::string& path() const noexcept;

    // --- Layers (P0-02 9, "Layer list", "Layer read") -----------------------

    // Every layer in id order. Reads the columns and the 24-byte blob header
    // only (SQLite incremental blob I/O); payloads are neither read nor
    // decoded. corrupt_layer, naming the layer, if a column is invalid or
    // the header fails parse_blob_header.
    [[nodiscard]] Result<std::vector<LayerInfo>> layers() const;

    // Decodes the layer called name. layer_not_found if there is none;
    // corrupt_layer, naming the layer, if a column is invalid, the blob
    // fails decode_layer_blob, or its header's width, height or element type
    // disagrees with the row.
    [[nodiscard]] Result<Layer> read_layer(std::string_view name) const;

    // --- Tables and raw rows (P0-02 14.10; P0-04 sections 7, 8) -------------
    //
    // Errors common to the functions below: table_not_found if no table of
    // that exact name (bytes) exists; no_primary_key if the table has none
    // (P0-02 5.3); real_value, naming table, column and row number, at the
    // first REAL value met (rows before it have already been visited);
    // sqlite_error for an SQLite failure. An exception thrown by a visitor
    // propagates to the caller.

    // Every table (sqlite_schema type 'table') except SQLite's own sqlite_*
    // tables, ascending name by bytes, with its row count (P0-04 7, 8).
    [[nodiscard]] Result<std::vector<TableSummary>> tables() const;

    // The column names of a table, in declared order (P0-04 8). Stored
    // columns only: generated and hidden columns are not listed, nor
    // visited by visit_table_rows.
    [[nodiscard]] Result<std::vector<std::string>> table_columns(std::string_view table) const;

    // The primary-key column names of a table, in key order (P0-04 8).
    // no_primary_key if it has none.
    [[nodiscard]] Result<std::vector<std::string>> primary_key_columns(std::string_view table) const;

    // Visits every row of a table in primary-key order (ORDER BY the key
    // columns in key order, BINARY collation), each with every column in
    // declared order (P0-04 8, "table").
    [[nodiscard]] Status visit_table_rows(std::string_view table, const RowVisitor& visit) const;

    // Same, collected into a vector (convenient for small tables and tests).
    [[nodiscard]] Result<std::vector<std::vector<ColumnValue>>> table_rows(std::string_view table) const;

    // Visits every row of sqlite_schema ordered by type, then name (BINARY),
    // with the columns of SCHEMA_ROW_COLUMNS (P0-04 8, "schema").
    [[nodiscard]] Status visit_schema_rows(const RowVisitor& visit) const;

    // Same, collected into a vector.
    [[nodiscard]] Result<std::vector<std::vector<ColumnValue>>> schema_rows() const;

private:
    explicit WorldReader(std::unique_ptr<detail::ReaderState> state) noexcept;
    std::unique_ptr<detail::ReaderState> state_;
};

// --- Typed rows of the region, chronology and history tables (P3-04 3.2) -----
//
// Each reads every row of one table in primary-key order (visit_table_rows)
// and decodes it into the row type its writer takes, so that a row read
// back equals the row written. Errors: those of visit_table_rows, and
// corrupt_layer ("table '<name>': row <n>: <reason>", n counted from 1)
// when a row has the wrong number of columns, a column of the wrong storage
// class, or NULL in a column that is not nullable.
[[nodiscard]] Result<std::vector<BiomeRow>> read_biome_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<RegionRow>> read_region_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<RegionBorderRow>> read_region_border_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<RegionBiomeRow>> read_region_biome_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<RaceRow>> read_race_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<RaceBiomeRow>> read_race_biome_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<CultureRow>> read_culture_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<GodRow>> read_god_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<AgeRow>> read_age_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<EventKindRow>> read_event_kind_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<EventKindRoleRow>> read_event_kind_role_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<EventKindValueRow>> read_event_kind_value_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<PhaseRow>> read_phase_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<EventRow>> read_event_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<EventParticipantRow>> read_event_participant_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<EventCauseRow>> read_event_cause_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<EventValueRow>> read_event_value_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<CivilizationRow>> read_civilization_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SettlementRow>> read_settlement_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SettlementCensusRow>> read_settlement_census_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<RegionControlRow>> read_region_control_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<RelationRow>> read_relation_rows(const WorldReader& world);
// Schema 8 (P5-12): table region_name, in primary-key order.
[[nodiscard]] Result<std::vector<RegionNameRow>> read_region_name_rows(const WorldReader& world);
// Schema 9 (P5-02 11.1): tables beast, monster_kind, beast_population,
// monster and site, in primary-key order.
[[nodiscard]] Result<std::vector<BeastRow>> read_beast_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MonsterKindRow>> read_monster_kind_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<BeastPopulationRow>> read_beast_population_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MonsterRow>> read_monster_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SiteRow>> read_site_rows(const WorldReader& world);
// Schema 10 (P5-03 16.1): tables race_relation and settlement_race, in
// primary-key order.
[[nodiscard]] Result<std::vector<RaceRelationRow>> read_race_relation_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SettlementRaceRow>> read_settlement_race_rows(const WorldReader& world);
// Schema 12 (P5-06 9.1, 9.3): tables figure and book, in primary-key order.
[[nodiscard]] Result<std::vector<FigureRow>> read_figure_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<BookRow>> read_book_rows(const WorldReader& world);
// Schema 14 (P5-08 9): table faction, in primary-key order.
[[nodiscard]] Result<std::vector<FactionRow>> read_faction_rows(const WorldReader& world);
// Schema 15 (P5-11 9): tables artifact_kind, artifact, artifact_holding, in
// primary-key order.
[[nodiscard]] Result<std::vector<ArtifactKindRow>> read_artifact_kind_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<ArtifactRow>> read_artifact_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<ArtifactHoldingRow>> read_artifact_holding_rows(const WorldReader& world);
// Schema 18 (FA-03 12.1): table guild_kind, in primary-key order.
[[nodiscard]] Result<std::vector<GuildKindRow>> read_guild_kind_rows(const WorldReader& world);
// Schema 22 (P6-03 13.1): table road, ascending id.
[[nodiscard]] Result<std::vector<RoadTableRow>> read_road_rows(const WorldReader& world);
// Schema 23 (P6-04 12.1): tables derived_site, site_layout, dungeon and
// event_site, in primary-key order.
[[nodiscard]] Result<std::vector<DerivedSiteRow>> read_derived_site_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SiteLayoutRow>> read_site_layout_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<DungeonTableRow>> read_dungeon_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<EventSiteTableRow>> read_event_site_rows(const WorldReader& world);
// Schema 24 (P6-05 9.1): table land_mark, ascending id.
[[nodiscard]] Result<std::vector<LandMarkTableRow>> read_land_mark_rows(const WorldReader& world);
// Schema 25 (P6-04a 12.1): table dungeon_prize, ascending id.
[[nodiscard]] Result<std::vector<DungeonPrizeRow>> read_dungeon_prize_rows(const WorldReader& world);
// Schema 26 (P6-06 8.1): table spellbook, ascending id.
[[nodiscard]] Result<std::vector<SpellbookTableRow>> read_spellbook_rows(const WorldReader& world);
// Schema 28 (P6-07 9.1): the five tables of the stage hooks, in key order.
[[nodiscard]] Result<std::vector<QuestTemplateRow>> read_quest_template_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<QuestTemplateParamRow>> read_quest_template_param_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<ChronicleRow>> read_chronicle_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<QuestHookRow>> read_quest_hook_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<QuestHookParamRow>> read_quest_hook_param_rows(const WorldReader& world);
// Schema 29 (P6-07a 9.1): table rock_district, ascending id.
[[nodiscard]] Result<std::vector<RockDistrictTableRow>> read_rock_district_rows(const WorldReader& world);
// Schema 30 (P6-08 16): the tables plan_kit, site_plan and plan_part, key order.
[[nodiscard]] Result<std::vector<PlanKitRow>> read_plan_kit_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SitePlanRow>> read_site_plan_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<PlanPartRow>> read_plan_part_rows(const WorldReader& world);
// Schema 33 (P6-08a 13.1): the four tables in their row order.
[[nodiscard]] Result<std::vector<LandMoodTableRow>> read_land_mood_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<CreatureKindTableRow>> read_creature_kind_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<CreatureRuleTableRow>> read_creature_rule_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<CreaturePlaceTableRow>> read_creature_place_rows(const WorldReader& world);
// Schema 34 (P6-08d 11.1): the sky tables, in their key order.
[[nodiscard]] Result<std::vector<SkyDayRow>> read_sky_day_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SkyTideRow>> read_sky_tide_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SkyConstellationRow>> read_sky_constellation_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SkyStarRow>> read_sky_star_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<SkyLineRow>> read_sky_line_rows(const WorldReader& world);
// Schema 35 (P6-09 17.1): the structure tables, in their key order.
[[nodiscard]] Result<std::vector<StructureKitRow>> read_structure_kit_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<StructureStyleRow>> read_structure_style_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<StructureDiggerRow>> read_structure_digger_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<StructureTableRow>> read_structure_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<StructureSiteTableRow>> read_structure_site_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<StructureLevelTableRow>> read_structure_level_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<StructureRoomTableRow>> read_structure_room_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<StructureLinkTableRow>> read_structure_link_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<StructureItemTableRow>> read_structure_item_rows(const WorldReader& world);
// Schema 37 (P6-09b 14.1): the matter tables, in their key order.
[[nodiscard]] Result<std::vector<MatterKindRow>> read_matter_kind_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterRow>> read_matter_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterPlaceRow>> read_matter_place_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterActorRow>> read_matter_actor_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterEventRow>> read_matter_event_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterKeyRow>> read_matter_key_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterDungeonRow>> read_matter_dungeon_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterHookRow>> read_matter_hook_rows(const WorldReader& world);
// Schema 38 (P6-09e 15.1): matter_side, matter_ending, matter_link, matter_rumour, in their key order.
[[nodiscard]] Result<std::vector<MatterSideRow>> read_matter_side_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterEndingRow>> read_matter_ending_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterLinkRow>> read_matter_link_rows(const WorldReader& world);
[[nodiscard]] Result<std::vector<MatterRumourRow>> read_matter_rumour_rows(const WorldReader& world);

}  // namespace worldgen::db
