// Stage P6-08d sky (spec docs/specs/p6-08d-sky-table.md 2, 4, 5, 8, 11): the
// integer sine, the tuning and its meta keys, the season table, the order of
// the tides and the stage, which writes the five sky tables and the meta keys
// of 11.3.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/derive/sky.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/stages/chronology.hpp"
#include "worldgen/stages/sky.hpp"

namespace worldgen::derive {

namespace {

constexpr std::array<std::string_view, 10> DOMAIN_WORDS = {"any",  "creation", "war",   "death", "harvest",
                                                           "craft", "wild",     "oaths", "lore",  "ruin"};

constexpr std::array<SkyFieldSpec, SKY_FIELD_COUNT> FIELDS = {{
    {"latitude_su", 0, 5600},     {"tilt_su", 0, 3500},           {"day_amp_min", 0, 360},
    {"warm_lag_days", 0, 52},     {"moon_period", 0, 60},         {"moon_new", 0, 60},
    {"spread", 0, 1},             {"dec_min_su", -2000, 4200},    {"dec_max_su", -2000, 4200},
    {"bands", 1, 3},              {"band_step_su", 0, 3000},
    {"rot_max", 0, 180},          {"scale_min", 500, 1000},       {"scale_max", 500, 1000},
    {"unit_su", 10, 120},         {"jitter_su", 0, 30},           {"heart_mag_min", 0, 60},
    {"heart_mag_max", 0, 60},     {"star_mag_min", 0, 60},        {"star_mag_max", 0, 60},
    {"loose_mag_min", 0, 60},     {"loose_mag_max", 0, 60},       {"loose_good_min", 0, 8},
    {"loose_good_max", 0, 8},     {"loose_neutral_min", 0, 8},    {"loose_neutral_max", 0, 8},
    {"loose_evil_min", 0, 8},     {"loose_evil_max", 0, 8},       {"loose_r_units", 1, 9},
    {"star_gap_su", 1, 100},      {"gap_min_su", 0, 700},         {"field_stars", 0, 2000},
    {"field_mag_min", 0, 60},     {"field_mag_max", 0, 60},       {"field_gap_su", 0, 700},
    {"field_dec_min_su", -6300, 0},
}};

std::int64_t* field_ptr(SkyTuning& t, std::size_t k) noexcept {
    std::int64_t* const all[SKY_FIELD_COUNT] = {
        &t.latitude_su,       &t.tilt_su,           &t.day_amp_min,    &t.warm_lag_days,  &t.moon_period,
        &t.moon_new,          &t.spread,            &t.dec_min_su,     &t.dec_max_su,     &t.bands,
        &t.band_step_su,      &t.rot_max,
        &t.scale_min,         &t.scale_max,         &t.unit_su,        &t.jitter_su,      &t.heart_mag_min,
        &t.heart_mag_max,     &t.star_mag_min,      &t.star_mag_max,   &t.loose_mag_min,  &t.loose_mag_max,
        &t.loose_good_min,    &t.loose_good_max,    &t.loose_neutral_min, &t.loose_neutral_max,
        &t.loose_evil_min,    &t.loose_evil_max,    &t.loose_r_units,  &t.star_gap_su,    &t.gap_min_su,
        &t.field_stars,       &t.field_mag_min,     &t.field_mag_max,  &t.field_gap_su,   &t.field_dec_min_su,
    };
    return k < SKY_FIELD_COUNT ? all[k] : nullptr;
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

[[noreturn]] void fail(const std::string& message) {
    throw FatalError(message);
}

std::uint64_t u64(std::int64_t v) noexcept {
    return static_cast<std::uint64_t>(v);
}

// 2.1: the Taylor series on [0, pi/2] in Q30.
std::int64_t series(std::int64_t x) noexcept {
    std::int64_t s = x;
    std::int64_t t = x;
    for (std::int64_t k = 1; k <= 6; ++k) {
        t = ((t * x) / SKY_Q30 * x) / SKY_Q30;  // non-negative: truncation is floor
        t = t / ((2 * k) * (2 * k + 1));
        s = (k % 2 == 1) ? s - t : s + t;
    }
    return s;
}

}  // namespace

namespace sky_detail {

std::optional<std::int64_t> parse_canonical_i64(const std::optional<std::string>& text) {
    return rock_detail::parse_canonical_i64(text);
}

}  // namespace sky_detail

std::string_view sky_camp_word(std::int64_t camp) noexcept {
    switch (camp) {
        case 0: return "good";
        case 1: return "neutral";
        case 2: return "evil";
        default: return "";
    }
}

const std::array<std::string_view, 10>& sky_domain_words() noexcept {
    return DOMAIN_WORDS;
}

// --- 2.1 ----------------------------------------------------------------------------------

std::int64_t sky_sin_q30(std::int64_t n, std::int64_t m) {
    if (m < 1 || m > (std::int64_t{1} << 31)) {
        fatal("sky_sin_q30: m must be 1 to 2^31");
    }
    const std::int64_t np = sky_mod(n, m);
    const std::int64_t q = sky_div(4 * np, m);
    const std::int64_t r = 4 * np - q * m;
    const auto s = [m](std::int64_t rr) { return series((rr * SKY_HALF_PI_Q30) / m); };
    switch (q) {
        case 0: return s(r);
        case 1: return s(m - r);
        case 2: return -s(r);
        default: return -s(m - r);
    }
}

std::int64_t sky_cos_q30(std::int64_t n, std::int64_t m) {
    return sky_sin_q30(4 * n + m, 4 * m);
}

std::int64_t sky_sin_q14(std::int64_t n, std::int64_t m) {
    return sky_div(sky_sin_q30(n, m) + (std::int64_t{1} << 15), std::int64_t{1} << 16);
}

std::int64_t sky_cos_q14(std::int64_t n, std::int64_t m) {
    return sky_div(sky_cos_q30(n, m) + (std::int64_t{1} << 15), std::int64_t{1} << 16);
}

// --- 8 ------------------------------------------------------------------------------------

const std::array<SkyFieldSpec, SKY_FIELD_COUNT>& sky_fields() noexcept {
    return FIELDS;
}

std::int64_t sky_field(const SkyTuning& t, std::size_t k) noexcept {
    SkyTuning copy = t;
    const std::int64_t* p = field_ptr(copy, k);
    return p != nullptr ? *p : 0;
}

void set_sky_field(SkyTuning& t, std::size_t k, std::int64_t v) noexcept {
    if (std::int64_t* p = field_ptr(t, k)) {
        *p = v;
    }
}

std::string sky_meta_key(std::size_t k) {
    return std::string(SKY_META_PREFIX) + std::string(FIELDS.at(k).name);
}

std::optional<std::string> sky_ranges_problem(const SkyTuning& t) {
    std::string out;
    const auto add = [&out](const std::string& m) { out += (out.empty() ? "" : "; ") + m; };
    const auto pair = [&add](std::string_view a, std::int64_t va, std::string_view b, std::int64_t vb) {
        if (va > vb) {
            add("sky: " + std::string(a) + " above " + std::string(b));
        }
    };
    pair("dec_min_su", t.dec_min_su, "dec_max_su", t.dec_max_su);
    pair("scale_min", t.scale_min, "scale_max", t.scale_max);
    pair("heart_mag_min", t.heart_mag_min, "heart_mag_max", t.heart_mag_max);
    pair("star_mag_min", t.star_mag_min, "star_mag_max", t.star_mag_max);
    pair("loose_mag_min", t.loose_mag_min, "loose_mag_max", t.loose_mag_max);
    pair("loose_good_min", t.loose_good_min, "loose_good_max", t.loose_good_max);
    pair("loose_neutral_min", t.loose_neutral_min, "loose_neutral_max", t.loose_neutral_max);
    pair("loose_evil_min", t.loose_evil_min, "loose_evil_max", t.loose_evil_max);
    pair("field_mag_min", t.field_mag_min, "field_mag_max", t.field_mag_max);
    if (t.heart_mag_max >= t.star_mag_min) {
        add("sky: heart_mag_max must be below star_mag_min");
    }
    if (t.moon_new > t.moon_period) {
        add("sky: moon_new above moon_period");
    }
    if (sky_dec_top(t) > SKY_DEC_TOP_MAX_SU) {
        add("sky: dec_max_su + (bands - 1) * band_step_su must be at most 4900");
    }
    if (sky_div(t.unit_su * t.scale_min, 1000) < 3 * t.jitter_su + t.star_gap_su + 3) {
        // U+00D7 as UTF-8 bytes (lint rule non-ascii-literal).
        add("sky: unit_su \xC3\x97"
            " scale_min div 1000 must be at least 3 \xC3\x97"
            " jitter_su + star_gap_su + 3");
    }
    if (out.empty()) {
        return std::nullopt;
    }
    return out;
}

SkyTuning sky_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_SKY_ID);
    if (d == nullptr) {
        fatal("sky: tuning: the content has no definition derive.sky");
    }
    SkyTuning t;
    for (std::size_t k = 0; k < SKY_FIELD_COUNT; ++k) {
        set_sky_field(t, k, d->record.get_int(FIELDS[k].name));
    }
    return t;
}

// --- 4 ------------------------------------------------------------------------------------

std::int64_t sky_moon_new_day(const SkyTuning& t, std::uint64_t seed) {
    if (t.moon_period <= 0) {
        return 0;
    }
    if (t.moon_new != 0) {
        return t.moon_new;
    }
    const std::uint64_t key = stream_key(seed, streams::derive_sky_moon);
    return 1 + static_cast<std::int64_t>(history::pick(history::draw(key, 1, 0, 0, 0), u64(t.moon_period)));
}

std::vector<db::SkyDayRow> sky_day_rows(const SkyTuning& t, std::uint64_t seed) {
    const std::int64_t moon = sky_moon_new_day(t, seed);
    const std::int64_t p = t.moon_period;
    std::vector<db::SkyDayRow> rows;
    rows.reserve(static_cast<std::size_t>(SKY_DAYS));
    for (std::int64_t d = 1; d <= SKY_DAYS; ++d) {
        db::SkyDayRow r;
        r.day = d;
        r.tide = sky_div(d - 1, SKY_TIDE_DAYS) + 1;
        r.tide_day = sky_mod(d - 1, SKY_TIDE_DAYS) + 1;
        r.season = sky_div(2 * d - 1, 105) + 1;
        r.sun = sky_sin_q14(d, SKY_DAYS);
        r.sun_dec = sky_rdiv(t.tilt_su * r.sun, SKY_Q14);
        r.noon_alt = (SKY_POLE_SU - t.latitude_su) + r.sun_dec;
        r.day_minutes = 720 + sky_rdiv(t.day_amp_min * r.sun, SKY_Q14);
        r.warmth = sky_sin_q14(d - t.warm_lag_days, SKY_DAYS);
        r.midnight_ra = sky_mod(120 * d + 12660, SKY_TURN_SU);
        if (p > 0) {
            r.moon_age = sky_mod(d - moon, p);
            r.moon_lit = sky_div(1000 * (SKY_Q14 - sky_cos_q14(r.moon_age, p)) + SKY_Q14, 2 * SKY_Q14);
        }
        rows.push_back(r);
    }
    return rows;
}

std::int64_t sky_lst(std::int64_t day, std::int64_t minute) noexcept {
    return sky_mod(120 * (day - 1) + 12660 + sky_div(minute * 25320, 1440), SKY_TURN_SU);
}

// --- 5 ------------------------------------------------------------------------------------

bool sky_pantheon_full(std::span<const db::GodRow> gods) noexcept {
    if (gods.size() != static_cast<std::size_t>(SKY_TIDES)) {
        return false;
    }
    int harvest = 0, death = 0, ruin = 0, war = 0;
    for (const db::GodRow& g : gods) {
        harvest += g.domain == SKY_DOMAIN_HARVEST ? 1 : 0;
        death += g.domain == SKY_DOMAIN_DEATH ? 1 : 0;
        ruin += g.domain == SKY_DOMAIN_RUIN ? 1 : 0;
        war += g.domain == SKY_DOMAIN_WAR ? 1 : 0;
    }
    return harvest == 1 && death == 1 && ruin == 1 && war == 2;
}

std::vector<std::int64_t> sky_ordered_creators(std::span<const db::GodRow> gods, std::span<const db::RaceRow> races) {
    struct Entry {
        std::int64_t year, race, god;
    };
    std::vector<Entry> e;
    for (const db::GodRow& g : gods) {
        if (g.domain != SKY_DOMAIN_CREATION || g.race == 0) {
            continue;
        }
        for (const db::RaceRow& r : races) {
            if (r.id == g.race && r.present == 1) {
                e.push_back(Entry{r.awakening_year.value_or(0), r.id, g.id});
                break;
            }
        }
    }
    std::stable_sort(e.begin(), e.end(), [](const Entry& a, const Entry& b) {
        return a.year != b.year ? a.year < b.year : (a.race != b.race ? a.race < b.race : a.god < b.god);
    });
    std::vector<std::int64_t> out;
    out.reserve(e.size());
    for (const Entry& x : e) {
        out.push_back(x.god);
    }
    return out;
}

namespace {

using Key = std::array<std::int64_t, SKY_TIDES>;

// The cyclic gaps of a set of tides (ascending): min and max; {0, 0} for fewer
// than two.
std::pair<std::int64_t, std::int64_t> cyclic_gaps(std::vector<std::int64_t> tides) {
    if (tides.size() < 2) {
        return {0, 0};
    }
    std::stable_sort(tides.begin(), tides.end());
    std::int64_t lo = SKY_TIDES + 1, hi = -1;
    for (std::size_t i = 0; i < tides.size(); ++i) {
        const std::int64_t g = i + 1 < tides.size() ? tides[i + 1] - tides[i] : tides[0] + SKY_TIDES - tides[i];
        lo = std::min(lo, g);
        hi = std::max(hi, g);
    }
    return {lo, hi};
}

// 5.3 step 1 and 2 at one level of the ladder.
struct Enumerator {
    // Inputs.
    std::array<std::int64_t, SKY_TIDES> key{};   // placed gods' ids (0 for open tides)
    std::array<std::int64_t, SKY_TIDES> camp{};  // camps of every tide being built
    std::vector<std::int64_t> creators;          // placed in ascending tides (level 1)
    std::vector<std::int64_t> creator_camps;
    std::array<std::int64_t, 3> counts{};        // free gods per camp
    bool check_h5 = true;
    bool spread = false;

    // Output.
    std::vector<Key> survivors;
    std::int64_t best_min = -1, best_max = 0;

    // Work.
    std::vector<std::int64_t> open;  // the tides H1 and H2 left (1-based), ascending
    std::vector<std::int64_t> chosen;
    std::vector<std::int64_t> free_tides;

    bool h5() const {
        for (std::int64_t t = 0; t < SKY_TIDES; ++t) {
            const std::int64_t a = camp[static_cast<std::size_t>(t)];
            const std::int64_t b = camp[static_cast<std::size_t>((t + 1) % SKY_TIDES)];
            const std::int64_t c = camp[static_cast<std::size_t>((t + 2) % SKY_TIDES)];
            if (a == b && b == c) {
                return false;
            }
        }
        return true;
    }

    void accept() {
        if (check_h5 && !h5()) {
            return;
        }
        if (spread) {
            const auto [lo, hi] = cyclic_gaps(chosen);
            if (lo > best_min || (lo == best_min && hi < best_max)) {
                best_min = lo;
                best_max = hi;
                survivors.clear();
            } else if (lo != best_min || hi != best_max) {
                return;
            }
        }
        survivors.push_back(key);
    }

    void words(std::size_t at) {
        if (at == free_tides.size()) {
            accept();
            return;
        }
        const auto i = static_cast<std::size_t>(free_tides[at] - 1);
        for (std::size_t k = 0; k < 3; ++k) {
            if (counts[k] == 0) {
                continue;
            }
            --counts[k];
            key[i] = 1000 + static_cast<std::int64_t>(k);
            camp[i] = static_cast<std::int64_t>(k);
            words(at + 1);
            ++counts[k];
        }
        key[i] = 0;
    }

    void choose(std::size_t from) {
        if (chosen.size() == creators.size()) {
            free_tides.clear();
            for (const std::int64_t t : open) {
                if (std::find(chosen.begin(), chosen.end(), t) == chosen.end()) {
                    free_tides.push_back(t);
                }
            }
            for (std::size_t c = 0; c < chosen.size(); ++c) {
                const auto i = static_cast<std::size_t>(chosen[c] - 1);
                key[i] = creators[c];
                camp[i] = creator_camps[c];
            }
            words(0);
            for (const std::int64_t t : chosen) {
                key[static_cast<std::size_t>(t - 1)] = 0;
            }
            return;
        }
        const std::size_t need = creators.size() - chosen.size();
        for (std::size_t j = from; j + need <= open.size(); ++j) {
            chosen.push_back(open[j]);
            choose(j + 1);
            chosen.pop_back();
        }
    }
};

const db::GodRow& god_by_id(std::span<const db::GodRow> gods, std::int64_t id) {
    for (const db::GodRow& g : gods) {
        if (g.id == id) {
            return g;
        }
    }
    fail("sky: no god row " + num(id));
}

}  // namespace

SkyTideOrder sky_tide_order(std::span<const db::GodRow> gods, std::span<const db::RaceRow> races, std::uint64_t seed,
                            const SkyTuning& t) {
    SkyTideOrder out;
    if (!sky_pantheon_full(gods)) {
        return out;
    }
    std::int64_t harvest = 0, death = 0, ruin = 0;
    std::vector<std::int64_t> wars;
    for (const db::GodRow& g : gods) {
        if (g.domain == SKY_DOMAIN_HARVEST) harvest = g.id;
        if (g.domain == SKY_DOMAIN_DEATH) death = g.id;
        if (g.domain == SKY_DOMAIN_RUIN) ruin = g.id;
        if (g.domain == SKY_DOMAIN_WAR) wars.push_back(g.id);
    }
    std::stable_sort(wars.begin(), wars.end());
    const std::vector<std::int64_t> ordered = sky_ordered_creators(gods, races);
    const std::uint64_t key_t = stream_key(seed, streams::derive_sky_tides);

    for (int level = 1; level <= 3; ++level) {
        Enumerator en;
        en.check_h5 = level < 3;
        if (level == 1) {
            en.creators = ordered;
            for (const std::int64_t c : ordered) {
                en.creator_camps.push_back(god_by_id(gods, c).camp);
            }
        }
        en.spread = level == 1 && en.creators.size() >= 2 && t.spread == 1;
        std::vector<std::int64_t> placed = {harvest, death, ruin, wars[0], wars[1]};
        placed.insert(placed.end(), en.creators.begin(), en.creators.end());
        std::vector<std::int64_t> free_gods;  // ascending id
        for (const db::GodRow& g : gods) {
            if (std::find(placed.begin(), placed.end(), g.id) == placed.end()) {
                free_gods.push_back(g.id);
                if (g.camp < 0 || g.camp > 2) {
                    fail("sky: god " + num(g.id) + " has camp " + num(g.camp));
                }
                ++en.counts[static_cast<std::size_t>(g.camp)];
            }
        }
        std::stable_sort(free_gods.begin(), free_gods.end());
        const auto fix = [&](std::int64_t tide, std::int64_t god) {
            en.key[static_cast<std::size_t>(tide - 1)] = god;
            en.camp[static_cast<std::size_t>(tide - 1)] = god_by_id(gods, god).camp;
        };
        fix(SKY_TIDE_HARVEST, harvest);
        fix(SKY_TIDE_DEATH, death);
        fix(SKY_TIDE_RUIN, ruin);
        for (std::int64_t a = SKY_WAR_FIRST; a <= SKY_WAR_LAST; ++a) {
            for (std::int64_t b = SKY_WAR_FIRST; b <= SKY_WAR_LAST; ++b) {
                if (a == b) {
                    continue;
                }
                fix(a, wars[0]);
                fix(b, wars[1]);
                en.open.clear();
                for (std::int64_t tide = 1; tide <= SKY_TIDES; ++tide) {
                    if (tide != SKY_TIDE_HARVEST && tide != SKY_TIDE_DEATH && tide != SKY_TIDE_RUIN && tide != a &&
                        tide != b) {
                        en.open.push_back(tide);
                    }
                }
                en.choose(0);
                en.key[static_cast<std::size_t>(a - 1)] = 0;
                en.key[static_cast<std::size_t>(b - 1)] = 0;
            }
        }
        if (en.survivors.empty()) {
            continue;
        }
        std::stable_sort(en.survivors.begin(), en.survivors.end());
        const auto count = static_cast<std::int64_t>(en.survivors.size());
        const auto index = static_cast<std::int64_t>(history::pick(history::draw(key_t, 1, 0, 0, 0), u64(count)));
        const Key chosen = en.survivors[static_cast<std::size_t>(index)];

        out.level = level;
        out.skeletons = count;
        out.pick = index;
        for (std::size_t i = 0; i < chosen.size(); ++i) {
            out.god_of_tide[i] = chosen[i];
            out.kind[i] = SKY_KIND_FREE;
        }
        // 5.3 step 5: the free gods of each camp, shuffled, into its free tides.
        for (std::int64_t k = 0; k < 3; ++k) {
            std::vector<std::int64_t> f;
            for (const std::int64_t g : free_gods) {
                if (god_by_id(gods, g).camp == k) {
                    f.push_back(g);
                }
            }
            for (std::size_t i = f.size(); i-- > 1;) {
                const std::uint64_t j =
                    history::pick(history::draw(key_t, 2, u64(k), static_cast<std::uint64_t>(i), 0), i + 1U);
                std::swap(f[i], f[static_cast<std::size_t>(j)]);
            }
            std::size_t r = 0;
            for (std::size_t i = 0; i < chosen.size(); ++i) {
                if (chosen[i] == 1000 + k) {
                    out.god_of_tide[i] = f.at(r++);
                }
            }
        }
        out.kind[static_cast<std::size_t>(SKY_TIDE_HARVEST - 1)] = SKY_KIND_FIXED;
        out.kind[static_cast<std::size_t>(SKY_TIDE_DEATH - 1)] = SKY_KIND_FIXED;
        out.kind[static_cast<std::size_t>(SKY_TIDE_RUIN - 1)] = SKY_KIND_FIXED;
        std::vector<std::int64_t> creator_tides;
        for (std::size_t i = 0; i < chosen.size(); ++i) {
            const std::int64_t g = out.god_of_tide[i];
            if (g == wars[0] || g == wars[1]) {
                out.kind[i] = SKY_KIND_WAR;
            }
            if (level == 1 && std::find(ordered.begin(), ordered.end(), g) != ordered.end()) {
                out.kind[i] = SKY_KIND_CREATOR;
            }
            if (std::find(ordered.begin(), ordered.end(), g) != ordered.end()) {
                creator_tides.push_back(static_cast<std::int64_t>(i) + 1);
            }
        }
        const auto [lo, hi] = cyclic_gaps(creator_tides);
        out.gap_min = lo;
        out.gap_max = hi;
        return out;
    }
    fatal("sky: the order of the tides has no skeleton at level 3");
}

}  // namespace worldgen::derive

namespace worldgen::stages {

void run_sky(StageContext& context) {
    if (!context.stage_ran(CHRONOLOGY_STAGE)) {
        throw FatalError("sky: input precondition: stage chronology did not run in this run");
    }
    const derive::SkyTuning t = derive::sky_tuning_from(context.content());
    const std::uint64_t seed = context.seed();
    for (const db::SkyDayRow& r : derive::sky_day_rows(t, seed)) {
        context.write_sky_day(r);
    }
    std::vector<db::GodRow> gods(context.gods().begin(), context.gods().end());
    std::stable_sort(gods.begin(), gods.end(), [](const db::GodRow& a, const db::GodRow& b) { return a.id < b.id; });
    const derive::SkyTideOrder order = derive::sky_tide_order(gods, context.races(), seed, t);
    derive::SkyStars stars;
    if (order.full()) {
        const std::vector<derive::SkyAsterism> asterisms = derive::sky_asterisms_from(context.content());
        stars = derive::sky_constellations(seed, t, gods, context.races(), order, asterisms);
        for (std::int64_t tide = 1; tide <= derive::SKY_TIDES; ++tide) {
            const auto i = static_cast<std::size_t>(tide - 1);
            db::SkyTideRow r;
            r.tide = tide;
            r.god = order.god_of_tide[i];
            r.first_day = derive::SKY_TIDE_DAYS * (tide - 1) + 1;
            for (const db::GodRow& g : gods) {
                if (g.id == r.god) {
                    r.camp = g.camp;
                }
            }
            r.kind = order.kind[i];
            context.write_sky_tide(r);
        }
        for (const db::SkyConstellationRow& r : stars.constellations) {
            context.write_sky_constellation(r);
        }
        for (const db::SkyStarRow& r : stars.stars) {
            context.write_sky_star(r);
        }
        for (const db::SkyLineRow& r : stars.lines) {
            context.write_sky_line(r);
        }
    }
    for (std::size_t k = 0; k < derive::SKY_FIELD_COUNT; ++k) {
        context.set_meta_integer(derive::sky_meta_key(k), derive::sky_field(t, k));
    }
    context.set_meta_integer(derive::SKY_META_PANTHEON_FULL, order.full() ? 1 : 0);
    context.set_meta_integer(derive::SKY_META_ORDER_LEVEL, order.level);
    context.set_meta_integer(derive::SKY_META_ORDER_SKELETONS, order.skeletons);
    context.set_meta_integer(derive::SKY_META_ORDER_PICK, order.pick);
    context.set_meta_integer(derive::SKY_META_GAP_MIN, order.gap_min);
    context.set_meta_integer(derive::SKY_META_GAP_MAX, order.gap_max);
    context.set_meta_integer(derive::SKY_META_MOON_NEW_DAY, derive::sky_moon_new_day(t, seed));
    context.set_meta_integer(derive::SKY_META_LOOSE_DROPPED, stars.loose_dropped);
    context.set_meta_integer(derive::SKY_META_FIELD_DROPPED, stars.field_dropped);
}

}  // namespace worldgen::stages
