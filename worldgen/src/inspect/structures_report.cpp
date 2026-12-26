// P6-09 21: the report section [structures] (world report v18; v19 with the
// five hold lines of P6-09d 15).

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/structures.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/structure_index.hpp"

namespace worldgen::inspect {

namespace {

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

template <std::size_t N>
std::string slashed(const std::array<std::int64_t, N>& v, std::size_t first = 0) {
    std::string out;
    for (std::size_t i = first; i < N; ++i) {
        out += (i == first ? "" : "/") + num(v[i]);
    }
    return out;
}

std::int64_t lower_median(std::vector<std::int64_t> v) {
    if (v.empty()) {
        return 0;
    }
    std::stable_sort(v.begin(), v.end());
    return v[(v.size() - 1U) / 2U];
}

}  // namespace

db::Result<std::string> structures_section(const db::WorldReader& world) {
    const std::vector<std::string> stages = world.stages();
    if (std::find(stages.begin(), stages.end(), "structures") == stages.end()) {
        db::Result<StructureIndex> none = StructureIndex::load(world, nullptr);  // ST0
        if (!none.ok()) {
            return none.error();
        }
        return std::string();
    }
    db::Result<history::LoadedHistory> loaded = history::load_history(world);
    if (!loaded.ok()) {
        return loaded.error();
    }
    db::Result<StructureIndex> index = StructureIndex::load(world, &loaded.value());
    if (!index.ok()) {
        return index.error();
    }
    StructureIndex& ix = index.value();
    if (const db::Status verified = ix.verify(world, &loaded.value()); !verified.ok()) {
        return verified.error();
    }
    using namespace derive;
    std::array<std::int64_t, 14> by_type{};
    std::array<std::int64_t, 6> by_family{}, by_state{}, site_roles{}, rooms_by_family{};
    std::array<std::int64_t, 4> holds{}, room_states{}, mines{}, crypts{}, ground{};
    std::array<std::int64_t, 9> links{}, items{};
    std::array<std::int64_t, 5> link_states{}, burrows{};
    std::array<std::int64_t, 3> levels{}, built{};
    std::array<std::int64_t, 2> rooms{}, caverns{}, catacombs{}, bytes{};
    std::array<std::vector<std::int64_t>, 6> counts_by_family;
    std::vector<std::int64_t> counts_rows;
    std::int64_t child_mines = 0, rooms_max = 0, at_plots = 0, on_roads = 0;
    // P6-09d 15
    std::array<std::int64_t, 5> hold_rooms{};
    std::array<std::int64_t, 3> hold_levels{}, hold_fit{}, hold_p50{};
    std::array<std::int64_t, 4> hold_wear{};  // r3: collapsed plan rooms and blocked ways too
    std::array<std::int64_t, 3> hold_shape{}, hold_breaks{}, hold_items{};
    std::array<std::int64_t, 3> hold_joins{};  // r4: joins whose a is not a hub
    std::vector<std::int64_t> hold_counts;
    const bool rich = world.meta("structures.hold_rich").value_or(std::string()) == "1";
    for (const StructureSiteRow& s : ix.site_rows()) {
        if (s.role >= 1 && s.role <= 5) {
            ++site_roles[static_cast<std::size_t>(s.role)];
        }
    }
    for (const StructureRow& r : ix.rows()) {
        const auto family = static_cast<std::size_t>(r.family);
        ++by_type[static_cast<std::size_t>(r.type)];
        ++by_family[family];
        ++by_state[static_cast<std::size_t>(r.state)];
        child_mines += r.parent > 0 ? 1 : 0;
        at_plots += r.part > 0 ? 1 : 0;
        on_roads += r.road > 0 ? 1 : 0;
        const std::int64_t count = ix.room_count(r.id);
        counts_by_family[family].push_back(count);
        if (r.owner_type == STRUCTURE_OWNER_SITE && ix.has_dungeon_row(r.id)) {
            counts_rows.push_back(count);
        }
        rooms_max = std::max(rooms_max, count);
        const std::span<const StructureLevel> ls = ix.levels(r.id);
        const std::span<const StructureRoom> rs = ix.rooms(r.id);
        levels[0] += static_cast<std::int64_t>(ls.size());
        levels[1] += ix.main_levels(r.id);
        levels[2] = std::max(levels[2], static_cast<std::int64_t>(ls.size()));
        std::int64_t delving = 0;
        for (const StructureLevel& l : ls) {
            delving += l.kind == LEVEL_DELVING ? 1 : 0;
        }
        if (r.type == ST_HOLD) {
            ++holds[0];
            holds[1] += !rs.empty() && rs.front().role == ROOM_GREAT_HALL ? 1 : 0;
            // "with quarters on 2 or more levels" (P6-09 21): two distinct
            // levels hold a room of role 6. At 0.59.0 a quarter below level -1
            // implied one on it; with P6-09d's added levels it does not.
            bool any = false, two = false;
            int first_level = 0;
            for (const StructureRoom& room : rs) {
                if (room.role != ROOM_QUARTER) {
                    continue;
                }
                two = two || (any && room.level != first_level);
                if (!any) {
                    any = true;
                    first_level = room.level;
                }
            }
            holds[2] += two ? 1 : 0;
            holds[3] += delving > 0 ? 1 : 0;
            hold_counts.push_back(count);
            for (const StructureLevel& l : ls) {
                if (l.kind != LEVEL_HALL && l.kind != LEVEL_QUARTER) {
                    continue;
                }
                std::int64_t on_level = 0;
                for (const StructureRoom& room : rs) {
                    on_level += room.level == l.level ? 1 : 0;
                    if (room.level != l.level || room.part > 0 || l.kind != LEVEL_QUARTER) {
                        continue;
                    }
                    hold_rooms[2] += room.role == ROOM_CIVIC_HALL ? 1 : 0;
                    hold_rooms[3] += room.role == ROOM_GALLERY ? 1 : 0;
                    hold_rooms[4] +=
                        room.role == ROOM_QUARTER || room.role == ROOM_CHAMBER || room.role == ROOM_VAULT ? 1 : 0;
                    hold_wear[1] += room.state == ROOM_COLLAPSED ? 1 : 0;
                }
                ++hold_levels[0];
                hold_levels[1] += on_level >= 5 ? 1 : 0;
            }
            for (const StructureRoom& room : rs) {
                if (room.part > 0) {
                    ++hold_rooms[0];
                    hold_rooms[1] += rich && room.role == ROOM_QUARTER ? 1 : 0;
                    hold_wear[0] += room.state == ROOM_DAMAGED ? 1 : 0;
                    hold_wear[2] += room.state == ROOM_COLLAPSED ? 1 : 0;
                }
            }
            // P6-09d r3 15: the tree link of a room is the link of smallest
            // seq, no burrow, that joins it to the outside or a room of
            // smaller seq
            const std::span<const StructureLink> hl = ix.links(r.id);
            std::vector<const StructureLink*> tree(rs.size() + 1U, nullptr);
            for (const StructureLink& l : hl) {
                if (l.kind == LINK_BURROW) {
                    continue;
                }
                const auto take = [&tree, &l, &rs](int room, int other, bool outside_ok) {
                    if (room < 1 || static_cast<std::size_t>(room) > rs.size() ||
                        tree[static_cast<std::size_t>(room)] != nullptr) {
                        return;
                    }
                    if ((other == 0 && outside_ok) || (other >= 1 && other < room)) {
                        tree[static_cast<std::size_t>(room)] = &l;
                    }
                };
                take(l.b, l.a, l.kind == LINK_ENTRANCE);
                take(l.a, l.b, false);
            }
            const auto at = [&rs](int seq) -> const StructureRoom* {
                return seq >= 1 && static_cast<std::size_t>(seq) <= rs.size() ? &rs[static_cast<std::size_t>(seq) - 1U]
                                                                             : nullptr;
            };
            bool broken = false;
            std::vector<int> hub_levels, turn_levels;
            for (const StructureRoom& room : rs) {
                broken = broken || room.state == ROOM_COLLAPSED;
                const StructureLink* l = tree[static_cast<std::size_t>(room.seq)];
                const StructureRoom* other = l != nullptr ? at(l->a == room.seq ? l->b : l->a) : nullptr;
                if (l != nullptr && l->state == LINK_COLLAPSED && room.state != ROOM_COLLAPSED &&
                    (other == nullptr || other->state != ROOM_COLLAPSED)) {
                    ++hold_wear[3];
                    broken = true;
                }
                bool quarter_level = false;
                for (const StructureLevel& lv : ls) {
                    quarter_level = quarter_level || (lv.level == room.level && lv.kind == LEVEL_QUARTER);
                }
                if (quarter_level && room.part == 0 && room.role == ROOM_CIVIC_HALL) {
                    hub_levels.push_back(room.level);
                }
                if (quarter_level && room.part == 0 && room.role == ROOM_GALLERY && other != nullptr &&
                    other->part == 0 && other->role == ROOM_GALLERY) {
                    turn_levels.push_back(room.level);
                }
                if (room.part > 0 && room.level < -1 && other != nullptr && other->seq == 1) {
                    ++hold_joins[1];
                }
                if (room.part > 0 && l != nullptr && l->kind == LINK_PASSAGE && other != nullptr) {
                    bool other_quarter = false;
                    for (const StructureLevel& lv : ls) {
                        other_quarter = other_quarter || (lv.level == other->level && lv.kind == LEVEL_QUARTER);
                    }
                    if (!(other_quarter && other->part == 0 && other->role == ROOM_CIVIC_HALL)) {
                        ++hold_joins[2];
                    }
                }
            }
            for (const int level : hub_levels) {
                ++hold_shape[0];
                hold_shape[1] += std::find(turn_levels.begin(), turn_levels.end(), level) != turn_levels.end() ? 1 : 0;
            }
            if (r.decay >= 2) {
                ++hold_breaks[0];
                hold_breaks[1] += broken ? 1 : 0;
            }
            const std::span<const StructureItem> hi = ix.items(r.id);
            hold_items[0] += hi.empty() ? 0 : 1;
            for (const StructureItem& it : hi) {
                hold_items[1] += it.kind == ITEM_BOOK || it.kind == ITEM_CHRONICLE ? 1 : 0;
            }
        }
        if (r.family == FAMILY_BUILT) {
            built[0] += static_cast<std::int64_t>(ls.size());
            built[1] += static_cast<std::int64_t>(rs.size());
            built[2] += r.storeys_lost;
        }
        if (r.catacomb == 1) {
            catacombs[1] = std::max<std::int64_t>(catacombs[1], ix.main_levels(r.id));
        }
        std::int64_t burials = 0;
        for (const StructureRoom& room : rs) {
            ++rooms[0];
            rooms[1] += room.part > 0 ? 1 : 0;
            ++rooms_by_family[family];
            ++room_states[static_cast<std::size_t>(room.state)];
            mines[0] += room.role == ROOM_JUNCTION ? 1 : 0;
            mines[1] += room.role == ROOM_WORKING ? 1 : 0;
            caverns[0] += !room.outline.empty() ? 1 : 0;
            crypts[0] += room.role == ROOM_GALLERY ? 1 : 0;
            crypts[1] += room.role == ROOM_BURIAL ? 1 : 0;
            crypts[2] += room.role == ROOM_NICHE ? 1 : 0;
            burials += room.role == ROOM_BURIAL ? 1 : 0;
        }
        if (r.family == FAMILY_CRYPT && rs.size() == 1U && burials == 1) {
            ++crypts[3];
        }
        bool any_burrow = false;
        for (const StructureLink& l : ix.links(r.id)) {
            ++links[static_cast<std::size_t>(l.kind)];
            ++link_states[static_cast<std::size_t>(l.state)];
            if (l.kind == LINK_PASSAGE) {
                caverns[1] += l.points.size() > 2U ? 1 : 0;
                if (l.b >= 1 && static_cast<std::size_t>(l.b) <= rs.size() &&
                    rs[static_cast<std::size_t>(l.b) - 1U].role == ROOM_WORKING) {
                    ++mines[2];
                }
                if (r.family == FAMILY_MINE || r.family == FAMILY_HOLD) {
                    for (std::size_t i = 1; i < l.points.size(); ++i) {
                        const std::int64_t du = std::int64_t{l.points[i].u} - l.points[i - 1U].u;
                        const std::int64_t dv = std::int64_t{l.points[i].v} - l.points[i - 1U].v;
                        mines[3] += (du < 0 ? -du : du) + (dv < 0 ? -dv : dv);
                    }
                }
            }
            if (l.kind == LINK_BURROW) {
                any_burrow = true;
                if (l.to_structure != 0) {
                    ++burrows[3];
                } else if (l.a == 0) {
                    ++burrows[0];
                } else if (l.b >= 1 && static_cast<std::size_t>(l.b) <= rs.size() &&
                           rs[static_cast<std::size_t>(l.b) - 1U].role == ROOM_VAULT) {
                    ++burrows[1];
                } else {
                    ++burrows[2];
                }
            }
        }
        burrows[4] += any_burrow ? 1 : 0;
        for (const StructureItem& it : ix.items(r.id)) {
            ++items[static_cast<std::size_t>(it.kind)];
        }
    }
    {
        db::Result<std::vector<db::StructureLinkTableRow>> raw = db::read_structure_link_rows(world);
        if (!raw.ok()) {
            return raw.error();
        }
        for (const db::StructureLinkTableRow& l : raw.value()) {
            bytes[0] += static_cast<std::int64_t>(l.points.size());
        }
        db::Result<std::vector<db::StructureRoomTableRow>> rooms_raw = db::read_structure_room_rows(world);
        if (!rooms_raw.ok()) {
            return rooms_raw.error();
        }
        for (const db::StructureRoomTableRow& r : rooms_raw.value()) {
            bytes[1] += static_cast<std::int64_t>(r.outline.size());
        }
    }
    const StructuresCounters& c = ix.counters();
    catacombs[0] = c.catacombs;
    ground = {c.entry_unplaced, c.threshold_wet, c.ground_relaxed, c.burrow_unplaced};
    std::array<std::int64_t, 6> p50{};
    for (std::size_t f = 1; f <= 5U; ++f) {
        p50[f] = lower_median(counts_by_family[f]);
    }
    std::string out = "[structures]\n";
    out += "structures = " + num(static_cast<std::int64_t>(ix.rows().size())) + "\n";
    out += "by_type = " + slashed(by_type, 1) + "\n";
    out += "by_family = " + slashed(by_family, 1) + "\n";
    out += "by_state = " + slashed(by_state, 1) + "\n";
    out += "sites = " + slashed(site_roles, 1) + "\n";
    out += "holds = " + slashed(holds) + "\n";
    out += "child_mines = " + num(child_mines) + "\n";
    hold_levels[2] = c.hold_bare;
    hold_fit = {c.hold_sunk, c.hold_unroomed, c.hold_floored};
    if (!hold_counts.empty()) {
        hold_p50 = {lower_median(hold_counts), *std::min_element(hold_counts.begin(), hold_counts.end()),
                    *std::max_element(hold_counts.begin(), hold_counts.end())};
    }
    out += "hold_rooms = " + slashed(hold_rooms) + "\n";
    out += "hold_levels = " + slashed(hold_levels) + "\n";
    out += "hold_fit = " + slashed(hold_fit) + "\n";
    out += "hold_rooms_p50 = " + slashed(hold_p50) + "\n";
    out += "hold_wear = " + slashed(hold_wear) + "\n";
    hold_shape[2] = c.hold_cellar_levels;
    hold_joins[0] = c.hold_joined;
    hold_breaks[2] = c.hold_wear_floor;
    hold_items[2] = c.hold_strongrooms;
    out += "hold_shape = " + slashed(hold_shape) + "\n";
    out += "hold_joins = " + slashed(hold_joins) + "\n";
    out += "hold_breaks = " + slashed(hold_breaks) + "\n";
    out += "hold_items = " + slashed(hold_items) + "\n";
    out += "levels = " + slashed(levels) + "\n";
    out += "rooms = " + slashed(rooms) + "\n";
    out += "rooms_by_family = " + slashed(rooms_by_family, 1) + "\n";
    out += "rooms_p50_by_family = " + slashed(p50, 1) + "\n";
    out += "rooms_p50 = " + num(lower_median(counts_rows)) + "\n";
    out += "rooms_max = " + num(rooms_max) + "\n";
    out += "built = " + slashed(built) + "\n";
    out += "mines = " + slashed(mines) + "\n";
    out += "caverns = " + slashed(caverns) + "\n";
    out += "crypts = " + slashed(crypts) + "\n";
    out += "catacombs = " + slashed(catacombs) + "\n";
    out += "room_states = " + slashed(room_states) + "\n";
    out += "links = " + slashed(links, 1) + "\n";
    out += "link_states = " + slashed(link_states) + "\n";
    out += "burrows = " + slashed(burrows) + "\n";
    out += "items = " + slashed(items, 1) + "\n";
    out += "at_plots = " + num(at_plots) + "\n";
    out += "on_roads = " + num(on_roads) + "\n";
    {
        // R4-2: every great dungeon, the first (structures.great) first, the others by id
        std::string great = num(c.great);
        for (const StructureRow& x : ix.rows()) {
            if (x.great == 1 && x.id != c.great) {
                great += "/" + num(x.id);
            }
        }
        out += "great = " + great + "\n";
    }
    out += "rooms_dropped = " + num(c.rooms_dropped) + "\n";
    out += "frontier = " + num(c.frontier) + "\n";
    out += "ground = " + slashed(ground) + "\n";
    out += "unplanned = " + num(c.unplanned) + "\n";
    out += "point_bytes = " + slashed(bytes) + "\n";
    return out;
}

}  // namespace worldgen::inspect
