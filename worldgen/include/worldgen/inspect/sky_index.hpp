#pragma once

// P6-08d 12: SkyIndex, the one library reader of the sky tables of a world
// (sky_day, sky_tide, sky_constellation, sky_star, sky_line). Every consumer
// (the world report, render, the viewer, the 3D track, later lore and hooks)
// loads it through SkyIndex::load, so every consumer gives the same first
// error. Also the section [sky] of the world report v17 (15) and the star
// chart of `render --sky` (16).

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/derive/sky.hpp"

namespace worldgen::inspect {

struct SkyDay {
    int day = 0, tide = 0, tide_day = 0, season = 0, sun = 0, sun_dec = 0, noon_alt = 0, day_minutes = 0,
        warmth = 0, midnight_ra = 0, moon_age = 0, moon_lit = 0;
    friend bool operator==(const SkyDay&, const SkyDay&) = default;
};
struct SkyTide {
    int tide = 0;
    std::int64_t god = 0;
    int first_day = 0, camp = 0, kind = 0;
    friend bool operator==(const SkyTide&, const SkyTide&) = default;
};
struct SkyConstellation {
    std::int64_t god = 0;
    int tide = 0;
    std::string asterism, name;
    int ra = 0, dec = 0, rotation = 0, scale = 0, stars = 0, lines = 0;
    friend bool operator==(const SkyConstellation&, const SkyConstellation&) = default;
};
struct SkyStar {
    std::int64_t id = 0, god = 0;
    int role = 0, seq = 0, gx = 0, gy = 0, ra = 0, dec = 0, mag = 0, colour = 0;
    friend bool operator==(const SkyStar&, const SkyStar&) = default;
};
struct SkyLine {
    std::int64_t a = 0, b = 0, god = 0;
    friend bool operator==(const SkyLine&, const SkyLine&) = default;
};

class SkyIndex {
public:
    // Reads the five tables, the god and race rows and the meta keys of 11.3
    // (meta_value_invalid for a missing or invalid key, or a tuning that fails
    // sky_ranges, in a world that ran sky); runs sky_tables_problem and
    // returns its first error (corrupt_layer).
    [[nodiscard]] static db::Result<SkyIndex> load(const db::WorldReader& world);

    [[nodiscard]] bool has_sky() const noexcept { return !days_.empty(); }       // sky ran: 210 day rows
    [[nodiscard]] bool has_tides() const noexcept { return !tides_.empty(); }    // a full pantheon
    // ((day_count - 1) mod 210) + 1, any integer.
    [[nodiscard]] static int day_of_year(std::int64_t day_count) noexcept;
    // d 1..210; FatalError otherwise (or without the sky).
    [[nodiscard]] const SkyDay& day(int d) const;
    // (d - 1) div 14 + 1 for d 1..210; FatalError otherwise.
    [[nodiscard]] int tide_of_day(int d) const;
    // 0 without tides or for a tide outside 1..15.
    [[nodiscard]] std::int64_t god_of_tide(int tide) const noexcept;
    // 0 when none.
    [[nodiscard]] int tide_of_god(std::int64_t god) const noexcept;
    [[nodiscard]] const SkyConstellation* constellation(std::int64_t god) const noexcept;
    [[nodiscard]] const std::vector<SkyConstellation>& constellations() const noexcept { return constellations_; }
    [[nodiscard]] std::span<const SkyStar> stars() const noexcept { return stars_; }        // ascending id
    [[nodiscard]] std::span<const SkyStar> stars_of(std::int64_t god) const noexcept;       // god 0: field stars
    [[nodiscard]] std::span<const SkyLine> lines_of(std::int64_t god) const noexcept;
    [[nodiscard]] int latitude_su() const noexcept { return static_cast<int>(tuning_.latitude_su); }
    [[nodiscard]] int tilt_su() const noexcept { return static_cast<int>(tuning_.tilt_su); }
    [[nodiscard]] int moon_period() const noexcept { return static_cast<int>(tuning_.moon_period); }
    [[nodiscard]] int moon_new_day() const noexcept { return static_cast<int>(meta_.moon_new_day); }
    [[nodiscard]] int order_level() const noexcept { return static_cast<int>(meta_.order_level); }

    // Beyond spec 12 (for the report): every row and the remaining meta keys.
    [[nodiscard]] std::span<const SkyDay> days() const noexcept { return days_; }
    [[nodiscard]] std::span<const SkyTide> tides() const noexcept { return tides_; }
    [[nodiscard]] std::span<const SkyLine> lines() const noexcept { return lines_; }
    [[nodiscard]] const derive::SkyMeta& meta() const noexcept { return meta_; }

private:
    std::vector<SkyDay> days_;
    std::vector<SkyTide> tides_;
    std::vector<SkyConstellation> constellations_;
    std::vector<SkyStar> stars_;
    std::vector<SkyLine> lines_;
    derive::SkyTuning tuning_;
    derive::SkyMeta meta_;
};

// "spring", "summer", "autumn", "winter" for 1 to 4; "" otherwise.
[[nodiscard]] std::string_view sky_season_word(int season) noexcept;
// "tide 8, days 99 to 112: <god name>, under the Sheaf"; "" when the index
// has no such tide.
[[nodiscard]] std::string sky_tide_text(const SkyIndex& index, int tide, std::string_view god_name);

// 15: the section [sky] of a world whose meta.stages holds sky, with its
// header line and a line feed after every line; the tables are read through
// SkyIndex::load, whose first error is returned.
[[nodiscard]] db::Result<std::string> sky_section(const db::WorldReader& world);
// 15: the same text from a loaded index.
[[nodiscard]] std::string sky_section_text(const SkyIndex& index);

// 16: the star chart of tide t (1 to 15) at the midnight in its middle, 1024
// x 1024 RGBA, row-major from the top. FatalError without tides or for t
// outside 1..15.
inline constexpr std::int32_t SKY_CHART_SIZE = 1024;
struct SkyPicture {
    std::int32_t width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};
[[nodiscard]] SkyPicture render_sky(const SkyIndex& index, int tide);

}  // namespace worldgen::inspect
