#pragma once

// P6-04a integration (docs/specs/p6-04a-dungeon-prizes.md r1): the only file of the P6-04a tests that calls the new
// library API. Compiled only with UNMAPPED_P604A_API (p6_04a_api.hpp). Every library name below is the spec's (12.4,
// 13); where the spec leaves the exact spelling open it is marked GUESS: adapt this file only.

#include <algorithm>
#include <array>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "worldgen/derive/sites.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace p604aapi {

namespace ws = worldgen::derive;
namespace wi = worldgen::inspect;

inline p604a_f::Tuning prizes_tuning(const wd::ContentSet& content) {
    p604a_f::Tuning t = p604a_f::shipped_tuning();
    for (const auto& [k, v] : p604a_f::absent_fields()) t[k] = v;   // round 2: a field the data does not hold is absent
    for (const wd::KindContent& k : content.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != "prizes") continue;
            for (const p604a_f::Field& f : p604a_f::fields()) {
                if (const wd::Value* v = def.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
        }
    }
    return t;
}

inline p604a_f::Tuning engine_default_tuning() {
    const ws::PrizesTuning r{};   // GUESS: the struct's name (12.4 names prizes_tuning_from); its members are 10's fields
    return {{"lure_cells", r.lure_cells}, {"den_max_cells", r.den_max_cells}, {"den_menace_min", r.den_menace_min},
            {"ended_temple_relics", r.ended_temple_relics}, {"lesser_max", r.lesser_max}, {"cache_sacked", r.cache_sacked},
            {"cache_overrun", r.cache_overrun}, {"cache_plague", r.cache_plague}, {"cache_famine", r.cache_famine}, {"cache_left", r.cache_left},
            {"cache_fled", r.cache_fled}, {"order_arms", r.order_arms}, {"tower_staff", r.tower_staff}, {"temple_relic", r.temple_relic},
            {"smithwork", r.smithwork}, {"leavings", r.leavings}, {"spoils", r.spoils}, {"ore", r.ore}, {"ore_lost", r.ore_lost},
            {"mine_smith", r.mine_smith}, {"offerings", r.offerings}, {"sanctum_relic", r.sanctum_relic}, {"grave_goods", r.grave_goods},
            {"regalia", r.regalia}, {"caster_staff", r.caster_staff}, {"barrow_arms", r.barrow_arms},
            {"town_worth_permille", r.town_worth_permille}, {"leavings_worth_permille", r.leavings_worth_permille},
            {"ore_worth_per_level", r.ore_worth_per_level}, {"offerings_worth", r.offerings_worth},
            {"grave_worth_permille", r.grave_worth_permille}, {"worth_max", r.worth_max}, {"long_reign_years", r.long_reign_years}
#if defined(UNMAPPED_P604A_R2)
            , {"lure_neighbours", r.lure_neighbours}, {"floor_item", r.floor_item}
            , {"floor_findables", r.floor_findables}, {"floor_guard", r.floor_guard}, {"floor_realm_of_record", r.floor_realm_of_record}
            , {"floor_relic_weight", r.floor_relic_weight}, {"floor_staff_weight", r.floor_staff_weight}
            , {"floor_regalia_weight", r.floor_regalia_weight}, {"floor_quality", r.floor_quality}, {"floor_raid_dead", r.floor_raid_dead}
            , {"floor_raid_count", r.floor_raid_count}, {"floor_last_resort", r.floor_last_resort}   // GUESS-R2: the members' names are the fields'
#endif
    };
}

inline p604a_f::PRow to_row(const wi::PrizeRow& p) {
    return {p.id, p.site, p.kind, p.subkind, p.ref, p.quality, p.worth, p.civ, p.figure, p.source_event};
}
inline std::vector<p604a_f::PRow> index_prizes(const std::string& path) {
    std::vector<p604a_f::PRow> out;
    for (const wi::PrizeRow& p : p604api::idx(path).prizes()) out.push_back(to_row(p));
    return out;
}
inline std::vector<I64> index_prizes_of(const std::string& path, I64 site) {
    std::vector<I64> out;
    for (const wi::PrizeRow* p : p604api::idx(path).prizes_of(site)) out.push_back(p->id);
    return out;
}
inline std::optional<p604a_f::PRow> index_prize(const std::string& path, I64 id) {
    const wi::PrizeRow* p = p604api::idx(path).prize(id);
    if (p == nullptr) return std::nullopt;
    return to_row(*p);
}
inline I64 index_dungeon_of_artifact(const std::string& path, I64 artifact) { return p604api::idx(path).dungeon_of_artifact(artifact); }

inline std::vector<I64> index_from_rows_prizes(const std::vector<p604a_f::PRow>& prizes, I64 site) {
    std::vector<wi::PrizeRow> rows;
    std::vector<wi::DungeonRow> dungeons;
    std::set<I64> sites;
    for (const auto& r : prizes) {
        wi::PrizeRow p{};
        p.id = r[0];
        p.site = r[1];
        p.kind = static_cast<int>(r[2]);
        p.subkind = static_cast<int>(r[3]);
        p.ref = r[4];
        p.quality = static_cast<int>(r[5]);
        p.worth = r[6];
        p.civ = r[7];
        p.figure = r[8];
        p.source_event = r[9];
        rows.push_back(p);
        sites.insert(r[1]);
    }
    for (const I64 s : sites) {
        wi::DungeonRow g{};
        g.site = s;
        dungeons.push_back(g);
    }
    const wi::SiteIndex idx = wi::SiteIndex::from_rows({}, std::move(dungeons), {}, std::move(rows), 64);   // the new overload (13)
    std::vector<I64> out;
    for (const wi::PrizeRow* p : idx.prizes_of(site)) out.push_back(p->id);
    return out;
}
inline std::size_t index_from_rows_old_prizes() {
    const wi::SiteIndex idx = wi::SiteIndex::from_rows({}, {}, {}, 64);   // the old overload: no prizes
    return idx.prizes().size();
}

inline std::string word_prize_kind(int kind) { return std::string(wi::prize_kind_word(kind)); }
inline std::string word_item_class(int c) { return std::string(wi::item_class_word(c)); }
inline std::string word_quality(int q) { return std::string(wi::quality_word(q)); }
inline std::string word_cache(int k) { return std::string(wi::cache_word(k)); }

inline std::vector<std::string> engine_glyph_den() {
    wi::Glyph g;
    try {
        g = wi::marker_glyph(wi::GlyphKey{static_cast<std::uint8_t>(p604a_f::GLYPH_DEN), false, false});
    } catch (const worldgen::FatalError&) {
        return {};
    }
    const auto n = static_cast<std::size_t>(2 * g.radius + 1);
    std::vector<std::string> out;
    for (std::size_t j = 0; j < n; ++j) {
        std::string row;
        for (std::size_t i = 0; i < n; ++i) {
            const auto c = g.cells[j * n + i];
            row += c == wi::GLYPH_FILL ? 'F' : c == wi::GLYPH_INK ? 'K' : c == wi::GLYPH_NONE ? '.' : '?';
        }
        out.push_back(row);
    }
    return out;
}

// INTEGRATION item 3 of p6_04a_api.hpp (bound at integration): the stage's rules (derive_sites) on a hand-made grid of
// worldgen/tests/data/prizes/grids.txt, parsed here as the reference's parse_grids does, in the reference's line format.
// The engine exposes no per-source trial list and no in-memory report, so only the lines of GRID_ENGINE_HEADS are
// produced; the unit test compares them with the golden's lines of the same heads.
inline const std::vector<std::string>& grid_engine_heads() {
    static const std::vector<std::string> h = {"L", "den", "den_fallbacks", "lost", "dungeon", "prize", "link"};
    return h;
}
namespace grid_detail {
namespace db = worldgen::db;
struct GridWorld {
    std::string name;
    std::int64_t N = 0, E = 0;
    std::uint64_t seed = 0;
    p604_f::Tuning ts;
    p604a_f::Tuning tp;
    std::vector<std::int64_t> region, water;
    std::vector<std::vector<std::string>> lines;   // the record lines (tokens), in file order
};
inline std::vector<std::string> toks(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (const char c : s) {
        if (c == ' ' || c == '\t') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}
inline std::vector<GridWorld> parse() {
    std::ifstream in(std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/worldgen/tests/data/prizes/grids.txt", std::ios::binary);
    REQUIRE(in.good());
    std::vector<GridWorld> out;
    std::string block;
    std::vector<std::string> rows;
    for (std::string raw; std::getline(in, raw);) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        if (!block.empty()) {
            const auto t = toks(raw);
            rows.push_back(t.empty() ? std::string() : t[0]);
            GridWorld& w = out.back();
            if (static_cast<std::int64_t>(rows.size()) == w.N) {
                std::vector<std::int64_t> v;
                for (const std::string& r : rows) {
                    for (const char ch : r) {
                        if (block == "regions") v.push_back(ch >= 'a' ? ch - 'a' + 10 : ch - '0');
                        else v.push_back(ch == '.' ? 0 : ch == 'r' ? 1 : ch == 'o' ? 2 : 3);
                    }
                }
                REQUIRE(static_cast<std::int64_t>(v.size()) == w.N * w.N);
                (block == "regions" ? w.region : w.water) = v;
                block.clear();
                rows.clear();
            }
            continue;
        }
        const auto t = toks(raw.substr(0, raw.find('#')));
        if (t.empty()) continue;
        if (t[0] == "grid") {
            GridWorld g;
            g.name = t.at(1);
            g.ts = p604_f::shipped_tuning();
            g.tp = p604a_f::r1_tuning();   // round 2: the grids' base is the spec r1 table with the new fields absent
            if (t.size() > 2 && t[2].rfind("from=", 0) == 0) {
                const std::string base = t[2].substr(5);
                for (const GridWorld& b : out) {
                    if (b.name == base) {
                        g = b;
                        g.name = t.at(1);
                    }
                }
            }
            out.push_back(std::move(g));
            continue;
        }
        GridWorld& w = out.back();
        if (t[0] == "size") w.N = std::stoll(t.at(1));
        else if (t[0] == "seed") w.seed = std::stoull(t.at(1));
        else if (t[0] == "end") w.E = std::stoll(t.at(1));
        else if (t[0] == "regions" || t[0] == "water") block = t[0];
        else if (t[0] == "expect") continue;
        else if (t[0] == "tuning") {
            for (const auto& [k, v] : p604_f::kv_of(t, 1)) {
                if (w.tp.count(k) != 0U) w.tp[k] = std::stoll(v);
                else if (w.ts.count(k) != 0U) w.ts[k] = std::stoll(v);
                else FAIL("unknown tuning field " << k);
            }
        } else {
            w.lines.push_back(t);
        }
    }
    return out;
}
struct Owned {
    std::vector<std::int64_t> water, walk, region, elev;
    std::vector<db::RegionRow> regions;
    std::vector<db::EventRow> events;
    std::vector<db::EventParticipantRow> parts;
    std::vector<db::EventValueRow> values;
    std::vector<db::EventCauseRow> causes;
    std::vector<db::SettlementRow> settlements;
    std::vector<db::SettlementCensusRow> census;
    std::vector<db::SiteRow> sites;
    std::vector<db::FigureRow> figures;
    std::vector<db::MonsterRow> monsters;
    std::vector<db::MonsterKindRow> kinds;
    std::vector<db::BeastRow> beasts;
    std::vector<db::BeastPopulationRow> pops;
    std::vector<db::ArtifactHoldingRow> holdings;
    std::vector<db::BookRow> books;
    std::vector<db::FactionRow> factions;
    std::vector<db::ArtifactRow> artifacts;
    std::vector<db::GodRow> gods;
    std::vector<db::RelationRow> relations;
    std::vector<db::RegionBorderRow> borders;   // round 2 (L-P11)
    ws::SitesInput in;
};
inline std::int64_t g(const std::map<std::string, std::string>& kv, const std::string& k, std::int64_t d = 0) {
    const auto it = kv.find(k);
    return it == kv.end() ? d : std::stoll(it->second);
}
inline std::optional<std::int64_t> o(const std::map<std::string, std::string>& kv, const std::string& k) {
    const auto it = kv.find(k);
    if (it == kv.end() || it->second == "-") return std::nullopt;
    return std::stoll(it->second);
}
template <class Row, class Key>
inline void sort_by(std::vector<Row>& v, Key key) {
    std::stable_sort(v.begin(), v.end(), [&](const Row& a, const Row& b) { return key(a) < key(b); });
}
inline std::unique_ptr<Owned> inputs(const GridWorld& w) {
    auto ow = std::make_unique<Owned>();
    Owned& x = *ow;
    const std::int64_t N = w.N;
    x.region = w.region;
    x.water = w.water.empty() ? std::vector<std::int64_t>(static_cast<std::size_t>(N * N), 0) : w.water;
    x.walk.assign(static_cast<std::size_t>(N * N), 1);
    x.elev.assign(static_cast<std::size_t>(N * N), 0);
    std::map<std::int64_t, std::array<std::int64_t, 6>> b;   // region -> x0 y0 x1 y1 seed_x seed_y
    for (std::int64_t c = 0; c < N * N; ++c) {
        const std::int64_t r = x.region[static_cast<std::size_t>(c)];
        if (r == 0) continue;
        const std::int64_t cx = c % N, cy = c / N;
        auto it = b.find(r);
        if (it == b.end()) b[r] = {cx, cy, cx, cy, cx, cy};
        else it->second = {std::min(it->second[0], cx), std::min(it->second[1], cy), std::max(it->second[2], cx),
                           std::max(it->second[3], cy), it->second[4], it->second[5]};
    }
    for (const auto& [id, a] : b) {
        db::RegionRow r;
        r.id = id;
        r.x_min = a[0];
        r.y_min = a[1];
        r.x_max = a[2];
        r.y_max = a[3];
        r.seed_x = a[4];
        r.seed_y = a[5];
        x.regions.push_back(r);
    }
    const auto reg = [&](std::int64_t cx, std::int64_t cy) { return x.region[static_cast<std::size_t>(cy * N + cx)]; };
    const worldgen::history::EventCatalogue& cat = worldgen::history::compiled_event_catalogue();
    for (const auto& t : w.lines) {
        const auto kv = p604_f::kv_of(t, 1);
        const std::string& h = t[0];
        if (h == "settlement") {
            db::SettlementRow r;
            r.id = g(kv, "id");
            r.x = g(kv, "x");
            r.y = g(kv, "y");
            r.region = reg(r.x, r.y);
            r.founded_year = g(kv, "founded");
            r.ruined_year = o(kv, "ruined");
            r.ruin_event = g(kv, "ruin_event");
            r.owner_civ = g(kv, "owner");
            r.founder_civ = r.owner_civ;
            r.kind = g(kv, "kind", 3);
            r.status = r.ruined_year ? 3 : 1;
            r.population = g(kv, "population");
            r.ending = g(kv, "ending");
            x.settlements.push_back(r);
        } else if (h == "census") {
            db::SettlementCensusRow r;
            r.settlement = g(kv, "settlement");
            r.year = g(kv, "year");
            r.population = g(kv, "population");
            x.census.push_back(r);
        } else if (h == "site") {
            db::SiteRow r;
            r.id = g(kv, "id");
            r.kind = g(kv, "kind");
            r.x = g(kv, "x");
            r.y = g(kv, "y");
            r.region = reg(r.x, r.y);
            r.settlement = g(kv, "settlement");
            r.founder_civ = g(kv, "civ");
            r.monster = g(kv, "monster");
            r.origin_year = g(kv, "origin_year");
            r.origin_event = g(kv, "origin_event");
            r.ended_year = o(kv, "ended");
            r.ending_event = g(kv, "ending_event");
            r.ending = g(kv, "ending");
            x.sites.push_back(r);
        } else if (h == "event") {
            db::EventRow r;
            r.id = g(kv, "id");
            r.year = g(kv, "year");
            r.end_year = r.year;
            r.kind = g(kv, "kind");
            r.region = g(kv, "region");
            x.events.push_back(r);
            const worldgen::history::KindDef* k = cat.find_id(r.kind);
            REQUIRE_MESSAGE(k != nullptr, "grid: no catalogue kind " << r.kind);
            std::vector<std::pair<std::int64_t, std::int64_t>> parts, vals;
            std::vector<std::int64_t> cs;
            for (const auto& [name, v] : kv) {
                if (name.rfind("r.", 0) == 0) {
                    const worldgen::history::RoleDef* rd = k->find_role(name.substr(2));
                    REQUIRE_MESSAGE(rd != nullptr, "grid: kind " << r.kind << " has no role " << name);
                    for (const std::string& e : p603_f::split(v, ',')) parts.emplace_back(rd->seq, std::stoll(e));
                } else if (name.rfind("v.", 0) == 0) {
                    const std::int64_t vs = k->value_seq(name.substr(2));
                    REQUIRE_MESSAGE(vs > 0, "grid: kind " << r.kind << " has no value " << name);
                    vals.emplace_back(vs, std::stoll(v));
                } else if (name == "causes") {
                    for (const std::string& e : p603_f::split(v, ',')) cs.push_back(std::stoll(e));
                }
            }
            std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& c) { return a.first < c.first; });
            std::int64_t seq = 0;
            for (const auto& [role, e] : parts) x.parts.push_back({r.id, ++seq, role, 0, e});
            std::sort(vals.begin(), vals.end());
            for (const auto& [vs, v] : vals) x.values.push_back({r.id, vs, v});
            std::sort(cs.begin(), cs.end());
            for (const std::int64_t c : cs) x.causes.push_back({r.id, c});
        } else if (h == "figure") {
            db::FigureRow r;
            r.id = g(kv, "id");
            r.role = g(kv, "role");
            r.status = g(kv, "status");
            r.civ = g(kv, "civ");
            r.died = o(kv, "died");
            r.death_event = g(kv, "death_event");
            r.death_region = g(kv, "death_region");
            r.death_settlement = g(kv, "death_settlement");
            x.figures.push_back(r);
        } else if (h == "monster") {
            db::MonsterRow r;
            r.id = g(kv, "id");
            r.kind = g(kv, "kind", 1);
            r.lair_site = g(kv, "lair");
            r.status = g(kv, "status");
            r.hoard = g(kv, "hoard");
            r.death_event = g(kv, "death_event");
            x.monsters.push_back(r);
        } else if (h == "monsterkind") {
            db::MonsterKindRow r;
            r.id = g(kv, "id");
            r.wake = g(kv, "wake");
            r.name = kv.count("name") != 0U ? kv.at("name") : "k" + std::to_string(r.id);
            x.kinds.push_back(r);
        } else if (h == "beast") {
            db::BeastRow r;
            r.id = g(kv, "id");
            r.menace = g(kv, "menace");
            r.plural = kv.count("plural") != 0U ? kv.at("plural") : "b" + std::to_string(r.id);
            x.beasts.push_back(r);
        } else if (h == "pop") {
            x.pops.push_back({g(kv, "region"), g(kv, "beast"), g(kv, "year"), g(kv, "count")});
        } else if (h == "holding") {
            db::ArtifactHoldingRow r;
            r.artifact = g(kv, "artifact");
            r.seq = g(kv, "seq", 1);
            r.from_year = g(kv, "from");
            r.to_year = o(kv, "to");
            r.state = g(kv, "state");
            r.holder_type = g(kv, "type");
            r.holder = g(kv, "holder");
            r.region = g(kv, "region");
            r.settlement = g(kv, "settlement");
            r.site = g(kv, "site");
            r.x = g(kv, "x");
            r.y = g(kv, "y");
            r.event = g(kv, "event");
            x.holdings.push_back(r);
        } else if (h == "artifact") {
            db::ArtifactRow r;
            r.id = g(kv, "id");
            r.civ = g(kv, "civ");
            r.god = g(kv, "god");
            r.maker_civ = g(kv, "maker_civ");
            r.made_event = g(kv, "made_event");
            x.artifacts.push_back(r);
        } else if (h == "god") {
            db::GodRow r;
            r.id = g(kv, "id");
            r.camp = g(kv, "camp");
            x.gods.push_back(r);
        } else if (h == "faction") {
            db::FactionRow r;
            r.id = g(kv, "id");
            r.status = g(kv, "status");
            x.factions.push_back(r);
        } else if (h == "book") {
            db::BookRow r;
            r.id = g(kv, "id");
            r.author = g(kv, "author");
            x.books.push_back(r);
        } else if (h == "border") {   // round 2 (L-P11): a region_border row, a < b
            db::RegionBorderRow r{};
            r.a = std::min(g(kv, "a"), g(kv, "b"));
            r.b = std::max(g(kv, "a"), g(kv, "b"));
            x.borders.push_back(r);
        } else if (h == "ruled") {
            db::RelationRow r;
            r.a_type = 6;
            r.a_id = g(kv, "figure");
            r.b_type = 3;
            r.b_id = g(kv, "civ");
            r.kind = "ruled";
            r.since = g(kv, "since");
            r.until = o(kv, "until");
            r.since_event = g(kv, "since_event");
            r.until_event = g(kv, "until_event");
            x.relations.push_back(r);
        } else {
            FAIL("grid " << w.name << ": unknown line " << h);
        }
    }
    sort_by(x.events, [](const db::EventRow& r) { return r.id; });
    sort_by(x.parts, [](const db::EventParticipantRow& r) { return r.event; });
    sort_by(x.values, [](const db::EventValueRow& r) { return r.event; });
    sort_by(x.causes, [](const db::EventCauseRow& r) { return r.event; });
    sort_by(x.settlements, [](const db::SettlementRow& r) { return r.id; });
    sort_by(x.census, [](const db::SettlementCensusRow& r) { return std::make_pair(r.settlement, r.year); });
    sort_by(x.sites, [](const db::SiteRow& r) { return r.id; });
    sort_by(x.figures, [](const db::FigureRow& r) { return r.id; });
    sort_by(x.monsters, [](const db::MonsterRow& r) { return r.id; });
    sort_by(x.kinds, [](const db::MonsterKindRow& r) { return r.id; });
    sort_by(x.beasts, [](const db::BeastRow& r) { return r.id; });
    sort_by(x.pops, [](const db::BeastPopulationRow& r) { return std::make_tuple(r.region, r.beast, r.year); });
    sort_by(x.holdings, [](const db::ArtifactHoldingRow& r) { return std::make_pair(r.artifact, r.seq); });
    sort_by(x.artifacts, [](const db::ArtifactRow& r) { return r.id; });
    sort_by(x.gods, [](const db::GodRow& r) { return r.id; });
    sort_by(x.factions, [](const db::FactionRow& r) { return r.id; });
    sort_by(x.books, [](const db::BookRow& r) { return r.id; });
    sort_by(x.borders, [](const db::RegionBorderRow& r) { return std::make_pair(r.a, r.b); });
    sort_by(x.relations, [](const db::RelationRow& r) { return std::make_tuple(r.b_id, r.since_event, r.a_id); });
    ws::SitesInput& in = x.in;
    in.seed = w.seed;
    in.n = static_cast<std::int32_t>(N);
    in.end_year = w.E;
    in.water = x.water;
    in.walk_area = x.walk;
    in.region = x.region;
    in.elevation = x.elev;
    in.regions = x.regions;
    in.events = x.events;
    in.event_participants = x.parts;
    in.event_values = x.values;
    in.event_causes = x.causes;
    in.settlements = x.settlements;
    in.sites = x.sites;
    in.figures = x.figures;
    in.monsters = x.monsters;
    in.monster_kinds = x.kinds;
    in.artifact_holdings = x.holdings;
    in.books = x.books;
    in.factions = x.factions;
    in.artifacts = x.artifacts;
    in.gods = x.gods;
    in.relations = x.relations;
    in.beasts = x.beasts;
    in.beast_populations = x.pops;
    in.settlement_census = x.census;
#if defined(UNMAPPED_P604A_R2)
    in.region_borders = x.borders;   // GUESS-R2: the member name of SitesInput's region_border rows
#endif
    return ow;
}
inline ws::PrizesTuning prizes_of(const p604a_f::Tuning& t) {
    ws::PrizesTuning r;
    for (const ws::PrizesField& f : ws::prizes_fields()) r.*(f.member) = t.count(std::string(f.name)) != 0U ? t.at(std::string(f.name)) : 0;   // P6-07b: absent = 0
    return r;
}
template <class... T>
inline std::string join(T... v) {
    std::string s;
    ((s += (s.empty() ? "" : " ") + std::to_string(v)), ...);
    return s;
}
}  // namespace grid_detail

inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& name) {
    using namespace grid_detail;
    static const std::vector<GridWorld> grids = parse();
    const GridWorld* w = nullptr;
    for (const GridWorld& x : grids) {
        if (x.name == name) w = &x;
    }
    REQUIRE_MESSAGE(w != nullptr, "no grid " << name);
    const auto o = inputs(*w);
    const ws::SitesResult r = ws::derive_sites(o->in, p604api::to_tuning(w->ts), prizes_of(w->tp));
    std::int64_t L = 0;
    for (const auto& d : r.derived) {
        if (d.kind >= 11 && d.kind <= 15) L = std::max(L, d.id);
    }
    if (L == 0) {
        for (const auto& s : o->sites) L = std::max(L, s.id);
    }
    std::vector<std::string> out{"L " + std::to_string(L)};
    for (std::size_t i = 0; i < r.derived.size(); ++i) {
        const auto& d = r.derived[i];
        if (d.kind != 16) continue;
        out.push_back("den " + join(d.id, d.kind, d.region, d.x, d.y, d.settlement, d.founder_civ, d.origin_year, d.origin_event) +
                      " level " + std::to_string(r.levels.at(i)));
    }
    out.push_back("den_fallbacks " + std::to_string(r.den_fallbacks));
    std::map<std::int64_t, std::string> lost;
    for (const auto& p : r.prizes) {
        if (p.kind == 1 && p.subkind != 1) lost[p.ref] = std::string(p.subkind == 2 ? "carried " : "denned ") + std::to_string(p.site);
    }
    // laid lines: the qualifying laid artifacts (state 4, or state 6 at an ended temple) among the kind-1 rows
    std::map<std::int64_t, const worldgen::db::ArtifactHoldingRow*> open;
    for (const auto& h : o->holdings) {
        if (!h.to_year) open[h.artifact] = &h;
    }
    std::set<std::int64_t> ended_temples;
    for (const auto& s : o->sites) {
        if (s.kind == 6 && s.ended_year) ended_temples.insert(s.id);
    }
    for (const auto& p : r.prizes) {
        if (p.kind != 1 || p.subkind != 1) continue;
        const auto* h = open.at(p.ref);
        const bool q = h->state == 4 || (h->state == 6 && w->tp.at("ended_temple_relics") == 1 && ended_temples.count(h->site) != 0U);
        if (q) lost[p.ref] = "laid " + std::to_string(p.site);
    }
    for (const auto& [a, how] : lost) out.push_back("lost " + std::to_string(a) + " " + how);
    for (const auto& d : r.dungeons) out.push_back("dungeon " + join(d.site, d.origin, d.inhabitant_type, d.inhabitant, d.goal_type, d.goal, d.levels));
    for (const auto& p : r.prizes)
        out.push_back("prize " + join(p.id, p.site, p.kind, p.subkind, p.ref, p.quality, p.worth, p.civ, p.figure, p.source_event));
    for (const auto& l : r.links) {
        if (l.site > L || l.link == 4) out.push_back("link " + join(l.event, l.site, l.link));
    }
    return out;
}

}  // namespace p604aapi
