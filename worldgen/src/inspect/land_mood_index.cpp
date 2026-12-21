// P6-08a 14.1: LandMoodIndex.

#include "worldgen/inspect/land_mood_index.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "inspect/derived_world.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/derive/moods.hpp"
#include "worldgen/history/timeline.hpp"

namespace worldgen::inspect {

namespace {

db::LandMoodTableRow to_table(const LandMoodRow& r) {
    db::LandMoodTableRow t;
    t.id = r.id;
    t.mood = r.mood;
    t.source = r.source;
    t.parent = r.parent;
    t.region = r.region;
    t.x = r.x;
    t.y = r.y;
    t.radius = r.radius;
    t.core = r.core;
    t.ground = r.ground;
    t.from_year = r.from_year;
    t.to_year = r.to_year;
    t.event = r.event;
    t.cause = r.cause;
    t.strength = r.strength;
    return t;
}

bool holds(const LandMoodRow& m, std::int64_t year) {
    return m.from_year <= year && (!m.to_year || year < *m.to_year);
}

}  // namespace

bool mood_covers(const LandMoodRow& m, std::int32_t x, std::int32_t y, std::span<const std::uint16_t> region_layer,
                 std::span<const std::uint8_t> biome_layer, std::span<const std::uint8_t> woodland, std::int32_t n) {
    return derive::land_mood_covers(to_table(m), x, y, region_layer, biome_layer, woodland, n);
}

bool mood_core_covers(const LandMoodRow& m, std::int32_t x, std::int32_t y) {
    return derive::land_mood_core_covers(to_table(m), x, y);
}

std::string_view mood_word(int mood) noexcept {
    return derive::mood_word_of(mood);
}

std::string_view mood_source_word(int source) noexcept {
    return derive::mood_source_word_of(source);
}

std::string_view mood_source_key(int source) noexcept {
    return derive::mood_source_key_of(source);
}

db::Result<LandMoodIndex> LandMoodIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                              const SiteIndex* /*sites*/, const LandMarkIndex* /*marks*/) {
    try {
        db::Result<std::vector<db::LandMoodTableRow>> table = db::read_land_mood_rows(world);
        if (!table.ok()) {
            return table.error();
        }
        const std::vector<db::LandMoodTableRow>& rows = table.value();
        const std::vector<std::string> stages = world.stages();
        const auto ran = [&stages](std::string_view s) { return std::find(stages.begin(), stages.end(), s) != stages.end(); };
        derive::MoodCheckWorld w;
        w.n = static_cast<std::int32_t>(world.map_size());
        w.moods_ran = ran("moods");
        w.history = ran("history");
        w.marks_ran = ran("marks");
        if (w.moods_ran) {
            w.meta = derive::moods_meta_from([&world](const std::string& key) { return world.meta(key); });
            if (w.meta.bad_key) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + *w.meta.bad_key + "' (stage moods)"};
            }
        }
        if (!rows.empty() && history == nullptr) {
            return db::Error{db::ErrorCode::corrupt_layer, "land_mood: the table has rows but no history was given"};
        }
        auto dw = std::make_unique<detail::DerivedWorld>();
        std::optional<derive::MoodsInput> input;
        const bool loaded = history != nullptr && (!rows.empty() || (w.moods_ran && w.history && w.marks_ran));
        if (loaded) {
            if (const std::optional<db::Error> e = detail::load_derived_world(world, *history, false, *dw)) {
                return *e;
            }
            input = detail::moods_input_of(*dw, *history);
        }
        w.regions = dw->regions;
        w.region_layer = dw->region;
        if (const std::optional<std::string> bad =
                derive::land_mood_tables_problem(rows, w, input ? &*input : nullptr)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        LandMoodIndex ix;
        ix.has_moods_ = w.moods_ran;
        ix.n_ = w.n;
        for (const db::LandMoodTableRow& r : rows) {
            ix.rows_.push_back(LandMoodRow{r.id, static_cast<int>(r.mood), static_cast<int>(r.source), r.parent,
                                           r.region, static_cast<std::int32_t>(r.x), static_cast<std::int32_t>(r.y),
                                           static_cast<std::int32_t>(r.radius), static_cast<std::int32_t>(r.core),
                                           static_cast<int>(r.ground), r.from_year, r.to_year, r.event, r.cause,
                                           r.strength});
        }
        if (loaded) {
            ix.region_layer_ = std::move(dw->region);
            ix.biome_layer_ = std::move(dw->biome);
            ix.woodland_ = std::move(dw->woodland);
        }
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the land moods"};
    } catch (const FatalError& e) {
        return db::Error{db::ErrorCode::corrupt_layer, std::string("land_mood: ") + e.what()};
    }
}

LandMoodIndex LandMoodIndex::from_rows(std::vector<LandMoodRow> rows, std::vector<std::uint16_t> region_layer,
                                       std::vector<std::uint8_t> biome_layer, std::vector<std::uint8_t> woodland,
                                       std::int32_t n) {
    LandMoodIndex ix;
    std::stable_sort(rows.begin(), rows.end(), [](const LandMoodRow& a, const LandMoodRow& b) { return a.id < b.id; });
    ix.has_moods_ = true;
    ix.n_ = n;
    ix.rows_ = std::move(rows);
    ix.region_layer_ = std::move(region_layer);
    ix.biome_layer_ = std::move(biome_layer);
    ix.woodland_ = std::move(woodland);
    return ix;
}

const LandMoodRow* LandMoodIndex::row(std::int64_t id) const noexcept {
    const auto it =
        std::lower_bound(rows_.begin(), rows_.end(), id, [](const LandMoodRow& r, std::int64_t v) { return r.id < v; });
    return it != rows_.end() && it->id == id ? &*it : nullptr;
}

bool LandMoodIndex::covers(const LandMoodRow& m, std::int32_t x, std::int32_t y) const {
    if (m.radius > 0) {
        const std::int64_t dx = std::int64_t{x} - m.x, dy = std::int64_t{y} - m.y;
        if (dx > m.radius || dx < -m.radius || dy > m.radius || dy < -m.radius) {
            return false;
        }
    }
    return mood_covers(m, x, y, region_layer_, biome_layer_, woodland_, n_);
}

std::vector<std::int64_t> LandMoodIndex::at_cell(std::int32_t x, std::int32_t y, std::int64_t year) const {
    std::vector<std::int64_t> out;
    for (const LandMoodRow& m : rows_) {
        if (holds(m, year) && covers(m, x, y)) {
            out.push_back(m.id);
        }
    }
    return out;
}

MoodAt LandMoodIndex::mood_at(std::int32_t x, std::int32_t y, std::int64_t year) const {
    MoodAt a;
    for (const LandMoodRow& m : rows_) {
        if (!holds(m, year) || !covers(m, x, y)) {
            continue;
        }
        a.corrupted = a.corrupted || m.mood == 1;
        a.enchanted = a.enchanted || m.mood == 2;
        a.hallowed = a.hallowed || m.mood == 3;
        a.core = a.core || mood_core_covers(m, x, y);
        if (a.focus == 0 && derive::is_focus_source(m.source)) {
            a.focus = m.id;
        }
    }
    return a;
}

std::vector<std::int64_t> LandMoodIndex::foci() const {
    std::vector<std::int64_t> out;
    for (const LandMoodRow& m : rows_) {
        if (derive::is_focus_source(m.source)) {
            out.push_back(m.id);
        }
    }
    return out;
}

std::vector<std::int64_t> LandMoodIndex::of_cause(int source, std::int64_t cause) const {
    std::vector<std::int64_t> out;
    for (const LandMoodRow& m : rows_) {
        if (m.source == source && m.cause == cause) {
            out.push_back(m.id);
        }
    }
    return out;
}

}  // namespace worldgen::inspect
