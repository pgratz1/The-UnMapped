// P6-05 10: LandMarkIndex.

#include "worldgen/inspect/land_mark_index.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "derive/marks_internal.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/marks.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

db::Result<LandMarkIndex> LandMarkIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                              const SiteIndex* sites) {
    try {
        db::Result<std::vector<db::LandMarkTableRow>> table = db::read_land_mark_rows(world);
        if (!table.ok()) {
            return table.error();
        }
        const std::vector<db::LandMarkTableRow>& rows = table.value();
        const std::vector<std::string> stages = world.stages();
        derive::MarkCheckWorld w;
        w.n = static_cast<std::int32_t>(world.map_size());
        w.marks_ran = std::find(stages.begin(), stages.end(), "marks") != stages.end();
        if (w.marks_ran) {
            const derive::MarksMetaResult meta =
                derive::marks_tuning_from_meta([&world](const std::string& key) { return world.meta(key); });
            if (meta.bad_key) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + *meta.bad_key + "' (stage marks)"};
            }
            w.tuning = meta.tuning;
        }
        std::vector<std::int64_t> region_layer;
        std::vector<db::RegionRow> regions;
        derive::MarksHistoryRows hrows;
        std::vector<derive::BattlefieldCell> fields;
        std::optional<derive::MarksInput> input;
        const bool recompute = w.marks_ran && history != nullptr && (sites != nullptr || !rows.empty());
        if (!rows.empty() || recompute) {
            db::Result<std::vector<std::int64_t>> rl = read_layer_values(world, "region");
            if (!rl.ok()) {
                return rl.error();
            }
            region_layer = std::move(rl).value();
            db::Result<std::vector<db::RegionRow>> rr = db::read_region_rows(world);
            if (!rr.ok()) {
                return rr.error();
            }
            regions = std::move(rr).value();
        }
        if (history != nullptr && (recompute || !rows.empty())) {
            if (sites == nullptr) {
                return db::Error{db::ErrorCode::corrupt_layer,
                                 "land_mark: the table has rows but no site index was given"};
            }
            hrows = derive::marks_history_rows(*history);
            input = derive::marks_input_of(*history, hrows, w.n);
            const derive::marks_detail::MarkKinds& k = derive::marks_detail::mark_kinds();
            for (const db::EventRow& e : hrows.events) {
                if (!k.is_battle(e.kind)) {
                    continue;
                }
                const SiteRow* s = sites->row(sites->battlefield_of(e.id));
                if (s != nullptr) {
                    fields.push_back(derive::BattlefieldCell{e.id, s->x, s->y});
                }
            }
            input->region_layer = region_layer;
            input->regions = regions;
            input->battlefields = fields;
        }
        if (const std::optional<std::string> bad =
                derive::land_mark_tables_problem(rows, w, input ? &*input : nullptr)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        std::vector<int> sources(rows.size(), 0);
        if (input && !rows.empty()) {
            const std::vector<derive::MarkIntent> marks = derive::derive_marks(*input, w.tuning);
            for (std::size_t i = 0; i < rows.size() && i < marks.size(); ++i) {
                sources[i] = marks[i].source;  // L5: the rows are exactly the intents, in order
            }
        }
        LandMarkIndex ix;
        ix.has_marks_ = w.marks_ran;
        ix.n_ = w.n;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const db::LandMarkTableRow& r = rows[i];
            ix.rows_.push_back(LandMarkRow{r.id, static_cast<int>(r.kind), r.region, r.x, r.y,
                                           static_cast<std::int32_t>(r.radius), r.year, r.event, r.strength,
                                           sources[i]});
        }
        if (!rows.empty()) {
            ix.region_layer_.reserve(region_layer.size());
            for (const std::int64_t v : region_layer) {
                ix.region_layer_.push_back(static_cast<std::uint16_t>(v));
            }
        }
        ix.build();
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the land marks"};
    }
}

LandMarkIndex LandMarkIndex::from_rows(std::vector<LandMarkRow> rows, std::vector<std::uint16_t> region_layer,
                                       std::int32_t n) {
    LandMarkIndex ix;
    std::stable_sort(rows.begin(), rows.end(), [](const LandMarkRow& a, const LandMarkRow& b) { return a.id < b.id; });
    ix.rows_ = std::move(rows);
    ix.region_layer_ = std::move(region_layer);
    ix.n_ = n;
    ix.has_marks_ = true;
    ix.build();
    return ix;
}

void LandMarkIndex::build() {
    by_top_.clear();
    by_event_.clear();
    by_region_.clear();
    max_radius_ = 0;
    for (const LandMarkRow& r : rows_) {
        by_event_.emplace_back(r.event, r.id);
        if (r.radius > 0) {
            by_top_.emplace_back(r.y - r.radius, r.id);
            max_radius_ = std::max<std::int64_t>(max_radius_, r.radius);
        } else {
            by_region_.emplace_back(r.region, r.id);
        }
    }
    std::stable_sort(by_top_.begin(), by_top_.end());
    std::stable_sort(by_event_.begin(), by_event_.end());
    std::stable_sort(by_region_.begin(), by_region_.end());
}

const LandMarkRow* LandMarkIndex::row(std::int64_t id) const noexcept {
    const auto it = std::lower_bound(rows_.begin(), rows_.end(), id,
                                     [](const LandMarkRow& r, std::int64_t key) { return r.id < key; });
    return it != rows_.end() && it->id == id ? &*it : nullptr;
}

std::vector<std::int64_t> LandMarkIndex::in_year(std::int64_t year) const {
    std::vector<std::int64_t> out;
    for (const LandMarkRow& r : rows_) {
        if (r.year <= year) {
            out.push_back(r.id);
        }
    }
    return out;
}

std::vector<std::int64_t> LandMarkIndex::at_cell(std::int32_t cell, std::int64_t year) const {
    std::vector<std::int64_t> out;
    if (n_ <= 0 || cell < 0 || static_cast<std::int64_t>(cell) >= std::int64_t{n_} * n_) {
        return out;
    }
    const std::int32_t x = cell % n_, y = cell / n_;
    // A point mark covering (x, y) has y - radius <= y and y - radius >= y - 2 radius >= y - 2 max.
    auto it = std::lower_bound(by_top_.begin(), by_top_.end(),
                               std::make_pair(std::int64_t{y} - 2 * max_radius_, std::int64_t{0}));
    for (; it != by_top_.end() && it->first <= y; ++it) {
        const LandMarkRow* r = row(it->second);
        if (r != nullptr && r->year <= year && mark_covers(*r, x, y, region_layer_, n_)) {
            out.push_back(r->id);
        }
    }
    const std::size_t at = static_cast<std::size_t>(cell);
    if (at < region_layer_.size()) {
        for (const std::int64_t id : of_region(region_layer_[at])) {
            const LandMarkRow* r = row(id);
            if (r != nullptr && r->year <= year) {
                out.push_back(id);
            }
        }
    }
    std::stable_sort(out.begin(), out.end());
    return out;
}

std::vector<std::int64_t> LandMarkIndex::of_event(std::int64_t event) const {
    std::vector<std::int64_t> out;
    for (auto it = std::lower_bound(by_event_.begin(), by_event_.end(), std::make_pair(event, std::int64_t{0}));
         it != by_event_.end() && it->first == event; ++it) {
        out.push_back(it->second);
    }
    return out;
}

std::vector<std::int64_t> LandMarkIndex::of_region(std::int64_t region) const {
    std::vector<std::int64_t> out;
    for (auto it = std::lower_bound(by_region_.begin(), by_region_.end(), std::make_pair(region, std::int64_t{0}));
         it != by_region_.end() && it->first == region; ++it) {
        out.push_back(it->second);
    }
    return out;
}

std::string_view land_mark_word(int kind) noexcept {
    return derive::mark_kind_word(kind);
}

std::string_view land_mark_source_word(int source) noexcept {
    return derive::mark_source_word(source);
}

bool mark_covers(const LandMarkRow& m, std::int32_t x, std::int32_t y, std::span<const std::uint16_t> region_layer,
                 std::int32_t n) {
    if (x < 0 || y < 0 || x >= n || y >= n) {
        return false;
    }
    if (m.radius > 0) {
        const std::int64_t dx = std::int64_t{x} - m.x, dy = std::int64_t{y} - m.y;
        return dx * dx + dy * dy <= std::int64_t{m.radius} * m.radius;
    }
    const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
    return at < region_layer.size() && region_layer[at] == m.region;
}

}  // namespace worldgen::inspect
