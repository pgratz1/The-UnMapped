#pragma once

// P6-07b integration (docs/specs/p6-07b-findable-floor.md r3): the only file of the P6-07b tests that calls new library
// API. Compiled only with UNMAPPED_P607B_API (p6_07b_api.hpp). Library names the spec does not spell are marked GUESS;
// adapt them here and nowhere else.
//
// The floor grids (worldgen/tests/data/floor/grids.txt) reuse the P6-04a grid reader of p6_04a_api_impl.hpp
// (grid_detail::inputs) for every line it knows, and add here what P6-07b adds: settlement founder=, census owner=,
// faith rows, figure office_from=, monster born_event=, event settlement=. The hook grids reuse P6-07's rows_of and
// input_of.

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/sites.hpp"

namespace p607bapi {

namespace ws = worldgen::derive;

inline std::map<std::string, I64> prizes_default() {
    const ws::PrizesTuning r{};
    std::map<std::string, I64> m;
    for (const ws::PrizesField& f : ws::prizes_fields()) m[std::string(f.name)] = r.*(f.member);
    return m;
}
inline std::map<std::string, I64> hooks_default() {
    const ws::HooksTuning r{};
    std::map<std::string, I64> m;
    for (const auto& f : ws::hooks_fields()) m[std::string(f.name)] = r.*(f.member);
    return m;
}
inline std::vector<std::string> prizes_field_names() {
    std::vector<std::string> v;
    for (const ws::PrizesField& f : ws::prizes_fields()) v.emplace_back(f.name);
    return v;
}
inline std::vector<std::string> hooks_field_names() {
    std::vector<std::string> v;
    for (const auto& f : ws::hooks_fields()) v.emplace_back(f.name);
    return v;
}
// The tunings a content set gives, every field of prizes_fields() / hooks_fields(): absent = 0 for the new ones
// (7.1, 7.2), the content set's value otherwise.
namespace detail {
inline std::map<std::string, I64> fields_of(const wd::ContentSet& c, const std::string& id, const std::vector<std::string>& names) {
    std::map<std::string, I64> m;
    for (const std::string& n : names) m[n] = 0;
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != id) continue;
            for (const std::string& n : names) {
                if (const wd::Value* v = def.record.find(n); v != nullptr) m[n] = v->as_int();
            }
        }
    }
    return m;
}
}  // namespace detail
inline std::map<std::string, I64> prizes_of_content(const wd::ContentSet& c) { return detail::fields_of(c, "prizes", prizes_field_names()); }
inline std::map<std::string, I64> hooks_of_content(const wd::ContentSet& c) { return detail::fields_of(c, "hooks", hooks_field_names()); }

// --- the floor grids ----------------------------------------------------------------------------------------------------
namespace floor_grid {
namespace gd = p604aapi::grid_detail;
struct Extra {
    std::map<I64, I64> founder;                                           // settlement -> founder_civ
    std::map<std::pair<I64, I64>, I64> census_owner;                      // (settlement, year) -> owner_civ
    std::map<I64, I64> office_from, born_event, event_settlement;
    std::vector<worldgen::db::RelationRow> faith;
};
struct Grid {
    gd::GridWorld w;
    Extra x;
};
inline p604a_f::Tuning grid_base() {   // the golden's `gridbase` lines: the shipped 45 fields with the chances at 0
    p604a_f::Tuning t;
    for (const std::string& l : p607b_f::with_prefix(p607b_f::golden(), "gridbase ")) {
        const auto tk = p607b_f::tokens(l);
        t[tk.at(1)] = std::stoll(tk.at(2));
    }
    REQUIRE(static_cast<I64>(t.size()) == p607b_f::PRIZES_FIELDS);
    return t;
}
inline std::vector<Grid> parse() {
    std::vector<Grid> out;
    std::string block;
    std::vector<std::string> rows;
    for (const std::string& raw0 : p604a_f::file_lines(p607b_f::floor_grids_path(), true)) {
        std::string raw = raw0;
        if (!block.empty()) {
            const auto t = gd::toks(raw);
            rows.push_back(t.empty() ? std::string() : t[0]);
            gd::GridWorld& w = out.back().w;
            if (static_cast<I64>(rows.size()) == w.N) {
                std::vector<I64> v;
                for (const std::string& r : rows) {
                    for (const char ch : r) {
                        if (block == "regions") v.push_back(ch >= 'a' ? ch - 'a' + 10 : ch - '0');
                        else v.push_back(ch == '.' ? 0 : ch == 'r' ? 1 : ch == 'o' ? 2 : 3);
                    }
                }
                (block == "regions" ? w.region : w.water) = v;
                block.clear();
                rows.clear();
            }
            continue;
        }
        const auto t = gd::toks(raw.substr(0, raw.find('#')));
        if (t.empty()) continue;
        if (t[0] == "grid") {
            Grid g;
            g.w.name = t.at(1);
            g.w.ts = p604_f::shipped_tuning();
            g.w.tp = grid_base();
            if (t.size() > 2 && t[2].rfind("from=", 0) == 0) {
                const std::string base = t[2].substr(5);
                const auto it = std::find_if(out.begin(), out.end(), [&](const Grid& b) { return b.w.name == base; });
                REQUIRE_MESSAGE(it != out.end(), "grid base " << base);
                g = *it;
                g.w.name = t.at(1);
            }
            out.push_back(std::move(g));
            continue;
        }
        Grid& G = out.back();
        gd::GridWorld& w = G.w;
        const bool bare = t[0] == "size" || t[0] == "seed" || t[0] == "end" || t[0] == "regions" || t[0] == "water" || t[0] == "expect";
        const auto kv = bare ? std::map<std::string, std::string>{} : p604_f::kv_of(t, 1);
        if (t[0] == "size") w.N = std::stoll(t.at(1));
        else if (t[0] == "seed") w.seed = std::stoull(t.at(1));
        else if (t[0] == "end") w.E = std::stoll(t.at(1));
        else if (t[0] == "regions" || t[0] == "water") block = t[0];
        else if (t[0] == "expect") continue;
        else if (t[0] == "tuning") {
            for (const auto& [k, v] : kv) {
                if (w.tp.count(k) != 0U) w.tp[k] = std::stoll(v);
                else if (w.ts.count(k) != 0U) w.ts[k] = std::stoll(v);
                else FAIL("unknown tuning field " << k);
            }
        } else if (t[0] == "faith") {
            worldgen::db::RelationRow r;
            r.a_type = gd::g(kv, "a_type", 7);
            r.a_id = gd::g(kv, "a");
            r.b_type = gd::g(kv, "b_type", 3);
            r.b_id = gd::g(kv, "civ");
            r.kind = "faith_of";
            r.since = gd::g(kv, "since");
            r.until = gd::o(kv, "until");
            G.x.faith.push_back(r);
        } else {
            if (t[0] == "settlement") G.x.founder[gd::g(kv, "id")] = gd::g(kv, "founder", gd::g(kv, "owner"));
            if (t[0] == "census") G.x.census_owner[{gd::g(kv, "settlement"), gd::g(kv, "year")}] = gd::g(kv, "owner");
            if (t[0] == "figure") G.x.office_from[gd::g(kv, "id")] = gd::g(kv, "office_from");
            if (t[0] == "monster") G.x.born_event[gd::g(kv, "id")] = gd::g(kv, "born_event");
            if (t[0] == "event" && kv.count("settlement") != 0U) G.x.event_settlement[gd::g(kv, "id")] = gd::g(kv, "settlement");
            std::vector<std::string> keep;   // the P6-04a reader refuses no key, but `settlement=` on an event is not a role
            for (const std::string& tok : t) {
                if (t[0] == "event" && tok.rfind("settlement=", 0) == 0) continue;
                keep.push_back(tok);
            }
            w.lines.push_back(keep);
        }
    }
    return out;
}
}  // namespace floor_grid

inline std::optional<std::vector<std::string>> engine_floor_grid_lines(const std::string& name) {
    using namespace floor_grid;
    static const std::vector<Grid> grids = parse();
    const auto it = std::find_if(grids.begin(), grids.end(), [&](const Grid& g) { return g.w.name == name; });
    REQUIRE_MESSAGE(it != grids.end(), "no floor grid " << name);
    const auto o = gd::inputs(it->w);
    gd::Owned& x = *o;
    for (auto& s : x.settlements) s.founder_civ = it->x.founder.count(s.id) != 0U ? it->x.founder.at(s.id) : s.owner_civ;
    for (auto& c : x.census) {
        const auto f = it->x.census_owner.find({c.settlement, c.year});
        if (f != it->x.census_owner.end()) c.owner_civ = f->second;
    }
    for (auto& f : x.figures) f.office_from = it->x.office_from.count(f.id) != 0U ? it->x.office_from.at(f.id) : 0;
    for (auto& m : x.monsters) m.born_event = it->x.born_event.count(m.id) != 0U ? it->x.born_event.at(m.id) : 0;
    for (auto& e : x.events) e.settlement = it->x.event_settlement.count(e.id) != 0U ? it->x.event_settlement.at(e.id) : 0;
    for (const auto& r : it->x.faith) x.relations.push_back(r);
    // GUESS: the key order SitesInput wants for relations (the table's order).
    std::stable_sort(x.relations.begin(), x.relations.end(), [](const auto& a, const auto& b) {
        return std::tie(a.a_type, a.a_id, a.b_type, a.b_id, a.kind, a.since) < std::tie(b.a_type, b.a_id, b.b_type, b.b_id, b.kind, b.since);
    });
    x.in.relations = x.relations;
    const ws::SitesResult r = ws::derive_sites(x.in, p604api::to_tuning(it->w.ts), gd::prizes_of(it->w.tp));
    std::vector<std::string> out;
    // GUESS: the SitesResult members of the four counts of 4.8 and of floor_applied
    out.push_back("counts " + gd::join(r.floor_added, r.floor_short, r.floor_guarded, r.floor_unguarded) + " applied " +
                  std::to_string(r.floor_applied));
    for (const auto& d : r.dungeons) out.push_back("dungeon " + gd::join(d.site, d.origin, d.inhabitant_type, d.inhabitant, d.goal_type, d.goal, d.levels));
    for (const auto& p : r.prizes)
        out.push_back("prize " + gd::join(p.id, p.site, p.kind, p.subkind, p.ref, p.quality, p.worth, p.civ, p.figure, p.source_event));
    return out;
}

// --- the hook grids -------------------------------------------------------------------------------------------------------
inline std::optional<std::vector<std::string>> engine_hook_grid_lines(const std::string& name,
                                                                      const std::map<std::string, I64>& tuning_edits) {
    namespace hd = p607api::grid_detail;
    namespace wdv = worldgen::derive;
    static const std::vector<p607_f::Grid> grids = p607b_f::parse_hook_grids();
    const auto it = std::find_if(grids.begin(), grids.end(), [&](const p607_f::Grid& g) { return g.name == name; });
    REQUIRE_MESSAGE(it != grids.end(), "no hook grid " << name);
    const hd::Rows o = hd::rows_of(*it);
    std::vector<wdv::HookTemplateData> templ;
    const wdv::HooksInput in = hd::input_of(o, *it, templ);
    p607_f::Tuning tn = it->tuning;
    for (const auto& [k, v] : tuning_edits) tn[k] = v;
    const wdv::HooksTuning t = hd::tuning_of(tn);
    const auto ch = wdv::derive_chronicles(in, t);
    const auto hk = wdv::derive_hooks(in, ch, t);
    std::vector<std::string> out;
    std::map<std::int64_t, std::string> ps;
    for (const auto& p : hk.params) ps[p.hook] += (ps[p.hook].empty() ? "" : ",") + p607_f::d(p.value);
    using p607_f::d;
    for (const auto& h : hk.rows) {
        out.push_back("hook t" + d(h.templ) + " g" + d(h.giver_type) + ":" + d(h.giver_id) + " t" + d(h.target_type) + ":" + d(h.target_id) +
                      " site " + d(h.site) + " town " + d(h.settlement) + " cell " + d(h.region) + "," + d(h.x) + "," + d(h.y) + " y" + d(h.year) +
                      " e" + d(h.event) + " fb" + d(h.fallback) + " fl" + d(h.floor) + " p " + (ps[h.id].empty() ? "-" : ps[h.id]));
    }
    out.push_back("counts capped " + d(hk.capped) + " fallback " + d(hk.fallback) + " floor_added " + d(hk.floor_added) + " floor_short " +
                  d(hk.floor_short) + " skipped " + d(hk.skipped) + " variety_short " + d(hk.variety_short) + " no_place " + d(ch.no_place) +
                  " survived " + d(ch.survived));
    return out;
}

// A3: check_hooks_input on a copy of an input whose `table` rows are swapped out of key order; A7: a hooks meta key
// without its prefix. GUESS: the two functions' names and signatures (6.7 names check_hooks_input).
inline std::string hooks_input_message(const std::string& table) {
    namespace hd = p607api::grid_detail;
    namespace wdv = worldgen::derive;
    static const std::vector<p607_f::Grid> grids = p607b_f::parse_hook_grids();
    hd::Rows o = hd::rows_of(grids.front());
    const auto swap_first = [](auto& v) {
        if (v.size() >= 2U) std::swap(v[0], v[1]);
    };
    if (table == "figure") swap_first(o.figures);
    else if (table == "faction") swap_first(o.factions);
    else if (table == "region") swap_first(o.regions);
    else if (table == "book") swap_first(o.books);
    else FAIL("hooks_input_message: no such table in the base grid " << table);
    std::vector<wdv::HookTemplateData> templ;
    const wdv::HooksInput in = hd::input_of(o, grids.front(), templ);
    try {
        wdv::check_hooks_input(in);
    } catch (const worldgen::FatalError& e) {
        return e.what();
    }
    return "";
}
inline std::string hooks_key_message() { return ""; }   // A7 is reached only through a hand-edited meta; covered by the reader cases

}  // namespace p607bapi
