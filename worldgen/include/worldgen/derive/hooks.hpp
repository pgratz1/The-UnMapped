#pragma once

// P6-07 quest hooks and placed chronicles (spec docs/specs/p6-07-quest-hooks.md):
// the pure rules of the derivation stage `hooks`. From the frozen record at
// the end year E it derives (a) the placed chronicles (a realm's annals, an
// order's roll of battles; table chronicle) and (b) the quest hooks (one row
// per matter the end state leaves open, from twenty-five compiled templates;
// tables quest_hook and quest_hook_param), with the echo of the templates
// (quest_template, quest_template_param). Nothing here changes a row of any
// other table.
//
// Determinism (17): no draw and no stream; integer arithmetic only (squared
// distances in int64, the core's isqrt); every scan in ascending id of a
// table in key order, every choice ending in an id; sorted vectors and
// id-keyed ordered maps only; nothing depends on pointer values.

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::derive {

// 4.1, 4.2: chronicle.kind and chronicle.state.
inline constexpr std::int64_t CHRONICLE_ANNALS = 1;
inline constexpr std::int64_t CHRONICLE_ROLL = 2;
inline constexpr std::int64_t CHRONICLE_KEPT = 1;
inline constexpr std::int64_t CHRONICLE_LEFT = 2;
inline constexpr std::int64_t CHRONICLE_PLUNDERED = 3;
inline constexpr std::int64_t CHRONICLE_CARRIED = 4;

// 5.1: the type codes this stage adds to history's entity codes 1 to 10.
inline constexpr std::int64_t HOOK_TYPE_ROAD = 11;
inline constexpr std::int64_t HOOK_TYPE_CHRONICLE = 12;
inline constexpr std::int64_t HOOK_TYPE_CREATURE = 13;  // [r2] P6-08a 12a.2: creature_place.id
inline constexpr std::int64_t PARAM_TYPE_EVENT = 20;
inline constexpr std::int64_t PARAM_TYPE_PRIZE = 21;
inline constexpr std::int64_t PARAM_TYPE_BOOK = 22;
inline constexpr std::int64_t PARAM_TYPE_COPY = 23;

// 6.1: the number of compiled templates ([r2] P6-08a 12a: 26, with T26
// creature_sought); the classes (quest_template.class).
inline constexpr int HOOK_TEMPLATE_COUNT = 26;
inline constexpr int HOOK_TEMPLATE_CREATURE = 26;
inline constexpr int HOOK_CLASS_READY = 1;
inline constexpr int HOOK_CLASS_TENSION = 2;
inline constexpr int HOOK_CLASS_PRIZE = 3;

// 6.1: one parameter of a template (seq is its index + 1).
struct HookParamDef {
    std::string_view key;
    std::int64_t type = 0;
};
// 6.1: one compiled template. target_type 0: the type varies with the row.
struct HookTemplate {
    int number = 0;
    std::string_view key;
    int cls = 0;
    std::int64_t target_type = 0;
    std::span<const HookParamDef> params;
};
// The compiled catalogue, ascending number 1 to 26.
[[nodiscard]] std::span<const HookTemplate> hook_templates() noexcept;
// The template of that number or key; null none.
[[nodiscard]] const HookTemplate* hook_template(int number) noexcept;
[[nodiscard]] const HookTemplate* hook_template(std::string_view key) noexcept;

// 8.1: the data of one template (data kind quest_hook), as the stage reads it
// from the content and the reader from quest_template.
struct HookTemplateData {
    int number = 0;
    std::string title, form;
    std::int64_t cap = 0;
    friend bool operator==(const HookTemplateData&, const HookTemplateData&) = default;
};
// The twenty-six templates' data, ascending number; FatalError "hooks:
// template <key> has no data" when the content lacks one.
[[nodiscard]] std::vector<HookTemplateData> hook_template_data_from(const data::ContentSet& content);
// 8.1: the four form words.
[[nodiscard]] bool hook_form_valid(std::string_view form) noexcept;
// 8.1: a title of 1 to 48 printable ASCII bytes.
[[nodiscard]] bool hook_title_valid(std::string_view title) noexcept;

// 8.2: tuning derive.hooks; the defaults equal the shipped file.
struct HooksTuning {
    std::int64_t annals = 1;
    std::int64_t annals_min_years = 100;
    std::int64_t rolls = 1;
    std::int64_t roll_min_battles = 1;
    std::int64_t plunder = 1;
    std::int64_t near_cells = 128;
    std::int64_t claim_years = 500;
    std::int64_t floor = 1;
    std::int64_t floor_hooks = 10;
    std::int64_t floor_templates = 4;
    // P6-07b 7.2: the hook polish; each absent from a data file (and from
    // meta) = 0, the 0.51.0 rule.
    std::int64_t relic_cast_out_cult = 1;
    std::int64_t lair_raid_first = 1;
    std::int64_t road_one_per_ruin = 1;
    std::int64_t faction_cap = 3;
    std::int64_t books_oldest_first = 1;
    friend bool operator==(const HooksTuning&, const HooksTuning&) = default;
};
// late: a field of P6-07b 7.2 (absent = 0, its meta key may be missing).
struct HooksField {
    std::string_view name;
    std::int64_t min = 0, max = 1;
    std::int64_t HooksTuning::*member = nullptr;
    bool late = false;
};
// The fifteen fields in the table's order (P6-07 8.2, then P6-07b 7.2).
[[nodiscard]] std::span<const HooksField> hooks_fields() noexcept;
// The definition derive.hooks of the content; FatalError when absent.
[[nodiscard]] HooksTuning hooks_tuning_from(const data::ContentSet& content);

// 9.3: the meta keys.
inline constexpr std::string_view META_HOOKS_PREFIX = "hooks.";
inline constexpr std::string_view META_CHRONICLES_NO_PLACE = "chronicles.no_place";
inline constexpr std::string_view META_CHRONICLES_SURVIVED = "chronicles.survived";
inline constexpr std::string_view META_HOOKS_CAPPED = "hooks.capped";
inline constexpr std::string_view META_HOOKS_FALLBACK = "hooks.fallback";
inline constexpr std::string_view META_HOOKS_FLOOR_ADDED = "hooks.floor_added";
inline constexpr std::string_view META_HOOKS_FLOOR_SHORT = "hooks.floor_short";
inline constexpr std::string_view META_HOOKS_SKIPPED = "hooks.skipped";
inline constexpr std::string_view META_HOOKS_VARIETY_SHORT = "hooks.variety_short";
// The twenty-three keys in key (byte) order, as the stage writes them.
[[nodiscard]] std::vector<std::string> hooks_meta_keys();

// 9.3 and 12 C1, H1: the tuning and the counts echoed in meta (meta(key)
// gives the text of a key, nullopt when absent). bad_tuning_key names the
// first key (key order) of the two chronicles counts and the ten fields that
// is missing, not canonical or out of range (C1); bad_count_key the first of
// the six hooks counts (H1).
struct HooksMeta {
    HooksTuning tuning;
    std::int64_t no_place = 0, survived = 0;
    std::int64_t capped = 0, fallback = 0, floor_added = 0, floor_short = 0, skipped = 0, variety_short = 0;
    std::optional<std::string> bad_tuning_key, bad_count_key;
};
namespace hooks_detail {
[[nodiscard]] std::optional<std::int64_t> parse_meta_value(const std::optional<std::string>& text, std::int64_t min,
                                                           std::int64_t max);
[[nodiscard]] bool is_count_key(std::string_view key) noexcept;
void set_meta_field(HooksMeta& m, std::string_view key, std::int64_t v);
[[nodiscard]] std::pair<std::int64_t, std::int64_t> meta_range(std::string_view key);
// P6-07b 9.2 C1: a key of the five late fields, which may be missing (reads 0).
[[nodiscard]] bool is_late_key(std::string_view key) noexcept;
// P6-07b 6.7 A7: the field name of a key "hooks.<field>"; FatalError for a key without the prefix.
[[nodiscard]] std::string_view field_of_key(std::string_view key);
}  // namespace hooks_detail
template <class MetaFn>
[[nodiscard]] HooksMeta hooks_meta_from(const MetaFn& meta) {
    HooksMeta r;
    for (const std::string& key : hooks_meta_keys()) {
        const bool count = hooks_detail::is_count_key(key);
        std::optional<std::string>& bad = count ? r.bad_count_key : r.bad_tuning_key;
        if (bad) {
            continue;
        }
        const auto [lo, hi] = hooks_detail::meta_range(key);
        const std::optional<std::string> text = meta(key);
        if (!text && hooks_detail::is_late_key(key)) {  // P6-07b 9.2 C1: missing reads 0
            hooks_detail::set_meta_field(r, key, 0);
            continue;
        }
        const std::optional<std::int64_t> v = hooks_detail::parse_meta_value(text, lo, hi);
        if (!v) {
            bad = key;
            continue;
        }
        hooks_detail::set_meta_field(r, key, *v);
    }
    return r;
}

// Everything the rules read (3), rows in key order (ascending id; event
// participants ascending (event, seq), values (event, seq), causes (event,
// cause), holdings (artifact, seq), region control (region, from_year),
// dungeons ascending site; relations in table order). resting: (figure,
// rest(f)) of P6-04 7.1 for every figure with one, ascending figure.
// templates: the twenty-five templates' data, ascending number. end_year: E.
struct HooksInput {
    std::int64_t end_year = 0;
    std::span<const db::RegionRow> regions;
    std::span<const db::RaceRow> races;
    std::span<const db::GodRow> gods;
    std::span<const db::CivilizationRow> civilizations;
    std::span<const db::SettlementRow> settlements;
    std::span<const db::FigureRow> figures;
    std::span<const db::BookRow> books;
    std::span<const db::FactionRow> factions;
    std::span<const db::GuildKindRow> guild_kinds;
    std::span<const db::MonsterRow> monsters;
    std::span<const db::MonsterKindRow> monster_kinds;
    std::span<const db::ArtifactRow> artifacts;
    std::span<const db::ArtifactKindRow> artifact_kinds;
    std::span<const db::ArtifactHoldingRow> artifact_holdings;
    std::span<const db::SiteRow> sites;
    std::span<const db::DerivedSiteRow> derived_sites;
    std::span<const db::EventRow> events;
    std::span<const db::EventParticipantRow> event_participants;
    std::span<const db::EventValueRow> event_values;
    std::span<const db::EventCauseRow> event_causes;
    std::span<const db::RelationRow> relations;
    std::span<const db::RegionControlRow> region_control;
    std::span<const db::RoadTableRow> roads;
    std::span<const db::DungeonTableRow> dungeons;
    std::span<const db::DungeonPrizeRow> dungeon_prizes;
    std::span<const db::SpellbookTableRow> spellbooks;
    std::span<const std::pair<std::int64_t, std::int64_t>> resting;
    std::span<const HookTemplateData> templates;
    // [r2] P6-08a 12a.1: the creature kinds and places (ascending id).
    std::span<const db::CreatureKindTableRow> creature_kinds;
    std::span<const db::CreaturePlaceTableRow> creature_places;
};
// P6-07b 6.7 A3: an O(n) pass refusing a span out of key order (figure,
// faction, monster, monster_kind, artifact, artifact_holding grouped by
// artifact, artifact_kind, book, region, race, god, road, dungeon,
// dungeon_prize, spellbook, event_value); FatalError "hooks: input <table>
// rows are not in key order". Run before the first lookup, after
// check_place_world, by the stage and the reader.
void check_hooks_input(const HooksInput& input);

// 4: the chronicles (ids 1, 2, ... ascending (kind, subject)), the rolls with
// no place and the chronicles that survived in a ruin.
struct ChroniclesResult {
    std::vector<db::ChronicleRow> rows;
    std::int64_t no_place = 0;
    std::int64_t survived = 0;
};
[[nodiscard]] ChroniclesResult derive_chronicles(const HooksInput& input, const HooksTuning& t);

// 6, 7: the hooks (ids 1, 2, ... ascending (template, target_type,
// target_id, giver_type, giver_id)), their params (ascending (hook, seq)) and
// the six counts of 9.3. regular_rows and regular_templates: n and K after
// 7.1 (before the floor), for the reader's check H7.
struct HooksResult {
    std::vector<db::QuestHookRow> rows;
    std::vector<db::QuestHookParamRow> params;
    std::int64_t capped = 0, fallback = 0, floor_added = 0, floor_short = 0, skipped = 0, variety_short = 0;
    std::int64_t regular_rows = 0, regular_templates = 0;
};
[[nodiscard]] HooksResult derive_hooks(const HooksInput& input, const ChroniclesResult& chronicles,
                                       const HooksTuning& t);

// 9.2: the quest_template and quest_template_param rows of the templates'
// data, as the stage writes them.
[[nodiscard]] std::vector<db::QuestTemplateRow> quest_template_rows(std::span<const HookTemplateData> templates);
[[nodiscard]] std::vector<db::QuestTemplateParamRow> quest_template_param_rows();

// 2: the sites a hook points at (its site, a site target, a site parameter,
// a chronicle target's site), ascending, no repeats. params: the hook's
// params in seq order; chronicles: ascending id.
[[nodiscard]] std::vector<std::int64_t> hook_points_at(const db::QuestHookRow& row,
                                                       std::span<const std::int64_t> params,
                                                       std::span<const db::ChronicleRow> chronicles);

// 12: the reader checks. world.ran: meta.stages holds hooks; meta from meta
// (C1 and H1 are the loader's, before this). input may be null only when the
// tables are empty (then the reference checks of C3 and H4 fail).
struct HookCheckWorld {
    bool ran = false;
    HooksMeta meta;
};
// C0, C2 to C6, the first failure returned.
[[nodiscard]] std::optional<std::string> chronicle_tables_problem(std::span<const db::ChronicleRow> rows,
                                                                  const HookCheckWorld& world,
                                                                  const HooksInput* input);
// H0, H2 to H9, the first failure returned. input->templates must be the data
// of the quest_template rows (title, form, cap; ascending number) when H2
// passes; chronicles: the chronicle rows (checked).
struct HookTables {
    std::span<const db::QuestTemplateRow> templates;
    std::span<const db::QuestTemplateParamRow> template_params;
    std::span<const db::QuestHookRow> hooks;
    std::span<const db::QuestHookParamRow> params;
};
[[nodiscard]] std::optional<std::string> hook_tables_problem(const HookTables& tables, const HookCheckWorld& world,
                                                             const HooksInput* input,
                                                             std::span<const db::ChronicleRow> chronicles);

}  // namespace worldgen::derive
