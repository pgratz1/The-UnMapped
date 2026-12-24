// P6-09 19: the reader checks ST0 to ST14 of the nine structure tables. The
// first failure, prefixed "structure: "; both readers give the same.
// P6-09d 13 amends ST0, ST5, ST6, ST7 and ST14 for the richer holds.

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "structures_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sites.hpp"

namespace worldgen::derive {

namespace {

using structures_detail::Pre;
using structures_detail::World;

std::string num(std::int64_t v) {
    return db::format_i64(v);
}
std::string bad(const std::string& what) {
    return "structure: " + what;
}

template <class Row>
std::span<const Row> of_structure(std::span<const Row> rows, std::int64_t id) {
    const auto lo =
        std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t v) { return r.structure < v; });
    auto hi = lo;
    while (hi != rows.end() && hi->structure == id) {
        ++hi;
    }
    return rows.subspan(static_cast<std::size_t>(lo - rows.begin()), static_cast<std::size_t>(hi - lo));
}

bool level_is_rough(const db::StructureTableRow& s, std::int64_t kind) noexcept {
    if (kind == LEVEL_HALL || kind == LEVEL_QUARTER || kind == LEVEL_GROUND || kind == LEVEL_STOREY) {
        return false;
    }
    if (s.family == FAMILY_CAVERN) {
        return true;
    }
    return (s.family == FAMILY_MINE || s.family == FAMILY_CRYPT || s.family == FAMILY_HOLD) &&
           (s.shape == SHAPE_CAVE || s.shape == SHAPE_BURROW);
}

struct One {
    const db::StructureTableRow* row = nullptr;
    const Pre* pre = nullptr;
    std::span<const db::StructureLevelTableRow> levels;
    std::span<const db::StructureRoomTableRow> rooms;
    std::span<const db::StructureLinkTableRow> links;
    std::span<const db::StructureItemTableRow> items;
    [[nodiscard]] const db::StructureLevelTableRow* level(std::int64_t index) const noexcept {
        for (const db::StructureLevelTableRow& l : levels) {
            if (l.level == index) {
                return &l;
            }
        }
        return nullptr;
    }
    [[nodiscard]] const db::StructureRoomTableRow* room(std::int64_t seq) const noexcept {
        return seq >= 1 && static_cast<std::size_t>(seq) <= rooms.size() ? &rooms[static_cast<std::size_t>(seq) - 1U]
                                                                         : nullptr;
    }
};

// Rooms reached from `starts` over the links (burrows when asked), never
// entering `removed`.
std::vector<char> reach(const One& s, std::vector<std::int64_t> starts, bool burrows, std::int64_t removed) {
    std::vector<char> seen(s.rooms.size() + 1U, 0);
    std::vector<std::int64_t> queue;
    for (const std::int64_t r : starts) {
        if (r >= 1 && static_cast<std::size_t>(r) <= s.rooms.size() && r != removed &&
            seen[static_cast<std::size_t>(r)] == 0) {
            seen[static_cast<std::size_t>(r)] = 1;
            queue.push_back(r);
        }
    }
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const std::int64_t at = queue[head];
        for (const db::StructureLinkTableRow& l : s.links) {
            if ((l.kind == LINK_BURROW && !burrows) || l.a == 0 || l.b == 0) {
                continue;
            }
            const std::int64_t other = l.a == at ? l.b : (l.b == at ? l.a : 0);
            if (other >= 1 && static_cast<std::size_t>(other) <= s.rooms.size() && other != removed &&
                seen[static_cast<std::size_t>(other)] == 0) {
                seen[static_cast<std::size_t>(other)] = 1;
                queue.push_back(other);
            }
        }
    }
    return seen;
}

bool convex_inside(const std::vector<PlanVec>& p, const db::StructureRoomTableRow& r) noexcept {
    if (p.size() < 4U || p.size() > 8U) {
        return false;
    }
    int turn = 0;
    for (std::size_t i = 0; i < p.size(); ++i) {
        const PlanVec a = p[i], b = p[(i + 1U) % p.size()], c = p[(i + 2U) % p.size()];
        if (a == b || a.x < r.u0 || a.x > r.u1 || a.y < r.v0 || a.y > r.v1) {
            return false;
        }
        const std::int64_t x = plan_cross(b - a, c - b);
        const int s = x > 0 ? 1 : (x < 0 ? -1 : 0);
        if (s != 0) {
            if (turn != 0 && s != turn) {
                return false;
            }
            turn = s;
        }
    }
    return turn != 0;
}

std::optional<std::string> check_one(const One& s, const StructureTables& tables, const World& w) {
    const db::StructureTableRow& x = *s.row;
    const Pre& pre = *s.pre;
    const StructureInputs& in = w.in;
    const bool rich_hold = pre.hold && in.tuning.hold_rich == 1;  // P6-09d
    const structures_detail::PlanInfo* const own_plan = x.plan != 0 ? w.plan(x.plan) : nullptr;
    const auto part_of = [own_plan](std::int64_t seq) -> const structures_detail::Part* {
        return own_plan != nullptr && seq >= 1 && seq <= 1000000 ? own_plan->part(static_cast<int>(seq)) : nullptr;
    };
    const std::string name = "x" + num(x.id);
    const StructureKit& kit = in.kits[static_cast<std::size_t>(x.type) - 1U];
    // ST3
    {
        const auto in_range = [](std::int64_t v, std::int64_t lo, std::int64_t hi) { return v >= lo && v <= hi; };
        bool ok = in_range(x.facing, 0, 3) && in_range(x.entry, 1, 7) && in_range(x.state, 1, 5) &&
                  in_range(x.decay, 0, 4) && in_range(x.storeys_lost, 0, 6) && in_range(x.shape, 1, 6) &&
                  in_range(x.descent, 1, 3) && in_range(x.stone, 0, 3) && in_range(x.hidden, 0, 1) &&
                  in_range(x.great, 0, 1) && in_range(x.catacomb, 0, 1) && x.unit == STRUCTURE_UNIT &&
                  x.veil >= 0 && x.veil_welcome >= x.veil && x.race == pre.race;
        if (x.parent != 0) {
            const Pre* h = w.pre_of(x.parent);
            ok = ok && h != nullptr && h->hold && x.parent < x.id && x.parent == pre.parent &&
                 x.parent_room >= 1 &&
                 static_cast<std::size_t>(x.parent_room) <= of_structure(tables.rooms, x.parent).size();
        } else {
            ok = ok && x.parent_room == 0 && pre.parent == 0;
        }
        if (x.plan != 0) {
            const structures_detail::PlanInfo* p = w.plan(x.plan);
            ok = ok && p != nullptr && (x.part == 0 || (p->part(static_cast<int>(x.part)) != nullptr &&
                                                        p->part(static_cast<int>(x.part))->kind == PART_PLOT));
        } else {
            ok = ok && x.part == 0;
        }
        if (x.road != 0) {
            bool found = false;
            for (const PlanRoad& r : in.roads) {
                found = found || r.id == x.road;
            }
            ok = ok && found;
        }
        ok = ok && (x.catacomb == 0 || x.type == ST_NECROPOLIS);
        ok = ok && (x.storeys_lost == 0 || (kit.up_max > 0 && x.decay >= 2));
        if (!ok) {
            return bad(name + " has a bad value");
        }
    }
    // ST4
    {
        bool ok = !s.levels.empty();
        std::int64_t main = 0, storeys = 0, top_storey = 0;
        for (const db::StructureLevelTableRow& l : s.levels) {
            ok = ok && l.kind >= 1 && l.kind <= 11 && l.floor_dm == l.level * x.storey_dm && l.level >= -32 &&
                 l.level <= 31;
            if (l.ordinal > 0) {
                ++main;
            }
            if (l.kind == LEVEL_STOREY) {
                ++storeys;
                top_storey = std::max(top_storey, l.level);
            }
            if (l.event != 0) {
                const auto it = std::lower_bound(in.events.begin(), in.events.end(), l.event,
                                                 [](const db::EventRow& e, std::int64_t v) { return e.id < v; });
                ok = ok && it != in.events.end() && it->id == l.event && (it->kind == 93 || it->kind == 98);
            }
        }
        ok = ok && storeys == top_storey;
        if (!pre.hold) {
            std::vector<std::int64_t> ordinals;
            for (const db::StructureLevelTableRow& l : s.levels) {
                if (l.ordinal > 0) {
                    ordinals.push_back(l.ordinal);
                }
            }
            std::stable_sort(ordinals.begin(), ordinals.end());
            for (std::size_t i = 0; i < ordinals.size(); ++i) {
                ok = ok && ordinals[i] == static_cast<std::int64_t>(i) + 1;
            }
            if (x.catacomb == 1) {
                ok = ok && main >= pre.levels_rows && main >= in.tuning.catacomb_levels && main <= 4;
            } else {
                ok = ok && main == pre.levels_rows;
            }
        } else {
            ok = ok && main == 0;
            if (rich_hold) {
                // P6-09d r3: the hall and quarter levels are -1 ... -Q, gapless, Q <= S
                const std::int64_t sink = in.tuning.hold_sink_levels > 0 ? in.tuning.hold_sink_levels
                                                                         : in.tuning.quarter_levels_max;
                std::int64_t count = 0, deepest = 0;
                for (const db::StructureLevelTableRow& l : s.levels) {
                    if (l.kind == LEVEL_HALL || l.kind == LEVEL_QUARTER) {
                        ++count;
                        deepest = std::min(deepest, l.level);
                        ok = ok && (l.kind == LEVEL_HALL) == (l.level == -1);
                    }
                }
                ok = ok && count == -deepest && count >= 1 &&
                     count <= std::max(sink, in.tuning.quarter_levels_max);
            }
        }
        if (!ok) {
            return bad(name + " has bad levels");
        }
    }
    // ST5
    std::int64_t great_halls = 0, strongrooms = 0;
    const bool wear_plan = in.tuning.hold_wear >= 1;                // H6: a plan room may be damaged
    const bool wear_rows = rich_hold && in.tuning.hold_wear == 2;  // H9: a plan row or gallery may collapse
    for (std::size_t i = 0; i < s.rooms.size(); ++i) {
        const db::StructureRoomTableRow& r = s.rooms[i];
        const db::StructureLevelTableRow* l = s.level(r.level);
        bool ok = r.seq == static_cast<std::int64_t>(i) + 1 && l != nullptr && r.role >= 1 && r.role <= 17 &&
                  r.state >= 0 && r.state <= 3 && r.u0 < r.u1 && r.v0 < r.v1 && r.u0 >= -STRUCTURE_RANGE_M &&
                  r.v0 >= -STRUCTURE_RANGE_M && r.u1 <= STRUCTURE_RANGE_M && r.v1 <= STRUCTURE_RANGE_M;
        if (ok && r.part != 0) {
            const structures_detail::Part* q = part_of(r.part);
            ok = q != nullptr && (q->kind == PART_PLOT || q->kind == PART_TUNNEL);
            if (rich_hold) {  // P6-09d: a gallery is role 16, a lot row role 6
                ok = q != nullptr && (q->kind == PART_PLOT || (q->kind == PART_TUNNEL && r.role == ROOM_GALLERY) ||
                                      (q->kind == PART_LOT_ROW && r.role == ROOM_QUARTER));
            }
        }
        if (ok && r.site != 0) {
            ok = r.role == ROOM_BURIAL && std::binary_search(pre.covered.begin(), pre.covered.end(), r.site);
        }
        ok = ok && (r.lots == 0 || r.role == ROOM_QUARTER);
        ok = ok && !(rich_hold && r.part == 0 && r.role == ROOM_QUARTER && r.lots < 1);
        if (rich_hold && r.part == 0 && r.role == ROOM_VAULT && l != nullptr && l->kind == LEVEL_QUARTER) {
            ++strongrooms;  // 9.2 item 3: at most one, with hold_items 1
            ok = ok && strongrooms == 1 && in.tuning.hold_items == 1;
        }
        ok = ok && ((r.role != ROOM_WORKING && r.role != ROOM_JUNCTION) || x.family == FAMILY_MINE ||
                    x.family == FAMILY_HOLD);
        ok = ok && (r.role != ROOM_GALLERY || x.family == FAMILY_CRYPT || x.family == FAMILY_HOLD);
        ok = ok && (r.role != ROOM_NICHE || x.family == FAMILY_CRYPT);
        ok = ok && (r.state != ROOM_OPEN || (x.family == FAMILY_BUILT && r.level >= 0));
        // a plan room is intact, or damaged when hold_wear is on (P6-09d H6);
        // with hold_wear 2 a plan row or gallery may be collapsed (H9), a plan
        // hall and room 1 of a rich hold never
        {
            const bool row_or_gallery = r.role == ROOM_QUARTER || r.role == ROOM_GALLERY;
            const bool plan_state = (r.state == ROOM_DAMAGED && wear_plan) ||
                                    (r.state == ROOM_COLLAPSED && wear_rows && row_or_gallery);
            ok = ok && (r.state == ROOM_INTACT || (x.decay >= 2 && (r.part == 0 || plan_state)));
            ok = ok && !(rich_hold && r.seq == 1 && r.state == ROOM_COLLAPSED);
        }
        great_halls += r.role == ROOM_GREAT_HALL ? 1 : 0;
        ok = ok && !(rich_hold && great_halls > 1);  // exactly one great hall: the second is named
        if (!ok) {
            return bad(name + " room " + num(r.seq) + " is malformed");
        }
    }
    if (rich_hold && great_halls != 1) {
        return bad(name + " room 1 is malformed");
    }
    // ST6
    if (rich_hold) {
        // P6-09d 13: no two rooms of one level overlap by their covers, plan
        // rooms included. A gallery and its own lot rows (joined to it by
        // kind-7 links), and two rows of one gallery, are not tested.
        const std::size_t n = s.rooms.size();
        std::vector<std::int64_t> group(n + 1U, 0);
        for (std::size_t i = 1; i <= n; ++i) {
            group[i] = static_cast<std::int64_t>(i);
        }
        for (const db::StructureLinkTableRow& l : s.links) {
            const structures_detail::Part* q = l.kind == LINK_TUNNEL ? part_of(l.part) : nullptr;
            const db::StructureRoomTableRow* b = s.room(l.b);
            if (q != nullptr && q->kind == PART_LOT_ROW && s.room(l.a) != nullptr && b != nullptr &&
                b->part == l.part && l.a != l.b) {
                group[static_cast<std::size_t>(l.b)] = l.a;
            }
        }
        std::vector<StructureCover> covers(n);
        std::vector<char> have(n, 0);
        const auto cover = [&](std::size_t i) -> const StructureCover& {
            if (have[i] == 0) {
                const db::StructureRoomTableRow& r = s.rooms[i];
                const structures_detail::Part* q = r.part != 0 ? part_of(r.part) : nullptr;
                covers[i] = q != nullptr ? structures_detail::part_cover(*q)
                                         : structure_cover_rect(r.u0, r.v0, r.u1, r.v1);
                have[i] = 1;
            }
            return covers[i];
        };
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = i + 1; j < n; ++j) {
                const db::StructureRoomTableRow& a = s.rooms[i];
                const db::StructureRoomTableRow& b = s.rooms[j];
                if (a.level != b.level || group[i + 1U] == group[j + 1U]) {
                    continue;
                }
                if (structure_covers_overlap(cover(i), cover(j))) {
                    return bad(name + " rooms " + num(a.seq) + " and " + num(b.seq) + " overlap");
                }
            }
        }
    } else {
        for (std::size_t i = 0; i < s.rooms.size(); ++i) {
            for (std::size_t j = i + 1; j < s.rooms.size(); ++j) {
                const db::StructureRoomTableRow& a = s.rooms[i];
                const db::StructureRoomTableRow& b = s.rooms[j];
                if (a.level == b.level && a.part == 0 && b.part == 0 && a.u0 < b.u1 && b.u0 < a.u1 && a.v0 < b.v1 &&
                    b.v0 < a.v1) {
                    return bad(name + " rooms " + num(a.seq) + " and " + num(b.seq) + " overlap");
                }
            }
        }
    }
    // ST7
    std::int64_t entrances = 0;
    // P6-09d r3: the hub of a quarter level of a hold (role 5, part 0), by level
    const auto hub_on = [&s, rich_hold](std::int64_t level) -> const db::StructureRoomTableRow* {
        const db::StructureLevelTableRow* lv = rich_hold ? s.level(level) : nullptr;
        if (lv == nullptr || lv->kind != LEVEL_QUARTER) {
            return nullptr;
        }
        for (const db::StructureRoomTableRow& r : s.rooms) {
            if (r.level == level && r.part == 0 && r.role == ROOM_CIVIC_HALL) {
                return &r;
            }
        }
        return nullptr;
    };
    std::vector<std::int64_t> ways_down;  // the levels a descent link from room 1 reaches
    for (std::size_t i = 0; i < s.links.size(); ++i) {
        const db::StructureLinkTableRow& l = s.links[i];
        const db::StructureRoomTableRow* a = s.room(l.a);
        const db::StructureRoomTableRow* b = s.room(l.b);
        bool ok = l.seq == static_cast<std::int64_t>(i) + 1 && l.kind >= 1 && l.kind <= 8 && l.state >= 0 &&
                  l.state <= 4;
        ok = ok && (l.a != 0 ? a != nullptr : (l.kind == LINK_ENTRANCE || l.kind == LINK_BURROW));
        ok = ok && (l.b != 0 ? b != nullptr : l.to_structure != 0);
        ok = ok && (l.to_structure == 0 ? l.to_room == 0 : l.kind == LINK_BURROW);
        entrances += l.kind == LINK_ENTRANCE ? 1 : 0;
        ok = ok && (l.kind != LINK_ENTRANCE || l.seq == 1);
        const std::optional<std::vector<PlanVec>> pts = decode_plan_points(l.points);
        const std::size_t count = pts ? pts->size() : 0U;
        ok = ok && (l.points.empty() || pts.has_value());
        if (ok) {
            switch (l.kind) {
                case LINK_ENTRANCE: ok = count == (pre.hold ? 1U : 2U); break;
                case LINK_DOOR:
                    ok = count == 1U && a != nullptr && b != nullptr && a->level == l.level &&
                         b->level == l.level && l.to_level == l.level;
                    break;
                case LINK_PASSAGE: {
                    const db::StructureLevelTableRow* lv = s.level(l.level);
                    // P6-09d 8.1, 8.2: a join of a hold (b a plan room)
                    const bool join = rich_hold && b != nullptr && b->part != 0;
                    const bool chained = join && in.tuning.hold_join_chain == 1;
                    ok = a != nullptr && b != nullptr && a->level == l.level && b->level == l.level &&
                         l.to_level == l.level && count >= 2U && count <= 18U &&
                         (count == 2U || (chained && count == 3U) ||
                          (!chained && lv != nullptr && level_is_rough(x, lv->kind)));
                    if (ok && join) {
                        const structures_detail::Part* qb = part_of(b->part);
                        const structures_detail::Part* q = l.part != 0 ? part_of(l.part) : nullptr;
                        ok = in.tuning.hold_cellars == 1 && lv != nullptr && lv->kind == LEVEL_QUARTER &&
                             qb != nullptr &&
                             (qb->kind == PART_TUNNEL
                                  ? l.part == 0
                                  : (q != nullptr && q->kind == PART_TUNNEL && q->use == TUNNEL_HALL &&
                                     q->ref == qb->seq));
                        const bool from_hub = a->part == 0 && a->role == ROOM_CIVIC_HALL;
                        if (ok && !chained) {
                            ok = count == 2U && from_hub;
                        } else if (ok) {
                            // r4 ST7: a is the hub or a plan room outside b's group, with the
                            // smaller seq; no diagonal leg; the joins of one hall agree
                            const structures_detail::Part* qa = a->part != 0 ? part_of(a->part) : nullptr;
                            ok = a->seq < b->seq &&
                                 (a->part == 0 ? from_hub
                                               : (qa != nullptr &&
                                                  !(qa->kind == PART_LOT_ROW && qa->ref == qb->seq)));
                            for (std::size_t n = 1; ok && n < count; ++n) {
                                ok = (*pts)[n - 1U].x == (*pts)[n].x || (*pts)[n - 1U].y == (*pts)[n].y;
                            }
                            for (std::size_t j = 0; ok && j < i; ++j) {
                                const db::StructureLinkTableRow& e = s.links[j];
                                if (e.kind == LINK_PASSAGE && e.b == l.b) {
                                    ok = e.a == l.a && e.points == l.points;
                                }
                            }
                        }
                    }
                    break;
                }
                case LINK_STAIR:
                case LINK_SHAFT:
                case LINK_RAMP:
                    ok = count == 1U && a != nullptr && b != nullptr && a->level == l.level &&
                         b->level == l.to_level && l.to_level != l.level;
                    if (ok && rich_hold && in.tuning.hold_cellars == 1 && l.a == 1 && hub_on(l.to_level) != nullptr) {
                        // 8.1: at most one way down from room 1 to a hubbed level
                        ok = std::find(ways_down.begin(), ways_down.end(), l.to_level) == ways_down.end();
                        ways_down.push_back(l.to_level);
                    }
                    break;
                case LINK_TUNNEL: {
                    ok = count == 0U;
                    if (ok && rich_hold) {  // P6-09d: a plan tunnel, or the opening of a lot row on its gallery
                        const structures_detail::Part* q = part_of(l.part);
                        const structures_detail::Part* qa = a != nullptr && a->part != 0 ? part_of(a->part) : nullptr;
                        ok = q != nullptr &&
                             (q->kind == PART_TUNNEL ||
                              (q->kind == PART_LOT_ROW && qa != nullptr && qa->kind == PART_TUNNEL &&
                               qa->use == TUNNEL_GALLERY && q->ref == qa->seq && b != nullptr && b->part == l.part));
                        // 9.1: a plan tunnel is blocked only by hold_wear 2
                        ok = ok && (l.state != LINK_COLLAPSED ||
                                    (in.tuning.hold_wear == 2 && x.decay >= 2 && b != nullptr &&
                                     (b->role == ROOM_GALLERY ||
                                      (b->role == ROOM_QUARTER && b->state == ROOM_COLLAPSED))));
                    }
                    break;
                }
                default: ok = count >= 1U && count <= 18U; break;
            }
        }
        if (!ok) {
            return bad(name + " link " + num(l.seq) + " is malformed");
        }
    }
    if (entrances != 1 || s.links.empty() || s.links.front().kind != LINK_ENTRANCE) {
        return bad(name + " link 1 is malformed");
    }
    {
        const std::vector<char> seen = reach(s, {s.links.front().b}, false, 0);
        for (std::size_t r = 1; r <= s.rooms.size(); ++r) {
            if (seen[r] == 0) {
                return bad(name + " room " + num(static_cast<std::int64_t>(r)) + " cannot be reached");
            }
        }
    }
    // ST8
    {
        std::array<std::int64_t, 9> want{}, have{};
        for (const std::int64_t site : pre.covered) {
            const structures_detail::Occupant q = w.occupant(site);
            if (q.type >= 1 && q.type <= 7) {
                ++want[ITEM_INHABITANT];
            } else if (q.type == 8) {
                ++want[ITEM_CREATURE];
            }
            want[ITEM_PRIZE] += w.prize_count(site);
            for (const db::SpellbookTableRow& b : in.spellbooks) {
                want[ITEM_BOOK] += b.site == site ? 1 : 0;
            }
            for (const db::ChronicleRow& c : in.chronicles) {
                want[ITEM_CHRONICLE] += c.site == site ? 1 : 0;
            }
            const db::DungeonTableRow* d = w.dungeon(site);
            want[ITEM_SEAL] += d != nullptr && d->goal_type == GOAL_SEAL ? 1 : 0;
            const structures_detail::SiteFact* f = w.site(site);
            if (f != nullptr && f->kind == SITE_KIND_TOMB && f->key != 0) {
                ++want[ITEM_BURIAL];
            } else if (f != nullptr && f->kind == SITE_KIND_BARROW) {
                for (const auto& [figure, rest] : in.resting) {
                    want[ITEM_BURIAL] += rest == site ? 1 : 0;
                }
            }
        }
        if (pre.hold && w.warren_depth(pre.owner) > 0 && w.warren_seal(pre.owner) != 0) {
            ++want[ITEM_SEAL];
        }
        // P6-09d 9.2 items 1 and 2: the things of a hold beyond its covered sites
        std::vector<structures_detail::HoldThing> things;
        const bool hold_items = rich_hold && in.tuning.hold_items == 1;
        if (hold_items) {
            for (const structures_detail::HoldThing& thing : w.hold_things(pre)) {
                bool roomed = thing.part == 0;
                for (const db::StructureRoomTableRow& r : s.rooms) {
                    roomed = roomed || r.part == thing.part;
                }
                if (roomed) {
                    things.push_back(thing);
                    ++want[static_cast<std::size_t>(thing.kind)];
                }
            }
        }
        for (const db::StructureLinkTableRow& l : s.links) {
            want[ITEM_KEY] += l.state == LINK_LOCKED ? 1 : 0;
        }
        for (std::size_t i = 0; i < s.items.size(); ++i) {
            const db::StructureItemTableRow& it = s.items[i];
            bool ok = it.seq == static_cast<std::int64_t>(i) + 1 && s.room(it.room) != nullptr && it.kind >= 1 &&
                      it.kind <= 8 && it.ref > 0;
            if (ok && it.kind == ITEM_KEY) {
                ok = static_cast<std::size_t>(it.ref) <= s.links.size() &&
                     s.links[static_cast<std::size_t>(it.ref) - 1U].state == LINK_LOCKED;
            }
            if (ok && it.kind == ITEM_INHABITANT) {
                ok = std::binary_search(pre.covered.begin(), pre.covered.end(), it.ref);
            }
            // 19 ST8: `ref` resolves to the kind's table (11).
            const auto names = [&it](const auto& rows) {
                return std::any_of(rows.begin(), rows.end(), [&it](const auto& r) { return r.id == it.ref; });
            };
            if (ok && it.kind == ITEM_CREATURE) {
                ok = names(in.creature_places);
            } else if (ok && it.kind == ITEM_PRIZE) {
                ok = names(in.prizes);
            } else if (ok && it.kind == ITEM_BOOK) {
                ok = names(in.spellbooks);
            } else if (ok && it.kind == ITEM_CHRONICLE) {
                ok = names(in.chronicles);
            } else if (ok && it.kind == ITEM_SEAL) {
                ok = names(in.events);
            } else if (ok && it.kind == ITEM_BURIAL) {
                ok = names(in.figures);
            }
            if (ok && pre.hold && (it.kind == ITEM_BOOK || it.kind == ITEM_CHRONICLE)) {
                // a hold's copy or chronicle lies at a covered site or is a thing of 9.2
                std::int64_t at_site = 0;
                if (it.kind == ITEM_BOOK) {
                    for (const db::SpellbookTableRow& b : in.spellbooks) {
                        at_site = b.id == it.ref ? b.site : at_site;
                    }
                } else {
                    for (const db::ChronicleRow& c : in.chronicles) {
                        at_site = c.id == it.ref ? c.site : at_site;
                    }
                }
                bool known = at_site != 0 && std::binary_search(pre.covered.begin(), pre.covered.end(), at_site);
                for (const structures_detail::HoldThing& thing : things) {
                    known = known || (thing.kind == it.kind && thing.ref == it.ref);
                }
                ok = known;
            }
            if (!ok) {
                return bad(name + " item " + num(it.seq) + " names a bad ref");
            }
            ++have[static_cast<std::size_t>(it.kind)];
        }
        for (std::size_t k = 1; k <= 8U; ++k) {
            if (have[k] != want[k]) {
                return bad(name + " lacks an item of kind " + num(static_cast<std::int64_t>(k)));
            }
        }
    }
    // ST9
    {
        std::vector<std::int64_t> starts{s.links.front().b};
        for (const db::StructureLinkTableRow& l : s.links) {
            if (l.kind == LINK_BURROW && l.a == 0) {
                starts.push_back(l.b);
            }
        }
        for (const db::StructureLinkTableRow& l : tables.links) {
            if (l.kind == LINK_BURROW && l.to_structure == x.id) {
                starts.push_back(l.to_room);
            }
        }
        for (const db::StructureLinkTableRow& l : s.links) {
            if ((l.state != LINK_LOCKED && l.state != LINK_SEALED) || l.seq == 1 || l.a == 0 || l.b == 0) {
                continue;
            }
            const std::vector<char> seen = reach(s, starts, true, l.a);
            if (seen[static_cast<std::size_t>(l.b)] != 0) {
                return bad(name + " room " + num(l.b) + " is not guarded");
            }
        }
    }
    // ST10
    for (const db::StructureRoomTableRow& r : s.rooms) {
        const db::StructureLevelTableRow* l = s.level(r.level);
        // P6-09d 7.3 step 5: the added rooms of a warren's quarter levels are rough
        const bool added_rough = rich_hold && l != nullptr && l->kind == LEVEL_QUARTER &&
                                 (x.shape == SHAPE_CAVE || x.shape == SHAPE_BURROW);
        const bool rough = l != nullptr && (level_is_rough(x, l->kind) || added_rough) && r.part == 0;
        bool ok = true;
        if (!rough) {
            ok = r.outline.empty();
        } else {
            const std::optional<std::vector<PlanVec>> p = decode_plan_points(r.outline);
            ok = p.has_value() && convex_inside(*p, r);
        }
        if (!ok) {
            return bad(name + " room " + num(r.seq) + " has a bad outline");
        }
    }
    // ST11
    {
        const std::vector<int> tree = structures_detail::tree_links(s.rooms.size(), s.links);
        for (const db::StructureLinkTableRow& l : s.links) {
            const db::StructureRoomTableRow* a = s.room(l.a);
            const db::StructureRoomTableRow* b = s.room(l.b);
            if (((a != nullptr && a->state == ROOM_COLLAPSED) || (b != nullptr && b->state == ROOM_COLLAPSED)) &&
                l.state != LINK_COLLAPSED && l.kind != LINK_BURROW) {
                return bad(name + " item " + num(s.items.empty() ? 0 : s.items.front().seq) + " is cut off");
            }
        }
        for (const db::StructureItemTableRow& it : s.items) {
            std::int64_t at = it.room;
            for (std::size_t guard = 0; at != 0 && guard <= s.rooms.size(); ++guard) {
                const db::StructureRoomTableRow* r = s.room(at);
                const int link = tree[static_cast<std::size_t>(at)];
                if (r == nullptr || r->state == ROOM_COLLAPSED) {
                    return bad(name + " item " + num(it.seq) + " is cut off");
                }
                if (link == 0) {
                    break;
                }
                const db::StructureLinkTableRow& l = s.links[static_cast<std::size_t>(link) - 1U];
                if (l.state == LINK_COLLAPSED) {
                    return bad(name + " item " + num(it.seq) + " is cut off");
                }
                at = structures_detail::tree_parent(l, static_cast<int>(at));
            }
        }
    }
    // ST12
    {
        bool seen_burrow = false;
        std::int64_t way_in = 0;
        for (const db::StructureLinkTableRow& l : s.links) {
            if (l.kind != LINK_BURROW) {
                if (seen_burrow) {
                    return bad(name + " link " + num(l.seq) + " is a bad burrow");
                }
                continue;
            }
            seen_burrow = true;
            bool ok = pre.dug && l.width == 1 && l.state == LINK_OPEN;
            if (l.a == 0) {
                ++way_in;
                ok = ok && way_in == 1 && s.links.front().state == LINK_SEALED;
            }
            const auto end_ok = [&s, &l](std::int64_t seq, bool vault_ok) {
                const db::StructureRoomTableRow* r = s.room(seq);
                if (r == nullptr || r->state == ROOM_COLLAPSED || r->part > 0) {
                    return false;
                }
                if (r->role == ROOM_VAULT && !vault_ok) {
                    return false;
                }
                for (const db::StructureLinkTableRow& k : s.links) {
                    if (k.state == LINK_SEALED && k.kind != LINK_ENTRANCE && k.b == seq && &k != &l) {
                        return false;
                    }
                }
                return true;
            };
            if (ok && l.a != 0) {
                ok = end_ok(l.a, false);
            }
            if (ok && l.b != 0) {
                // the vault of the digger's own unit: its guard is the other end
                bool own_vault = false;
                for (const db::StructureLinkTableRow& k : s.links) {
                    own_vault = own_vault || (k.state == LINK_LOCKED && k.a == l.a && k.b == l.b);
                }
                ok = end_ok(l.b, own_vault);
            }
            if (ok && l.to_structure != 0) {
                const Pre* other = w.pre_of(l.to_structure);
                const std::span<const db::StructureTableRow> all = tables.structures;
                ok = other != nullptr && !other->hold && l.to_structure != x.id && x.plan > 0 &&
                     all[static_cast<std::size_t>(l.to_structure) - 1U].plan == x.plan;
                if (ok) {
                    const std::span<const db::StructureRoomTableRow> rooms = of_structure(tables.rooms, l.to_structure);
                    ok = l.to_room >= 1 && static_cast<std::size_t>(l.to_room) <= rooms.size() &&
                         rooms[static_cast<std::size_t>(l.to_room) - 1U].level == l.to_level;
                }
            }
            if (!ok) {
                return bad(name + " link " + num(l.seq) + " is a bad burrow");
            }
        }
    }
    // ST13
    {
        const bool sealed = s.links.front().state == LINK_SEALED;
        bool ok = sealed == pre.door_sealed;
        if (pre.plain) {  // the burial items are counted by ST8
            ok = ok && s.levels.size() == 1U && s.rooms.size() == 1U;
        }
        if (!ok) {
            return bad(name + " has a bad entrance");
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::string> structure_tables_problem(const StructureTables& t, const StructureCheckWorld& world) {
    // ST0
    if (!world.ran) {
        if (!t.kits.empty() || !t.styles.empty() || !t.diggers.empty() || !t.structures.empty() || !t.sites.empty() ||
            !t.levels.empty() || !t.rooms.empty() || !t.links.empty() || !t.items.empty()) {
            return bad("rows in a world without structures");
        }
        return std::nullopt;
    }
    if (world.inputs == nullptr) {
        return bad("meta differs");
    }
    const StructureInputs& in = *world.inputs;
    {
        std::int64_t which = 0;
        if (!structure_kits_from_rows(t.kits, &which)) {
            return bad("kit " + num(which) + " differs");
        }
        if (!structure_styles_from_rows(t.styles, in.races, &which)) {
            return bad("style " + num(which) + " differs");
        }
        std::pair<std::int64_t, std::int64_t> last{0, 0};
        for (const db::StructureDiggerRow& d : t.diggers) {
            bool found = false;
            if (d.cls == 1) {
                for (const db::MonsterKindRow& r : world.monster_kinds) {
                    found = found || r.id == d.ref;
                }
            } else if (d.cls == 2) {
                for (const db::BeastRow& r : world.beasts) {
                    found = found || r.id == d.ref;
                }
            } else if (d.cls == 3) {
                for (const db::CreatureKindTableRow& r : world.creature_kinds) {
                    found = found || r.id == d.ref;
                }
            }
            if (!found || !(last < std::make_pair(d.cls, d.ref))) {
                return bad("digger " + num(d.cls) + "/" + num(d.ref) + " names no kind");
            }
            last = {d.cls, d.ref};
        }
        if (!world.meta_ok || structures_order_problem(in.tuning)) {
            return bad("meta differs");
        }
    }
    try {
        const World w(in);
        // ST1
        for (std::size_t i = 0; i < t.structures.size(); ++i) {
            const db::StructureTableRow& x = t.structures[i];
            const Pre* p = i < w.pre.size() ? &w.pre[i] : nullptr;
            if (p == nullptr || x.id != p->id || x.type != p->type || x.owner_id != p->owner ||
                x.owner_type != (p->hold ? STRUCTURE_OWNER_SETTLEMENT : STRUCTURE_OWNER_SITE) ||
                x.family != p->kit.k.family) {
                return bad("x" + num(x.id) + " is out of place");
            }
        }
        if (t.structures.size() != w.pre.size()) {
            return bad("x" + num(static_cast<std::int64_t>(t.structures.size()) + 1) + " is out of place");
        }
        // ST2
        {
            const std::vector<db::StructureSiteTableRow> want = structure_classes(in);
            for (std::size_t i = 0; i < std::max(want.size(), t.sites.size()); ++i) {
                if (i >= want.size() || i >= t.sites.size() || !(want[i] == t.sites[i])) {
                    // the first site, in id order, whose row is missing, extra or wrong
                    const std::int64_t site = i >= t.sites.size()   ? want[i].site
                                              : i >= want.size()    ? t.sites[i].site
                                                                    : std::min(want[i].site, t.sites[i].site);
                    return bad("s" + num(site) + " has a bad plan link");
                }
            }
        }
        std::int64_t great = 0, catacombs = 0, burrows = 0;
        std::int64_t over_great = 0;  // L-27: the row that passes great_count, in id order
        bool first_great = false;     // R4-2: the row structures.great names has great 1
        for (const db::StructureTableRow& x : t.structures) {
            great += x.great;
            if (x.great == 1 && great == in.tuning.great_count + 1) {
                over_great = x.id;
            }
            catacombs += x.catacomb;
            first_great = first_great || (x.great == 1 && world.counters.great == x.id);
        }
        for (const db::StructureLinkTableRow& l : t.links) {
            burrows += l.kind == LINK_BURROW ? 1 : 0;
        }
        for (const db::StructureTableRow& x : t.structures) {
            One s;
            s.row = &x;
            s.pre = w.pre_of(x.id);
            s.levels = of_structure(t.levels, x.id);
            s.rooms = of_structure(t.rooms, x.id);
            s.links = of_structure(t.links, x.id);
            s.items = of_structure(t.items, x.id);
            if (const std::optional<std::string> problem = check_one(s, t, w)) {
                return problem;
            }
        }
        // ST3 (R4-2): at most great_count rows, and the one the meta key names among them
        if (over_great != 0) {
            return bad("x" + num(over_great) + " has a bad value");
        }
        if (first_great != (world.counters.great != 0) ||
            (great != 0 && !first_great) || catacombs != world.counters.catacombs) {
            return bad("x" + num(world.counters.great) + " has a bad value");
        }
        if (burrows != world.counters.burrows) {
            return bad("meta differs");
        }
        const auto total = [](std::size_t rows, std::span<const db::StructureTableRow> all, const auto& part) {
            std::size_t n = 0;
            for (const db::StructureTableRow& x : all) {
                n += of_structure(part, x.id).size();
            }
            return n == rows;
        };
        if (!total(t.levels.size(), t.structures, t.levels) || !total(t.rooms.size(), t.structures, t.rooms) ||
            !total(t.links.size(), t.structures, t.links) || !total(t.items.size(), t.structures, t.items)) {
            return bad("x" + num(static_cast<std::int64_t>(t.structures.size()) + 1) + " is out of place");
        }
        // ST14
        if (world.recompute) {
            const StructuresOutput out = derive_structures(in);
            for (std::size_t i = 0; i < out.structures.size(); ++i) {
                const StructureResult& s = out.structures[i];
                const std::int64_t id = s.row.id;
                const auto same = [](const auto& a, const auto& b) {
                    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
                };
                if (!(s.row == t.structures[i]) || !same(s.levels, of_structure(t.levels, id)) ||
                    !same(s.rooms, of_structure(t.rooms, id)) || !same(s.links, of_structure(t.links, id)) ||
                    !same(s.items, of_structure(t.items, id))) {
                    return bad("x" + num(id) + " differs from the rules");
                }
            }
            for (std::size_t i = 0; i < out.sites.size(); ++i) {
                if (i >= t.sites.size() || !(out.sites[i] == t.sites[i])) {
                    return bad("site rows differ at s" + num(out.sites[i].site));
                }
            }
            if (!(out.counters == world.counters)) {
                return bad("meta differs");
            }
        }
    } catch (const FatalError& f) {
        return bad(std::string("the rules cannot read the world: ") + f.what());
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
