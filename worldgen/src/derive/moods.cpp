// P6-08a 4 (generator 0.57.0): the land moods, and the stage `moods`.

#include "worldgen/derive/moods.hpp"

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
#include <variant>
#include <vector>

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
#include "worldgen/stages/moods.hpp"

namespace worldgen::derive {

namespace {

using moods_detail::num;

[[noreturn]] void fail(const std::string& what) {
    throw FatalError("moods: " + what);
}

using Member = std::int64_t MoodsTuning::*;

struct FieldDef {
    DeriveField field;
    Member member;
};

constexpr std::array<FieldDef, MOODS_FIELD_COUNT> FIELDS = {{
    {{"blight_core_permille_1", 0, 1000}, &MoodsTuning::blight_core_permille_1},
    {{"blight_core_permille_2", 0, 1000}, &MoodsTuning::blight_core_permille_2},
    {{"blight_core_permille_3", 0, 1000}, &MoodsTuning::blight_core_permille_3},
    {{"relic_rest_radius", 1, 64}, &MoodsTuning::relic_rest_radius},
    {{"restless_radius", 1, 64}, &MoodsTuning::restless_radius},
    {{"fae_wood_years", 1, 12000}, &MoodsTuning::fae_wood_years},
    {{"fae_wood_cells", 1, 100000}, &MoodsTuning::fae_wood_cells},
    {{"fae_town_years", 1, 12000}, &MoodsTuning::fae_town_years},
    {{"fae_town_base", 1, 64}, &MoodsTuning::fae_town_base},
    {{"fae_town_unit", 1, 100000}, &MoodsTuning::fae_town_unit},
    {{"fae_town_max", 1, 128}, &MoodsTuning::fae_town_max},
    {{"fae_refuge", 0, 1}, &MoodsTuning::fae_refuge},
    {{"tower_radius", 1, 64}, &MoodsTuning::tower_radius},
    {{"relic_fair_radius", 1, 64}, &MoodsTuning::relic_fair_radius},
    {{"focus_cells", 1, 100000}, &MoodsTuning::focus_cells},
    {{"focus_max", 0, 16}, &MoodsTuning::focus_max},
    {{"focus_gap_cells", 0, 256}, &MoodsTuning::focus_gap_cells},
    {{"focus_radius", 1, 16}, &MoodsTuning::focus_radius},
    {{"grove_timber_min", 0, 255}, &MoodsTuning::grove_timber_min},
    {{"ring_rise_mm", 0, 100000}, &MoodsTuning::ring_rise_mm},
    {{"shrine_radius", 1, 64}, &MoodsTuning::shrine_radius},
    {{"temple_years", 1, 12000}, &MoodsTuning::temple_years},
    {{"temple_base", 1, 64}, &MoodsTuning::temple_base},
    {{"temple_unit", 1, 100000}, &MoodsTuning::temple_unit},
    {{"temple_max", 1, 128}, &MoodsTuning::temple_max},
    {{"bless_radius", 1, 64}, &MoodsTuning::bless_radius},
    {{"dark_temple_years", 1, 12000}, &MoodsTuning::dark_temple_years},
    {{"profane_radius", 1, 64}, &MoodsTuning::profane_radius},
    {{"curse_radius", 1, 64}, &MoodsTuning::curse_radius},
    {{"court_radius", 1, 64}, &MoodsTuning::court_radius},
    {{"corrupt_floor", 0, 64}, &MoodsTuning::corrupt_floor},
}};

std::array<DeriveField, MOODS_FIELD_COUNT> make_fields() {
    std::array<DeriveField, MOODS_FIELD_COUNT> out{};
    for (std::size_t k = 0; k < MOODS_FIELD_COUNT; ++k) {
        out[k] = FIELDS[k].field;
    }
    return out;
}

constexpr std::array<std::string_view, 3> MOOD_WORDS = {"corrupted", "enchanted", "hallowed"};
constexpr std::array<std::string_view, 26> SOURCE_WORDS = {
    "blight",       "horror's land", "dark sanctum", "hold lost",     "cursed relic", "cursed relic at rest",
    "restless dead", "fae wood",     "fae town",     "fae refuge",    "tower",        "relic at rest",
    "ring",         "grove",         "spring",       "sacred shrine", "old temple",   "blessing",
    "dark sack",    "butcher's field", "overrun",    "dark temple",   "profane shrine", "curse",
    "dark court",   "lingering evil"};
// [r2] 10.2: the source keys, codes 1 to 26.
constexpr std::array<std::string_view, 26> SOURCE_KEYS = {
    "blight",       "horror_land",   "dark_sanctum", "hold_lost",     "cursed_relic", "cursed_relic_rest",
    "restless_dead", "fae_wood",     "fae_town",     "fae_refuge",    "tower",        "fair_relic",
    "ring",         "grove",         "spring",       "sacred_shrine", "old_temple",   "blessing",
    "dark_sack",    "butcher_field", "overrun",      "dark_temple",   "profane_shrine", "curse",
    "dark_court",   "lingering_evil"};

std::int64_t isq(std::int64_t v) {
    return checked_mul(v, v);
}

}  // namespace

std::int64_t mood_of_source(std::int64_t source) noexcept {
    if (source >= 1 && source <= 7) {
        return MOOD_CORRUPTED;
    }
    if (source >= 8 && source <= 15) {
        return MOOD_ENCHANTED;
    }
    if (source >= 16 && source <= 18) {
        return MOOD_HALLOWED;
    }
    if (source >= MOOD_SRC_DARK_SACK && source <= MOOD_SRC_LINGERING) {
        return MOOD_CORRUPTED;
    }
    return 0;
}

const std::array<DeriveField, MOODS_FIELD_COUNT>& moods_fields() noexcept {
    static const std::array<DeriveField, MOODS_FIELD_COUNT> fields = make_fields();
    return fields;
}

std::int64_t moods_field(const MoodsTuning& t, std::size_t k) noexcept {
    return k < MOODS_FIELD_COUNT ? t.*(FIELDS[k].member) : 0;
}

void set_moods_field(MoodsTuning& t, std::size_t k, std::int64_t v) noexcept {
    if (k < MOODS_FIELD_COUNT) {
        t.*(FIELDS[k].member) = v;
    }
}

std::string moods_meta_key(std::size_t k) {
    return std::string(MOODS_META_PREFIX) + std::string(FIELDS.at(k).field.name);
}

MoodsTuning moods_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_MOODS_ID);
    if (d == nullptr) {
        fail("tuning: the content has no definition derive.moods");
    }
    MoodsTuning t;
    for (std::size_t k = 0; k < MOODS_FIELD_COUNT; ++k) {
        set_moods_field(t, k, d->record.get_int(FIELDS[k].field.name));
    }
    return t;
}

std::optional<std::string> moods_radii_problem(const MoodsTuning& t) {
    std::string out;
    const auto add = [&out](const std::string& m) { out += (out.empty() ? "" : "; ") + m; };
    if (t.fae_town_base > t.fae_town_max) {
        add("fae_town_base " + num(t.fae_town_base) + " is above fae_town_max " + num(t.fae_town_max));
    }
    if (t.temple_base > t.temple_max) {
        add("temple_base " + num(t.temple_base) + " is above temple_max " + num(t.temple_max));
    }
    if (t.blight_core_permille_1 > t.blight_core_permille_2) {
        add("blight_core_permille_1 " + num(t.blight_core_permille_1) + " is above blight_core_permille_2 " +
            num(t.blight_core_permille_2));
    }
    if (t.blight_core_permille_2 > t.blight_core_permille_3) {
        add("blight_core_permille_2 " + num(t.blight_core_permille_2) + " is above blight_core_permille_3 " +
            num(t.blight_core_permille_3));
    }
    if (out.empty()) {
        return std::nullopt;
    }
    return out;
}

std::optional<std::int64_t> parse_meta_integer(const std::optional<std::string>& text) {
    if (!text) {
        return std::nullopt;
    }
    std::string_view s = *text;
    const bool negative = !s.empty() && s.front() == '-';
    if (negative) {
        s.remove_prefix(1);
    }
    const std::optional<std::uint64_t> v = db::parse_canonical_u64(s);
    if (!v || *v > 9000000000000000000ULL || (negative && *v == 0U)) {
        return std::nullopt;
    }
    const auto x = static_cast<std::int64_t>(*v);
    return negative ? -x : x;
}

MoodsMeta moods_meta_from(const MetaTextFn& meta) {
    MoodsMeta r;
    for (std::size_t k = 0; k < MOODS_FIELD_COUNT; ++k) {
        const std::string key = moods_meta_key(k);
        const std::optional<std::int64_t> v = parse_meta_integer(meta(key));
        if (!v || *v < FIELDS[k].field.min || *v > FIELDS[k].field.max) {
            r.bad_key = key;
            return r;
        }
        set_moods_field(r.tuning, k, *v);
    }
    // Audit A3: radii out of order are refused as the data check moods_radii
    // refuses the tuning; bad_key names the first field of the first pair.
    if (moods_radii_problem(r.tuning)) {
        const MoodsTuning& t = r.tuning;
        const char* const first = t.fae_town_base > t.fae_town_max   ? "fae_town_base"
                                  : t.temple_base > t.temple_max     ? "temple_base"
                                  : t.blight_core_permille_1 > t.blight_core_permille_2 ? "blight_core_permille_1"
                                                                                         : "blight_core_permille_2";
        r.bad_key = std::string(MOODS_META_PREFIX) + first;
        return r;
    }
    const std::string keys[6] = {std::string(MOODS_META_FOCI_SHORT),     std::string(MOODS_META_BLESS_UNPLACED),
                                 std::string(MOODS_META_CURSE_UNPLACED), std::string(MOODS_META_COURT_UNPLACED),
                                 std::string(MOODS_META_FLOOR_ADDED),    std::string(MOODS_META_FLOOR_SHORT)};
    std::int64_t* const into[6] = {&r.foci_short,     &r.bless_unplaced,      &r.curse_unplaced,
                                   &r.court_unplaced, &r.corrupt_floor_added, &r.corrupt_floor_short};
    for (std::size_t i = 0; i < 6; ++i) {
        const std::optional<std::int64_t> v = parse_meta_integer(meta(keys[i]));
        if (!v || *v < 0) {
            r.bad_key = keys[i];
            return r;
        }
        *into[i] = *v;
    }
    return r;
}

std::vector<std::uint8_t> mood_woodland_table(std::span<const db::BiomeRow> biomes) {
    std::vector<std::uint8_t> out(256, 0U);
    for (const db::BiomeRow& b : biomes) {
        if ((b.key == "temperate_forest" || b.key == "wet_woodland") && b.id >= 0 && b.id < 256) {
            out[static_cast<std::size_t>(b.id)] = 1U;
        }
    }
    return out;
}

bool land_mood_holds(const db::LandMoodTableRow& m, std::int64_t year) noexcept {
    return m.from_year <= year && (!m.to_year || year < *m.to_year);
}

bool land_mood_covers(const db::LandMoodTableRow& m, std::int32_t x, std::int32_t y,
                      std::span<const std::uint16_t> region_layer, std::span<const std::uint8_t> biome_layer,
                      std::span<const std::uint8_t> woodland, std::int32_t n) {
    if (x < 0 || y < 0 || x >= n || y >= n) {
        return false;
    }
    if (m.radius == 0) {
        const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
        if (c >= region_layer.size() || std::int64_t{region_layer[c]} != m.region) {
            return false;
        }
        if (m.ground == 1) {
            return c < biome_layer.size() && biome_layer[c] < woodland.size() && woodland[biome_layer[c]] != 0U;
        }
        return true;
    }
    const std::int64_t dx = x - m.x, dy = y - m.y;
    return isq(dx) + isq(dy) <= isq(m.radius);
}

bool land_mood_core_covers(const db::LandMoodTableRow& m, std::int32_t x, std::int32_t y) {
    if (m.core <= 0) {
        return false;
    }
    const std::int64_t dx = x - m.x, dy = y - m.y;
    return isq(dx) + isq(dy) <= isq(m.core);
}

std::string_view mood_word_of(std::int64_t mood) noexcept {
    return mood >= 1 && mood <= 3 ? MOOD_WORDS[static_cast<std::size_t>(mood - 1)] : std::string_view{};
}

std::string_view mood_source_word_of(std::int64_t source) noexcept {
    return source >= 1 && source <= MOOD_SOURCE_COUNT ? SOURCE_WORDS[static_cast<std::size_t>(source - 1)]
                                                      : std::string_view{};
}

std::string_view mood_source_key_of(std::int64_t source) noexcept {
    return source >= 1 && source <= MOOD_SOURCE_COUNT ? SOURCE_KEYS[static_cast<std::size_t>(source - 1)]
                                                      : std::string_view{};
}

const std::array<std::string_view, 26>& mood_source_keys() noexcept {
    return SOURCE_KEYS;
}

// --- 4: the rules ----------------------------------------------------------------------------

namespace {

struct Intent {
    db::LandMoodTableRow row;
    std::int64_t k = 0;
};

class MoodBuilder {
public:
    MoodBuilder(const MoodsInput& in, const MoodsTuning& t)
        : in_(in), t_(t), facts_(*in.history), sites_(moods_detail::site_views(in.history->sites, in.derived_sites)),
          fae_(moods_detail::faerie_civs(in.races, in.civilizations)) {}

    MoodsOutput run() {
        marks();
        relics();
        restless();
        fae_woods();
        fae_towns();
        towers();
        shrines();
        temples();
        blessings();
        foci();
        dark_courts();
        corrupt_floor();
        return finish();
    }

private:
    const MoodsInput& in_;
    const MoodsTuning& t_;
    marks_detail::MarkFacts facts_;
    std::vector<moods_detail::SiteView> sites_;
    std::vector<std::int64_t> fae_;
    std::vector<Intent> out_;
    std::int64_t foci_short_ = 0, bless_unplaced_ = 0;
    std::int64_t curse_unplaced_ = 0, court_unplaced_ = 0, floor_added_ = 0, floor_short_ = 0;  // [r2]
    std::vector<std::size_t> wood_rows_;  // indices of N1 intents, ascending region

    [[nodiscard]] std::int64_t region_at(std::int64_t x, std::int64_t y) const {
        if (x < 0 || y < 0 || x >= in_.n || y >= in_.n) {
            return -1;
        }
        const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(in_.n) + static_cast<std::size_t>(x);
        return c < in_.region_layer.size() ? std::int64_t{in_.region_layer[c]} : -1;
    }

    void point(std::int64_t source, std::int64_t x, std::int64_t y, std::int64_t radius, std::int64_t core,
               std::int64_t from, std::optional<std::int64_t> to, std::int64_t event, std::int64_t cause,
               std::int64_t strength, std::int64_t k) {
        const std::int64_t region = region_at(x, y);
        if (region < 1) {  // audit A1: off the map or on region 0 (open sea), as reader check LD2
            fail("source " + num(source) + " cause " + num(cause) + " has no place");
        }
        db::LandMoodTableRow r;
        r.mood = mood_of_source(source);
        r.source = source;
        r.region = region;
        r.x = x;
        r.y = y;
        r.radius = radius;
        r.core = core;
        r.from_year = from;
        r.to_year = to;
        r.event = event;
        r.cause = cause;
        r.strength = strength;
        out_.push_back(Intent{r, k});
    }

    void region_row(std::int64_t source, std::int64_t region, std::int64_t ground, std::int64_t from,
                    std::int64_t event, std::int64_t cause, std::int64_t strength) {
        const db::RegionRow* rr = marks_detail::by_id(in_.regions, region);
        if (rr == nullptr) {
            fail("source " + num(source) + " cause " + num(cause) + " names no region " + num(region));
        }
        db::LandMoodTableRow r;
        r.mood = mood_of_source(source);
        r.source = source;
        r.region = region;
        r.x = rr->seed_x;
        r.y = rr->seed_y;
        r.ground = ground;
        r.from_year = from;
        r.event = event;
        r.cause = cause;
        r.strength = strength;
        out_.push_back(Intent{r, 0});
    }

    [[nodiscard]] const moods_detail::SiteView& site(std::int64_t id) const {
        const moods_detail::SiteView* s = moods_detail::site_view(sites_, id);
        if (s == nullptr) {
            fail("no site s" + num(id));
        }
        return *s;
    }

    // [r2] 2 "cites": some event_cause row (event, y) has y of kind k.
    [[nodiscard]] bool cites(std::int64_t event, std::int64_t kind) const {
        if (kind <= 0) {
            return false;
        }
        const auto [lo, hi] = marks_detail::event_range(in_.history->event_causes, event);
        for (std::size_t i = lo; i < hi; ++i) {
            const db::EventRow* c = facts_.event(in_.history->event_causes[i].cause);
            if (c != nullptr && c->kind == kind) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] static std::int64_t kind_id(std::string_view key) {
        const history::KindDef* k = history::compiled_event_catalogue().find(key);
        return k != nullptr ? k->id : 0;
    }

    // [r2] A mark promoted to a corrupted row (C8, C9, C10, C15): its point,
    // or its region when the mark is a whole-region mark.
    void mark_row(std::int64_t source, const db::LandMarkTableRow& r) {
        if (r.radius == 0) {
            region_row(source, r.region, 0, r.year, r.event, r.id, r.strength);
        } else {
            point(source, r.x, r.y, r.radius, 0, r.year, std::nullopt, r.event, r.id, r.strength, 0);
        }
    }

    // C1 to C5 and N3: the land marks of sources M11 to M15 and M9; [r2] C8
    // to C10 from M4, M1 and M7.
    void marks() {
        const std::int64_t k117 = kind_id("artifact_corrupted"), k118 = kind_id("bearer_corrupted");
        for (const MarkIntent& m : in_.marks) {
            const db::LandMarkTableRow& r = m.row;
            switch (m.source) {
                case SOURCE_M4:
                    if (cites(r.event, k117)) {
                        mark_row(MOOD_SRC_DARK_SACK, r);
                    }
                    break;
                case SOURCE_M1:
                    if (cites(r.event, k118)) {
                        mark_row(MOOD_SRC_BUTCHER, r);
                    }
                    break;
                case SOURCE_M7:
                    mark_row(MOOD_SRC_OVERRUN, r);
                    break;
                case SOURCE_M11: {
                    const std::int64_t s = r.strength;
                    if (s < 1 || s > 3) {
                        fail("land mark " + num(r.id) + " has blight strength " + num(s));
                    }
                    const std::int64_t p = s == 1 ? t_.blight_core_permille_1
                                                  : (s == 2 ? t_.blight_core_permille_2 : t_.blight_core_permille_3);
                    const std::int64_t core = std::max<std::int64_t>(1, checked_mul(r.radius, p) / 1000);
                    point(MOOD_SRC_BLIGHT, r.x, r.y, r.radius, core, r.year, std::nullopt, r.event, r.id, s, 0);
                    break;
                }
                case SOURCE_M12:
                    region_row(MOOD_SRC_HORROR, r.region, 0, r.year, r.event, r.id, r.strength);
                    break;
                case SOURCE_M13:
                    point(MOOD_SRC_DARK_SANCTUM, r.x, r.y, r.radius, 0, r.year, std::nullopt, r.event, r.id,
                          r.strength, 0);
                    break;
                case SOURCE_M14:
                    point(MOOD_SRC_HOLD_LOST, r.x, r.y, r.radius, 0, r.year, std::nullopt, r.event, r.id, r.strength,
                          0);
                    break;
                case SOURCE_M15:
                    point(MOOD_SRC_CURSED_RELIC, r.x, r.y, r.radius, 0, r.year, std::nullopt, r.event, r.id, 0, 0);
                    break;
                case SOURCE_M9: {
                    if (t_.fae_refuge != 1) {
                        break;
                    }
                    const db::EventRow* e = facts_.event(r.event);
                    const std::int64_t sid = e != nullptr ? facts_.settlement_of(*e) : 0;
                    const db::SettlementRow* s = marks_detail::by_id(in_.history->settlements, sid);
                    if (s != nullptr && moods_detail::contains(fae_, s->founder_civ)) {
                        point(MOOD_SRC_FAE_REFUGE, r.x, r.y, r.radius, 0, r.year, std::nullopt, r.event, r.id,
                              r.strength, 0);
                    }
                    break;
                }
                default: break;
            }
        }
    }

    // C6 and N5: relics at rest in a dungeon (a kind-1 prize).
    void relics() {
        for (const db::DungeonPrizeRow& p : in_.prizes) {  // ascending id
            if (p.kind != PRIZE_ARTIFACT) {
                continue;
            }
            const db::ArtifactRow* a = marks_detail::by_id(in_.history->artifacts, p.ref);
            if (a == nullptr) {
                fail("prize " + num(p.id) + " names no artifact " + num(p.ref));
            }
            const moods_detail::SiteView& s = site(p.site);
            const db::ArtifactHoldingRow* h = moods_detail::artifact_holding(in_.history->artifact_holdings, a->id);
            if (h == nullptr) {
                fail("artifact a" + num(a->id) + " has no holding");
            }
            if (facts_.evil(*a)) {
                bool lost_here = false;
                for (const MarkIntent& m : in_.marks) {
                    if (m.source == SOURCE_M15 && m.key == a->id && m.row.x == s.x && m.row.y == s.y) {
                        lost_here = true;
                        break;
                    }
                }
                if (!lost_here) {
                    point(MOOD_SRC_RELIC_REST, s.x, s.y, t_.relic_rest_radius, 0, h->from_year, std::nullopt,
                          p.source_event, a->id, 0, s.id);
                }
            } else {
                point(MOOD_SRC_FAIR_RELIC, s.x, s.y, t_.relic_fair_radius, 0, h->from_year, std::nullopt,
                      p.source_event, a->id, 0, s.id);
            }
        }
    }

    // C7: dungeons of the restless dead.
    void restless() {
        for (const db::DungeonTableRow& d : in_.dungeons) {
            if (d.inhabitant_type != 5) {
                continue;
            }
            const moods_detail::SiteView& s = site(d.site);
            point(MOOD_SRC_RESTLESS, s.x, s.y, t_.restless_radius, 0, s.origin_year, std::nullopt, s.origin_event,
                  s.id, 0, 0);
        }
    }

    // N1 (4.2).
    void fae_woods() {
        if (fae_.empty()) {
            return;
        }
        std::vector<std::int64_t> wood_cells(in_.regions.empty() ? 1 : static_cast<std::size_t>(in_.regions.back().id) + 1U, 0);
        const std::vector<std::uint8_t> woodland = mood_woodland_table(in_.biomes);
        for (std::size_t c = 0; c < in_.region_layer.size() && c < in_.biome_layer.size(); ++c) {
            const std::uint16_t r = in_.region_layer[c];
            if (r != 0U && r < wood_cells.size() && woodland[in_.biome_layer[c]] != 0U) {
                ++wood_cells[r];
            }
        }
        std::size_t i = 0;
        const std::span<const db::RegionControlRow> rc = in_.region_control;
        while (i < rc.size()) {
            const std::int64_t region = rc[i].region;
            std::size_t j = i;
            std::vector<const db::RegionControlRow*> rows;
            while (j < rc.size() && rc[j].region == region) {
                if (moods_detail::contains(fae_, rc[j].civ)) {
                    rows.push_back(&rc[j]);
                }
                ++j;
            }
            i = j;
            std::stable_sort(rows.begin(), rows.end(), [](const db::RegionControlRow* a, const db::RegionControlRow* b) {
                return a->from_year < b->from_year;
            });
            std::int64_t sum = 0;
            std::optional<std::int64_t> at;
            std::int64_t event = 0;
            for (const db::RegionControlRow* r : rows) {
                const std::int64_t years = std::max<std::int64_t>(0, r->to_year.value_or(in_.end_year) - r->from_year);
                if (!at && sum < t_.fae_wood_years && t_.fae_wood_years <= sum + years) {
                    at = r->from_year + (t_.fae_wood_years - sum);
                    event = r->event;
                }
                sum += years;
            }
            const std::int64_t cells =
                region >= 0 && static_cast<std::size_t>(region) < wood_cells.size() ? wood_cells[static_cast<std::size_t>(region)] : 0;
            if (at && sum >= t_.fae_wood_years && cells >= t_.fae_wood_cells) {
                wood_rows_.push_back(out_.size());
                region_row(MOOD_SRC_FAE_WOOD, region, 1, *at, event, region, std::min<std::int64_t>(sum, 1000000));
            }
        }
    }

    // N2 (4.3).
    void fae_towns() {
        for (const db::SettlementRow& s : in_.history->settlements) {
            if (!moods_detail::contains(fae_, s.founder_civ)) {
                continue;
            }
            const std::int64_t span = s.ruined_year.value_or(in_.end_year) - s.founded_year;
            if (span < t_.fae_town_years) {
                continue;
            }
            std::optional<std::int64_t> end = s.ruined_year;
            const auto lo = std::lower_bound(
                in_.history->census.begin(), in_.history->census.end(), s.id,
                [](const db::SettlementCensusRow& r, std::int64_t id) { return r.settlement < id; });
            for (auto it = lo; it != in_.history->census.end() && it->settlement == s.id; ++it) {  // ascending year
                if (it->year > s.founded_year && !moods_detail::contains(fae_, it->owner_civ)) {
                    end = end ? std::min(*end, it->year) : it->year;
                    break;
                }
            }
            const std::int64_t from = s.founded_year + t_.fae_town_years;
            if (end && *end <= from) {
                continue;  // reading E-4: a mood that never holds is not written
            }
            point(MOOD_SRC_FAE_TOWN, s.x, s.y, mark_radius(t_.fae_town_base, t_.fae_town_unit, t_.fae_town_max, span),
                  0, from, end, s.founding_event, s.id, span, 0);
        }
    }

    // N4: towers.
    void towers() {
        for (const db::SiteRow& s : in_.history->sites) {
            if (s.kind != 4) {
                continue;
            }
            const std::int64_t span = std::max<std::int64_t>(1, s.ended_year.value_or(in_.end_year) - s.origin_year);
            point(MOOD_SRC_TOWER, s.x, s.y, t_.tower_radius, 0, s.origin_year, std::nullopt, s.origin_event, s.id,
                  span, 0);
        }
    }

    // H1: shrines marked by a good god, not profane; [r2] C12: shrines
    // marked profane or by an evil god.
    void shrines() {
        for (const db::SiteRow& s : in_.history->sites) {
            if (s.kind != 5) {
                continue;
            }
            const db::EventRow* e = facts_.event(s.origin_event);
            if (e == nullptr) {
                continue;
            }
            const std::int64_t god = facts_.role_first(*e, "actor");
            const bool known = god != 0 && marks_detail::by_id(in_.history->gods, god) != nullptr;
            const std::int64_t profane = facts_.value(*e, "profane");
            if (profane == 1 || (known && facts_.camp(god) == 2)) {  // [r2] C12
                point(MOOD_SRC_PROFANE_SHRINE, s.x, s.y, t_.profane_radius, 0, s.origin_year, std::nullopt,
                      s.origin_event, s.id, 0, 0);
            }
            if (!known || facts_.camp(god) != 0 || profane != 0) {
                continue;
            }
            point(MOOD_SRC_SHRINE, s.x, s.y, t_.shrine_radius, 0, s.origin_year, std::nullopt, s.origin_event, s.id,
                  0, 0);
        }
    }

    [[nodiscard]] std::int64_t cult_god(const db::SiteRow& s) const {
        const db::EventRow* e = facts_.event(s.origin_event);
        if (e == nullptr) {
            return 0;
        }
        const db::FactionRow* f = marks_detail::by_id(in_.factions, facts_.role_first(*e, "faction"));
        return f != nullptr ? f->god : 0;
    }

    // H2: old temples of a god not evil; [r2] C11: of an evil god.
    void temples() {
        for (const db::SiteRow& s : in_.history->sites) {
            if (s.kind != 6) {
                continue;
            }
            const std::int64_t span = s.ended_year.value_or(in_.end_year) - s.origin_year;
            const bool evil = facts_.camp(cult_god(s)) == 2;
            const std::int64_t need = evil ? t_.dark_temple_years : t_.temple_years;
            if (span < need) {
                continue;
            }
            const std::int64_t from = s.origin_year + need;
            std::optional<std::int64_t> to;
            if (s.ended_year && s.ending == 8) {
                to = s.ended_year;
            }
            if (to && *to <= from) {
                continue;  // reading E-4
            }
            point(evil ? MOOD_SRC_DARK_TEMPLE : MOOD_SRC_TEMPLE, s.x, s.y,
                  mark_radius(t_.temple_base, t_.temple_unit, t_.temple_max, span), 0, from, to, s.origin_event, s.id,
                  span, 0);
        }
    }

    // Lead ruling L-2 (c): the capital of civilization civ at year y, as the
    // timeline and MarkerIndex::capital define it: the settlement of the
    // last event (in id order) at or before y that sets civ's capital
    // (settlement_founded by its founder, civ_seceded or capital_moved by its
    // civilization), kept only when that settlement stood in y (founded at
    // or before y and not ruined before y); 0 none.
    struct CapitalEntry {
        std::int64_t year = 0, settlement = 0;
    };
    [[nodiscard]] std::vector<std::pair<std::int64_t, CapitalEntry>> capital_entries() const {
        const history::EventCatalogue& cat = history::compiled_event_catalogue();
        constexpr std::array<std::pair<std::string_view, std::string_view>, 3> setters = {{
            {"settlement_founded", "founder"}, {"civ_seceded", "civilization"}, {"capital_moved", "civilization"}}};
        std::vector<std::pair<std::int64_t, std::int64_t>> role_of;  // (kind id, role seq)
        for (const auto& [key, role] : setters) {
            const history::KindDef* k = cat.find(key);
            const history::RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
            if (r != nullptr) {
                role_of.emplace_back(k->id, r->seq);
            }
        }
        const auto civ_type = static_cast<std::int64_t>(history::EntityType::civilization);
        std::vector<std::pair<std::int64_t, CapitalEntry>> out;  // (civ, entry), events in id order
        std::size_t p = 0;
        const auto parts = in_.history->event_participants;
        for (const db::EventRow& e : in_.history->events) {
            while (p < parts.size() && parts[p].event < e.id) {
                ++p;
            }
            if (e.settlement <= 0) {
                continue;
            }
            std::int64_t seq = 0;
            for (const auto& [kid, rs] : role_of) {
                if (kid == e.kind) {
                    seq = rs;
                }
            }
            if (seq == 0) {
                continue;
            }
            for (std::size_t i = p; i < parts.size() && parts[i].event == e.id; ++i) {
                if (parts[i].role == seq && parts[i].entity_type == civ_type) {
                    out.emplace_back(parts[i].entity_id, CapitalEntry{e.year, e.settlement});
                }
            }
        }
        return out;
    }
    [[nodiscard]] static std::int64_t capital_at(std::span<const std::pair<std::int64_t, CapitalEntry>> entries,
                                                 std::int64_t civ, std::int64_t year) {
        std::int64_t s = 0;
        for (const auto& [c, entry] : entries) {
            if (entry.year > year) {
                break;  // events ascend in year
            }
            if (c == civ) {
                s = entry.settlement;
            }
        }
        return s;
    }

    // The capital of civ at year y when it stood then (2), else null.
    [[nodiscard]] const db::SettlementRow* standing_capital(
        std::span<const std::pair<std::int64_t, CapitalEntry>> capitals, std::int64_t civ, std::int64_t year) const {
        const std::int64_t cap = civ > 0 ? capital_at(capitals, civ, year) : 0;
        const db::SettlementRow* c = cap > 0 ? marks_detail::by_id(in_.history->settlements, cap) : nullptr;
        if (c != nullptr && c->founded_year <= year && !(c->ruined_year && *c->ruined_year < year)) {
            return c;
        }
        return nullptr;
    }

    // 4.5 (lead ruling L-2): the place of a blessing or [r2] a curse: the
    // settlement column, else the first settlement participant, else the
    // named realm's capital at the event's year when it stood then.
    [[nodiscard]] const db::SettlementRow* divine_place(
        const db::EventRow& e, std::span<const std::pair<std::int64_t, CapitalEntry>> capitals) const {
        const std::int64_t sid = e.settlement > 0 ? e.settlement : facts_.role_first(e, "settlement");
        if (sid > 0) {
            return marks_detail::by_id(in_.history->settlements, sid);
        }
        return standing_capital(capitals, facts_.role_first(e, "civilization"), e.year);
    }

    // H3: blessings by a god not evil, at a place; [r2] C13: curses by an
    // evil god, by the same rule.
    void blessings() {
        const std::int64_t k_bless = kind_id("divine_bless"), k_curse = kind_id("divine_curse");
        const std::vector<std::pair<std::int64_t, CapitalEntry>> capitals = capital_entries();
        for (const db::EventRow& e : in_.history->events) {
            const bool bless = k_bless > 0 && e.kind == k_bless;
            const bool curse = k_curse > 0 && e.kind == k_curse;
            if (!bless && !curse) {
                continue;
            }
            const bool evil = facts_.camp(facts_.role_first(e, "actor")) == 2;
            if (bless == evil) {
                continue;  // a blessing by an evil god, a curse by one not evil
            }
            const db::SettlementRow* s = divine_place(e, capitals);
            if (s == nullptr) {
                ++(bless ? bless_unplaced_ : curse_unplaced_);
                continue;
            }
            point(bless ? MOOD_SRC_BLESSING : MOOD_SRC_CURSE, s->x, s->y, bless ? t_.bless_radius : t_.curse_radius,
                  0, e.year, std::nullopt, e.id, e.id, 0, 0);
        }
    }

    // [r2] C14: a ruler's corruption with its dark deed, at the realm's
    // capital at the event's year when it stood then.
    void dark_courts() {
        const std::int64_t k117 = kind_id("artifact_corrupted");
        if (k117 <= 0) {
            return;
        }
        const std::vector<std::pair<std::int64_t, CapitalEntry>> capitals = capital_entries();
        for (const db::EventRow& e : in_.history->events) {
            if (e.kind != k117 || facts_.value(e, "deed") < 1) {
                continue;
            }
            const db::SettlementRow* s = standing_capital(capitals, facts_.role_first(e, "civilization"), e.year);
            if (s == nullptr) {
                ++court_unplaced_;
                continue;
            }
            point(MOOD_SRC_DARK_COURT, s->x, s->y, t_.court_radius, 0, e.year, std::nullopt, e.id, e.id, 0, 0);
        }
    }

    // [r2] 4.8: the corrupted floor (no draw).
    void corrupt_floor() {
        std::int64_t k = 0;
        std::vector<std::int64_t> used;  // causes of C8, C9 (marks)
        for (const Intent& i : out_) {
            if (i.row.mood == MOOD_CORRUPTED && land_mood_holds(i.row, in_.end_year)) {
                ++k;
            }
            if (i.row.source == MOOD_SRC_DARK_SACK || i.row.source == MOOD_SRC_BUTCHER) {
                used.push_back(i.row.cause);
            }
        }
        std::stable_sort(used.begin(), used.end());
        if (k >= t_.corrupt_floor) {
            return;
        }
        struct Pooled {
            std::int64_t cls = 0, strength = 0, id = 0;
            const db::LandMarkTableRow* row = nullptr;
        };
        std::vector<Pooled> pool;
        for (const MarkIntent& m : in_.marks) {
            const std::int64_t cls = m.source == SOURCE_M4 ? 0 : (m.source == SOURCE_M6 ? 1 : (m.source == SOURCE_M1 ? 2 : -1));
            if (cls < 0 || moods_detail::contains(used, m.row.id)) {
                continue;
            }
            pool.push_back(Pooled{cls, m.row.strength, m.row.id, &m.row});
        }
        std::stable_sort(pool.begin(), pool.end(), [](const Pooled& a, const Pooled& b) {
            return std::make_tuple(a.cls, -a.strength, a.id) < std::make_tuple(b.cls, -b.strength, b.id);
        });
        std::size_t next = 0;
        while (k < t_.corrupt_floor && next < pool.size()) {
            mark_row(MOOD_SRC_LINGERING, *pool[next].row);
            ++next;
            ++floor_added_;
            ++k;
        }
        floor_short_ = t_.corrupt_floor - k > 0 ? t_.corrupt_floor - k : 0;
    }

    // 4.4: the foci of each fae wood, ascending region.
    void foci() {
        const std::int32_t n = in_.n;
        const std::vector<std::uint8_t> woodland = mood_woodland_table(in_.biomes);
        const std::uint64_t key = stream_key(in_.seed, streams::derive_moods_focus);
        const std::vector<std::size_t> woods = wood_rows_;
        for (const std::size_t wi : woods) {
            const db::LandMoodTableRow parent = out_[wi].row;
            const std::int64_t region = parent.region;
            const db::RegionRow* rr = marks_detail::by_id(in_.regions, region);
            std::vector<std::int32_t> w;  // ascending cell index
            for (std::int64_t y = std::max<std::int64_t>(0, rr->y_min); y <= std::min<std::int64_t>(n - 1, rr->y_max); ++y) {
                for (std::int64_t x = std::max<std::int64_t>(0, rr->x_min); x <= std::min<std::int64_t>(n - 1, rr->x_max); ++x) {
                    const std::size_t c = static_cast<std::size_t>(y * n + x);
                    if (in_.region_layer[c] == region && woodland[in_.biome_layer[c]] != 0U && in_.water[c] == 0U) {
                        w.push_back(static_cast<std::int32_t>(c));
                    }
                }
            }
            std::array<std::vector<std::int32_t>, 3> cand;
            for (const std::int32_t c : w) {
                const std::int32_t x = c % n, y = c / n;
                if (rise(x, y) <= t_.ring_rise_mm) {
                    cand[0].push_back(c);
                }
                if (std::int64_t{in_.timber[static_cast<std::size_t>(c)]} >= t_.grove_timber_min) {
                    cand[1].push_back(c);
                }
                if (spring(x, y)) {
                    cand[2].push_back(c);
                }
            }
            const std::int64_t count = std::min<std::int64_t>(t_.focus_max, 1 + static_cast<std::int64_t>(w.size()) / t_.focus_cells);
            std::vector<std::int32_t> chosen;
            for (std::int64_t j = 0; j < count; ++j) {
                const std::int64_t wanted = j % 3;
                bool placed = false;
                for (std::int64_t step = 0; step < 3 && !placed; ++step) {
                    const auto kind = static_cast<std::size_t>((wanted + step) % 3);
                    std::vector<std::int32_t> list;
                    for (const std::int32_t c : cand[kind]) {
                        bool near = false;
                        for (const std::int32_t f : chosen) {
                            const std::int64_t dx = std::int64_t{c % n} - f % n, dy = std::int64_t{c / n} - f / n;
                            if (std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy) <= t_.focus_gap_cells) {
                                near = true;
                                break;
                            }
                        }
                        if (!near) {
                            list.push_back(c);
                        }
                    }
                    if (list.empty()) {
                        continue;
                    }
                    const std::vector<std::int64_t> ones(list.size(), 1);
                    const std::size_t pick =
                        history::weighted(history::draw(key, 1, encode_i64(region), encode_i64(j), 0), ones);
                    const std::int32_t c = list[pick];
                    chosen.push_back(c);
                    point(MOOD_SRC_RING + static_cast<std::int64_t>(kind), c % n, c / n, t_.focus_radius, 0,
                          parent.from_year, std::nullopt, parent.event, region, 0, j);
                    placed = true;
                }
                if (!placed) {
                    foci_short_ += count - j;
                    break;
                }
            }
        }
    }

    [[nodiscard]] std::int64_t height_at(std::int32_t x, std::int32_t y) const {
        return worldgen::height_mm(std::int32_t{in_.elevation[static_cast<std::size_t>(y) * static_cast<std::size_t>(in_.n) +
                                                           static_cast<std::size_t>(x)]});
    }

    // P6-07a 2: rise(c).
    [[nodiscard]] std::int64_t rise(std::int32_t x, std::int32_t y) const {
        const std::int64_t here = height_at(x, y);
        std::int64_t best = 0;
        constexpr std::int32_t NX[4] = {1, -1, 0, 0};
        constexpr std::int32_t NY[4] = {0, 0, 1, -1};
        for (int d = 0; d < 4; ++d) {
            const std::int32_t nx = x + NX[d], ny = y + NY[d];
            if (nx < 0 || ny < 0 || nx >= in_.n || ny >= in_.n) {
                continue;
            }
            const std::int64_t v = height_at(nx, ny) - here;
            best = std::max(best, v < 0 ? -v : v);
        }
        return best;
    }

    [[nodiscard]] bool spring(std::int32_t x, std::int32_t y) const {
        for (std::int32_t dy = -1; dy <= 1; ++dy) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                const std::int32_t nx = x + dx, ny = y + dy;
                if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= in_.n || ny >= in_.n) {
                    continue;
                }
                const std::uint8_t wv =
                    in_.water[static_cast<std::size_t>(ny) * static_cast<std::size_t>(in_.n) + static_cast<std::size_t>(nx)];
                if (wv == 1U || wv == 2U) {
                    return true;
                }
            }
        }
        return false;
    }

    MoodsOutput finish() {
        std::stable_sort(out_.begin(), out_.end(), [](const Intent& a, const Intent& b) {
            return std::make_tuple(a.row.source, a.row.cause, a.k) < std::make_tuple(b.row.source, b.row.cause, b.k);
        });
        MoodsOutput r;
        for (std::size_t i = 0; i < out_.size(); ++i) {
            if (i > 0 && out_[i - 1].row.source == out_[i].row.source && out_[i - 1].row.cause == out_[i].row.cause &&
                out_[i - 1].k == out_[i].k) {
                fail("duplicate source " + num(out_[i].row.source) + " cause " + num(out_[i].row.cause));
            }
            out_[i].row.id = static_cast<std::int64_t>(i) + 1;
        }
        // A focus's parent: the N1 row of its region (sorted before every focus).
        for (Intent& f : out_) {
            if (!is_focus_source(f.row.source)) {
                continue;
            }
            for (const Intent& p : out_) {
                if (p.row.source == MOOD_SRC_FAE_WOOD && p.row.cause == f.row.cause) {
                    f.row.parent = p.row.id;
                    break;
                }
            }
        }
        for (Intent& f : out_) {
            r.rows.push_back(f.row);
        }
        r.foci_short = foci_short_;
        r.bless_unplaced = bless_unplaced_;
        r.curse_unplaced = curse_unplaced_;
        r.court_unplaced = court_unplaced_;
        r.corrupt_floor_added = floor_added_;
        r.corrupt_floor_short = floor_short_;
        return r;
    }
};

}  // namespace

MoodsOutput derive_moods(const MoodsInput& input, const MoodsTuning& t) {
    if (input.history == nullptr) {
        fail("input precondition: no history");
    }
    const std::size_t cells = static_cast<std::size_t>(input.n) * static_cast<std::size_t>(input.n);
    if (input.region_layer.size() != cells || input.biome_layer.size() != cells || input.water.size() != cells ||
        input.timber.size() != cells || input.elevation.size() != cells) {
        fail("input precondition: a layer is not " + num(input.n) + " x " + num(input.n) + " cells");
    }
    return MoodBuilder(input, t).run();
}

}  // namespace worldgen::derive

namespace worldgen::stages {

namespace {

void require_prerequisites(const StageContext& context, std::string_view who) {
    for (const std::string_view s : MOODS_PREREQUISITES) {
        if (!context.stage_ran(s)) {
            throw FatalError(std::string(who) + ": input precondition: stage " + std::string(s) +
                             " did not run in this run");
        }
    }
}

}  // namespace

void run_moods(StageContext& context) {
    require_prerequisites(context, "moods");
    if (context.regions().empty()) {
        throw FatalError("moods: input precondition: no region rows");
    }
    const derive::MoodsTuning t = derive::moods_tuning_from(context.content());
    const std::int32_t n = static_cast<std::int32_t>(context.map_size());
    using derive::moods_detail::layer_as;
    const std::vector<std::uint16_t> region = layer_as<std::uint16_t>(context.layer("region"), "region", "moods");
    const std::vector<std::uint8_t> biome = layer_as<std::uint8_t>(context.layer("biome"), "biome", "moods");
    const std::vector<std::uint8_t> water = layer_as<std::uint8_t>(context.layer("water"), "water", "moods");
    const std::vector<std::uint8_t> timber = layer_as<std::uint8_t>(context.layer("timber"), "timber", "moods");
    const std::vector<std::int16_t> elevation =
        layer_as<std::int16_t>(context.layer("elevation"), "elevation", "moods");
    std::vector<std::int64_t> region64(region.begin(), region.end());
    // The land marks with their sources: derive_marks over the same rows as
    // the stage marks (impl notes E-2), checked against the committed rows.
    std::vector<derive::BattlefieldCell> fields;
    for (const db::DerivedSiteRow& d : context.derived_sites()) {
        if (d.kind == 11) {
            fields.push_back(derive::BattlefieldCell{d.origin_event, d.x, d.y});
        }
    }
    std::stable_sort(fields.begin(), fields.end(),
                     [](const derive::BattlefieldCell& a, const derive::BattlefieldCell& b) { return a.battle < b.battle; });
    derive::MarksInput h;
    h.n = n;
    h.end_year = context.history_params().span;
    h.region_layer = region64;
    h.regions = context.regions();
    h.events = context.events();
    h.event_participants = context.event_participants();
    h.event_values = context.event_values();
    h.event_causes = context.event_causes();
    h.settlements = context.settlements();
    h.census = context.settlement_census();
    h.sites = context.sites();
    h.monsters = context.monsters();
    h.monster_kinds = context.monster_kinds();
    h.artifacts = context.artifacts();
    h.artifact_holdings = context.artifact_holdings();
    h.gods = context.gods();
    h.battlefields = fields;
    const std::vector<derive::MarkIntent> marks = derive::derive_marks(h, derive::marks_tuning_from(context.content()));
    const std::span<const db::LandMarkTableRow> committed = context.land_marks();
    if (marks.size() != committed.size()) {
        throw FatalError("moods: input precondition: the land marks differ from the stage marks");
    }
    for (std::size_t i = 0; i < marks.size(); ++i) {
        if (!(marks[i].row == committed[i])) {
            throw FatalError("moods: input precondition: the land marks differ from the stage marks");
        }
    }
    derive::MoodsInput in;
    in.seed = context.seed();
    in.n = n;
    in.end_year = h.end_year;
    in.region_layer = region;
    in.biome_layer = biome;
    in.water = water;
    in.timber = timber;
    in.elevation = elevation;
    in.regions = context.regions();
    in.biomes = context.biomes();
    in.history = &h;
    in.marks = marks;
    in.civilizations = context.civilizations();
    in.races = context.races();
    in.region_control = context.region_controls();
    in.factions = context.factions();
    in.dungeons = context.dungeons();
    in.prizes = context.dungeon_prizes();
    in.derived_sites = context.derived_sites();
    const derive::MoodsOutput out = derive::derive_moods(in, t);
    for (const db::LandMoodTableRow& r : out.rows) {
        context.write_land_mood(r);
    }
    for (std::size_t k = 0; k < derive::MOODS_FIELD_COUNT; ++k) {
        context.set_meta_integer(derive::moods_meta_key(k), derive::moods_field(t, k));
    }
    context.set_meta_integer(derive::MOODS_META_FOCI_SHORT, out.foci_short);
    context.set_meta_integer(derive::MOODS_META_BLESS_UNPLACED, out.bless_unplaced);
    context.set_meta_integer(derive::MOODS_META_CURSE_UNPLACED, out.curse_unplaced);
    context.set_meta_integer(derive::MOODS_META_COURT_UNPLACED, out.court_unplaced);
    context.set_meta_integer(derive::MOODS_META_FLOOR_ADDED, out.corrupt_floor_added);
    context.set_meta_integer(derive::MOODS_META_FLOOR_SHORT, out.corrupt_floor_short);
}

}  // namespace worldgen::stages
