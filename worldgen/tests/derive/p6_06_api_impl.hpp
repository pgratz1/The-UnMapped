#pragma once

// P6-06 integration (docs/specs/p6-06-spellbooks.md r1): the only file of the P6-06 tests that calls the new library
// API. Compiled only with UNMAPPED_P606_API (p6_06_api.hpp). Every library name is the spec's (8.4, 9); where the spec
// leaves the spelling open it is marked GUESS: adapt this file only.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "worldgen/derive/spellbooks.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace p606api {

namespace wsb = worldgen::derive;
namespace wi = worldgen::inspect;

inline p606_f::Tuning spellbooks_tuning(const wd::ContentSet& content) {
    p606_f::Tuning t = p606_f::shipped_tuning();
    for (const wd::KindContent& k : content.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != "spellbooks") continue;
            for (const p606_f::Field& f : p606_f::fields()) {
                if (const wd::Value* v = def.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
        }
    }
    return t;
}
inline p606_f::Tuning engine_default_tuning() {
    const wsb::SpellbooksTuning r{};
    p606_f::Tuning t;
    for (const auto& f : wsb::spellbooks_fields()) t[std::string(f.name)] = r.*(f.member);   
    return t;
}
inline std::vector<std::string> engine_fields() {
    std::vector<std::string> out;
    for (const auto& f : wsb::spellbooks_fields()) out.emplace_back(f.name);
    return out;
}
inline std::vector<std::string> data_messages(const std::string& root) { return p604api::data_messages(root); }

namespace detail {
struct Loaded {
    std::optional<wi::SpellbookIndex> index;
    std::string error;
};
inline Loaded load(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return {std::nullopt, opened.error().message};
    const worldgen::db::WorldReader& r = opened.value();
    auto lh = worldgen::history::load_history(r);
    if (!lh.ok()) return {std::nullopt, lh.error().message};   // 10: both readers give the same first error
    auto sites = wi::SiteIndex::load(r, &lh.value());
    if (!sites.ok()) return {std::nullopt, sites.error().message};
    auto idx = wi::SpellbookIndex::load(r, &lh.value(), &sites.value());
    if (!idx.ok()) return {std::nullopt, idx.error().message};
    return {std::move(idx.value()), ""};
}
inline const wi::SpellbookIndex& idx(const std::string& path) {
    static std::map<std::string, std::shared_ptr<Loaded>> cache;
    auto& slot = cache[path];
    if (!slot) slot = std::make_shared<Loaded>(load(path));
    REQUIRE_MESSAGE(slot->index.has_value(), "SpellbookIndex::load: " << slot->error);
    return *slot->index;
}
inline p606_f::CRow to_row(const wi::SpellbookRow& r) { return {r.id, r.book, r.place, r.state, r.site, r.settlement, r.from_site, r.event}; }
inline std::vector<I64> ids(const std::vector<const wi::SpellbookRow*>& v) {
    std::vector<I64> out;
    for (const auto* r : v) out.push_back(r->id);
    return out;
}
}  // namespace detail

inline std::string index_problem(const std::string& path) { return detail::load(path).error; }
inline std::vector<p606_f::CRow> index_rows(const std::string& path) {
    std::vector<p606_f::CRow> out;
    for (const auto& r : detail::idx(path).rows()) out.push_back(detail::to_row(r));
    return out;
}
inline std::vector<I64> index_of_book(const std::string& path, I64 book) { return detail::ids(detail::idx(path).of_book(book)); }
inline std::vector<I64> index_at_site(const std::string& path, I64 site) { return detail::ids(detail::idx(path).at_site(site)); }
inline std::vector<I64> index_at_settlement(const std::string& path, I64 s) { return detail::ids(detail::idx(path).at_settlement(s)); }
inline bool index_ran(const std::string& path) { return detail::idx(path).ran(); }
inline std::vector<I64> index_from_rows_of_book(const std::vector<p606_f::CRow>& rows, I64 book) {
    std::vector<wi::SpellbookRow> v;
    for (const auto& c : rows) {
        wi::SpellbookRow r{};
        r.id = c[0];
        r.book = c[1];
        r.place = static_cast<int>(c[2]);
        r.state = static_cast<int>(c[3]);
        r.site = c[4];
        r.settlement = c[5];
        r.from_site = c[6];
        r.event = c[7];
        v.push_back(r);
    }
    const wi::SpellbookIndex x = wi::SpellbookIndex::from_rows(std::move(v));
    return detail::ids(x.of_book(book));
}
inline std::string word_place(int place) { return std::string(wi::copy_place_word(place)); }
inline std::string word_state(int state) { return std::string(wi::copy_state_word(state)); }
inline std::optional<std::string> section_text(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto s = wi::spellbooks_section(opened.value());
    if (!s.ok()) return std::nullopt;
    return s.value();
}

// --- the grids (worldgen/tests/data/spellbooks/grids.txt) on the stage's pure function ---------------------------------------
namespace grid_detail {
namespace db = worldgen::db;
using KV = std::map<std::string, std::string>;
struct Grid {
    std::string name;
    I64 E = 1000;
    p606_f::Tuning t = p606_f::shipped_tuning();
    std::vector<std::pair<std::string, KV>> lines;
};
inline KV kv_of(const std::vector<std::string>& t, std::size_t from) {
    KV out;
    for (std::size_t k = from; k < t.size(); ++k) {
        const auto eq = t[k].find('=');
        REQUIRE(eq != std::string::npos);
        out[t[k].substr(0, eq)] = t[k].substr(eq + 1);
    }
    return out;
}
inline std::vector<Grid> parse() {
    std::vector<Grid> out;
    for (const std::string& raw : p606_f::file_lines(p606_f::source_path("worldgen/tests/data/spellbooks/grids.txt"))) {
        const auto t = p606_f::tokens(raw.substr(0, raw.find('#')));
        if (t.empty()) continue;
        if (t[0] == "grid") {
            Grid g;
            if (t.size() > 2 && t[2].rfind("from=", 0) == 0) {
                for (const Grid& b : out) {
                    if (b.name == t[2].substr(5)) g = b;
                }
            }
            g.name = t[1];
            out.push_back(std::move(g));
            continue;
        }
        Grid& g = out.back();
        if (t[0] == "expect") continue;
        if (t[0] == "end") {
            g.E = std::stoll(t.at(1));
            continue;
        }
        const KV kv = kv_of(t, 1);
        if (t[0] == "tuning") {
            for (const auto& [k, v] : kv) g.t[k] = std::stoll(v);
        } else if (t[0] == "drop") {
            std::erase_if(g.lines, [&](const auto& l) { return l.first == kv.at("head") && l.second.count("id") != 0U && l.second.at("id") == kv.at("id"); });
        } else if (t[0] == "set") {
            for (auto& [h, x] : g.lines) {
                if (h != kv.at("head") || x.count("id") == 0U || x.at("id") != kv.at("id")) continue;
                for (const auto& [k, v] : kv) {
                    if (k != "head" && k != "id") x[k] = v;
                }
            }
        } else {
            g.lines.emplace_back(t[0], kv);
        }
    }
    return out;
}
inline I64 g(const KV& kv, const std::string& k, I64 dflt = 0) { return kv.count(k) != 0U ? std::stoll(kv.at(k)) : dflt; }
inline std::optional<I64> o(const KV& kv, const std::string& k) {
    if (kv.count(k) == 0U || kv.at(k) == "-") return std::nullopt;
    return std::stoll(kv.at(k));
}
inline I64 kind_id(const std::string& v) {   // a kind key through the catalogue, else a number
    if (const worldgen::history::KindDef* k = worldgen::history::compiled_event_catalogue().find(v); k != nullptr) return k->id;
    return std::stoll(v);
}
struct Owned {
    std::vector<db::EventRow> events;
    std::vector<db::EventParticipantRow> parts;
    std::vector<db::BookRow> books;
    std::vector<db::FigureRow> figures;
    std::vector<db::SiteRow> sites;
    std::vector<db::DerivedSiteRow> dsites;
    std::vector<db::SettlementRow> settlements;
    std::vector<db::CivilizationRow> civs;
    std::vector<db::FactionRow> factions;
    std::vector<db::GodRow> gods;
    std::vector<db::GuildKindRow> guild_kinds;
    std::vector<db::RelationRow> relations;
    std::vector<db::DungeonTableRow> dungeons;
    std::vector<std::pair<std::int64_t, std::int64_t>> tombs;
    wsb::SpellbooksInput in;
};
// The grid's `tomb` lines as the engine's input `tombs` (figure, rest(f)): the stage takes them from P6-04's
// resting_places, which needs a whole sites input a grid does not have, so the grid's tombs are turned into the same
// pairs by P6-04 7.1 rule 1 with L-S6 (the tombs of one death event, ascending id, paired with its home-dying figures,
// ascending id; a figure not paired takes the smallest tomb of its death event), then caster_tombs keeps the casters.
inline bool grid_died_at_home(const Owned& x, const db::FigureRow& f) {
    if (f.status != 3) return false;
    if (f.role == 1 && f.death_settlement > 0) return true;
    if (f.role != 5 || !f.died) return false;
    const worldgen::history::EventCatalogue& cat = worldgen::history::compiled_event_catalogue();
    const worldgen::history::KindDef* k90 = cat.find("tower_founded");
    const worldgen::history::KindDef* k109 = cat.find("tower_taken_up");
    REQUIRE((k90 != nullptr && k109 != nullptr));
    const auto role_seq = [&](const db::EventRow& e, std::string_view role) -> std::int64_t {
        const worldgen::history::RoleDef* rd = cat.find_id(e.kind)->find_role(role);
        return rd != nullptr ? rd->seq : -1;
    };
    std::int64_t site = 0;
    for (const db::EventRow& e : x.events) {   // ascending id: the last such event wins
        if ((e.kind != k90->id && e.kind != k109->id) || e.year > *f.died) continue;
        const std::int64_t fr = role_seq(e, "figure"), sr = role_seq(e, "site");
        bool names = false;
        std::int64_t s = 0;
        for (const db::EventParticipantRow& p : x.parts) {
            if (p.event != e.id) continue;
            if (p.role == fr && p.entity_id == f.id) names = true;
            if (p.role == sr && s == 0) s = p.entity_id;
        }
        if (names) site = s;
    }
    return site > 0;
}
inline std::vector<std::pair<std::int64_t, std::int64_t>> grid_resting(const Owned& x) {
    std::map<std::int64_t, std::vector<std::int64_t>> by_event;
    for (const db::DerivedSiteRow& d : x.dsites) {
        if (d.kind == 13) by_event[d.origin_event].push_back(d.id);
    }
    std::map<std::int64_t, std::int64_t> keyed;
    for (const auto& [e, tombs] : by_event) {
        std::size_t i = 0;
        for (const db::FigureRow& f : x.figures) {
            if (f.death_event == e && grid_died_at_home(x, f) && i < tombs.size()) keyed[f.id] = tombs[i++];
        }
    }
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    for (const db::FigureRow& f : x.figures) {
        if (const auto it = keyed.find(f.id); it != keyed.end()) {
            out.emplace_back(f.id, it->second);
        } else if (const auto jt = by_event.find(f.death_event); f.death_event != 0 && jt != by_event.end()) {
            out.emplace_back(f.id, jt->second.front());
        }
    }
    return out;
}
inline std::unique_ptr<Owned> inputs(const Grid& w) {
    auto ow = std::make_unique<Owned>();
    Owned& x = *ow;
    const worldgen::history::EventCatalogue& cat = worldgen::history::compiled_event_catalogue();
    for (const auto& [h, kv] : w.lines) {
        if (h == "event") {
            db::EventRow r;
            r.id = g(kv, "id");
            r.year = g(kv, "year");
            r.end_year = r.year;
            r.kind = kind_id(kv.at("kind"));
            x.events.push_back(r);
            const worldgen::history::KindDef* k = cat.find_id(r.kind);
            REQUIRE_MESSAGE(k != nullptr, "grid: no catalogue kind " << r.kind);
            std::vector<std::pair<std::int64_t, std::int64_t>> parts;
            for (const auto& [name, v] : kv) {
                if (name.rfind("r.", 0) != 0) continue;
                const worldgen::history::RoleDef* rd = k->find_role(name.substr(2));
                REQUIRE_MESSAGE(rd != nullptr, "grid: kind " << r.kind << " has no role " << name);
                for (const std::string& e : p603_f::split(v, ',')) parts.emplace_back(rd->seq, std::stoll(e));
            }
            std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            std::int64_t seq = 0;
            for (const auto& [role, e] : parts) x.parts.push_back({r.id, ++seq, role, 0, e});
        } else if (h == "book") {
            db::BookRow r;
            r.id = g(kv, "id");
            r.title = "B" + kv.at("id");
            r.author = g(kv, "author");
            r.site = g(kv, "site");
            r.year = g(kv, "year");
            r.event = g(kv, "event");
            x.books.push_back(r);
        } else if (h == "figure") {
            db::FigureRow r;
            r.id = g(kv, "id");
            r.role = g(kv, "role", 5);
            r.status = g(kv, "status", 3);
            r.died = o(kv, "died");
            r.death_event = g(kv, "death_event");
            r.death_settlement = g(kv, "death_settlement");
            x.figures.push_back(r);
        } else if (h == "site") {
            db::SiteRow r;
            r.id = g(kv, "id");
            r.kind = g(kv, "kind");
            r.settlement = g(kv, "settlement");
            r.origin_event = g(kv, "origin_event");
            r.ended_year = o(kv, "ended");
            r.ending = g(kv, "ending");
            x.sites.push_back(r);
        } else if (h == "tomb") {
            db::DerivedSiteRow r;
            r.id = g(kv, "id");
            r.kind = 13;
            r.settlement = g(kv, "settlement");
            r.origin_event = g(kv, "origin_event");
            x.dsites.push_back(r);
        } else if (h == "settlement") {
            db::SettlementRow r;
            r.id = g(kv, "id");
            r.ruined_year = o(kv, "ruined");
            r.ruin_event = g(kv, "ruin_event");
            x.settlements.push_back(r);
        } else if (h == "civ") {
            db::CivilizationRow r;
            r.id = g(kv, "id");
            r.capital = g(kv, "capital");
            r.ended_year = o(kv, "ended");
            x.civs.push_back(r);
        } else if (h == "faction") {
            db::FactionRow r;
            r.id = g(kv, "id");
            r.kind = g(kv, "kind");
            r.subkind = g(kv, "subkind");
            r.god = g(kv, "god");
            r.founder = g(kv, "founder");
            r.seat = g(kv, "seat");
            r.founding_event = g(kv, "founding_event");
            r.ended_year = o(kv, "ended");
            x.factions.push_back(r);
        } else if (h == "god") {
            db::GodRow r;
            r.id = g(kv, "id");
            r.domain = g(kv, "domain");
            x.gods.push_back(r);
        } else if (h == "faith" || h == "chapter") {
            db::RelationRow r;
            r.a_type = 7;
            r.a_id = g(kv, h == "faith" ? "faction" : "guild");
            r.b_type = h == "faith" ? 3 : 4;
            r.b_id = g(kv, h == "faith" ? "civ" : "settlement");
            r.kind = h == "faith" ? "faith_of" : "chapter";
            r.since = g(kv, "since");
            r.until = o(kv, "until");
            r.since_event = g(kv, "since_event");
            x.relations.push_back(r);
        } else if (h == "dungeon") {
            db::DungeonTableRow r;
            r.site = g(kv, "site");
            r.origin = 1;
            r.goal_type = g(kv, "goal_type");
            r.goal = g(kv, "goal");
            x.dungeons.push_back(r);
        } else {
            FAIL("grid " << w.name << ": unknown line " << h);
        }
    }
    const char* keys[] = {"company", "college", "warband", "coven", "thieves", "assassins"};
    for (I64 k = 0; k < 6; ++k) {
        db::GuildKindRow r;
        r.id = k + 1;
        r.key = keys[k];
        x.guild_kinds.push_back(r);
    }
    const auto by_id = [](auto& v) { std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.id < b.id; }); };
    by_id(x.events);
    by_id(x.books);
    by_id(x.figures);
    by_id(x.sites);
    by_id(x.dsites);
    by_id(x.settlements);
    by_id(x.civs);
    by_id(x.factions);
    by_id(x.gods);
    std::stable_sort(x.parts.begin(), x.parts.end(), [](const auto& a, const auto& b) { return std::make_pair(a.event, a.seq) < std::make_pair(b.event, b.seq); });
    std::stable_sort(x.relations.begin(), x.relations.end(), [](const auto& a, const auto& b) {
        return std::make_tuple(a.a_type, a.a_id, a.b_type, a.b_id, a.kind, a.since) < std::make_tuple(b.a_type, b.a_id, b.b_type, b.b_id, b.kind, b.since);
    });
    std::stable_sort(x.dungeons.begin(), x.dungeons.end(), [](const auto& a, const auto& b) { return a.site < b.site; });
    x.tombs = wsb::caster_tombs(grid_resting(x), x.figures, x.dsites);
    wsb::SpellbooksInput& in = x.in;   // E is not an input: the stage reads ended_year and ruined_year only
    in.events = x.events;
    in.event_participants = x.parts;
    in.books = x.books;
    in.figures = x.figures;
    in.sites = x.sites;
    in.derived_sites = x.dsites;
    in.settlements = x.settlements;
    in.civilizations = x.civs;
    in.factions = x.factions;
    in.gods = x.gods;
    in.guild_kinds = x.guild_kinds;
    in.relations = x.relations;
    in.tombs = x.tombs;
    return ow;
}
inline wsb::SpellbooksTuning tuning_of(const p606_f::Tuning& t) {
    wsb::SpellbooksTuning r;
    for (const auto& f : wsb::spellbooks_fields()) r.*(f.member) = t.at(std::string(f.name));
    return r;
}
}  // namespace grid_detail

inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& name) {
    using namespace grid_detail;
    static const std::vector<Grid> grids = parse();
    const Grid* w = nullptr;
    for (const Grid& x : grids) {
        if (x.name == name) w = &x;
    }
    REQUIRE_MESSAGE(w != nullptr, "no grid " << name);
    const auto o = inputs(*w);
    const auto r = wsb::derive_spellbooks(o->in, tuning_of(w->t));
    std::vector<std::string> out;
    for (const auto& c : r.rows) {
        out.push_back("row " + p606_f::d(c.id) + " " + p606_f::d(c.book) + " " + p606_f::d(c.place) + " " + p606_f::d(c.state) + " " + p606_f::d(c.site) +
                      " " + p606_f::d(c.settlement) + " " + p606_f::d(c.from_site) + " " + p606_f::d(c.event));
    }
    out.push_back("lost " + p606_f::d(r.lost));
    out.push_back("remnants " + p606_f::d(r.remnants));
    return out;
}

}  // namespace p606api
