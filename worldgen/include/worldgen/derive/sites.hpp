#pragma once

// P6-04 sites and dungeon records (spec docs/specs/p6-04-sites-dungeon-records.md):
// the pure rules of the derivation stage `sites`. From the frozen history it
// derives the battlefields, barrows, tombs, graves and ruins (table
// derived_site, ids after every site.id), a layout seed for every site of
// either table (site_layout), the dungeon records (dungeon) and the links of
// events to derived sites (event_site). Nothing here changes a history row.
//
// Determinism (22): integer arithmetic only; two keyed streams (163
// derive.sites.place, 164 derive.sites.layout) keyed by stored ids; candidates
// in ascending cell index, levels 2 and 3 by (D, index); intents by
// (origin_event, kind, key); every "smallest" and "largest" by id; ordered
// containers and sorted vectors only.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::derive {

// 12.2: the derived site kinds, in one code space with site.kind 1 to 10.
inline constexpr std::int64_t SITE_KIND_BATTLEFIELD = 11;
inline constexpr std::int64_t SITE_KIND_BARROW = 12;
inline constexpr std::int64_t SITE_KIND_TOMB = 13;
inline constexpr std::int64_t SITE_KIND_GRAVE = 14;
inline constexpr std::int64_t SITE_KIND_RUIN = 15;
// dungeon.origin
inline constexpr std::int64_t ORIGIN_TOMB = 1;
inline constexpr std::int64_t ORIGIN_MINE = 2;
inline constexpr std::int64_t ORIGIN_FALLEN_FORTRESS = 3;
inline constexpr std::int64_t ORIGIN_CULT_SANCTUM = 4;
inline constexpr std::int64_t ORIGIN_LAIR = 5;
// dungeon.inhabitant_type
inline constexpr std::int64_t INHABITANT_NONE = 0;
inline constexpr std::int64_t INHABITANT_MONSTER = 1;
inline constexpr std::int64_t INHABITANT_HORROR_AWAKE = 2;
inline constexpr std::int64_t INHABITANT_HORROR_SEALED = 3;
inline constexpr std::int64_t INHABITANT_CULT = 4;
inline constexpr std::int64_t INHABITANT_RESTLESS = 5;  // r3, L-S8: the restless dead
// dungeon.goal_type
inline constexpr std::int64_t GOAL_NONE = 0;
inline constexpr std::int64_t GOAL_ARTIFACT = 1;
inline constexpr std::int64_t GOAL_HOARD = 2;
inline constexpr std::int64_t GOAL_BOOK = 3;
inline constexpr std::int64_t GOAL_SEAL = 4;
// event_site.link
inline constexpr std::int64_t LINK_ORIGIN = 1;
inline constexpr std::int64_t LINK_RESTING = 2;
inline constexpr std::int64_t LINK_LAID = 3;
inline constexpr std::int64_t LEVELS_MAX = 4;

// P6-04a 12.2 and 12.4: the den, the new inhabitant, goal and link codes, the
// prize kinds and subkinds and the sources of the lesser prizes (8.2).
inline constexpr std::int64_t SITE_KIND_DEN = 16;
inline constexpr std::int64_t INHABITANT_BEASTS = 6;  // inhabitant a beast id
inline constexpr std::int64_t INHABITANT_DRAWN = 7;   // inhabitant a monster_kind id
inline constexpr std::int64_t GOAL_ITEM = 5;          // goal a dungeon_prize id
inline constexpr std::int64_t GOAL_CACHE = 6;         // goal a dungeon_prize id
inline constexpr std::int64_t LINK_CARRIED = 4;       // the one link to a history site (a lair)
inline constexpr std::int64_t PRIZE_ARTIFACT = 1;
inline constexpr std::int64_t PRIZE_HOARD = 2;
inline constexpr std::int64_t PRIZE_ITEM = 3;
inline constexpr std::int64_t PRIZE_CACHE = 4;
inline constexpr std::int64_t PRIZE_LAID = 1;
inline constexpr std::int64_t PRIZE_CARRIED = 2;
inline constexpr std::int64_t PRIZE_DENNED = 3;
inline constexpr std::int64_t ITEM_ARMS = 1;
inline constexpr std::int64_t ITEM_ARMOUR = 2;
inline constexpr std::int64_t ITEM_REGALIA = 3;
inline constexpr std::int64_t ITEM_RELIC = 4;
inline constexpr std::int64_t ITEM_STAFF = 5;
inline constexpr std::int64_t CACHE_COIN = 1;
inline constexpr std::int64_t CACHE_JEWELS = 2;
inline constexpr std::int64_t CACHE_PLATE = 3;
inline constexpr std::int64_t CACHE_ORE = 4;
inline constexpr std::int64_t CACHE_OFFERINGS = 5;
inline constexpr int SOURCE_TOWN_CACHE = 1;
inline constexpr int SOURCE_ORDER_ARMS = 2;
inline constexpr int SOURCE_TOWER_STAFF = 3;
inline constexpr int SOURCE_TEMPLE_RELIC = 4;
inline constexpr int SOURCE_SMITHWORK = 5;
inline constexpr int SOURCE_LEAVINGS = 6;
inline constexpr int SOURCE_SPOILS = 7;
inline constexpr int SOURCE_ORE = 8;
inline constexpr int SOURCE_MINE_SMITH = 9;
inline constexpr int SOURCE_OFFERINGS = 10;
inline constexpr int SOURCE_SANCTUM_RELIC = 11;
inline constexpr int SOURCE_GRAVE_GOODS = 12;
inline constexpr int SOURCE_REGALIA = 13;
inline constexpr int SOURCE_CASTER_STAFF = 14;
inline constexpr int SOURCE_BARROW_ARMS = 15;
inline constexpr int PRIZE_SOURCE_COUNT = 15;  // the sources tried by 8.1
// L-P10a: "arms of the fallen", laid only by the floor's second step, never tried by 8.1.
inline constexpr int SOURCE_FALLEN_ARMS = 16;
// P6-07b 4.3: the other floor-only sources, tried only by the floor of findables.
inline constexpr int SOURCE_RAID_SPOILS = 17;
inline constexpr int SOURCE_MINERS_ARMS = 18;
inline constexpr int SOURCE_BATTLE_DEAD = 19;
inline constexpr int SOURCE_SEEKERS_ARMS = 20;
// P6-07b 7.1: the values of floor_guard and floor_last_resort.
inline constexpr std::int64_t FLOOR_GUARD_NONE = 0;
inline constexpr std::int64_t FLOOR_GUARD_REGION = 1;
inline constexpr std::int64_t FLOOR_GUARD_NEIGHBOURS = 2;
inline constexpr std::int64_t FLOOR_LAST_NONE = 0;
inline constexpr std::int64_t FLOOR_LAST_QUIET = 1;
inline constexpr std::int64_t FLOOR_LAST_REPEAT = 2;

// 12.4: the meta keys written by the stage.
inline constexpr std::string_view META_SITES_BARROW_MIN_DEAD = "sites.barrow_min_dead";
inline constexpr std::string_view META_SITES_FALLBACKS = "sites.fallbacks";
// P6-04a 12.3: dens placed at level 1 to 3.
inline constexpr std::string_view META_SITES_DEN_FALLBACKS = "sites.den_fallbacks";
// P6-04a (reading, impl notes): every field of derive.prizes is written as
// meta key "prizes.<field>" so that the reader checks can recompute the
// prizes of any world (P4) without the content.
inline constexpr std::string_view META_PRIZES_PREFIX = "prizes.";
// P6-04a L-P10: 1 when the floor item was laid (0 or 1).
inline constexpr std::string_view META_PRIZES_FLOOR_APPLIED = "prizes.floor_applied";
// P6-07b 4.8: the counts of the floor of findables (a missing key reads 0).
inline constexpr std::string_view META_PRIZES_FLOOR_ADDED = "prizes.floor_added";
inline constexpr std::string_view META_PRIZES_FLOOR_SHORT = "prizes.floor_short";
inline constexpr std::string_view META_PRIZES_FLOOR_GUARDED = "prizes.floor_guarded";
inline constexpr std::string_view META_PRIZES_FLOOR_UNGUARDED = "prizes.floor_unguarded";

// 10: tuning derive.sites; the defaults equal the shipped file.
struct SitesTuning {
    std::int64_t field_min_cells = 3;
    std::int64_t field_max_cells = 24;
    std::int64_t pass_field_cells = 6;
    std::int64_t road_permille = 3000;
    std::int64_t barrow_min_dead = 400;
    std::int64_t barrow_max_cells = 4;
    std::int64_t tomb_min_cells = 4;
    std::int64_t tomb_max_cells = 16;
    std::int64_t caster_tomb_max_cells = 6;
    std::int64_t grave_max_cells = 8;
    std::int64_t settlement_gap_cells = 2;
    std::int64_t fallback_factor = 2;
    friend bool operator==(const SitesTuning&, const SitesTuning&) = default;
};

// The definition derive.sites of the content; FatalError when absent.
[[nodiscard]] SitesTuning sites_tuning_from(const data::ContentSet& content);

// P6-04a 10: tuning derive.prizes; the defaults equal the shipped file.
struct PrizesTuning {
    std::int64_t lure_cells = 192;
    std::int64_t lure_neighbours = 1;  // L-P11; absent from a data file = 0
    std::int64_t den_max_cells = 8;
    std::int64_t den_menace_min = 10;
    std::int64_t ended_temple_relics = 1;
    std::int64_t lesser_max = 3;
    std::int64_t cache_sacked = 500, cache_overrun = 800, cache_plague = 800, cache_famine = 550, cache_left = 350,
                 cache_fled = 650;
    std::int64_t order_arms = 900, tower_staff = 1000, temple_relic = 1000, smithwork = 1000;
    std::int64_t leavings = 800, spoils = 1000;
    std::int64_t ore = 500, ore_lost = 900, mine_smith = 1000;
    std::int64_t offerings = 200, sanctum_relic = 1000;
    std::int64_t grave_goods = 100, regalia = 1000, caster_staff = 1000, barrow_arms = 800;
    std::int64_t town_worth_permille = 50;
    std::int64_t leavings_worth_permille = 250;
    std::int64_t ore_worth_per_level = 400;
    std::int64_t offerings_worth = 150;
    std::int64_t grave_worth_permille = 20;
    std::int64_t worth_max = 1000000;
    std::int64_t long_reign_years = 50;
    std::int64_t floor_item = 1;  // L-P10; absent from a data file = 0
    // P6-07b 7.1: the floor of findables; each absent from a data file (and
    // from meta) = 0. Every field but floor_findables is read only when
    // floor_findables >= 1.
    std::int64_t floor_findables = 4;
    std::int64_t floor_guard = 2;
    std::int64_t floor_realm_of_record = 1;
    std::int64_t floor_relic_weight = 3;
    std::int64_t floor_staff_weight = 3;
    std::int64_t floor_regalia_weight = 4;
    std::int64_t floor_quality = 1;
    std::int64_t floor_raid_dead = 60;
    std::int64_t floor_raid_count = 10;
    std::int64_t floor_last_resort = 2;
    friend bool operator==(const PrizesTuning&, const PrizesTuning&) = default;
};
// One field of PrizesTuning: its name, its range (10) and its member.
// late: a field of P6-07b 7.1, whose meta key may be missing (reads 0).
struct PrizesField {
    std::string_view name;
    std::int64_t min = 0, max = 0;
    std::int64_t PrizesTuning::*member = nullptr;
    bool late = false;
};
// The 45 fields in the table's order (lure_neighbours after lure_cells,
// floor_item, then the ten fields of P6-07b 7.1).
[[nodiscard]] std::span<const PrizesField> prizes_fields() noexcept;
// The definition derive.prizes of the content; FatalError when absent.
[[nodiscard]] PrizesTuning prizes_tuning_from(const data::ContentSet& content);

// 4: as_i64(draw(stream_key(seed, "derive.sites.layout"), 0, id, 0, 0)).
[[nodiscard]] std::int64_t layout_seed(std::uint64_t seed, std::int64_t id);

// Everything the rules read (2), rows in key order. The layers (n * n cells),
// regions, passes and roads are read by the placement only; the reader's
// recomputation (14) may leave them empty.
struct SitesInput {
    std::uint64_t seed = 0;
    std::int32_t n = 0;
    std::int64_t end_year = 0;  // E
    std::span<const std::int64_t> water, walk_area, region, elevation;
    std::span<const db::RegionRow> regions;
    std::span<const db::PassRow> passes;
    std::span<const db::RoadTableRow> roads;
    std::span<const db::EventRow> events;
    std::span<const db::EventParticipantRow> event_participants;
    std::span<const db::EventValueRow> event_values;
    std::span<const db::EventCauseRow> event_causes;
    std::span<const db::SettlementRow> settlements;
    std::span<const db::SiteRow> sites;
    std::span<const db::FigureRow> figures;
    std::span<const db::MonsterRow> monsters;
    std::span<const db::MonsterKindRow> monster_kinds;
    std::span<const db::ArtifactHoldingRow> artifact_holdings;
    std::span<const db::BookRow> books;
    std::span<const db::FactionRow> factions;
    // r3 (8.2a): evil artifacts (artifact.god, god.camp) and the rulers of a
    // 117 (relation rows of kind ruled).
    std::span<const db::ArtifactRow> artifacts;
    std::span<const db::GodRow> gods;
    std::span<const db::RelationRow> relations;
    // P6-04a 6 and 8: beasts and their populations (tenants), the census
    // (worths).
    std::span<const db::BeastRow> beasts;
    std::span<const db::BeastPopulationRow> beast_populations;
    std::span<const db::SettlementCensusRow> settlement_census;
    // P6-04a L-P11: the neighbouring regions of the lair rule (any order; read
    // into a sorted vector).
    std::span<const db::RegionBorderRow> region_borders;
};

// The history rows of a loaded world flattened into the row form of
// SitesInput (events, participants, values and causes from HistoryView; the
// other tables from HistoryTables). The owner must outlive the input.
struct SitesHistoryRows {
    std::vector<db::EventRow> events;
    std::vector<db::EventParticipantRow> event_participants;
    std::vector<db::EventValueRow> event_values;
    std::vector<db::EventCauseRow> event_causes;
};
[[nodiscard]] SitesHistoryRows sites_history_rows(const history::LoadedHistory& history);
// SitesInput over a loaded history (no layers, regions, passes or roads).
[[nodiscard]] SitesInput sites_input_of(const history::LoadedHistory& history, const SitesHistoryRows& rows,
                                        std::uint64_t seed, std::int32_t n);

// 5.1 and 5.2: one intent per derived site, in id order (ids from H + 1).
// key: 0 for kinds 11 and 12, the figure for 13 and 14, the settlement for 15.
// region: R of 6.3 (kind 15: the settlement's region; kind 12: the battle's).
struct SiteIntent {
    std::int64_t id = 0, kind = 0, key = 0, region = 0, settlement = 0, founder_civ = 0;
    std::int64_t origin_year = 0, origin_event = 0;
    friend bool operator==(const SiteIntent&, const SiteIntent&) = default;
};
[[nodiscard]] std::vector<SiteIntent> site_intents(const SitesInput& input, const SitesTuning& t);

// 6.3: the anchor of a searched site. factor: 0 every cell 1000; 1 the road
// factor with road_year; 2 the rise of a barrow (2000 when h(c) >= h(A)).
// how (for validation's dump, 21.2): 1 pass col, 2 pass path, 3 built way,
// 4 landing (default anchor), 5 settlement (default anchor), 6 seed cell
// (default anchor), 7 battlefield, 8 death settlement, 9 tower, 10 lair,
// 11 holding.
struct Anchor {
    std::int64_t region = 0, x = 0, y = 0;
    std::int64_t rmin = 0, rmax = 0;
    bool walk = true;
    bool beach = false;
    int factor = 0;
    std::int64_t road_year = 0;
    int how = 0;
    friend bool operator==(const Anchor&, const Anchor&) = default;
};
// The anchor of battle b's battlefield (kind 11). FatalError when b is not a
// battle or its anchor cannot be formed.
[[nodiscard]] Anchor battle_anchor(const SitesInput& input, const SitesTuning& t, std::int64_t battle);
// The anchor of a searched intent (kinds 11 to 14); placed holds the derived
// rows placed before it (a barrow reads its battlefield's cell).
[[nodiscard]] Anchor site_anchor(const SitesInput& input, const SitesTuning& t, const SiteIntent& intent,
                                 std::span<const db::DerivedSiteRow> placed);

// 6.1: the taken and near masks before the first intent (by cell, 0 or 1).
struct PlaceMask {
    std::vector<std::uint8_t> taken, near;
};
[[nodiscard]] PlaceMask initial_place_mask(const SitesInput& input, const SitesTuning& t);

// 6.2: the cell and the level (0 to 3) that found it. FatalError "sites:
// region <R> has no dry cell" when level 3 finds none.
struct Placement {
    std::int64_t x = 0, y = 0;
    int level = 0;
    friend bool operator==(const Placement&, const Placement&) = default;
};
[[nodiscard]] Placement place_site(const SitesInput& input, const SitesTuning& t, const PlaceMask& mask,
                                   std::int64_t kind, std::int64_t key, const Anchor& anchor);

// 7.1: rest(f) over the derived rows; 0 none.
[[nodiscard]] std::int64_t resting_place(const SitesInput& input, std::span<const db::DerivedSiteRow> derived,
                                         std::int64_t figure);
// 7.1 for every figure: (figure, rest(f)) with rest(f) != 0, ascending figure.
[[nodiscard]] std::vector<std::pair<std::int64_t, std::int64_t>> resting_places(
    const SitesInput& input, std::span<const db::DerivedSiteRow> derived);
// 8: the dungeon row of site `site` (of either table), none when 8.1 gives it none.
[[nodiscard]] std::optional<db::DungeonTableRow> dungeon_of(const SitesInput& input, const SitesTuning& t,
                                                            std::span<const db::DerivedSiteRow> derived,
                                                            std::int64_t site);
// 8 and 7.2: every dungeon row (ascending site) and every event_site row
// (ascending (event, site)) of the derived rows.
[[nodiscard]] std::vector<db::DungeonTableRow> dungeon_rows(const SitesInput& input, const SitesTuning& t,
                                                            std::span<const db::DerivedSiteRow> derived);
[[nodiscard]] std::vector<db::EventSiteTableRow> event_site_rows(const SitesInput& input,
                                                                 std::span<const db::DerivedSiteRow> derived);
// The key of each derived row (5.2: 0, the figure, or the settlement), as the
// reader identifies it (14 S5); 0 when the row fits no subject.
[[nodiscard]] std::vector<std::int64_t> derived_site_keys(const SitesInput& input,
                                                          std::span<const db::DerivedSiteRow> derived);

// P6-04a 6: the inhabitant the tenant rule gives a site of region `region`
// (evil: the site holds an evil artifact prize); rule 1 to 4 (T1 to T4).
struct Tenant {
    std::int64_t type = 0, inhabitant = 0;
    int rule = 4;
    friend bool operator==(const Tenant&, const Tenant&) = default;
};
[[nodiscard]] Tenant tenant_of(const SitesInput& input, const PrizesTuning& pt, std::int64_t site,
                               std::int64_t region, bool evil);
// P6-04a 8: the lesser prizes of one dungeon row whose site is a site of
// `input.sites` or of `derived` (ids 0, in source-code order); empty when the
// dungeon is not eligible (its goal after 7.1 items 1 and 2 is not none, or
// it is held). The row's inhabitant and goal must be final but for 7.1 item 3.
[[nodiscard]] std::vector<db::DungeonPrizeRow> lesser_prizes_of(const SitesInput& input, const SitesTuning& t,
                                                                const PrizesTuning& pt,
                                                                std::span<const db::DerivedSiteRow> derived,
                                                                const db::DungeonTableRow& dungeon);

// The whole result of the stage's rules.
struct SitesResult {
    std::vector<db::DerivedSiteRow> derived;  // P6-04's rows, then (P6-04a 5) the dens
    std::vector<db::SiteLayoutRow> layouts;
    std::vector<db::DungeonTableRow> dungeons;
    std::vector<db::EventSiteTableRow> links;
    std::vector<db::DungeonPrizeRow> prizes;  // P6-04a 7 and 8
    bool floor_applied = false;               // L-P10
    // P6-07b 4.8: prizes.floor_added, _short, _guarded, _unguarded.
    std::int64_t floor_added = 0, floor_short = 0, floor_guarded = 0, floor_unguarded = 0;
    std::int64_t fallbacks = 0;            // P6-04 rows placed at level 1 to 3
    std::int64_t den_fallbacks = 0;        // P6-04a 5.2: dens placed at level 1 to 3
    std::vector<int> levels;               // by derived row: the level (-1 for a ruin, no search)
    std::vector<int> anchors;              // by derived row: Anchor::how (0 for a ruin; 11 for a den)
};
[[nodiscard]] SitesResult derive_sites(const SitesInput& input, const SitesTuning& t, const PrizesTuning& pt);
// With PrizesTuning{} (the shipped values).
[[nodiscard]] SitesResult derive_sites(const SitesInput& input, const SitesTuning& t);

// 14: the reader checks S1 to S8, D1, D1a, D1b, (P6-04a 14) P1 to P5, D2 to
// D4 and E1, first failure returned.
struct SiteTables {
    std::span<const db::SiteRow> sites;
    std::span<const db::DerivedSiteRow> derived;
    std::span<const db::SiteLayoutRow> layouts;
    std::span<const db::DungeonTableRow> dungeons;
    std::span<const db::EventSiteTableRow> links;
    std::span<const db::DungeonPrizeRow> prizes;  // P6-04a 12.1
};
struct SiteCheckWorld {
    std::uint64_t seed = 0;
    std::int32_t n = 0;
    std::span<const std::int64_t> water, region;  // n * n, read when derived_site has rows
    bool sites_ran = false;                        // meta.stages holds sites
    std::int64_t barrow_min_dead = 0;              // meta sites.barrow_min_dead
    PrizesTuning prizes;                           // P6-04a: meta prizes.<field>
    std::int64_t floor_applied = 0;                // L-P10: meta prizes.floor_applied
    // P6-07b 4.8: meta prizes.floor_added, _short, _guarded, _unguarded (missing = 0).
    std::int64_t floor_added = 0, floor_short = 0, floor_guarded = 0, floor_unguarded = 0;
    std::span<const db::RegionBorderRow> region_borders;  // L-P11: table region_border
};
[[nodiscard]] std::optional<std::string> site_tables_problem(const SiteTables& tables, const SiteCheckWorld& world,
                                                             const history::LoadedHistory* history);

}  // namespace worldgen::derive
