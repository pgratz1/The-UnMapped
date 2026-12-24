// P6-09 5, 7.1 to 7.4, 7.8, 7.9, 8, 9.1: the maker of one structure: levels,
// rooms attached to rooms, specials and units, the cavern family, loops, the
// ways between levels and the assembly of the rows (12.5).

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "structures_internal.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sites.hpp"

namespace worldgen::derive::structures_detail {

namespace {

std::uint64_t u(std::int64_t v) noexcept {
    return static_cast<std::uint64_t>(v);
}

// The shared wall run of two touching rectangles: the side of b seen from a
// and the m of 7.3; nullopt when they share no run of a step.
std::optional<std::pair<int, std::int64_t>> shared_run(const Rect& a, const Rect& b) noexcept {
    const std::int64_t rl = std::max(a.r0, b.r0), rh = std::min(a.r1, b.r1);
    const std::int64_t fl = std::max(a.f0, b.f0), fh = std::min(a.f1, b.f1);
    if (rh - rl >= 1) {
        if (a.f1 == b.f0) {
            return std::make_pair(0, plan_div(rl + rh - 1, 2));
        }
        if (b.f1 == a.f0) {
            return std::make_pair(2, plan_div(rl + rh - 1, 2));
        }
    }
    if (fh - fl >= 1) {
        if (a.r1 == b.r0) {
            return std::make_pair(1, plan_div(fl + fh - 1, 2));
        }
        if (b.r1 == a.r0) {
            return std::make_pair(3, plan_div(fl + fh - 1, 2));
        }
    }
    return std::nullopt;
}

// The point of a door or passage on p's wall (local metres).
PlanVec wall_point(const Rect& p, int sigma, std::int64_t m) noexcept {
    switch (sigma) {
        case 0: return PlanVec{2 * p.f1, 2 * m + 1};
        case 2: return PlanVec{2 * p.f0, 2 * m + 1};
        case 1: return PlanVec{2 * m + 1, 2 * p.r1};
        default: return PlanVec{2 * m + 1, 2 * p.r0};
    }
}

}  // namespace

Maker::Maker(World& world, const Pre& pre, const std::vector<StructureResult>& done)
    : w_(world), p_(pre), done_(done), k_(pre.kit) {}

std::uint64_t Maker::ds(std::int64_t b, std::int64_t k) const noexcept {
    return history::draw(w_.ks, u(p_.w), u(p_.kappa), u(b), u(k));
}
std::uint64_t Maker::dg(std::int64_t b, std::int64_t k) const noexcept {
    return history::draw(w_.kg, u(p_.w), u(p_.kappa), u(b), u(k));
}
std::uint64_t Maker::dw(std::int64_t dw0, std::int64_t b, std::int64_t k) const noexcept {
    return history::draw(w_.kw, u(p_.w + dw0), u(p_.kappa), u(b), u(k));
}
std::uint64_t Maker::dr(std::int64_t dw0, std::int64_t b, std::int64_t k) const noexcept {
    return history::draw(w_.ko, u(p_.w + dw0), u(p_.kappa), u(b), u(k));
}

StructureResult Maker::make() {
    row_ = db::StructureTableRow{};
    if (p_.hold) {
        entrance_hold();
        make_hold();
    } else {
        if (p_.at_plot) {
            entrance_plot();
        } else {
            entrance_wild();
        }
        make_site();
    }
    assemble();
    items();
    wear();
    burrows();
    fill_row();
    return result();
}

// --- levels ----------------------------------------------------------------------------------------------

int Maker::level_kind(int ordinal, int index) const noexcept {
    if (p_.type == ST_MINE) {
        return ordinal == 1 ? LEVEL_ADIT : LEVEL_WORKING;
    }
    if (k_.k.family == FAMILY_CAVERN) {
        return LEVEL_CAVE;
    }
    if (k_.shape == SHAPE_MOUND) {
        return LEVEL_MOUND;
    }
    if (k_.k.family == FAMILY_CRYPT) {
        return LEVEL_CRYPT;
    }
    if (index == 0 && k_.k.yard > 0) {
        return LEVEL_GROUND;
    }
    return LEVEL_CELLAR;
}

bool Maker::rough_family(int family) const noexcept {
    if (family == FAMILY_CAVERN) {
        return true;
    }
    return (family == FAMILY_MINE || family == FAMILY_CRYPT || family == FAMILY_HOLD) &&
           (k_.shape == SHAPE_CAVE || k_.shape == SHAPE_BURROW);
}

Level& Maker::add_level(int index, int ordinal, int kind, int family, std::int64_t event, bool rough) {
    if (index < -32 || index > 31) {
        fail("structure " + db::format_i64(p_.id) + ": a level outside -32 .. 31");
    }
    Level l;
    l.index = index;
    l.ordinal = ordinal;
    l.kind = kind;
    l.family = family;
    l.event = event;
    l.rough = rough;
    l.order = static_cast<int>(levels_.size());
    levels_.push_back(std::move(l));
    return levels_.back();
}

Level* Maker::level_at(int index) noexcept {
    for (Level& l : levels_) {
        if (l.index == index) {
            return &l;
        }
    }
    return nullptr;
}

// --- rooms ---------------------------------------------------------------------------------------------

std::pair<std::int64_t, std::int64_t> Maker::size_of(const Level& l, int idx, bool main) const {
    const std::int64_t lo = main ? k_.k.main_min : k_.k.room_min;
    const std::int64_t hi = std::max(lo, main ? k_.k.main_max : k_.k.room_max);
    const std::int64_t b = key(l, idx);
    return {k_.sc(lo + pick_i(ds(b, 0), hi - lo + 1)), k_.sc(lo + pick_i(ds(b, 1), hi - lo + 1))};
}

int Maker::add_room(Level& l, int idx, const Rect& r, int role, bool special, int parent) {
    Room room;
    room.level = l.index;
    room.idx = idx;
    room.r = r;
    room.role = role;
    room.special = special;
    room.parent = parent;
    if (parent != 0 && this->room(parent).level == l.index) {
        room.depth = this->room(parent).depth + 1;
    }
    if (l.rough) {
        const std::int64_t b = key(l, idx);
        const std::int64_t lf = 2 * r.wf(), lr = 2 * r.wr();
        const std::int64_t bound = std::max<std::int64_t>(1, std::min(lf, lr) / 3);  // round 2, R2-3
        std::array<std::int64_t, 8> cuts{};
        for (int c = 0; c < 4; ++c) {
            cuts[static_cast<std::size_t>(2 * c)] = 1 + pick_i(dr(0, b, 2 * c), bound);
            cuts[static_cast<std::size_t>(2 * c + 1)] =
                1 + pick_i(dr(0, b, 2 * c + 1), bound);
        }
        for (const PlanVec& q : structure_outline(2 * r.f0, 2 * r.r0, 2 * r.f1, 2 * r.r1, cuts)) {
            room.outline.push_back(plan_of(q.x, q.y));
        }
    }
    rooms_.push_back(std::move(room));
    const int seq = static_cast<int>(rooms_.size());
    l.rooms.push_back(seq);
    return seq;
}

PlanVec Maker::middle(const Room& r) const noexcept {
    return PlanVec{r.r.f0 + r.r.f1, r.r.r0 + r.r.r1};
}

std::array<std::int64_t, 4> Maker::stored_rect(const Room& r) const noexcept {
    return r.boxed ? r.box : structure_room_rect(en_, facing_, r.r);
}

Try Maker::attach(const Rect& p, std::int64_t wf, std::int64_t wr, int sigma, std::int64_t gamma,
                  std::int64_t s) noexcept {
    Try t;
    t.sigma = sigma;
    t.gamma = gamma;
    Rect c;
    if (sigma == 0 || sigma == 2) {
        c.f0 = sigma == 0 ? p.f1 + gamma : p.f0 - gamma - wf;
        c.r0 = p.r0 + s;
    } else {
        c.r0 = sigma == 1 ? p.r1 + gamma : p.r0 - gamma - wr;
        c.f0 = p.f0 + s;
    }
    c.f1 = c.f0 + wf;
    c.r1 = c.r0 + wr;
    t.c = c;
    if (sigma == 0 || sigma == 2) {
        t.m = plan_div(std::max(p.r0, c.r0) + std::min(p.r1, c.r1) - 1, 2);
        if (gamma > 0) {
            t.corridor = sigma == 0 ? Rect{p.f1, t.m, c.f0, t.m + 1} : Rect{c.f1, t.m, p.f0, t.m + 1};
        }
    } else {
        t.m = plan_div(std::max(p.f0, c.f0) + std::min(p.f1, c.f1) - 1, 2);
        if (gamma > 0) {
            t.corridor = sigma == 1 ? Rect{t.m, p.r1, t.m + 1, c.r0} : Rect{t.m, c.r1, t.m + 1, p.r0};
        }
    }
    return t;
}

std::pair<std::int64_t, std::int64_t> Maker::slide_range(const Rect& p, std::int64_t wf, std::int64_t wr,
                                                         int sigma) noexcept {
    return sigma == 0 || sigma == 2 ? std::make_pair(1 - wr, p.wr() - 1) : std::make_pair(1 - wf, p.wf() - 1);
}

bool Maker::fits(const Level& l, const Rect& c, const std::optional<Rect>& corridor, bool extent) const {
    for (const int s : l.rooms) {
        const Rect& r = room(s).r;
        if (overlap(c, r) || (corridor && overlap(*corridor, r))) {
            return false;
        }
    }
    for (const Rect& r : l.corridors) {
        if (overlap(c, r) || (corridor && overlap(*corridor, r))) {
            return false;
        }
    }
    if (extent && k_.k.extent > 0 && l.entry != 0) {
        const Rect& e = room(l.entry).r;
        const std::int64_t x = k_.sc(k_.k.extent);
        if (c.f0 < e.f0 - x || c.f1 > e.f1 + x || c.r0 < e.r0 - x || c.r1 > e.r1 + x) {
            return false;
        }
    }
    if (l.entrance && (c.f0 < 0 || (corridor && corridor->f0 < 0))) {
        return false;
    }
    return true;
}

Link& Maker::add_link(int kind, int state, int level, int to_level, int a, int b,
                      std::array<std::int64_t, 4> order) {
    Link l;
    l.kind = kind;
    l.state = state;
    l.level = level;
    l.to_level = to_level;
    l.a = a;
    l.b = b;
    l.width = static_cast<int>(2 * k_.sc(1));
    l.order = order;
    l.order[3] = l.order[3] * 65536 + link_n_++;  // the order laid breaks every tie
    links_.push_back(std::move(l));
    return links_.back();
}

// 7.3: the tree link of c from p.
void Maker::join(Level& l, int p, int c, const Try& t, int state, bool wind) {
    const Rect pr = room(p).r, cr = room(c).r;
    Link& link =
        add_link(t.gamma == 0 ? LINK_DOOR : LINK_PASSAGE, state, l.index, l.index, p, c, {1, l.order, 0, c});
    link.tree = c;
    const PlanVec a = wall_point(pr, t.sigma, t.m);
    link.pts.push_back(plan_of(a.x, a.y));
    if (t.gamma > 0) {
        if (wind) {
            const std::int64_t q = structure_winding_spacing(t.gamma);
            const std::int64_t b = key(l, room(c).idx);
            const PlanVec dir = t.sigma == 0   ? PlanVec{1, 0}
                                : t.sigma == 2 ? PlanVec{-1, 0}
                                : t.sigma == 1 ? PlanVec{0, 1}
                                               : PlanVec{0, -1};
            for (std::int64_t j = 1; j <= structure_winding_points(t.gamma); ++j) {
                const std::int64_t lateral = 2 * t.m + 1 + pick_i(dr(0, b, 8 + j), 3) - 1;
                const std::int64_t along = 2 * q * j;
                const PlanVec at = dir.x != 0 ? PlanVec{a.x + dir.x * along, lateral}
                                              : PlanVec{lateral, a.y + dir.y * along};
                link.pts.push_back(plan_of(at.x, at.y));
            }
        }
        const PlanVec z = wall_point(cr, (t.sigma + 2) % 4, t.m);
        link.pts.push_back(plan_of(z.x, z.y));
        l.corridors.push_back(*t.corridor);
    }
}

// A door between two touching rooms (a unit's door, a loop).
void Maker::door_between(Level& l, int a, int b, int state, bool loop) {
    const std::optional<std::pair<int, std::int64_t>> run = shared_run(room(a).r, room(b).r);
    Link& link = add_link(LINK_DOOR, state, l.index, l.index, a, b,
                          loop ? std::array<std::int64_t, 4>{1, l.order, 1, 0}
                               : std::array<std::int64_t, 4>{1, l.order, 0, b});
    link.loop = loop;
    if (!loop) {
        link.tree = b;
    }
    const PlanVec at = run ? wall_point(room(a).r, run->first, run->second) : middle(room(b));
    link.pts.push_back(plan_of(at.x, at.y));
}

// 7.2
int Maker::entry_room(Level& l, const std::optional<PlanVec>& from, bool main, int role) {
    const int idx = l.next_i++;
    const auto [wf, wr] = size_of(l, idx, main);
    Rect r;
    if (from) {
        r.f0 = plan_div(from->x - wf + 1, 2);
        r.r0 = plan_div(from->y - wr + 1, 2);
    } else {
        r.f0 = 0;
        r.r0 = -(wr / 2);
    }
    r.f1 = r.f0 + wf;
    r.r1 = r.r0 + wr;
    const int seq = add_room(l, idx, r, role, role == ROOM_BURIAL, 0);
    l.entry = seq;
    return seq;
}

void Maker::entrance_link() {
    int state = LINK_OPEN;
    if (p_.door_sealed) {
        state = LINK_SEALED;
    } else if (k_.k.hidden == 1 && p_.state == STATE_IN_USE) {
        state = LINK_HIDDEN;
    }
    Link& link = add_link(LINK_ENTRANCE, state, base_, base_ + top_, 0, 1, {0, 0, 0, 0});
    link.tree = 1;
    link.pts.push_back(plan_of(-w_.in.tuning.threshold_m, 1));
    link.pts.push_back(plan_of(0, 1));
}

// 8
std::pair<int, PlanVec> Maker::descent_of(const Level& l) const {
    int r = 0;
    switch (l.family) {
        case FAMILY_BUILT: r = l.inhabitant != 0 ? l.inhabitant : l.far_leaf; break;
        case FAMILY_MINE:
        case FAMILY_HOLD: r = l.station; break;
        case FAMILY_CAVERN:
            r = l.inhabitant;
            if (r == 0) {
                for (const int s : l.rooms) {
                    const Room& c = room(s);
                    if (c.role == ROOM_VAULT) {
                        continue;
                    }
                    if (r == 0 || c.r.f1 > room(r).r.f1 || (c.r.f1 == room(r).r.f1 && c.idx < room(r).idx)) {
                        r = s;
                    }
                }
            }
            break;
        default:
            r = l.inhabitant;
            if (r == 0 && l.spine != 0) {
                const Rect& g = room(l.spine).r;
                return {l.spine, PlanVec{2 * g.f1 - 1, g.r0 + g.r1}};
            }
            break;
    }
    if (r == 0) {
        r = l.entry;
    }
    return {r, middle(room(r))};
}

void Maker::descend(Level& upper, int room_seq, PlanVec point, Level& lower) {
    const bool adjacent = upper.index - lower.index == 1;
    const int kind = !adjacent ? LINK_SHAFT : (k_.descent == 1 ? LINK_STAIR : (k_.descent == 2 ? LINK_SHAFT : LINK_RAMP));
    Link& link = add_link(kind, LINK_OPEN, upper.index, lower.index, room_seq, lower.entry, {1, upper.order, 2, 0});
    link.tree = lower.entry;
    link.pts.push_back(plan_of(point.x, point.y));
    room(lower.entry).parent = room_seq;
}

std::int64_t Maker::count_of(const Level& l) const {
    if (p_.great) {
        return k_.k.count_max + w_.in.tuning.great_add;
    }
    return k_.k.count_min +
           pick_i(ds(4096 * lambda(l.index) + 4095, 0), std::max<std::int64_t>(1, k_.k.count_max - k_.k.count_min + 1));
}

SiteRooms& Maker::rooms_of(std::int64_t site) {
    for (SiteRooms& s : site_rooms_) {
        if (s.site == site) {
            return s;
        }
    }
    site_rooms_.push_back(SiteRooms{site, 0, 0, 0, 0, 0});
    return site_rooms_.back();
}

void Maker::note_special(const Spec& s, int guard, int far_room) {
    SiteRooms& sr = rooms_of(s.owner);
    switch (s.role) {
        case ROOM_INHABITANT: sr.inhabitant = guard; break;
        case ROOM_BURIAL: sr.burial = guard; break;
        case ROOM_GATE: sr.gate = guard; break;
        case ROOM_VAULT: sr.vault = guard; break;
        default: break;
    }
    if (far_room != 0) {
        if (s.far_role == ROOM_VAULT) {
            sr.vault = far_room;
        } else {
            sr.horror = far_room;
        }
    }
    if (s.role == ROOM_INHABITANT) {
        if (Level* l = level_at(room(guard).level)) {
            l->inhabitant = guard;
        }
    }
}

// 9.1, 9.2 (types 10 and 12): the specials of ordinal o of a site-owned structure.
std::vector<Spec> Maker::specials(int o) const {
    std::vector<Spec> out;
    if (p_.hold || p_.type == ST_NECROPOLIS) {
        return out;
    }
    const std::int64_t x = p_.owner;
    const int t = p_.levels;
    const bool tomb = p_.type == ST_TOMB || p_.type == ST_BARROW;
    const int rule = 0;
    Spec burial;
    burial.role = ROOM_BURIAL;
    burial.owner = x;
    burial.rule = rule;
    if (w_.dungeon(x) == nullptr) {
        if (tomb && o == t) {
            out.push_back(burial);
        }
        return out;
    }
    const Occupant q = w_.occupant(x);
    const bool sealed = q.type == 3;
    const bool live = q.type != 0 && !sealed;
    const bool vault = w_.vault_needed(x);
    Spec gate;
    gate.role = ROOM_GATE;
    gate.owner = x;
    gate.unit = true;
    gate.far_role = ROOM_INHABITANT;
    gate.far_main = true;
    gate.door = LINK_SEALED;
    Spec lone;
    lone.role = ROOM_VAULT;
    lone.main = false;
    lone.owner = x;
    if (tomb) {
        if (o == t) {
            if (vault && !sealed) {
                burial.unit = true;
                burial.door = live ? LINK_LOCKED : LINK_OPEN;
            }
            out.push_back(burial);
            if (sealed) {
                out.push_back(gate);
            }
        }
        return out;
    }
    const int i = (k_.k.inhabitant_last == 1 || t <= 2 || sealed) ? t : t - 1;
    if (live) {
        if (o == i) {
            Spec s;
            s.owner = x;
            if (i == t && vault) {
                s.unit = true;
                s.door = LINK_LOCKED;
            }
            out.push_back(s);
        }
        if (i < t && o == t && vault) {
            out.push_back(lone);
        }
    } else if (sealed) {
        if (o == t) {
            out.push_back(gate);
        }
    } else if (vault && o == t) {
        out.push_back(lone);
    }
    return out;
}

// The parent of a special by its rule: 0 when the level has none.
int Maker::deep_room(const Level& l, bool galleries) const {
    int best = 0;
    for (const int s : l.rooms) {
        const Room& c = room(s);
        if (galleries ? c.role != ROOM_GALLERY : c.special) {
            continue;
        }
        if (best == 0) {
            best = s;
            continue;
        }
        const Room& b = room(best);
        if (c.depth > b.depth || (c.depth == b.depth && (c.r.f1 > b.r.f1 || (c.r.f1 == b.r.f1 && c.idx < b.idx)))) {
            best = s;
        }
    }
    return best;
}

// 7.4, 7.6 step 5, 7.7 step 4: a special or a unit by attempts, else the frontier.
bool Maker::place_special(Level& l, const Spec& s) {
    const StructuresTuning& t = w_.in.tuning;
    const int gi = l.next_i++;
    const int fi = s.unit ? l.next_i++ : -1;
    const std::int64_t v = k_.sc(k_.k.vault);
    const std::pair<std::int64_t, std::int64_t> gs = s.main ? size_of(l, gi, true) : std::make_pair(v, v);
    const std::pair<std::int64_t, std::int64_t> fs =
        !s.unit ? std::make_pair<std::int64_t, std::int64_t>(0, 0) : (s.far_main ? size_of(l, fi, true) : std::make_pair(v, v));
    const std::int64_t b = key(l, gi);
    const std::int64_t gap_n = std::max<std::int64_t>(1, k_.k.gap_max - k_.k.gap_min + 1);
    const auto far_rect = [&](const Rect& g, int sigma) {
        Rect f;
        if (sigma == 0 || sigma == 2) {
            const std::int64_t lat = std::min(fs.second, g.wr());
            f.f0 = sigma == 0 ? g.f1 : g.f0 - fs.first;
            f.f1 = f.f0 + fs.first;
            f.r0 = g.r0 + (g.wr() - lat) / 2;
            f.r1 = f.r0 + lat;
        } else {
            const std::int64_t lat = std::min(fs.first, g.wf());
            f.r0 = sigma == 1 ? g.r1 : g.r0 - fs.second;
            f.r1 = f.r0 + fs.second;
            f.f0 = g.f0 + (g.wf() - lat) / 2;
            f.f1 = f.f0 + lat;
        }
        return f;
    };
    const auto place = [&](int parent, const Try& tr) {
        const int g = add_room(l, gi, tr.c, s.role, true, parent);
        room(g).site = s.site;
        join(l, parent, g, tr, LINK_OPEN, l.rough);
        int f = 0;
        if (s.unit) {
            f = add_room(l, fi, far_rect(tr.c, tr.sigma), s.far_role, true, g);
            room(f).far = true;
            door_between(l, g, f, s.door, false);
        }
        note_special(s, g, f);
    };
    const bool mine = l.family == FAMILY_MINE || l.family == FAMILY_HOLD;
    const bool crypt = l.family == FAMILY_CRYPT;
    std::vector<int> pool;
    for (const int r : l.rooms) {
        if (crypt ? room(r).role == ROOM_GALLERY : !room(r).special) {
            pool.push_back(r);
        }
    }
    for (std::int64_t a = 0; a < t.attempts; ++a) {
        int parent = 0;
        if (mine) {
            parent = l.junctions.empty() ? 0 : l.junctions.back();
        } else if (s.rule == 0) {
            parent = deep_room(l, crypt);
        } else if (!pool.empty()) {
            parent = pool[static_cast<std::size_t>(pick_i(dg(b, 8 * a + 1), static_cast<std::int64_t>(pool.size())))];
        }
        if (parent == 0) {
            break;
        }
        const Rect& pr = room(parent).r;
        Try tr;
        if (mine) {
            const std::int64_t gamma = k_.sc(k_.k.gap_min + pick_i(dg(b, 8 * a + 3), gap_n));
            tr = attach(pr, gs.first, gs.second, 0, gamma, plan_div(pr.wr() - gs.second, 2));
        } else {
            const int sigma = static_cast<int>(pick_i(dg(b, 8 * a + 2), 4));
            const std::int64_t gamma = crypt ? 0 : k_.sc0(k_.k.gap_min + pick_i(dg(b, 8 * a + 3), gap_n));
            const auto [lo, hi] = slide_range(pr, gs.first, gs.second, sigma);
            tr = attach(pr, gs.first, gs.second, sigma, gamma, lo + pick_i(dg(b, 8 * a + 4), hi - lo + 1));
        }
        if (!fits(l, tr.c, tr.corridor, !mine)) {
            continue;
        }
        if (s.unit) {
            const Rect f = far_rect(tr.c, tr.sigma);
            if (!fits(l, f, std::nullopt, !mine) || (tr.corridor && overlap(*tr.corridor, f))) {
                continue;
            }
        }
        place(parent, tr);
        return true;
    }
    // the frontier placement
    int parent = 0;
    for (const int r : l.rooms) {
        const Room& c = room(r);
        if (parent == 0 || c.r.f1 > room(parent).r.f1 || (c.r.f1 == room(parent).r.f1 && c.idx < room(parent).idx)) {
            parent = r;
        }
    }
    if (parent == 0) {
        ++w_.counters.rooms_dropped;
        return false;
    }
    const Rect& pr = room(parent).r;
    const std::int64_t gamma = k_.sc0(k_.k.gap_min + pick_i(dg(b, 64), gap_n));
    const auto [lo, hi] = slide_range(pr, gs.first, gs.second, 0);
    place(parent, attach(pr, gs.first, gs.second, 0, gamma, lo + pick_i(dg(b, 65), hi - lo + 1)));
    ++w_.counters.frontier;
    return true;
}

// 7.4
void Maker::cavern_level(Level& l, const std::optional<PlanVec>& from, std::int64_t count,
                         std::span<const Spec> specs) {
    const StructuresTuning& t = w_.in.tuning;
    entry_room(l, from, true, ROOM_ENTRY);
    const std::int64_t gap_n = std::max<std::int64_t>(1, k_.k.gap_max - k_.k.gap_min + 1);
    for (std::int64_t n = 0; n < count; ++n) {
        const int idx = l.next_i++;
        const auto [wf, wr] = size_of(l, idx, false);
        const std::int64_t b = key(l, idx);
        bool placed = false;
        for (std::int64_t a = 0; a < t.attempts && !placed; ++a) {
            std::vector<int> pool;
            for (const int r : l.rooms) {
                if (!room(r).special) {
                    pool.push_back(r);
                }
            }
            if (pool.empty()) {
                break;
            }
            const int parent =
                permille(dg(b, 8 * a), k_.k.branch)
                    ? pool.back()
                    : pool[static_cast<std::size_t>(pick_i(dg(b, 8 * a + 1), static_cast<std::int64_t>(pool.size())))];
            const int sigma = static_cast<int>(pick_i(dg(b, 8 * a + 2), 4));
            const std::int64_t gamma = k_.sc0(k_.k.gap_min + pick_i(dg(b, 8 * a + 3), gap_n));
            const Rect pr = room(parent).r;
            const auto [lo, hi] = slide_range(pr, wf, wr, sigma);
            const Try tr = attach(pr, wf, wr, sigma, gamma, lo + pick_i(dg(b, 8 * a + 4), hi - lo + 1));
            if (fits(l, tr.c, tr.corridor, true)) {
                const int c = add_room(l, idx, tr.c, ROOM_CHAMBER, false, parent);
                join(l, parent, c, tr, LINK_OPEN, true);
                placed = true;
            }
        }
        if (!placed) {
            ++w_.counters.rooms_dropped;
        }
    }
    for (const Spec& s : specs) {
        place_special(l, s);
    }
}

// 7.9
void Maker::loops(Level& l) {
    loops(l, k_.k.loops_max, k_.k.loop_permille);
}

void Maker::loops(Level& l, std::int64_t loops_max, std::int64_t loop_permille) {
    if (loops_max <= 0) {
        return;
    }
    std::vector<int> order = l.rooms;
    std::stable_sort(order.begin(), order.end(), [this](int a, int b) { return room(a).idx < room(b).idx; });
    const auto linked = [this](int a, int b) {
        for (const Link& k : links_) {
            if ((k.a == a && k.b == b) || (k.a == b && k.b == a)) {
                return true;
            }
        }
        return false;
    };
    for (std::size_t i = 0; i < order.size(); ++i) {
        for (std::size_t j = i + 1; j < order.size(); ++j) {
            if (l.loops >= loops_max) {
                return;
            }
            const Room& a = room(order[i]);
            const Room& b = room(order[j]);
            if (a.special || b.special || a.boxed || b.boxed || !shared_run(a.r, b.r) || linked(order[i], order[j])) {
                continue;
            }
            if (permille(dw(0, 4096 * lambda(l.index) + a.idx, b.idx), loop_permille)) {
                door_between(l, order[i], order[j], LINK_OPEN, true);
                ++l.loops;
            }
        }
    }
}

// --- a site-owned structure --------------------------------------------------------------------------------

void Maker::make_site() {
    const int family = static_cast<int>(k_.k.family);
    top_ = p_.at_plot || p_.parent != 0 ? -1 : static_cast<int>(k_.k.top);
    base_ = 0;
    if (p_.parent != 0) {
        const StructureResult& hold = done_[static_cast<std::size_t>(p_.parent) - 1U];
        row_.parent = p_.parent;
        row_.parent_room = 1;
        const Part* plot = p_.plan != nullptr ? p_.plan->part(p_.part) : nullptr;
        if (plot != nullptr && plot->below) {
            for (const db::StructureRoomTableRow& r : hold.rooms) {
                if (r.part == p_.part) {
                    row_.parent_room = r.seq;
                    break;
                }
            }
        }
        base_ = hold.rooms.empty()
                    ? -1
                    : static_cast<int>(hold.rooms[static_cast<std::size_t>(row_.parent_room) - 1U].level);
    }
    if (family == FAMILY_BUILT) {
        built_footprint();
    }
    std::vector<std::int64_t> extra;
    std::vector<std::vector<Spec>> tombs;
    if (p_.type == ST_NECROPOLIS && !p_.plain) {
        tombs = necropolis_specs(extra);
    }
    std::optional<PlanVec> from;
    int from_room = 0;
    std::size_t upper = 0;
    for (int o = 1; o <= p_.levels; ++o) {
        const int index = base_ + top_ - (o - 1);
        const std::int64_t event = p_.type == ST_MINE && o >= 2 ? w_.mine_event(p_.owner, o - 1) : 0;
        const std::size_t at = levels_.size();
        Level& l = add_level(index, o, level_kind(o, index), family, event, rough_family(family));
        l.entrance = o == 1;
        std::vector<Spec> specs =
            p_.type == ST_NECROPOLIS && !p_.plain ? tombs[static_cast<std::size_t>(o) - 1U] : specials(o);
        switch (family) {
            case FAMILY_BUILT:
                built_level(l, footprint_, from ? plan_div(from->x, 2) : 0, from ? plan_div(from->y, 2) : 0, specs);
                break;
            case FAMILY_MINE: mine_level(l, from, count_of(l), specs); break;
            case FAMILY_CAVERN: cavern_level(l, from, count_of(l), specs); break;
            default:
                if (p_.plain) {
                    plain_crypt(l);
                } else {
                    const std::int64_t add = extra.empty() ? 0 : extra[static_cast<std::size_t>(o) - 1U];
                    crypt_level(l, from, std::min<std::int64_t>(STRUCTURE_GALLERIES_MAX, count_of(l) + add), specs);
                }
                break;
        }
        loops(levels_[at]);
        if (o == 1) {
            entrance_link();
        } else {
            descend(levels_[upper], from_room, *from, levels_[at]);
        }
        if (o < p_.levels) {
            const std::pair<int, PlanVec> d = descent_of(levels_[at]);
            from_room = d.first;
            from = d.second;
            upper = at;
        }
    }
    if (family == FAMILY_BUILT) {
        built_storeys();
        built_roles();
    }
}

// --- assembly (12.5) ---------------------------------------------------------------------------------------

void Maker::assemble() {
    std::stable_sort(links_.begin(), links_.end(), [](const Link& a, const Link& b) { return a.order < b.order; });
    tree_.assign(rooms_.size() + 1U, 0);
    for (std::size_t i = 0; i < links_.size(); ++i) {
        const Link& l = links_[i];
        if (l.tree >= 1 && static_cast<std::size_t>(l.tree) <= rooms_.size() &&
            tree_[static_cast<std::size_t>(l.tree)] == 0) {
            tree_[static_cast<std::size_t>(l.tree)] = static_cast<int>(i) + 1;
        }
    }
}

void Maker::fill_row() {
    row_.id = p_.id;
    row_.type = p_.type;
    row_.family = k_.k.family;
    row_.owner_type = p_.hold ? STRUCTURE_OWNER_SETTLEMENT : STRUCTURE_OWNER_SITE;
    row_.owner_id = p_.owner;
    row_.race = p_.race;
    row_.unit = STRUCTURE_UNIT;
    row_.eu = en_.x;
    row_.ev = en_.y;
    row_.facing = facing_;
    row_.hidden = p_.hold ? 0 : k_.k.hidden;
    row_.state = p_.state;
    row_.decay = p_.decay;
    row_.storeys_lost = p_.n_lost;
    row_.shape = k_.shape;
    row_.descent = k_.descent;
    row_.storey_dm = k_.storey_dm;
    row_.scale = k_.scale;
    row_.stone = w_.stone_at(o_ + en_);
    row_.veil = 0;
    row_.veil_welcome = 0;
    if (w_.in.tuning.veil == 1 && p_.state == STATE_IN_USE &&
        (p_.type == ST_TOWER || p_.type == ST_SHRINE || p_.type == ST_TEMPLE || p_.type == ST_SEAT)) {
        for (const db::PlanKitRow& k : w_.in.plan_kits) {
            if (k.race == p_.race) {
                row_.veil = k.veil_m;
                row_.veil_welcome = k.veil_welcome_m;
            }
        }
    }
    row_.great = p_.great ? 1 : 0;
    row_.catacomb = p_.catacomb ? 1 : 0;
    row_.layout_seed = p_.hold ? static_cast<std::int64_t>(ds(0, 1)) : layout_seed(w_.in.seed, p_.owner);
    if (!p_.hold && !w_.in.layout_seeds.empty()) {
        const auto it = std::lower_bound(w_.in.layout_seeds.begin(), w_.in.layout_seeds.end(),
                                         std::make_pair(p_.owner, INT64_MIN));
        row_.layout_seed = it != w_.in.layout_seeds.end() && it->first == p_.owner ? it->second : 0;
    }
}

StructureResult Maker::result() const {
    StructureResult out;
    out.row = row_;
    for (const Level& l : levels_) {
        out.levels.push_back(
            db::StructureLevelTableRow{p_.id, l.index, l.kind, l.ordinal, l.index * k_.storey_dm, l.event});
    }
    std::stable_sort(out.levels.begin(), out.levels.end(),
                     [](const db::StructureLevelTableRow& a, const db::StructureLevelTableRow& b) {
                         return a.level < b.level;
                     });
    for (std::size_t i = 0; i < rooms_.size(); ++i) {
        const Room& r = rooms_[i];
        const std::array<std::int64_t, 4> box = stored_rect(r);
        for (const std::int64_t v : box) {
            if (v < -STRUCTURE_RANGE_M || v > STRUCTURE_RANGE_M) {
                fail("structure " + db::format_i64(p_.id) + ": a room outside the range");
            }
        }
        db::StructureRoomTableRow row;
        row.structure = p_.id;
        row.seq = static_cast<std::int64_t>(i) + 1;
        row.level = r.level;
        row.role = r.role;
        row.state = r.state;
        row.u0 = box[0];
        row.v0 = box[1];
        row.u1 = box[2];
        row.v1 = box[3];
        row.site = r.site;
        row.part = r.part;
        row.lots = r.lots;
        if (!r.outline.empty()) {
            row.outline = encode_plan_points(r.outline);
        }
        out.rooms.push_back(std::move(row));
    }
    for (std::size_t i = 0; i < links_.size(); ++i) {
        const Link& l = links_[i];
        db::StructureLinkTableRow row;
        row.structure = p_.id;
        row.seq = static_cast<std::int64_t>(i) + 1;
        row.kind = l.kind;
        row.state = l.state;
        row.level = l.level;
        row.to_level = l.to_level;
        row.a = l.a;
        row.b = l.b;
        row.to_structure = l.to_structure;
        row.to_room = l.to_room;
        row.width = l.width;
        row.part = l.part;
        if (!l.pts.empty()) {
            row.points = encode_plan_points(l.pts);
        }
        out.links.push_back(std::move(row));
    }
    out.items = items_;
    return out;
}

}  // namespace worldgen::derive::structures_detail
