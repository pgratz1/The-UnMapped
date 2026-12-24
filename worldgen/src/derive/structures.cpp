// P6-09 site plans: the field tables, kits, styles and tuning (13 to 15), the
// indexed inputs, the classes of 4.2, the pre-pass of 4.4 and the driver.
// Integers only; keyed draws only (streams 181 to 184).

#include "worldgen/derive/structures.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "structures_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/derive/sites.hpp"

namespace worldgen::derive {

namespace {

constexpr std::array<std::string_view, 13> TYPE_KEYS = {"tower",  "shrine", "temple",     "sanctum", "seat",
                                                        "outpost", "lair",  "mine",       "undercroft", "tomb",
                                                        "necropolis", "barrow", "hold"};

#define WORLDGEN_X(name, lo, hi) StructureFieldSpec{#name, lo, hi, false, 0},
constexpr std::array<StructureFieldSpec, STRUCTURE_KIT_FIELD_COUNT> KIT_FIELDS = {
    WORLDGEN_STRUCTURE_KIT_FIELDS(WORLDGEN_X)};
constexpr std::array<StructureFieldSpec, STRUCTURE_STYLE_FIELD_COUNT> STYLE_FIELDS = {
    WORLDGEN_STRUCTURE_STYLE_FIELDS(WORLDGEN_X)};
#undef WORLDGEN_X
#define WORLDGEN_X(name, lo, hi, shipped) StructureFieldSpec{#name, lo, hi, false, 0},
#define WORLDGEN_Y(name, lo, hi, shipped, absent) StructureFieldSpec{#name, lo, hi, true, absent},
constexpr std::array<StructureFieldSpec, STRUCTURES_FIELD_COUNT> TUNING_FIELDS = {
    WORLDGEN_STRUCTURES_FIELDS(WORLDGEN_X) WORLDGEN_STRUCTURES_HOLD_FIELDS(WORLDGEN_Y)};
#undef WORLDGEN_Y
#undef WORLDGEN_X

constexpr std::array<std::string_view, STRUCTURES_COUNTER_COUNT> COUNTER_KEYS = {
    "count",    "unplanned", "entry_unplaced", "threshold_wet", "ground_relaxed", "rooms_dropped",
    "frontier", "great",     "catacombs",      "burrows",       "burrow_unplaced",
    "hold_sunk", "hold_unroomed", "hold_bare", "hold_floored",
    "hold_joined", "hold_cellar_levels", "hold_wear_floor", "hold_strongrooms"};

std::int64_t* kit_ptr(StructureKit& k, std::size_t i) noexcept {
    std::size_t n = 0;
#define WORLDGEN_X(name, lo, hi) \
    if (i == n++) return &k.name;
    WORLDGEN_STRUCTURE_KIT_FIELDS(WORLDGEN_X)
#undef WORLDGEN_X
    return nullptr;
}
std::int64_t* style_ptr(StructureStyle& s, std::size_t i) noexcept {
    std::size_t n = 0;
#define WORLDGEN_X(name, lo, hi) \
    if (i == n++) return &s.name;
    WORLDGEN_STRUCTURE_STYLE_FIELDS(WORLDGEN_X)
#undef WORLDGEN_X
    return nullptr;
}
std::int64_t* tuning_ptr(StructuresTuning& t, std::size_t i) noexcept {
    std::size_t n = 0;
#define WORLDGEN_X(name, lo, hi, shipped) \
    if (i == n++) return &t.name;
#define WORLDGEN_Y(name, lo, hi, shipped, absent) \
    if (i == n++) return &t.name;
    WORLDGEN_STRUCTURES_FIELDS(WORLDGEN_X)
    WORLDGEN_STRUCTURES_HOLD_FIELDS(WORLDGEN_Y)
#undef WORLDGEN_Y
#undef WORLDGEN_X
    return nullptr;
}
std::int64_t* counter_ptr(StructuresCounters& c, std::size_t i) noexcept {
    switch (i) {
        case 0: return &c.count;
        case 1: return &c.unplanned;
        case 2: return &c.entry_unplaced;
        case 3: return &c.threshold_wet;
        case 4: return &c.ground_relaxed;
        case 5: return &c.rooms_dropped;
        case 6: return &c.frontier;
        case 7: return &c.great;
        case 8: return &c.catacombs;
        case 9: return &c.burrows;
        case 10: return &c.burrow_unplaced;
        case 11: return &c.hold_sunk;
        case 12: return &c.hold_unroomed;
        case 13: return &c.hold_bare;
        case 14: return &c.hold_floored;
        case 15: return &c.hold_joined;
        case 16: return &c.hold_cellar_levels;
        case 17: return &c.hold_wear_floor;
        case 18: return &c.hold_strongrooms;
        default: return nullptr;
    }
}

template <class Row, class Id>
const Row* by_id(std::span<const Row> rows, Id id) noexcept {
    const auto it = std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, Id v) { return r.id < v; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

int digs_of(const data::ContentSet& content, std::string_view kind, const std::string& key) {
    const data::Definition* d = content.find(kind, key);
    return d != nullptr && d->record.get_int("digs") == 1 ? 1 : 0;
}

}  // namespace

namespace structures_detail {

void fail(const std::string& what) {
    throw FatalError("structures: " + what);
}

std::optional<std::int64_t> parse_canonical_i64(const std::optional<std::string>& text) {
    return rock_detail::parse_canonical_i64(text);
}

}  // namespace structures_detail

std::string_view structure_type_key(int type) noexcept {
    return type >= 1 && type <= 13 ? TYPE_KEYS[static_cast<std::size_t>(type) - 1U] : std::string_view{};
}

// --- 13 --------------------------------------------------------------------------------------------

const std::array<StructureFieldSpec, STRUCTURE_KIT_FIELD_COUNT>& structure_kit_fields() noexcept {
    return KIT_FIELDS;
}
std::int64_t structure_kit_field(const StructureKit& k, std::size_t i) noexcept {
    StructureKit copy = k;
    const std::int64_t* p = kit_ptr(copy, i);
    return p != nullptr ? *p : 0;
}
void set_structure_kit_field(StructureKit& k, std::size_t i, std::int64_t v) noexcept {
    if (std::int64_t* p = kit_ptr(k, i)) {
        *p = v;
    }
}

std::optional<std::string> structure_kit_values_problem(const StructureKit& k) {
    std::vector<std::string> bad;
    const auto pair = [&bad](std::string_view a, std::int64_t va, std::string_view b, std::int64_t vb) {
        if (va > vb) {
            bad.push_back(std::string(a) + " above " + std::string(b));
        }
    };
    pair("up_min", k.up_min, "up_max", k.up_max);
    pair("count_min", k.count_min, "count_max", k.count_max);
    pair("span_min", k.span_min, "span_max", k.span_max);
    pair("sub_min", k.sub_min, "sub_max", k.sub_max);
    pair("gap_min", k.gap_min, "gap_max", k.gap_max);
    pair("room_min", k.room_min, "room_max", k.room_max);
    pair("main_min", k.main_min, "main_max", k.main_max);
    const auto need = [&bad](bool ok, std::string_view message) {
        if (!ok) {
            bad.emplace_back(message);
        }
    };
    // The data loader's record check has no id (the key is empty there); the
    // family of the hold kit is then checked with structure_kits_types.
    need(k.key.empty() || (k.family == FAMILY_HOLD) == (k.key == "hold"), "family 5 is the hold's");
    need(k.core == 0 || k.up_max > 0 || k.cellar == 1, "core without storeys");
    need(!(k.up_max > 0 || k.cellar == 1) || k.core > 0, "storeys without core");
    need(!(k.up_max > 0 || k.cellar == 1 || k.yard > 0) || k.family == FAMILY_BUILT, "storeys outside a building");
    need(k.yard == 0 || k.top == 0, "yard below the top");
    need(k.family != FAMILY_BUILT || k.span_min >= 4, "footprint too small");
    need(k.yard == 0 || k.span_max <= k.yard, "footprint above the yard");
    need(k.family != FAMILY_BUILT || (k.count_min == 0 && k.count_max == 0 && k.sub_min == 0 && k.sub_max == 0 &&
                                      k.gap_min == 0 && k.gap_max == 0 && k.branch == 0 && k.extent == 0),
         "built with counts");
    need(!(k.family == FAMILY_MINE || k.family == FAMILY_HOLD) ||
             (k.count_min >= 1 && k.span_min >= 1 && k.sub_min >= 1 && k.gap_min >= 1),
         "mine without drifts");
    need(k.family != FAMILY_CAVERN || (k.count_min >= 1 && k.extent >= 4 && k.span_min == 0 && k.span_max == 0 &&
                                       k.sub_min == 0 && k.sub_max == 0),
         "cavern without extent");
    need(k.family != FAMILY_CRYPT || (k.count_min >= 1 && k.span_min >= 2 && k.extent >= 4),
         "crypt without galleries");
    need(k.sealed_door == 0 || k.family == FAMILY_CRYPT, "sealed door outside a crypt");
    need(k.shape == 1 || k.shape == 2 || k.shape == 5, "shape outside {1, 2, 5}");
    need(k.yard == 0 || (k.yard >= 4 && k.yard <= 32), "yard outside {0, 4..32}");
    need(k.extent == 0 || (k.extent >= 4 && k.extent <= 64), "extent outside {0, 4..64}");
    if (bad.empty()) {
        return std::nullopt;
    }
    // The data loader's record check has no id and names the definition itself
    // (integration ruling L-18): no prefix there.
    std::string out = k.key.empty() ? std::string() : "structure_kit " + k.key + ": ";
    for (std::size_t i = 0; i < bad.size(); ++i) {
        out += (i == 0 ? "" : "; ") + bad[i];
    }
    return out;
}

std::vector<StructureKit> structure_kits_from(const data::ContentSet& content) {
    std::vector<StructureKit> out;
    for (int type = 1; type <= 13; ++type) {
        const data::Definition* d = content.find(STRUCTURE_KIT_KIND, structure_type_key(type));
        if (d == nullptr) {
            continue;
        }
        StructureKit k;
        k.type = type;
        k.key = d->id;
        for (std::size_t i = 0; i < STRUCTURE_KIT_FIELD_COUNT; ++i) {
            set_structure_kit_field(k, i, d->record.get_int(KIT_FIELDS[i].name));
        }
        out.push_back(std::move(k));
    }
    return out;
}

std::vector<std::string> structure_kits_types_problems(const data::ContentSet& content) {
    std::vector<std::string> out;
    for (int type = 1; type <= 13; ++type) {
        if (content.find(STRUCTURE_KIT_KIND, structure_type_key(type)) == nullptr) {
            out.push_back("structure_kit: no kit for type '" + std::string(structure_type_key(type)) + "'");
        }
    }
    for (const StructureKit& k : structure_kits_from(content)) {
        if ((k.family == FAMILY_HOLD) != (k.type == ST_HOLD)) {
            out.push_back("structure_kit " + k.key + ": family 5 is the hold's");
        }
    }
    return out;
}

std::vector<db::StructureKitRow> structure_kit_rows(std::span<const StructureKit> kits) {
    std::vector<db::StructureKitRow> out;
    for (const StructureKit& k : kits) {
        db::StructureKitRow r;
        r.type = k.type;
        r.key = k.key;
        for (std::size_t i = 0; i < STRUCTURE_KIT_FIELD_COUNT; ++i) {
            r.fields[i] = structure_kit_field(k, i);
        }
        out.push_back(std::move(r));
    }
    return out;
}

std::optional<std::vector<StructureKit>> structure_kits_from_rows(std::span<const db::StructureKitRow> rows,
                                                                  std::int64_t* bad) {
    const auto refuse = [bad](std::int64_t type) -> std::optional<std::vector<StructureKit>> {
        if (bad != nullptr) {
            *bad = type;
        }
        return std::nullopt;
    };
    std::vector<StructureKit> out;
    for (std::size_t n = 0; n < rows.size(); ++n) {
        const db::StructureKitRow& r = rows[n];
        const auto type = static_cast<std::int64_t>(n) + 1;
        if (r.type != type || type > 13 || r.key != structure_type_key(static_cast<int>(type))) {
            return refuse(r.type);
        }
        StructureKit k;
        k.type = type;
        k.key = r.key;
        for (std::size_t i = 0; i < STRUCTURE_KIT_FIELD_COUNT; ++i) {
            if (r.fields[i] < KIT_FIELDS[i].min || r.fields[i] > KIT_FIELDS[i].max) {
                return refuse(type);
            }
            set_structure_kit_field(k, i, r.fields[i]);
        }
        if (structure_kit_values_problem(k)) {
            return refuse(type);
        }
        out.push_back(std::move(k));
    }
    if (out.size() != 13U) {
        return refuse(static_cast<std::int64_t>(out.size()) + 1);
    }
    return out;
}

// --- 14 --------------------------------------------------------------------------------------------

const std::array<StructureFieldSpec, STRUCTURE_STYLE_FIELD_COUNT>& structure_style_fields() noexcept {
    return STYLE_FIELDS;
}
std::int64_t structure_style_field(const StructureStyle& s, std::size_t i) noexcept {
    StructureStyle copy = s;
    const std::int64_t* p = style_ptr(copy, i);
    return p != nullptr ? *p : 0;
}
void set_structure_style_field(StructureStyle& s, std::size_t i, std::int64_t v) noexcept {
    if (std::int64_t* p = style_ptr(s, i)) {
        *p = v;
    }
}

std::optional<std::string> structure_style_values_problem(const StructureStyle& s) {
    if (s.built == 1 || s.built == 3 || s.built == 4 || s.built == 6) {
        return std::nullopt;
    }
    return (s.key.empty() ? std::string() : "structure_style " + s.key + ": ") + "built outside {1, 3, 4, 6}";
}

std::vector<StructureStyle> structure_styles_from(const data::ContentSet& content,
                                                  std::span<const db::RaceRow> races) {
    std::vector<StructureStyle> out;
    out.emplace_back();  // race 0, the constants
    for (const db::RaceRow& r : races) {
        const data::Definition* d = content.find(STRUCTURE_STYLE_KIND, r.key);
        if (d == nullptr) {
            continue;
        }
        StructureStyle s;
        s.race = r.id;
        s.key = r.key;
        for (std::size_t i = 0; i < STRUCTURE_STYLE_FIELD_COUNT; ++i) {
            set_structure_style_field(s, i, d->record.get_int(STYLE_FIELDS[i].name));
        }
        out.push_back(std::move(s));
    }
    return out;
}

std::vector<std::string> structure_styles_races_problems(const data::ContentSet& content) {
    std::vector<std::string> out;
    const data::KindContent* races = content.find_kind(data::RACE_KIND);
    if (races == nullptr) {
        return out;
    }
    for (const data::Definition& d : races->definitions) {
        if (content.find(STRUCTURE_STYLE_KIND, d.id) == nullptr) {
            out.push_back("structure_style: no style for race '" + d.id + "'");
        }
    }
    return out;
}

std::vector<db::StructureStyleRow> structure_style_rows(std::span<const StructureStyle> styles) {
    std::vector<db::StructureStyleRow> out;
    for (const StructureStyle& s : styles) {
        out.push_back(db::StructureStyleRow{s.race, s.key, s.scale, s.built, s.descent, s.storeys_add, s.storey_dm,
                                            s.hall_m});
    }
    return out;
}

std::optional<std::vector<StructureStyle>> structure_styles_from_rows(std::span<const db::StructureStyleRow> rows,
                                                                      std::span<const db::RaceRow> races,
                                                                      std::int64_t* bad) {
    const auto refuse = [bad](std::int64_t race) -> std::optional<std::vector<StructureStyle>> {
        if (bad != nullptr) {
            *bad = race;
        }
        return std::nullopt;
    };
    std::vector<StructureStyle> out;
    for (std::size_t n = 0; n < rows.size(); ++n) {
        const db::StructureStyleRow& r = rows[n];
        StructureStyle s{r.race, r.key, r.scale, r.built, r.descent, r.storeys_add, r.storey_dm, r.hall_m};
        if (n == 0) {
            if (!(s == StructureStyle{})) {
                return refuse(r.race);
            }
        } else if (n > races.size()) {
            return refuse(r.race);
        } else if (r.race != races[n - 1U].id || r.key != races[n - 1U].key) {
            return refuse(races[n - 1U].id);  // ST0 names the race whose row is missing or wrong
        }
        for (std::size_t i = 0; i < STRUCTURE_STYLE_FIELD_COUNT; ++i) {
            const std::int64_t v = structure_style_field(s, i);
            if (v < STYLE_FIELDS[i].min || v > STYLE_FIELDS[i].max) {
                return refuse(r.race);
            }
        }
        if (structure_style_values_problem(s)) {
            return refuse(r.race);
        }
        out.push_back(std::move(s));
    }
    if (out.size() != races.size() + 1U) {
        return refuse(out.size() <= races.size() && !out.empty() ? races[out.size() - 1U].id : 0);
    }
    return out;
}

// --- 13.1 --------------------------------------------------------------------------------------------

std::vector<db::StructureDiggerRow> structure_digger_rows(const data::ContentSet& content,
                                                          std::span<const db::MonsterKindRow> monster_kinds,
                                                          std::span<const db::BeastRow> beasts,
                                                          std::span<const db::CreatureKindTableRow> creature_kinds) {
    std::vector<db::StructureDiggerRow> out;
    for (const db::MonsterKindRow& r : monster_kinds) {
        if (digs_of(content, "monster", r.key) == 1) {
            out.push_back(db::StructureDiggerRow{1, r.id});
        }
    }
    for (const db::BeastRow& r : beasts) {
        if (digs_of(content, "beast", r.key) == 1) {
            out.push_back(db::StructureDiggerRow{2, r.id});
        }
    }
    for (const db::CreatureKindTableRow& r : creature_kinds) {
        if (digs_of(content, "creature", r.key) == 1) {
            out.push_back(db::StructureDiggerRow{3, r.id});
        }
    }
    return out;
}

// --- 15 --------------------------------------------------------------------------------------------

const std::array<StructureFieldSpec, STRUCTURES_FIELD_COUNT>& structures_fields() noexcept {
    return TUNING_FIELDS;
}
std::int64_t structures_field(const StructuresTuning& t, std::size_t k) noexcept {
    StructuresTuning copy = t;
    const std::int64_t* p = tuning_ptr(copy, k);
    return p != nullptr ? *p : 0;
}
void set_structures_field(StructuresTuning& t, std::size_t k, std::int64_t v) noexcept {
    if (std::int64_t* p = tuning_ptr(t, k)) {
        *p = v;
    }
}
std::string structures_meta_key(std::size_t k) {
    return "structures." + std::string(k < STRUCTURES_FIELD_COUNT ? TUNING_FIELDS[k].name : std::string_view{});
}
const std::array<std::string_view, STRUCTURES_COUNTER_COUNT>& structures_counter_keys() noexcept {
    return COUNTER_KEYS;
}
std::int64_t structures_counter(const StructuresCounters& c, std::size_t k) noexcept {
    StructuresCounters copy = c;
    const std::int64_t* p = counter_ptr(copy, k);
    return p != nullptr ? *p : 0;
}
void set_structures_counter(StructuresCounters& c, std::size_t k, std::int64_t v) noexcept {
    if (std::int64_t* p = counter_ptr(c, k)) {
        *p = v;
    }
}

std::optional<std::string> structures_order_problem(const StructuresTuning& t) {
    const char* m = nullptr;
    if (t.quarter_pop_2 > t.quarter_pop_3) {
        m = "quarter_pop_2 is above quarter_pop_3";
    } else if (t.collapse_2 > t.collapse_3 || t.collapse_3 > t.collapse_4) {
        m = "collapse chances descend";
    } else if (t.damage_2 > t.damage_3 || t.damage_3 > t.damage_4) {
        m = "damage chances descend";
    } else if (t.cavein_2 > t.cavein_3 || t.cavein_3 > t.cavein_4) {
        m = "cavein chances descend";
    } else if (t.storeys_lost_2 > t.storeys_lost_3 || t.storeys_lost_3 > t.storeys_lost_4) {
        m = "lost storeys descend";
    } else if (t.burrow_mouth_min > t.burrow_mouth_max) {
        m = "burrow_mouth_min is above burrow_mouth_max";
    } else if (t.hold_rooms_min > t.hold_rooms_max) {  // P6-09d 10
        m = "hold_rooms_min is above hold_rooms_max";
    } else if (t.hold_hub_shift_min > t.hold_hub_shift_max) {  // P6-09d r3 10
        m = "hold_hub_shift_min is above hold_hub_shift_max";
    } else if (t.hold_sink_levels > 0 && t.hold_sink_levels < t.quarter_levels_max) {
        m = "hold_sink_levels is below quarter_levels_max";
    }
    return m != nullptr ? std::optional<std::string>(std::string("structures: ") + m) : std::nullopt;
}

StructuresTuning structures_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_STRUCTURES_ID);
    if (d == nullptr) {
        structures_detail::fail("tuning: the content has no definition derive.structures");
    }
    StructuresTuning t;
    for (std::size_t k = 0; k < STRUCTURES_FIELD_COUNT; ++k) {
        set_structures_field(t, k, d->record.get_int(TUNING_FIELDS[k].name));
    }
    return t;
}

// --- 2 ---------------------------------------------------------------------------------------------

std::array<std::int64_t, 4> structure_room_rect(PlanVec en, int facing, const StructureRect& r) noexcept {
    const PlanVec a = structure_local_to_plan(en, facing, 2 * r.f0, 2 * r.r0);
    const PlanVec b = structure_local_to_plan(en, facing, 2 * r.f1, 2 * r.r1);
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)};
}

std::vector<PlanVec> structure_outline(std::int64_t f0, std::int64_t r0, std::int64_t f1, std::int64_t r1,
                                       const std::array<std::int64_t, 8>& c) {
    const std::array<PlanVec, 8> raw = {PlanVec{f0 + c[0], r0}, PlanVec{f1 - c[2], r0}, PlanVec{f1, r0 + c[3]},
                                        PlanVec{f1, r1 - c[5]}, PlanVec{f1 - c[4], r1}, PlanVec{f0 + c[6], r1},
                                        PlanVec{f0, r1 - c[7]}, PlanVec{f0, r0 + c[1]}};
    std::vector<PlanVec> out;
    for (const PlanVec& p : raw) {
        if (out.empty() || !(out.back() == p)) {
            out.push_back(p);
        }
    }
    if (out.size() > 1U && out.back() == out.front()) {
        out.pop_back();
    }
    return out;
}

std::optional<std::int64_t> structure_catacomb(const StructuresTuning& tuning, std::int64_t n, std::int64_t p,
                                               std::int64_t a, std::int64_t t) noexcept {
    const bool major =
        n >= tuning.catacomb_tombs || (n >= 2 && (p >= tuning.catacomb_pop || a >= tuning.catacomb_years));
    if (!major) {
        return std::nullopt;
    }
    const std::int64_t want = tuning.catacomb_levels + (n >= 2 * tuning.catacomb_tombs ? 1 : 0);
    return std::min<std::int64_t>(4, std::max(t, want));
}

std::vector<StructureRect> structure_split_sorted(std::vector<StructureRect> leaves, bool force,
                                                  const StructureRect& rect) {
    if (force && leaves.size() == 1U) {
        const bool along_f = rect.wf() >= rect.wr();
        StructureRect low = rect, high = rect;
        if (along_f) {
            low.f1 = high.f0 = rect.f0 + rect.wf() / 2;
        } else {
            low.r1 = high.r0 = rect.r0 + rect.wr() / 2;
        }
        if (low.wf() >= 1 && low.wr() >= 1 && high.wf() >= 1 && high.wr() >= 1) {
            leaves = {low, high};
        }
    }
    std::stable_sort(leaves.begin(), leaves.end(), [](const StructureRect& a, const StructureRect& b) {
        return std::make_pair(a.f0, a.r0) < std::make_pair(b.f0, b.r0);
    });
    return leaves;
}

// --- the indexed inputs -------------------------------------------------------------------------------

namespace structures_detail {

namespace {

int sgn(std::int64_t a) noexcept {
    return a > 0 ? 1 : (a < 0 ? -1 : 0);
}

// PlanIndex's star test: p inside the fan of triangles (c, v_k, v_k+1).
bool star_inside(PlanVec c, const std::array<PlanVec, 16>& v, PlanVec p) noexcept {
    for (std::size_t k = 0; k < 16; ++k) {
        const PlanVec a = v[k], b = v[(k + 1) % 16];
        const std::int64_t a2 = plan_cross(a - c, b - c);
        if (a2 == 0) {
            continue;
        }
        const int s = sgn(a2);
        const int s1 = sgn(plan_cross(a - c, p - c));
        const int s2 = sgn(plan_cross(b - a, p - a));
        const int s3 = sgn(plan_cross(c - b, p - b));
        if ((s1 == 0 || s1 == s) && (s2 == 0 || s2 == s) && (s3 == 0 || s3 == s)) {
            return true;
        }
    }
    return false;
}

const db::PlanKitRow* plan_kit(std::span<const db::PlanKitRow> kits, std::int64_t race) noexcept {
    for (const db::PlanKitRow& k : kits) {
        if (k.race == race) {
            return &k;
        }
    }
    return nullptr;
}

// PlanIndex::below for the plots of one plan.
void mark_below(PlanInfo& p, std::span<const db::PlanKitRow> kits) {
    const db::PlanKitRow* kit = plan_kit(kits, p.row->kit);
    if (kit == nullptr || kit->above >= 1000) {
        return;
    }
    const Part* surface = nullptr;
    for (const Part& q : p.parts) {
        if (q.kind == PART_SURFACE) {
            surface = &q;
            break;
        }
    }
    std::array<PlanVec, 16> ring{};
    const bool all_below = surface == nullptr || surface->pts.size() != 16U;
    if (!all_below) {
        const bool walled = p.row->walled == 1 && p.row->form != FORM_MOUNTAIN;
        const db::PlanKitRow* ok = plan_kit(kits, p.row->owner_kit);
        const std::int64_t inset = walled && ok != nullptr ? ok->wall_inset : 0;
        for (std::size_t k = 0; k < 16; ++k) {
            const PlanVec sv = surface->pts[k];
            const std::int64_t sk = plan_isqrt(plan_len2(sv - p.c));
            std::int64_t best = 0;
            for (std::int64_t q = sk + 2; q >= 0 && q >= sk - 4; --q) {
                if (p.c + plan_off(q, static_cast<std::int64_t>(k)) == sv) {
                    best = q;
                    break;
                }
            }
            ring[k] = p.c + plan_off(std::max<std::int64_t>(0, best - inset), static_cast<std::int64_t>(k));
        }
    }
    for (Part& q : p.parts) {
        if (q.kind != PART_PLOT) {
            continue;
        }
        if (all_below) {
            q.below = true;
            continue;
        }
        for (const PlanVec& v : q.pts) {
            if (!star_inside(p.c, ring, v)) {
                q.below = true;
                break;
            }
        }
    }
}

// 4.2: the plot use of a site kind, 0 none.
int plot_use(std::int64_t kind) noexcept {
    switch (kind) {
        case 3: return 28;
        case 4: return 15;
        case 5: return 24;
        case 6: return 12;
        case 7: return 25;
        case 8: return 13;
        case 9: return 14;
        case 10: return 26;
        default: return 0;
    }
}

int plot_of(const PlanInfo* p, std::int64_t ref, int use) noexcept {
    if (p == nullptr || use == 0) {
        return 0;
    }
    for (const Part& q : p->parts) {
        if (q.kind == PART_PLOT && q.ref == ref && q.use == use) {
            return q.seq;
        }
    }
    return 0;
}

}  // namespace

bool PlanInfo::inside(PlanVec m) const noexcept {
    if (!has_footprint) {
        return false;
    }
    const PlanVec p = m - o;
    if (p.x < bx0 || p.x > bx1 || p.y < by0 || p.y > by1) {
        return false;
    }
    return star_inside(c, footprint, p);
}

World::World(const StructureInputs& inputs) : in(inputs) {
    ks = stream_key(in.seed, streams::derive_structures_shape);
    kg = stream_key(in.seed, streams::derive_structures_grow);
    kw = stream_key(in.seed, streams::derive_structures_wear);
    ko = stream_key(in.seed, streams::derive_structures_rough);
    if (in.kits.size() != 13U || in.styles.empty()) {
        fail("input precondition: the kits or styles are missing");
    }
    index_plans();
    index_sites();
    for (const db::EventRow& e : in.events) {
        if (e.kind == 98 && e.settlement > 0) {
            event98_.emplace_back(e.settlement, e.id);
        }
    }
    std::stable_sort(event98_.begin(), event98_.end());
    classify();
    prepass();
}

void World::index_plans() {
    plans.reserve(in.site_plans.size());
    std::size_t at = 0;
    for (const db::SitePlanRow& r : in.site_plans) {
        PlanInfo p;
        p.row = &r;
        p.o = PlanVec{16 * r.anchor_x + 8, 16 * r.anchor_y + 8};
        p.c = PlanVec{r.cx, r.cy};
        while (at < in.plan_parts.size() && in.plan_parts[at].plan < r.id) {
            ++at;
        }
        for (; at < in.plan_parts.size() && in.plan_parts[at].plan == r.id; ++at) {
            const db::PlanPartRow& q = in.plan_parts[at];
            Part part;
            part.seq = static_cast<int>(q.seq);
            part.kind = static_cast<int>(q.kind);
            part.use = static_cast<int>(q.use);
            part.ref = q.ref;
            part.width = q.width;
            if (std::optional<std::vector<PlanVec>> pts = decode_plan_points(q.points)) {
                part.pts = std::move(*pts);
            }
            if (part.seq != static_cast<int>(p.parts.size()) + 1) {
                fail("input precondition: plan parts are not in seq order");
            }
            p.parts.push_back(std::move(part));
        }
        for (const Part& q : p.parts) {
            if (q.kind == PART_FOOTPRINT && q.pts.size() == 16U) {
                p.has_footprint = true;
                p.bx0 = p.bx1 = q.pts[0].x;
                p.by0 = p.by1 = q.pts[0].y;
                for (std::size_t k = 0; k < 16; ++k) {
                    p.footprint[k] = q.pts[k];
                    p.bx0 = std::min(p.bx0, q.pts[k].x);
                    p.bx1 = std::max(p.bx1, q.pts[k].x);
                    p.by0 = std::min(p.by0, q.pts[k].y);
                    p.by1 = std::max(p.by1, q.pts[k].y);
                }
                break;
            }
        }
        // the centre is a vertex of every fan triangle
        p.bx0 = std::min(p.bx0, p.c.x);
        p.bx1 = std::max(p.bx1, p.c.x);
        p.by0 = std::min(p.by0, p.c.y);
        p.by1 = std::max(p.by1, p.c.y);
        mark_below(p, in.plan_kits);
        const db::PlanKitRow* kit = plan_kit(in.plan_kits, r.kit);
        if (!p.parts.empty() && kit != nullptr && kit->above < 1000 && kit->tunnel > 0) {
            for (const Part& q : p.parts) {
                if (q.kind == PART_TUNNEL || (q.kind == PART_PLOT && q.below)) {
                    p.below_settlement = true;
                    break;
                }
            }
        }
        if (r.owner_type == PLAN_OWNER_SETTLEMENT) {
            if (const db::SettlementRow* s = settlement(r.owner_id)) {
                p.population = s->population;
                if (s->ruined_year) {
                    const auto lo = std::lower_bound(
                        in.census.begin(), in.census.end(), std::make_pair(s->id, *s->ruined_year),
                        [](const db::SettlementCensusRow& c, std::pair<std::int64_t, std::int64_t> k) {
                            return std::make_pair(c.settlement, c.year) < k;
                        });
                    if (lo != in.census.begin() && std::prev(lo)->settlement == s->id) {
                        p.population = std::prev(lo)->population;
                    }
                }
                p.age = r.year - s->founded_year;
            }
            plan_by_settlement_.emplace_back(r.owner_id, plans.size());
        }
        plans.push_back(std::move(p));
    }
    std::stable_sort(plan_by_settlement_.begin(), plan_by_settlement_.end());
}

void World::index_sites() {
    for (const db::SiteRow& s : in.sites) {
        if (s.kind < 1 || s.kind > 10) {
            continue;
        }
        SiteFact f;
        f.id = s.id;
        f.kind = s.kind;
        f.region = s.region;
        f.x = s.x;
        f.y = s.y;
        f.settlement = s.settlement;
        f.founder_civ = s.founder_civ;
        f.origin_year = s.origin_year;
        f.ended_year = s.ended_year;
        f.ending = s.ending;
        sites.push_back(f);
    }
    for (std::size_t i = 0; i < in.derived_sites.size(); ++i) {
        const db::DerivedSiteRow& d = in.derived_sites[i];
        if (d.kind != SITE_KIND_BARROW && d.kind != SITE_KIND_TOMB && d.kind != SITE_KIND_RUIN &&
            d.kind != SITE_KIND_DEN) {
            continue;
        }
        SiteFact f;
        f.id = d.id;
        f.kind = d.kind;
        f.region = d.region;
        f.x = d.x;
        f.y = d.y;
        f.settlement = d.settlement;
        f.founder_civ = d.founder_civ;
        f.origin_year = d.origin_year;
        f.derived = true;
        f.key = i < in.derived_keys.size() ? in.derived_keys[i] : 0;
        if (d.kind == SITE_KIND_TOMB) {
            const db::FigureRow* fig = by_id(in.figures, f.key);
            f.ruler_tomb = fig != nullptr && fig->role == 1;
        }
        sites.push_back(f);
    }
    std::stable_sort(sites.begin(), sites.end(), [](const SiteFact& a, const SiteFact& b) { return a.id < b.id; });
}

const db::SettlementRow* World::settlement(std::int64_t id) const noexcept {
    return by_id(in.settlements, id);
}
const SiteFact* World::site(std::int64_t id) const noexcept {
    const auto it =
        std::lower_bound(sites.begin(), sites.end(), id, [](const SiteFact& f, std::int64_t v) { return f.id < v; });
    return it != sites.end() && it->id == id ? &*it : nullptr;
}
const SiteClass* World::cls(std::int64_t s) const noexcept {
    const auto it = std::lower_bound(classes.begin(), classes.end(), s,
                                     [](const SiteClass& f, std::int64_t v) { return f.site < v; });
    return it != classes.end() && it->site == s ? &*it : nullptr;
}
const db::DungeonTableRow* World::dungeon(std::int64_t s) const noexcept {
    const auto it = std::lower_bound(in.dungeons.begin(), in.dungeons.end(), s,
                                     [](const db::DungeonTableRow& d, std::int64_t v) { return d.site < v; });
    return it != in.dungeons.end() && it->site == s ? &*it : nullptr;
}
const PlanInfo* World::plan(std::int64_t id) const noexcept {
    const auto it = std::lower_bound(plans.begin(), plans.end(), id,
                                     [](const PlanInfo& p, std::int64_t v) { return p.row->id < v; });
    return it != plans.end() && it->row->id == id ? &*it : nullptr;
}
const PlanInfo* World::plan_of_settlement(std::int64_t s) const noexcept {
    const auto it = std::lower_bound(plan_by_settlement_.begin(), plan_by_settlement_.end(),
                                     std::make_pair(s, std::size_t{0}));
    return s > 0 && it != plan_by_settlement_.end() && it->first == s ? &plans[it->second] : nullptr;
}
const Pre* World::pre_of(std::int64_t id) const noexcept {
    return id >= 1 && static_cast<std::size_t>(id) <= pre.size() ? &pre[static_cast<std::size_t>(id) - 1U] : nullptr;
}
const Pre* World::hold_of(std::int64_t s) const noexcept {
    for (const Pre& p : pre) {
        if (!p.hold) {
            break;
        }
        if (p.owner == s) {
            return &p;
        }
    }
    return nullptr;
}
std::int64_t World::race_of_civ(std::int64_t civ) const noexcept {
    const db::CivilizationRow* c = by_id(in.civilizations, civ);
    return c != nullptr ? c->race : 0;
}
const StructureStyle& World::style(std::int64_t race) const noexcept {
    for (const StructureStyle& s : in.styles) {
        if (s.race == race) {
            return s;
        }
    }
    return in.styles.front();
}

Occupant World::occupant(std::int64_t s) const noexcept {
    const db::CreaturePlaceTableRow* place = nullptr;
    if (s != 0) {
        for (const db::CreaturePlaceTableRow& p : in.creature_places) {
            if (p.site == s) {
                place = &p;
                break;
            }
        }
    }
    const db::DungeonTableRow* d = dungeon(s);
    if (d == nullptr) {
        return place != nullptr ? Occupant{8, place->id} : Occupant{};
    }
    if (place != nullptr && (place->role == 1 || place->role == 2)) {  // a tenant or a successor
        return Occupant{8, place->id};
    }
    return d->inhabitant_type != 0 ? Occupant{static_cast<int>(d->inhabitant_type), d->inhabitant} : Occupant{};
}

bool World::digs(const Occupant& q) const noexcept {
    std::int64_t c = 0, ref = 0;
    if (q.type == 1 || q.type == 2) {
        const db::MonsterRow* m = by_id(in.monsters, q.id);
        c = 1;
        ref = m != nullptr ? m->kind : 0;
    } else if (q.type == 7) {
        c = 1;
        ref = q.id;
    } else if (q.type == 6) {
        c = 2;
        ref = q.id;
    } else if (q.type == 8) {
        const db::CreaturePlaceTableRow* p = by_id(in.creature_places, q.id);
        c = 3;
        ref = p != nullptr ? p->kind : 0;
    }
    if (c == 0 || ref == 0) {
        return false;
    }
    return std::binary_search(in.diggers.begin(), in.diggers.end(), db::StructureDiggerRow{c, ref},
                              [](const db::StructureDiggerRow& a, const db::StructureDiggerRow& b) {
                                  return std::make_pair(a.cls, a.ref) < std::make_pair(b.cls, b.ref);
                              });
}

std::int64_t World::prize_count(std::int64_t s) const noexcept {
    std::int64_t n = 0;
    for (const db::DungeonPrizeRow& p : in.prizes) {
        n += p.site == s ? 1 : 0;
    }
    return n;
}
std::vector<HoldThing> World::hold_things(const Pre& hold) const {
    std::vector<HoldThing> out;
    if (!hold.hold || hold.plan == nullptr || hold.plan->row == nullptr) {
        return out;
    }
    const std::int64_t u = hold.owner, plan_id = hold.plan->row->id;
    const auto covered = [&hold](std::int64_t x) {
        return std::binary_search(hold.covered.begin(), hold.covered.end(), x);
    };
    // 1. things at a plot of the hold, ascending site
    for (const SiteClass& c : classes) {
        if (c.role != SITE_ROLE_PLOT || c.plan != plan_id || c.part == 0 || covered(c.site)) {
            continue;
        }
        for (const db::SpellbookTableRow& b : in.spellbooks) {
            if (b.site == c.site) {
                out.push_back(HoldThing{ITEM_BOOK, b.id, c.part});
            }
        }
        for (const db::ChronicleRow& r : in.chronicles) {
            if (r.site == c.site) {
                out.push_back(HoldThing{ITEM_CHRONICLE, r.id, c.part});
            }
        }
    }
    // 2. things of the settlement: a plundered copy; the annals a capital
    // keeps or its plain ruin holds, a plundered or carried roll
    for (const db::SpellbookTableRow& b : in.spellbooks) {
        if (b.settlement == u && b.site == 0) {
            out.push_back(HoldThing{ITEM_BOOK, b.id, 0});
        }
    }
    for (const db::ChronicleRow& r : in.chronicles) {
        if (r.settlement != u) {
            continue;
        }
        bool here = r.site == 0;
        if (!here && !covered(r.site)) {
            const SiteClass* c = cls(r.site);
            const SiteFact* f = site(r.site);
            here = c != nullptr && c->role == SITE_ROLE_PLAN && f != nullptr && f->settlement == u;
        }
        if (here) {
            out.push_back(HoldThing{ITEM_CHRONICLE, r.id, 0});
        }
    }
    return out;
}
bool World::vault_needed(std::int64_t s) const noexcept {
    const db::DungeonTableRow* d = dungeon(s);
    return d != nullptr && (d->goal_type == GOAL_BOOK || prize_count(s) > 0);
}
bool World::in_map(PlanVec m) const noexcept {
    return m.x >= 0 && m.y >= 0 && m.x < 16 * in.n && m.y < 16 * in.n;
}
bool World::wet(PlanVec m) const noexcept {
    return plan_wet(in.ground, m.x, m.y);
}
bool World::in_footprint(PlanVec m, std::int64_t own) const noexcept {
    for (const PlanInfo& p : plans) {
        if (own != 0 && p.row->owner_type == PLAN_OWNER_SETTLEMENT && p.row->owner_id == own) {
            continue;
        }
        if (p.inside(m)) {
            return true;
        }
    }
    return false;
}

namespace {
std::int64_t value_of(std::span<const db::EventValueRow> values, std::int64_t event, std::int64_t seq) noexcept {
    auto it = std::lower_bound(values.begin(), values.end(), event,
                               [](const db::EventValueRow& v, std::int64_t e) { return v.event < e; });
    for (; it != values.end() && it->event == event; ++it) {
        if (it->seq == seq) {
            return it->value;
        }
    }
    return 0;
}
}  // namespace

std::int64_t World::warren_depth(std::int64_t s) const noexcept {
    std::int64_t d = 0;
    for (auto it = std::lower_bound(event98_.begin(), event98_.end(), std::make_pair(s, std::int64_t{0}));
         it != event98_.end() && it->first == s; ++it) {
        d = std::max(d, value_of(in.event_values, it->second, 1));
    }
    return std::min<std::int64_t>(3, d);
}
std::int64_t World::warren_event(std::int64_t s, std::int64_t k) const noexcept {
    for (auto it = std::lower_bound(event98_.begin(), event98_.end(), std::make_pair(s, std::int64_t{0}));
         it != event98_.end() && it->first == s; ++it) {
        if (value_of(in.event_values, it->second, 1) >= k) {
            return it->second;
        }
    }
    return 0;
}
std::int64_t World::warren_seal(std::int64_t s) const noexcept {
    std::int64_t best = 0;
    for (const db::EventRow& e : in.events) {
        if (e.kind == 99 && e.settlement == s) {
            best = e.id;
        }
    }
    return best;
}
std::int64_t World::mine_event(std::int64_t mine, std::int64_t depth) const noexcept {
    for (const db::EventRow& e : in.events) {
        if (e.kind != 93 || value_of(in.event_values, e.id, 1) < depth) {
            continue;
        }
        auto it = std::lower_bound(in.event_participants.begin(), in.event_participants.end(), e.id,
                                   [](const db::EventParticipantRow& p, std::int64_t v) { return p.event < v; });
        for (; it != in.event_participants.end() && it->event == e.id; ++it) {
            if (it->entity_type == STRUCTURE_OWNER_SITE && it->entity_id == mine) {
                return e.id;
            }
        }
    }
    return 0;
}
std::int64_t World::stone_at(PlanVec m) const noexcept {
    if (!in_map(m)) {
        return 0;
    }
    const auto at = static_cast<std::size_t>((m.y / 16) * in.n + m.x / 16);
    const std::uint16_t d = at < in.rock_layer.size() ? in.rock_layer[at] : std::uint16_t{0};
    return d >= 1U && d <= in.rock_type.size() ? in.rock_type[d - 1U] : 0;
}
std::int64_t World::ore_at(PlanVec m) const noexcept {
    if (!in_map(m)) {
        return 0;
    }
    const auto at = static_cast<std::size_t>((m.y / 16) * in.n + m.x / 16);
    return at < in.ore.size() ? in.ore[at] : 0;
}
std::int64_t World::height(PlanVec m) const noexcept {
    return plan_height_mm(in.ground, m.x, m.y);
}

// --- 4.2 ---------------------------------------------------------------------------------------------

void World::classify() {
    // the first ruler tomb of every burial ground (P6-04 6.5)
    std::vector<std::pair<std::int64_t, std::int64_t>> first;  // (settlement, tomb)
    for (const SiteFact& f : sites) {
        if (f.ruler_tomb && f.settlement > 0) {
            first.emplace_back(f.settlement, f.id);
        }
    }
    std::stable_sort(first.begin(), first.end());
    first.erase(std::unique(first.begin(), first.end(), [](const auto& a, const auto& b) { return a.first == b.first; }),
                first.end());
    const auto first_tomb = [&first](std::int64_t s) {
        const auto it = std::lower_bound(first.begin(), first.end(), std::make_pair(s, std::int64_t{0}));
        return it != first.end() && it->first == s ? it->second : 0;
    };
    for (const SiteFact& f : sites) {
        SiteClass c;
        c.site = f.id;
        c.owner = f.id;
        const std::int64_t s = f.settlement;
        const PlanInfo* p = plan_of_settlement(s);
        const bool below = p != nullptr && p->below_settlement;
        const bool row = dungeon(f.id) != nullptr;
        const int plot = plot_of(p, f.id, plot_use(f.kind));
        const auto own = [&c](int type) {
            c.role = SITE_ROLE_OWNER;
            c.type = type;
        };
        const auto member = [&c, s]() {
            c.role = SITE_ROLE_MEMBER;
            c.type = ST_HOLD;
            c.owner = s;
        };
        const auto at_plot = [&c, p, plot]() {
            if (plot != 0) {
                c.plan = p->row->id;
                c.part = plot;
            }
        };
        const auto plot_or = [&](int wild_type) {  // rows "plot / s = 0"
            if (plot != 0) {
                c.role = SITE_ROLE_PLOT;
                at_plot();
            } else if (s == 0 && wild_type != 0) {
                own(wild_type);
            } else {
                c.role = SITE_ROLE_NONE;
            }
        };
        const auto undercroft = [&]() {
            own(ST_UNDERCROFT);
            if (p != nullptr && !p->parts.empty()) {
                c.plan = p->row->id;
                for (const int use : {11, 27, 30, 31, 10}) {
                    for (const Part& q : p->parts) {
                        if (q.kind == PART_PLOT && q.use == use) {
                            c.part = q.seq;
                            break;
                        }
                    }
                    if (c.part != 0) {
                        break;
                    }
                }
            }
        };
        switch (f.kind) {
            case 1:
            case SITE_KIND_DEN:
                if (s > 0 && below) {
                    member();
                } else if (s > 0) {
                    undercroft();
                } else {
                    own(ST_LAIR);
                }
                break;
            case 2: own(ST_OUTPOST); break;
            case 3:
                own(ST_MINE);
                if (s > 0 && below) {
                    c.child = true;
                    c.plan = p->row->id;
                    c.part = plot;
                } else {
                    at_plot();
                }
                break;
            case 4: plot_or(ST_TOWER); break;
            case 5: plot_or(ST_SHRINE); break;
            case 6:
                if (row) {
                    own(ST_TEMPLE);
                    at_plot();
                } else {
                    plot_or(ST_TEMPLE);
                }
                break;
            case 7:
                own(ST_SANCTUM);
                at_plot();
                break;
            case 8: plot_or(0); break;
            case 9: plot_or(ST_SEAT); break;
            case 10: plot_or(0); break;
            case SITE_KIND_BARROW: own(ST_BARROW); break;
            case SITE_KIND_TOMB:
                if (f.ruler_tomb) {
                    const std::int64_t head = s > 0 ? first_tomb(s) : f.id;
                    if (head == f.id || head == 0) {
                        own(ST_NECROPOLIS);
                        const int burial = plot_of(p, f.id, 16);
                        if (burial != 0) {
                            c.plan = p->row->id;
                            c.part = burial;
                        }
                    } else {
                        c.role = SITE_ROLE_MEMBER;
                        c.type = ST_NECROPOLIS;
                        c.owner = head;
                    }
                } else {
                    own(ST_TOMB);
                }
                break;
            case SITE_KIND_RUIN:
                if (row && below) {
                    member();
                } else if (row) {
                    undercroft();
                } else {
                    c.role = SITE_ROLE_PLAN;
                    c.plan = p != nullptr ? p->row->id : 0;
                }
                break;
            default: c.role = SITE_ROLE_NONE; break;
        }
        if (c.role == SITE_ROLE_NONE) {
            ++counters.unplanned;
        }
        classes.push_back(c);
    }
}

// --- 4.4 ---------------------------------------------------------------------------------------------

void World::prepass() {
    const StructuresTuning& t = in.tuning;
    // holds, ascending settlement
    std::vector<std::pair<std::int64_t, const PlanInfo*>> holds;
    for (const PlanInfo& p : plans) {
        if (p.below_settlement && p.row->owner_type == PLAN_OWNER_SETTLEMENT) {
            holds.emplace_back(p.row->owner_id, &p);
        }
    }
    std::stable_sort(holds.begin(), holds.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [s, p] : holds) {
        Pre q;
        q.hold = true;
        q.type = ST_HOLD;
        q.owner = s;
        q.kappa = s;
        q.w = STRUCTURE_WAY_HOLD;
        q.plan = p;
        q.race = p->row->kit;
        pre.push_back(std::move(q));
    }
    for (const SiteClass& c : classes) {
        if (c.role != SITE_ROLE_OWNER) {
            continue;
        }
        const SiteFact& f = *site(c.site);
        Pre q;
        q.type = c.type;
        q.owner = c.site;
        q.kappa = c.site;
        q.w = STRUCTURE_WAY_SITE;
        q.plan = c.plan != 0 ? plan(c.plan) : nullptr;
        q.part = c.part;
        q.at_plot = q.plan != nullptr;
        if (c.type == ST_UNDERCROFT) {
            q.race = q.plan != nullptr ? q.plan->row->kit : race_of_civ(f.founder_civ);
        } else if (c.type == ST_LAIR || c.type == ST_OUTPOST) {
            q.race = 0;
        } else {
            q.race = race_of_civ(f.founder_civ);
        }
        pre.push_back(std::move(q));
    }
    for (std::size_t i = 0; i < pre.size(); ++i) {
        pre[i].id = static_cast<std::int64_t>(i) + 1;
    }
    // covered sites
    for (const SiteClass& c : classes) {
        if (c.role != SITE_ROLE_OWNER && c.role != SITE_ROLE_MEMBER) {
            continue;
        }
        for (Pre& q : pre) {
            const bool mine = c.role == SITE_ROLE_OWNER ? (!q.hold && q.owner == c.site)
                                                        : (c.type == ST_HOLD ? (q.hold && q.owner == c.owner)
                                                                             : (!q.hold && q.owner == c.owner));
            if (mine) {
                q.covered.push_back(c.site);
                break;
            }
        }
    }
    for (Pre& q : pre) {
        const StructureStyle& st = style(q.race);
        q.kit.k = in.kits[static_cast<std::size_t>(q.type) - 1U];
        q.kit.scale = st.scale;
        q.kit.shape = q.kit.k.shape == 1 ? st.built : q.kit.k.shape;
        q.kit.descent = q.kit.k.descent == 0 ? st.descent : q.kit.k.descent;
        q.kit.storey_dm = st.storey_dm;
        q.kit.hall_m = st.hall_m;
        q.kit.storeys_add = st.storeys_add;
        const SiteFact* owner = q.hold ? nullptr : site(q.owner);
        const db::SettlementRow* town = settlement(q.hold ? q.owner : owner->settlement);
        if (!q.hold) {
            const SiteClass* c = cls(q.owner);
            if (c->child) {
                const Pre* h = hold_of(owner->settlement);
                q.parent = h != nullptr ? h->id : 0;
            }
        }
        // T
        std::int64_t levels = 1;
        bool any_occupant = false;
        for (const std::int64_t s : q.covered) {
            const db::DungeonTableRow* d = dungeon(s);
            if (d != nullptr) {
                q.has_row = true;
                if (!q.hold) {
                    levels = std::max(levels, d->levels);
                }
            }
            const Occupant o = occupant(s);
            any_occupant = any_occupant || (o.type != 0 && o.type != 3);
            if (q.digger_site == 0 && digs(o)) {
                q.digger_site = s;
            }
        }
        if (!q.hold && q.type != ST_NECROPOLIS) {
            const db::DungeonTableRow* d = dungeon(q.owner);
            levels = d != nullptr ? d->levels : 1;
        }
        levels = std::min(STRUCTURE_LEVELS_MAX, std::max<std::int64_t>(1, levels));
        q.levels_rows = static_cast<int>(levels);
        if (q.type == ST_NECROPOLIS) {
            const PlanInfo* tp = plan_of_settlement(owner->settlement);
            const std::int64_t pop = tp != nullptr ? tp->population : 0, age = tp != nullptr ? tp->age : 0;
            if (const std::optional<std::int64_t> tc =
                    structure_catacomb(t, static_cast<std::int64_t>(q.covered.size()), pop, age, levels)) {
                q.catacomb = true;
                levels = *tc;
                ++counters.catacombs;
            }
        }
        q.levels = static_cast<int>(levels);
        q.plain = q.kit.k.sealed_door == 1 && !q.has_row && !q.catacomb &&
                  (q.type != ST_NECROPOLIS || q.covered.size() == 1U);
        // 12.1
        const bool ruin = town != nullptr && town->ruined_year.has_value();
        bool ended = false, violent = false;
        if (q.hold || q.type == ST_UNDERCROFT) {
            ended = ruin;
            violent = ruin && (town->ending == 1 || town->ending == 2);
        }
        if (owner != nullptr) {
            ended = ended || owner->ended_year.has_value();
            violent = violent ||
                      (owner->ending > 0 && owner->ending < 16 && ((t.fallen_site_endings >> owner->ending) & 1) == 1);
        }
        if (q.type == ST_TOMB || q.type == ST_NECROPOLIS || q.type == ST_BARROW) {
            q.state = any_occupant ? STATE_TAKEN : (!q.has_row ? STATE_SEALED : STATE_ABANDONED);
        } else if (q.type == ST_LAIR) {
            q.state = any_occupant ? STATE_IN_USE : STATE_ABANDONED;
        } else if (q.type == ST_SANCTUM) {
            if (occupant(q.owner).type == 4) {
                q.state = STATE_IN_USE;
            } else if (any_occupant) {
                q.state = STATE_TAKEN;
            } else if (ended) {
                q.state = violent ? STATE_FALLEN : STATE_ABANDONED;
            } else {
                q.state = STATE_IN_USE;
            }
        } else {
            q.state = any_occupant ? STATE_TAKEN
                                   : (!ended ? STATE_IN_USE : (violent ? STATE_FALLEN : STATE_ABANDONED));
        }
        if (q.state == STATE_IN_USE || q.type == ST_LAIR) {
            q.decay = 0;
        } else {
            std::int64_t from = 0;
            if (q.hold) {
                from = town != nullptr ? (town->ruined_year ? *town->ruined_year : town->founded_year) : 0;
            } else if (owner->ended_year) {
                from = *owner->ended_year;
            } else if (town != nullptr && town->ruined_year) {
                from = *town->ruined_year;
            } else {
                from = owner->origin_year;
            }
            const std::int64_t age = in.end_year - from;
            q.decay = 1;
            for (const std::int64_t y : in.decay_years) {
                q.decay += y <= age ? 1 : 0;
            }
        }
        // 5, 12.2
        const int top = q.at_plot || q.hold || q.parent != 0 ? -1 : static_cast<int>(q.kit.k.top);
        if (q.kit.k.up_max > 0 && q.kit.k.core > 0 && top == 0) {
            const std::uint64_t u = history::draw(ks, static_cast<std::uint64_t>(q.w),
                                                  static_cast<std::uint64_t>(q.kappa), 0, 0);
            const std::int64_t raw =
                q.kit.k.up_min + pick_i(u, q.kit.k.up_max - q.kit.k.up_min + 1) + q.kit.storeys_add;
            q.n_up = static_cast<int>(std::min(STRUCTURE_STOREYS_MAX, std::max<std::int64_t>(1, raw)));
            if (q.decay >= 2) {
                const std::int64_t lost =
                    q.decay == 2 ? t.storeys_lost_2 : (q.decay == 3 ? t.storeys_lost_3 : t.storeys_lost_4);
                q.n_lost = static_cast<int>(std::min<std::int64_t>(q.n_up, lost));
            }
        }
        q.dug = q.kit.k.burrows == 1 && q.digger_site != 0;
        q.door_sealed =
            q.state == STATE_SEALED || (q.kit.k.sealed_door == 1 && q.state == STATE_TAKEN && q.digger_site != 0);
    }
    // 9.5: the candidates in their order; choose_great takes one (R2-1)
    if (t.floor_great == 1) {
        struct Candidate {
            std::int64_t levels = 0, prizes = 0, owner = 0, id = 0;
            bool worthy = false;
        };
        std::vector<Candidate> found;
        for (const Pre& q : pre) {
            const db::DungeonTableRow* const row = q.hold ? nullptr : dungeon(q.owner);
            if (row == nullptr) {
                continue;
            }
            if (q.type != ST_LAIR && q.type != ST_MINE && q.type != ST_UNDERCROFT && q.type != ST_TEMPLE &&
                q.type != ST_SANCTUM && q.type != ST_NECROPOLIS) {
                continue;
            }
            std::int64_t prizes = 0;
            for (const std::int64_t s : q.covered) {
                prizes += prize_count(s);
            }
            // R3-1: worthy with an inhabitant or a goal, or when not in use
            const bool worthy = row->inhabitant_type != 0 || row->goal_type != 0 || q.state != STATE_IN_USE;
            found.push_back(Candidate{q.levels, prizes, q.owner, q.id, worthy});
        }
        // R3-2: great_rank 0 (T, prizes, -owner id), 1 (prizes, T, -owner id),
        // largest first; owners are distinct
        const bool prizes_first = t.great_rank == 1;
        std::stable_sort(found.begin(), found.end(), [prizes_first](const Candidate& a, const Candidate& b) {
            const std::int64_t a1 = prizes_first ? a.prizes : a.levels, b1 = prizes_first ? b.prizes : b.levels;
            const std::int64_t a2 = prizes_first ? a.levels : a.prizes, b2 = prizes_first ? b.levels : b.prizes;
            if (a1 != b1) {
                return a1 > b1;
            }
            if (a2 != b2) {
                return a2 > b2;
            }
            return a.owner < b.owner;
        });
        for (const Candidate& c : found) {
            great_candidates.push_back(c.id);
            great_worthy.push_back(c.worthy ? char{1} : char{0});
        }
    }
    counters.count = static_cast<std::int64_t>(pre.size());
    // P6-09d 7.1: the floor hold, first in the order (its settlement stands at
    // E; larger P; smaller settlement id). One scan of the holds, which are in
    // settlement order.
    if (t.hold_rich == 1 && t.hold_floor == 1) {
        const Pre* best = nullptr;
        bool best_stands = false;
        for (const Pre& q : pre) {
            if (!q.hold) {
                continue;
            }
            const db::SettlementRow* s = settlement(q.owner);
            const bool stands = s != nullptr && !s->ruined_year.has_value();
            if (best == nullptr || (stands && !best_stands) ||
                (stands == best_stands && q.plan->population > best->plan->population)) {
                best = &q;
                best_stands = stands;
            }
        }
        if (best != nullptr) {
            floor_hold = best->owner;
            const std::int64_t want = std::min<std::int64_t>(2, t.quarter_levels_max);
            counters.hold_floored = structure_hold_levels(t, best->plan->population) < want ? 1 : 0;
        }
    }
}

void choose_great(World& w) {
    if (w.great_candidates.empty()) {
        return;
    }
    // R3-1: the worthy candidates when there is one, else all, in their order
    std::vector<std::int64_t> list;
    for (std::size_t i = 0; i < w.great_candidates.size(); ++i) {
        if (w.great_worthy[i] != 0) {
            list.push_back(w.great_candidates[i]);
        }
    }
    const bool any_worthy = list.size() != 0;
    if (list.empty()) {
        list = w.great_candidates;
    }
    std::int64_t chosen = list.front();
    // R4-2: the further great dungeons, in the candidates' order. A trial is
    // a pure function of the candidate (and of its parent hold, which is never
    // a candidate), so the set does not depend on the trials made.
    std::vector<std::int64_t> further;
    const std::int64_t need = w.in.tuning.great_min;
    const std::size_t extra = any_worthy ? static_cast<std::size_t>(w.in.tuning.great_count) - 1U : 0U;
    if (need > 0) {
        const StructuresCounters keep = w.counters;
        std::vector<StructureResult> made(w.pre.size());
        std::vector<char> have(w.pre.size(), 0);
        std::int64_t best = -1;
        bool first_fit = false;
        for (const std::int64_t id : list) {
            if (first_fit && further.size() >= extra) {
                break;
            }
            Pre trial = *w.pre_of(id);
            trial.great = true;
            if (trial.parent != 0 && have[static_cast<std::size_t>(trial.parent) - 1U] == 0) {
                const Pre* h = w.pre_of(trial.parent);
                Maker hm(w, *h, made);
                made[static_cast<std::size_t>(h->id) - 1U] = hm.make();
                have[static_cast<std::size_t>(h->id) - 1U] = 1;
            }
            Maker m(w, trial, made);
            const StructureResult built = m.make();
            std::int64_t sound = 0;
            for (const db::StructureRoomTableRow& r : built.rooms) {
                sound += r.state != ROOM_COLLAPSED ? 1 : 0;
            }
            if (first_fit) {
                if (sound >= need) {
                    further.push_back(id);
                }
                continue;
            }
            if (sound >= need) {
                chosen = id;
                first_fit = true;
                continue;
            }
            if (sound > best) {
                best = sound;
                chosen = id;
            }
        }
        w.counters = keep;
    } else {
        for (std::size_t i = 1; i < list.size() && further.size() < extra; ++i) {
            further.push_back(list[i]);
        }
    }
    w.pre[static_cast<std::size_t>(chosen) - 1U].great = true;
    for (const std::int64_t id : further) {
        w.pre[static_cast<std::size_t>(id) - 1U].great = true;
    }
    w.counters.great = chosen;
}

std::vector<int> tree_links(std::size_t rooms, std::span<const db::StructureLinkTableRow> links) {
    std::vector<int> out(rooms + 1U, 0);
    for (const db::StructureLinkTableRow& l : links) {
        if (l.kind == LINK_BURROW) {
            continue;
        }
        const auto take = [&out, &l, rooms](std::int64_t room, std::int64_t other, bool outside_ok) {
            if (room < 1 || static_cast<std::size_t>(room) > rooms || out[static_cast<std::size_t>(room)] != 0) {
                return;
            }
            if ((other == 0 && outside_ok) || (other >= 1 && other < room)) {
                out[static_cast<std::size_t>(room)] = static_cast<int>(l.seq);
            }
        };
        take(l.b, l.a, l.kind == LINK_ENTRANCE);
        take(l.a, l.b, false);
    }
    return out;
}

int tree_parent(const db::StructureLinkTableRow& link, int room) noexcept {
    return static_cast<int>(link.b == room ? link.a : link.b);
}

const db::StructureLevelTableRow* level_row(const StructureResult& s, std::int64_t level) noexcept {
    for (const db::StructureLevelTableRow& l : s.levels) {
        if (l.level == level) {
            return &l;
        }
    }
    return nullptr;
}

bool closed_to_burrows(const StructureResult& s, int room) noexcept {
    if (room < 1 || static_cast<std::size_t>(room) > s.rooms.size()) {
        return true;
    }
    const db::StructureRoomTableRow& r = s.rooms[static_cast<std::size_t>(room) - 1U];
    if (r.state == ROOM_COLLAPSED || r.part > 0 || r.role == ROOM_VAULT) {
        return true;
    }
    for (const db::StructureLinkTableRow& l : s.links) {
        if (l.state == LINK_SEALED && l.kind != LINK_ENTRANCE && l.b == room) {
            return true;
        }
    }
    return false;
}

}  // namespace structures_detail

// --- the driver ------------------------------------------------------------------------------------------

namespace {

std::vector<db::StructureSiteTableRow> site_rows(const structures_detail::World& w) {
    std::vector<db::StructureSiteTableRow> out;
    for (const structures_detail::SiteClass& c : w.classes) {
        db::StructureSiteTableRow r;
        r.site = c.site;
        r.role = c.role;
        if (c.role == SITE_ROLE_OWNER || c.role == SITE_ROLE_MEMBER) {
            for (const structures_detail::Pre& q : w.pre) {
                if (std::binary_search(q.covered.begin(), q.covered.end(), c.site)) {
                    r.structure = q.id;
                    break;
                }
            }
        }
        if (c.role != SITE_ROLE_MEMBER) {
            r.plan = c.plan;
            r.part = c.part;
        }
        out.push_back(r);
    }
    return out;
}

}  // namespace

std::vector<db::StructureSiteTableRow> structure_classes(const StructureInputs& in) {
    const structures_detail::World w(in);
    return site_rows(w);
}

StructuresOutput derive_structures(const StructureInputs& in) {
    structures_detail::World w(in);
    structures_detail::choose_great(w);
    StructuresOutput out;
    out.sites = site_rows(w);
    std::vector<int> burrow_levels(w.pre.size(), 0);
    out.structures.reserve(w.pre.size());
    for (const structures_detail::Pre& q : w.pre) {
        structures_detail::Maker m(w, q, out.structures);
        out.structures.push_back(m.make());
        burrow_levels[static_cast<std::size_t>(q.id) - 1U] = m.burrow_ready ? m.burrow_level : 1000;
    }
    structures_detail::cross_burrows(w, out.structures, burrow_levels);
    for (const StructureResult& s : out.structures) {
        for (const db::StructureLinkTableRow& l : s.links) {
            w.counters.burrows += l.kind == LINK_BURROW ? 1 : 0;
        }
    }
    out.counters = w.counters;
    return out;
}

std::optional<StructureResult> structure_for(const StructureInputs& in, std::int64_t id) {
    structures_detail::World w(in);
    structures_detail::choose_great(w);
    const structures_detail::Pre* q = w.pre_of(id);
    if (q == nullptr) {
        return std::nullopt;
    }
    std::vector<StructureResult> made(w.pre.size());
    if (q->parent != 0) {
        const structures_detail::Pre* h = w.pre_of(q->parent);
        structures_detail::Maker hm(w, *h, made);
        made[static_cast<std::size_t>(h->id) - 1U] = hm.make();
    }
    structures_detail::Maker m(w, *q, made);
    return m.make();
}

}  // namespace worldgen::derive
