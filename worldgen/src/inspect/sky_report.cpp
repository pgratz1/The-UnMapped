// P6-08d 15: the section [sky] of the world report v17.

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>

#include "worldgen/db/schema.hpp"
#include "worldgen/inspect/sky_index.hpp"

namespace worldgen::inspect {

namespace {

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

std::string line(std::string_view key, const std::string& value) {
    return std::string(key) + " = " + value + "\n";
}

}  // namespace

std::string sky_section_text(const SkyIndex& ix) {
    const derive::SkyMeta& m = ix.meta();
    std::string out = "[sky]\n";
    out += line("pantheon_full", num(m.pantheon_full));
    out += line("order_level", num(m.order_level));
    out += line("order_skeletons", num(m.order_skeletons));
    std::string tides = "-", camps = "-", gaps = "-";
    if (ix.has_tides()) {
        tides.clear();
        camps.clear();
        for (const SkyTide& t : ix.tides()) {
            tides += (tides.empty() ? "" : "/") + num(t.god);
            camps += (camps.empty() ? "" : "/") + num(t.camp);
        }
        gaps = num(m.creator_gap_min) + "/" + num(m.creator_gap_max);
    }
    out += line("tides", tides);
    out += line("tide_camps", camps);
    out += line("creator_gaps", gaps);
    out += line("constellations", num(static_cast<std::int64_t>(ix.constellations().size())));
    std::array<std::int64_t, 4> roles{};
    for (const SkyStar& s : ix.stars()) {
        if (s.role >= 1 && s.role <= 4) {
            ++roles[static_cast<std::size_t>(s.role - 1)];
        }
    }
    out += line("stars", num(roles[0]) + "/" + num(roles[1]) + "/" + num(roles[2]) + "/" + num(roles[3]));
    out += line("lines", num(static_cast<std::int64_t>(ix.lines().size())));
    out += line("loose_dropped", num(m.loose_dropped));
    out += line("field_dropped", num(m.field_dropped));
    out += line("moon", num(ix.moon_period()) + "/" + num(m.moon_new_day));
    const std::span<const SkyDay> days = ix.days();
    if (!days.empty()) {
        const SkyDay* longest = &days[0];
        const SkyDay* shortest = &days[0];
        const SkyDay* warmest = &days[0];
        const SkyDay* coldest = &days[0];
        int alt_lo = days[0].noon_alt, alt_hi = days[0].noon_alt;
        for (const SkyDay& d : days) {
            longest = d.day_minutes > longest->day_minutes ? &d : longest;
            shortest = d.day_minutes < shortest->day_minutes ? &d : shortest;
            warmest = d.warmth > warmest->warmth ? &d : warmest;
            coldest = d.warmth < coldest->warmth ? &d : coldest;
            alt_lo = d.noon_alt < alt_lo ? d.noon_alt : alt_lo;
            alt_hi = d.noon_alt > alt_hi ? d.noon_alt : alt_hi;
        }
        // Lead ruling L-2: midsummer (day 52) and midwinter (day 157) are the named days by definition (design section
        // 7); the line names them when their day length is the year's maximum and minimum (it is in every table of 4,
        // where days 51 to 54 and 156 to 159 tie), else the first day with the extreme.
        if (days.size() >= 157U) {
            longest = days[51].day_minutes == longest->day_minutes ? &days[51] : longest;
            shortest = days[156].day_minutes == shortest->day_minutes ? &days[156] : shortest;
        }
        out += line("day_minutes", num(shortest->day_minutes) + "/" + num(longest->day_minutes));
        out += line("noon_alt_su", num(alt_lo) + "/" + num(alt_hi));
        out += line("longest_day", num(longest->day));
        out += line("shortest_day", num(shortest->day));
        out += line("warmest_day", num(warmest->day));
        out += line("coldest_day", num(coldest->day));
    }
    return out;
}

db::Result<std::string> sky_section(const db::WorldReader& world) {
    try {
        db::Result<SkyIndex> loaded = SkyIndex::load(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        return sky_section_text(loaded.value());
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the sky section"};
    }
}

}  // namespace worldgen::inspect
