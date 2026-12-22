// P6-08d 12: SkyIndex.

#include "worldgen/inspect/sky_index.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sky.hpp"

namespace worldgen::inspect {

namespace {

int i32(std::int64_t v) noexcept {
    return static_cast<int>(v);
}

template <class Row>
std::optional<db::Error> take(db::Result<std::vector<Row>> r, std::vector<Row>& out) {
    if (!r.ok()) {
        return r.error();
    }
    out = std::move(r).value();
    return std::nullopt;
}

}  // namespace

db::Result<SkyIndex> SkyIndex::load(const db::WorldReader& world) {
    try {
        std::vector<db::SkyDayRow> days;
        std::vector<db::SkyTideRow> tides;
        std::vector<db::SkyConstellationRow> constellations;
        std::vector<db::SkyStarRow> stars;
        std::vector<db::SkyLineRow> lines;
        std::vector<db::GodRow> gods;
        std::vector<db::RaceRow> races;
        if (auto e = take(db::read_sky_day_rows(world), days)) return *e;
        if (auto e = take(db::read_sky_tide_rows(world), tides)) return *e;
        if (auto e = take(db::read_sky_constellation_rows(world), constellations)) return *e;
        if (auto e = take(db::read_sky_star_rows(world), stars)) return *e;
        if (auto e = take(db::read_sky_line_rows(world), lines)) return *e;
        const std::vector<std::string> stages = world.stages();
        derive::SkyCheckWorld w;
        w.seed = world.seed();
        w.sky_ran = std::find(stages.begin(), stages.end(), "sky") != stages.end();
        if (w.sky_ran) {
            if (auto e = take(db::read_god_rows(world), gods)) return *e;
            if (auto e = take(db::read_race_rows(world), races)) return *e;
            w.meta = derive::sky_tuning_from_meta([&world](const std::string& key) { return world.meta(key); });
            if (w.meta.bad_key) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + *w.meta.bad_key + "' (stage sky)"};
            }
            if (const std::optional<std::string> bad = derive::sky_ranges_problem(w.meta.tuning)) {
                return db::Error{db::ErrorCode::meta_value_invalid, "world file's sky tuning fails sky_ranges: " + *bad};
            }
        }
        w.gods = gods;
        w.races = races;
        derive::SkyTables tb{days, tides, constellations, stars, lines};
        if (const std::optional<std::string> bad = derive::sky_tables_problem(tb, w)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        SkyIndex ix;
        if (!w.sky_ran) {
            return ix;
        }
        ix.tuning_ = w.meta.tuning;
        ix.meta_ = w.meta;
        for (const db::SkyDayRow& r : days) {
            ix.days_.push_back(SkyDay{i32(r.day), i32(r.tide), i32(r.tide_day), i32(r.season), i32(r.sun),
                                      i32(r.sun_dec), i32(r.noon_alt), i32(r.day_minutes), i32(r.warmth),
                                      i32(r.midnight_ra), i32(r.moon_age), i32(r.moon_lit)});
        }
        for (const db::SkyTideRow& r : tides) {
            ix.tides_.push_back(SkyTide{i32(r.tide), r.god, i32(r.first_day), i32(r.camp), i32(r.kind)});
        }
        for (const db::SkyConstellationRow& r : constellations) {
            ix.constellations_.push_back(SkyConstellation{r.god, i32(r.tide), r.asterism, r.name, i32(r.ra),
                                                          i32(r.dec), i32(r.rotation), i32(r.scale), i32(r.stars),
                                                          i32(r.lines)});
        }
        for (const db::SkyStarRow& r : stars) {
            ix.stars_.push_back(SkyStar{r.id, r.god, i32(r.role), i32(r.seq), i32(r.gx), i32(r.gy), i32(r.ra),
                                        i32(r.dec), i32(r.mag), i32(r.colour)});
        }
        for (const db::SkyLineRow& r : lines) {
            ix.lines_.push_back(SkyLine{r.a, r.b, r.god});
        }
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the sky"};
    } catch (const FatalError& e) {
        return db::Error{db::ErrorCode::corrupt_layer, std::string("sky: ") + e.what()};
    }
}

int SkyIndex::day_of_year(std::int64_t day_count) noexcept {
    return static_cast<int>(derive::sky_mod(day_count - 1, derive::SKY_DAYS) + 1);
}

const SkyDay& SkyIndex::day(int d) const {
    if (d < 1 || d > static_cast<int>(days_.size())) {
        fatal("SkyIndex::day: day outside 1..210 or no sky");
    }
    return days_[static_cast<std::size_t>(d - 1)];
}

int SkyIndex::tide_of_day(int d) const {
    if (d < 1 || d > derive::SKY_DAYS) {
        fatal("SkyIndex::tide_of_day: day outside 1..210");
    }
    return static_cast<int>(derive::sky_div(d - 1, derive::SKY_TIDE_DAYS) + 1);
}

std::int64_t SkyIndex::god_of_tide(int tide) const noexcept {
    return tide >= 1 && tide <= static_cast<int>(tides_.size()) ? tides_[static_cast<std::size_t>(tide - 1)].god : 0;
}

int SkyIndex::tide_of_god(std::int64_t god) const noexcept {
    for (const SkyTide& t : tides_) {
        if (t.god == god) {
            return t.tide;
        }
    }
    return 0;
}

const SkyConstellation* SkyIndex::constellation(std::int64_t god) const noexcept {
    for (const SkyConstellation& c : constellations_) {
        if (c.god == god) {
            return &c;
        }
    }
    return nullptr;
}

std::span<const SkyStar> SkyIndex::stars_of(std::int64_t god) const noexcept {
    std::size_t first = stars_.size(), last = 0;
    for (std::size_t i = 0; i < stars_.size(); ++i) {
        if (stars_[i].god == god) {
            first = std::min(first, i);
            last = i + 1;
        }
    }
    if (first >= last) {
        return {};
    }
    return std::span<const SkyStar>(stars_).subspan(first, last - first);
}

std::span<const SkyLine> SkyIndex::lines_of(std::int64_t god) const noexcept {
    std::size_t first = lines_.size(), last = 0;
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].god == god) {
            first = std::min(first, i);
            last = i + 1;
        }
    }
    if (first >= last) {
        return {};
    }
    return std::span<const SkyLine>(lines_).subspan(first, last - first);
}

std::string_view sky_season_word(int season) noexcept {
    switch (season) {
        case 1: return "spring";
        case 2: return "summer";
        case 3: return "autumn";
        case 4: return "winter";
        default: return "";
    }
}

std::string sky_tide_text(const SkyIndex& index, int tide, std::string_view god_name) {
    const std::int64_t god = index.god_of_tide(tide);
    const SkyConstellation* c = god != 0 ? index.constellation(god) : nullptr;
    if (c == nullptr) {
        return {};
    }
    const std::int64_t first = derive::SKY_TIDE_DAYS * (tide - 1) + 1;
    return "tide " + db::format_i64(tide) + ", days " + db::format_i64(first) + " to " +
           db::format_i64(first + derive::SKY_TIDE_DAYS - 1) + ": " + std::string(god_name) + ", under " + c->name;
}

}  // namespace worldgen::inspect
