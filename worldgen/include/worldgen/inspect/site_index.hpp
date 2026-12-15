#pragma once

// P6-04 13: SiteIndex, the one library reader of the sites of a world. It
// presents history's table `site` and the stage's table `derived_site` as one
// list of sites (lead ruling L-S1), with each site's layout seed (table
// site_layout), the dungeon records and the links of events to derived sites.
// Every consumer (world report, render, the viewer, the 3D track, P6-05 to
// P6-07) loads it through SiteIndex::load, so every consumer gives the same
// first error. Indexes are sorted vectors; no unordered container.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

struct SiteRow {
    std::int64_t id = 0;
    std::string name;
    int kind = 0;
    std::int64_t region = 0, x = 0, y = 0, settlement = 0, founder_civ = 0, monster = 0;
    std::int64_t origin_year = 0, origin_event = 0;
    std::optional<std::int64_t> ended_year;
    std::int64_t ending_event = 0;
    int ending = 0;
    std::int64_t layout_seed = 0;
    friend bool operator==(const SiteRow&, const SiteRow&) = default;
};

struct DungeonRow {
    std::int64_t site = 0;
    int origin = 0, inhabitant_type = 0;
    std::int64_t inhabitant = 0;
    int goal_type = 0;
    std::int64_t goal = 0;
    int levels = 0;
    friend bool operator==(const DungeonRow&, const DungeonRow&) = default;
};

struct EventSiteRow {
    std::int64_t event = 0, site = 0;
    int link = 0;
    friend bool operator==(const EventSiteRow&, const EventSiteRow&) = default;
};

// P6-04a 13: one row of table dungeon_prize.
struct PrizeRow {
    std::int64_t id = 0, site = 0;
    int kind = 0, subkind = 0;
    std::int64_t ref = 0;
    int quality = 0;
    std::int64_t worth = 0, civ = 0, figure = 0, source_event = 0;
    friend bool operator==(const PrizeRow&, const PrizeRow&) = default;
};

class SiteIndex {
public:
    // Reads site, derived_site, site_layout, dungeon, event_site, the meta
    // keys of 12.4, the layers water and region (when derived_site has rows)
    // and, through history, the tables of 2; runs site_tables_problem and
    // returns its first error (corrupt_layer; meta_value_invalid for a meta
    // key). history may be null only when no derived row, dungeon or link
    // exists (table site is then read directly).
    [[nodiscard]] static db::Result<SiteIndex> load(const db::WorldReader& world,
                                                    const history::LoadedHistory* history);
    // A test seam: an index of merged rows already checked, in id order, on a
    // map n cells wide. No history is held, so resting_place() gives 0.
    [[nodiscard]] static SiteIndex from_rows(std::vector<SiteRow> rows, std::vector<DungeonRow> dungeons,
                                             std::vector<EventSiteRow> links, std::int32_t n);
    // P6-04a 13: the same with the prize rows (the overload above passes none).
    [[nodiscard]] static SiteIndex from_rows(std::vector<SiteRow> rows, std::vector<DungeonRow> dungeons,
                                             std::vector<EventSiteRow> links, std::vector<PrizeRow> prizes,
                                             std::int32_t n);

    // Every site of `site` and `derived_site`, ascending id.
    [[nodiscard]] const std::vector<SiteRow>& rows() const noexcept { return rows_; }
    // site_layout has rows (the stage sites ran).
    [[nodiscard]] bool has_layouts() const noexcept { return has_layouts_; }
    [[nodiscard]] const SiteRow* row(std::int64_t id) const noexcept;
    // Kinds 11 to 14 with origin_year <= year, ascending id.
    [[nodiscard]] std::vector<std::int64_t> derived(std::int64_t year) const;
    // Every site at the cell, ascending id.
    [[nodiscard]] std::vector<std::int64_t> at_cell(std::int32_t cell) const;
    // (r3, L-S9) The tombs (kind 13) at the cell with origin_year <= year,
    // ascending id: a burial ground's tombs, or a caster's tomb alone.
    [[nodiscard]] std::vector<std::int64_t> tombs_at(std::int32_t cell, std::int64_t year) const;
    // (r3) A ruler's tomb: its settlement (6.5); else 0. Decided at load from
    // the tomb's figure; an index from from_rows (no figures) reads every
    // tomb's settlement.
    [[nodiscard]] std::int64_t burial_settlement(std::int64_t site) const;
    [[nodiscard]] const DungeonRow* dungeon(std::int64_t site) const noexcept;
    [[nodiscard]] const std::vector<DungeonRow>& dungeons() const noexcept { return dungeons_; }
    [[nodiscard]] const std::vector<EventSiteRow>& links() const noexcept { return links_; }
    [[nodiscard]] std::vector<EventSiteRow> of_event(std::int64_t event) const;
    [[nodiscard]] std::vector<EventSiteRow> of_site(std::int64_t site) const;
    // The battlefield (kind 11) of a battle; 0 none.
    [[nodiscard]] std::int64_t battlefield_of(std::int64_t battle) const;
    // 7.1: rest(f); 0 none.
    [[nodiscard]] std::int64_t resting_place(std::int64_t figure) const;
    // P6-04a 13: the rows of dungeon_prize, ascending id; those of a site in
    // rank order (ascending id); one by id (null none); the site whose
    // artifact prize an artifact is (0 none).
    [[nodiscard]] const std::vector<PrizeRow>& prizes() const noexcept { return prizes_; }
    [[nodiscard]] std::vector<const PrizeRow*> prizes_of(std::int64_t site) const;
    [[nodiscard]] const PrizeRow* prize(std::int64_t id) const;
    [[nodiscard]] std::int64_t dungeon_of_artifact(std::int64_t artifact) const;
    // The map side (0 for an index with no rows).
    [[nodiscard]] std::int32_t map_size() const noexcept { return n_; }
    // P6-05 15.2: the cell of a settlement (the burial ground's town), read
    // at load from the history's settlements; none for an unknown id or an
    // index without them (from_rows, until set_settlement_cells).
    [[nodiscard]] std::optional<std::array<std::int64_t, 2>> settlement_cell(std::int64_t settlement) const;
    // A test and viewer seam: the (settlement, x, y) cells, any order.
    void set_settlement_cells(std::vector<std::array<std::int64_t, 3>> cells);

private:
    std::vector<SiteRow> rows_;
    std::vector<DungeonRow> dungeons_;
    std::vector<EventSiteRow> links_;                            // ascending (event, site)
    std::vector<PrizeRow> prizes_;                               // ascending id
    std::vector<std::pair<std::int64_t, std::size_t>> prize_by_site_;      // (site, prize index), ascending
    std::vector<std::pair<std::int64_t, std::int64_t>> artifact_site_;    // (artifact, site), ascending
    std::vector<std::pair<std::int64_t, std::size_t>> by_site_;  // (site, link index), ascending
    std::vector<std::pair<std::int32_t, std::int64_t>> by_cell_; // (cell, id), ascending
    std::vector<std::pair<std::int64_t, std::int64_t>> resting_; // (figure, site), ascending
    std::vector<std::pair<std::int64_t, std::int64_t>> burial_;  // (tomb, settlement), ascending
    std::vector<std::array<std::int64_t, 3>> settlement_cells_;   // (settlement, x, y), ascending
    std::int32_t n_ = 0;
    bool has_layouts_ = false;
};

// 13: the words of the codes. site_kind_word: 11 "battlefield", 12 "barrow",
// 13 "tomb", 14 "grave", 15 "ruin", (P6-04a) 16 "den"; history's kinds 1 to 10 as their words
// ("lair", "outpost", "mine", "tower", "shrine", "temple", "sanctum", "guild
// house", "order seat", "harbour"); "" otherwise.
[[nodiscard]] std::string_view site_kind_word(int kind) noexcept;
[[nodiscard]] std::string_view dungeon_origin_word(int origin) noexcept;
[[nodiscard]] std::string_view inhabitant_word(int type) noexcept;
[[nodiscard]] std::string_view goal_word(int type) noexcept;
// P6-04a 13: "artifact", "hoard", "item", "cache"; "arms", "armour",
// "regalia", "relic", "staff"; "" (0), "fine", "rare", "masterwork"; "coin",
// "jewels", "plate", "ore", "offerings"; "" otherwise.
[[nodiscard]] std::string_view prize_kind_word(int kind) noexcept;
[[nodiscard]] std::string_view item_class_word(int c) noexcept;
[[nodiscard]] std::string_view quality_word(int q) noexcept;
[[nodiscard]] std::string_view cache_word(int k) noexcept;

// P6-04 15 (P6-04a 15): the section [derived_sites] of the world report v7.
[[nodiscard]] db::Result<std::string> derived_sites_section(const db::WorldReader& world);

}  // namespace worldgen::inspect
