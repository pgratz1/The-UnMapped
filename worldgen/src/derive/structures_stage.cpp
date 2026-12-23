// P6-09 3: the stage entry. Fills StructureInputs from the run, derives and
// writes the rows in key order.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "moods_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/derive/structures.hpp"
#include "worldgen/stages/sites.hpp"
#include "worldgen/stages/structures.hpp"

namespace worldgen::stages {

namespace {

constexpr std::array<std::string_view, 9> PREREQUISITES = {"history", "routes", "sites",  "marks",    "spellbooks",
                                                           "rock",    "plans",  "moods",  "creatures"};

// The chronicles as `hooks` will write them (P6-07 4): the stage `hooks` runs
// after this one, so they are derived here from the same inputs and tuning.
std::vector<db::ChronicleRow> chronicles_of(StageContext& context,
                                            const std::vector<std::pair<std::int64_t, std::int64_t>>& resting) {
    derive::HooksInput in;
    in.end_year = context.history_params().span;
    in.regions = context.regions();
    in.races = context.races();
    in.gods = context.gods();
    in.civilizations = context.civilizations();
    in.settlements = context.settlements();
    in.figures = context.figures();
    in.books = context.books();
    in.factions = context.factions();
    in.guild_kinds = context.guild_kinds();
    in.monsters = context.monsters();
    in.monster_kinds = context.monster_kinds();
    in.artifacts = context.artifacts();
    in.artifact_kinds = context.artifact_kinds();
    in.artifact_holdings = context.artifact_holdings();
    in.sites = context.sites();
    in.derived_sites = context.derived_sites();
    in.events = context.events();
    in.event_participants = context.event_participants();
    in.event_values = context.event_values();
    in.event_causes = context.event_causes();
    in.relations = context.relations();
    in.region_control = context.region_controls();
    in.roads = context.roads();
    in.dungeons = context.dungeons();
    in.dungeon_prizes = context.dungeon_prizes();
    in.spellbooks = context.spellbooks();
    in.resting = resting;
    in.creature_kinds = context.creature_kinds();
    in.creature_places = context.creature_places();
    return derive::derive_chronicles(in, derive::hooks_tuning_from(context.content())).rows;
}

}  // namespace

void run_structures(StageContext& context) {
    for (const std::string_view s : PREREQUISITES) {
        if (!context.stage_ran(s)) {
            throw FatalError("structures: input precondition: stage " + std::string(s) + " did not run in this run");
        }
    }
    using derive::moods_detail::layer_as;
    const std::int64_t n = static_cast<std::int64_t>(context.map_size());
    const std::vector<std::int16_t> elevation =
        layer_as<std::int16_t>(context.layer("elevation"), "elevation", "structures");
    const std::vector<std::uint8_t> water = layer_as<std::uint8_t>(context.layer("water"), "water", "structures");
    const std::vector<std::uint8_t> river = layer_as<std::uint8_t>(context.layer("river"), "river", "structures");
    const std::vector<std::uint8_t> flow_dir =
        layer_as<std::uint8_t>(context.layer("flow_dir"), "flow_dir", "structures");
    const std::vector<std::uint8_t> ore = layer_as<std::uint8_t>(context.layer("ore"), "ore", "structures");
    const std::vector<std::uint16_t> district =
        layer_as<std::uint16_t>(context.layer("rock_district"), "rock_district", "structures");
    const derive::PlansTuning plans = derive::plans_tuning_from(context.content());
    const derive::SitesInput sin = sites_input_from(context);

    derive::StructureInputs in;
    in.seed = context.seed();
    in.n = n;
    in.end_year = context.history_params().span;
    in.ground.n = n;
    in.ground.elevation = elevation;
    in.ground.water = water;
    in.ground.river = river;
    in.ground.flow_dir = flow_dir;
    in.ground.river_hw = plans.river_hw;
    in.ore = ore;
    in.rock_layer = district;
    for (const db::RockDistrictTableRow& r : context.rock_districts()) {
        in.rock_type.push_back(r.rock_type);
    }
    in.decay_years = plans.decay_years;
    in.tuning = derive::structures_tuning_from(context.content());
    in.kits = derive::structure_kits_from(context.content());
    if (in.kits.size() != 13U) {
        throw FatalError("structures: input precondition: the content lacks a structure kit");
    }
    in.styles = derive::structure_styles_from(context.content(), context.races());
    in.diggers = derive::structure_digger_rows(context.content(), context.monster_kinds(), context.beasts(),
                                               context.creature_kinds());
    in.races = context.races();
    in.civilizations = context.civilizations();
    in.settlements = context.settlements();
    in.census = context.settlement_census();
    in.figures = context.figures();
    in.monsters = context.monsters();
    in.sites = context.sites();
    in.derived_sites = context.derived_sites();
    in.dungeons = context.dungeons();
    in.prizes = context.dungeon_prizes();
    in.spellbooks = context.spellbooks();
    in.creature_places = context.creature_places();
    in.events = context.events();
    in.event_participants = context.event_participants();
    in.event_values = context.event_values();
    in.site_plans = context.site_plans();
    in.plan_parts = context.plan_parts();
    in.plan_kits = context.plan_kits();
    in.roads = derive::plan_roads_from(context.roads(), n, water);
    in.resting = derive::resting_places(sin, context.derived_sites());
    in.derived_keys = derive::derived_site_keys(sin, context.derived_sites());
    const std::vector<db::ChronicleRow> chronicles = chronicles_of(context, in.resting);
    in.chronicles = chronicles;

    const derive::StructuresOutput out = derive::derive_structures(in);

    for (const db::StructureKitRow& r : derive::structure_kit_rows(in.kits)) {
        context.write_structure_kit(r);
    }
    for (const db::StructureStyleRow& r : derive::structure_style_rows(in.styles)) {
        context.write_structure_style(r);
    }
    for (const db::StructureDiggerRow& r : in.diggers) {
        context.write_structure_digger(r);
    }
    for (const derive::StructureResult& s : out.structures) {
        context.write_structure(s.row);
    }
    for (const db::StructureSiteTableRow& r : out.sites) {
        context.write_structure_site(r);
    }
    for (const derive::StructureResult& s : out.structures) {
        for (const db::StructureLevelTableRow& r : s.levels) {
            context.write_structure_level(r);
        }
    }
    for (const derive::StructureResult& s : out.structures) {
        for (const db::StructureRoomTableRow& r : s.rooms) {
            context.write_structure_room(r);
        }
    }
    for (const derive::StructureResult& s : out.structures) {
        for (const db::StructureLinkTableRow& r : s.links) {
            context.write_structure_link(r);
        }
    }
    for (const derive::StructureResult& s : out.structures) {
        for (const db::StructureItemTableRow& r : s.items) {
            context.write_structure_item(r);
        }
    }
    for (std::size_t k = 0; k < derive::STRUCTURES_FIELD_COUNT; ++k) {
        context.set_meta_integer(derive::structures_meta_key(k), derive::structures_field(in.tuning, k));
    }
    for (std::size_t k = 0; k < derive::STRUCTURES_COUNTER_COUNT; ++k) {
        context.set_meta_integer("structures." + std::string(derive::structures_counter_keys()[k]),
                                 derive::structures_counter(out.counters, k));
    }
}

}  // namespace worldgen::stages
