#pragma once

// P6-08d the sky table (spec docs/specs/p6-08d-sky-table.md): the pure rules
// of the derivation stage `sky`. The integer sine (2.1), the season table
// (4), the order of the tides (5), the constellations (6) and their
// separation (7), the tuning derive.sky (8), the data kind asterism (9) and
// the reader checks SK0 to SK10 (13).
//
// Determinism (14): integers only; floor division, its non-negative
// remainder and rdiv written out; draws are history::draw of the four keys
// K_T, K_S, K_M, K_F (streams 177 to 180) with fixed constants, god ids, star
// indices and attempt numbers; no Rng; the skeleton list is sorted by a total
// key before the pick; gods, stars and attempts in ascending order.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::derive {

// --- 8: design constants (not tuning) ---------------------------------------------------
inline constexpr std::int64_t SKY_DAYS = 210;
inline constexpr std::int64_t SKY_TIDES = 15;
inline constexpr std::int64_t SKY_TIDE_DAYS = 14;
inline constexpr std::int64_t SKY_TIDE_HARVEST = 8;
inline constexpr std::int64_t SKY_TIDE_DEATH = 12;
inline constexpr std::int64_t SKY_TIDE_RUIN = 13;
inline constexpr std::int64_t SKY_WAR_FIRST = 4;
inline constexpr std::int64_t SKY_WAR_LAST = 7;
inline constexpr std::int64_t SKY_CAMP_RUN = 2;
// 2: sky units per turn; the quarter and half turn in su.
inline constexpr std::int64_t SKY_TURN_SU = 25200;
inline constexpr std::int64_t SKY_POLE_SU = 6300;
// 2.1: pi/2 in Q30.
inline constexpr std::int64_t SKY_HALF_PI_Q30 = 1686629713;
inline constexpr std::int64_t SKY_Q30 = std::int64_t{1} << 30;
inline constexpr std::int64_t SKY_Q14 = 16384;

// God domains (P5-08 9) and camps.
inline constexpr std::int64_t SKY_DOMAIN_CREATION = 1;
inline constexpr std::int64_t SKY_DOMAIN_WAR = 2;
inline constexpr std::int64_t SKY_DOMAIN_DEATH = 3;
inline constexpr std::int64_t SKY_DOMAIN_HARVEST = 4;
inline constexpr std::int64_t SKY_DOMAIN_RUIN = 9;

// 11.2: codes.
inline constexpr std::int64_t SKY_KIND_FIXED = 1;
inline constexpr std::int64_t SKY_KIND_WAR = 2;
inline constexpr std::int64_t SKY_KIND_CREATOR = 3;
inline constexpr std::int64_t SKY_KIND_FREE = 4;
inline constexpr std::int64_t SKY_ROLE_HEART = 1;
inline constexpr std::int64_t SKY_ROLE_FIGURE = 2;
inline constexpr std::int64_t SKY_ROLE_LOOSE = 3;
inline constexpr std::int64_t SKY_ROLE_FIELD = 4;

// The camp words good, neutral, evil (0 to 2); "" outside.
[[nodiscard]] std::string_view sky_camp_word(std::int64_t camp) noexcept;
// The domain words of the asterism kind: any, creation, war, death, harvest,
// craft, wild, oaths, lore, ruin (index 0 any, then domain 1 to 9).
[[nodiscard]] const std::array<std::string_view, 10>& sky_domain_words() noexcept;

// --- 2: floor division, its remainder, rdiv ------------------------------------------------
[[nodiscard]] constexpr std::int64_t sky_div(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t q = a / b;
    return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}
[[nodiscard]] constexpr std::int64_t sky_mod(std::int64_t a, std::int64_t b) noexcept {
    return a - sky_div(a, b) * b;
}
// rdiv(a, b) = (2a + b) div (2b), b > 0: round half up.
[[nodiscard]] constexpr std::int64_t sky_rdiv(std::int64_t a, std::int64_t b) noexcept {
    return sky_div(2 * a + b, 2 * b);
}

// --- 2.1: the integer sine ----------------------------------------------------------------
// sin(2 pi n / m) in Q30, m >= 1 (FatalError otherwise), any n.
[[nodiscard]] std::int64_t sky_sin_q30(std::int64_t n, std::int64_t m);
[[nodiscard]] std::int64_t sky_cos_q30(std::int64_t n, std::int64_t m);
// (sky_sin_q30 + 2^15) div 2^16.
[[nodiscard]] std::int64_t sky_sin_q14(std::int64_t n, std::int64_t m);
[[nodiscard]] std::int64_t sky_cos_q14(std::int64_t n, std::int64_t m);

// --- 8: tuning derive.sky; SkyTuning{} equals the shipped file -------------------------------
struct SkyTuning {
    std::int64_t latitude_su = 3640, tilt_su = 1494, day_amp_min = 240, warm_lag_days = 12;
    std::int64_t moon_period = 30, moon_new = 0, spread = 1;
    std::int64_t dec_min_su = 140, dec_max_su = 420, bands = 3, band_step_su = 1960;
    std::int64_t rot_max = 25, scale_min = 850, scale_max = 1000;
    std::int64_t unit_su = 105, jitter_su = 8;
    std::int64_t heart_mag_min = 5, heart_mag_max = 15, star_mag_min = 16, star_mag_max = 40;
    std::int64_t loose_mag_min = 35, loose_mag_max = 55;
    std::int64_t loose_good_min = 1, loose_good_max = 2, loose_neutral_min = 2, loose_neutral_max = 3;
    std::int64_t loose_evil_min = 3, loose_evil_max = 5, loose_r_units = 8;
    std::int64_t star_gap_su = 14, gap_min_su = 105;
    std::int64_t field_stars = 0, field_mag_min = 40, field_mag_max = 60, field_gap_su = 35,
                 field_dec_min_su = -2660;

    friend bool operator==(const SkyTuning&, const SkyTuning&) = default;
};

// 8: the fields in the table's order, with the loader's ranges: the 34 of
// the table and, after dec_max_su, bands and band_step_su (round 2 notes).
inline constexpr std::size_t SKY_FIELD_COUNT = 36;
struct SkyFieldSpec {
    std::string_view name;
    std::int64_t min = 0, max = 0;
};
[[nodiscard]] const std::array<SkyFieldSpec, SKY_FIELD_COUNT>& sky_fields() noexcept;
[[nodiscard]] std::int64_t sky_field(const SkyTuning& t, std::size_t k) noexcept;
void set_sky_field(SkyTuning& t, std::size_t k, std::int64_t v) noexcept;

// 11.3: the meta keys: "sky.<field>" and the nine stage keys.
inline constexpr std::string_view SKY_META_PREFIX = "sky.";
inline constexpr std::string_view SKY_META_PANTHEON_FULL = "sky.pantheon_full";
inline constexpr std::string_view SKY_META_ORDER_LEVEL = "sky.order_level";
inline constexpr std::string_view SKY_META_ORDER_SKELETONS = "sky.order_skeletons";
inline constexpr std::string_view SKY_META_ORDER_PICK = "sky.order_pick";
inline constexpr std::string_view SKY_META_GAP_MIN = "sky.creator_gap_min";
inline constexpr std::string_view SKY_META_GAP_MAX = "sky.creator_gap_max";
inline constexpr std::string_view SKY_META_MOON_NEW_DAY = "sky.moon_new_day";
inline constexpr std::string_view SKY_META_LOOSE_DROPPED = "sky.loose_dropped";
inline constexpr std::string_view SKY_META_FIELD_DROPPED = "sky.field_dropped";
[[nodiscard]] std::string sky_meta_key(std::size_t k);

// 8: the data check sky_ranges; every failing message joined by "; ",
// nullopt when it passes.
[[nodiscard]] std::optional<std::string> sky_ranges_problem(const SkyTuning& t);

// The definition derive.sky of the content; FatalError when absent.
[[nodiscard]] SkyTuning sky_tuning_from(const data::ContentSet& content);

// 11.3: the tuning and the stage keys echoed in meta. bad_key names the first
// missing or invalid key (not canonical decimal, or outside the field's
// range; a stage key below 0) in key-list order.
struct SkyMeta {
    SkyTuning tuning;
    std::int64_t pantheon_full = 0, order_level = 0, order_skeletons = 0, order_pick = 0, creator_gap_min = 0,
                 creator_gap_max = 0, moon_new_day = 0, loose_dropped = 0, field_dropped = 0;
    std::optional<std::string> bad_key;
};
template <class MetaFn>
[[nodiscard]] SkyMeta sky_tuning_from_meta(const MetaFn& meta);

// --- 4: the season table --------------------------------------------------------------------
// 4.1: the first new moon of the year M (0 without a moon).
[[nodiscard]] std::int64_t sky_moon_new_day(const SkyTuning& t, std::uint64_t seed);
// 4: the 210 rows, days 1 to 210.
[[nodiscard]] std::vector<db::SkyDayRow> sky_day_rows(const SkyTuning& t, std::uint64_t seed);
// 4: the right ascension on the meridian at clock minute m (0 to 1439) of day d.
[[nodiscard]] std::int64_t sky_lst(std::int64_t day, std::int64_t minute) noexcept;

// --- 5: the order of the tides ---------------------------------------------------------------
struct SkyTideOrder {
    int level = 0;  // 0: not a full pantheon (everything else empty)
    std::int64_t skeletons = 0, pick = 0, gap_min = 0, gap_max = 0;
    std::array<std::int64_t, SKY_TIDES> god_of_tide{};  // index t - 1
    std::array<std::int64_t, SKY_TIDES> kind{};
    [[nodiscard]] bool full() const noexcept { return level > 0; }
    friend bool operator==(const SkyTideOrder&, const SkyTideOrder&) = default;
};
// 5.1: the god rows form a full pantheon.
[[nodiscard]] bool sky_pantheon_full(std::span<const db::GodRow> gods) noexcept;
// 5.2 H4: the ordered creators (gods of domain 1 whose race is present),
// ascending (awakening_year, race id); a present race with no awakening year
// sorts as year 0.
[[nodiscard]] std::vector<std::int64_t> sky_ordered_creators(std::span<const db::GodRow> gods,
                                                             std::span<const db::RaceRow> races);
// 5.3 with the ladder.
[[nodiscard]] SkyTideOrder sky_tide_order(std::span<const db::GodRow> gods, std::span<const db::RaceRow> races,
                                          std::uint64_t seed, const SkyTuning& t);

// --- 9: the asterisms -----------------------------------------------------------------------
struct SkyPoint {
    std::int64_t x = 0, y = 0;
    friend bool operator==(const SkyPoint&, const SkyPoint&) = default;
};
struct SkyAsterism {
    std::string id, name;
    std::int64_t domain = 0;  // 0 any, else 1 to 9
    std::int64_t camp = -1;   // -1 any, else 0 to 2
    std::string race;         // "any" or a race key
    std::int64_t heart = 1;
    std::vector<SkyPoint> stars;
    std::vector<std::pair<std::int64_t, std::int64_t>> lines;  // 1-based star indices
};
inline constexpr std::string_view SKY_ASTERISM_KIND = "asterism";
inline constexpr std::string_view SKY_ASTERISM_DIRECTORY = "asterisms";
// The definitions of kind asterism, ascending id (empty when the kind is absent).
[[nodiscard]] std::vector<SkyAsterism> sky_asterisms_from(const data::ContentSet& content);
// 9: the data check asterism_shape of one definition, messages joined by
// "; " and each prefixed "asterism <id>: "; nullopt when it passes.
[[nodiscard]] std::optional<std::string> sky_asterism_shape_problem(const SkyAsterism& a);
// 6.1: the index of the asterism fitting god g, or nullopt.
[[nodiscard]] std::optional<std::size_t> sky_asterism_for(std::span<const SkyAsterism> asterisms,
                                                          const db::GodRow& god, std::span<const db::RaceRow> races);

// --- 6: constellations ------------------------------------------------------------------------
// A figure star as the recomputation reads it: its seq (1-based index in the
// asterism) and grid point.
struct SkyGridPoint {
    std::int64_t seq = 0, x = 0, y = 0;
};
// 6.2 to 6.5 for one god: the centre, rotation and scale, the figure stars
// (in the given order) and the loose stars (ids 0: the caller numbers them).
struct SkyFigure {
    std::int64_t ra = 0, dec = 0, rotation = 0, scale = 0;
    std::vector<db::SkyStarRow> stars;
    std::int64_t loose_dropped = 0;
};
[[nodiscard]] SkyFigure sky_figure(std::uint64_t seed, const SkyTuning& t, std::int64_t god, std::int64_t camp,
                                   std::int64_t tide, std::span<const SkyGridPoint> points, std::int64_t heart_seq);
// 6.2 (round 2): the declination band of tide t, t mod bands, and the
// lowest centre declination of that band, dec_min_su + band * band_step_su.
[[nodiscard]] std::int64_t sky_band_of(const SkyTuning& t, std::int64_t tide) noexcept;
[[nodiscard]] std::int64_t sky_band_dec_min(const SkyTuning& t, std::int64_t tide) noexcept;
// 8 (round 2): the highest centre declination any band allows, and its bound.
inline constexpr std::int64_t SKY_DEC_TOP_MAX_SU = 4900;
[[nodiscard]] constexpr std::int64_t sky_dec_top(const SkyTuning& t) noexcept {
    return t.dec_max_su + (t.bands - 1) * t.band_step_su;
}
// 6.2: the centre right ascension of tide t.
[[nodiscard]] std::int64_t sky_centre_ra(std::int64_t tide) noexcept;
// 6.7: the field stars (god 0, ids 0) against the given constellation stars.
[[nodiscard]] std::vector<db::SkyStarRow> sky_field_stars(std::uint64_t seed, const SkyTuning& t,
                                                          std::span<const db::SkyStarRow> constellation_stars,
                                                          std::int64_t& dropped);
// 7: true when the two stars are closer than theta su.
[[nodiscard]] bool sky_closer_than(std::int64_t ra1, std::int64_t dec1, std::int64_t ra2, std::int64_t dec2,
                                   std::int64_t theta);

// 6: every row of a full pantheon. FatalError "sky: ..." on a missing
// asterism (6.1) or a separation failure (7).
struct SkyStars {
    std::vector<db::SkyConstellationRow> constellations;
    std::vector<db::SkyStarRow> stars;
    std::vector<db::SkyLineRow> lines;
    std::int64_t loose_dropped = 0, field_dropped = 0;
};
[[nodiscard]] SkyStars sky_constellations(std::uint64_t seed, const SkyTuning& t, std::span<const db::GodRow> gods,
                                          std::span<const db::RaceRow> races, const SkyTideOrder& order,
                                          std::span<const SkyAsterism> asterisms);

// --- 13: reader checks SK0 to SK10 --------------------------------------------------------------
struct SkyCheckWorld {
    std::uint64_t seed = 0;
    bool sky_ran = false;
    SkyMeta meta;  // when sky_ran (bad_key empty)
    std::span<const db::GodRow> gods;
    std::span<const db::RaceRow> races;
};
struct SkyTables {
    std::span<const db::SkyDayRow> days;
    std::span<const db::SkyTideRow> tides;
    std::span<const db::SkyConstellationRow> constellations;
    std::span<const db::SkyStarRow> stars;
    std::span<const db::SkyLineRow> lines;
};
[[nodiscard]] std::optional<std::string> sky_tables_problem(const SkyTables& tables, const SkyCheckWorld& world);

// --- template definition ----------------------------------------------------------------------
namespace sky_detail {
[[nodiscard]] std::optional<std::int64_t> parse_canonical_i64(const std::optional<std::string>& text);
}

template <class MetaFn>
SkyMeta sky_tuning_from_meta(const MetaFn& meta) {
    SkyMeta r;
    for (std::size_t k = 0; k < SKY_FIELD_COUNT; ++k) {
        const std::string key = sky_meta_key(k);
        const std::optional<std::int64_t> v = sky_detail::parse_canonical_i64(meta(key));
        if (!v || *v < sky_fields()[k].min || *v > sky_fields()[k].max) {
            r.bad_key = key;
            return r;
        }
        set_sky_field(r.tuning, k, *v);
    }
    const std::string_view keys[9] = {SKY_META_PANTHEON_FULL, SKY_META_ORDER_LEVEL,  SKY_META_ORDER_SKELETONS,
                                      SKY_META_ORDER_PICK,    SKY_META_GAP_MIN,      SKY_META_GAP_MAX,
                                      SKY_META_MOON_NEW_DAY,  SKY_META_LOOSE_DROPPED, SKY_META_FIELD_DROPPED};
    std::int64_t* out[9] = {&r.pantheon_full,   &r.order_level,     &r.order_skeletons,
                            &r.order_pick,      &r.creator_gap_min, &r.creator_gap_max,
                            &r.moon_new_day,    &r.loose_dropped,   &r.field_dropped};
    for (std::size_t i = 0; i < 9; ++i) {
        const std::string key(keys[i]);
        const std::optional<std::int64_t> v = sky_detail::parse_canonical_i64(meta(key));
        if (!v || *v < 0) {
            r.bad_key = key;
            return r;
        }
        *out[i] = *v;
    }
    return r;
}

}  // namespace worldgen::derive
