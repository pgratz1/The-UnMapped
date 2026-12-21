#pragma once

// P6-08a 14.2: the reader of the tables creature_kind, creature_rule and
// creature_place (the creatures of place). Sorted vectors only.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

class SiteIndex;
class LandMoodIndex;
class RoadIndex;
class RockIndex;
class PlanIndex;

struct CreatureKindRow {
    std::int64_t id = 0;
    std::string key, name, plural, noun;
    int nature = 0, temper = 0;
    std::int64_t might = 0;
    int group_min = 0, group_max = 0, world_max = 0;
    int quest = 0;  // [r2] 0 none .. 4 token
    friend bool operator==(const CreatureKindRow&, const CreatureKindRow&) = default;
};

struct CreatureRuleRow {
    std::int64_t kind = 0;
    int seq = 0, anchor = 0, weight = 0;
    std::int64_t biomes = 0;
    int height_min = 0, height_max = 0, rock = 0, timber_min = 0, water = 0, mood = 0, focus = 0, camp = 0, profane = 0;
    std::int64_t prize = 0, strength_min = 0;
    int min_cells = 0;
    std::int64_t sources = 0;  // [r2] bit s for mood source s
    friend bool operator==(const CreatureRuleRow&, const CreatureRuleRow&) = default;
};

struct CreaturePlaceRow {
    std::int64_t id = 0, kind = 0;
    int role = 0, anchor = 0, rule = 0;
    std::int64_t site = 0, ref = 0, region = 0;
    std::int32_t x = 0, y = 0;
    int count = 0;
    std::int64_t event = 0, mood = 0;
    int floor = 0;
    friend bool operator==(const CreaturePlaceRow&, const CreaturePlaceRow&) = default;
};

// type: 0 none; 1..7 the dungeon's inhabitant_type with its inhabitant; 8 a
// creature place id.
struct Occupant {
    int type = 0;
    std::int64_t id = 0;
    friend bool operator==(const Occupant&, const Occupant&) = default;
};

// The facts of a place's text (14.3) read at load: the cell's biome name,
// h_m and rock character code + 1 (0 none), the tenant a successor followed
// (a beast plural or a drawn monster noun) and a shrine's profane value;
// [r2] the role phrase and the mood phrase of 14.3, with names resolved.
struct CreaturePlaceText {
    std::string biome;
    int height_m = 0, rock = 0;
    std::string after;
    int profane = 0;
    std::string role_phrase, mood_phrase;
    friend bool operator==(const CreaturePlaceText&, const CreaturePlaceText&) = default;
};

class CreatureIndex {
public:
    // Reads the three tables and the meta keys of 13.3, and runs
    // land_mood_tables_problem then creature_tables_problem (corrupt_layer;
    // meta_value_invalid for a missing or invalid key). history may be null
    // only when the tables are empty; the other indices are not read (the
    // inputs are read from the world, as the stage reads them).
    [[nodiscard]] static db::Result<CreatureIndex> load(const db::WorldReader& world,
                                                        const history::LoadedHistory* history, const SiteIndex* sites,
                                                        const LandMoodIndex* moods, const RoadIndex* roads,
                                                        const RockIndex* rock, const PlanIndex* plans);
    [[nodiscard]] bool has_creatures() const noexcept { return has_creatures_; }
    [[nodiscard]] const std::vector<CreatureKindRow>& kinds() const noexcept { return kinds_; }
    [[nodiscard]] const CreatureKindRow* kind(std::int64_t id) const noexcept;
    [[nodiscard]] std::vector<const CreatureRuleRow*> rules_of(std::int64_t kind) const;
    [[nodiscard]] const CreatureRuleRow* rule(std::int64_t kind, int seq) const noexcept;
    [[nodiscard]] const std::vector<CreaturePlaceRow>& places() const noexcept { return places_; }
    [[nodiscard]] const CreaturePlaceRow* place(std::int64_t id) const noexcept;
    [[nodiscard]] const CreaturePlaceRow* of_site(std::int64_t site) const noexcept;
    [[nodiscard]] std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y) const;
    [[nodiscard]] std::vector<std::int64_t> in_region(std::int64_t region) const;
    [[nodiscard]] std::vector<std::int64_t> of_kind(std::int64_t kind) const;
    // [r2] places of friendly kinds, ascending id (1 or 2).
    [[nodiscard]] std::vector<std::int64_t> friendly() const;
    // A tenant or successor place, else the dungeon's inhabitant, else none.
    [[nodiscard]] Occupant occupant_of(std::int64_t site) const;
    // The text facts of a place (null in a from_rows index or for no place).
    [[nodiscard]] const CreaturePlaceText* place_text(std::int64_t id) const noexcept;
    // 14.2: the year from which a place is shown, the latest of its event's
    // year and its site's origin_year (0 in a from_rows index or for no place).
    [[nodiscard]] std::int64_t shown_from(std::int64_t id) const noexcept;

    // For tests and the viewer: an index over given rows (sorted by id);
    // dungeons ascending site.
    [[nodiscard]] static CreatureIndex from_rows(std::vector<CreatureKindRow> kinds, std::vector<CreatureRuleRow> rules,
                                                 std::vector<CreaturePlaceRow> places,
                                                 std::vector<db::DungeonTableRow> dungeons);

private:
    bool has_creatures_ = false;
    std::vector<CreatureKindRow> kinds_;
    std::vector<CreatureRuleRow> rules_;
    std::vector<CreaturePlaceRow> places_;
    std::vector<db::DungeonTableRow> dungeons_;
    std::vector<CreaturePlaceText> texts_;  // per place, in place order (empty in from_rows)
    std::vector<std::int64_t> from_years_;   // per place, in place order (empty in from_rows)
};

[[nodiscard]] std::string_view creature_nature_word(int nature) noexcept;
[[nodiscard]] std::string_view creature_temper_word(int temper) noexcept;
[[nodiscard]] std::string_view creature_anchor_word(int anchor) noexcept;
[[nodiscard]] std::string_view creature_role_word(int role) noexcept;
[[nodiscard]] std::string_view creature_quest_word(int quest) noexcept;  // [r2] "none" .. "token" (0 .. 4)
// 14.3 [r2]. The names are resolved when the index is loaded from a world
// (CreaturePlaceText); an index built by from_rows gives the phrases without
// names. The four-argument form is kept for the viewer; the six-argument form
// of the spec gives the same text.
[[nodiscard]] std::string creature_why_text(const CreatureIndex& creatures, const SiteIndex& sites,
                                            const LandMoodIndex& moods, const CreaturePlaceRow& place);
[[nodiscard]] std::string creature_why_text(const CreatureIndex& creatures, const SiteIndex& sites,
                                            const LandMoodIndex& moods, const RoadIndex& roads,
                                            const history::LoadedHistory& history, const CreaturePlaceRow& place);

// P6-08a 17: the section [creatures] of a world whose meta.stages holds
// creatures.
[[nodiscard]] db::Result<std::string> creatures_section(const db::WorldReader& world);
// [r2] 17.1: the text of `report --creatures` ("# worldgen creatures v1", then
// one line "p<id> <x>,<y> <why text>" per place).
[[nodiscard]] db::Result<std::string> creatures_listing(const db::WorldReader& world);

}  // namespace worldgen::inspect
