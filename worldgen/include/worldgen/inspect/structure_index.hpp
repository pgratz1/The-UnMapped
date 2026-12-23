#pragma once

// P6-09 18: the one reader of the nine structure tables (schema 35). Every
// consumer (report, render, the viewer, the 3D track, later hooks) reads
// through StructureIndex. load runs the reader checks ST0 to ST13 and reads
// no layer; verify also runs ST14, the recomputation.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/derive/structures.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/plan_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

struct StructureRow {
    std::int64_t id = 0;
    int type = 0, family = 0, owner_type = 0;
    std::int64_t owner_id = 0, parent = 0;
    int parent_room = 0;
    std::int64_t plan = 0;
    int part = 0;
    std::int64_t race = 0;
    std::int32_t anchor_x = 0, anchor_y = 0, unit = 0, eu = 0, ev = 0;
    int facing = 0, entry = 0, hidden = 0;
    std::int64_t road = 0;
    int state = 0, decay = 0, storeys_lost = 0, shape = 0, descent = 0, storey_dm = 0, scale = 0, stone = 0, veil = 0,
        veil_welcome = 0, great = 0, catacomb = 0;
    std::int64_t layout_seed = 0;
};
struct StructureSiteRow {
    std::int64_t site = 0, structure = 0;
    int role = 0;
    std::int64_t plan = 0;
    int part = 0;
};
struct StructureLevel {
    std::int64_t structure = 0;
    int level = 0, kind = 0, ordinal = 0, floor_dm = 0;
    std::int64_t event = 0;
};
struct StructureRoom {
    std::int64_t structure = 0;
    int seq = 0, level = 0, role = 0, state = 0;
    std::int32_t u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    std::int64_t site = 0;
    int part = 0, lots = 0;
    std::vector<PlanPoint> outline;  // empty: the rectangle
};
struct StructureLink {
    std::int64_t structure = 0;
    int seq = 0, kind = 0, state = 0, level = 0, to_level = 0, a = 0, b = 0;
    std::int64_t to_structure = 0;
    int to_room = 0, width = 0, part = 0;
    std::vector<PlanPoint> points;
};
struct StructureItem {
    std::int64_t structure = 0;
    int seq = 0, room = 0, kind = 0;
    std::int64_t ref = 0;
};

class StructureIndex {
public:
    // Runs ST0 to ST13 and returns the first error (corrupt_layer;
    // meta_value_invalid for a missing or non-canonical meta key). history
    // may be null only when the world did not run structures. The site and
    // plan indices are not needed and may be null.
    [[nodiscard]] static db::Result<StructureIndex> load(const db::WorldReader& world,
                                                         const history::LoadedHistory* history,
                                                         const SiteIndex* sites = nullptr,
                                                         const PlanIndex* plans = nullptr);
    // ST14: the recomputation (reads the layers).
    [[nodiscard]] db::Status verify(const db::WorldReader& world, const history::LoadedHistory* history);

    [[nodiscard]] bool has_structures() const noexcept { return has_; }
    [[nodiscard]] const std::vector<StructureRow>& rows() const noexcept { return rows_; }  // ascending id
    [[nodiscard]] const StructureRow* row(std::int64_t id) const noexcept;
    [[nodiscard]] const std::vector<StructureSiteRow>& site_rows() const noexcept { return sites_; }
    [[nodiscard]] const StructureSiteRow* of_site(std::int64_t site) const noexcept;
    [[nodiscard]] const StructureRow* structure_of_site(std::int64_t site) const noexcept;
    [[nodiscard]] const StructureRow* hold_of(std::int64_t settlement) const noexcept;
    [[nodiscard]] std::vector<std::int64_t> children(std::int64_t id) const;
    [[nodiscard]] std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y) const;
    [[nodiscard]] std::span<const StructureLevel> levels(std::int64_t id) const noexcept;  // ascending level
    [[nodiscard]] std::span<const StructureRoom> rooms(std::int64_t id) const noexcept;    // seq order
    [[nodiscard]] std::span<const StructureLink> links(std::int64_t id) const noexcept;
    [[nodiscard]] std::span<const StructureItem> items(std::int64_t id) const noexcept;
    [[nodiscard]] const StructureRoom* room_of_item(std::int64_t id, int kind, std::int64_t ref) const noexcept;
    [[nodiscard]] const StructureRoom* goal_room(std::int64_t site) const noexcept;  // 11; nullptr none
    [[nodiscard]] const StructureRoom* occupant_room(std::int64_t site) const noexcept;
    [[nodiscard]] int tree_link(std::int64_t id, int room) const;  // 12.3; 0 when the room has none
    [[nodiscard]] bool level_rough(std::int64_t id, int level) const noexcept;  // 4.3
    [[nodiscard]] std::vector<int> burrows(std::int64_t id) const;  // link seqs of kind 8
    // (structure, link seq) of the burrows from neighbours into this one.
    [[nodiscard]] std::vector<std::pair<std::int64_t, int>> burrows_into(std::int64_t id) const;
    [[nodiscard]] bool digs(int occupant_type, std::int64_t occupant_id) const noexcept;
    [[nodiscard]] PlanPoint entrance_metres(std::int64_t id) const noexcept;  // map metres of En
    [[nodiscard]] int room_count(std::int64_t id) const noexcept;  // every role but 15 junction
    [[nodiscard]] int main_levels(std::int64_t id) const noexcept;
    [[nodiscard]] bool has_dungeon_row(std::int64_t id) const noexcept;  // the owner site has a dungeon row
    [[nodiscard]] const std::vector<derive::StructureKit>& kits() const noexcept { return kits_; }
    [[nodiscard]] const std::vector<derive::StructureStyle>& styles() const noexcept { return styles_; }
    [[nodiscard]] const derive::StructuresCounters& counters() const noexcept { return counters_; }

private:
    [[nodiscard]] static db::Result<StructureIndex> load_checked(const db::WorldReader& world,
                                                                 const history::LoadedHistory* history, bool recompute);
    struct Range {
        std::size_t level0 = 0, level1 = 0, room0 = 0, room1 = 0, link0 = 0, link1 = 0, item0 = 0, item1 = 0;
    };
    bool has_ = false;
    std::vector<StructureRow> rows_;
    std::vector<StructureSiteRow> sites_;
    std::vector<StructureLevel> levels_;
    std::vector<StructureRoom> rooms_;
    std::vector<StructureLink> links_;
    std::vector<StructureItem> items_;
    std::vector<Range> ranges_;                                       // by id - 1
    std::vector<std::pair<std::int64_t, std::pair<std::int64_t, int>>> goal_, occupant_;  // site -> (structure, room)
    std::vector<char> has_row_;                                       // by id - 1
    std::vector<db::StructureDiggerRow> diggers_;
    std::vector<std::pair<std::int64_t, std::int64_t>> monster_kind_, place_kind_;
    std::vector<derive::StructureKit> kits_;
    std::vector<derive::StructureStyle> styles_;
    derive::StructuresCounters counters_;
};

[[nodiscard]] std::string_view structure_type_word(int type) noexcept;
[[nodiscard]] std::string_view structure_family_word(int family) noexcept;
[[nodiscard]] std::string_view structure_state_word(int state) noexcept;
[[nodiscard]] std::string_view structure_shape_word(int shape) noexcept;
[[nodiscard]] std::string_view structure_entry_word(int entry) noexcept;
[[nodiscard]] std::string_view structure_level_word(int kind) noexcept;
[[nodiscard]] std::string_view structure_room_word(int role) noexcept;
[[nodiscard]] std::string_view structure_room_state_word(int state) noexcept;
[[nodiscard]] std::string_view structure_link_word(int kind) noexcept;
[[nodiscard]] std::string_view structure_link_state_word(int state) noexcept;
[[nodiscard]] std::string_view structure_item_word(int kind) noexcept;
// "dwarf mine, hewn rock, 4 levels, 9 workings, sealed gate, abandoned, old".
[[nodiscard]] std::string structure_text(const StructureRow& row, const StructureIndex& index);

// 21: the block [structures] of the world report (empty text for a world
// without the stage). Runs load and verify.
[[nodiscard]] db::Result<std::string> structures_section(const db::WorldReader& world);

// 22: the picture of one structure. level_or_all: a level index, or
// STRUCTURE_ALL_LEVELS. scale: pixels per metre, 1 to 32. An unknown id or
// level gives an empty picture. Round 2 (R2-4): with a plan index, a hold's
// hall and quarter rooms (part > 0) on the drawn level take the shape of their
// plan part (a plot its polygon, a gallery its line at its width); without
// one they are their rectangles. The default scale is the largest whole scale
// at which the picture is at most 1600 px wide and 1200 px high, 1 to 32.
inline constexpr int STRUCTURE_ALL_LEVELS = 1000;
inline constexpr int MIN_STRUCTURE_SCALE = 1, MAX_STRUCTURE_SCALE = 32;
inline constexpr std::int64_t STRUCTURE_PICTURE_MAX_WIDTH = 1600, STRUCTURE_PICTURE_MAX_HEIGHT = 1200;
struct StructurePicture {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};
[[nodiscard]] int structure_default_scale(const StructureIndex& index, std::int64_t id, int level_or_all);
[[nodiscard]] StructurePicture render_structure(const StructureIndex& index, std::int64_t id, int level_or_all,
                                                int scale, const PlanIndex* plans = nullptr);

}  // namespace worldgen::inspect
