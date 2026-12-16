// P6-04 15: the section [derived_sites] of the world report v5.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <new>
#include <optional>
#include <string>
#include <vector>

#include "derive/sites_internal.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/timeline.hpp"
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

// beside(c, Y) of 6.3 over the stored roads.
bool beside(const RoadIndex& roads, std::int64_t x, std::int64_t y, std::int64_t year) {
    const std::int64_t n = roads.map_size();
    for (std::int64_t ny = y - 1; ny <= y + 1; ++ny) {
        for (std::int64_t nx = x - 1; nx <= x + 1; ++nx) {
            if (nx < 0 || ny < 0 || nx >= n || ny >= n) {
                continue;
            }
            for (const std::int64_t id : roads.at_cell(static_cast<std::int32_t>(ny * n + nx))) {
                const RoadRow* r = roads.row(id);
                if (r != nullptr && (r->kind == 1 || r->kind == 2) && r->built_year <= year &&
                    (!r->ended_year || year < *r->ended_year)) {
                    return true;
                }
            }
        }
    }
    return false;
}

}  // namespace

db::Result<std::string> derived_sites_section(const db::WorldReader& world) {
    try {
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        const history::LoadedHistory& h = loaded.value();
        db::Result<RoadIndex> roads = RoadIndex::load(world, &h);
        if (!roads.ok()) {
            return roads.error();
        }
        db::Result<SiteIndex> index = SiteIndex::load(world, &h);
        if (!index.ok()) {
            return index.error();
        }
        const SiteIndex& ix = index.value();
        const derive::SitesHistoryRows hrows = derive::sites_history_rows(h);
        const derive::SitesInput in =
            derive::sites_input_of(h, hrows, world.seed(), static_cast<std::int32_t>(world.map_size()));
        const derive::sites_detail::Facts facts(in);
        std::int64_t fields = 0, at_pass = 0, beside_road = 0, barrows = 0, tombs = 0, ruler_tombs = 0,
                     caster_tombs = 0, graves = 0, ruins = 0;
        std::vector<db::DerivedSiteRow> derived;
        for (const SiteRow& r : ix.rows()) {
            if (r.kind >= 11 && r.kind <= 15) {
                derived.push_back(db::DerivedSiteRow{r.id, r.kind, r.region, r.x, r.y, r.settlement, r.founder_civ,
                                                     r.origin_year, r.origin_event});
            }
        }
        const derive::sites_detail::DerivedIndex dix(facts, derived);
        std::map<std::int64_t, std::int64_t> grounds;  // settlement -> ruler tombs
        for (std::size_t k = 0; k < derived.size(); ++k) {
            const db::DerivedSiteRow& d = derived[k];
            if (d.kind == derive::SITE_KIND_BATTLEFIELD) {
                ++fields;
                const derive::sites_detail::Battle* b = facts.battle(d.origin_event);
                if (b != nullptr && b->pass > 0) {
                    ++at_pass;
                }
                if (b != nullptr && !roads.value().rows().empty() && beside(roads.value(), d.x, d.y, b->year)) {
                    ++beside_road;
                }
            } else if (d.kind == derive::SITE_KIND_BARROW) {
                ++barrows;
            } else if (d.kind == derive::SITE_KIND_TOMB) {
                ++tombs;
                const db::FigureRow* f = facts.figure(dix.key(k));
                ruler_tombs += f != nullptr && f->role == 1 ? 1 : 0;
                if (f != nullptr && f->role == 1) {
                    ++grounds[d.settlement];  // 6.5: the burial ground of its settlement
                }
                caster_tombs += f != nullptr && f->role == 5 ? 1 : 0;
            } else if (d.kind == derive::SITE_KIND_GRAVE) {
                ++graves;
            } else {
                ++ruins;
            }
        }
        std::int64_t buried = 0, resting = 0;
        for (const db::ArtifactHoldingRow* hd : facts.open_holdings()) {
            if (hd->state == 5) {
                ++buried;
                resting += ix.resting_place(hd->holder) != 0 ? 1 : 0;
            }
        }
        std::int64_t largest_ground = 0;
        for (const auto& [settlement, n] : grounds) {
            largest_ground = std::max(largest_ground, n);
        }
        std::array<std::int64_t, 6> origins{}, inhabitants{};
        std::array<std::int64_t, 5> goals{};
        std::int64_t with_content = 0;
        std::vector<std::int64_t> levels;
        for (const DungeonRow& d : ix.dungeons()) {
            if (d.origin >= 1 && d.origin <= 5) ++origins[static_cast<std::size_t>(d.origin)];
            if (d.inhabitant_type >= 0 && d.inhabitant_type <= 5) ++inhabitants[static_cast<std::size_t>(d.inhabitant_type)];
            with_content += d.inhabitant_type != 0 || d.goal_type != 0 ? 1 : 0;
            if (d.goal_type >= 0 && d.goal_type <= 4) ++goals[static_cast<std::size_t>(d.goal_type)];
            levels.push_back(d.levels);
        }
        std::stable_sort(levels.begin(), levels.end());
        const std::int64_t p50 =
            levels.empty() ? 0 : levels[static_cast<std::size_t>((static_cast<std::int64_t>(levels.size()) - 1) * 50 / 100)];
        std::int64_t fallbacks = 0;
        if (const std::optional<std::string> text = world.meta(derive::META_SITES_FALLBACKS)) {
            fallbacks = static_cast<std::int64_t>(db::parse_canonical_u64(*text).value_or(0));
        }
        const auto slash = [](auto first, auto last) {
            std::string s;
            for (auto it = first; it != last; ++it) {
                s += (s.empty() ? "" : "/") + num(*it);
            }
            return s;
        };
        std::string out = "[derived_sites]\n";
        const auto line = [&out](std::string_view key, const std::string& value) {
            out += std::string(key) + " = " + value + "\n";
        };
        line("battles", num(static_cast<std::int64_t>(facts.battles().size())));
        line("battlefields", num(fields));
        line("battlefields_at_pass", num(at_pass));
        line("battlefields_beside_road_permille", num(permille(beside_road, fields)));
        line("barrows", num(barrows));
        line("tombs", num(tombs) + "/" + num(ruler_tombs) + "/" + num(caster_tombs));
        line("burial_grounds", num(static_cast<std::int64_t>(grounds.size())) + "/" + num(largest_ground));
        line("graves", num(graves));
        line("ruins", num(ruins));
        line("placement_fallbacks", num(fallbacks));
        line("resting_artifacts", num(resting) + "/" + num(buried));
        line("dungeons", num(static_cast<std::int64_t>(ix.dungeons().size())));
        line("dungeons_with_content", num(with_content));
        line("dungeons_by_origin", slash(origins.begin() + 1, origins.end()));
        line("dungeon_inhabitants", slash(inhabitants.begin(), inhabitants.end()));
        line("dungeon_goals", slash(goals.begin(), goals.end()));
        line("dungeon_levels_p50", num(p50));
        line("event_site_rows", num(static_cast<std::int64_t>(ix.links().size())));
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the section [derived_sites]"};
    }
}

}  // namespace worldgen::inspect
