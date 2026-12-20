// P6-08a 14: the inputs of the stages moods and creatures from a loaded world.

#include "inspect/derived_world.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace worldgen::inspect::detail {

namespace {

template <class T>
std::optional<db::Error> layer_into(const db::WorldReader& world, std::string_view name, std::vector<T>& out) {
    db::Result<std::vector<std::int64_t>> v = read_layer_values(world, name);
    if (!v.ok()) {
        return v.error();
    }
    out.clear();
    out.reserve(v.value().size());
    for (const std::int64_t x : v.value()) {
        if (x < static_cast<std::int64_t>(std::numeric_limits<T>::min()) ||
            x > static_cast<std::int64_t>(std::numeric_limits<T>::max())) {
            return db::Error{db::ErrorCode::corrupt_layer, "layer " + std::string(name) + " has a value out of range"};
        }
        out.push_back(static_cast<T>(x));
    }
    return std::nullopt;
}

template <class T>
std::optional<db::Error> rows_into(db::Result<std::vector<T>> r, std::vector<T>& out) {
    if (!r.ok()) {
        return r.error();
    }
    out = std::move(r).value();
    return std::nullopt;
}

}  // namespace

std::optional<db::Error> load_derived_world(const db::WorldReader& world, const history::LoadedHistory& history,
                                            bool with_creatures, DerivedWorld& out) {
    out.seed = world.seed();
    out.n = static_cast<std::int32_t>(world.map_size());
    const auto meta = [&world](const std::string& key) { return world.meta(key); };
    if (auto e = layer_into(world, "region", out.region)) return e;
    if (auto e = layer_into(world, "region", out.region64)) return e;
    if (auto e = layer_into(world, "biome", out.biome)) return e;
    if (auto e = layer_into(world, "water", out.water)) return e;
    if (auto e = layer_into(world, "timber", out.timber)) return e;
    if (auto e = layer_into(world, "elevation", out.elevation)) return e;
    if (auto e = rows_into(db::read_region_rows(world), out.regions)) return e;
    if (auto e = rows_into(db::read_biome_rows(world), out.biomes)) return e;
    if (auto e = rows_into(db::read_derived_site_rows(world), out.derived)) return e;
    if (auto e = rows_into(db::read_dungeon_rows(world), out.dungeons)) return e;
    if (auto e = rows_into(db::read_dungeon_prize_rows(world), out.prizes)) return e;
    out.woodland = derive::mood_woodland_table(out.biomes);
    // The land marks with their sources, recomputed as the stage moods does.
    const derive::MarksMetaResult mt = derive::marks_tuning_from_meta(meta);
    if (mt.bad_key) {
        return db::Error{db::ErrorCode::meta_value_invalid,
                         "world file has no valid meta key '" + *mt.bad_key + "' (stage marks)"};
    }
    for (const db::DerivedSiteRow& d : out.derived) {
        if (d.kind == 11) {
            out.fields.push_back(derive::BattlefieldCell{d.origin_event, d.x, d.y});
        }
    }
    std::stable_sort(out.fields.begin(), out.fields.end(),
                     [](const derive::BattlefieldCell& a, const derive::BattlefieldCell& b) { return a.battle < b.battle; });
    out.hrows = derive::marks_history_rows(history);
    out.marks_input = derive::marks_input_of(history, out.hrows, out.n);
    out.marks_input.region_layer = out.region64;
    out.marks_input.regions = out.regions;
    out.marks_input.battlefields = out.fields;
    try {
        out.marks = derive::derive_marks(out.marks_input, mt.tuning);
    } catch (const FatalError& e) {
        return db::Error{db::ErrorCode::corrupt_layer, std::string("land_mood: ") + e.what()};
    }
    if (!with_creatures) {
        return std::nullopt;
    }
    if (auto e = layer_into(world, "river", out.river)) return e;
    if (auto e = layer_into(world, "lake", out.lake)) return e;
    if (auto e = layer_into(world, "rock_district", out.district)) return e;
    if (auto e = rows_into(db::read_site_plan_rows(world), out.plans)) return e;
    if (auto e = rows_into(db::read_rock_district_rows(world), out.districts)) return e;
    if (auto e = rows_into(db::read_land_mood_rows(world), out.moods)) return e;
    const derive::RockMeta rm = derive::rock_tuning_from_meta(meta);
    if (rm.bad_key) {
        return db::Error{db::ErrorCode::meta_value_invalid,
                         "world file has no valid meta key '" + *rm.bad_key + "' (stage rock)"};
    }
    out.rock_cells = derive::rock_cells_mask(out.elevation, out.water, out.n, rm.tuning);
    std::vector<db::RoadTableRow> roads;
    if (auto e = rows_into(db::read_road_rows(world), roads)) return e;
    for (const db::RoadTableRow& r : roads) {
        db::Result<std::vector<std::int32_t>> cells = derive::decode_points(r.points, out.n);
        if (!cells.ok()) {
            return cells.error();
        }
        out.roads.push_back(derive::CreatureRoad{r.id, r.kind, r.trace, r.ending_event, r.ended_year,
                                                 std::move(cells).value()});
    }
    return std::nullopt;
}

derive::MoodsInput moods_input_of(const DerivedWorld& w, const history::LoadedHistory& history) {
    derive::MoodsInput in;
    in.seed = w.seed;
    in.n = w.n;
    in.end_year = history.tables.end_year;
    in.region_layer = w.region;
    in.biome_layer = w.biome;
    in.water = w.water;
    in.timber = w.timber;
    in.elevation = w.elevation;
    in.regions = w.regions;
    in.biomes = w.biomes;
    in.history = &w.marks_input;
    in.marks = w.marks;
    in.civilizations = history.tables.civilizations;
    in.races = history.tables.races;
    in.region_control = history.tables.region_control;
    in.factions = history.tables.factions;
    in.dungeons = w.dungeons;
    in.prizes = w.prizes;
    in.derived_sites = w.derived;
    return in;
}

derive::CreaturesInput creatures_input_of(const DerivedWorld& w, const history::LoadedHistory& history,
                                          std::span<const db::CreatureKindTableRow> kinds,
                                          std::span<const db::CreatureRuleTableRow> rules) {
    derive::CreaturesInput in;
    in.seed = w.seed;
    in.n = w.n;
    in.end_year = history.tables.end_year;
    in.region_layer = w.region;
    in.biome_layer = w.biome;
    in.water = w.water;
    in.river = w.river;
    in.lake = w.lake;
    in.elevation = w.elevation;
    in.timber = w.timber;
    in.rock_cells = w.rock_cells;
    in.rock_district = w.district;
    in.districts = w.districts;
    in.regions = w.regions;
    in.biomes = w.biomes;
    in.woodland = w.woodland;
    in.history = &w.marks_input;
    in.factions = history.tables.factions;
    in.artifact_kinds = history.tables.artifact_kinds;
    in.dungeons = w.dungeons;
    in.prizes = w.prizes;
    in.derived_sites = w.derived;
    in.plans = w.plans;
    in.roads = w.roads;
    in.moods = w.moods;
    in.kinds = kinds;
    in.rules = rules;
    return in;
}

}  // namespace worldgen::inspect::detail
