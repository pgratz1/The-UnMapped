#pragma once

// Private: runs stages in their transactions and keeps the layers they
// committed (P1-00 3, 5.1; P0-02 6 step 3).

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/writer.hpp"
#include "worldgen/history/params.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages::detail {

// One committed layer: its name and the grid as written.
struct StoredLayer {
    std::string name;
    db::LayerGrid grid;
};

class Pipeline {
public:
    // The writer must have its seed and param.map_size set; content, the
    // writer and the pipeline must outlive every run().
    // history is the world's HistoryParams (StageContext::history_params);
    // it must outlive every run().
    Pipeline(db::WorldWriter& writer, const data::ContentSet& content, std::int64_t map_size, std::uint32_t threads,
             const history::HistoryParams& history);

    // Runs one stage (P0-02 6 step 3): begin_stage(stage.name), the entry
    // point with a fresh StageContext, commit. If the entry point throws,
    // the transaction is rolled back (the StageWriter is destroyed) and the
    // exception propagates.
    void run(const StageInfo& stage);

    [[nodiscard]] const std::vector<StoredLayer>& layers() const noexcept { return layers_; }
    // The committed rows of table pass, in id order.
    [[nodiscard]] const std::vector<db::PassRow>& passes() const noexcept { return passes_; }
    // The committed rows of table region, in id order.
    [[nodiscard]] const std::vector<db::RegionRow>& regions() const noexcept { return regions_; }
    // The committed rows of the region and chronology tables (P3-04 3.3),
    // in key order.
    struct CommittedRows {
        std::vector<db::BiomeRow> biomes;  // P3-05 3.2
        std::vector<db::RegionBorderRow> region_borders;
        std::vector<db::RegionBiomeRow> region_biomes;
        std::vector<db::RaceRow> races;
        std::vector<db::RaceBiomeRow> race_biomes;
        std::vector<db::CultureRow> cultures;
        std::vector<db::GodRow> gods;
        std::vector<db::AgeRow> ages;
        // P6-03 3: the history rows the derivation stage routes reads, as
        // written (key order).
        std::vector<db::EventRow> events;
        std::vector<db::EventParticipantRow> event_participants;
        std::vector<db::EventValueRow> event_values;
        std::vector<db::SettlementRow> settlements;
        std::vector<db::RelationRow> relations;
        std::vector<db::SiteRow> sites;
        std::vector<db::RegionControlRow> region_control;  // P6-03 L-N7
        // P6-04 2 (reading S-R9): the further history rows and the road rows
        // the derivation stage sites reads, as written (key order).
        std::vector<db::EventCauseRow> event_causes;
        std::vector<db::FigureRow> figures;
        std::vector<db::MonsterRow> monsters;
        std::vector<db::MonsterKindRow> monster_kinds;
        std::vector<db::ArtifactHoldingRow> artifact_holdings;
        std::vector<db::BookRow> books;
        std::vector<db::FactionRow> factions;
        std::vector<db::RoadTableRow> roads;
        // P6-04 r3 (8.2a): the artifact rows (evil artifacts).
        std::vector<db::ArtifactRow> artifacts;
        // P6-05 2: the census rows (a settlement's peak) and the derived
        // sites (the battlefields) the derivation stage marks reads.
        std::vector<db::SettlementCensusRow> settlement_census;
        std::vector<db::DerivedSiteRow> derived_sites;
        // P6-04a 6: the beasts and their populations (the den tenants).
        std::vector<db::BeastRow> beasts;
        std::vector<db::BeastPopulationRow> beast_populations;
        // P6-06 3: the civilizations (capital, ended_year) and the guild
        // kinds (college, coven) the derivation stage spellbooks reads.
        std::vector<db::CivilizationRow> civilizations;
        std::vector<db::GuildKindRow> guild_kinds;
        // P6-07 3: the artifact kinds (class), the dungeon records and prizes
        // and the copies of books the derivation stage hooks reads.
        std::vector<db::ArtifactKindRow> artifact_kinds;
        std::vector<db::DungeonTableRow> dungeons;
        std::vector<db::DungeonPrizeRow> dungeon_prizes;
        std::vector<db::SpellbookTableRow> spellbooks;
        // P6-08 2: the residents' shares and the rock districts the stage
        // plans reads.
        std::vector<db::SettlementRaceRow> settlement_races;
        std::vector<db::RaceRelationRow> race_relations;  // P6-09e 2: the stage matter reads them
        std::vector<db::RockDistrictTableRow> rock_districts;
        // P6-08a 2: the land marks, the settlement plans and the land moods
        // the derivation stages moods and creatures read; the names of the
        // stages committed in this run (P6-08a 3).
        std::vector<db::LandMarkTableRow> land_marks;
        std::vector<db::SitePlanRow> site_plans;
        std::vector<db::PlanPartRow> plan_parts;  // P6-09 2
        std::vector<db::PlanKitRow> plan_kits;
        std::vector<db::LandMoodTableRow> land_moods;
        // [r2] 12a.1: the creature kinds and places hooks (now last) reads.
        std::vector<db::CreatureKindTableRow> creature_kinds;
        std::vector<db::CreaturePlaceTableRow> creature_places;
        // P6-09b 2: the further rows the derivation stage matter (last) reads.
        std::vector<db::RegionNameRow> region_names;
        std::vector<db::EventSiteTableRow> event_sites;
        std::vector<db::StructureTableRow> structures;
        std::vector<db::StructureSiteTableRow> structure_sites;
        std::vector<db::ChronicleRow> chronicles;
        std::vector<db::QuestHookRow> quest_hooks;
        std::vector<db::QuestHookParamRow> quest_hook_params;
        std::vector<std::string> stages_run;

        // Appends every row of `more` (a stage's rows, in writing order).
        void append(CommittedRows&& more);
    };
    [[nodiscard]] const CommittedRows& rows() const noexcept { return rows_; }
    [[nodiscard]] const history::HistoryParams& history_params() const noexcept { return history_; }
    [[nodiscard]] db::WorldWriter& writer() noexcept { return writer_; }
    [[nodiscard]] const data::ContentSet& content() const noexcept { return content_; }
    [[nodiscard]] std::int64_t map_size() const noexcept { return map_size_; }
    [[nodiscard]] std::uint32_t threads() const noexcept { return threads_; }

private:
    db::WorldWriter& writer_;
    const data::ContentSet& content_;
    std::int64_t map_size_;
    std::uint32_t threads_;
    const history::HistoryParams& history_;
    std::vector<StoredLayer> layers_;  // committed layers, in id order
    std::vector<db::PassRow> passes_;  // committed rows of table pass, in id order
    std::vector<db::RegionRow> regions_;  // committed rows of table region, in id order
    CommittedRows rows_;                  // committed rows of the tables history reads
};

}  // namespace worldgen::stages::detail
