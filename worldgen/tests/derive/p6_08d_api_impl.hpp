#pragma once

// P6-08d integration (docs/specs/p6-08d-sky-table.md r1): the only file of the P6-08d tests that names the engineer's
// headers and functions. Compiled only with UNMAPPED_P608D_API (p6_08d_api.hpp). Every library name below is taken from
// the spec (8, 12, 16) and marked GUESS where the spec does not give the exact signature or member; adapt this file only.
// Keep the per-file-state cache of the index (P6-03: a reload per query cost a CI timeout).

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/db/writer.hpp"            // GodRow, RaceRow
#include "worldgen/derive/sky.hpp"           // SkyTuning, sky_sin_q30 .. sky_cos_q14, sky_rdiv, sky_day_rows, sky_lst,
                                             // sky_tide_order, sky_tuning_from, SKY_* (12)
#include "worldgen/inspect/report.hpp"       // build_report
#include "worldgen/inspect/sky_index.hpp"    // SkyIndex, SkyDay, sky_season_word, sky_tide_text (12), render_sky (16)

namespace p608dapi {

namespace wr = worldgen::derive;   // the namespace of worldgen/derive/sky.hpp
namespace wi = worldgen::inspect;

// SkyTuning has one integer member per field of 8, named as the field.
#define P608D_SKY_FIELDS(X)                                                                                                 \
    X(latitude_su) X(tilt_su) X(day_amp_min) X(warm_lag_days) X(moon_period) X(moon_new) X(spread) X(dec_min_su)          \
    X(dec_max_su) X(bands) X(band_step_su) X(rot_max) X(scale_min) X(scale_max) X(unit_su) X(jitter_su) X(heart_mag_min) X(heart_mag_max)           \
    X(star_mag_min) X(star_mag_max) X(loose_mag_min) X(loose_mag_max) X(loose_good_min) X(loose_good_max)                  \
    X(loose_neutral_min) X(loose_neutral_max) X(loose_evil_min) X(loose_evil_max) X(loose_r_units) X(star_gap_su)          \
    X(gap_min_su) X(field_stars) X(field_mag_min) X(field_mag_max) X(field_gap_su) X(field_dec_min_su)

inline Tuning from_tuning(const wr::SkyTuning& r) {
    Tuning t;
#define P608D_GET(f) t[#f] = static_cast<I64>(r.f);
    P608D_SKY_FIELDS(P608D_GET)
#undef P608D_GET
    return t;
}
inline wr::SkyTuning to_tuning(const Tuning& t) {
    wr::SkyTuning r{};
#define P608D_SET(f) r.f = static_cast<decltype(r.f)>(t.at(#f));
    P608D_SKY_FIELDS(P608D_SET)
#undef P608D_SET
    return r;
}

inline I64 engine_sin_q30(I64 n, I64 m) { return static_cast<I64>(wr::sky_sin_q30(n, m)); }
inline I64 engine_cos_q30(I64 n, I64 m) { return static_cast<I64>(wr::sky_cos_q30(n, m)); }
inline I64 engine_sin_q14(I64 n, I64 m) { return static_cast<I64>(wr::sky_sin_q14(n, m)); }
inline I64 engine_cos_q14(I64 n, I64 m) { return static_cast<I64>(wr::sky_cos_q14(n, m)); }
inline I64 engine_rdiv(I64 a, I64 b) { return static_cast<I64>(wr::sky_rdiv(a, b)); }
inline I64 engine_lst(I64 day, I64 minute) { return static_cast<I64>(wr::sky_lst(day, minute)); }
inline I64 engine_band_of(const Tuning& t, I64 tide) { return static_cast<I64>(wr::sky_band_of(to_tuning(t), tide)); }
inline I64 engine_band_dec_min(const Tuning& t, I64 tide) { return static_cast<I64>(wr::sky_band_dec_min(to_tuning(t), tide)); }
inline I64 engine_dec_top(const Tuning& t) { return static_cast<I64>(wr::sky_dec_top(to_tuning(t))); }
inline I64 engine_dec_top_max() { return static_cast<I64>(wr::SKY_DEC_TOP_MAX_SU); }
inline I64 engine_field_count() { return static_cast<I64>(wr::SKY_FIELD_COUNT); }
inline Tuning engine_default_tuning() { return from_tuning(wr::SkyTuning{}); }
inline Tuning sky_tuning(const wd::ContentSet& content) { return from_tuning(wr::sky_tuning_from(content)); }
inline std::vector<std::array<I64, 12>> engine_day_rows(const Tuning& t, std::uint64_t seed) {
    std::vector<std::array<I64, 12>> out;
    for (const auto& r : wr::sky_day_rows(to_tuning(t), seed)) {   // db::SkyDayRow
        out.push_back({static_cast<I64>(r.day), static_cast<I64>(r.tide), static_cast<I64>(r.tide_day), static_cast<I64>(r.season),
                       static_cast<I64>(r.sun), static_cast<I64>(r.sun_dec), static_cast<I64>(r.noon_alt),
                       static_cast<I64>(r.day_minutes), static_cast<I64>(r.warmth), static_cast<I64>(r.midnight_ra),
                       static_cast<I64>(r.moon_age), static_cast<I64>(r.moon_lit)});
    }
    return out;
}
inline Order engine_tide_order(const std::vector<HGod>& gods, const std::vector<HRace>& races, std::uint64_t seed, const Tuning& t) {
    std::vector<worldgen::db::GodRow> gs;
    for (const HGod& g : gods) {
        worldgen::db::GodRow r;
        r.id = g.id;
        r.name = "g" + std::to_string(g.id);
        r.camp = g.camp;
        r.domain = g.domain;
        r.race = g.race;
        gs.push_back(r);
    }
    std::vector<worldgen::db::RaceRow> rs;
    for (const HRace& x : races) {
        worldgen::db::RaceRow r;
        r.id = x.id;
        r.key = x.key;
        r.present = x.present;
        r.awakening_year = x.awakening;
        rs.push_back(r);
    }
    // spans of the rows; the result has level, skeletons, pick, gap_min, gap_max, god_of_tide[15], kind[15] and is
    // empty (level 0) when the pantheon is not full.
    const auto o = wr::sky_tide_order(std::span<const worldgen::db::GodRow>(gs), std::span<const worldgen::db::RaceRow>(rs), seed,
                                      to_tuning(t));
    Order out;
    out.level = static_cast<int>(o.level);
    out.full = out.level > 0;
    if (!out.full) return out;
    out.skeletons = static_cast<I64>(o.skeletons);
    out.pick = static_cast<I64>(o.pick);
    out.gap_min = static_cast<int>(o.gap_min);
    out.gap_max = static_cast<int>(o.gap_max);
    for (std::size_t k = 0; k < 15U; ++k) {
        out.god[k + 1] = static_cast<I64>(o.god_of_tide[k]);
        out.kind[k + 1] = static_cast<int>(o.kind[k]);
    }
    return out;
}
inline std::vector<std::pair<std::string, I64>> engine_constants() {   // the SKY_* constants (run_limit: SKY_CAMP_RUN)
    return {{"days", static_cast<I64>(wr::SKY_DAYS)},       {"tides", static_cast<I64>(wr::SKY_TIDES)},
            {"tide_days", static_cast<I64>(wr::SKY_TIDE_DAYS)}, {"run_limit", static_cast<I64>(wr::SKY_CAMP_RUN)}};
}
inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;
}

// --- SkyIndex on a world file, loaded once per file state ----------------------------------------------------------------
struct Loaded {
    std::optional<wi::SkyIndex> index;
    std::string error;
};
inline Loaded load_index(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return {std::nullopt, opened.error().message};
    auto idx = wi::SkyIndex::load(opened.value());
    if (!idx.ok()) return {std::nullopt, idx.error().message};
    return {std::move(idx.value()), ""};
}
inline const Loaded& cached_index(const std::string& path) {
    struct Entry {
        std::string path;
        std::uintmax_t size = 0;
        std::filesystem::file_time_type time{};
        Loaded loaded;
    };
    static Entry entry;
    const auto size = std::filesystem::file_size(path);
    const auto time = std::filesystem::last_write_time(path);
    if (entry.path != path || entry.size != size || entry.time != time || (!entry.loaded.index && entry.loaded.error.empty())) {
        entry = Entry{path, size, time, load_index(path)};
    }
    return entry.loaded;
}
inline std::string index_problem(const std::string& path) { return load_index(path).error; }
inline Index index(const std::string& path) {
    const Loaded& l = cached_index(path);
    Index out;
    out.error = l.error;
    if (!l.index) return out;
    const wi::SkyIndex& x = *l.index;
    out.has_sky = x.has_sky();
    out.has_tides = x.has_tides();
    out.latitude = x.latitude_su();
    out.tilt = x.tilt_su();
    out.moon_period = x.moon_period();
    out.moon_new_day = x.moon_new_day();
    out.order_level = x.order_level();
    if (out.has_sky) {
        for (int dd = 1; dd <= 210; ++dd) {
            const wi::SkyDay& r = x.day(dd);
            out.days.push_back({r.day, r.tide, r.tide_day, r.season, r.sun, r.sun_dec, r.noon_alt, r.day_minutes, r.warmth,
                                r.midnight_ra, r.moon_age, r.moon_lit});
        }
    }
    for (int t = 1; t <= 15; ++t) out.god_of_tide[static_cast<std::size_t>(t)] = x.god_of_tide(t);
    for (const wi::SkyConstellation& c : x.constellations()) {
        out.tide_of_god.emplace_back(c.god, x.tide_of_god(c.god));
        out.names.emplace_back(c.god, c.name);
        out.per_god.emplace_back(static_cast<I64>(x.stars_of(c.god).size()), static_cast<I64>(x.lines_of(c.god).size()));
    }
    out.stars = static_cast<I64>(x.stars().size());
    out.field_stars = static_cast<I64>(x.stars_of(0).size());
    return out;
}
inline int day_of_year(I64 day_count) { return wi::SkyIndex::day_of_year(day_count); }
inline std::string season_word(int s) { return std::string(wi::sky_season_word(s)); }
inline std::string tide_text(const std::string& path, int tide, const std::string& god_name) {
    const Loaded& l = cached_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), "SkyIndex::load: " << l.error);
    return wi::sky_tide_text(*l.index, tide, god_name);
}
inline std::optional<std::vector<std::uint8_t>> engine_render_sky(const std::string& path, int tide) {
    const Loaded& l = cached_index(path);
    if (!l.index) return std::nullopt;
    try {
        wi::SkyPicture px = wi::render_sky(*l.index, tide);   // RGBA, 1024 x 1024 x 4, row-major from the top
        if (px.width != 1024 || px.height != 1024) return std::nullopt;
        return std::move(px.rgba);
    } catch (...) {
        return std::nullopt;
    }
}
inline std::string world_report(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto text = wi::build_report(opened.value());
    REQUIRE(text.ok());
    return text.value();
}

#undef P608D_SKY_FIELDS

}  // namespace p608dapi
