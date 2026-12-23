// P6-09 18: StructureIndex, the reader of the nine structure tables, and the
// words of their codes.

#include "worldgen/inspect/structure_index.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "derive/structures_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/sites.hpp"

namespace worldgen::inspect {

namespace {

template <class T>
std::optional<db::Error> take(db::Result<std::vector<T>> r, std::vector<T>& out) {
    if (!r.ok()) {
        return r.error();
    }
    out = std::move(r).value();
    return std::nullopt;
}

template <class T>
std::optional<db::Error> layer(const db::WorldReader& world, const char* name, std::vector<T>& out) {
    db::Result<std::vector<std::int64_t>> values = read_layer_values(world, name);
    if (!values.ok()) {
        return values.error();
    }
    out.reserve(values.value().size());
    for (const std::int64_t v : values.value()) {
        out.push_back(static_cast<T>(v));
    }
    return std::nullopt;
}

// Everything the checks read, owned here; `in` holds spans into it.
struct Holder {
    Holder() = default;
    Holder(const Holder&) = delete;
    Holder& operator=(const Holder&) = delete;

    std::vector<db::StructureKitRow> kits;
    std::vector<db::StructureStyleRow> styles;
    std::vector<db::StructureDiggerRow> diggers;
    std::vector<db::StructureTableRow> structures;
    std::vector<db::StructureSiteTableRow> sites;
    std::vector<db::StructureLevelTableRow> levels;
    std::vector<db::StructureRoomTableRow> rooms;
    std::vector<db::StructureLinkTableRow> links;
    std::vector<db::StructureItemTableRow> items;

    std::vector<db::DerivedSiteRow> derived;
    std::vector<db::DungeonTableRow> dungeons;
    std::vector<db::DungeonPrizeRow> prizes;
    std::vector<db::SpellbookTableRow> spellbooks;
    std::vector<db::ChronicleRow> chronicles;
    std::vector<db::CreatureKindTableRow> creature_kinds;
    std::vector<db::CreaturePlaceTableRow> creature_places;
    std::vector<db::SitePlanRow> site_plans;
    std::vector<db::PlanPartRow> plan_parts;
    std::vector<db::PlanKitRow> plan_kits;
    std::vector<db::RoadTableRow> roads;
    std::vector<db::RegionRow> regions;
    std::vector<db::RockDistrictTableRow> districts;
    derive::SitesHistoryRows hrows;
    std::vector<std::int16_t> elevation;
    std::vector<std::uint8_t> water, river, flow_dir, ore;
    std::vector<std::uint16_t> rock_layer;
    derive::StructureInputs in;
    derive::StructureCheckWorld check;
};

bool ran(const db::WorldReader& world, std::string_view stage) {
    const std::vector<std::string> stages = world.stages();
    return std::find(stages.begin(), stages.end(), stage) != stages.end();
}

std::optional<db::Error> read_tables(const db::WorldReader& world, Holder& h) {
    if (auto e = take(db::read_structure_kit_rows(world), h.kits)) return e;
    if (auto e = take(db::read_structure_style_rows(world), h.styles)) return e;
    if (auto e = take(db::read_structure_digger_rows(world), h.diggers)) return e;
    if (auto e = take(db::read_structure_rows(world), h.structures)) return e;
    if (auto e = take(db::read_structure_site_rows(world), h.sites)) return e;
    if (auto e = take(db::read_structure_level_rows(world), h.levels)) return e;
    if (auto e = take(db::read_structure_room_rows(world), h.rooms)) return e;
    if (auto e = take(db::read_structure_link_rows(world), h.links)) return e;
    if (auto e = take(db::read_structure_item_rows(world), h.items)) return e;
    return std::nullopt;
}

// The chronicles: the table when `hooks` ran; otherwise as the stage derived
// them, with the shipped hooks tuning (the stage `hooks` runs after
// `structures`, so a world generated up to `structures` has no rows yet).
std::optional<db::Error> read_chronicles(const db::WorldReader& world, const history::LoadedHistory& hist,
                                         Holder& h) {
    if (ran(world, "hooks")) {
        return take(db::read_chronicle_rows(world), h.chronicles);
    }
    const history::HistoryTables& t = hist.tables;
    derive::HooksInput in;
    in.end_year = t.end_year;
    in.regions = h.regions;
    in.races = t.races;
    in.gods = t.gods;
    in.civilizations = t.civilizations;
    in.settlements = t.settlements;
    in.figures = t.figures;
    in.books = t.books;
    in.factions = t.factions;
    in.guild_kinds = t.guild_kinds;
    in.monsters = t.monsters;
    in.monster_kinds = t.monster_kinds;
    in.artifacts = t.artifacts;
    in.artifact_kinds = t.artifact_kinds;
    in.artifact_holdings = t.artifact_holdings;
    in.sites = t.sites;
    in.derived_sites = h.derived;
    in.events = h.hrows.events;
    in.event_participants = h.hrows.event_participants;
    in.event_values = h.hrows.event_values;
    in.event_causes = h.hrows.event_causes;
    in.relations = t.relations;
    in.region_control = t.region_control;
    in.roads = h.roads;
    in.dungeons = h.dungeons;
    in.dungeon_prizes = h.prizes;
    in.spellbooks = h.spellbooks;
    in.resting = h.in.resting;
    in.creature_kinds = h.creature_kinds;
    in.creature_places = h.creature_places;
    h.chronicles = derive::derive_chronicles(in, derive::HooksTuning{}).rows;
    return std::nullopt;
}

std::optional<db::Error> fill(const db::WorldReader& world, const history::LoadedHistory& hist, bool layers,
                              Holder& h) {
    if (auto e = take(db::read_derived_site_rows(world), h.derived)) return e;
    if (auto e = take(db::read_dungeon_rows(world), h.dungeons)) return e;
    if (auto e = take(db::read_dungeon_prize_rows(world), h.prizes)) return e;
    if (auto e = take(db::read_spellbook_rows(world), h.spellbooks)) return e;
    if (auto e = take(db::read_creature_kind_rows(world), h.creature_kinds)) return e;
    if (auto e = take(db::read_creature_place_rows(world), h.creature_places)) return e;
    if (auto e = take(db::read_site_plan_rows(world), h.site_plans)) return e;
    if (auto e = take(db::read_plan_part_rows(world), h.plan_parts)) return e;
    if (auto e = take(db::read_plan_kit_rows(world), h.plan_kits)) return e;
    if (auto e = take(db::read_road_rows(world), h.roads)) return e;
    if (auto e = take(db::read_region_rows(world), h.regions)) return e;
    if (auto e = take(db::read_rock_district_rows(world), h.districts)) return e;
    const history::HistoryTables& t = hist.tables;
    const auto meta = [&world](const std::string& key) { return world.meta(key); };
    derive::StructureInputs& in = h.in;
    const auto n = static_cast<std::int32_t>(world.map_size());
    in.seed = world.seed();
    in.n = n;
    in.end_year = t.end_year;
    const derive::StructuresMeta sm = derive::structures_tuning_from_meta(meta);
    if (sm.bad_key) {
        return db::Error{db::ErrorCode::meta_value_invalid,
                         "world file has no valid meta key '" + *sm.bad_key + "' (stage structures)"};
    }
    // P6-09 19 ST0 (integration ruling L-19): a key that is present and canonical
    // but outside its range is `structure: meta differs`, given by
    // structure_tables_problem in its place among the ST0 checks.
    h.check.meta_ok = !sm.out_of_range;
    h.check.counters = sm.counters;
    if (h.check.meta_ok) {
        in.tuning = sm.tuning;
    }
    const derive::PlansMeta pm = derive::plans_tuning_from_meta(meta);
    if (pm.bad_key) {
        return db::Error{db::ErrorCode::meta_value_invalid,
                         "world file has no valid meta key '" + *pm.bad_key + "' (stage plans)"};
    }
    in.decay_years = pm.tuning.decay_years;
    if (layers) {
        if (auto e = layer(world, "elevation", h.elevation)) return e;
        if (auto e = layer(world, "water", h.water)) return e;
        if (auto e = layer(world, "river", h.river)) return e;
        if (auto e = layer(world, "flow_dir", h.flow_dir)) return e;
        if (auto e = layer(world, "ore", h.ore)) return e;
        if (auto e = layer(world, "rock_district", h.rock_layer)) return e;
        in.ground.n = n;
        in.ground.elevation = h.elevation;
        in.ground.water = h.water;
        in.ground.river = h.river;
        in.ground.flow_dir = h.flow_dir;
        in.ground.river_hw = pm.tuning.river_hw;
        in.ore = h.ore;
        in.rock_layer = h.rock_layer;
        try {
            in.roads = derive::plan_roads_from(h.roads, n, h.water);
        } catch (const FatalError& f) {
            return db::Error{db::ErrorCode::corrupt_layer, std::string("structure: ") + f.what()};
        }
    } else {  // the checks of load read the road ids only
        for (const db::RoadTableRow& r : h.roads) {
            derive::PlanRoad road;
            road.id = r.id;
            road.kind = static_cast<int>(r.kind);
            in.roads.push_back(std::move(road));
        }
    }
    for (const db::RockDistrictTableRow& r : h.districts) {
        in.rock_type.push_back(r.rock_type);
    }
    if (std::optional<std::vector<derive::StructureKit>> k = derive::structure_kits_from_rows(h.kits)) {
        in.kits = std::move(*k);
    }
    if (std::optional<std::vector<derive::StructureStyle>> s = derive::structure_styles_from_rows(h.styles, t.races)) {
        in.styles = std::move(*s);
    }
    in.diggers = h.diggers;
    in.races = t.races;
    in.civilizations = t.civilizations;
    in.settlements = t.settlements;
    in.census = t.census;
    in.figures = t.figures;
    in.monsters = t.monsters;
    in.sites = t.sites;
    in.derived_sites = h.derived;
    in.dungeons = h.dungeons;
    in.prizes = h.prizes;
    in.spellbooks = h.spellbooks;
    in.creature_places = h.creature_places;
    h.hrows = derive::sites_history_rows(hist);
    in.events = h.hrows.events;
    in.event_participants = h.hrows.event_participants;
    in.event_values = h.hrows.event_values;
    in.site_plans = h.site_plans;
    in.plan_parts = h.plan_parts;
    in.plan_kits = h.plan_kits;
    {
        const derive::SitesInput sin = derive::sites_input_of(hist, h.hrows, in.seed, n);
        in.resting = derive::resting_places(sin, h.derived);
        in.derived_keys = derive::derived_site_keys(sin, h.derived);
    }
    if (auto e = read_chronicles(world, hist, h)) return e;
    in.chronicles = h.chronicles;
    h.check.inputs = &h.in;
    h.check.monster_kinds = t.monster_kinds;
    h.check.beasts = t.beasts;
    h.check.creature_kinds = h.creature_kinds;
    return std::nullopt;
}

template <class To, class From>
To narrow(From v) {
    return static_cast<To>(v);
}

std::vector<PlanPoint> points_of(const std::vector<std::uint8_t>& blob) {
    std::vector<PlanPoint> out;
    if (const std::optional<std::vector<derive::PlanVec>> p = derive::decode_plan_points(blob)) {
        for (const derive::PlanVec& v : *p) {
            out.push_back(PlanPoint{narrow<std::int32_t>(v.x), narrow<std::int32_t>(v.y)});
        }
    }
    return out;
}

template <std::size_t N>
std::string_view word(const std::array<std::string_view, N>& words, int code, int first) noexcept {
    const int i = code - first;
    return i >= 0 && static_cast<std::size_t>(i) < N ? words[static_cast<std::size_t>(i)] : std::string_view{};
}

}  // namespace

db::Result<StructureIndex> StructureIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                                const SiteIndex* /*sites*/, const PlanIndex* /*plans*/) {
    return load_checked(world, history, false);
}

db::Status StructureIndex::verify(const db::WorldReader& world, const history::LoadedHistory* history) {
    db::Result<StructureIndex> again = load_checked(world, history, true);
    if (!again.ok()) {
        return again.error();
    }
    return db::Ok{};
}

db::Result<StructureIndex> StructureIndex::load_checked(const db::WorldReader& world,
                                                        const history::LoadedHistory* history, bool recompute) {
    try {
        Holder h;
        if (auto e = read_tables(world, h)) {
            return *e;
        }
        h.check.ran = ran(world, "structures");
        h.check.recompute = recompute;
        if (h.check.ran) {
            if (history == nullptr) {
                return db::Error{db::ErrorCode::corrupt_layer, "structure: the world has no history for the structures"};
            }
            if (auto e = fill(world, *history, recompute, h)) {
                return *e;
            }
        }
        derive::StructureTables tables;
        tables.kits = h.kits;
        tables.styles = h.styles;
        tables.diggers = h.diggers;
        tables.structures = h.structures;
        tables.sites = h.sites;
        tables.levels = h.levels;
        tables.rooms = h.rooms;
        tables.links = h.links;
        tables.items = h.items;
        if (const std::optional<std::string> problem = derive::structure_tables_problem(tables, h.check)) {
            return db::Error{db::ErrorCode::corrupt_layer, *problem};
        }
        StructureIndex ix;
        ix.has_ = h.check.ran;
        ix.counters_ = h.check.counters;
        ix.kits_ = h.in.kits;
        ix.styles_ = h.in.styles;
        ix.diggers_ = h.diggers;
        for (const db::StructureTableRow& r : h.structures) {
            StructureRow s;
            s.id = r.id;
            s.type = narrow<int>(r.type);
            s.family = narrow<int>(r.family);
            s.owner_type = narrow<int>(r.owner_type);
            s.owner_id = r.owner_id;
            s.parent = r.parent;
            s.parent_room = narrow<int>(r.parent_room);
            s.plan = r.plan;
            s.part = narrow<int>(r.part);
            s.race = r.race;
            s.anchor_x = narrow<std::int32_t>(r.anchor_x);
            s.anchor_y = narrow<std::int32_t>(r.anchor_y);
            s.unit = narrow<std::int32_t>(r.unit);
            s.eu = narrow<std::int32_t>(r.eu);
            s.ev = narrow<std::int32_t>(r.ev);
            s.facing = narrow<int>(r.facing);
            s.entry = narrow<int>(r.entry);
            s.hidden = narrow<int>(r.hidden);
            s.road = r.road;
            s.state = narrow<int>(r.state);
            s.decay = narrow<int>(r.decay);
            s.storeys_lost = narrow<int>(r.storeys_lost);
            s.shape = narrow<int>(r.shape);
            s.descent = narrow<int>(r.descent);
            s.storey_dm = narrow<int>(r.storey_dm);
            s.scale = narrow<int>(r.scale);
            s.stone = narrow<int>(r.stone);
            s.veil = narrow<int>(r.veil);
            s.veil_welcome = narrow<int>(r.veil_welcome);
            s.great = narrow<int>(r.great);
            s.catacomb = narrow<int>(r.catacomb);
            s.layout_seed = r.layout_seed;
            ix.rows_.push_back(s);
        }
        for (const db::StructureSiteTableRow& r : h.sites) {
            ix.sites_.push_back(StructureSiteRow{r.site, r.structure, narrow<int>(r.role), r.plan, narrow<int>(r.part)});
        }
        ix.ranges_.assign(ix.rows_.size(), Range{});
        const auto slot = [&ix](std::int64_t id) -> Range* {
            return id >= 1 && static_cast<std::size_t>(id) <= ix.ranges_.size()
                       ? &ix.ranges_[static_cast<std::size_t>(id) - 1U]
                       : nullptr;
        };
        for (const db::StructureLevelTableRow& r : h.levels) {
            if (Range* g = slot(r.structure)) {
                if (g->level1 == 0) {
                    g->level0 = ix.levels_.size();
                }
                g->level1 = ix.levels_.size() + 1U;
            }
            ix.levels_.push_back(StructureLevel{r.structure, narrow<int>(r.level), narrow<int>(r.kind),
                                                narrow<int>(r.ordinal), narrow<int>(r.floor_dm), r.event});
        }
        for (const db::StructureRoomTableRow& r : h.rooms) {
            if (Range* g = slot(r.structure)) {
                if (g->room1 == 0) {
                    g->room0 = ix.rooms_.size();
                }
                g->room1 = ix.rooms_.size() + 1U;
            }
            StructureRoom room;
            room.structure = r.structure;
            room.seq = narrow<int>(r.seq);
            room.level = narrow<int>(r.level);
            room.role = narrow<int>(r.role);
            room.state = narrow<int>(r.state);
            room.u0 = narrow<std::int32_t>(r.u0);
            room.v0 = narrow<std::int32_t>(r.v0);
            room.u1 = narrow<std::int32_t>(r.u1);
            room.v1 = narrow<std::int32_t>(r.v1);
            room.site = r.site;
            room.part = narrow<int>(r.part);
            room.lots = narrow<int>(r.lots);
            room.outline = points_of(r.outline);
            ix.rooms_.push_back(std::move(room));
        }
        for (const db::StructureLinkTableRow& r : h.links) {
            if (Range* g = slot(r.structure)) {
                if (g->link1 == 0) {
                    g->link0 = ix.links_.size();
                }
                g->link1 = ix.links_.size() + 1U;
            }
            StructureLink link;
            link.structure = r.structure;
            link.seq = narrow<int>(r.seq);
            link.kind = narrow<int>(r.kind);
            link.state = narrow<int>(r.state);
            link.level = narrow<int>(r.level);
            link.to_level = narrow<int>(r.to_level);
            link.a = narrow<int>(r.a);
            link.b = narrow<int>(r.b);
            link.to_structure = r.to_structure;
            link.to_room = narrow<int>(r.to_room);
            link.width = narrow<int>(r.width);
            link.part = narrow<int>(r.part);
            link.points = points_of(r.points);
            ix.links_.push_back(std::move(link));
        }
        for (const db::StructureItemTableRow& r : h.items) {
            if (Range* g = slot(r.structure)) {
                if (g->item1 == 0) {
                    g->item0 = ix.items_.size();
                }
                g->item1 = ix.items_.size() + 1U;
            }
            ix.items_.push_back(
                StructureItem{r.structure, narrow<int>(r.seq), narrow<int>(r.room), narrow<int>(r.kind), r.ref});
        }
        ix.has_row_.assign(ix.rows_.size(), 0);
        if (h.check.ran && history != nullptr) {
            for (const db::MonsterRow& m : history->tables.monsters) {
                ix.monster_kind_.emplace_back(m.id, m.kind);
            }
            for (const db::CreaturePlaceTableRow& p : h.creature_places) {
                ix.place_kind_.emplace_back(p.id, p.kind);
            }
            for (const db::DungeonTableRow& d : h.dungeons) {
                const StructureRow* s = ix.structure_of_site(d.site);
                if (s == nullptr) {
                    continue;
                }
                if (s->owner_type == derive::STRUCTURE_OWNER_SITE && s->owner_id == d.site) {
                    ix.has_row_[static_cast<std::size_t>(s->id) - 1U] = 1;
                }
                // 11: the goal room
                int kind = 0;
                std::int64_t ref = 0;
                switch (d.goal_type) {
                    case derive::GOAL_ARTIFACT:
                        kind = derive::ITEM_PRIZE;
                        for (const db::DungeonPrizeRow& p : h.prizes) {
                            if (p.site == d.site && p.kind == 1 && p.ref == d.goal) {
                                ref = p.id;
                                break;
                            }
                        }
                        break;
                    case derive::GOAL_HOARD:
                        kind = derive::ITEM_PRIZE;
                        for (const db::DungeonPrizeRow& p : h.prizes) {
                            if (p.site == d.site && p.kind == 2) {
                                ref = p.id;
                                break;
                            }
                        }
                        break;
                    case derive::GOAL_BOOK:
                        kind = derive::ITEM_BOOK;
                        for (const db::SpellbookTableRow& b : h.spellbooks) {
                            if (b.site == d.site && b.place == 2) {
                                ref = b.id;
                                break;
                            }
                        }
                        break;
                    case derive::GOAL_SEAL:
                        kind = derive::ITEM_SEAL;
                        ref = d.goal;
                        break;
                    case derive::GOAL_ITEM:
                    case derive::GOAL_CACHE:
                        kind = derive::ITEM_PRIZE;
                        ref = d.goal;
                        break;
                    default: break;
                }
                if (kind != 0 && ref != 0) {
                    if (const StructureRoom* room = ix.room_of_item(s->id, kind, ref)) {
                        ix.goal_.push_back({d.site, {s->id, room->seq}});
                    }
                }
            }
            const derive::structures_detail::World w(h.in);
            for (const StructureSiteRow& sr : ix.sites_) {
                if (sr.structure == 0) {
                    continue;
                }
                const derive::structures_detail::Occupant q = w.occupant(sr.site);
                const StructureRoom* room = nullptr;
                if (q.type >= 1 && q.type <= 7) {
                    room = ix.room_of_item(sr.structure, derive::ITEM_INHABITANT, sr.site);
                } else if (q.type == 8) {
                    room = ix.room_of_item(sr.structure, derive::ITEM_CREATURE, q.id);
                }
                if (room != nullptr) {
                    ix.occupant_.push_back({sr.site, {sr.structure, room->seq}});
                }
            }
        }
        return ix;
    } catch (const FatalError& f) {
        return db::Error{db::ErrorCode::corrupt_layer, std::string("structure: ") + f.what()};
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::corrupt_layer, "structure: out of memory reading the structures"};
    }
}

const StructureRow* StructureIndex::row(std::int64_t id) const noexcept {
    return id >= 1 && static_cast<std::size_t>(id) <= rows_.size() ? &rows_[static_cast<std::size_t>(id) - 1U]
                                                                   : nullptr;
}

const StructureSiteRow* StructureIndex::of_site(std::int64_t site) const noexcept {
    const auto it = std::lower_bound(sites_.begin(), sites_.end(), site,
                                     [](const StructureSiteRow& r, std::int64_t v) { return r.site < v; });
    return it != sites_.end() && it->site == site ? &*it : nullptr;
}

const StructureRow* StructureIndex::structure_of_site(std::int64_t site) const noexcept {
    const StructureSiteRow* s = of_site(site);
    return s != nullptr && s->structure != 0 ? row(s->structure) : nullptr;
}

const StructureRow* StructureIndex::hold_of(std::int64_t settlement) const noexcept {
    for (const StructureRow& r : rows_) {
        if (r.owner_type != derive::STRUCTURE_OWNER_SETTLEMENT) {
            break;
        }
        if (r.owner_id == settlement) {
            return &r;
        }
    }
    return nullptr;
}

std::vector<std::int64_t> StructureIndex::children(std::int64_t id) const {
    std::vector<std::int64_t> out;
    for (const StructureRow& r : rows_) {
        if (r.parent == id && id != 0) {
            out.push_back(r.id);
        }
    }
    return out;
}

std::vector<std::int64_t> StructureIndex::at_cell(std::int32_t x, std::int32_t y) const {
    std::vector<std::int64_t> out;
    for (const StructureRow& r : rows_) {
        const PlanPoint p = entrance_metres(r.id);
        if (p.u >= 16 * x && p.u < 16 * x + 16 && p.v >= 16 * y && p.v < 16 * y + 16) {
            out.push_back(r.id);
        }
    }
    return out;
}

std::span<const StructureLevel> StructureIndex::levels(std::int64_t id) const noexcept {
    if (row(id) == nullptr) {
        return {};
    }
    const Range& g = ranges_[static_cast<std::size_t>(id) - 1U];
    return std::span<const StructureLevel>(levels_).subspan(g.level0, g.level1 - g.level0);
}
std::span<const StructureRoom> StructureIndex::rooms(std::int64_t id) const noexcept {
    if (row(id) == nullptr) {
        return {};
    }
    const Range& g = ranges_[static_cast<std::size_t>(id) - 1U];
    return std::span<const StructureRoom>(rooms_).subspan(g.room0, g.room1 - g.room0);
}
std::span<const StructureLink> StructureIndex::links(std::int64_t id) const noexcept {
    if (row(id) == nullptr) {
        return {};
    }
    const Range& g = ranges_[static_cast<std::size_t>(id) - 1U];
    return std::span<const StructureLink>(links_).subspan(g.link0, g.link1 - g.link0);
}
std::span<const StructureItem> StructureIndex::items(std::int64_t id) const noexcept {
    if (row(id) == nullptr) {
        return {};
    }
    const Range& g = ranges_[static_cast<std::size_t>(id) - 1U];
    return std::span<const StructureItem>(items_).subspan(g.item0, g.item1 - g.item0);
}

const StructureRoom* StructureIndex::room_of_item(std::int64_t id, int kind, std::int64_t ref) const noexcept {
    const std::span<const StructureRoom> rs = rooms(id);
    for (const StructureItem& it : items(id)) {
        if (it.kind == kind && it.ref == ref && it.room >= 1 && static_cast<std::size_t>(it.room) <= rs.size()) {
            return &rs[static_cast<std::size_t>(it.room) - 1U];
        }
    }
    return nullptr;
}

namespace {
template <class V>
const inspect::StructureRoom* room_at(const StructureIndex& ix, const V& table, std::int64_t site) noexcept {
    for (const auto& [s, at] : table) {
        if (s == site) {
            const std::span<const StructureRoom> rs = ix.rooms(at.first);
            return at.second >= 1 && static_cast<std::size_t>(at.second) <= rs.size()
                       ? &rs[static_cast<std::size_t>(at.second) - 1U]
                       : nullptr;
        }
    }
    return nullptr;
}
}  // namespace

const StructureRoom* StructureIndex::goal_room(std::int64_t site) const noexcept {
    return room_at(*this, goal_, site);
}
const StructureRoom* StructureIndex::occupant_room(std::int64_t site) const noexcept {
    return room_at(*this, occupant_, site);
}

int StructureIndex::tree_link(std::int64_t id, int room) const {
    const std::span<const StructureRoom> rs = rooms(id);
    if (room < 1 || static_cast<std::size_t>(room) > rs.size()) {
        return 0;
    }
    // Spec 18: 0 for the first room of a hold (integration ruling L-11).
    if (room == 1) {
        const StructureRow* r = row(id);
        if (r != nullptr && r->owner_type == derive::STRUCTURE_OWNER_SETTLEMENT) {
            return 0;
        }
    }
    for (const StructureLink& l : links(id)) {
        if (l.kind == derive::LINK_BURROW) {
            continue;
        }
        if ((l.b == room && ((l.a == 0 && l.kind == derive::LINK_ENTRANCE) || (l.a >= 1 && l.a < room))) ||
            (l.a == room && l.b >= 1 && l.b < room)) {
            return l.seq;
        }
    }
    return 0;
}

bool StructureIndex::level_rough(std::int64_t id, int level) const noexcept {
    const StructureRow* r = row(id);
    if (r == nullptr) {
        return false;
    }
    for (const StructureLevel& l : levels(id)) {
        if (l.level != level) {
            continue;
        }
        if (l.kind == derive::LEVEL_HALL || l.kind == derive::LEVEL_QUARTER || l.kind == derive::LEVEL_GROUND ||
            l.kind == derive::LEVEL_STOREY) {
            return false;
        }
        if (r->family == derive::FAMILY_CAVERN) {
            return true;
        }
        return (r->family == derive::FAMILY_MINE || r->family == derive::FAMILY_CRYPT ||
                r->family == derive::FAMILY_HOLD) &&
               (r->shape == derive::SHAPE_CAVE || r->shape == derive::SHAPE_BURROW);
    }
    return false;
}

std::vector<int> StructureIndex::burrows(std::int64_t id) const {
    std::vector<int> out;
    for (const StructureLink& l : links(id)) {
        if (l.kind == derive::LINK_BURROW) {
            out.push_back(l.seq);
        }
    }
    return out;
}

std::vector<std::pair<std::int64_t, int>> StructureIndex::burrows_into(std::int64_t id) const {
    std::vector<std::pair<std::int64_t, int>> out;
    for (const StructureLink& l : links_) {
        if (l.kind == derive::LINK_BURROW && l.to_structure == id && id != 0) {
            out.emplace_back(l.structure, l.seq);
        }
    }
    return out;
}

bool StructureIndex::digs(int occupant_type, std::int64_t occupant_id) const noexcept {
    std::int64_t cls = 0, ref = 0;
    const auto find = [](const std::vector<std::pair<std::int64_t, std::int64_t>>& table, std::int64_t key) {
        for (const auto& [k, v] : table) {
            if (k == key) {
                return v;
            }
        }
        return std::int64_t{0};
    };
    if (occupant_type == 1 || occupant_type == 2) {
        cls = 1;
        ref = find(monster_kind_, occupant_id);
    } else if (occupant_type == 7) {
        cls = 1;
        ref = occupant_id;
    } else if (occupant_type == 6) {
        cls = 2;
        ref = occupant_id;
    } else if (occupant_type == 8) {
        cls = 3;
        ref = find(place_kind_, occupant_id);
    }
    for (const db::StructureDiggerRow& d : diggers_) {
        if (d.cls == cls && d.ref == ref && ref != 0) {
            return true;
        }
    }
    return false;
}

PlanPoint StructureIndex::entrance_metres(std::int64_t id) const noexcept {
    const StructureRow* r = row(id);
    return r == nullptr ? PlanPoint{} : PlanPoint{16 * r->anchor_x + 8 + r->eu, 16 * r->anchor_y + 8 + r->ev};
}

int StructureIndex::room_count(std::int64_t id) const noexcept {
    int n = 0;
    for (const StructureRoom& r : rooms(id)) {
        n += r.role != derive::ROOM_JUNCTION ? 1 : 0;
    }
    return n;
}

int StructureIndex::main_levels(std::int64_t id) const noexcept {
    int n = 0;
    for (const StructureLevel& l : levels(id)) {
        n += l.ordinal > 0 ? 1 : 0;
    }
    return n;
}

bool StructureIndex::has_dungeon_row(std::int64_t id) const noexcept {
    return row(id) != nullptr && has_row_[static_cast<std::size_t>(id) - 1U] != 0;
}

// --- words -----------------------------------------------------------------------------------------------

std::string_view structure_type_word(int type) noexcept {
    return derive::structure_type_key(type);
}
std::string_view structure_family_word(int family) noexcept {
    static constexpr std::array<std::string_view, 5> W = {"built", "mine", "cavern", "crypt", "hold"};
    return word(W, family, 1);
}
std::string_view structure_state_word(int state) noexcept {
    static constexpr std::array<std::string_view, 5> W = {"in use", "abandoned", "fallen", "sealed", "taken"};
    return word(W, state, 1);
}
std::string_view structure_shape_word(int shape) noexcept {
    static constexpr std::array<std::string_view, 6> W = {"masonry", "cave", "hewn rock", "burrow", "mound",
                                                          "living wood"};
    return word(W, shape, 1);
}
std::string_view structure_entry_word(int entry) noexcept {
    static constexpr std::array<std::string_view, 7> W = {"door", "mouth", "stair down", "plot", "below plot",
                                                          "from the parent structure", "hold gate"};
    return word(W, entry, 1);
}
std::string_view structure_level_word(int kind) noexcept {
    static constexpr std::array<std::string_view, 11> W = {"ground", "storey", "cellar", "cave", "adit", "working",
                                                           "hall",   "quarter", "delving", "mound", "crypt"};
    return word(W, kind, 1);
}
std::string_view structure_room_word(int role) noexcept {
    static constexpr std::array<std::string_view, 17> W = {
        "entry",  "chamber",        "great hall",   "seat hall", "civic hall", "quarter", "inhabitant room",
        "vault",  "burial chamber", "gate chamber", "altar or sanctuary", "book room",  "working", "keep",
        "junction", "gallery",      "niche"};
    return word(W, role, 1);
}
std::string_view structure_room_state_word(int state) noexcept {
    static constexpr std::array<std::string_view, 4> W = {"intact", "damaged", "collapsed", "open to the sky"};
    return word(W, state, 0);
}
std::string_view structure_link_word(int kind) noexcept {
    static constexpr std::array<std::string_view, 8> W = {"entrance", "door", "passage",     "stair",
                                                          "shaft",    "ramp", "plan tunnel", "burrow"};
    return word(W, kind, 1);
}
std::string_view structure_link_state_word(int state) noexcept {
    static constexpr std::array<std::string_view, 5> W = {"open", "locked", "sealed", "collapsed", "hidden"};
    return word(W, state, 0);
}
std::string_view structure_item_word(int kind) noexcept {
    static constexpr std::array<std::string_view, 8> W = {"inhabitant", "creature place", "prize", "book copy",
                                                          "chronicle",  "seal",     "burial", "key"};
    return word(W, kind, 1);
}

std::string structure_text(const StructureRow& row, const StructureIndex& index) {
    std::string out;
    for (const derive::StructureStyle& s : index.styles()) {
        if (s.race == row.race && row.race != 0 && !s.key.empty()) {
            out = s.key + " ";
        }
    }
    out += structure_type_word(row.type);
    if (row.catacomb == 1) {
        out += ", a major catacomb";
    }
    if (row.shape != derive::SHAPE_MASONRY) {
        out += ", " + std::string(structure_shape_word(row.shape));
    }
    const auto count = [&out](std::int64_t n, std::string_view one, std::string_view many) {
        out += ", " + db::format_i64(n) + " " + std::string(n == 1 ? one : many);
    };
    count(static_cast<std::int64_t>(index.levels(row.id).size()), "level", "levels");
    std::int64_t workings = 0;
    bool gate = false;
    for (const StructureRoom& r : index.rooms(row.id)) {
        workings += r.role == derive::ROOM_WORKING ? 1 : 0;
        gate = gate || r.role == derive::ROOM_GATE;
    }
    if (row.family == derive::FAMILY_MINE) {
        count(workings, "working", "workings");
    } else {
        count(index.room_count(row.id), "room", "rooms");
    }
    if (gate) {
        out += ", sealed gate";
    }
    if (!index.burrows(row.id).empty()) {
        out += ", dug into";
    }
    out += ", " + std::string(structure_state_word(row.state));
    static constexpr std::array<std::string_view, 5> AGE = {"", "", "worn", "old", "ancient"};
    if (row.decay >= 2 && row.decay <= 4) {
        out += ", " + std::string(AGE[static_cast<std::size_t>(row.decay)]);
    }
    return out;
}

}  // namespace worldgen::inspect
