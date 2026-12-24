#pragma once

// P6-09: what the structures files share. Not part of the public API.
//
// World: the inputs indexed once (plans with decoded parts, occupants, events
// of the depths). Pre: one structure as the pre-pass decides it (4.4). Maker:
// one structure being laid out (5 to 12).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/derive/structures.hpp"

namespace worldgen::derive::structures_detail {

using Rect = StructureRect;

[[noreturn]] void fail(const std::string& what);  // FatalError "structures: <what>"

[[nodiscard]] inline bool overlap(const Rect& a, const Rect& b) noexcept {
    return a.f0 < b.f1 && b.f0 < a.f1 && a.r0 < b.r1 && b.r0 < a.r1;
}
[[nodiscard]] inline bool permille(std::uint64_t u, std::int64_t p) {
    return static_cast<std::int64_t>(history::pick(u, 1000)) < p;
}
[[nodiscard]] inline std::int64_t pick_i(std::uint64_t u, std::int64_t n) {
    return static_cast<std::int64_t>(history::pick(u, static_cast<std::uint64_t>(n < 1 ? 1 : n)));
}

struct Part {
    int seq = 0, kind = 0, use = 0;
    std::int64_t ref = 0, width = 0;
    std::vector<PlanVec> pts;
    bool below = false;  // a plot below ground (PlanIndex::below)
};
struct PlanInfo {
    const db::SitePlanRow* row = nullptr;
    std::vector<Part> parts;  // seq order (seq = index + 1)
    bool has_footprint = false;
    std::array<PlanVec, 16> footprint{};
    PlanVec o;                // map metres of the anchor cell's centre
    PlanVec c;                // the plan centre
    std::int64_t bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;  // plan-unit bounding box of the footprint
    bool below_settlement = false;                   // 2
    std::int64_t population = 0, age = 0;            // at the plan year
    [[nodiscard]] const Part* part(int seq) const noexcept {
        return seq >= 1 && static_cast<std::size_t>(seq) <= parts.size() ? &parts[static_cast<std::size_t>(seq) - 1U]
                                                                         : nullptr;
    }
    [[nodiscard]] bool inside(PlanVec map_metres) const noexcept;  // PlanIndex::inside
};

struct Occupant {
    int type = 0;  // 0 none, 1 to 7 the dungeon's inhabitant types, 8 a creature place
    std::int64_t id = 0;
};

// One site of either table, kinds 1 to 10, 12, 13, 15, 16 (4.2).
struct SiteFact {
    std::int64_t id = 0, kind = 0, region = 0, x = 0, y = 0, settlement = 0, founder_civ = 0, origin_year = 0;
    std::optional<std::int64_t> ended_year;
    std::int64_t ending = 0;
    bool derived = false;
    std::int64_t key = 0;  // a derived site's key (the figure of a tomb)
    bool ruler_tomb = false;
};
struct SiteClass {
    std::int64_t site = 0;
    int role = 0, type = 0;
    std::int64_t plan = 0;
    int part = 0;
    std::int64_t owner = 0;  // a member's owner: its hold's settlement or its first tomb; an owner: itself
    bool child = false;      // a mine under a hold
};

struct ResolvedKit {
    StructureKit k;
    std::int64_t scale = 1000, shape = 1, descent = 1, storey_dm = 35, hall_m = 10, storeys_add = 0;
    [[nodiscard]] std::int64_t sc(std::int64_t x) const noexcept { return structure_sc(x, scale); }
    [[nodiscard]] std::int64_t sc0(std::int64_t x) const noexcept { return structure_sc0(x, scale); }
};

struct Pre {
    std::int64_t id = 0;
    int type = 0;
    bool hold = false;
    std::int64_t owner = 0;  // the settlement of a hold, else the owner site
    std::int64_t kappa = 0, w = 0;
    std::vector<std::int64_t> covered;  // the owner site and the members, ascending (a hold: its members)
    std::int64_t race = 0;
    ResolvedKit kit;
    const PlanInfo* plan = nullptr;  // the plan the structure is keyed off (6.1, 10), or none
    int part = 0;                    // the plot's seq, 0 none
    bool at_plot = false;            // 6.1
    std::int64_t parent = 0;         // the hold of a child mine
    int levels = 1;                  // T
    int levels_rows = 1;             // T before the catacomb rule
    bool catacomb = false, great = false, plain = false;
    int state = 0, decay = 0, n_up = 0, n_lost = 0;
    bool has_row = false;            // some covered site has a dungeon row
    std::int64_t digger_site = 0;    // 9.6: the smallest covered site whose occupant digs, 0 none
    bool dug = false;                // kit burrows 1 and a digger
    bool door_sealed = false;        // the entrance link has state 2
};

// P6-09d 9.2 items 1 and 2: a book copy (kind 4) or chronicle (kind 5) that
// lies in a hold without lying at a covered site. `part`: the plot whose hall
// holds it, 0 for the first seat hall (else the great hall).
struct HoldThing {
    int kind = 0;
    std::int64_t ref = 0;
    int part = 0;
};

class World {
public:
    explicit World(const StructureInputs& inputs);

    const StructureInputs& in;
    std::uint64_t ks = 0, kg = 0, kw = 0, ko = 0;
    std::vector<PlanInfo> plans;         // by plan id order
    std::vector<SiteFact> sites;         // both tables, ascending id
    std::vector<SiteClass> classes;      // one per site, ascending site
    std::vector<Pre> pre;                // ascending id
    // 9.5 (R2-1, R3-1, R3-2): the candidates for the great dungeon, structure
    // ids in the order of great_rank (0: (T, prizes, -owner id) largest first;
    // 1: (prizes, T, -owner id)), and for each whether it is worthy (its
    // owner's dungeon row has an inhabitant or a goal, or its state is not in
    // use). choose_great picks one.
    std::vector<std::int64_t> great_candidates;
    std::vector<char> great_worthy;  // parallel to great_candidates
    StructuresCounters counters;
    std::int64_t floor_hold = 0;  // P6-09d 7.1: the settlement of the floor hold, 0 none

    [[nodiscard]] const db::SettlementRow* settlement(std::int64_t id) const noexcept;
    [[nodiscard]] const SiteFact* site(std::int64_t id) const noexcept;
    [[nodiscard]] const SiteClass* cls(std::int64_t site) const noexcept;
    [[nodiscard]] const db::DungeonTableRow* dungeon(std::int64_t site) const noexcept;
    [[nodiscard]] const PlanInfo* plan(std::int64_t id) const noexcept;
    [[nodiscard]] const PlanInfo* plan_of_settlement(std::int64_t s) const noexcept;
    [[nodiscard]] const Pre* pre_of(std::int64_t id) const noexcept;
    [[nodiscard]] const Pre* hold_of(std::int64_t settlement) const noexcept;
    [[nodiscard]] std::int64_t race_of_civ(std::int64_t civ) const noexcept;
    [[nodiscard]] const StructureStyle& style(std::int64_t race) const noexcept;
    [[nodiscard]] Occupant occupant(std::int64_t site) const noexcept;
    [[nodiscard]] bool digs(const Occupant& q) const noexcept;
    [[nodiscard]] bool vault_needed(std::int64_t site) const noexcept;
    [[nodiscard]] std::int64_t prize_count(std::int64_t site) const noexcept;
    // P6-09d 9.2 items 1 and 2 for a hold, in the order of the items (plot
    // sites ascending, then the settlement's own); a thing at a plot is listed
    // whether or not the plot has a room.
    [[nodiscard]] std::vector<HoldThing> hold_things(const Pre& hold) const;
    [[nodiscard]] bool in_map(PlanVec m) const noexcept;
    [[nodiscard]] bool wet(PlanVec m) const noexcept;
    // inside some settlement footprint other than that of `own` (0: any)
    [[nodiscard]] bool in_footprint(PlanVec m, std::int64_t own) const noexcept;
    [[nodiscard]] std::int64_t warren_depth(std::int64_t s) const noexcept;
    [[nodiscard]] std::int64_t warren_event(std::int64_t s, std::int64_t k) const noexcept;  // kind 98, depth >= k
    [[nodiscard]] std::int64_t warren_seal(std::int64_t s) const noexcept;                   // kind 99, largest id
    [[nodiscard]] std::int64_t mine_event(std::int64_t mine, std::int64_t depth) const noexcept;  // kind 93
    [[nodiscard]] std::int64_t stone_at(PlanVec m) const noexcept;
    [[nodiscard]] std::int64_t ore_at(PlanVec m) const noexcept;
    [[nodiscard]] std::int64_t height(PlanVec m) const noexcept;

private:
    void index_plans();
    void index_sites();
    void classify();
    void prepass();
    std::vector<std::pair<std::int64_t, std::size_t>> plan_by_settlement_;
    std::vector<std::pair<std::int64_t, std::int64_t>> event98_;  // (settlement, event) sorted
};

// --- one structure being made ----------------------------------------------------------------------
struct Room {
    int level = 0, idx = 0;
    Rect r;
    bool boxed = false;               // a hold's plan room: `box` is its stored rectangle
    std::array<std::int64_t, 4> box{};
    int role = ROOM_CHAMBER;
    bool special = false, far = false, vault = false;
    int parent = 0, depth = 0;        // tree parent seq (0 none) and tree depth on its level
    std::int64_t site = 0;
    int part = 0, lots = 0, state = 0;
    std::vector<PlanVec> outline;     // plan units
};
struct Link {
    int kind = 0, state = 0, level = 0, to_level = 0, a = 0, b = 0;
    std::int64_t to_structure = 0;
    int to_room = 0, width = 0, part = 0;
    std::vector<PlanVec> pts;         // plan units
    bool loop = false;
    int tree = 0;                     // the room whose tree link this is, 0 none
    int burrow = 0;                   // n of a burrow
    std::array<std::int64_t, 4> order{};  // (phase, level order, sub, n): 12.5
};
struct Level {
    int index = 0, ordinal = 0, kind = 0, family = 0, order = 0;
    std::int64_t event = 0;
    bool rough = false, entrance = false;
    std::vector<int> rooms;           // seqs in placement order
    std::vector<Rect> corridors, bands;
    int entry = 0, next_i = 0, loops = 0;
    int station = 0, spine = 0, inhabitant = 0, far_leaf = 0, stair_room = 0;
    std::vector<int> galleries, junctions;
};
struct SiteRooms {
    std::int64_t site = 0;
    int inhabitant = 0, vault = 0, gate = 0, horror = 0, burial = 0;
};
struct Try {
    Rect c;
    std::optional<Rect> corridor;
    int sigma = 0;
    std::int64_t gamma = 0, m = 0;
};
// A special room of 9: a lone room, or a unit of a guard and a far room.
struct Spec {
    int role = ROOM_INHABITANT;
    bool main = true;        // main size, else the vault's
    std::int64_t site = 0;   // structure_room.site of the guard (a member tomb)
    std::int64_t owner = 0;  // the covered site whose rooms these are (0: the hold's own)
    bool unit = false;
    int far_role = ROOM_VAULT;
    bool far_main = false;
    int door = LINK_OPEN;
    int rule = 0;            // 0 deep (mine: end), 1 any
};

// The tree link of every room (index seq, [0] unused): the link of smallest
// seq, no burrow, that joins the room to the outside or to a room of smaller
// seq; 0 none. Rooms and links as stored (seq = index + 1).
// 9.5 (R2-1, R3-1): sets Pre::great and counters.great. Over the worthy
// candidates when there is one, else over all: the first that, built with
// great 1, stores at least great_min rooms that are not collapsed; none: the
// one with the most such rooms, the earlier of equals. A trial build leaves no
// trace (the counters are restored). great_min 0: the first of that list.
// R4-2: when the first is a fit worthy candidate, the later fit worthy
// candidates in their order also get Pre::great, until great_count in all.
void choose_great(World& world);

[[nodiscard]] std::vector<int> tree_links(std::size_t rooms, std::span<const db::StructureLinkTableRow> links);
[[nodiscard]] int tree_parent(const db::StructureLinkTableRow& link, int room) noexcept;

class Maker {
public:
    Maker(World& world, const Pre& pre, const std::vector<StructureResult>& done);
    [[nodiscard]] StructureResult make();

    // what the last pass (9.6 step 4) reads
    int burrow_level = 0;  // L0
    bool burrow_ready = false;

private:
    World& w_;
    const Pre& p_;
    const std::vector<StructureResult>& done_;
    const ResolvedKit& k_;
    db::StructureTableRow row_;
    PlanVec o_, en_;       // anchor centre (map metres) and En (plan units)
    int facing_ = 0;
    int base_ = 0, top_ = 0;
    std::vector<Level> levels_;   // in row order (12.5)
    std::vector<Room> rooms_;     // seq = index + 1
    std::vector<Link> links_;
    std::vector<SiteRooms> site_rooms_;
    std::vector<db::StructureItemTableRow> items_;
    std::vector<int> tree_;       // tree link seq per room after assembly
    int keep_ = 0, sanctuary_ = 0, altar_ = 0, book_leaf_ = 0, great_hall_ = 0, seat_hall_ = 0;
    int strongroom_ = 0;  // P6-09d 9.2 item 3
    Rect footprint_{}, core_{};
    std::int64_t stair_f_ = 0, stair_r_ = 0;
    int digger_room_ = 0;
    std::int64_t link_n_ = 0;

    // draws
    [[nodiscard]] std::uint64_t ds(std::int64_t b, std::int64_t k) const noexcept;
    [[nodiscard]] std::uint64_t dg(std::int64_t b, std::int64_t k) const noexcept;
    [[nodiscard]] std::uint64_t dw(std::int64_t dw0, std::int64_t b, std::int64_t k) const noexcept;
    [[nodiscard]] std::uint64_t dr(std::int64_t dw0, std::int64_t b, std::int64_t k) const noexcept;
    [[nodiscard]] static std::int64_t lambda(int level) noexcept { return level + STRUCTURE_LAMBDA_OFFSET; }
    [[nodiscard]] std::int64_t key(const Level& l, int i) const noexcept { return 4096 * lambda(l.index) + i; }

    // structures_ground.cpp
    void entrance_plot();
    void entrance_wild();
    void entrance_hold();
    [[nodiscard]] int downhill(PlanVec at) const noexcept;
    [[nodiscard]] bool grounded(std::int64_t wf, std::int64_t wr) const noexcept;
    [[nodiscard]] PlanVec burrow_mouth(int d);
    [[nodiscard]] bool closed(const Room& r) const noexcept;
    [[nodiscard]] PlanVec map_of(std::int64_t a, std::int64_t b) const noexcept;   // local metres to map metres
    [[nodiscard]] PlanVec plan_of(std::int64_t a, std::int64_t b) const noexcept;  // local metres to plan units
    [[nodiscard]] PlanVec local_of(PlanVec plan_units) const noexcept;

    // structures_grow.cpp
    void make_site();
    Level& add_level(int index, int ordinal, int kind, int family, std::int64_t event, bool rough);
    [[nodiscard]] int level_kind(int ordinal, int index) const noexcept;
    [[nodiscard]] bool rough_family(int family) const noexcept;
    [[nodiscard]] Level* level_at(int index) noexcept;
    [[nodiscard]] Room& room(int seq) { return rooms_[static_cast<std::size_t>(seq) - 1U]; }
    [[nodiscard]] const Room& room(int seq) const { return rooms_[static_cast<std::size_t>(seq) - 1U]; }
    int add_room(Level& l, int idx, const Rect& r, int role, bool special, int parent);
    [[nodiscard]] std::pair<std::int64_t, std::int64_t> size_of(const Level& l, int idx, bool main) const;
    [[nodiscard]] static Try attach(const Rect& p, std::int64_t wf, std::int64_t wr, int sigma, std::int64_t gamma,
                                    std::int64_t s) noexcept;
    [[nodiscard]] static std::pair<std::int64_t, std::int64_t> slide_range(const Rect& p, std::int64_t wf,
                                                                           std::int64_t wr, int sigma) noexcept;
    [[nodiscard]] bool fits(const Level& l, const Rect& c, const std::optional<Rect>& corridor, bool extent) const;
    void join(Level& l, int p, int c, const Try& t, int state, bool wind);
    void door_between(Level& l, int a, int b, int state, bool loop);
    Link& add_link(int kind, int state, int level, int to_level, int a, int b, std::array<std::int64_t, 4> order);
    int entry_room(Level& l, const std::optional<PlanVec>& from, bool main, int role);
    void entrance_link();
    void descend(Level& upper, int room_seq, PlanVec point, Level& lower);
    [[nodiscard]] std::pair<int, PlanVec> descent_of(const Level& l) const;
    void cavern_level(Level& l, const std::optional<PlanVec>& from, std::int64_t count, std::span<const Spec> specs);
    bool place_special(Level& l, const Spec& s);
    [[nodiscard]] int deep_room(const Level& l, bool galleries) const;
    void loops(Level& l);
    void loops(Level& l, std::int64_t loops_max, std::int64_t loop_permille);
    [[nodiscard]] std::vector<Spec> specials(int ordinal) const;
    [[nodiscard]] std::int64_t count_of(const Level& l) const;
    void note_special(const Spec& s, int guard, int far_room);
    SiteRooms& rooms_of(std::int64_t site);
    void assemble();
    [[nodiscard]] PlanVec middle(const Room& r) const noexcept;  // local metres
    [[nodiscard]] std::array<std::int64_t, 4> stored_rect(const Room& r) const noexcept;
    [[nodiscard]] StructureResult result() const;
    void fill_row();

    // structures_built.cpp
    void built_footprint();
    void built_level(Level& l, const Rect& floor, std::int64_t ef, std::int64_t er, std::span<const Spec> specs);
    void built_storeys();
    void built_roles();

    // structures_mine.cpp
    void mine_level(Level& l, const std::optional<PlanVec>& from, std::int64_t count, std::span<const Spec> specs);

    // structures_crypt.cpp
    void crypt_level(Level& l, const std::optional<PlanVec>& from, std::int64_t galleries,
                     std::span<const Spec> specs);
    void plain_crypt(Level& l);
    [[nodiscard]] std::vector<std::vector<Spec>> necropolis_specs(std::vector<std::int64_t>& extra) const;

    // structures_hold.cpp
    void make_hold();
    // structures_hold_rich.cpp (P6-09d H1 to H5)
    void make_hold_rich();
    void delve(std::int64_t q_levels, int from_hub);

    // structures_items.cpp
    void items();
    [[nodiscard]] int heart() const;

    // structures_wear.cpp
    void wear();

    // structures_dug.cpp
    void burrows();
};

// 10.1: the half side a of room 1, and the stored box of a plan part (L-6).
[[nodiscard]] std::int64_t hold_gate_half(const PlanInfo& plan, std::int64_t hall_m) noexcept;
[[nodiscard]] std::array<std::int64_t, 4> hold_box(const std::vector<PlanVec>& pts, PlanVec fallback) noexcept;
[[nodiscard]] PlanVec part_centroid(const Part& q) noexcept;
// P6-09d 2: the cover of a plan part (a plot or lot row: its polygon; a
// gallery: its band), empty for any other part.
[[nodiscard]] StructureCover part_cover(const Part& q);

// 9.6 step 4: the burrows into neighbours, after every structure is made.
void cross_burrows(World& world, std::vector<StructureResult>& made, std::span<const int> burrow_levels);

// Shared by the rules, the checks and the last pass: the level row of a
// structure's level index, or nullptr.
[[nodiscard]] const db::StructureLevelTableRow* level_row(const StructureResult& s, std::int64_t level) noexcept;
// A room closed to burrows (9.6): collapsed, part > 0, a vault, or the far
// room of a sealed link.
[[nodiscard]] bool closed_to_burrows(const StructureResult& s, int room) noexcept;

}  // namespace worldgen::derive::structures_detail
