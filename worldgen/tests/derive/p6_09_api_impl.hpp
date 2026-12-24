#pragma once

// P6-09 integration (docs/specs/p6-09-site-plans.md r2): the only file of the P6-09 tests that names the engineer's
// headers and functions. Compiled only with UNMAPPED_P609_API (p6_09_api.hpp). Bound to the library as built
// (docs/reviews/p6-09-integration-notes.md). Keep the per-file-state cache of the index (P6-03: a reload per query cost
// a CI timeout).

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/derive/structures.hpp"          // StructureKit, StructureStyle, StructuresTuning, structure_* (17.5)
#include "worldgen/history/timeline.hpp"           // load_history
#include "worldgen/inspect/plan_index.hpp"
#include "worldgen/inspect/report.hpp"             // build_report
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/structure_index.hpp"    // StructureIndex, structure_text, the word functions, render_structure (18, 22)

namespace p609api {

namespace wr = worldgen::derive;
namespace wi = worldgen::inspect;

// --- data ---------------------------------------------------------------------------------------------------------------------
// Sets integer fields of every definition of `kind` whose id is `id` ("" = every definition).
inline void set_record_fields(wd::ContentSet& c, const std::string& kind, const std::string& id, const p607bapi::Fields& edits) {
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != kind) continue;
        for (wd::Definition& def : k.definitions) {
            if (!id.empty() && def.id != id) continue;
            wd::Record r;
            std::vector<bool> used(edits.size(), false);
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const std::string name(def.record.name_at(i));
                std::size_t e = 0;
                while (e < edits.size() && edits[e].first != name) ++e;
                if (e < edits.size()) used[e] = true;
                r.add(name, e < edits.size() ? wd::Value::integer(edits[e].second) : def.record.value_at(i));
            }
            for (std::size_t e = 0; e < edits.size(); ++e) {
                if (!used[e]) r.add(edits[e].first, wd::Value::integer(edits[e].second));
            }
            def.record = std::move(r);
        }
    }
}
inline wd::ContentSet with_fixture(const wd::ContentSet& base, const std::string& name) {
    // P6-09d 10, 19: a fixture file without an optional field means its absent value, whatever the shipped record holds
    p607bapi::Fields edits = p609_f::read_fields(p609_f::tuning_path(name));
    for (const auto& [k, v] : p609_f::absent_060()) {
        bool has = false;
        for (const auto& e : edits) has = has || e.first == k;
        if (!has) edits.emplace_back(k, v);
    }
    wd::ContentSet c = p607bapi::set_fields(base, "structures", edits);
    for (std::size_t ty = 1; ty < p609_f::type_words().size(); ++ty) {
        const std::string& word = p609_f::type_words()[ty];
        set_record_fields(c, "structure_kit", word, p609_f::read_fields(p609_f::kit_path(name, word)));
    }
    const std::string digs = p609_f::fixture_digs(name);
    if (digs != "shipped") {
        for (const char* kind : {"creature", "beast", "monster"}) set_record_fields(c, kind, "", {{"digs", digs == "all" ? 1 : 0}});
    }
    return c;
}

// The three records as field name -> value, through the library's field tables (structures_fields,
// structure_kit_fields, structure_style_fields: name, min, max) and their indexed getters and setters.
inline Map tuning_map(const wr::StructuresTuning& t) {
    Map m;
    for (std::size_t k = 0; k < wr::STRUCTURES_FIELD_COUNT; ++k) m[std::string(wr::structures_fields()[k].name)] = wr::structures_field(t, k);
    return m;
}
inline wr::StructuresTuning tuning_of(const Map& m) {
    wr::StructuresTuning t;
    for (std::size_t k = 0; k < wr::STRUCTURES_FIELD_COUNT; ++k) wr::set_structures_field(t, k, m.at(std::string(wr::structures_fields()[k].name)));
    return t;
}
inline Map kit_map(const wr::StructureKit& kit) {
    Map m;
    for (std::size_t k = 0; k < wr::STRUCTURE_KIT_FIELD_COUNT; ++k) m[std::string(wr::structure_kit_fields()[k].name)] = wr::structure_kit_field(kit, k);
    return m;
}
inline Map style_map(const wr::StructureStyle& style) {
    Map m;
    for (std::size_t k = 0; k < wr::STRUCTURE_STYLE_FIELD_COUNT; ++k) m[std::string(wr::structure_style_fields()[k].name)] = wr::structure_style_field(style, k);
    return m;
}
inline Map engine_default_tuning() { return tuning_map(wr::StructuresTuning{}); }
inline Map structures_tuning(const wd::ContentSet& content) { return tuning_map(wr::structures_tuning_from(content)); }
inline Map kit_of(const wd::ContentSet& content, const std::string& word) {
    for (const wr::StructureKit& k : wr::structure_kits_from(content)) {   // the thirteen types in order, key = the type word
        if (k.key == word) return kit_map(k);
    }
    return {};
}
inline Map style_of(const wd::ContentSet& content, const std::string& race_key) {
    if (race_key.empty()) return style_map(wr::StructureStyle{});   // race 0: the constants of 14
    std::vector<worldgen::db::RaceRow> races(1);
    races[0].id = 1;
    races[0].key = race_key;
    for (const wr::StructureStyle& s : wr::structure_styles_from(content, races)) {
        if (s.key == race_key) return style_map(s);
    }
    return {};
}
inline std::string engine_kit_problem(const std::string& word, const Map& kit) {
    wr::StructureKit k;
    k.type = p609_f::type_of(word);
    k.key = word;
    for (std::size_t i = 0; i < wr::STRUCTURE_KIT_FIELD_COUNT; ++i) wr::set_structure_kit_field(k, i, kit.at(std::string(wr::structure_kit_fields()[i].name)));
    return wr::structure_kit_values_problem(k).value_or("");
}
inline std::vector<std::string> engine_order(const Map& tuning) {   // the first failing message, or none
    const auto m = wr::structures_order_problem(tuning_of(tuning));
    return m ? std::vector<std::string>{*m} : std::vector<std::string>{};
}
inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;
}

// --- pure rules ---------------------------------------------------------------------------------------------------------------
inline int engine_card(Pt v) { return wr::structure_card(wr::PlanVec{v.first, v.second}); }
inline Pt engine_local_to_plan(Pt en, int facing, I64 a, I64 b) {
    const wr::PlanVec p = wr::structure_local_to_plan(wr::PlanVec{en.first, en.second}, facing, a, b);
    return {p.x, p.y};
}
inline Rect engine_room_rect(Pt en, int facing, const Rect& steps) {
    return wr::structure_room_rect(wr::PlanVec{en.first, en.second}, facing, wr::StructureRect{steps[0], steps[1], steps[2], steps[3]});
}
inline std::string engine_stream_name(int stream) {
    switch (stream) {
        case 181: return std::string(worldgen::streams::derive_structures_shape);
        case 182: return std::string(worldgen::streams::derive_structures_grow);
        case 183: return std::string(worldgen::streams::derive_structures_wear);
        case 184: return std::string(worldgen::streams::derive_structures_rough);
        default: return "";
    }
}
// structure_outline takes the rectangle in local metres and the eight cuts (cf_0, cr_0, cf_1, cr_1, ...); the cuts are
// 1 + pick(S) with S = max(1, min(Lf, Lr) div 3) (7.8 as amended by ruling R2-3), drawn here with the test's injected pick.
inline std::vector<Pt> engine_outline(const Rect& steps, const std::array<I64, 4>& cuts) {
    const I64 f0 = 2 * steps[0], r0 = 2 * steps[1], f1 = 2 * steps[2], r1 = 2 * steps[3];
    std::array<std::int64_t, 8> c{};
    for (std::size_t k = 0; k < 4; ++k) {
        const I64 S = std::max<I64>(1, std::min(f1 - f0, r1 - r0) / 3);
        c[2 * k] = 1 + (cuts[k] + 0) % S;
        c[2 * k + 1] = 1 + (cuts[k] + 1) % S;
    }
    std::vector<Pt> out;
    for (const wr::PlanVec& p : wr::structure_outline(f0, r0, f1, r1, c)) out.emplace_back(p.x, p.y);
    return out;
}
// The library gives the spacing and the number of inner points of a winding passage (structure_winding_spacing,
// structure_winding_points); the points themselves are laid inside the stage (join), which the world cases and the hand
// grids compare. So this seam checks the two counts and lays the points by 7.8's formula.
inline std::vector<Pt> engine_winding(const Rect& parent, int sigma, I64 m, I64 gamma) {
    const I64 q = wr::structure_winding_spacing(gamma);
    std::vector<Pt> out;
    for (I64 j = 1; j <= wr::structure_winding_points(gamma); ++j) {
        const I64 lat = 2 * m + 1 + ((j % 3) - 1), along = 2 * q * j;
        if (sigma == 0) out.emplace_back(2 * parent[2] + along, lat);
        if (sigma == 2) out.emplace_back(2 * parent[0] - along, lat);
        if (sigma == 1) out.emplace_back(lat, 2 * parent[3] + along);
        if (sigma == 3) out.emplace_back(lat, 2 * parent[1] - along);
    }
    return out;
}
inline std::pair<I64, I64> engine_catacomb(const Map& tuning, I64 tombs, I64 pop, I64 age, I64 levels) {   // (flag, T_c; T when no catacomb)
    const auto c = wr::structure_catacomb(tuning_of(tuning), tombs, pop, age, levels);
    return c ? std::pair<I64, I64>{1, *c} : std::pair<I64, I64>{0, levels};
}

// --- hand grids (17.5, 27.4) ---------------------------------------------------------------------------------------------------
// The library's seam for a hand-made world is StructureInputs filled by hand and derive_structures. A grid's lines
// (format in the head of grids.txt; the reference's grid_inp() is the model) are mapped to the rows the stage reads:
//   occupant s 8 p: a creature_place row p (kind p, tenant) at site s; digs 8 p: structure_digger (3, p);
//   tomb s f ruler: derived key f of tomb s and a figure f of role 1 (ruler) or 5; rest f b: resting (f, b);
//   deepened e m d: an event e of kind 93 with the site m as participant and value 1 = d; delved e s d: an event of
//   kind 98 at settlement s with value 1 = d; warren_sealed e s: an event of kind 99 at settlement s;
//   a part's `below` is not an input of the stage (it follows from the plan kit's `above` and the surface part,
//   PlanIndex::below); the grids are drawn so that the two agree.
struct GridWorld {
    std::vector<std::int16_t> elevation;
    std::vector<std::uint8_t> water, zero, ore;
    std::vector<std::uint16_t> rock;
    std::vector<worldgen::db::RaceRow> races;
    std::vector<worldgen::db::CivilizationRow> civs;
    std::vector<worldgen::db::SettlementRow> settlements;
    std::vector<worldgen::db::FigureRow> figures;
    std::vector<worldgen::db::MonsterRow> monsters;
    std::vector<worldgen::db::SiteRow> sites;
    std::vector<worldgen::db::DerivedSiteRow> derived;
    std::vector<worldgen::db::DungeonTableRow> dungeons;
    std::vector<worldgen::db::DungeonPrizeRow> prizes;
    std::vector<worldgen::db::SpellbookTableRow> books;
    std::vector<worldgen::db::ChronicleRow> chronicles;
    std::vector<worldgen::db::CreaturePlaceTableRow> places;
    std::vector<worldgen::db::EventRow> events;
    std::vector<worldgen::db::EventParticipantRow> participants;
    std::vector<worldgen::db::EventValueRow> values;
    std::vector<worldgen::db::SitePlanRow> plans;
    std::vector<worldgen::db::PlanPartRow> parts;
    std::vector<worldgen::db::PlanKitRow> plan_kits;
    wr::StructureInputs in;
};
inline std::string hex_of(const std::vector<std::uint8_t>& bytes) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (const std::uint8_t b : bytes) {
        out.push_back(digits[b >> 4U]);
        out.push_back(digits[b & 0xFU]);
    }
    return out;
}
inline void fill_grid(GridWorld& g, const Grid& grid) {
    wr::StructureInputs& in = g.in;
    in.tuning = wr::StructuresTuning{};
    // a hand grid starts from the shipped tuning (grids.txt, head), whatever StructuresTuning{} holds for the optional
    // fields of P6-09d
    for (std::size_t i = 0; i < wr::STRUCTURES_FIELD_COUNT; ++i) {
        for (const p609_f::Field& f : p609_f::fields()) {
            if (wr::structures_fields()[i].name == f.name) wr::set_structures_field(in.tuning, i, f.shipped);
        }
    }
    in.kits = wr::structure_kits_from(shipped());
    std::int64_t n = 0;
    const auto num = [](const std::string& s) { return static_cast<std::int64_t>(std::stoll(s)); };
    std::map<std::int64_t, std::int64_t> tomb_figure;                         // tomb -> figure
    std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> plan_centre;
    std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> occupant;   // site -> (type, id)
    std::vector<std::pair<std::int64_t, std::int64_t>> digs;
    std::map<std::pair<std::int64_t, std::int64_t>, bool> below_flag;         // (plan, seq) of a plot -> the grid's flag
    for (const auto& w : grid.lines) {
        const std::string& c = w.at(0);
        const auto a = [&w, &num](std::size_t i) { return num(w.at(i + 1)); };
        if (c == "seed") {
            in.seed = static_cast<std::uint64_t>(a(0));
        } else if (c == "end_year") {
            in.end_year = a(0);
        } else if (c == "map") {
            n = a(0);
            const auto cells = static_cast<std::size_t>(n * n);
            g.elevation.assign(cells, 100);
            g.water.assign(cells, 0);
            g.zero.assign(cells, 0);
            g.ore.assign(cells, 0);
            g.rock.assign(cells, 1);   // district 1 = rock type 0
        } else if (c == "slope") {
            for (std::int64_t i = 0; i < n * n; ++i) g.elevation[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(a(0) + a(1) * (i % n) + a(2) * (i / n));
        } else if (c == "water" || c == "ore" || c == "stone") {
            for (std::int64_t y = a(1); y <= a(3); ++y) {
                for (std::int64_t x = a(0); x <= a(2); ++x) {
                    const auto at = static_cast<std::size_t>(y * n + x);
                    if (c == "water") {
                        g.water[at] = 2;
                        g.elevation[at] = -10;
                    } else if (c == "ore") {
                        g.ore[at] = static_cast<std::uint8_t>(a(4));
                    } else {
                        g.rock[at] = static_cast<std::uint16_t>(a(4) + 1);
                    }
                }
            }
        } else if (c == "decay_years") {
            in.decay_years = {a(0), a(1), a(2)};
        } else if (c == "race") {
            worldgen::db::RaceRow race;
            race.id = a(0);
            race.key = w.at(2);
            g.races.push_back(std::move(race));
            worldgen::db::PlanKitRow k;
            k.race = a(0);
            k.key = w.at(2);
            k.above = a(2);
            k.tunnel = a(3);
            k.veil_m = a(4);
            k.veil_welcome_m = a(5);
            g.plan_kits.push_back(std::move(k));
        } else if (c == "civ") {
            worldgen::db::CivilizationRow r;
            r.id = a(0);
            r.race = a(1);
            g.civs.push_back(std::move(r));
        } else if (c == "settlement") {
            worldgen::db::SettlementRow s;
            s.id = a(0);
            s.x = a(1);
            s.y = a(2);
            s.founded_year = a(3);
            if (w.at(5) != "-") s.ruined_year = a(4);
            s.ending = a(5);
            s.population = a(6);
            s.region = a(7);   // the plan year, parked here until the plan line
            g.settlements.push_back(std::move(s));
        } else if (c == "plan") {
            worldgen::db::SitePlanRow p;
            p.id = a(0);
            p.owner_type = wr::PLAN_OWNER_SETTLEMENT;
            p.owner_id = a(1);
            p.kit = p.owner_kit = a(2);
            for (worldgen::db::SettlementRow& s : g.settlements) {
                if (s.id != p.owner_id) continue;
                p.anchor_x = s.x;
                p.anchor_y = s.y;
                p.year = s.region;
                s.region = 0;
            }
            p.unit = 1000;
            p.cx = a(3);
            p.cy = a(4);
            g.plans.push_back(p);
        } else if (c == "part") {
            worldgen::db::PlanPartRow p;
            p.plan = a(0);
            p.seq = a(1);
            p.kind = a(2);
            p.use = a(3);
            p.width = a(4);
            p.ref = a(5);
            if (p.kind == wr::PART_PLOT) below_flag[{p.plan, p.seq}] = a(6) != 0;
            std::vector<wr::PlanVec> pts;
            for (std::size_t i = 8; i + 1 < w.size(); i += 2) pts.push_back(wr::PlanVec{num(w[i]), num(w[i + 1])});
            p.points = wr::encode_plan_points(pts);
            g.parts.push_back(std::move(p));
        } else if (c == "road") {
            wr::PlanRoad r;
            r.id = a(0);
            r.kind = static_cast<int>(a(1));
            r.trace = static_cast<int>(a(2));
            r.built_year = a(3);
            for (std::size_t i = 5; i + 1 < w.size(); i += 2) r.cells.push_back(static_cast<std::int32_t>(num(w[i + 1]) * n + num(w[i])));
            in.roads.push_back(std::move(r));
        } else if (c == "site") {
            const std::int64_t kind = a(1);
            if (kind <= 10) {
                worldgen::db::SiteRow s;
                s.id = a(0);
                s.kind = kind;
                s.x = a(2);
                s.y = a(3);
                s.settlement = a(4);
                s.founder_civ = a(5);
                s.origin_year = a(6);
                if (w.at(8) != "-") s.ended_year = a(7);
                s.ending = a(8);
                g.sites.push_back(std::move(s));
            } else {
                worldgen::db::DerivedSiteRow s;
                s.id = a(0);
                s.kind = kind;
                s.x = a(2);
                s.y = a(3);
                s.settlement = a(4);
                s.founder_civ = a(5);
                s.origin_year = a(6);
                g.derived.push_back(s);
            }
            in.layout_seeds.emplace_back(a(0), a(9));
        } else if (c == "dungeon") {
            worldgen::db::DungeonTableRow d;
            d.site = a(0);
            d.inhabitant_type = a(1);
            d.inhabitant = a(2);
            d.goal_type = a(3);
            d.goal = a(4);
            d.levels = a(5);
            g.dungeons.push_back(d);
        } else if (c == "prize") {
            worldgen::db::DungeonPrizeRow p;
            p.id = a(0);
            p.site = a(1);
            p.kind = a(2);
            p.ref = a(3);
            g.prizes.push_back(p);
        } else if (c == "occupant") {
            occupant[a(0)] = {a(1), a(2)};
        } else if (c == "digs") {
            digs.emplace_back(a(0), a(1));
        } else if (c == "tomb") {
            tomb_figure[a(0)] = a(1);
            worldgen::db::FigureRow f;
            f.id = a(1);
            f.role = a(2) != 0 ? 1 : 5;
            g.figures.push_back(std::move(f));
        } else if (c == "rest") {
            in.resting.emplace_back(a(0), a(1));
        } else if (c == "book") {
            worldgen::db::SpellbookTableRow b;
            b.id = a(0);
            b.site = a(1);
            b.place = a(2);
            g.books.push_back(b);
        } else if (c == "chronicle") {
            worldgen::db::ChronicleRow r;
            r.id = a(0);
            r.site = a(1);
            g.chronicles.push_back(r);
        } else if (c == "kept_book") {   // P6-09d r3 9.2: a copy with site 0 kept at a settlement: id settlement
            worldgen::db::SpellbookTableRow b;
            b.id = a(0);
            b.settlement = a(1);
            g.books.push_back(b);
        } else if (c == "kept_chronicle") {   // a chronicle of a settlement: id settlement site (0, or a site of it)
            worldgen::db::ChronicleRow r;
            r.id = a(0);
            r.settlement = a(1);
            r.site = a(2);
            g.chronicles.push_back(r);
        } else if (c == "deepened" || c == "delved" || c == "warren_sealed") {
            worldgen::db::EventRow e;
            e.id = a(0);
            e.kind = c == "deepened" ? 93 : (c == "delved" ? 98 : 99);
            if (c == "deepened") {
                g.participants.push_back(worldgen::db::EventParticipantRow{e.id, 1, 1, wr::STRUCTURE_OWNER_SITE, a(1)});
            } else {
                e.settlement = a(1);
            }
            if (c != "warren_sealed") g.values.push_back(worldgen::db::EventValueRow{e.id, 1, a(2)});
            g.events.push_back(e);
        } else if (c == "kit") {
            wr::StructureKit& k = in.kits.at(static_cast<std::size_t>(p609_f::type_of(w.at(1)) - 1));
            bool found = false;
            for (std::size_t i = 0; i < wr::STRUCTURE_KIT_FIELD_COUNT; ++i) {
                if (wr::structure_kit_fields()[i].name != w.at(2)) continue;
                wr::set_structure_kit_field(k, i, a(2));
                found = true;
            }
            REQUIRE(found);
        } else if (c == "tuning") {
            bool found = false;
            for (std::size_t i = 0; i < wr::STRUCTURES_FIELD_COUNT; ++i) {
                if (wr::structures_fields()[i].name != w.at(1)) continue;
                wr::set_structures_field(in.tuning, i, a(1));
                found = true;
            }
            REQUIRE(found);
        } else {
            FAIL("grid line " << c);
        }
    }
    // the occupants and the diggers
    for (const auto& [site, q] : occupant) {
        REQUIRE(q.first == 8);   // the grids name creature places only; a dungeon's inhabitant is its own line
        worldgen::db::CreaturePlaceTableRow p;
        p.id = q.second;
        p.kind = q.second;
        p.role = 1;
        p.site = site;
        g.places.push_back(p);
    }
    for (const auto& [type, id] : digs) {
        if (type == 8) {
            in.diggers.push_back(worldgen::db::StructureDiggerRow{3, id});
        } else if (type == 6) {
            in.diggers.push_back(worldgen::db::StructureDiggerRow{2, id});
        } else if (type == 7) {
            in.diggers.push_back(worldgen::db::StructureDiggerRow{1, id});
        } else {
            worldgen::db::MonsterRow m;
            m.id = id;
            m.kind = id;
            g.monsters.push_back(std::move(m));
            in.diggers.push_back(worldgen::db::StructureDiggerRow{1, id});
        }
    }
    const auto by_first = [](const auto& x, const auto& y) { return x.id < y.id; };
    std::stable_sort(g.races.begin(), g.races.end(), by_first);
    std::stable_sort(g.civs.begin(), g.civs.end(), by_first);
    std::stable_sort(g.settlements.begin(), g.settlements.end(), by_first);
    std::stable_sort(g.figures.begin(), g.figures.end(), by_first);
    std::stable_sort(g.monsters.begin(), g.monsters.end(), by_first);
    std::stable_sort(g.sites.begin(), g.sites.end(), by_first);
    std::stable_sort(g.derived.begin(), g.derived.end(), by_first);
    std::stable_sort(g.prizes.begin(), g.prizes.end(), by_first);
    std::stable_sort(g.books.begin(), g.books.end(), by_first);
    std::stable_sort(g.chronicles.begin(), g.chronicles.end(), by_first);
    std::stable_sort(g.places.begin(), g.places.end(), by_first);
    std::stable_sort(g.events.begin(), g.events.end(), by_first);
    std::stable_sort(g.plans.begin(), g.plans.end(), by_first);
    std::stable_sort(g.plan_kits.begin(), g.plan_kits.end(), [](const auto& x, const auto& y) { return x.race < y.race; });
    std::stable_sort(g.dungeons.begin(), g.dungeons.end(), [](const auto& x, const auto& y) { return x.site < y.site; });
    std::stable_sort(g.parts.begin(), g.parts.end(), [](const auto& x, const auto& y) { return std::make_pair(x.plan, x.seq) < std::make_pair(y.plan, y.seq); });
    std::stable_sort(g.participants.begin(), g.participants.end(), [](const auto& x, const auto& y) { return x.event < y.event; });
    std::stable_sort(g.values.begin(), g.values.end(), [](const auto& x, const auto& y) { return x.event < y.event; });
    std::stable_sort(in.diggers.begin(), in.diggers.end(), [](const auto& x, const auto& y) { return std::make_pair(x.cls, x.ref) < std::make_pair(y.cls, y.ref); });
    std::stable_sort(in.resting.begin(), in.resting.end());
    std::stable_sort(in.layout_seeds.begin(), in.layout_seeds.end());
    std::stable_sort(in.roads.begin(), in.roads.end(), by_first);
    for (const worldgen::db::DerivedSiteRow& d : g.derived) {
        const auto it = tomb_figure.find(d.id);
        in.derived_keys.push_back(it == tomb_figure.end() ? 0 : it->second);
    }
    in.styles = wr::structure_styles_from(shipped(), g.races);
    in.n = n;
    in.ground.n = n;
    in.ground.elevation = g.elevation;
    in.ground.water = g.water;
    in.ground.river = g.zero;
    in.ground.flow_dir = g.zero;
    in.ore = g.ore;
    in.rock_layer = g.rock;
    in.rock_type = {0, 1, 2, 3};
    in.races = g.races;
    in.civilizations = g.civs;
    in.settlements = g.settlements;
    in.figures = g.figures;
    in.monsters = g.monsters;
    in.sites = g.sites;
    in.derived_sites = g.derived;
    in.dungeons = g.dungeons;
    in.prizes = g.prizes;
    in.spellbooks = g.books;
    in.chronicles = g.chronicles;
    in.creature_places = g.places;
    in.events = g.events;
    in.event_participants = g.participants;
    in.event_values = g.values;
    in.site_plans = g.plans;
    in.plan_parts = g.parts;
    in.plan_kits = g.plan_kits;
    (void)below_flag;
    (void)plan_centre;
}
// Debug aid: the directory named by UNMAPPED_P609_GRID_DUMP, portably (MSVC deprecates std::getenv, C4996); empty when unset.
inline std::string grid_dump_dir() {
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t len = 0;
    if (_dupenv_s(&value, &len, "UNMAPPED_P609_GRID_DUMP") != 0 || value == nullptr) {
        return {};
    }
    std::string out(value);
    std::free(value);
    return out;
#else
    const char* value = std::getenv("UNMAPPED_P609_GRID_DUMP");
    return value == nullptr ? std::string() : std::string(value);
#endif
}
inline std::vector<std::string> engine_grid(const Grid& grid) {
    static bool dumped = false;
    if (!dumped && !grid_dump_dir().empty()) {   // debug aid: every grid, whichever is asked first
        dumped = true;
        for (const Grid& each : p609_f::grids()) {
            try {
                (void)engine_grid(each);
            } catch (const std::exception& e) {
                std::ofstream(grid_dump_dir() + "/" + each.name + ".err") << e.what() << "\n";
            }
        }
    }
    GridWorld g;
    fill_grid(g, grid);
    const wr::StructuresOutput res = wr::derive_structures(g.in);
    using Line = std::vector<std::string>;
    std::vector<Line> structures, sites, levels, rooms, links, items;
    const auto i = [](std::int64_t v) { return std::to_string(v); };
    for (const wr::StructureResult& s : res.structures) {
        const auto& r = s.row;
        structures.push_back({i(r.id), i(r.type), i(r.family), i(r.owner_type), i(r.owner_id), i(r.parent), i(r.parent_room), i(r.plan),
                              i(r.part), i(r.race), i(r.anchor_x), i(r.anchor_y), i(r.unit), i(r.eu), i(r.ev), i(r.facing), i(r.entry),
                              i(r.hidden), i(r.road), i(r.state), i(r.decay), i(r.storeys_lost), i(r.shape), i(r.descent), i(r.storey_dm),
                              i(r.scale), i(r.stone), i(r.veil), i(r.veil_welcome), i(r.great), i(r.catacomb), i(r.layout_seed)});
        for (const auto& l : s.levels) levels.push_back({i(l.structure), i(l.level), i(l.kind), i(l.ordinal), i(l.floor_dm), i(l.event)});
        for (const auto& q : s.rooms) {
            rooms.push_back({i(q.structure), i(q.seq), i(q.level), i(q.role), i(q.state), i(q.u0), i(q.v0), i(q.u1), i(q.v1), i(q.site), i(q.part),
                             i(q.lots), hex_of(q.outline)});
        }
        for (const auto& q : s.links) {
            links.push_back({i(q.structure), i(q.seq), i(q.kind), i(q.state), i(q.level), i(q.to_level), i(q.a), i(q.b), i(q.to_structure),
                             i(q.to_room), i(q.width), i(q.part), hex_of(q.points)});
        }
        for (const auto& q : s.items) items.push_back({i(q.structure), i(q.seq), i(q.room), i(q.kind), i(q.ref)});
    }
    for (const auto& q : res.sites) sites.push_back({i(q.site), i(q.structure), i(q.role), i(q.plan), i(q.part)});
    std::vector<std::string> out;
    const auto emit = [&out](const std::string& name, const std::vector<Line>& rows) {
        std::string all;
        std::vector<std::string> texts;
        for (const Line& r : rows) {
            std::string text;
            for (std::size_t k = 0; k < r.size(); ++k) text += (k ? "|" : "") + r[k];
            all += text + "\n";
            texts.push_back(std::move(text));
        }
        out.push_back("table " + name + " " + std::to_string(rows.size()) + " " + worldgen::sha256_hex(std::string_view(all)));
        for (const std::string& t : texts) out.push_back("row " + name + " " + t);
    };
    emit("structure", structures);
    emit("structure_site", sites);
    emit("structure_level", levels);
    emit("structure_room", rooms);
    emit("structure_link", links);
    emit("structure_item", items);
    for (std::size_t k = 0; k < wr::STRUCTURES_COUNTER_COUNT; ++k) {
        out.push_back("meta structures." + std::string(wr::structures_counter_keys()[k]) + " " + std::to_string(wr::structures_counter(res.counters, k)));
    }
    if (const std::string dir = grid_dump_dir(); !dir.empty()) {   // debug aid: the engine's lines of each grid, one file per grid
        std::ofstream f(dir + "/" + grid.name + ".txt", std::ios::binary | std::ios::trunc);
        for (const std::string& l : out) f << l << "\n";
    }
    return out;
}

// --- StructureIndex on a world file, loaded once per file state -----------------------------------------------------------------
struct Loaded {
    std::optional<worldgen::db::WorldReader> reader;
    std::optional<worldgen::history::LoadedHistory> history;
    std::optional<wi::SiteIndex> sites;
    std::optional<wi::PlanIndex> plans;
    std::optional<wi::StructureIndex> index;
    std::string error, code;
};
inline void load_into(Loaded& l, const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) {
        l.error = opened.error().message;
        return;
    }
    l.reader.emplace(std::move(opened.value()));
    auto h = worldgen::history::load_history(*l.reader);
    if (h.ok()) l.history.emplace(std::move(h.value()));
    auto s = wi::SiteIndex::load(*l.reader, l.history ? &*l.history : nullptr);
    if (s.ok()) l.sites.emplace(std::move(s.value()));
    auto p = wi::PlanIndex::load(*l.reader, l.history ? &*l.history : nullptr);
    if (p.ok()) l.plans.emplace(std::move(p.value()));
    auto idx = wi::StructureIndex::load(*l.reader, l.history ? &*l.history : nullptr, l.sites ? &*l.sites : nullptr, l.plans ? &*l.plans : nullptr);
    if (!idx.ok()) {
        l.error = idx.error().message;
        l.code = worldgen::db::error_code_name(idx.error().code);
        return;
    }
    l.index.emplace(std::move(idx.value()));
}
inline const Loaded& cached(const std::string& path) {
    struct Entry {
        std::string path;
        std::uintmax_t size = 0;
        std::filesystem::file_time_type time{};
        Loaded loaded;
    };
    static Entry entry;
    const auto size = std::filesystem::file_size(path);
    const auto time = std::filesystem::last_write_time(path);
    if (entry.path != path || entry.size != size || entry.time != time) {
        entry.path = path;
        entry.size = size;
        entry.time = time;
        entry.loaded = Loaded{};
        load_into(entry.loaded, path);
    }
    return entry.loaded;
}
inline const wi::StructureIndex& idx(const std::string& path) {
    const Loaded& l = cached(path);
    REQUIRE_MESSAGE(l.index.has_value(), "StructureIndex::load: " << l.error);
    return *l.index;
}
inline std::string index_problem(const std::string& path) { return cached(path).error; }
inline std::string index_code(const std::string& path) { return cached(path).code; }
inline std::string report_problem(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return opened.error().message;
    auto text = wi::build_report(opened.value());
    return text.ok() ? "" : text.error().message;
}
inline std::string verify_problem(const std::string& path) {
    Loaded l;
    load_into(l, path);
    if (!l.index) return l.error;
    const auto st = l.index->verify(*l.reader, l.history ? &*l.history : nullptr);
    return st.ok() ? "" : st.error().message;
}
inline bool idx_has_structures(const std::string& path) { return idx(path).has_structures(); }
inline I64 idx_site_role(const std::string& path, I64 site) {
    const auto* r = idx(path).of_site(site);
    return r == nullptr ? 0 : r->role;
}
inline I64 idx_structure_of_site(const std::string& path, I64 site) {
    const auto* r = idx(path).structure_of_site(site);
    return r == nullptr ? 0 : r->id;
}
inline I64 idx_hold_of(const std::string& path, I64 settlement) {
    const auto* r = idx(path).hold_of(settlement);
    return r == nullptr ? 0 : r->id;
}
inline std::vector<I64> idx_children(const std::string& path, I64 id) { return idx(path).children(id); }
inline std::vector<I64> idx_at_cell(const std::string& path, I64 x, I64 y) {
    return idx(path).at_cell(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y));
}
inline I64 idx_room_count(const std::string& path, I64 id) { return idx(path).room_count(id); }
inline I64 idx_main_levels(const std::string& path, I64 id) { return idx(path).main_levels(id); }
inline I64 idx_tree_link(const std::string& path, I64 id, I64 room) { return idx(path).tree_link(id, static_cast<int>(room)); }
inline bool idx_level_rough(const std::string& path, I64 id, I64 level) { return idx(path).level_rough(id, static_cast<int>(level)); }
inline std::vector<I64> idx_burrows(const std::string& path, I64 id) {
    std::vector<I64> out;
    for (const int s : idx(path).burrows(id)) out.push_back(s);
    return out;
}
inline Pt idx_entrance_metres(const std::string& path, I64 id) {
    const auto p = idx(path).entrance_metres(id);
    return {p.u, p.v};
}
inline I64 idx_occupant_room(const std::string& path, I64 site) {
    const auto* r = idx(path).occupant_room(site);
    return r == nullptr ? 0 : r->seq;
}
inline I64 idx_goal_room(const std::string& path, I64 site) {
    const auto* r = idx(path).goal_room(site);
    return r == nullptr ? 0 : r->seq;
}
inline bool idx_digs(const std::string& path, I64 occupant_type, I64 occupant_id) { return idx(path).digs(static_cast<int>(occupant_type), occupant_id); }
inline std::string structure_text_of(const std::string& path, I64 id) {
    const auto* r = idx(path).row(id);
    REQUIRE(r != nullptr);
    return wi::structure_text(*r, idx(path));
}
inline std::string word(const std::string& table, int code) {
    if (table == "type") return std::string(wi::structure_type_word(code));
    if (table == "family") return std::string(wi::structure_family_word(code));
    if (table == "state") return std::string(wi::structure_state_word(code));
    if (table == "shape") return std::string(wi::structure_shape_word(code));
    if (table == "entry") return std::string(wi::structure_entry_word(code));
    if (table == "level") return std::string(wi::structure_level_word(code));
    if (table == "room") return std::string(wi::structure_room_word(code));
    if (table == "room_state") return std::string(wi::structure_room_state_word(code));
    if (table == "link") return std::string(wi::structure_link_word(code));
    if (table == "link_state") return std::string(wi::structure_link_state_word(code));
    if (table == "item") return std::string(wi::structure_item_word(code));
    return "";
}
inline std::optional<Picture> engine_render(const std::string& path, I64 id, int level_or_all, int scale) {
    wi::StructurePicture p = wi::render_structure(idx(path), id, level_or_all == ALL_LEVELS ? wi::STRUCTURE_ALL_LEVELS : level_or_all, scale);
    return Picture{p.width, p.height, std::move(p.rgba)};
}
inline std::string world_report(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto text = wi::build_report(opened.value());
    REQUIRE(text.ok());
    return text.value();
}

}  // namespace p609api
