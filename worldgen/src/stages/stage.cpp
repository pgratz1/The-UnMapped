// The stage interface and the stage pipeline (P1-00 3, 5.1, 10.1).

#include "worldgen/stages/stage.hpp"
#include <algorithm>

#include "stages/pipeline.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/parallel.hpp"
#include "worldgen/stages/biomes.hpp"
#include "worldgen/stages/chronology.hpp"
#include "worldgen/stages/climate.hpp"
#include "worldgen/stages/elevation.hpp"
#include "worldgen/stages/history.hpp"
#include "worldgen/stages/hydrology.hpp"
#include "worldgen/stages/marks.hpp"
#include "worldgen/stages/regions.hpp"
#include "worldgen/stages/resources.hpp"
#include "worldgen/stages/routes.hpp"
#include "worldgen/stages/sites.hpp"
#include "worldgen/stages/spellbooks.hpp"
#include "worldgen/stages/hooks.hpp"
#include "worldgen/stages/matter.hpp"
#include "worldgen/stages/rock.hpp"
#include "worldgen/stages/plans.hpp"
#include "worldgen/stages/moods.hpp"
#include "worldgen/stages/creatures.hpp"
#include "worldgen/stages/sky.hpp"
#include "worldgen/stages/structures.hpp"

namespace worldgen::stages {

// --- StageContext ------------------------------------------------------------------

struct StageContext::State {
    detail::Pipeline& pipeline;
    db::StageWriter stage;
    std::vector<detail::StoredLayer> written;  // this stage's layers, in writing order
    std::vector<db::PassRow> written_passes;   // this stage's pass rows, in writing order
    std::vector<db::RegionRow> written_regions;  // this stage's region rows, in writing order
    detail::Pipeline::CommittedRows written_rows;  // this stage's rows of the tables history reads
};

StageContext::StageContext(std::unique_ptr<State> state) : state_(std::move(state)) {}
StageContext::~StageContext() = default;

std::string_view StageContext::stage_name() const noexcept {
    return state_->stage.name();
}

std::uint64_t StageContext::seed() const noexcept {
    return state_->pipeline.writer().seed();
}

std::int64_t StageContext::map_size() const noexcept {
    return state_->pipeline.map_size();
}

std::uint32_t StageContext::threads() const noexcept {
    return state_->pipeline.threads();
}

const data::ContentSet& StageContext::content() const noexcept {
    return state_->pipeline.content();
}

const history::HistoryParams& StageContext::history_params() const noexcept {
    return state_->pipeline.history_params();
}

const db::LayerGrid* StageContext::find_layer(std::string_view name) const noexcept {
    for (const detail::StoredLayer& layer : state_->pipeline.layers()) {
        if (layer.name == name) {
            return &layer.grid;
        }
    }
    return nullptr;
}

const db::LayerGrid& StageContext::layer(std::string_view name) const {
    const db::LayerGrid* grid = find_layer(name);
    if (grid == nullptr) {
        fatal("StageContext::layer: no earlier stage wrote the layer this stage reads");
    }
    return *grid;
}

void StageContext::write_layer(std::string_view name, db::LayerGrid grid) {
    db::WorldWriter& writer = state_->pipeline.writer();
    state_->stage.write_layer(writer.next_layer_id(), name, grid, db::Codec::delta_varint);
    state_->written.push_back(detail::StoredLayer{std::string(name), std::move(grid)});
}

std::span<const db::PassRow> StageContext::passes() const noexcept {
    return state_->pipeline.passes();
}

void StageContext::write_pass(const db::PassRow& row) {
    state_->stage.write_pass(row);
    state_->written_passes.push_back(row);
}

void StageContext::write_biome(const db::BiomeRow& row) {
    state_->stage.write_biome(row);
    state_->written_rows.biomes.push_back(row);
}

std::span<const db::BiomeRow> StageContext::biomes() const noexcept {
    return state_->pipeline.rows().biomes;
}

void StageContext::write_climate(const db::ClimateRow& row) {
    state_->stage.write_climate(row);
}

std::span<const db::RegionRow> StageContext::regions() const noexcept {
    return state_->pipeline.regions();
}

void StageContext::write_region(const db::RegionRow& row) {
    state_->stage.write_region(row);
    state_->written_regions.push_back(row);
}

void StageContext::write_region_border(const db::RegionBorderRow& row) {
    state_->stage.write_region_border(row);
    state_->written_rows.region_borders.push_back(row);
}

void StageContext::write_region_biome(const db::RegionBiomeRow& row) {
    state_->stage.write_region_biome(row);
    state_->written_rows.region_biomes.push_back(row);
}

void StageContext::write_race(const db::RaceRow& row) {
    state_->stage.write_race(row);
    state_->written_rows.races.push_back(row);
}

void StageContext::write_race_biome(const db::RaceBiomeRow& row) {
    state_->stage.write_race_biome(row);
    state_->written_rows.race_biomes.push_back(row);
}

void StageContext::write_culture(const db::CultureRow& row) {
    state_->stage.write_culture(row);
    state_->written_rows.cultures.push_back(row);
}

void StageContext::write_god(const db::GodRow& row) {
    state_->stage.write_god(row);
    state_->written_rows.gods.push_back(row);
}

void StageContext::write_age(const db::AgeRow& row) {
    state_->stage.write_age(row);
    state_->written_rows.ages.push_back(row);
}

std::span<const db::RegionBorderRow> StageContext::region_borders() const noexcept {
    return state_->pipeline.rows().region_borders;
}

std::span<const db::RegionBiomeRow> StageContext::region_biomes() const noexcept {
    return state_->pipeline.rows().region_biomes;
}

std::span<const db::RaceRow> StageContext::races() const noexcept {
    return state_->pipeline.rows().races;
}

std::span<const db::RaceBiomeRow> StageContext::race_biomes() const noexcept {
    return state_->pipeline.rows().race_biomes;
}

std::span<const db::CultureRow> StageContext::cultures() const noexcept {
    return state_->pipeline.rows().cultures;
}

std::span<const db::GodRow> StageContext::gods() const noexcept {
    return state_->pipeline.rows().gods;
}

std::span<const db::AgeRow> StageContext::ages() const noexcept {
    return state_->pipeline.rows().ages;
}

void StageContext::write_event_kind(const db::EventKindRow& row) {
    state_->stage.write_event_kind(row);
}

void StageContext::write_event_kind_role(const db::EventKindRoleRow& row) {
    state_->stage.write_event_kind_role(row);
}

void StageContext::write_event_kind_value(const db::EventKindValueRow& row) {
    state_->stage.write_event_kind_value(row);
}

void StageContext::write_phase(const db::PhaseRow& row) {
    state_->stage.write_phase(row);
}

void StageContext::write_event(const db::EventRow& row) {
    state_->stage.write_event(row);
    state_->written_rows.events.push_back(row);
}

std::span<const db::EventRow> StageContext::events() const noexcept {
    return state_->pipeline.rows().events;
}

void StageContext::write_event_participant(const db::EventParticipantRow& row) {
    state_->stage.write_event_participant(row);
    state_->written_rows.event_participants.push_back(row);
}

std::span<const db::EventParticipantRow> StageContext::event_participants() const noexcept {
    return state_->pipeline.rows().event_participants;
}

void StageContext::write_event_cause(const db::EventCauseRow& row) {
    state_->stage.write_event_cause(row);
    state_->written_rows.event_causes.push_back(row);
}

std::span<const db::EventCauseRow> StageContext::event_causes() const noexcept {
    return state_->pipeline.rows().event_causes;
}

void StageContext::write_event_value(const db::EventValueRow& row) {
    state_->stage.write_event_value(row);
    state_->written_rows.event_values.push_back(row);
}

std::span<const db::EventValueRow> StageContext::event_values() const noexcept {
    return state_->pipeline.rows().event_values;
}

void StageContext::write_civilization(const db::CivilizationRow& row) {
    state_->stage.write_civilization(row);
    state_->written_rows.civilizations.push_back(row);
}

std::span<const db::CivilizationRow> StageContext::civilizations() const noexcept {
    return state_->pipeline.rows().civilizations;
}

void StageContext::write_settlement(const db::SettlementRow& row) {
    state_->stage.write_settlement(row);
    state_->written_rows.settlements.push_back(row);
}

std::span<const db::SettlementRow> StageContext::settlements() const noexcept {
    return state_->pipeline.rows().settlements;
}

void StageContext::write_settlement_census(const db::SettlementCensusRow& row) {
    state_->stage.write_settlement_census(row);
    state_->written_rows.settlement_census.push_back(row);
}

std::span<const db::SettlementCensusRow> StageContext::settlement_census() const noexcept {
    return state_->pipeline.rows().settlement_census;
}

void StageContext::write_region_control(const db::RegionControlRow& row) {
    state_->stage.write_region_control(row);
    state_->written_rows.region_control.push_back(row);
}

std::span<const db::RegionControlRow> StageContext::region_controls() const noexcept {
    return state_->pipeline.rows().region_control;
}

void StageContext::write_relation(const db::RelationRow& row) {
    state_->stage.write_relation(row);
    state_->written_rows.relations.push_back(row);
}

std::span<const db::RelationRow> StageContext::relations() const noexcept {
    return state_->pipeline.rows().relations;
}

void StageContext::write_region_name(const db::RegionNameRow& row) {
    state_->stage.write_region_name(row);
    state_->written_rows.region_names.push_back(row);
}

void StageContext::write_beast(const db::BeastRow& row) {
    state_->stage.write_beast(row);
    state_->written_rows.beasts.push_back(row);
}

std::span<const db::BeastRow> StageContext::beasts() const noexcept {
    return state_->pipeline.rows().beasts;
}

std::span<const db::BeastPopulationRow> StageContext::beast_populations() const noexcept {
    return state_->pipeline.rows().beast_populations;
}

void StageContext::write_monster_kind(const db::MonsterKindRow& row) {
    state_->stage.write_monster_kind(row);
    state_->written_rows.monster_kinds.push_back(row);
}

std::span<const db::MonsterKindRow> StageContext::monster_kinds() const noexcept {
    return state_->pipeline.rows().monster_kinds;
}

void StageContext::write_beast_population(const db::BeastPopulationRow& row) {
    state_->stage.write_beast_population(row);
    state_->written_rows.beast_populations.push_back(row);
}

void StageContext::write_monster(const db::MonsterRow& row) {
    state_->stage.write_monster(row);
    state_->written_rows.monsters.push_back(row);
}

std::span<const db::MonsterRow> StageContext::monsters() const noexcept {
    return state_->pipeline.rows().monsters;
}

void StageContext::write_site(const db::SiteRow& row) {
    state_->stage.write_site(row);
    state_->written_rows.sites.push_back(row);
}

std::span<const db::SiteRow> StageContext::sites() const noexcept {
    return state_->pipeline.rows().sites;
}

void StageContext::write_race_relation(const db::RaceRelationRow& row) {
    state_->stage.write_race_relation(row);
    state_->written_rows.race_relations.push_back(row);
}

std::span<const db::RaceRelationRow> StageContext::race_relations() const noexcept {
    return state_->pipeline.rows().race_relations;
}

void StageContext::write_settlement_race(const db::SettlementRaceRow& row) {
    state_->stage.write_settlement_race(row);
    state_->written_rows.settlement_races.push_back(row);
}

std::span<const db::SettlementRaceRow> StageContext::settlement_races() const noexcept {
    return state_->pipeline.rows().settlement_races;
}

void StageContext::write_figure(const db::FigureRow& row) {
    state_->stage.write_figure(row);
    state_->written_rows.figures.push_back(row);
}

std::span<const db::FigureRow> StageContext::figures() const noexcept {
    return state_->pipeline.rows().figures;
}

void StageContext::write_book(const db::BookRow& row) {
    state_->stage.write_book(row);
    state_->written_rows.books.push_back(row);
}

std::span<const db::BookRow> StageContext::books() const noexcept {
    return state_->pipeline.rows().books;
}

void StageContext::write_faction(const db::FactionRow& row) {
    state_->stage.write_faction(row);
    state_->written_rows.factions.push_back(row);
}

std::span<const db::FactionRow> StageContext::factions() const noexcept {
    return state_->pipeline.rows().factions;
}

void StageContext::write_artifact_kind(const db::ArtifactKindRow& row) {
    state_->stage.write_artifact_kind(row);
    state_->written_rows.artifact_kinds.push_back(row);
}

std::span<const db::ArtifactKindRow> StageContext::artifact_kinds() const noexcept {
    return state_->pipeline.rows().artifact_kinds;
}

void StageContext::write_artifact(const db::ArtifactRow& row) {
    state_->stage.write_artifact(row);
    state_->written_rows.artifacts.push_back(row);
}

std::span<const db::ArtifactRow> StageContext::artifacts() const noexcept {
    return state_->pipeline.rows().artifacts;
}

void StageContext::write_artifact_holding(const db::ArtifactHoldingRow& row) {
    state_->stage.write_artifact_holding(row);
    state_->written_rows.artifact_holdings.push_back(row);
}

std::span<const db::ArtifactHoldingRow> StageContext::artifact_holdings() const noexcept {
    return state_->pipeline.rows().artifact_holdings;
}

void StageContext::write_guild_kind(const db::GuildKindRow& row) {
    state_->stage.write_guild_kind(row);
    state_->written_rows.guild_kinds.push_back(row);
}

std::span<const db::GuildKindRow> StageContext::guild_kinds() const noexcept {
    return state_->pipeline.rows().guild_kinds;
}

void StageContext::write_road(const db::RoadTableRow& row) {
    state_->stage.write_road(row);
    state_->written_rows.roads.push_back(row);
}

std::span<const db::RoadTableRow> StageContext::roads() const noexcept {
    return state_->pipeline.rows().roads;
}

void StageContext::write_derived_site(const db::DerivedSiteRow& row) {
    state_->stage.write_derived_site(row);
    state_->written_rows.derived_sites.push_back(row);
}

std::span<const db::DerivedSiteRow> StageContext::derived_sites() const noexcept {
    return state_->pipeline.rows().derived_sites;
}

void StageContext::write_site_layout(const db::SiteLayoutRow& row) {
    state_->stage.write_site_layout(row);
}

void StageContext::write_dungeon(const db::DungeonTableRow& row) {
    state_->stage.write_dungeon(row);
    state_->written_rows.dungeons.push_back(row);
}

std::span<const db::DungeonTableRow> StageContext::dungeons() const noexcept {
    return state_->pipeline.rows().dungeons;
}

void StageContext::write_event_site(const db::EventSiteTableRow& row) {
    state_->stage.write_event_site(row);
    state_->written_rows.event_sites.push_back(row);
}

void StageContext::write_land_mark(const db::LandMarkTableRow& row) {
    state_->stage.write_land_mark(row);
    state_->written_rows.land_marks.push_back(row);
}

std::span<const db::LandMarkTableRow> StageContext::land_marks() const noexcept {
    return state_->pipeline.rows().land_marks;
}

void StageContext::write_dungeon_prize(const db::DungeonPrizeRow& row) {
    state_->stage.write_dungeon_prize(row);
    state_->written_rows.dungeon_prizes.push_back(row);
}

std::span<const db::DungeonPrizeRow> StageContext::dungeon_prizes() const noexcept {
    return state_->pipeline.rows().dungeon_prizes;
}

void StageContext::write_spellbook(const db::SpellbookTableRow& row) {
    state_->stage.write_spellbook(row);
    state_->written_rows.spellbooks.push_back(row);
}

std::span<const db::SpellbookTableRow> StageContext::spellbooks() const noexcept {
    return state_->pipeline.rows().spellbooks;
}

void StageContext::write_quest_template(const db::QuestTemplateRow& row) {
    state_->stage.write_quest_template(row);
}

void StageContext::write_quest_template_param(const db::QuestTemplateParamRow& row) {
    state_->stage.write_quest_template_param(row);
}

void StageContext::write_chronicle(const db::ChronicleRow& row) {
    state_->stage.write_chronicle(row);
    state_->written_rows.chronicles.push_back(row);
}

void StageContext::write_quest_hook(const db::QuestHookRow& row) {
    state_->stage.write_quest_hook(row);
    state_->written_rows.quest_hooks.push_back(row);
}

void StageContext::write_quest_hook_param(const db::QuestHookParamRow& row) {
    state_->stage.write_quest_hook_param(row);
    state_->written_rows.quest_hook_params.push_back(row);
}

void StageContext::write_rock_district(const db::RockDistrictTableRow& row) {
    state_->stage.write_rock_district(row);
    state_->written_rows.rock_districts.push_back(row);
}

std::span<const db::RockDistrictTableRow> StageContext::rock_districts() const noexcept {
    return state_->pipeline.rows().rock_districts;
}

void StageContext::write_plan_kit(const db::PlanKitRow& row) {
    state_->stage.write_plan_kit(row);
    state_->written_rows.plan_kits.push_back(row);
}

void StageContext::write_site_plan(const db::SitePlanRow& row) {
    state_->stage.write_site_plan(row);
    state_->written_rows.site_plans.push_back(row);
}

std::span<const db::SitePlanRow> StageContext::site_plans() const noexcept {
    return state_->pipeline.rows().site_plans;
}

std::span<const db::PlanPartRow> StageContext::plan_parts() const noexcept {
    return state_->pipeline.rows().plan_parts;
}

std::span<const db::PlanKitRow> StageContext::plan_kits() const noexcept {
    return state_->pipeline.rows().plan_kits;
}

void StageContext::write_land_mood(const db::LandMoodTableRow& row) {
    state_->stage.write_land_mood(row);
    state_->written_rows.land_moods.push_back(row);
}

std::span<const db::LandMoodTableRow> StageContext::land_moods() const noexcept {
    return state_->pipeline.rows().land_moods;
}

void StageContext::write_creature_kind(const db::CreatureKindTableRow& row) {
    state_->stage.write_creature_kind(row);
    state_->written_rows.creature_kinds.push_back(row);
}

std::span<const db::CreatureKindTableRow> StageContext::creature_kinds() const noexcept {
    return state_->pipeline.rows().creature_kinds;
}

std::span<const db::CreaturePlaceTableRow> StageContext::creature_places() const noexcept {
    return state_->pipeline.rows().creature_places;
}

void StageContext::write_creature_rule(const db::CreatureRuleTableRow& row) {
    state_->stage.write_creature_rule(row);
}

void StageContext::write_creature_place(const db::CreaturePlaceTableRow& row) {
    state_->stage.write_creature_place(row);
    state_->written_rows.creature_places.push_back(row);
}

void StageContext::write_structure_kit(const db::StructureKitRow& row) {
    state_->stage.write_structure_kit(row);
}

void StageContext::write_structure_style(const db::StructureStyleRow& row) {
    state_->stage.write_structure_style(row);
}

void StageContext::write_structure_digger(const db::StructureDiggerRow& row) {
    state_->stage.write_structure_digger(row);
}

void StageContext::write_structure(const db::StructureTableRow& row) {
    state_->stage.write_structure(row);
    state_->written_rows.structures.push_back(row);
}

void StageContext::write_structure_site(const db::StructureSiteTableRow& row) {
    state_->stage.write_structure_site(row);
    state_->written_rows.structure_sites.push_back(row);
}

void StageContext::write_structure_level(const db::StructureLevelTableRow& row) {
    state_->stage.write_structure_level(row);
}

void StageContext::write_structure_room(const db::StructureRoomTableRow& row) {
    state_->stage.write_structure_room(row);
}

void StageContext::write_structure_link(const db::StructureLinkTableRow& row) {
    state_->stage.write_structure_link(row);
}

void StageContext::write_structure_item(const db::StructureItemTableRow& row) {
    state_->stage.write_structure_item(row);
}

void StageContext::write_sky_day(const db::SkyDayRow& row) {
    state_->stage.write_sky_day(row);
}

void StageContext::write_sky_tide(const db::SkyTideRow& row) {
    state_->stage.write_sky_tide(row);
}

void StageContext::write_sky_constellation(const db::SkyConstellationRow& row) {
    state_->stage.write_sky_constellation(row);
}

void StageContext::write_sky_star(const db::SkyStarRow& row) {
    state_->stage.write_sky_star(row);
}

void StageContext::write_sky_line(const db::SkyLineRow& row) {
    state_->stage.write_sky_line(row);
}

bool StageContext::stage_ran(std::string_view name) const noexcept {
    const std::vector<std::string>& run = state_->pipeline.rows().stages_run;
    return std::find(run.begin(), run.end(), name) != run.end();
}

void StageContext::write_plan_part(const db::PlanPartRow& row) {
    state_->stage.write_plan_part(row);
    state_->written_rows.plan_parts.push_back(row);
}

std::span<const db::RegionNameRow> StageContext::region_names() const noexcept {
    return state_->pipeline.rows().region_names;
}

std::span<const db::EventSiteTableRow> StageContext::event_sites() const noexcept {
    return state_->pipeline.rows().event_sites;
}

std::span<const db::StructureTableRow> StageContext::structures() const noexcept {
    return state_->pipeline.rows().structures;
}

std::span<const db::StructureSiteTableRow> StageContext::structure_sites() const noexcept {
    return state_->pipeline.rows().structure_sites;
}

std::span<const db::ChronicleRow> StageContext::chronicles() const noexcept {
    return state_->pipeline.rows().chronicles;
}

std::span<const db::QuestHookRow> StageContext::quest_hooks() const noexcept {
    return state_->pipeline.rows().quest_hooks;
}

std::span<const db::QuestHookParamRow> StageContext::quest_hook_params() const noexcept {
    return state_->pipeline.rows().quest_hook_params;
}

std::optional<std::string> StageContext::stage_meta(std::string_view key) const {
    return state_->pipeline.writer().stage_meta(key);
}

void StageContext::write_matter_kind(const db::MatterKindRow& row) {
    state_->stage.write_matter_kind(row);
}

void StageContext::write_matter(const db::MatterRow& row) {
    state_->stage.write_matter(row);
}

void StageContext::write_matter_place(const db::MatterPlaceRow& row) {
    state_->stage.write_matter_place(row);
}

void StageContext::write_matter_actor(const db::MatterActorRow& row) {
    state_->stage.write_matter_actor(row);
}

void StageContext::write_matter_event(const db::MatterEventRow& row) {
    state_->stage.write_matter_event(row);
}

void StageContext::write_matter_key(const db::MatterKeyRow& row) {
    state_->stage.write_matter_key(row);
}

void StageContext::write_matter_dungeon(const db::MatterDungeonRow& row) {
    state_->stage.write_matter_dungeon(row);
}

void StageContext::write_matter_hook(const db::MatterHookRow& row) {
    state_->stage.write_matter_hook(row);
}

void StageContext::write_matter_side(const db::MatterSideRow& row) {
    state_->stage.write_matter_side(row);
}

void StageContext::write_matter_ending(const db::MatterEndingRow& row) {
    state_->stage.write_matter_ending(row);
}

void StageContext::write_matter_link(const db::MatterLinkRow& row) {
    state_->stage.write_matter_link(row);
}

void StageContext::write_matter_rumour(const db::MatterRumourRow& row) {
    state_->stage.write_matter_rumour(row);
}

void StageContext::set_meta_integer(std::string_view key, std::int64_t value) {
    state_->pipeline.writer().set_stage_meta_integer(key, value);
}

void StageContext::set_meta_text(std::string_view key, std::string_view value) {
    state_->pipeline.writer().set_stage_meta_text(key, value);
}

// --- Pipeline ------------------------------------------------------------------------

namespace detail {

Pipeline::Pipeline(db::WorldWriter& writer, const data::ContentSet& content, std::int64_t map_size,
                   std::uint32_t threads, const history::HistoryParams& history)
    : writer_(writer), content_(content), map_size_(map_size), threads_(threads), history_(history) {
    if (threads < 1U || threads > MAX_THREADS) {
        fatal("generate_world: thread count outside [1, 256]");
    }
}

void Pipeline::run(const StageInfo& stage) {
    if (stage.run == nullptr) {
        fatal("generate_world: a stage has no entry point");
    }
    StageContext context(std::make_unique<StageContext::State>(
        StageContext::State{*this, writer_.begin_stage(stage.name), {}, {}, {}, {}}));
    stage.run(context);
    context.state_->stage.commit();
    for (StoredLayer& layer : context.state_->written) {
        layers_.push_back(std::move(layer));
    }
    context.state_->written.clear();
    for (db::PassRow& row : context.state_->written_passes) {
        passes_.push_back(std::move(row));
    }
    context.state_->written_passes.clear();
    for (db::RegionRow& row : context.state_->written_regions) {
        regions_.push_back(std::move(row));
    }
    context.state_->written_regions.clear();
    rows_.append(std::move(context.state_->written_rows));
    rows_.stages_run.emplace_back(stage.name);
}

void Pipeline::CommittedRows::append(CommittedRows&& more) {
    const auto move_all = [](auto& to, auto& from) {
        for (auto& row : from) {
            to.push_back(std::move(row));
        }
        from.clear();
    };
    move_all(biomes, more.biomes);
    move_all(region_borders, more.region_borders);
    move_all(region_biomes, more.region_biomes);
    move_all(races, more.races);
    move_all(race_biomes, more.race_biomes);
    move_all(cultures, more.cultures);
    move_all(gods, more.gods);
    move_all(ages, more.ages);
    move_all(events, more.events);
    move_all(event_participants, more.event_participants);
    move_all(event_values, more.event_values);
    move_all(settlements, more.settlements);
    move_all(relations, more.relations);
    move_all(sites, more.sites);
    move_all(region_control, more.region_control);
    move_all(event_causes, more.event_causes);
    move_all(figures, more.figures);
    move_all(monsters, more.monsters);
    move_all(monster_kinds, more.monster_kinds);
    move_all(artifact_holdings, more.artifact_holdings);
    move_all(books, more.books);
    move_all(factions, more.factions);
    move_all(roads, more.roads);
    move_all(artifacts, more.artifacts);
    move_all(settlement_census, more.settlement_census);
    move_all(derived_sites, more.derived_sites);
    move_all(beasts, more.beasts);
    move_all(beast_populations, more.beast_populations);
    move_all(civilizations, more.civilizations);
    move_all(guild_kinds, more.guild_kinds);
    move_all(artifact_kinds, more.artifact_kinds);
    move_all(dungeons, more.dungeons);
    move_all(dungeon_prizes, more.dungeon_prizes);
    move_all(spellbooks, more.spellbooks);
    move_all(settlement_races, more.settlement_races);
    move_all(race_relations, more.race_relations);
    move_all(rock_districts, more.rock_districts);
    move_all(land_marks, more.land_marks);
    move_all(site_plans, more.site_plans);
    move_all(plan_parts, more.plan_parts);
    move_all(plan_kits, more.plan_kits);
    move_all(land_moods, more.land_moods);
    move_all(creature_kinds, more.creature_kinds);
    move_all(creature_places, more.creature_places);
    move_all(region_names, more.region_names);
    move_all(event_sites, more.event_sites);
    move_all(structures, more.structures);
    move_all(structure_sites, more.structure_sites);
    move_all(chronicles, more.chronicles);
    move_all(quest_hooks, more.quest_hooks);
    move_all(quest_hook_params, more.quest_hook_params);
}

}  // namespace detail

// --- Stage catalogue and limit (P1-00 3, 10.1) ------------------------------------------

std::span<const StageInfo> implemented_stages() noexcept {
    // Each stage is added here as it is implemented, in the order of
    // STAGE_NAMES (P1-00 3, P3-00 5).
    static constexpr std::array<StageInfo, 20> STAGES = {
        StageInfo{ELEVATION_STAGE, &run_elevation},    // P1-01
        StageInfo{HYDROLOGY_STAGE, &run_hydrology},    // P1-02
        StageInfo{CLIMATE_STAGE, &run_climate},        // P1-03
        StageInfo{BIOMES_STAGE, &run_biomes},          // P1-04
        StageInfo{RESOURCES_STAGE, &run_resources},    // P1-05
        StageInfo{REGIONS_STAGE, &run_regions},        // P1-06
        StageInfo{CHRONOLOGY_STAGE, &run_chronology},  // P3-03
        StageInfo{HISTORY_STAGE, &run_history},        // P3-04
        StageInfo{ROUTES_STAGE, &run_routes},          // P6-03
        StageInfo{SITES_STAGE, &run_sites},            // P6-04
        StageInfo{MARKS_STAGE, &run_marks},            // P6-05
        StageInfo{SPELLBOOKS_STAGE, &run_spellbooks},  // P6-06
        StageInfo{ROCK_STAGE, &run_rock},              // P6-07a
        StageInfo{PLANS_STAGE, &run_plans},            // P6-08
        StageInfo{MOODS_STAGE, &run_moods},            // P6-08a
        StageInfo{CREATURES_STAGE, &run_creatures},    // P6-08a
        StageInfo{STRUCTURES_STAGE, &run_structures},  // P6-09: after creatures, before sky
        StageInfo{SKY_STAGE, &run_sky},                // P6-08d: after creatures, before hooks
        StageInfo{HOOKS_STAGE, &run_hooks},            // P6-07; [r2] P6-08a 12a.1: after sky
        StageInfo{MATTER_STAGE, &run_matter},          // P6-09b 3: last, after hooks
    };
    return STAGES;
}

StageLimitError check_stage_limit(std::string_view until) noexcept {
    if (until == UNTIL_NONE) {
        return StageLimitError::none;
    }
    for (const StageInfo& s : implemented_stages()) {
        if (s.name == until) {
            return StageLimitError::none;
        }
    }
    for (const std::string_view name : STAGE_NAMES) {
        if (name == until) {
            return StageLimitError::not_implemented;
        }
    }
    return StageLimitError::unknown;
}

std::vector<StageInfo> stages_until(const std::optional<std::string>& until) {
    const std::span<const StageInfo> all = implemented_stages();
    std::vector<StageInfo> out;
    if (!until) {
        out.assign(all.begin(), all.end());
        return out;
    }
    if (check_stage_limit(*until) != StageLimitError::none) {
        fatal("stages_until: not 'none' or an implemented stage name");
    }
    if (*until == UNTIL_NONE) {
        return out;
    }
    for (const StageInfo& s : all) {
        out.push_back(s);
        if (s.name == *until) {
            break;
        }
    }
    return out;
}

}  // namespace worldgen::stages
