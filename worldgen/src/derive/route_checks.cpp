// P6-03 15: the reader checks of table road, W1 to W8, rows in id order and
// checks in this order per row, the first failure returned as "road: ...".

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"

namespace worldgen::derive {

namespace {

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

std::string row_tag(const db::RoadTableRow& r) {
    return "r" + num(r.id);
}

std::int64_t role_first(const history::HistoryView::Event& e, const history::KindDef& k, std::string_view role) {
    const history::RoleDef* r = k.find_role(role);
    for (const db::EventParticipantRow& p : e.participants) {
        if (r != nullptr && p.role == r->seq) {
            return p.entity_id;
        }
    }
    return 0;
}

std::vector<std::int64_t> role_all(const history::HistoryView::Event& e, const history::KindDef& k,
                                   std::string_view role) {
    std::vector<std::int64_t> out;
    const history::RoleDef* r = k.find_role(role);
    for (const db::EventParticipantRow& p : e.participants) {
        if (r != nullptr && p.role == r->seq) {
            out.push_back(p.entity_id);
        }
    }
    return out;
}

std::int64_t value_of(const history::HistoryView::Event& e, const history::KindDef& k, std::string_view key) {
    const std::int64_t seq = k.value_seq(key);
    return seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)]
                                                                        : 0;
}

template <class Row>
const Row* by_id(const std::vector<Row>& rows, std::int64_t id) {
    const auto it =
        std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t key) { return r.id < key; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

// W8: the first cell's region is path's first, the last cell's its last;
// every land cell (water 0 or 1; the water cells of a bridge are skipped)
// lies in a region of path or of realm (ascending; L-N7), and between two
// consecutive land cells whose regions are both outside realm the position
// in path rises by 0 or 1. With realm empty this is the rule of 15 as
// first written. Lead ruling L-N9: when `earlier` is given (by cell, 1 on a
// cell of an earlier row of kind 1 or 2), a land cell outside path and realm
// (foreign) is valid when it is such a cell, and a pair of consecutive land
// cells of which either is foreign is free of the order.
bool keeps_regions(const std::vector<std::int32_t>& cells, const std::vector<std::int64_t>& path,
                   const std::vector<std::int64_t>& realm, std::span<const std::int64_t> region,
                   std::span<const std::int64_t> water, const std::vector<std::uint8_t>* earlier) {
    if (cells.empty() || path.empty()) {
        return false;
    }
    const auto at_of = [&](std::int64_t r) -> std::int64_t {
        const auto it = std::find(path.begin(), path.end(), r);
        return it == path.end() ? -1 : it - path.begin();
    };
    const auto in_realm = [&](std::int64_t r) { return std::binary_search(realm.begin(), realm.end(), r); };
    if (region[static_cast<std::size_t>(cells.front())] != path.front() ||
        region[static_cast<std::size_t>(cells.back())] != path.back()) {
        return false;
    }
    std::int64_t prev_region = -1;
    for (std::size_t k = 0; k < cells.size(); ++k) {
        const std::size_t c = static_cast<std::size_t>(cells[k]);
        if (water[c] > 1) {
            continue;
        }
        const std::int64_t r = region[c];
        const std::int64_t at = at_of(r);
        const bool foreign = at < 0 && !in_realm(r);
        if (foreign && (earlier == nullptr || (*earlier)[c] == 0U)) {
            return false;
        }
        const bool prev_foreign = prev_region >= 0 && at_of(prev_region) < 0 && !in_realm(prev_region);
        if (prev_region >= 0 && !foreign && !prev_foreign && !in_realm(r) && !in_realm(prev_region)) {
            const std::int64_t prev = at_of(prev_region);
            if (at != prev && at != prev + 1) {
                return false;
            }
        }
        prev_region = r;
    }
    return true;
}

}  // namespace

std::optional<std::string> road_table_problem(std::span<const db::RoadTableRow> rows, const RoadCheckLayers& layers,
                                              const history::LoadedHistory* history) {
    if (rows.empty()) {
        return std::nullopt;
    }
    const auto problem = [](const std::string& m) { return std::optional<std::string>("road: " + m); };
    if (history == nullptr) {
        return problem("the table has rows but the world has no history");
    }
    const std::int32_t n = layers.n;
    const std::size_t cells_n = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (n < 1 || layers.water.size() != cells_n || layers.region.size() != cells_n) {
        return problem("the layers water and region do not cover the map");
    }
    const history::HistoryView& view = history->view;
    const history::EventCatalogue& cat = view.catalogue();
    const history::KindDef* built = cat.find("road_built");
    const history::KindDef* opened = cat.find("sea_route_opened");
    std::map<std::pair<std::string, std::int64_t>, const db::RelationRow*> relation_of;  // (kind, since_event)
    for (const db::RelationRow& r : history->tables.relations) {
        if (r.kind == "road" || r.kind == "sea_route") {
            relation_of.emplace(std::make_pair(r.kind, r.since_event), &r);
        }
    }
    // W6: the 142s and 147s in ascending id.
    std::vector<std::int64_t> openings;
    for (const history::HistoryView::Event& e : view.events()) {
        if ((built != nullptr && e.row.kind == built->id) || (opened != nullptr && e.row.kind == opened->id)) {
            openings.push_back(e.row.id);
        }
    }
    const std::vector<db::SettlementRow>& settlements = history->tables.settlements;
    const std::vector<db::SiteRow>& sites = history->tables.sites;
    const std::int64_t E = history->tables.end_year;
    const auto water = [&](std::int32_t c) { return layers.water[static_cast<std::size_t>(c)]; };
    std::size_t next_opening = 0;
    bool trail_seen = false;
    // L-N9: with meta routes.shared_ground 1, every cell of the rows of kind
    // 1 and 2 read so far (earlier rows, in id order).
    std::vector<std::uint8_t> earlier_cells;
    if (layers.shared_ground != 0) {
        earlier_cells.assign(cells_n, 0U);
    }
    const std::vector<std::uint8_t>* earlier = layers.shared_ground != 0 ? &earlier_cells : nullptr;
    for (std::size_t k = 0; k < rows.size(); ++k) {
        const db::RoadTableRow& r = rows[k];
        const std::string tag = row_tag(r);
        // W1
        const bool trace_ok = r.kind == ROAD_KIND_TRAIL     ? r.trace == 1
                              : r.kind == ROAD_KIND_SEA_ROUTE ? (r.trace == 0 || r.trace == 1)
                                                              : ((r.trace >= 0 && r.trace <= 3) ||
                                                                 (r.trace == TRACE_FERRY && layers.ferry_permille > 0));
        if (r.id != static_cast<std::int64_t>(k) + 1 || r.kind < 1 || r.kind > 4 || r.width != road_width_of(r.kind) ||
            !trace_ok) {
            return problem("row " + tag + " has a bad code");
        }
        // W2
        const db::Result<std::vector<std::int32_t>> decoded = decode_points(r.points, n);
        if (!decoded.ok() || static_cast<std::int64_t>(decoded.value().size()) != r.cells ||
            (r.cells == 0) != (r.trace == 0)) {
            return problem("row " + tag + " has bad points");
        }
        const std::vector<std::int32_t>& cells = decoded.value();
        {
            std::vector<std::int32_t> sorted = cells;
            std::stable_sort(sorted.begin(), sorted.end());
            if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) {
                return problem("row " + tag + " has bad points");
            }
        }
        const history::HistoryView::Event* e = r.built_event > 0 ? view.event(r.built_event) : nullptr;
        const auto ending_fits = [&](std::string_view kind) {
            const auto it = relation_of.find(std::make_pair(std::string(kind), r.built_event));
            if (it == relation_of.end()) {
                return false;
            }
            const db::RelationRow& rel = *it->second;
            return rel.until == r.ended_year && (rel.until ? rel.until_event : 0) == r.ending_event;
        };
        // W3, W4
        if (r.kind == ROAD_KIND_ROAD || r.kind == ROAD_KIND_PASS_ROAD) {
            const bool fits = e != nullptr && built != nullptr && e->row.kind == built->id &&
                              e->row.year == r.built_year && role_first(*e, *built, "from") == r.from_settlement &&
                              role_first(*e, *built, "to") == r.to_settlement &&
                              role_first(*e, *built, "builder") == r.builder &&
                              role_first(*e, *built, "partner") == r.partner &&
                              ((r.kind == ROAD_KIND_PASS_ROAD) == (value_of(*e, *built, "motive") == PASS_ROAD_MOTIVE)) &&
                              ending_fits("road") && r.from_site == 0 && r.to_site == 0;
            if (!fits) {
                return problem("row " + tag + " does not fit e" + num(r.built_event));
            }
        } else if (r.kind == ROAD_KIND_SEA_ROUTE) {
            bool fits = e != nullptr && opened != nullptr && e->row.kind == opened->id && e->row.year == r.built_year &&
                        role_first(*e, *opened, "from") == r.from_settlement &&
                        role_first(*e, *opened, "to") == r.to_settlement &&
                        role_first(*e, *opened, "builder") == r.builder &&
                        role_first(*e, *opened, "partner") == r.partner && ending_fits("sea_route");
            if (fits) {
                const std::vector<std::int64_t> s = role_all(*e, *opened, "site");
                fits = s.size() == 2U && s[0] == r.from_site && s[1] == r.to_site;
            }
            if (!fits) {
                return problem("row " + tag + " does not fit e" + num(r.built_event));
            }
        } else {
            // W5
            const db::SettlementRow* s = by_id(settlements, r.from_settlement);
            const db::SettlementRow* t = by_id(settlements, r.to_settlement);
            bool fits = r.built_event == 0 && r.builder == 0 && r.partner == 0 && r.from_site == 0 && r.to_site == 0 &&
                        s != nullptr && t != nullptr && r.from_settlement < r.to_settlement;
            if (fits) {
                std::optional<std::int64_t> end;
                std::int64_t ending = 0;
                if (s->ruined_year && (!t->ruined_year || *s->ruined_year <= *t->ruined_year)) {
                    end = s->ruined_year;
                    ending = s->ruin_event;
                } else if (t->ruined_year) {
                    end = t->ruined_year;
                    ending = t->ruin_event;
                }
                const std::int64_t us = s->ruined_year ? *s->ruined_year : E + 1;
                const std::int64_t ut = t->ruined_year ? *t->ruined_year : E + 1;
                fits = r.built_year == std::max(s->founded_year, t->founded_year) && r.built_year < std::min(us, ut) &&
                       r.ended_year == end && r.ending_event == ending;
            }
            if (!fits) {
                return problem("trail " + tag + " does not fit its settlements");
            }
        }
        // W6
        if (r.kind == ROAD_KIND_TRAIL) {
            trail_seen = true;
        } else if (trail_seen || next_opening >= openings.size() || openings[next_opening] != r.built_event) {
            return problem("rows out of order at " + tag);
        } else {
            ++next_opening;
        }
        if (r.kind == ROAD_KIND_TRAIL && next_opening < openings.size()) {
            return problem("rows out of order at " + tag);
        }
        // W7
        if (!cells.empty()) {
            const auto ground = [&](std::int32_t c) {
                return problem("row " + tag + " leaves its ground at cell " + num(c % n) + "," + num(c / n));
            };
            std::int32_t first = -1, last = -1;
            if (r.kind == ROAD_KIND_SEA_ROUTE) {
                const db::SiteRow* a = by_id(sites, r.from_site);
                const db::SiteRow* b = by_id(sites, r.to_site);
                if (a != nullptr && b != nullptr) {
                    first = static_cast<std::int32_t>(a->y * n + a->x);
                    last = static_cast<std::int32_t>(b->y * n + b->x);
                }
            } else {
                const db::SettlementRow* a = by_id(settlements, r.from_settlement);
                const db::SettlementRow* b = by_id(settlements, r.to_settlement);
                if (a != nullptr && b != nullptr) {
                    first = static_cast<std::int32_t>(a->y * n + a->x);
                    last = static_cast<std::int32_t>(b->y * n + b->x);
                }
            }
            if (cells.front() != first) {
                return ground(cells.front());
            }
            if (cells.back() != last) {
                return ground(cells.back());
            }
            // Lead rulings L-N5 and L-N8: a water cell (water 2 or 3) of a
            // road or pass road lies on a bridge: the maximal run of
            // consecutive water cells holding it has at most
            // layers.bridge_cells cells, a cell before and a cell after it
            // in the chain, both land (water 0 or 1), and every step from
            // the cell before the run to the cell after it is the same
            // (dx, dy).
            std::vector<std::uint8_t> bridged(cells.size(), 0U);
            // P6-06a 2.7: a row of trace 4 holds exactly one maximal run of
            // water cells (lake or sea), of any length and shape, with a land
            // cell before and after it; every step inside the run keeps the
            // water corner rule (not both corner cells land); the steps into
            // and out of it keep no corner rule; no bridge.
            std::vector<std::uint8_t> crossing(cells.size(), 0U);
            if (r.trace == TRACE_FERRY) {
                std::size_t runs = 0, i0 = 0, i1 = 0;
                for (std::size_t i = 0; i < cells.size(); ++i) {
                    if (water(cells[i]) >= 2 && (i == 0 || water(cells[i - 1U]) < 2)) {
                        ++runs;
                        i0 = i;
                    }
                    if (water(cells[i]) >= 2) {
                        i1 = i;
                    }
                }
                if (runs != 1U || i0 == 0U || i1 + 1U >= cells.size()) {
                    return ground(runs == 0U ? cells.front() : cells[i0]);
                }
                for (std::size_t m = i0 + 1U; m <= i1; ++m) {
                    const std::int32_t u = cells[m - 1U], c = cells[m];
                    const std::int32_t dx = c % n - u % n, dy = c / n - u / n;
                    if (dx != 0 && dy != 0 && water(u + dx) <= 1 && water(u + dy * n) <= 1) {
                        return ground(c);
                    }
                }
                std::fill(crossing.begin() + static_cast<std::ptrdiff_t>(i0),
                          crossing.begin() + static_cast<std::ptrdiff_t>(i1) + 1, std::uint8_t{1});
            } else if (r.kind == ROAD_KIND_ROAD || r.kind == ROAD_KIND_PASS_ROAD) {
                for (std::size_t i0 = 0; i0 < cells.size(); ++i0) {
                    if (water(cells[i0]) < 2 || (i0 > 0 && water(cells[i0 - 1U]) >= 2)) {
                        continue;
                    }
                    std::size_t i1 = i0;
                    while (i1 + 1U < cells.size() && water(cells[i1 + 1U]) >= 2) {
                        ++i1;
                    }
                    const std::int64_t run = static_cast<std::int64_t>(i1 - i0) + 1;
                    bool ok = i0 >= 1U && i1 + 1U < cells.size() && run <= layers.bridge_cells &&
                              water(cells[i0 - 1U]) <= 1 && water(cells[i1 + 1U]) <= 1;
                    if (ok) {
                        const std::int32_t sdx = cells[i0] % n - cells[i0 - 1U] % n;
                        const std::int32_t sdy = cells[i0] / n - cells[i0 - 1U] / n;
                        for (std::size_t m = i0; m <= i1 + 1U && ok; ++m) {
                            ok = cells[m] % n - cells[m - 1U] % n == sdx && cells[m] / n - cells[m - 1U] / n == sdy;
                        }
                    }
                    if (ok) {
                        std::fill(bridged.begin() + static_cast<std::ptrdiff_t>(i0),
                                  bridged.begin() + static_cast<std::ptrdiff_t>(i1) + 1, std::uint8_t{1});
                    }
                }
            }
            for (std::size_t i = 0; i < cells.size(); ++i) {
                const std::int32_t c = cells[i];
                const bool end_cell = i == 0 || i + 1U == cells.size();
                if (r.kind == ROAD_KIND_SEA_ROUTE ? (!end_cell && water(c) != 3)
                                                  : (water(c) > 1 && bridged[i] == 0U && crossing[i] == 0U)) {
                    return ground(c);
                }
                if (i == 0) {
                    continue;
                }
                const std::int32_t u = cells[i - 1];
                const std::int32_t dx = c % n - u % n, dy = c / n - u / n;
                if (dx == 0 || dy == 0) {
                    continue;
                }
                const std::int32_t c1 = u + dx, c2 = u + dy * n;
                // L-N5, L-N8: the steps onto, along and off a bridge keep no
                // corner rule.
                const bool land_step = r.kind != ROAD_KIND_SEA_ROUTE && bridged[i] == 0U && bridged[i - 1U] == 0U &&
                                       crossing[i] == 0U && crossing[i - 1U] == 0U;
                const bool sea_step = r.kind == ROAD_KIND_SEA_ROUTE && i >= 2U && i + 1U < cells.size();
                if ((land_step && water(c1) != 0 && water(c2) != 0) ||
                    (sea_step && water(c1) != 3 && water(c2) != 3)) {
                    return ground(c);
                }
            }
        }
        // W8
        if ((r.kind == ROAD_KIND_ROAD || r.kind == ROAD_KIND_PASS_ROAD) && (r.trace == 1 || r.trace == 2)) {
            const std::vector<std::int64_t> realm =
                realm_regions(history->tables.region_control, history->tables.relations, r.builder, r.built_year);
            if (!keeps_regions(cells, role_all(*e, *built, "region"), realm, layers.region, layers.water, earlier)) {
                return problem("row " + tag + " strays from its regions");
            }
        } else if (r.kind == ROAD_KIND_TRAIL) {
            const db::SettlementRow* s = by_id(settlements, r.from_settlement);
            const db::SettlementRow* t = by_id(settlements, r.to_settlement);
            std::vector<std::int64_t> path{s->region};
            if (t->region != s->region) {
                path.push_back(t->region);
            }
            if (!keeps_regions(cells, path, {}, layers.region, layers.water, earlier)) {
                return problem("row " + tag + " strays from its regions");
            }
        }
        if (earlier != nullptr && (r.kind == ROAD_KIND_ROAD || r.kind == ROAD_KIND_PASS_ROAD)) {
            for (const std::int32_t c : cells) {
                earlier_cells[static_cast<std::size_t>(c)] = 1U;
            }
        }
    }
    if (next_opening < openings.size()) {
        return problem("rows out of order at r" + num(static_cast<std::int64_t>(rows.size()) + 1));
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
