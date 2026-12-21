// P6-08a 15.1: the reader checks LD0 to LD7 of table land_mood.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "derive/marks_internal.hpp"
#include "derive/moods_internal.hpp"
#include "worldgen/derive/moods.hpp"

namespace worldgen::derive {

namespace {

using moods_detail::num;

std::string md(const db::LandMoodTableRow& r) {
    return "md" + num(r.id);
}

bool bad_values(const db::LandMoodTableRow& r, const MoodCheckWorld& w) {
    if (r.source < 1 || r.source > MOOD_SOURCE_COUNT || r.mood != mood_of_source(r.source)) {
        return true;
    }
    if (r.radius < 0 || r.radius > MOOD_RADIUS_MAX || r.core < 0 || r.core > r.radius) {
        return true;
    }
    if (r.core > 0 && r.source != MOOD_SRC_BLIGHT) {
        return true;
    }
    if (r.ground != 0 && !(r.ground == 1 && r.source == MOOD_SRC_FAE_WOOD)) {
        return true;
    }
    if (marks_detail::by_id(w.regions, r.region) == nullptr) {
        return true;
    }
    if (r.x < 0 || r.y < 0 || r.x >= w.n || r.y >= w.n) {
        return true;
    }
    if (r.to_year && *r.to_year <= r.from_year) {
        return true;
    }
    return r.strength < 0;
}

bool bad_parent(std::span<const db::LandMoodTableRow> rows, const db::LandMoodTableRow& r) {
    if (!is_focus_source(r.source)) {
        return r.parent != 0;
    }
    if (r.parent < 1 || r.parent >= r.id) {
        return true;
    }
    const db::LandMoodTableRow& p = rows[static_cast<std::size_t>(r.parent - 1)];
    return p.source != MOOD_SRC_FAE_WOOD || p.region != r.region;
}

bool bad_place(const db::LandMoodTableRow& r, const MoodCheckWorld& w) {
    if (r.radius == 0) {
        const db::RegionRow* g = marks_detail::by_id(w.regions, r.region);
        return g == nullptr || g->seed_x != r.x || g->seed_y != r.y;
    }
    const std::size_t c = static_cast<std::size_t>(r.y) * static_cast<std::size_t>(w.n) + static_cast<std::size_t>(r.x);
    return c >= w.region_layer.size() || std::int64_t{w.region_layer[c]} != r.region;
}

}  // namespace

std::optional<std::string> land_mood_tables_problem(std::span<const db::LandMoodTableRow> rows,
                                                    const MoodCheckWorld& w, const MoodsInput* input) {
    const std::string P = "land_mood: ";
    // LD0
    if (!rows.empty() && (!w.moods_ran || !w.history || !w.marks_ran)) {
        return P + "rows in a world without moods";
    }
    // LD1
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].id != static_cast<std::int64_t>(i) + 1) {
            return P + md(rows[i]) + " is out of place";
        }
    }
    // LD2 to LD4
    for (const db::LandMoodTableRow& r : rows) {
        if (bad_values(r, w)) {
            return P + md(r) + " has a bad value";
        }
    }
    for (const db::LandMoodTableRow& r : rows) {
        if (bad_parent(rows, r)) {
            return P + md(r) + " has a bad parent";
        }
    }
    for (const db::LandMoodTableRow& r : rows) {
        if (bad_place(r, w)) {
            return P + md(r) + " has a bad place";
        }
    }
    if (!w.moods_ran || input == nullptr) {
        return std::nullopt;
    }
    // LD5
    const MoodsOutput out = derive_moods(*input, w.meta.tuning);
    // Counts per (source, cause) first, so a missing or extra row names its cause.
    std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::int64_t>> want, have;
    const auto count = [](std::span<const db::LandMoodTableRow> rs,
                          std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::int64_t>>& into) {
        std::vector<std::pair<std::int64_t, std::int64_t>> keys;
        for (const db::LandMoodTableRow& r : rs) {
            keys.emplace_back(r.source, r.cause);
        }
        std::stable_sort(keys.begin(), keys.end());
        for (const auto& k : keys) {
            if (!into.empty() && into.back().first == k) {
                ++into.back().second;
            } else {
                into.push_back({k, 1});
            }
        }
    };
    count(out.rows, want);
    count(rows, have);
    std::size_t a = 0, b = 0;
    while (a < want.size() || b < have.size()) {
        if (b >= have.size() || (a < want.size() && want[a].first < have[b].first)) {
            return P + std::string(mood_source_word_of(want[a].first.first)) + " " + num(want[a].first.second) +
                   " has 0 moods";
        }
        if (a >= want.size() || have[b].first < want[a].first) {
            return P + std::string(mood_source_word_of(have[b].first.first)) + " " + num(have[b].first.second) +
                   " has " + num(have[b].second) + " moods";
        }
        if (want[a].second != have[b].second) {
            return P + std::string(mood_source_word_of(have[b].first.first)) + " " + num(have[b].first.second) +
                   " has " + num(have[b].second) + " moods";
        }
        ++a;
        ++b;
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const db::LandMoodTableRow& g = out.rows[i];
        const db::LandMoodTableRow& r = rows[i];
        if (g.source != r.source || g.cause != r.cause) {
            return P + "rows out of order at " + md(r);
        }
        if (!(g == r)) {
            return P + md(r) + " has bad values";
        }
    }
    // LD6
    if (w.meta.foci_short != out.foci_short) {
        return P + "meta: moods.foci_short is " + num(w.meta.foci_short) + " and does not fit the moods";
    }
    const std::pair<std::string_view, std::pair<std::int64_t, std::int64_t>> counters[5] = {
        {MOODS_META_BLESS_UNPLACED, {w.meta.bless_unplaced, out.bless_unplaced}},
        {MOODS_META_CURSE_UNPLACED, {w.meta.curse_unplaced, out.curse_unplaced}},
        {MOODS_META_COURT_UNPLACED, {w.meta.court_unplaced, out.court_unplaced}},
        {MOODS_META_FLOOR_ADDED, {w.meta.corrupt_floor_added, out.corrupt_floor_added}},
        {MOODS_META_FLOOR_SHORT, {w.meta.corrupt_floor_short, out.corrupt_floor_short}}};
    for (const auto& [key, v] : counters) {
        if (v.first != v.second) {
            return P + "meta: " + std::string(key) + " is " + num(v.first) + " and does not fit the moods";
        }
    }
    // LD7 [r2]: at least corrupt_floor corrupted rows hold at E, unless the floor was short.
    std::int64_t corrupted = 0;
    for (const db::LandMoodTableRow& r : rows) {
        corrupted += r.mood == MOOD_CORRUPTED && land_mood_holds(r, input->end_year) ? 1 : 0;
    }
    if (corrupted < w.meta.tuning.corrupt_floor && w.meta.corrupt_floor_short == 0) {
        return P + "fewer than " + num(w.meta.tuning.corrupt_floor) + " corrupted moods";
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
