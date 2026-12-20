#pragma once

// P6-08a: lookups the stages moods and creatures and their reader checks
// share (private). Every lookup is a binary search over rows in key order;
// nothing depends on pointer values.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <string>
#include <limits>
#include <utility>
#include <variant>
#include <vector>

#include "derive/marks_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::derive::moods_detail {

inline std::string num(std::int64_t v) {
    return db::format_i64(v);
}

// One site of either table (history sites 1 to 10, derived sites 11 to 16)
// in one id order (history ids are below derived ids).
struct SiteView {
    std::int64_t id = 0, kind = 0, x = 0, y = 0, settlement = 0, origin_year = 0, origin_event = 0;
    std::optional<std::int64_t> ended_year;
    std::int64_t ending_event = 0, ending = 0;
    bool derived = false;
};

// Both tables merged, ascending id.
inline std::vector<SiteView> site_views(std::span<const db::SiteRow> sites, std::span<const db::DerivedSiteRow> derived) {
    std::vector<SiteView> out;
    out.reserve(sites.size() + derived.size());
    for (const db::SiteRow& s : sites) {
        out.push_back(SiteView{s.id, s.kind, s.x, s.y, s.settlement, s.origin_year, s.origin_event, s.ended_year,
                               s.ending_event, s.ending, false});
    }
    for (const db::DerivedSiteRow& d : derived) {
        out.push_back(SiteView{d.id, d.kind, d.x, d.y, d.settlement, d.origin_year, d.origin_event, std::nullopt, 0,
                               0, true});
    }
    std::stable_sort(out.begin(), out.end(), [](const SiteView& a, const SiteView& b) { return a.id < b.id; });
    return out;
}

inline const SiteView* site_view(std::span<const SiteView> sites, std::int64_t id) {
    return marks_detail::by_id(sites, id);
}

// The civilizations whose race row has the key `faerie`, ascending.
inline std::vector<std::int64_t> faerie_civs(std::span<const db::RaceRow> races,
                                             std::span<const db::CivilizationRow> civs) {
    std::vector<std::int64_t> fae_races;
    for (const db::RaceRow& r : races) {
        if (r.key == "faerie") {
            fae_races.push_back(r.id);
        }
    }
    std::vector<std::int64_t> out;
    for (const db::CivilizationRow& c : civs) {
        if (std::find(fae_races.begin(), fae_races.end(), c.race) != fae_races.end()) {
            out.push_back(c.id);
        }
    }
    std::stable_sort(out.begin(), out.end());
    return out;
}

inline bool contains(std::span<const std::int64_t> sorted, std::int64_t v) {
    return std::binary_search(sorted.begin(), sorted.end(), v);
}

// The open holding (to_year NULL) of an artifact, else its last holding;
// null when it has none. holdings ascend by (artifact, seq).
inline const db::ArtifactHoldingRow* artifact_holding(std::span<const db::ArtifactHoldingRow> holdings,
                                                      std::int64_t artifact) {
    const auto lo = std::lower_bound(holdings.begin(), holdings.end(), artifact,
                                     [](const db::ArtifactHoldingRow& h, std::int64_t a) { return h.artifact < a; });
    const db::ArtifactHoldingRow* last = nullptr;
    for (auto it = lo; it != holdings.end() && it->artifact == artifact; ++it) {
        if (!it->to_year) {
            return &*it;
        }
        last = &*it;
    }
    return last;
}

// The dungeon row of a site; dungeons ascend by site.
inline const db::DungeonTableRow* dungeon_of(std::span<const db::DungeonTableRow> dungeons, std::int64_t site) {
    const auto it = std::lower_bound(dungeons.begin(), dungeons.end(), site,
                                     [](const db::DungeonTableRow& d, std::int64_t s) { return d.site < s; });
    return it != dungeons.end() && it->site == site ? &*it : nullptr;
}

}  // namespace worldgen::derive::moods_detail

namespace worldgen::derive::moods_detail {

// The cells of a layer as T, whatever its element type (the values of the
// layers read fit T); FatalError "<who>: ..." when a value does not.
template <class T>
std::vector<T> layer_as(const db::LayerGrid& g, std::string_view name, std::string_view who) {
    std::vector<T> out;
    std::visit(
        [&](const auto& v) {
            out.reserve(v.size());
            for (const auto x : v) {
                const auto wide = static_cast<std::int64_t>(x);
                if (wide < static_cast<std::int64_t>(std::numeric_limits<T>::min()) ||
                    wide > static_cast<std::int64_t>(std::numeric_limits<T>::max())) {
                    throw FatalError(std::string(who) + ": input precondition: layer " + std::string(name) +
                                     " has a value out of range");
                }
                out.push_back(static_cast<T>(wide));
            }
        },
        g.values);
    return out;
}

}  // namespace worldgen::derive::moods_detail
