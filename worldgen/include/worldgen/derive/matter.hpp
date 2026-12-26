#pragma once

// P6-09b the great matter (spec docs/specs/p6-09b-great-matter.md): the pure
// rules of the derivation stage `matter`, the last stage. From the frozen
// record at the end year E and the derived tables it chooses the world's
// great matter (rank 1) and up to lesser_max lesser matters from a closed
// list of eleven kinds (and two floor kinds on the ladder of 7.2), and
// stores each as a record of places, actors, events and keys, with the tie
// between the great matter and the world's great dungeons and a link table
// to the quest hooks. Nothing here changes a row of any earlier table.
//
// Determinism (21): no draw, no stream and no seed; integer arithmetic only
// (int64 sums and products, division on non-negative operands only); every
// scan in ascending key of its table, every choice a minimum over a total
// integer key ending in an id; sets are sorted vectors or ordered maps;
// nothing depends on pointer values. The stage and the reader call the one
// implementation derive_matters.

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
#include "worldgen/derive/hooks.hpp"

namespace worldgen::derive {

// 5: the number of kinds (K1 to K11 regular, K12 and K13 floor kinds).
inline constexpr int MATTER_KIND_COUNT = 13;
inline constexpr int MATTER_KIND_HORROR_AWAKE = 1;
inline constexpr int MATTER_KIND_HORROR_SEALED = 2;
inline constexpr int MATTER_KIND_DARK_RELIC = 3;
inline constexpr int MATTER_KIND_HOARD_REGALIA = 4;
inline constexpr int MATTER_KIND_SCOURGE = 5;
inline constexpr int MATTER_KIND_LAST_REFUGE = 6;
inline constexpr int MATTER_KIND_FALLEN_REALM = 7;
inline constexpr int MATTER_KIND_LONG_WAR = 8;
inline constexpr int MATTER_KIND_DOMINION = 9;
inline constexpr int MATTER_KIND_HIDDEN_FAITH = 10;
inline constexpr int MATTER_KIND_BLIGHTED_LAND = 11;
inline constexpr int MATTER_KIND_GREAT_DELVE = 12;
inline constexpr int MATTER_KIND_ELDER_SEAT = 13;

// 4.3: matter.state.
inline constexpr int MATTER_STATE_AT_LARGE = 1;
inline constexpr int MATTER_STATE_CONTAINED = 2;
inline constexpr int MATTER_STATE_UNREDRESSED = 3;

// 8.1: matter_actor.role.
inline constexpr int MATTER_ROLE_THREAT = 1;
inline constexpr int MATTER_ROLE_BEARER = 2;
inline constexpr int MATTER_ROLE_HEIR = 3;
inline constexpr int MATTER_ROLE_WARDEN = 4;
inline constexpr int MATTER_ROLE_WITNESS = 5;
inline constexpr int MATTER_ROLE_PATRON = 6;
inline constexpr int MATTER_ROLE_FALLEN = 7;
inline constexpr int MATTER_ROLE_PEOPLE = 8;
inline constexpr int MATTER_ROLE_PARTY = 9;

// 9.1: matter_place.role; 4.4: matter_place.form.
inline constexpr int MATTER_PLACE_HEART = 1;
inline constexpr int MATTER_PLACE_APPROACH = 2;
inline constexpr int MATTER_PLACE_STRONGHOLD = 3;
inline constexpr int MATTER_PLACE_KEY = 4;
inline constexpr int MATTER_PLACE_RECORD = 5;
inline constexpr int MATTER_PLACE_SEAT = 6;
inline constexpr int MATTER_PLACE_SCAR = 7;
inline constexpr int MATTER_FORM_SITE = 1;
inline constexpr int MATTER_FORM_SETTLEMENT = 2;
inline constexpr int MATTER_FORM_REGION = 3;
inline constexpr int MATTER_FORM_CELL = 4;

// 11: matter_dungeon.tie (0 free); 12: matter_hook.tie.
inline constexpr int MATTER_TIE_FREE = 0;
inline constexpr int MATTER_TIE_HEART = 1;
inline constexpr int MATTER_TIE_KEY = 2;
inline constexpr int MATTER_TIE_NEAR = 3;
inline constexpr int MATTER_TIE_LAND = 4;
inline constexpr int MATTER_TIE_KIN = 5;
inline constexpr int MATTER_HOOK_SUBJECT = 1;
inline constexpr int MATTER_HOOK_ACTOR = 2;
inline constexpr int MATTER_HOOK_PLACE = 3;

// 10.2: matter_key.class.
inline constexpr int MATTER_KEY_BOUND = 1;
inline constexpr int MATTER_KEY_GREAT = 2;
inline constexpr int MATTER_KEY_FLOOR = 3;

// 0: the type code this stage adds (structure.id).
inline constexpr std::int64_t TYPE_STRUCTURE = 24;

// 10.4: the longest title and form, in bytes; the compiled fallback form.
inline constexpr std::size_t MATTER_TITLE_MAX = 96;
inline constexpr std::string_view MATTER_FALLBACK_FORM = "The Matter of {heart}";

// 5: one compiled kind.
struct MatterKind {
    int number = 0;
    std::string_view key;
    bool floor_only = false;
};
// The thirteen kinds, ascending number.
[[nodiscard]] std::span<const MatterKind> matter_kinds() noexcept;
// The kind of that number or key; null none.
[[nodiscard]] const MatterKind* matter_kind(int number) noexcept;
[[nodiscard]] const MatterKind* matter_kind(std::string_view key) noexcept;

// 13.1: the data of one kind (data kind matter), as the stage reads it from
// the content and the reader from matter_kind.
struct MatterKindData {
    std::string label;
    std::int64_t base = 0;
    std::int64_t enabled = 1;
    std::vector<std::string> forms;
    friend bool operator==(const MatterKindData&, const MatterKindData&) = default;
};
// The thirteen kinds' data, ascending number; FatalError "matter: kind <key>
// has no data" when the content lacks one.
[[nodiscard]] std::vector<MatterKindData> matter_kind_data_from(const data::ContentSet& content);
// 13.1: a label of 1 to 48 printable ASCII bytes.
[[nodiscard]] bool matter_label_valid(std::string_view label) noexcept;
// 13.1: why a form is not valid ("unbalanced braces", "unknown placeholder
// '<p>'", "holds '|'", "is empty or longer than 96 bytes"); nullopt valid.
[[nodiscard]] std::optional<std::string> matter_form_problem(std::string_view form);
// 13.1: the form uses no placeholder but {heart}.
[[nodiscard]] bool matter_form_heart_only(std::string_view form);
// 14.2: the forms joined by '|', and split again.
[[nodiscard]] std::string matter_forms_joined(std::span<const std::string> forms);
[[nodiscard]] std::vector<std::string> matter_forms_split(std::string_view joined);
// 14.2: the thirteen matter_kind rows of the data, as the stage writes them.
[[nodiscard]] std::vector<db::MatterKindRow> matter_kind_rows(std::span<const MatterKindData> kinds);

// 13.2: tuning derive.matter; the defaults equal the shipped file.
struct MatterTuning {
    std::int64_t enabled = 1;
    std::int64_t allow_unredressed = 1;
    std::int64_t worthy_score = 450;
    std::int64_t lesser_max = 3;
    std::int64_t lesser_min_score = 300;
    std::int64_t events_w = 10;
    std::int64_t events_cap = 200;
    std::int64_t realms_w = 40;
    std::int64_t realms_cap = 200;
    std::int64_t ruins_w = 60;
    std::int64_t ruins_cap = 240;
    std::int64_t span_cap = 100;
    std::int64_t bonus_cap = 300;
    std::int64_t relic_min_corruptions = 2;
    std::int64_t scourge_min_raids = 3;
    std::int64_t refuge_max_towns = 2;
    std::int64_t refuge_min_lost = 5;
    std::int64_t fallen_min_towns = 4;
    std::int64_t fallen_min_years = 800;
    std::int64_t fallen_window_years = 300;
    std::int64_t war_min_years = 150;
    std::int64_t dominion_min_vassals = 2;
    std::int64_t faith_min_towns = 1;
    std::int64_t blight_min_strength = 3;
    std::int64_t witness_max = 4;
    std::int64_t seats_max = 3;
    std::int64_t scars_max = 3;
    std::int64_t events_max = 12;
    std::int64_t keys_bound_max = 3;
    std::int64_t keys_floor = 2;
    std::int64_t great_reach_permille = 250;
    friend bool operator==(const MatterTuning&, const MatterTuning&) = default;
};
struct MatterField {
    std::string_view name;
    std::int64_t min = 0, max = 1;
    std::int64_t MatterTuning::*member = nullptr;
};
// The thirty-one fields in the table's order (13.2).
[[nodiscard]] std::span<const MatterField> matter_fields() noexcept;
// The definition derive.matter of the content; FatalError when absent.
[[nodiscard]] MatterTuning matter_tuning_from(const data::ContentSet& content);

// 14.3: the fifteen counts.
struct MatterCounts {
    std::int64_t candidates = 0, floor = 0, great_free = 0, great_keyless = 0, great_tied = 0, hooks = 0,
                 keys_short = 0, kind = 0, lesser = 0, margin = 0, score = 0, skipped = 0, thin = 0,
                 title_fallback = 0, widened = 0;
    friend bool operator==(const MatterCounts&, const MatterCounts&) = default;
};
struct MatterCountField {
    std::string_view name;
    std::int64_t MatterCounts::*member = nullptr;
};
// The fifteen counts in name order.
[[nodiscard]] std::span<const MatterCountField> matter_count_fields() noexcept;

inline constexpr std::string_view META_MATTER_PREFIX = "matter.";
// The forty-six keys in key (byte) order, as the stage writes them.
[[nodiscard]] std::vector<std::string> matter_meta_keys();
// The value of a key of matter_meta_keys() (0 for any other key).
struct MatterMeta {
    MatterTuning tuning;
    MatterCounts counts;
    std::optional<std::string> bad_key;  // GM1: the first key missing, not canonical or out of range
};
[[nodiscard]] std::int64_t matter_meta_value(const MatterMeta& m, std::string_view key);
namespace matter_detail {
void set_meta_field(MatterMeta& m, std::string_view key, std::int64_t v);
[[nodiscard]] std::pair<std::int64_t, std::int64_t> meta_range(std::string_view key);
}  // namespace matter_detail
template <class MetaFn>
[[nodiscard]] MatterMeta matter_meta_from(const MetaFn& meta) {
    MatterMeta r;
    for (const std::string& key : matter_meta_keys()) {
        const auto [lo, hi] = matter_detail::meta_range(key);
        const std::optional<std::int64_t> v = hooks_detail::parse_meta_value(meta(key), lo, hi);
        if (!v) {
            r.bad_key = key;
            return r;
        }
        matter_detail::set_meta_field(r, key, *v);
    }
    return r;
}

// Everything the rules read (2). world: the committed rows the hooks stage
// reads, in key order (its templates, roads, creature kinds and creature
// places are not read and may be empty). The further spans in key order:
// region names ascending (region, from_year); chronicles, land marks, quest
// hooks, structures ascending id; quest hook params ascending (hook, seq);
// quest template params ascending (template, seq) (spec 2: the committed
// quest_template_param rows give a hook parameter's type);
// structure sites ascending site; event sites in table order. kinds: the
// thirteen kinds' data, ascending number. great_first: meta structures.great
// (0 none). map_size: n. world.end_year: E.
struct MatterInput {
    HooksInput world;
    std::span<const db::RegionNameRow> region_names;
    std::span<const db::ChronicleRow> chronicles;
    std::span<const db::LandMarkTableRow> land_marks;
    std::span<const db::QuestHookRow> quest_hooks;
    std::span<const db::QuestHookParamRow> quest_hook_params;
    std::span<const db::QuestTemplateParamRow> quest_template_params;
    std::span<const db::StructureTableRow> structures;
    std::span<const db::StructureSiteTableRow> structure_sites;
    std::span<const db::EventSiteTableRow> event_sites;
    std::span<const MatterKindData> kinds;
    std::int64_t great_first = 0;
    std::int64_t map_size = 0;
};

// 7 to 12: the seven tables (matter_kind is matter_kind_rows) in their
// writing order (14.2) and the counts of 14.3.
struct MatterResult {
    std::vector<db::MatterRow> matters;
    std::vector<db::MatterPlaceRow> places;
    std::vector<db::MatterActorRow> actors;
    std::vector<db::MatterEventRow> events;
    std::vector<db::MatterKeyRow> keys;
    std::vector<db::MatterDungeonRow> dungeons;
    std::vector<db::MatterHookRow> hooks;
    MatterCounts counts;
    friend bool operator==(const MatterResult&, const MatterResult&) = default;
};
[[nodiscard]] MatterResult derive_matters(const MatterInput& input, const MatterTuning& tuning);

// A test seam (16): every candidate of K1 to K11 with its score, in the total
// order of 6 (S descending, kind, subject_type, subject); relaxed: with the
// relaxed thresholds of 7.2 step 2. heart_*: the heart (4.4).
struct MatterCandidate {
    int kind = 0, state = 0;
    std::int64_t subject_type = 0, subject = 0, score = 0, bonus = 0, event = 0;
    std::int64_t n_events = 0, n_realms = 0, n_ruins = 0, span = 0;
    int heart_form = 0;
    std::int64_t heart_site = 0, heart_settlement = 0, heart_region = 0, heart_x = 0, heart_y = 0;
    friend bool operator==(const MatterCandidate&, const MatterCandidate&) = default;
};
[[nodiscard]] std::vector<MatterCandidate> matter_candidates(const MatterInput& input, const MatterTuning& tuning,
                                                             bool relaxed);

// 15: the reader checks GM0 and GM2 to GM8 over the stored rows, the first
// failure returned (GM1 is the loader's, before this). ran: meta.stages holds
// matter; meta: matter_meta_from. input may be null only when the stage did
// not run; input->kinds is then ignored: the kind data is taken from
// tables.kinds once GM2 passes.
struct MatterTables {
    std::span<const db::MatterKindRow> kinds;
    std::span<const db::MatterRow> matters;
    std::span<const db::MatterPlaceRow> places;
    std::span<const db::MatterActorRow> actors;
    std::span<const db::MatterEventRow> events;
    std::span<const db::MatterKeyRow> keys;
    std::span<const db::MatterDungeonRow> dungeons;
    std::span<const db::MatterHookRow> hooks;
};
[[nodiscard]] std::optional<std::string> matter_tables_problem(const MatterTables& tables, bool ran,
                                                               const MatterMeta& meta, const MatterInput* input);

}  // namespace worldgen::derive
