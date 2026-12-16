// P6-03 16: the section [routes] of the world report v4 (v9: P6-06a 2.8).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <new>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/report.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace worldgen::inspect {

namespace {

constexpr std::int32_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr std::int32_t DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

// x[(n - 1) * Q div 100] of the ascending list, 0 when empty.
std::int64_t pq(std::vector<std::int64_t> v, std::int64_t q) {
    if (v.empty()) {
        return 0;
    }
    std::stable_sort(v.begin(), v.end());
    return v[static_cast<std::size_t>((static_cast<std::int64_t>(v.size()) - 1) * q / 100)];
}

std::int64_t permille(std::int64_t a, std::int64_t b) {
    return b == 0 ? 0 : a * 1000 / b;
}

bool is_road(const RoadRow& r) {
    return r.kind == 1 || r.kind == 2;
}

}  // namespace

db::Result<std::string> routes_section(const db::WorldReader& world) {
    try {
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        const history::LoadedHistory& h = loaded.value();
        db::Result<RoadIndex> index = RoadIndex::load(world, &h);
        if (!index.ok()) {
            return index.error();
        }
        const RoadIndex& ix = index.value();
        const std::int32_t n = static_cast<std::int32_t>(world.map_size());
        std::vector<std::int64_t> water;
        std::vector<std::int64_t> river;
        if (!ix.rows().empty()) {
            db::Result<std::vector<std::int64_t>> w = read_layer_values(world, "water");
            if (!w.ok()) {
                return w.error();
            }
            water = std::move(w.value());
            db::Result<std::vector<std::int64_t>> r = read_layer_values(world, "river");
            if (!r.ok()) {
                return r.error();
            }
            river = std::move(r.value());
        }
        const auto beach = [&](std::int32_t c) {
            if (water[static_cast<std::size_t>(c)] > 1) {
                return false;
            }
            const std::int32_t x = c % n, y = c / n;
            for (int d = 0; d < 8; ++d) {
                const std::int32_t nx = x + DX[d], ny = y + DY[d];
                if (nx >= 0 && ny >= 0 && nx < n && ny < n && water[static_cast<std::size_t>(ny * n + nx)] == 3) {
                    return true;
                }
            }
            return false;
        };
        std::int64_t roads = 0, pass_roads = 0, trails = 0, sea = 0, points_bytes = 0;
        std::int64_t by_trace[5] = {0, 0, 0, 0, 0};
        std::int64_t ferries = 0, ferry_cells = 0;
        std::map<std::int32_t, std::int64_t> road_cell_rows;  // cell -> rows of kinds 1, 2
        std::set<std::int32_t> trail_cells, fords, bridges;
        std::vector<std::int64_t> detours;
        std::set<std::pair<std::int64_t, std::int64_t>> trail_pairs;
        std::map<std::int64_t, std::int64_t> trails_of;
        std::set<std::int64_t> joined;
        for (const RoadRow& r : ix.rows()) {
            points_bytes += static_cast<std::int64_t>(derive::encode_points(r.cells, n).size());
            if (is_road(r)) {
                ++roads;
                pass_roads += r.kind == 2 ? 1 : 0;
                ++by_trace[r.trace];
                // P6-06a 2.8: a ferry road's land cells only; its crossing
                // cells are counted apart.
                const bool ferry = r.trace == static_cast<int>(derive::TRACE_FERRY);
                ferries += ferry ? 1 : 0;
                for (const std::int32_t c : r.cells) {
                    if (ferry && water[static_cast<std::size_t>(c)] >= 2) {
                        ++ferry_cells;
                        continue;
                    }
                    ++road_cell_rows[c];
                }
                if (r.cells.size() >= 2U) {
                    std::int64_t len = 0;
                    for (std::size_t k = 1; k < r.cells.size(); ++k) {
                        const bool diag = r.cells[k] % n != r.cells[k - 1] % n && r.cells[k] / n != r.cells[k - 1] / n;
                        len += diag ? 7 : 5;
                    }
                    const std::int64_t o = derive::octile5(r.cells.back() % n - r.cells.front() % n,
                                                           r.cells.back() / n - r.cells.front() / n);
                    detours.push_back(o > 0 ? len * 1000 / o : 0);
                }
            } else if (r.kind == 3) {
                ++trails;
                trail_cells.insert(r.cells.begin(), r.cells.end());
                trail_pairs.emplace(r.from_settlement, r.to_settlement);
                ++trails_of[r.from_settlement];
                ++trails_of[r.to_settlement];
            } else {
                ++sea;
            }
            if (r.kind <= 3) {
                joined.insert(r.from_settlement);
                joined.insert(r.to_settlement);
                const bool ferry = r.trace == static_cast<int>(derive::TRACE_FERRY);
                for (const std::int32_t c : r.cells) {
                    if (ferry && water[static_cast<std::size_t>(c)] >= 2) {
                        continue;  // P6-06a 2.8: a crossing is neither a ford nor a bridge
                    }
                    if (water[static_cast<std::size_t>(c)] == 1) {
                        (river[static_cast<std::size_t>(c)] >= derive::BRIDGE_CLASS ? bridges : fords).insert(c);
                    } else if (water[static_cast<std::size_t>(c)] >= 2) {
                        bridges.insert(c);  // L-N5, L-N8: a lake or sea bridge cell
                    }
                }
            }
        }
        std::int64_t shared = 0, on_beach = 0;
        for (const auto& [c, rows] : road_cell_rows) {
            shared += rows >= 2 ? 1 : 0;
            on_beach += beach(c) ? 1 : 0;
        }
        const std::int64_t road_cells = static_cast<std::int64_t>(road_cell_rows.size());
        // Settlements that ever stood; the trail count of each.
        const std::int64_t E = h.tables.end_year;
        std::int64_t unjoined = 0;
        std::vector<std::int64_t> per_settlement;
        for (const db::SettlementRow& s : h.tables.settlements) {
            const bool ever = s.founded_year <= E && (!s.ruined_year || s.founded_year < *s.ruined_year);
            if (ever) {
                unjoined += joined.count(s.id) == 0 ? 1 : 0;
                const auto it = trails_of.find(s.id);
                per_settlement.push_back(it == trails_of.end() ? 0 : it->second);
            }
        }
        // trails_untraced (lead ruling L-N2): the count the stage stored in
        // meta, never recomputed from the tuning present now.
        std::int64_t untraced = 0;
        {
            const std::optional<std::string> text = world.meta(derive::META_TRAILS_UNTRACED);
            const std::optional<std::uint64_t> v = text ? db::parse_canonical_u64(*text) : std::nullopt;
            if (!v || *v > static_cast<std::uint64_t>(INT64_MAX)) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + std::string(derive::META_TRAILS_UNTRACED) +
                                     "' (stage routes)"};
            }
            untraced = static_cast<std::int64_t>(*v);
        }
        std::int64_t open_roads = 0, open_trails = 0, open_sea = 0;
        for (const std::int64_t id : ix.in_force(E)) {
            const RoadRow* r = ix.row(id);
            open_roads += is_road(*r) ? 1 : 0;
            open_trails += r->kind == 3 ? 1 : 0;
            open_sea += r->kind == 4 ? 1 : 0;
        }
        std::string out = "[routes]\n";
        const auto line = [&out](std::string_view key, const std::string& value) {
            out += key;
            out += " = ";
            out += value;
            out += '\n';
        };
        line("roads", num(roads));
        line("roads_by_trace", num(by_trace[0]) + "/" + num(by_trace[1]) + "/" + num(by_trace[2]) + "/" +
                                   num(by_trace[3]) + "/" + num(by_trace[4]));
        line("pass_roads", num(pass_roads));
        line("trails", num(trails));
        line("trails_untraced", num(untraced));
        line("sea_routes", num(sea));
        line("road_cells", num(road_cells));
        line("road_cells_shared_permille", num(permille(shared, road_cells)));
        line("road_detour_p50_permille", num(pq(detours, 50)));
        line("road_detour_p90_permille", num(pq(detours, 90)));
        line("road_beach_permille", num(permille(on_beach, road_cells)));
        line("fords", num(static_cast<std::int64_t>(fords.size())));
        line("bridges", num(static_cast<std::int64_t>(bridges.size())));
        line("ferries", num(ferries));
        line("ferry_cells", num(ferry_cells));
        line("trail_cells", num(static_cast<std::int64_t>(trail_cells.size())));
        line("settlements_unjoined", num(unjoined));
        line("trails_per_settlement_p50", num(pq(per_settlement, 50)));
        line("open_at_end", num(open_roads) + "/" + num(open_trails) + "/" + num(open_sea));
        line("points_bytes", num(points_bytes));
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the section [routes]"};
    }
}

}  // namespace worldgen::inspect
