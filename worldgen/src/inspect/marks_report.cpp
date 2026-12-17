// P6-05 13: the section [land_marks] of the world report v6.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "derive/marks_internal.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/marks.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/land_mark_index.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

namespace {

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

std::int64_t permille(std::int64_t a, std::int64_t b) {
    return b == 0 ? 0 : a * 1000 / b;
}

// The cap of a point mark's radius group (13 at_max_permille); 0 for the
// sources with a fixed radius (M11, M15), which never count as at the cap.
std::int64_t group_max(int source, const derive::MarksTuning& t) {
    switch (source) {
        case derive::SOURCE_M1: return t.battle_max;
        case derive::SOURCE_M2: return t.plague_max;
        case derive::SOURCE_M3: return t.famine_max;
        case derive::SOURCE_M4: return t.sack_max;
        case derive::SOURCE_M5: return t.ruin_max;
        case derive::SOURCE_M6: return t.raid_max;  // P6-06a 3.1
        case derive::SOURCE_M7: return t.ravage_max;
        case derive::SOURCE_M9:
        case derive::SOURCE_M10: return t.refuge_max;
        case derive::SOURCE_M13: return t.dark_max;
        case derive::SOURCE_M14: return t.horror_max;
        default: return 0;
    }
}

}  // namespace

db::Result<std::string> land_marks_section(const db::WorldReader& world) {
    try {
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        const history::LoadedHistory& h = loaded.value();
        db::Result<SiteIndex> sites = SiteIndex::load(world, &h);
        if (!sites.ok()) {
            return sites.error();
        }
        db::Result<LandMarkIndex> index = LandMarkIndex::load(world, &h, &sites.value());
        if (!index.ok()) {
            return index.error();
        }
        const LandMarkIndex& ix = index.value();
        const std::int32_t n = static_cast<std::int32_t>(world.map_size());
        const derive::MarksMetaResult meta =
            derive::marks_tuning_from_meta([&world](const std::string& key) { return world.meta(key); });
        const derive::MarksTuning& t = meta.tuning;

        std::array<std::int64_t, 9> by_kind{};
        std::array<std::int64_t, 16> by_source{};
        std::int64_t region_marks = 0, region6 = 0, region8 = 0, radius_max = 0, at_max = 0, points = 0;
        std::vector<std::int64_t> radii;
        for (const LandMarkRow& r : ix.rows()) {
            if (r.kind >= 1 && r.kind <= 8) ++by_kind[static_cast<std::size_t>(r.kind)];
            if (r.source >= 1 && r.source <= 15) ++by_source[static_cast<std::size_t>(r.source)];
            radius_max = std::max<std::int64_t>(radius_max, r.radius);
            if (r.radius == 0) {
                ++region_marks;
                region6 += r.kind == 6 ? 1 : 0;
                region8 += r.kind == 8 ? 1 : 0;
            } else {
                ++points;
                radii.push_back(r.radius);
                const std::int64_t cap = group_max(r.source, t);
                at_max += cap > 0 && r.radius == cap ? 1 : 0;
            }
        }
        std::stable_sort(radii.begin(), radii.end());
        const std::int64_t p50 = radii.empty() ? 0
                                               : radii[static_cast<std::size_t>(
                                                     (static_cast<std::int64_t>(radii.size()) - 1) * 50 / 100)];

        // Marked causes (13).
        const derive::MarksHistoryRows hrows = derive::marks_history_rows(h);
        derive::MarksInput in = derive::marks_input_of(h, hrows, n);
        const derive::marks_detail::MarkFacts facts(in);
        const derive::marks_detail::MarkKinds& k = derive::marks_detail::mark_kinds();
        std::set<std::pair<std::int64_t, std::int64_t>> marked;  // (event, kind)
        for (const LandMarkRow& r : ix.rows()) {
            marked.emplace(r.event, r.kind);
        }
        std::int64_t battles = 0, battles_marked = 0, blights = 0, blights_marked = 0, refuges = 0,
                     refuges_marked = 0;
        std::set<std::int64_t> plague_towns, plague_towns_marked;
        for (const db::EventRow& e : hrows.events) {
            if (k.is_battle(e.kind)) {
                ++battles;
                battles_marked += marked.count({e.id, derive::MARK_BATTLEFIELD}) != 0 ? 1 : 0;
            } else if (k.is_plague(e.kind) && facts.value(e, "dead") > 0) {
                const std::int64_t s = facts.settlement_of(e);
                plague_towns.insert(s);
                if (marked.count({e.id, derive::MARK_PLAGUE}) != 0) {
                    plague_towns_marked.insert(s);
                }
            } else if (e.kind == k.blight) {
                ++blights;
                blights_marked += marked.count({e.id, derive::MARK_CORRUPTED}) != 0 ? 1 : 0;
            } else if (e.kind == k.refuge_hidden) {
                ++refuges;
                refuges_marked += marked.count({e.id, derive::MARK_REFUGE}) != 0 ? 1 : 0;
            }
        }
        std::set<std::int64_t> sanctums_marked;
        for (const LandMarkRow& r : ix.rows()) {
            if (r.source == derive::SOURCE_M10 || r.source == derive::SOURCE_M13) {
                for (const db::SiteRow& s : h.tables.sites) {
                    if (s.kind == 7 && s.origin_event == r.event && s.x == r.x && s.y == r.y) {
                        sanctums_marked.insert(s.id);
                    }
                }
            }
        }
        for (const db::SiteRow& s : h.tables.sites) {
            if (s.kind == 7) {
                ++refuges;
                refuges_marked += sanctums_marked.count(s.id) != 0 ? 1 : 0;
            }
        }

        // covered_land_permille: land cells (region layer > 0: water != 3,
        // P1-06) covered by any mark at E.
        std::int64_t land = 0, covered = 0;
        if (!ix.rows().empty()) {
            const std::span<const std::uint16_t> layer = ix.region_layer();
            std::vector<std::uint8_t> cover(layer.size(), 0);
            std::vector<std::int64_t> regions;
            for (const LandMarkRow& r : ix.rows()) {
                if (r.radius == 0) {
                    regions.push_back(r.region);
                    continue;
                }
                for (std::int64_t y = std::max<std::int64_t>(0, r.y - r.radius);
                     y <= std::min<std::int64_t>(n - 1, r.y + r.radius); ++y) {
                    for (std::int64_t x = std::max<std::int64_t>(0, r.x - r.radius);
                         x <= std::min<std::int64_t>(n - 1, r.x + r.radius); ++x) {
                        if (mark_covers(r, static_cast<std::int32_t>(x), static_cast<std::int32_t>(y), layer, n)) {
                            cover[static_cast<std::size_t>(y * n + x)] = 1;
                        }
                    }
                }
            }
            std::stable_sort(regions.begin(), regions.end());
            for (std::size_t c = 0; c < layer.size(); ++c) {
                if (layer[c] == 0) {
                    continue;
                }
                ++land;
                covered += cover[c] != 0 || std::binary_search(regions.begin(), regions.end(), layer[c]) ? 1 : 0;
            }
        } else {
            db::Result<std::vector<std::int64_t>> rl = read_layer_values(world, "region");
            if (!rl.ok()) {
                return rl.error();
            }
            for (const std::int64_t v : rl.value()) {
                land += v != 0 ? 1 : 0;
            }
        }

        const auto slash = [](auto first, auto last) {
            std::string s;
            for (auto it = first; it != last; ++it) {
                s += (s.empty() ? "" : "/") + num(*it);
            }
            return s;
        };
        std::string out = "[land_marks]\n";
        const auto line = [&out](std::string_view key, const std::string& value) {
            out += std::string(key) + " = " + value + "\n";
        };
        line("marks", num(static_cast<std::int64_t>(ix.rows().size())));
        line("by_kind", slash(by_kind.begin() + 1, by_kind.end()));
        line("region_marks", num(region_marks) + "/" + num(region6) + "/" + num(region8));
        line("by_source", slash(by_source.begin() + 1, by_source.end()));
        line("radius_p50", num(p50));
        line("radius_max", num(radius_max));
        line("at_max_permille", num(permille(at_max, points)));
        line("battles_marked", num(battles_marked) + "/" + num(battles));
        line("plague_villages_marked", num(static_cast<std::int64_t>(plague_towns_marked.size())) + "/" +
                                           num(static_cast<std::int64_t>(plague_towns.size())));
        line("blights_marked", num(blights_marked) + "/" + num(blights));
        line("refuges_marked", num(refuges_marked) + "/" + num(refuges));
        line("covered_land_permille", num(permille(covered, land)));
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the section [land_marks]"};
    }
}

}  // namespace worldgen::inspect
