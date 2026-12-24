// P6-09 22: the picture of a structure, one panel per level. Integer rules
// only: polygons by cross products at doubled pixel centres, lines by
// Bresenham.

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/derive/structures.hpp"
#include "worldgen/inspect/plan_index.hpp"
#include "worldgen/inspect/structure_index.hpp"

namespace worldgen::inspect {

namespace {

struct Colour {
    std::uint8_t r = 0, g = 0, b = 0;
};

constexpr Colour BACKGROUND{24, 22, 20}, OTHER{60, 56, 52}, RUBBLE{58, 54, 50}, HATCH{110, 104, 96},
    SKY{150, 190, 230}, EDGE{20, 18, 16}, PASSAGE{150, 140, 120}, BURROW{170, 120, 70}, DOOR{240, 230, 200},
    LOCKED{230, 200, 60}, SEALED{200, 40, 40}, COLLAPSED{90, 90, 90}, HIDDEN{120, 70, 160}, WHITE{255, 255, 255},
    SHAFT{120, 200, 255}, RAMP{200, 255, 200}, LABEL{200, 200, 200}, TUNNEL{110, 100, 90};

Colour room_colour(int role) noexcept {
    switch (role) {
        case derive::ROOM_ENTRY:
        case derive::ROOM_JUNCTION: return {150, 140, 120};
        case derive::ROOM_GALLERY: return {135, 128, 118};
        case derive::ROOM_GREAT_HALL: return {200, 170, 90};
        case derive::ROOM_SEAT_HALL: return {140, 40, 40};
        case derive::ROOM_CIVIC_HALL: return {110, 60, 40};
        case derive::ROOM_QUARTER: return {150, 110, 80};
        case derive::ROOM_INHABITANT: return {170, 60, 50};
        case derive::ROOM_VAULT: return {230, 200, 60};
        case derive::ROOM_BURIAL: return {90, 90, 100};
        case derive::ROOM_GATE: return {60, 110, 160};
        case derive::ROOM_ALTAR: return {120, 70, 160};
        case derive::ROOM_BOOK: return {200, 90, 140};
        case derive::ROOM_KEEP: return {30, 110, 110};
        default: return {120, 112, 100};
    }
}

Colour state_colour(int state, Colour open) noexcept {
    switch (state) {
        case derive::LINK_LOCKED: return LOCKED;
        case derive::LINK_SEALED: return SEALED;
        case derive::LINK_COLLAPSED: return COLLAPSED;
        case derive::LINK_HIDDEN: return HIDDEN;
        default: return open;
    }
}

struct Panel {
    StructurePicture* pic = nullptr;
    std::int64_t x0 = 0, w = 0, h = 0;  // the panel's left edge and size in pixels
    std::int64_t u0 = 0, v0 = 0;        // the box's corner in metres
    std::int64_t s = 1;

    void put(std::int64_t x, std::int64_t y, Colour c) const {
        if (x < 0 || y < 0 || x >= w || y >= h) {
            return;
        }
        const auto at = static_cast<std::size_t>((y * pic->width + x0 + x) * 4);
        pic->rgba[at] = c.r;
        pic->rgba[at + 1U] = c.g;
        pic->rgba[at + 2U] = c.b;
        pic->rgba[at + 3U] = 255;
    }
    void square(std::int64_t cx, std::int64_t cy, std::int64_t side, Colour c) const {
        const std::int64_t lo = side / 2;
        for (std::int64_t y = cy - lo; y < cy - lo + side; ++y) {
            for (std::int64_t x = cx - lo; x < cx - lo + side; ++x) {
                put(x, y, c);
            }
        }
    }
    template <class Fn>
    static void line(std::int64_t ax, std::int64_t ay, std::int64_t bx, std::int64_t by, const Fn& fn) {
        const std::int64_t dx = bx > ax ? bx - ax : ax - bx, dy = by > ay ? by - ay : ay - by;
        const std::int64_t sx = ax < bx ? 1 : -1, sy = ay < by ? 1 : -1;
        std::int64_t err = dx - dy, x = ax, y = ay;
        for (;;) {
            fn(x, y);
            if (x == bx && y == by) {
                break;
            }
            const std::int64_t e2 = 2 * err;
            if (e2 > -dy) {
                err -= dy;
                x += sx;
            }
            if (e2 < dx) {
                err += dx;
                y += sy;
            }
        }
    }
    [[nodiscard]] std::int64_t px(std::int64_t u) const noexcept { return (u - u0) * s; }
    [[nodiscard]] std::int64_t py(std::int64_t v) const noexcept { return (v - v0) * s; }
};

struct Shape {
    std::vector<std::array<std::int64_t, 2>> v;  // pixel corners
};

Shape shape_of(const Panel& p, const StructureRoom& r) {
    Shape out;
    if (!r.outline.empty()) {
        for (const PlanPoint& q : r.outline) {
            out.v.push_back({p.px(q.u), p.py(q.v)});
        }
    } else {
        out.v = {{p.px(r.u0), p.py(r.v0)}, {p.px(r.u1), p.py(r.v0)}, {p.px(r.u1), p.py(r.v1)}, {p.px(r.u0), p.py(r.v1)}};
    }
    return out;
}

// Even-odd at the pixel centre, doubled coordinates; a centre on an edge is inside.
bool inside(const Shape& s, std::int64_t x, std::int64_t y) noexcept {
    const std::int64_t cx = 2 * x + 1, cy = 2 * y + 1;
    bool in = false;
    for (std::size_t i = 0; i < s.v.size(); ++i) {
        const std::int64_t ax = 2 * s.v[i][0], ay = 2 * s.v[i][1];
        const std::int64_t bx = 2 * s.v[(i + 1U) % s.v.size()][0], by = 2 * s.v[(i + 1U) % s.v.size()][1];
        const std::int64_t cross = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        if (cross == 0 && cx >= std::min(ax, bx) && cx <= std::max(ax, bx) && cy >= std::min(ay, by) &&
            cy <= std::max(ay, by)) {
            return true;
        }
        if ((ay > cy) != (by > cy)) {
            // the edge crosses the centre's row: left of the crossing?
            const bool up = by > ay;
            if (up ? cross > 0 : cross < 0) {
                in = !in;
            }
        }
    }
    return in;
}

template <class Fn>
void each_pixel(const Panel& p, const Shape& s, const Fn& fn) {
    std::int64_t x0 = p.w, y0 = p.h, x1 = 0, y1 = 0;
    for (const auto& v : s.v) {
        x0 = std::min(x0, v[0]);
        y0 = std::min(y0, v[1]);
        x1 = std::max(x1, v[0]);
        y1 = std::max(y1, v[1]);
    }
    for (std::int64_t y = std::max<std::int64_t>(0, y0); y <= std::min(p.h - 1, y1); ++y) {
        for (std::int64_t x = std::max<std::int64_t>(0, x0); x <= std::min(p.w - 1, x1); ++x) {
            if (inside(s, x, y)) {
                fn(x, y);
            }
        }
    }
}

void outline(const Panel& p, const Shape& s, Colour c) {
    for (std::size_t i = 0; i < s.v.size(); ++i) {
        const auto& a = s.v[i];
        const auto& b = s.v[(i + 1U) % s.v.size()];
        const auto clampx = [&p](std::int64_t x) { return std::min(x, p.w - 1); };
        const auto clampy = [&p](std::int64_t y) { return std::min(y, p.h - 1); };
        Panel::line(clampx(a[0]), clampy(a[1]), clampx(b[0]), clampy(b[1]),
                    [&](std::int64_t x, std::int64_t y) { p.put(x, y, c); });
    }
}

// Round 2 (R2-4): the plan part of a hold's hall or quarter room; nullptr for
// any other room, and when no plan index is given.
const PlanPart* part_of(const PlanIndex* plans, const StructureRow& row, const StructureRoom& r) {
    if (plans == nullptr || row.plan == 0 || r.part <= 0) {
        return nullptr;
    }
    for (const PlanPart& q : plans->parts(row.plan)) {
        if (q.seq == r.part) {
            return q.points.empty() ? nullptr : &q;
        }
    }
    return nullptr;
}

void draw_panel(const Panel& p, const StructureIndex& ix, const StructureRow& row, int level,
                const PlanIndex* plans) {
    const std::span<const StructureRoom> rooms = ix.rooms(row.id);
    const std::int64_t s = p.s;
    for (std::int64_t y = 0; y < p.h; ++y) {
        for (std::int64_t x = 0; x < p.w; ++x) {
            p.put(x, y, BACKGROUND);
        }
    }
    for (const StructureRoom& r : rooms) {
        if (r.level != level) {
            Shape rect;
            rect.v = {{p.px(r.u0), p.py(r.v0)}, {p.px(r.u1), p.py(r.v0)}, {p.px(r.u1), p.py(r.v1)}, {p.px(r.u0), p.py(r.v1)}};
            outline(p, rect, OTHER);
        }
    }
    for (const StructureRoom& r : rooms) {
        if (r.level != level) {
            continue;
        }
        const Colour fill = room_colour(r.role);
        const auto paint = [&](std::int64_t x, std::int64_t y) {
            if (r.state == derive::ROOM_COLLAPSED) {
                p.put(x, y, (x + y) % 4 == 0 ? HATCH : RUBBLE);
            } else if (r.state == derive::ROOM_DAMAGED) {
                p.put(x, y, (x + y) % 6 == 0 ? RUBBLE : fill);
            } else {
                p.put(x, y, fill);
            }
        };
        const PlanPart* part = part_of(plans, row, r);
        if (part != nullptr && (part->kind == derive::PART_TUNNEL || part->points.size() < 3U)) {
            // a gallery: its centre line at its width, like a passage; no edge
            const std::int64_t side = std::max<std::int64_t>(1, std::int64_t{part->width} * s);
            if (part->points.size() == 1U) {
                const std::int64_t lo = side / 2, cx = p.px(part->points[0].u), cy = p.py(part->points[0].v);
                for (std::int64_t y = cy - lo; y < cy - lo + side; ++y) {
                    for (std::int64_t x = cx - lo; x < cx - lo + side; ++x) {
                        paint(x, y);
                    }
                }
            }
            for (std::size_t i = 1; i < part->points.size(); ++i) {
                Panel::line(p.px(part->points[i - 1U].u), p.py(part->points[i - 1U].v), p.px(part->points[i].u),
                            p.py(part->points[i].v), [&](std::int64_t lx, std::int64_t ly) {
                                const std::int64_t lo = side / 2;
                                for (std::int64_t y = ly - lo; y < ly - lo + side; ++y) {
                                    for (std::int64_t x = lx - lo; x < lx - lo + side; ++x) {
                                        paint(x, y);
                                    }
                                }
                            });
            }
            continue;
        }
        Shape shape = shape_of(p, r);
        if (part != nullptr) {
            shape.v.clear();
            for (const PlanPoint& q : part->points) {
                shape.v.push_back({p.px(q.u), p.py(q.v)});
            }
        }
        each_pixel(p, shape, paint);
        outline(p, shape, r.state == derive::ROOM_OPEN ? SKY : EDGE);
    }
    const auto middle = [&](int seq, std::int64_t& x, std::int64_t& y) {
        if (seq < 1 || static_cast<std::size_t>(seq) > rooms.size()) {
            return false;
        }
        const StructureRoom& r = rooms[static_cast<std::size_t>(seq) - 1U];
        // px is linear from the box corner: halve the doubled metre
        x = ((std::int64_t{r.u0} + r.u1 - 2 * p.u0) * s) / 2;
        y = ((std::int64_t{r.v0} + r.v1 - 2 * p.v0) * s) / 2;
        return true;
    };
    for (const StructureLink& l : ix.links(row.id)) {
        const bool burrow = l.kind == derive::LINK_BURROW;
        if (l.kind == derive::LINK_PASSAGE || burrow) {
            const int shown = burrow && l.a == 0 ? l.to_level : l.level;
            if (shown != level || l.points.empty()) {
                continue;
            }
            const std::int64_t side = burrow ? std::max<std::int64_t>(1, s) : std::max<std::int64_t>(1, l.width * s);
            const Colour c = state_colour(l.state, burrow ? BURROW : PASSAGE);
            if (l.points.size() == 1U) {
                p.square(p.px(l.points[0].u), p.py(l.points[0].v), std::max<std::int64_t>(2, s), c);
            }
            // P6-09d r3 16: a blocked join of a hold is dashed
            const bool dashed = !burrow && row.type == derive::ST_HOLD && l.state == derive::LINK_COLLAPSED;
            std::int64_t step = 0;
            for (std::size_t i = 1; i < l.points.size(); ++i) {
                Panel::line(p.px(l.points[i - 1U].u), p.py(l.points[i - 1U].v), p.px(l.points[i].u),
                            p.py(l.points[i].v), [&](std::int64_t x, std::int64_t y) {
                                if (!dashed || (step++ / (3 * s)) % 2 == 0) {
                                    p.square(x, y, side, c);
                                }
                            });
            }
            if (burrow && l.to_structure != 0 && l.points.size() >= 2U) {
                p.square(p.px(l.points[1].u), p.py(l.points[1].v), 2 * s, BURROW);
            }
        } else if (l.kind == derive::LINK_DOOR) {
            if (l.level == level && !l.points.empty()) {
                p.square(p.px(l.points[0].u), p.py(l.points[0].v), std::max<std::int64_t>(2, s),
                         state_colour(l.state, DOOR));
            }
        }
    }
    for (const StructureLink& l : ix.links(row.id)) {
        if (l.kind >= derive::LINK_STAIR && l.kind <= derive::LINK_RAMP) {
            if ((l.level == level || l.to_level == level) && !l.points.empty()) {
                const Colour c = l.kind == derive::LINK_STAIR ? WHITE : (l.kind == derive::LINK_SHAFT ? SHAFT : RAMP);
                p.square(p.px(l.points[0].u), p.py(l.points[0].v), 2 * s, state_colour(l.state, c));
            }
        } else if (l.kind == derive::LINK_ENTRANCE && l.to_level == level && !l.points.empty()) {
            const PlanPoint tip = l.points.back();
            std::int64_t dx = 0, dy = 1;  // pointing in
            if (l.points.size() >= 2U) {
                const std::int64_t du = std::int64_t{tip.u} - l.points.front().u;
                const std::int64_t dv = std::int64_t{tip.v} - l.points.front().v;
                dx = du > 0 ? 1 : (du < 0 ? -1 : 0);
                dy = dx != 0 ? 0 : (dv < 0 ? -1 : 1);
            }
            const Colour c = l.state == derive::LINK_SEALED ? SEALED : WHITE;
            const std::int64_t tx = p.px(tip.u), ty = p.py(tip.v);
            for (std::int64_t d = 0; d < 3 * s; ++d) {
                for (std::int64_t k = -(d / 2); k <= d / 2; ++k) {
                    p.put(tx - dx * d + (dx == 0 ? k : 0), ty - dy * d + (dy == 0 ? k : 0), c);
                }
            }
        }
    }
    for (const StructureLink& l : ix.links(row.id)) {
        if (l.kind != derive::LINK_TUNNEL || l.level != level) {
            continue;
        }
        std::int64_t ax = 0, ay = 0, bx = 0, by = 0;
        if (middle(l.a, ax, ay) && middle(l.b, bx, by)) {
            // P6-09d r3 16: a blocked plan tunnel is dashed, in the collapsed colour
            const bool blocked = l.state == derive::LINK_COLLAPSED;
            std::int64_t step = 0;
            Panel::line(ax, ay, bx, by, [&](std::int64_t x, std::int64_t y) {
                if (!blocked) {
                    p.put(x, y, TUNNEL);
                } else if ((step++ / (2 * s)) % 2 == 0) {
                    p.square(x, y, std::max<std::int64_t>(2, s / 2), COLLAPSED);
                }
            });
        }
    }
    std::vector<int> in_room(rooms.size() + 1U, 0);
    for (const StructureItem& it : ix.items(row.id)) {
        std::int64_t cx = 0, cy = 0;
        if (!middle(it.room, cx, cy) || rooms[static_cast<std::size_t>(it.room) - 1U].level != level) {
            continue;
        }
        cx += 2 * s * in_room[static_cast<std::size_t>(it.room)]++;
        const std::int64_t rad = std::max<std::int64_t>(2, s);  // R2-4: at least 5 px across
        for (std::int64_t y = -rad - 1; y <= rad + 1; ++y) {
            for (std::int64_t x = -rad - 1; x <= rad + 1; ++x) {
                const std::int64_t d2 = x * x + y * y;
                if (d2 <= rad * rad) {
                    p.put(cx + x, cy + y, WHITE);
                } else if (d2 <= (rad + 1) * (rad + 1)) {
                    p.put(cx + x, cy + y, EDGE);
                }
            }
        }
    }
    const std::string label = db::format_i64(level);
    for (std::size_t k = 0; k < label.size(); ++k) {
        const std::array<std::uint8_t, 7> g = plan_font_5x7(label[k]);
        for (std::int64_t y = 0; y < 7; ++y) {
            for (std::int64_t x = 0; x < 5; ++x) {
                if (((g[static_cast<std::size_t>(y)] >> (4 - x)) & 1U) != 0U) {
                    p.put(2 + static_cast<std::int64_t>(k) * 6 + x, 2 + y, LABEL);
                }
            }
        }
    }
}

// The levels drawn, highest first, and the box B in metres (22). False: nothing to draw.
bool frame_of(const StructureIndex& index, std::int64_t id, int level_or_all, std::vector<int>& levels,
              std::array<std::int64_t, 4>& box) {
    if (index.row(id) == nullptr || index.rooms(id).empty()) {
        return false;
    }
    for (const StructureLevel& l : index.levels(id)) {
        if (level_or_all == STRUCTURE_ALL_LEVELS || l.level == level_or_all) {
            levels.push_back(l.level);
        }
    }
    if (levels.empty()) {
        return false;
    }
    std::stable_sort(levels.begin(), levels.end(), [](int a, int b) { return a > b; });
    bool first = true;
    std::int64_t u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    const auto grow = [&](std::int64_t u, std::int64_t v) {
        if (first) {
            u0 = u1 = u;
            v0 = v1 = v;
            first = false;
        }
        u0 = std::min(u0, u);
        v0 = std::min(v0, v);
        u1 = std::max(u1, u);
        v1 = std::max(v1, v);
    };
    for (const StructureRoom& r : index.rooms(id)) {
        grow(r.u0, r.v0);
        grow(r.u1, r.v1);
    }
    for (const StructureLink& l : index.links(id)) {
        for (const PlanPoint& q : l.points) {
            grow(q.u, q.v);
        }
    }
    box = {u0 - 6, v0 - 6, u1 + 6, v1 + 6};
    return true;
}

}  // namespace

int structure_default_scale(const StructureIndex& index, std::int64_t id, int level_or_all) {
    std::vector<int> levels;
    std::array<std::int64_t, 4> box{};
    if (!frame_of(index, id, level_or_all, levels, box)) {
        return MIN_STRUCTURE_SCALE;
    }
    const auto count = static_cast<std::int64_t>(levels.size());
    const std::int64_t du = box[2] - box[0], dv = box[3] - box[1];  // both at least 12
    const std::int64_t by_width = (STRUCTURE_PICTURE_MAX_WIDTH - 8 * (count - 1)) / (du * count);
    const std::int64_t by_height = STRUCTURE_PICTURE_MAX_HEIGHT / dv;
    return static_cast<int>(std::min<std::int64_t>(
        MAX_STRUCTURE_SCALE, std::max<std::int64_t>(MIN_STRUCTURE_SCALE, std::min(by_width, by_height))));
}

StructurePicture render_structure(const StructureIndex& index, std::int64_t id, int level_or_all, int scale,
                                  const PlanIndex* plans) {
    StructurePicture pic;
    const StructureRow* row = index.row(id);
    std::vector<int> levels;
    std::array<std::int64_t, 4> box{};
    if (scale < MIN_STRUCTURE_SCALE || scale > MAX_STRUCTURE_SCALE || !frame_of(index, id, level_or_all, levels, box)) {
        return pic;
    }
    const std::int64_t u0 = box[0], v0 = box[1], u1 = box[2], v1 = box[3];
    const std::int64_t w = (u1 - u0) * scale, h = (v1 - v0) * scale;
    const auto count = static_cast<std::int64_t>(levels.size());
    pic.width = static_cast<int>(w * count + 8 * (count - 1));
    pic.height = static_cast<int>(h);
    pic.rgba.assign(static_cast<std::size_t>(pic.width) * static_cast<std::size_t>(pic.height) * 4U, 0);
    for (std::size_t i = 0; i < pic.rgba.size(); i += 4U) {
        pic.rgba[i + 3U] = 255;
    }
    for (std::size_t i = 0; i < levels.size(); ++i) {
        Panel p;
        p.pic = &pic;
        p.x0 = static_cast<std::int64_t>(i) * (w + 8);
        p.w = w;
        p.h = h;
        p.u0 = u0;
        p.v0 = v0;
        p.s = scale;
        draw_panel(p, index, *row, levels[i], plans);
    }
    return pic;
}

}  // namespace worldgen::inspect
