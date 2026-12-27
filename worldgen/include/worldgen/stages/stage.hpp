#pragma once

// The stage interface of the generation pipeline (spec P1-00 sections 3,
// 5.1 and 10.1; P0-04 amendment 16 (a); P0-02 section 6 step 3).
//
// Stages run in a fixed order, each in its own stage transaction. A stage is
// a function of one StageContext. Through it, and only through it, the
// stage sees what a stage may depend on (P1-00 5.1): the seed, the world
// parameters, the loaded content, and the stored layers written by earlier
// stages, exactly as written (the grids that were encoded into the world,
// which decode to the same values). It writes its own layers through the
// context, and the pipeline commits its transaction when it returns. A
// stage is never handed another stage's working arrays: the only grids a
// context exposes are committed layers.
//
// The thread count (P1-00 D10) is in the context for scheduling parallel
// steps; it must never change a result.

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/writer.hpp"
#include "worldgen/history/params.hpp"

namespace worldgen::stages {

namespace detail {
class Pipeline;
}

// The context of one stage run (P1-00 5.1). Created by the pipeline for one
// stage and destroyed when the stage returns; not copyable or movable.
class StageContext {
public:
    StageContext(const StageContext&) = delete;
    StageContext& operator=(const StageContext&) = delete;
    StageContext(StageContext&&) = delete;
    StageContext& operator=(StageContext&&) = delete;
    ~StageContext();

    // The stage's name, as recorded in meta.stages (P1-00 3).
    [[nodiscard]] std::string_view stage_name() const noexcept;
    // meta.seed: the world seed every stream of the stage derives from
    // (P0-01 7.3).
    [[nodiscard]] std::uint64_t seed() const noexcept;
    // param.map_size: the map side N (P1-00 2.1).
    [[nodiscard]] std::int64_t map_size() const noexcept;
    // Threads for parallel steps, 1 to 256 (P1-00 D10). Scheduling only.
    [[nodiscard]] std::uint32_t threads() const noexcept;
    // The loaded content (P0-03): the tuning definitions and data kinds.
    [[nodiscard]] const data::ContentSet& content() const noexcept;
    // The history settings of the world (P3-03 4.1 step 4): exactly the
    // values generate_world records in meta.
    [[nodiscard]] const history::HistoryParams& history_params() const noexcept;

    // A layer written by an earlier stage of this run, by name, as stored
    // (P1-00 5.1), or nullptr if no earlier stage wrote it. Layers this
    // stage has written itself are not returned.
    [[nodiscard]] const db::LayerGrid* find_layer(std::string_view name) const noexcept;
    // As find_layer, but FatalError if absent (a stage's declared input is
    // missing: the stage list or a fixture world is wrong).
    [[nodiscard]] const db::LayerGrid& layer(std::string_view name) const;

    // The rows of table `pass` written by earlier stages of this run, in id
    // order, exactly as written (P1-06 2: the regions stage reads them).
    // Rows this stage has written itself are not returned.
    [[nodiscard]] std::span<const db::PassRow> passes() const noexcept;

    // The rows of table `region` written by earlier stages of this run, in
    // id order, exactly as written (P3-03 3: the chronology stage reads the
    // names). Rows this stage has written itself are not returned.
    [[nodiscard]] std::span<const db::RegionRow> regions() const noexcept;

    // The rows of tables region_border, region_biome, race, race_biome,
    // culture, god and age written by earlier stages of this run, in key
    // order, exactly as written (P3-04 3.3: the history stage reads them).
    // Rows this stage has written itself are not returned.
    [[nodiscard]] std::span<const db::RegionBorderRow> region_borders() const noexcept;
    // The rows of table `biome` written by earlier stages of this run, in id
    // order, exactly as written (P3-05 3.2: the history stage reads them).
    [[nodiscard]] std::span<const db::BiomeRow> biomes() const noexcept;
    [[nodiscard]] std::span<const db::RegionBiomeRow> region_biomes() const noexcept;
    [[nodiscard]] std::span<const db::RaceRow> races() const noexcept;
    [[nodiscard]] std::span<const db::RaceBiomeRow> race_biomes() const noexcept;
    [[nodiscard]] std::span<const db::CultureRow> cultures() const noexcept;
    [[nodiscard]] std::span<const db::GodRow> gods() const noexcept;
    [[nodiscard]] std::span<const db::AgeRow> ages() const noexcept;

    // Writes one of this stage's layers with the next layer id and codec 1
    // (P1-00 4 rules 1 and 2; P0-02 5.6). Layers are written in the order of
    // these calls. FatalError as StageWriter::write_layer (invalid name or
    // grid, a name already used), and if called after the stage returned.
    void write_layer(std::string_view name, db::LayerGrid grid);

    // Writes one row of table `pass` (P1-01 9.1). Ids are 1, 2, 3, ... in
    // the order of these calls. FatalError as StageWriter::write_pass.
    void write_pass(const db::PassRow& row);

    // Writes one row of table `biome` (P1-04 B6), in ascending id.
    // FatalError as StageWriter::write_biome.
    void write_biome(const db::BiomeRow& row);

    // Writes the row of table `climate` (P1-03 C7). FatalError as
    // StageWriter::write_climate.
    void write_climate(const db::ClimateRow& row);

    // Write one row of tables `region`, `region_border` and `region_biome`
    // (P1-06 RG14), each in ascending key. FatalError as the StageWriter
    // functions of the same names.
    void write_region(const db::RegionRow& row);
    void write_region_border(const db::RegionBorderRow& row);
    void write_region_biome(const db::RegionBiomeRow& row);

    // Write one row of tables `race`, `race_biome`, `culture`, `god` and
    // `age` (P3-03 5.3), each in ascending key. FatalError as the
    // StageWriter functions of the same names.
    void write_race(const db::RaceRow& row);
    void write_race_biome(const db::RaceBiomeRow& row);
    void write_culture(const db::CultureRow& row);
    void write_god(const db::GodRow& row);
    void write_age(const db::AgeRow& row);

    // Write one row of each of the thirteen history tables (P3-04 9.3),
    // each in ascending key. FatalError as the StageWriter functions of the
    // same names.
    void write_event_kind(const db::EventKindRow& row);
    void write_event_kind_role(const db::EventKindRoleRow& row);
    void write_event_kind_value(const db::EventKindValueRow& row);
    void write_phase(const db::PhaseRow& row);
    void write_event(const db::EventRow& row);
    void write_event_participant(const db::EventParticipantRow& row);
    void write_event_cause(const db::EventCauseRow& row);
    void write_event_value(const db::EventValueRow& row);
    void write_civilization(const db::CivilizationRow& row);
    void write_settlement(const db::SettlementRow& row);
    void write_settlement_census(const db::SettlementCensusRow& row);
    void write_region_control(const db::RegionControlRow& row);
    void write_relation(const db::RelationRow& row);
    void write_region_name(const db::RegionNameRow& row);  // schema 8 (P5-12)
    // schema 9 (P5-02)
    void write_beast(const db::BeastRow& row);
    void write_monster_kind(const db::MonsterKindRow& row);
    void write_beast_population(const db::BeastPopulationRow& row);
    void write_monster(const db::MonsterRow& row);
    void write_site(const db::SiteRow& row);
    void write_race_relation(const db::RaceRelationRow& row);    // schema 10 (P5-03)
    void write_settlement_race(const db::SettlementRaceRow& row);
    void write_figure(const db::FigureRow& row);  // schema 12 (P5-06)
    void write_book(const db::BookRow& row);
    void write_faction(const db::FactionRow& row);  // schema 14 (P5-08)
    void write_artifact_kind(const db::ArtifactKindRow& row);  // schema 15 (P5-11)
    void write_artifact(const db::ArtifactRow& row);
    void write_artifact_holding(const db::ArtifactHoldingRow& row);
    void write_guild_kind(const db::GuildKindRow& row);  // schema 18 (FA-03)
    void write_road(const db::RoadTableRow& row);        // schema 22 (P6-03)
    // schema 23 (P6-04): the tables of the stage sites.
    void write_derived_site(const db::DerivedSiteRow& row);
    void write_site_layout(const db::SiteLayoutRow& row);
    void write_dungeon(const db::DungeonTableRow& row);
    void write_event_site(const db::EventSiteTableRow& row);
    // schema 24 (P6-05): the table of the stage marks.
    void write_land_mark(const db::LandMarkTableRow& row);
    void write_dungeon_prize(const db::DungeonPrizeRow& row);  // P6-04a 12.1
    void write_spellbook(const db::SpellbookTableRow& row);    // P6-06 8.1 (schema 26)
    // schema 28 (P6-07 9.1): the tables of the stage hooks.
    void write_quest_template(const db::QuestTemplateRow& row);
    void write_quest_template_param(const db::QuestTemplateParamRow& row);
    void write_chronicle(const db::ChronicleRow& row);
    void write_quest_hook(const db::QuestHookRow& row);
    void write_quest_hook_param(const db::QuestHookParamRow& row);
    // schema 29 (P6-07a 9.1): the table of the stage rock.
    void write_rock_district(const db::RockDistrictTableRow& row);
    // schema 30 (P6-08 16): the tables of the stage plans.
    void write_plan_kit(const db::PlanKitRow& row);
    void write_site_plan(const db::SitePlanRow& row);
    void write_plan_part(const db::PlanPartRow& row);
    // schema 33 (P6-08a 13.1): the tables of the stages moods and creatures.
    void write_land_mood(const db::LandMoodTableRow& row);
    void write_creature_kind(const db::CreatureKindTableRow& row);
    void write_creature_rule(const db::CreatureRuleTableRow& row);
    void write_creature_place(const db::CreaturePlaceTableRow& row);
    // schema 34 (P6-08d 11.1): the tables of the stage sky.
    void write_sky_day(const db::SkyDayRow& row);
    void write_sky_tide(const db::SkyTideRow& row);
    void write_sky_constellation(const db::SkyConstellationRow& row);
    void write_sky_star(const db::SkyStarRow& row);
    void write_sky_line(const db::SkyLineRow& row);
    // Schema 35 (P6-09 17.1).
    void write_structure_kit(const db::StructureKitRow& row);
    void write_structure_style(const db::StructureStyleRow& row);
    void write_structure_digger(const db::StructureDiggerRow& row);
    void write_structure(const db::StructureTableRow& row);
    void write_structure_site(const db::StructureSiteTableRow& row);
    void write_structure_level(const db::StructureLevelTableRow& row);
    void write_structure_room(const db::StructureRoomTableRow& row);
    void write_structure_link(const db::StructureLinkTableRow& row);
    void write_structure_item(const db::StructureItemTableRow& row);
    // schema 37 (P6-09b 14.1): the tables of the stage matter.
    void write_matter_kind(const db::MatterKindRow& row);
    void write_matter(const db::MatterRow& row);
    void write_matter_place(const db::MatterPlaceRow& row);
    void write_matter_actor(const db::MatterActorRow& row);
    void write_matter_event(const db::MatterEventRow& row);
    void write_matter_key(const db::MatterKeyRow& row);
    void write_matter_dungeon(const db::MatterDungeonRow& row);
    void write_matter_hook(const db::MatterHookRow& row);
    // schema 38 (P6-09e 15.1).
    void write_matter_side(const db::MatterSideRow& row);
    void write_matter_ending(const db::MatterEndingRow& row);
    void write_matter_link(const db::MatterLinkRow& row);
    void write_matter_rumour(const db::MatterRumourRow& row);
    // meta.<key> = value (WorldWriter::set_stage_meta_integer; P6-03 L-N2).
    void set_meta_integer(std::string_view key, std::int64_t value);
    // The same for a text value (WorldWriter::set_stage_meta_text; P6-09a 10).
    void set_meta_text(std::string_view key, std::string_view value);

    // P6-03 3: the rows of tables event, event_participant, event_value,
    // settlement, relation and site written by earlier stages of this run
    // (the history stage), in key order, exactly as written. Rows this stage
    // has written itself are not returned.
    [[nodiscard]] std::span<const db::EventRow> events() const noexcept;
    [[nodiscard]] std::span<const db::EventParticipantRow> event_participants() const noexcept;
    [[nodiscard]] std::span<const db::EventValueRow> event_values() const noexcept;
    [[nodiscard]] std::span<const db::SettlementRow> settlements() const noexcept;
    [[nodiscard]] std::span<const db::RelationRow> relations() const noexcept;
    [[nodiscard]] std::span<const db::SiteRow> sites() const noexcept;
    // P6-03 L-N7: the rows of table region_control, as written.
    [[nodiscard]] std::span<const db::RegionControlRow> region_controls() const noexcept;
    // P6-04 2 (reading S-R9): the rows of tables event_cause, figure,
    // monster, monster_kind, artifact_holding, book, faction (history) and
    // road (routes) written by earlier stages of this run, in key order,
    // exactly as written.
    [[nodiscard]] std::span<const db::EventCauseRow> event_causes() const noexcept;
    [[nodiscard]] std::span<const db::FigureRow> figures() const noexcept;
    [[nodiscard]] std::span<const db::MonsterRow> monsters() const noexcept;
    [[nodiscard]] std::span<const db::MonsterKindRow> monster_kinds() const noexcept;
    [[nodiscard]] std::span<const db::ArtifactHoldingRow> artifact_holdings() const noexcept;
    // P6-04 r3 (8.2a): the artifact rows, as written.
    [[nodiscard]] std::span<const db::ArtifactRow> artifacts() const noexcept;
    [[nodiscard]] std::span<const db::BookRow> books() const noexcept;
    [[nodiscard]] std::span<const db::FactionRow> factions() const noexcept;
    [[nodiscard]] std::span<const db::RoadTableRow> roads() const noexcept;
    // P6-05 2: the rows of table settlement_census (history) and
    // derived_site (sites) written by earlier stages of this run, in key
    // order, exactly as written.
    [[nodiscard]] std::span<const db::SettlementCensusRow> settlement_census() const noexcept;
    [[nodiscard]] std::span<const db::DerivedSiteRow> derived_sites() const noexcept;
    // P6-04a 6: the rows of tables beast and beast_population (history), as
    // written.
    [[nodiscard]] std::span<const db::BeastRow> beasts() const noexcept;
    [[nodiscard]] std::span<const db::BeastPopulationRow> beast_populations() const noexcept;
    // P6-06 3: the rows of tables civilization and guild_kind (history), as
    // written.
    [[nodiscard]] std::span<const db::CivilizationRow> civilizations() const noexcept;
    [[nodiscard]] std::span<const db::GuildKindRow> guild_kinds() const noexcept;
    // P6-07 3: the rows of tables artifact_kind (history), dungeon,
    // dungeon_prize (sites) and spellbook (spellbooks), as written.
    [[nodiscard]] std::span<const db::ArtifactKindRow> artifact_kinds() const noexcept;
    [[nodiscard]] std::span<const db::DungeonTableRow> dungeons() const noexcept;
    [[nodiscard]] std::span<const db::DungeonPrizeRow> dungeon_prizes() const noexcept;
    [[nodiscard]] std::span<const db::SpellbookTableRow> spellbooks() const noexcept;
    // P6-08 2: the rows of tables settlement_race (history) and rock_district
    // (rock), as written.
    [[nodiscard]] std::span<const db::SettlementRaceRow> settlement_races() const noexcept;
    // P6-09e 2: the rows of table race_relation (history), as written.
    [[nodiscard]] std::span<const db::RaceRelationRow> race_relations() const noexcept;
    [[nodiscard]] std::span<const db::RockDistrictTableRow> rock_districts() const noexcept;
    // P6-08a 2: the land marks, settlement plans and land moods committed in
    // this run, and whether a stage of that name was committed in this run.
    [[nodiscard]] std::span<const db::LandMarkTableRow> land_marks() const noexcept;
    [[nodiscard]] std::span<const db::SitePlanRow> site_plans() const noexcept;
    // P6-09 2: the plan parts and plan kits the structures stage reads.
    [[nodiscard]] std::span<const db::PlanPartRow> plan_parts() const noexcept;
    [[nodiscard]] std::span<const db::PlanKitRow> plan_kits() const noexcept;
    [[nodiscard]] std::span<const db::LandMoodTableRow> land_moods() const noexcept;
    // [r2] P6-08a 12a.1: the creature kinds and places committed in this run.
    [[nodiscard]] std::span<const db::CreatureKindTableRow> creature_kinds() const noexcept;
    [[nodiscard]] std::span<const db::CreaturePlaceTableRow> creature_places() const noexcept;
    [[nodiscard]] bool stage_ran(std::string_view name) const noexcept;
    // P6-09b 2: the rows of tables region_name (history), event_site (sites),
    // structure and structure_site (structures), chronicle, quest_hook and
    // quest_hook_param (hooks) committed in this run, as written; and the
    // value an earlier stage of this run set for a stage meta key (nullopt
    // when none did).
    [[nodiscard]] std::span<const db::RegionNameRow> region_names() const noexcept;
    [[nodiscard]] std::span<const db::EventSiteTableRow> event_sites() const noexcept;
    [[nodiscard]] std::span<const db::StructureTableRow> structures() const noexcept;
    [[nodiscard]] std::span<const db::StructureSiteTableRow> structure_sites() const noexcept;
    [[nodiscard]] std::span<const db::ChronicleRow> chronicles() const noexcept;
    [[nodiscard]] std::span<const db::QuestHookRow> quest_hooks() const noexcept;
    [[nodiscard]] std::span<const db::QuestHookParamRow> quest_hook_params() const noexcept;
    [[nodiscard]] std::optional<std::string> stage_meta(std::string_view key) const;

private:
    friend class detail::Pipeline;
    struct State;
    explicit StageContext(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
};

// A stage entry point: one function of the context (P1-00 3). It raises
// FatalError (P0-01 4.1) on any contract violation; the stage's transaction
// is then rolled back and generation fails.
using StageEntry = void (*)(StageContext& context);

// A stage of the pipeline: its name and entry point.
struct StageInfo {
    std::string_view name;
    StageEntry run = nullptr;
};

// The names of the stages of P1-00 section 3 and P3-00 5, in run order,
// implemented or not: the six geography stages, then `chronology` (P3-03)
// and `history` (P3-04 to P3-06).
inline constexpr std::array<std::string_view, 20> STAGE_NAMES = {
    "elevation", "hydrology", "climate", "biomes", "resources", "regions", "chronology", "history", "routes", "sites",
    "marks",     "spellbooks", "rock",    "plans",  "moods",   "creatures", "structures", "sky", "hooks",
    "matter",  // P6-09b 3: the twentieth and last
};

// The implemented stages, in run order (P1-00 3, 10.1; P3-03 4.3; P3-04
// 9.5): the stages generate runs by default. Each implemented stage is the
// next one of STAGE_NAMES: `elevation` (P1-01), `hydrology` (P1-02),
// `climate` (P1-03), `biomes` (P1-04), `resources` (P1-05), `regions`
// (P1-06), `chronology` (P3-03) and `history` (P3-04, the engine with stub
// subsystems).
[[nodiscard]] std::span<const StageInfo> implemented_stages() noexcept;

// The former name of implemented_stages(), from before the history stages.
[[nodiscard]] inline std::span<const StageInfo> implemented_geography_stages() noexcept {
    return implemented_stages();
}

// --- Stage limit (P1-00 10.1, --until) ------------------------------------------

// `--until none`: run no stage (the P0 empty world).
inline constexpr std::string_view UNTIL_NONE = "none";

// Why a stage limit is not usable (P1-00 10.1: each is a usage error, exit 2).
enum class StageLimitError : std::uint8_t {
    none = 0,         // usable: "none" or an implemented stage name
    not_implemented,  // a name of STAGE_NAMES with no implementation yet
    unknown,          // not a stage name at all
};

// Checks a --until value (P1-00 10.1).
[[nodiscard]] StageLimitError check_stage_limit(std::string_view until) noexcept;

// The stages to run, in order, for a limit (P1-00 10.1): every implemented
// stage when `until` is std::nullopt; none for UNTIL_NONE; otherwise the
// implemented stages up to and including `until`. FatalError if
// check_stage_limit(until) is not none.
[[nodiscard]] std::vector<StageInfo> stages_until(const std::optional<std::string>& until);

// The former name of stages_until(), from before the history stages.
[[nodiscard]] inline std::vector<StageInfo> geography_stages_until(const std::optional<std::string>& until) {
    return stages_until(until);
}

}  // namespace worldgen::stages
