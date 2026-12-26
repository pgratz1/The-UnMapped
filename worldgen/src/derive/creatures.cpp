// P6-08a 5, 6, 9 to 11 (generator 0.57.0): the creature data, the tuning
// derive.creatures and the rules of the stage `creatures`.

#include "worldgen/derive/creatures.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/creatures_internal.hpp"
#include "derive/marks_internal.hpp"
#include "derive/moods_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/stages/elevation.hpp"

namespace worldgen::derive {

namespace {

using moods_detail::num;

[[noreturn]] void fail(const std::string& what) {
    throw FatalError("creatures: " + what);
}

using Member = std::int64_t CreaturesTuning::*;
struct FieldDef {
    DeriveField field;
    Member member;
};

constexpr std::array<FieldDef, CREATURES_FIELD_COUNT> FIELDS = {{
    {{"patch_cells", 8, 128}, &CreaturesTuning::patch_cells},
    {{"town_clear_cells", 0, 256}, &CreaturesTuning::town_clear_cells},
    {{"kind_gap_cells", 0, 1024}, &CreaturesTuning::kind_gap_cells},
    {{"fill_battlefield", 0, 1000}, &CreaturesTuning::fill_battlefield},
    {{"fill_barrow", 0, 1000}, &CreaturesTuning::fill_barrow},
    {{"fill_tomb", 0, 1000}, &CreaturesTuning::fill_tomb},
    {{"fill_fortress", 0, 1000}, &CreaturesTuning::fill_fortress},
    {{"fill_mine", 0, 1000}, &CreaturesTuning::fill_mine},
    {{"fill_lair", 0, 1000}, &CreaturesTuning::fill_lair},
    {{"fill_den", 0, 1000}, &CreaturesTuning::fill_den},
    {{"fill_temple", 0, 1000}, &CreaturesTuning::fill_temple},
    {{"fill_shrine", 0, 1000}, &CreaturesTuning::fill_shrine},
    {{"fill_sanctum", 0, 1000}, &CreaturesTuning::fill_sanctum},
    {{"fill_tower", 0, 1000}, &CreaturesTuning::fill_tower},
    {{"fill_crossing", 0, 1000}, &CreaturesTuning::fill_crossing},
    {{"fill_wild", 0, 1000}, &CreaturesTuning::fill_wild},
    {{"successor_permille", 0, 1000}, &CreaturesTuning::successor_permille},
    {{"prize_fit_permille", 1000, 10000}, &CreaturesTuning::prize_fit_permille},
    {{"new_kind_permille", 1000, 10000}, &CreaturesTuning::new_kind_permille},
    {{"river_class_min", 1, 15}, &CreaturesTuning::river_class_min},
    {{"lake_cells_min", 1, 1000000}, &CreaturesTuning::lake_cells_min},
    {{"bridge_river_class", 1, 15}, &CreaturesTuning::bridge_river_class},
    {{"floor_places", 0, 1000}, &CreaturesTuning::floor_places},
    {{"floor_kinds", 0, 64}, &CreaturesTuning::floor_kinds},
    {{"floor_gentle", 0, 64}, &CreaturesTuning::floor_gentle},
    {{"fill_heart_corrupted", 0, 1000}, &CreaturesTuning::fill_heart_corrupted},
    {{"fill_heart_enchanted", 0, 1000}, &CreaturesTuning::fill_heart_enchanted},
    {{"fill_heart_hallowed", 0, 1000}, &CreaturesTuning::fill_heart_hallowed},
    {{"friendly_min", 0, 64}, &CreaturesTuning::friendly_min},
    {{"friendly_max", 0, 64}, &CreaturesTuning::friendly_max},
}};

std::array<DeriveField, CREATURES_FIELD_COUNT> make_fields() {
    std::array<DeriveField, CREATURES_FIELD_COUNT> out{};
    for (std::size_t k = 0; k < CREATURES_FIELD_COUNT; ++k) {
        out[k] = FIELDS[k].field;
    }
    return out;
}

constexpr std::array<std::string_view, 8> NATURE = {"beast", "monster", "undead", "spirit",
                                                    "fey",   "construct", "warped", "holy"};
constexpr std::array<std::string_view, 3> TEMPER = {"hostile", "wary", "friendly"};
constexpr std::array<std::string_view, 15> ANCHOR = {"battlefield", "barrow", "tomb",  "fortress", "mine",
                                                     "lair",        "den",    "temple", "shrine",  "sanctum",
                                                     "tower",       "relic",  "wild",  "crossing", "heart"};
constexpr std::array<std::string_view, 6> ROLE = {"tenant", "successor", "haunt", "wild", "crossing", "heart"};
constexpr std::array<std::string_view, 5> QUEST = {"none", "blessing", "cure", "guide", "token"};
constexpr std::array<std::string_view, 6> WATER = {"any", "dry", "river", "lake", "lake_shore", "coast"};
constexpr std::array<std::string_view, 6> MOOD = {"any", "none", "corrupted", "enchanted", "hallowed", "blight_core"};
constexpr std::array<std::string_view, 4> FOCUS = {"any", "ring", "grove", "spring"};
constexpr std::array<std::string_view, 5> CAMP = {"any", "good", "neutral", "evil", "not_evil"};
constexpr std::array<std::string_view, 3> PROFANE = {"any", "no", "yes"};
constexpr std::array<std::string_view, 11> PRIZE = {"arms",  "armour", "regalia", "relic",     "staff", "coin",
                                                    "jewels", "plate", "ore",     "offerings", "hoard"};
constexpr std::array<std::string_view, 6> ROCK = {"bare", "boulder", "buttress", "pavement", "jointed", "scree"};

template <std::size_t N>
std::int64_t code_of(const std::array<std::string_view, N>& words, std::string_view w, std::int64_t base) {
    for (std::size_t i = 0; i < N; ++i) {
        if (words[i] == w) {
            return static_cast<std::int64_t>(i) + base;
        }
    }
    return -1;
}

}  // namespace

const std::array<std::string_view, 8>& creature_nature_words() noexcept {
    return NATURE;
}
const std::array<std::string_view, 3>& creature_temper_words() noexcept {
    return TEMPER;
}
const std::array<std::string_view, 15>& creature_anchor_words() noexcept {
    return ANCHOR;
}
const std::array<std::string_view, 6>& creature_role_words() noexcept {
    return ROLE;
}
const std::array<std::string_view, 5>& creature_quest_words() noexcept {
    return QUEST;
}
const std::array<std::string_view, 6>& creature_water_words() noexcept {
    return WATER;
}
const std::array<std::string_view, 6>& creature_mood_words() noexcept {
    return MOOD;
}
const std::array<std::string_view, 4>& creature_focus_words() noexcept {
    return FOCUS;
}
const std::array<std::string_view, 5>& creature_camp_words() noexcept {
    return CAMP;
}
const std::array<std::string_view, 3>& creature_profane_words() noexcept {
    return PROFANE;
}
const std::array<std::string_view, 11>& creature_prize_words() noexcept {
    return PRIZE;
}
const std::array<std::string_view, 6>& creature_rock_words() noexcept {
    return ROCK;
}

const std::array<DeriveField, CREATURES_FIELD_COUNT>& creatures_fields() noexcept {
    static const std::array<DeriveField, CREATURES_FIELD_COUNT> fields = make_fields();
    return fields;
}

std::int64_t creatures_field(const CreaturesTuning& t, std::size_t k) noexcept {
    return k < CREATURES_FIELD_COUNT ? t.*(FIELDS[k].member) : 0;
}

void set_creatures_field(CreaturesTuning& t, std::size_t k, std::int64_t v) noexcept {
    if (k < CREATURES_FIELD_COUNT) {
        t.*(FIELDS[k].member) = v;
    }
}

std::string creatures_meta_key(std::size_t k) {
    return std::string(CREATURES_META_PREFIX) + std::string(FIELDS.at(k).field.name);
}

CreaturesTuning creatures_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_CREATURES_ID);
    if (d == nullptr) {
        fail("tuning: the content has no definition derive.creatures");
    }
    CreaturesTuning t;
    for (std::size_t k = 0; k < CREATURES_FIELD_COUNT; ++k) {
        set_creatures_field(t, k, d->record.get_int(FIELDS[k].field.name));
    }
    return t;
}

std::optional<std::string> creatures_friendly_problem(const CreaturesTuning& t) {
    if (t.friendly_min > t.friendly_max) {
        return "friendly_min " + num(t.friendly_min) + " is above friendly_max " + num(t.friendly_max);
    }
    return std::nullopt;
}

CreaturesMeta creatures_meta_from(const MetaTextFn& meta) {
    CreaturesMeta r;
    for (std::size_t k = 0; k < CREATURES_FIELD_COUNT; ++k) {
        const std::string key = creatures_meta_key(k);
        const std::optional<std::int64_t> v = parse_meta_integer(meta(key));
        if (!v || *v < FIELDS[k].field.min || *v > FIELDS[k].field.max) {
            r.bad_key = key;
            return r;
        }
        set_creatures_field(r.tuning, k, *v);
    }
    if (creatures_friendly_problem(r.tuning)) {
        r.bad_key = std::string(CREATURES_META_PREFIX) + "friendly_min";
        return r;
    }
    const std::string keys[5] = {std::string(CREATURES_META_FLOOR_ADDED), std::string(CREATURES_META_SHORT_PLACES),
                                 std::string(CREATURES_META_SHORT_KINDS), std::string(CREATURES_META_SHORT_GENTLE),
                                 std::string(CREATURES_META_FRIENDLY_SHORT)};
    std::int64_t* const into[5] = {&r.floor.added, &r.floor.short_places, &r.floor.short_kinds, &r.floor.short_gentle,
                                   &r.floor.friendly_short};
    for (std::size_t i = 0; i < 5; ++i) {
        const std::optional<std::int64_t> v = parse_meta_integer(meta(keys[i]));
        if (!v || *v < 0) {
            r.bad_key = keys[i];
            return r;
        }
        *into[i] = *v;
    }
    // P6-09a 10: the kin text and the count; absent keys read as empty and 0.
    if (const std::optional<std::string> kin = meta(std::string(CREATURES_META_KIN))) {
        r.kin = *kin;
    }
    if (const std::optional<std::string> text = meta(std::string(CREATURES_META_KIN_REMOVED))) {
        const std::optional<std::int64_t> v = parse_meta_integer(text);
        if (!v || *v < 0) {
            r.bad_key = std::string(CREATURES_META_KIN_REMOVED);
            return r;
        }
        r.kin_removed = *v;
    }
    return r;
}

std::string creatures_kin_text(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_CREATURES_ID);
    if (d == nullptr) {
        fail("tuning: the content has no definition derive.creatures");
    }
    std::string out;
    for (const data::Value& v : d->record.get_array("kin")) {  // data order
        if (!out.empty()) {
            out += ',';
        }
        out += v.as_record().get_string("creature") + ":" + v.as_record().get_string("monster");
    }
    return out;
}

std::optional<std::vector<CreatureKin>> creature_kin_from(std::string_view text,
                                                          std::span<const db::CreatureKindTableRow> kinds,
                                                          std::span<const db::MonsterKindRow> monster_kinds,
                                                          std::string& problem) {
    std::vector<CreatureKin> out;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t end = std::min(text.find(',', at), text.size());
        const std::string_view entry = text.substr(at, end - at);
        const std::size_t colon = entry.find(':');
        if (colon == std::string_view::npos) {
            problem = "kin entry '" + std::string(entry) + "' is not <creature>:<monster>";
            return std::nullopt;
        }
        const std::string_view c = entry.substr(0, colon);
        const std::string_view m = entry.substr(colon + 1);
        CreatureKin pair;
        for (const db::CreatureKindTableRow& k : kinds) {
            if (k.key == c) {
                pair.creature = k.id;
            }
        }
        for (const db::MonsterKindRow& k : monster_kinds) {
            if (k.key == m) {
                pair.monster = k.id;
            }
        }
        if (pair.creature == 0) {
            problem = "kin names '" + std::string(c) + "', which is not a creature kind";
            return std::nullopt;
        }
        if (pair.monster == 0) {
            problem = "kin names '" + std::string(m) + "', which is not a monster kind";
            return std::nullopt;
        }
        out.push_back(pair);
        at = end + 1;
    }
    if (!text.empty() && text.back() == ',') {
        problem = "kin ends with an empty entry";
        return std::nullopt;
    }
    return out;
}

// --- 9, 10: data ------------------------------------------------------------------------------

namespace {

bool anchor_in(std::int64_t a, std::initializer_list<std::int64_t> list) {
    return std::find(list.begin(), list.end(), a) != list.end();
}

// 10.4 on the codes of a rule (both forms): every failing message, in the
// order of 10.4, without the biome checks and the duplicate check.
std::vector<std::string> rule_messages(const db::CreatureRuleTableRow& r, bool min_cells_given, bool prize_given,
                                       bool camp_given, bool profane_given, bool strength_given,
                                       std::span<const std::string> bad_sources) {
    std::vector<std::string> out;
    if (r.height_min > r.height_max) {
        out.push_back("height_min " + num(r.height_min) + " is above height_max " + num(r.height_max));
    }
    if (r.focus != 0 && r.mood != 3) {
        out.emplace_back("focus needs mood enchanted");
    }
    if (prize_given && !anchor_in(r.anchor, {2, 3, 4, 5, 6, 7, 8, 10, 12})) {
        out.emplace_back("prize needs a dungeon anchor");
    }
    if (camp_given && !anchor_in(r.anchor, {8, 9, 10, 12})) {
        out.emplace_back("camp needs a temple, shrine, sanctum or relic anchor");
    }
    if (profane_given && r.anchor != ANCHOR_SHRINE) {
        out.emplace_back("profane needs a shrine anchor");
    }
    if (strength_given && !anchor_in(r.anchor, {1, 2, 5})) {
        out.emplace_back("strength_min needs a battlefield, barrow or mine anchor");
    }
    if (min_cells_given && r.anchor != ANCHOR_WILD) {
        out.emplace_back("min_cells needs the wild anchor");
    }
    if ((r.sources != 0 || !bad_sources.empty()) && r.anchor != ANCHOR_HEART) {  // [r2]
        out.emplace_back("sources needs the heart anchor");
    }
    for (const std::string& k : bad_sources) {
        out.push_back("source " + k + " is not a source");
    }
    return out;
}

bool same_filters(const db::CreatureRuleTableRow& a, const db::CreatureRuleTableRow& b) {
    return a.anchor == b.anchor && a.biomes == b.biomes && a.height_min == b.height_min &&
           a.height_max == b.height_max && a.rock == b.rock && a.timber_min == b.timber_min && a.water == b.water &&
           a.mood == b.mood && a.focus == b.focus && a.camp == b.camp && a.profane == b.profane &&
           a.prize == b.prize && a.strength_min == b.strength_min && a.min_cells == b.min_cells &&
           a.sources == b.sources;
}

std::int64_t words_mask(const std::vector<data::Value>& list, std::span<const std::string_view> words,
                        std::int64_t shift) {
    std::int64_t m = 0;
    for (const data::Value& v : list) {
        for (std::size_t i = 0; i < words.size(); ++i) {
            if (words[i] == v.as_string()) {
                m |= std::int64_t{1} << (static_cast<std::int64_t>(i) + shift);
            }
        }
    }
    return m;
}

struct ParsedRule {
    db::CreatureRuleTableRow row;
    std::vector<std::string> biome_keys;  // sorted, unique
    bool min_cells_given = false;
    std::vector<std::string> bad_sources;  // [r2] keys that are not sources, in data order
};

// A rule record as codes (biomes left 0; the keys kept).
ParsedRule parse_rule(const data::Record& p) {
    ParsedRule out;
    db::CreatureRuleTableRow& r = out.row;
    r.anchor = code_of(ANCHOR, p.get_string("anchor"), 1);
    r.weight = p.get_int("weight");
    for (const data::Value& v : p.get_array("biomes")) {
        out.biome_keys.push_back(v.as_string());
    }
    std::stable_sort(out.biome_keys.begin(), out.biome_keys.end());
    out.biome_keys.erase(std::unique(out.biome_keys.begin(), out.biome_keys.end()), out.biome_keys.end());
    r.height_min = p.get_int("height_min");
    r.height_max = p.get_int("height_max");
    r.rock = words_mask(p.get_array("rock"), ROCK, 1);
    r.timber_min = p.get_int("timber_min");
    const std::string& water = p.get_string("water");
    r.water = water.empty() ? (r.anchor == ANCHOR_WILD ? 1 : 0) : code_of(WATER, water, 0);
    r.mood = code_of(MOOD, p.get_string("mood"), 0);
    r.focus = code_of(FOCUS, p.get_string("focus"), 0);
    r.camp = code_of(CAMP, p.get_string("camp"), 0);
    r.profane = code_of(PROFANE, p.get_string("profane"), 0);
    r.prize = words_mask(p.get_array("prize"), PRIZE, 1);
    r.strength_min = p.get_int("strength_min");
    const std::int64_t mc = p.get_int("min_cells");
    out.min_cells_given = mc != 0;
    r.min_cells = mc != 0 ? mc : 64;
    for (const data::Value& v : p.get_array("sources")) {  // [r2] bit s for source code s
        bool found = false;
        for (std::int64_t code = 1; code <= MOOD_SOURCE_COUNT; ++code) {
            if (mood_source_key_of(code) == v.as_string()) {
                r.sources |= std::int64_t{1} << code;
                found = true;
            }
        }
        if (!found) {
            out.bad_sources.push_back(v.as_string());
        }
    }
    return out;
}

std::vector<std::string> record_messages(const data::Record& rec) {
    std::vector<std::string> out;
    if (rec.get_int("group_min") > rec.get_int("group_max")) {
        out.push_back("group_min " + num(rec.get_int("group_min")) + " is above group_max " +
                      num(rec.get_int("group_max")));
    }
    // [r2] 9: the article of the noun, the quest of a friendly kind.
    const std::string& noun = rec.get_string("noun");
    if (!(noun.starts_with("a ") || noun.starts_with("an ") || noun.starts_with("the "))) {
        out.emplace_back("noun must begin with a, an or the");
    }
    const bool friendly = rec.get_string("temper") == "friendly";
    const bool quest = rec.get_string("quest") != "none";
    if (quest && !friendly) {
        out.emplace_back("quest needs temper friendly");
    }
    if (friendly && !quest) {
        out.emplace_back("a friendly kind needs a quest");
    }
    const std::vector<data::Value>& places = rec.get_array("places");
    std::vector<ParsedRule> seen;
    for (std::size_t i = 0; i < places.size(); ++i) {
        const data::Record& p = places[i].as_record();
        ParsedRule pr = parse_rule(p);
        const std::string at = "places[" + db::format_u64(i) + "]: ";
        for (const std::string& m :
             rule_messages(pr.row, pr.min_cells_given, !p.get_array("prize").empty(), pr.row.camp != 0,
                           pr.row.profane != 0, pr.row.strength_min != 0, pr.bad_sources)) {
            out.push_back(at + m);
        }
        for (const ParsedRule& q : seen) {
            if (same_filters(q.row, pr.row) && q.biome_keys == pr.biome_keys) {
                out.push_back(at + "two rules of one anchor with the same filters");
                break;
            }
        }
        seen.push_back(std::move(pr));
    }
    return out;
}

}  // namespace

std::optional<std::string> creature_rule_problem(const db::CreatureRuleTableRow& r, bool min_cells_given) {
    std::vector<std::string> bad;  // [r2] bits outside 1 to 26
    for (std::int64_t b = 0; b < 63; ++b) {
        if (((r.sources >> b) & 1) != 0 && (b < 1 || b > MOOD_SOURCE_COUNT)) {
            bad.push_back(num(b));
        }
    }
    if (r.sources < 0) {
        bad.emplace_back("63");
    }
    const std::vector<std::string> m =
        rule_messages(r, min_cells_given || (r.anchor != ANCHOR_WILD && r.min_cells != 64), r.prize != 0, r.camp != 0,
                      r.profane != 0, r.strength_min != 0, bad);
    if (m.empty()) {
        return std::nullopt;
    }
    return m.front();
}

std::optional<std::string> creature_values_problem(const data::Record& r) {
    const std::vector<std::string> m = record_messages(r);
    if (m.empty()) {
        return std::nullopt;
    }
    std::string out;
    for (const std::string& s : m) {
        out += (out.empty() ? "" : "; ") + s;
    }
    return out;
}

std::vector<CreatureBiomeProblem> creature_biome_problems(const data::ContentSet& content) {
    std::vector<CreatureBiomeProblem> out;
    const data::KindContent* defs = content.find_kind(CREATURE_KIND);
    if (defs == nullptr) {
        return out;
    }
    for (const data::Definition& d : defs->definitions) {
        const std::vector<data::Value>& places = d.record.get_array("places");
        for (std::size_t i = 0; i < places.size(); ++i) {
            for (const data::Value& b : places[i].as_record().get_array("biomes")) {
                const std::string at = "places[" + db::format_u64(i) + "]: ";
                const data::Definition* bd = content.find(data::BIOME_KIND, b.as_string());
                if (bd == nullptr) {
                    out.push_back(CreatureBiomeProblem{d.id, at + "biome " + b.as_string() + " is not a biome"});
                } else if (bd->record.get_int("code") > 62) {
                    out.push_back(CreatureBiomeProblem{d.id, at + "biome " + b.as_string() + " has code " +
                                                                 num(bd->record.get_int("code")) + " above 62"});
                }
            }
        }
    }
    return out;
}

CreatureData creature_data_from(const data::ContentSet& content, std::span<const db::BiomeRow> biomes) {
    CreatureData out;
    const data::KindContent* defs = content.find_kind(CREATURE_KIND);
    if (defs == nullptr) {
        return out;
    }
    std::vector<const data::Definition*> sorted;
    for (const data::Definition& d : defs->definitions) {
        sorted.push_back(&d);
    }
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const data::Definition* a, const data::Definition* b) { return a->id < b->id; });
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        const data::Record& rec = sorted[i]->record;
        db::CreatureKindTableRow k;
        k.id = static_cast<std::int64_t>(i) + 1;
        k.key = sorted[i]->id;
        k.name = rec.get_string("name");
        k.plural = rec.get_string("plural");
        k.noun = rec.get_string("noun");
        k.nature = code_of(NATURE, rec.get_string("nature"), 1);
        k.temper = code_of(TEMPER, rec.get_string("temper"), 1);
        k.might = rec.get_int("might");
        k.group_min = rec.get_int("group_min");
        k.group_max = rec.get_int("group_max");
        k.world_max = rec.get_int("world_max");
        k.quest = code_of(QUEST, rec.get_string("quest"), 0);
        out.kinds.push_back(k);
        const std::vector<data::Value>& places = rec.get_array("places");
        for (std::size_t j = 0; j < places.size(); ++j) {
            ParsedRule pr = parse_rule(places[j].as_record());
            pr.row.kind = k.id;
            pr.row.seq = static_cast<std::int64_t>(j) + 1;
            for (const std::string& key : pr.biome_keys) {
                const db::BiomeRow* b = nullptr;
                for (const db::BiomeRow& row : biomes) {
                    if (row.key == key) {
                        b = &row;
                        break;
                    }
                }
                if (b == nullptr || b->id < 1 || b->id > 62) {
                    fail("kind " + k.key + " names biome " + key + ", which is not a biome row of code 1 to 62");
                }
                pr.row.biomes |= std::int64_t{1} << b->id;
            }
            out.rules.push_back(pr.row);
        }
    }
    return out;
}

// --- 5, 6: the rules --------------------------------------------------------------------------

namespace creatures_detail {

CellFacts::CellFacts(const CreaturesInput& in, const CreaturesTuning& t) : n(in.n) {
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    clear.assign(cells, 1U);
    height_m.assign(cells, 0);
    rock.assign(cells, 0U);
    water_bits.assign(cells, 0U);
    mood_bits.assign(cells, 0U);
    const auto mark_unclear = [&](std::int64_t cx, std::int64_t cy) {
        const std::int64_t r = t.town_clear_cells - 1;
        if (r < 0) {
            return;
        }
        for (std::int64_t y = std::max<std::int64_t>(0, cy - r); y <= std::min<std::int64_t>(n - 1, cy + r); ++y) {
            for (std::int64_t x = std::max<std::int64_t>(0, cx - r); x <= std::min<std::int64_t>(n - 1, cx + r); ++x) {
                clear[static_cast<std::size_t>(y * n + x)] = 0U;
            }
        }
    };
    for (const db::SettlementRow& s : in.history->settlements) {
        if (s.ruined_year) {
            continue;
        }
        mark_unclear(s.x, s.y);
        for (const db::SitePlanRow& p : in.plans) {
            if (p.owner_type == 4 && p.owner_id == s.id) {
                mark_unclear(p.anchor_x + floor_div(p.cx, 16), p.anchor_y + floor_div(p.cy, 16));
            }
        }
    }
    for (std::size_t c = 0; c < cells; ++c) {
        const std::int64_t mm = worldgen::height_mm(std::int32_t{in.elevation[c]});
        height_m[c] = static_cast<std::int32_t>(floor_div(mm, 1000));
        if (in.rock_cells[c] != 0U) {
            const std::uint16_t d = in.rock_district[c];
            const db::RockDistrictTableRow* row = marks_detail::by_id(in.districts, std::int64_t{d});
            if (row != nullptr && row->character >= 0 && row->character <= 5) {
                rock[c] = static_cast<std::uint8_t>(row->character + 1);
            }
        }
    }
    // Lakes of at least lake_cells_min cells.
    std::vector<std::uint32_t> ids;
    for (std::size_t c = 0; c < cells; ++c) {
        if (in.water[c] == 2U) {
            ids.push_back(in.lake[c]);
        }
    }
    std::stable_sort(ids.begin(), ids.end());
    std::vector<std::uint32_t> big;
    for (std::size_t i = 0; i < ids.size();) {
        std::size_t j = i;
        while (j < ids.size() && ids[j] == ids[i]) {
            ++j;
        }
        if (static_cast<std::int64_t>(j - i) >= t.lake_cells_min) {
            big.push_back(ids[i]);
        }
        i = j;
    }
    std::vector<std::uint8_t> big_lake(cells, 0U);
    for (std::size_t c = 0; c < cells; ++c) {
        if (in.water[c] == 2U && std::binary_search(big.begin(), big.end(), in.lake[c])) {
            big_lake[c] = 1U;
        }
    }
    for (std::int32_t y = 0; y < n; ++y) {
        for (std::int32_t x = 0; x < n; ++x) {
            const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            std::uint8_t b = 0U;
            const std::uint8_t w = in.water[c];
            if (w == 0U) {
                b |= WATER_DRY;
            }
            if (w == 1U && std::int64_t{in.river[c]} >= t.river_class_min) {
                b |= WATER_RIVER;
            }
            if (big_lake[c] != 0U) {
                b |= WATER_LAKE;
            }
            if (w == 0U) {
                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                        const std::int32_t nx = x + dx, ny = y + dy;
                        if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= n || ny >= n) {
                            continue;
                        }
                        const std::size_t m =
                            static_cast<std::size_t>(ny) * static_cast<std::size_t>(n) + static_cast<std::size_t>(nx);
                        if (big_lake[m] != 0U) {
                            b |= WATER_SHORE;
                        }
                        if (in.water[m] == 3U) {
                            b |= WATER_COAST;
                        }
                    }
                }
            }
            water_bits[c] = b;
        }
    }
    // Moods holding at E.
    for (const db::LandMoodTableRow& m : in.moods) {
        if (!land_mood_holds(m, in.end_year)) {
            continue;
        }
        std::uint8_t bits = MOOD_ANY;
        bits |= m.mood == MOOD_CORRUPTED ? MOOD_BIT_CORRUPTED : (m.mood == MOOD_ENCHANTED ? MOOD_BIT_ENCHANTED : MOOD_BIT_HALLOWED);
        if (m.source == MOOD_SRC_RING) {
            bits |= MOOD_BIT_RING;
        } else if (m.source == MOOD_SRC_GROVE) {
            bits |= MOOD_BIT_GROVE;
        } else if (m.source == MOOD_SRC_SPRING) {
            bits |= MOOD_BIT_SPRING;
        }
        for_cover(in, m, [&](std::size_t c, std::int32_t x, std::int32_t y) {
            mood_bits[c] |= bits;
            if (land_mood_core_covers(m, x, y)) {
                mood_bits[c] |= MOOD_BIT_CORE;
            }
        });
    }
}

bool cell_matches(const CellFacts& f, const CreaturesInput& in, const db::CreatureRuleTableRow& r, std::size_t c) {
    if (r.biomes != 0) {
        const std::uint8_t b = in.biome_layer[c];
        if (b > 62U || ((r.biomes >> b) & 1) == 0) {
            return false;
        }
    }
    const std::int64_t h = f.height_m[c];
    if (h < r.height_min || h > r.height_max) {
        return false;
    }
    if (r.rock != 0) {
        const std::uint8_t k = f.rock[c];
        if (k == 0U || ((r.rock >> k) & 1) == 0) {
            return false;
        }
    }
    if (std::int64_t{in.timber[c]} < r.timber_min) {
        return false;
    }
    static constexpr std::uint8_t WATER_BIT[6] = {0U, WATER_DRY, WATER_RIVER, WATER_LAKE, WATER_SHORE, WATER_COAST};
    if (r.water >= 1 && r.water <= 5 && (f.water_bits[c] & WATER_BIT[r.water]) == 0U) {
        return false;
    }
    const std::uint8_t mb = f.mood_bits[c];
    switch (r.mood) {
        case 1:
            if ((mb & MOOD_ANY) != 0U) {
                return false;
            }
            break;
        case 2:
            if ((mb & MOOD_BIT_CORRUPTED) == 0U) {
                return false;
            }
            break;
        case 3:
            if ((mb & MOOD_BIT_ENCHANTED) == 0U) {
                return false;
            }
            break;
        case 4:
            if ((mb & MOOD_BIT_HALLOWED) == 0U) {
                return false;
            }
            break;
        case 5:
            if ((mb & MOOD_BIT_CORE) == 0U) {
                return false;
            }
            break;
        default: break;
    }
    static constexpr std::uint8_t FOCUS_BIT[4] = {0U, MOOD_BIT_RING, MOOD_BIT_GROVE, MOOD_BIT_SPRING};
    return !(r.focus >= 1 && r.focus <= 3 && (mb & FOCUS_BIT[r.focus]) == 0U);
}

bool site_matches(const db::CreatureRuleTableRow& r, const AnchorFacts& a, std::int64_t god_camp, bool has_god,
                  std::int64_t prize_mask) {
    switch (r.camp) {
        case 1:
            if (!has_god || god_camp != 0) {
                return false;
            }
            break;
        case 2:
            if (!has_god || god_camp != 1) {
                return false;
            }
            break;
        case 3:
            if (!has_god || god_camp != 2) {
                return false;
            }
            break;
        case 4:
            if (has_god && god_camp == 2) {
                return false;
            }
            break;
        default: break;
    }
    if (r.profane == 1 && a.profane != 0) {
        return false;
    }
    if (r.profane == 2 && a.profane == 0) {
        return false;
    }
    if (r.prize != 0 && (prize_mask & r.prize) == 0) {
        return false;
    }
    return a.strength >= r.strength_min;
}

}  // namespace creatures_detail

}  // namespace worldgen::derive
