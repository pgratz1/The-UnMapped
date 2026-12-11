// P6-02 13.2 (schema 21): the reader checks R1 to R13 of roads, passes and
// the sea, one function for both history readers (HistoryView::load and the
// digest's read_history_tables), called after the order checks, so both give
// the same first error.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace worldgen::history {

namespace {

std::string text(std::int64_t v) {
    return db::format_i64(v);
}

constexpr std::int64_t SETTLEMENT_TYPE = 4;
constexpr std::int64_t SITE_TYPE = 9;
constexpr std::int64_t HARBOUR = 10;

// Lookups over the stored log, by event id (as order_checks.cpp).
class RLog {
public:
    explicit RLog(const RoadTables& t)
        : t_(t), parts_(t.events.size()), vals_(t.events.size()), causes_(t.events.size()) {
        const auto spans = [](auto rows, std::vector<std::pair<std::size_t, std::size_t>>& out) {
            for (std::size_t i = 0; i < rows.size(); ++i) {
                const std::int64_t e = rows[i].event;
                if (e >= 1 && static_cast<std::uint64_t>(e) <= out.size()) {
                    auto& r = out[static_cast<std::size_t>(e - 1)];
                    if (r.first == r.second) {
                        r = {i, i};
                    }
                    r.second = i + 1;
                }
            }
        };
        spans(t.participants, parts_);
        spans(t.values, vals_);
        spans(t.causes, causes_);
        for (std::size_t i = 0; i < t.events.size(); ++i) {
            if (t.events[i].id != static_cast<std::int64_t>(i) + 1) {
                throw FatalError("history: digest: event ids are not dense");
            }
        }
    }

    [[nodiscard]] const db::EventRow* row(std::int64_t e) const noexcept {
        return e >= 1 && static_cast<std::uint64_t>(e) <= t_.events.size() ? &t_.events[static_cast<std::size_t>(e - 1)]
                                                                            : nullptr;
    }
    [[nodiscard]] std::int64_t year(std::int64_t e) const noexcept {
        const db::EventRow* r = row(e);
        return r != nullptr ? r->year : -1;
    }
    [[nodiscard]] std::string_view key(std::int64_t e) const noexcept {
        const db::EventRow* r = row(e);
        const KindDef* k = r != nullptr ? t_.catalogue->find_id(r->kind) : nullptr;
        return k != nullptr ? std::string_view(k->key) : std::string_view();
    }
    // Every entity of role `name`, in the stored (emitter's) order.
    [[nodiscard]] std::vector<std::int64_t> roles(std::int64_t e, std::string_view name) const {
        std::vector<std::int64_t> out;
        const db::EventRow* er = row(e);
        const KindDef* k = er != nullptr ? t_.catalogue->find_id(er->kind) : nullptr;
        const RoleDef* r = k != nullptr ? k->find_role(name) : nullptr;
        if (r == nullptr) {
            return out;
        }
        const auto [a, b] = parts_[static_cast<std::size_t>(e - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t_.participants[i].role == r->seq) {
                out.push_back(t_.participants[i].entity_id);
            }
        }
        return out;
    }
    [[nodiscard]] std::int64_t role(std::int64_t e, std::string_view name) const {
        const std::vector<std::int64_t> r = roles(e, name);
        return r.empty() ? 0 : r.front();
    }
    [[nodiscard]] std::vector<std::int64_t> causes(std::int64_t e) const {
        std::vector<std::int64_t> out;
        if (row(e) == nullptr) {
            return out;
        }
        const auto [a, b] = causes_[static_cast<std::size_t>(e - 1)];
        for (std::size_t i = a; i < b; ++i) {
            out.push_back(t_.causes[i].cause);
        }
        return out;
    }
    [[nodiscard]] bool cites(std::int64_t e, std::int64_t c) const {
        const std::vector<std::int64_t> cs = causes(e);
        return std::find(cs.begin(), cs.end(), c) != cs.end();
    }
    // The value of key `name`, -1 none (also when the catalogue lacks it). Audit A2: a value the
    // writer omits when 0 (value_omitted_when_zero: `landing` and `gate`) reads 0 when its row is missing.
    [[nodiscard]] std::int64_t value(std::int64_t e, std::string_view name) const noexcept {
        const db::EventRow* er = row(e);
        const KindDef* k = er != nullptr ? t_.catalogue->find_id(er->kind) : nullptr;
        const std::int64_t seq = k != nullptr ? k->value_seq(name) : 0;
        if (seq < 1) {
            return -1;
        }
        const auto [a, b] = vals_[static_cast<std::size_t>(e - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t_.values[i].seq == seq) {
                return t_.values[i].value;
            }
        }
        return value_omitted_when_zero(k->key, name) ? 0 : -1;
    }

private:
    const RoadTables& t_;
    std::vector<std::pair<std::size_t, std::size_t>> parts_, vals_, causes_;
};

bool is_battle(std::string_view k) {
    return k == "battle" || k == "battle_at_pass" || k == "allied_battle" || k == "battle_led";
}

}  // namespace

std::optional<std::string> read_road_pass_rows(const db::WorldReader& world, std::vector<db::PassRow>& out) {
    db::Result<std::vector<std::vector<db::ColumnValue>>> rows = world.table_rows(db::PASS_TABLE);
    if (!rows.ok()) {
        return rows.error().message;
    }
    out.clear();
    std::size_t n = 0;
    for (const std::vector<db::ColumnValue>& row : rows.value()) {
        ++n;
        bool ok = row.size() == 9 && row[8].type == db::ValueType::blob;
        for (std::size_t k = 0; ok && k < 8; ++k) {
            ok = row[k].type == db::ValueType::integer;
        }
        if (!ok) {
            return "corrupt table 'pass': row " + text(static_cast<std::int64_t>(n)) + ": malformed";
        }
        db::PassRow p;
        p.id = row[0].integer;
        p.range_id = row[1].integer;
        p.kind = row[2].integer;
        p.capped = row[3].integer;
        p.col_x = row[4].integer;
        p.col_y = row[5].integer;
        p.saddle_dm = row[6].integer;
        p.col_dm = row[7].integer;
        p.path.assign(row[8].bytes.begin(), row[8].bytes.end());
        out.push_back(std::move(p));
    }
    return std::nullopt;
}

std::optional<std::string> road_tables_problem(const RoadTables& t) {
    if (t.catalogue == nullptr || t.catalogue->find("road_built") == nullptr) {
        return std::nullopt;  // an older catalogue: no road kinds
    }
    const RLog log(t);
    const auto settlement = [&t](std::int64_t s) -> const db::SettlementRow* {
        return s >= 1 && static_cast<std::uint64_t>(s) <= t.settlements.size() &&
                       t.settlements[static_cast<std::size_t>(s - 1)].id == s
                   ? &t.settlements[static_cast<std::size_t>(s - 1)]
                   : nullptr;
    };
    const auto civ = [&t](std::int64_t c) -> const db::CivilizationRow* {
        return c >= 1 && static_cast<std::uint64_t>(c) <= t.civilizations.size() &&
                       t.civilizations[static_cast<std::size_t>(c - 1)].id == c
                   ? &t.civilizations[static_cast<std::size_t>(c - 1)]
                   : nullptr;
    };
    const auto site = [&t](std::int64_t s) -> const db::SiteRow* {
        return s >= 1 && static_cast<std::uint64_t>(s) <= t.sites.size() && t.sites[static_cast<std::size_t>(s - 1)].id == s
                   ? &t.sites[static_cast<std::size_t>(s - 1)]
                   : nullptr;
    };
    const auto landmass = [&t](std::int64_t r) -> std::int64_t {
        return r >= 1 && static_cast<std::uint64_t>(r) <= t.regions.size() ? t.regions[static_cast<std::size_t>(r - 1)].landmass
                                                                          : -1;
    };
    const auto region_of = [&](std::int64_t s) -> std::int64_t {
        const db::SettlementRow* r = settlement(s);
        return r != nullptr ? r->region : -1;
    };
    // F-I10's owner at year y (the latest census row at or before y, or the one before y).
    const auto owned_at = [&t](std::int64_t u, std::int64_t y, std::int64_t c) {
        const auto lo = std::lower_bound(t.census.begin(), t.census.end(), u,
                                         [](const db::SettlementCensusRow& r, std::int64_t s) { return r.settlement < s; });
        std::int64_t at = -1, before = -1;
        for (auto it = lo; it != t.census.end() && it->settlement == u; ++it) {
            if (it->year <= y) {
                at = it->owner_civ;
            }
            if (it->year < y) {
                before = it->owner_civ;
            }
        }
        return at == c || before == c;
    };
    const auto open_at = [](const db::SiteRow& s, std::int64_t y) {
        return s.origin_year <= y && (!s.ended_year || *s.ended_year >= y);
    };
    std::set<std::pair<std::int64_t, std::int64_t>> border_pairs;
    std::map<std::pair<std::int64_t, std::int64_t>, const db::RegionBorderRow*> border_row;
    for (const db::RegionBorderRow& b : t.borders) {
        const auto k = std::make_pair(std::min(b.a, b.b), std::max(b.a, b.b));
        border_pairs.insert(k);
        border_row.emplace(k, &b);
    }
    std::map<std::int64_t, const db::PassRow*> pass_of;
    for (const db::PassRow& p : t.passes) {
        pass_of.emplace(p.id, &p);
    }

    // R1.
    std::set<std::int64_t> harbour_towns;
    for (const db::SiteRow& s : t.sites) {
        if (s.kind != HARBOUR) {
            continue;
        }
        const std::string why = "harbour si" + text(s.id) + " does not fit its events";
        const db::SettlementRow* town = settlement(s.settlement);
        bool ok = town != nullptr && town->region == s.region && log.key(s.origin_event) == "harbour_built" &&
                  log.role(s.origin_event, "site") == s.id && log.year(s.origin_event) == s.origin_year &&
                  log.role(s.origin_event, "civilization") == s.founder_civ && s.monster == 0 &&
                  harbour_towns.insert(s.settlement).second;
        if (ok) {
            if (s.ending == 0) {
                ok = !s.ended_year && s.ending_event == 0;
            } else if (s.ending == 5) {
                const db::CivilizationRow* c = civ(s.founder_civ);
                ok = c != nullptr && s.ending_event == c->ending_event && s.ending_event != 0 && s.ended_year &&
                     *s.ended_year == log.year(s.ending_event);
            } else if (s.ending == 4) {
                ok = s.ending_event != 0 && s.ended_year && *s.ended_year == log.year(s.ending_event);
            } else {
                ok = false;
            }
        }
        if (!ok) {
            return "corrupt table 'site': " + why;
        }
    }
    // R2, R3.
    std::map<std::int64_t, const db::RelationRow*> opened_by;
    std::map<std::int64_t, std::int64_t> closings;  // closing event -> rows it closes
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "road" && r.kind != "sea_route") {
            continue;
        }
        const bool road = r.kind == "road";
        const std::int64_t way = road ? 1 : 2;
        bool ok = true;
        if (road) {
            ok = r.a_type == SETTLEMENT_TYPE && r.b_type == SETTLEMENT_TYPE && log.key(r.since_event) == "road_built" &&
                 log.role(r.since_event, "from") == r.a_id && log.role(r.since_event, "to") == r.b_id;
        } else {
            const db::SiteRow* a = site(r.a_id);
            const db::SiteRow* b = site(r.b_id);
            const std::vector<std::int64_t> sites = log.roles(r.since_event, "site");
            ok = r.a_type == SITE_TYPE && r.b_type == SITE_TYPE && a != nullptr && b != nullptr && a->kind == HARBOUR &&
                 b->kind == HARBOUR && log.key(r.since_event) == "sea_route_opened" && sites.size() == 2 &&
                 sites[0] == r.a_id && sites[1] == r.b_id;
        }
        ok = ok && log.year(r.since_event) == r.since;
        if (ok && r.until) {
            const std::int64_t u = r.until_event;
            const std::int64_t from = road ? r.a_id : (site(r.a_id) != nullptr ? site(r.a_id)->settlement : -1);
            const std::int64_t to = road ? r.b_id : (site(r.b_id) != nullptr ? site(r.b_id)->settlement : -1);
            ok = log.key(u) == "road_abandoned" && log.value(u, "way") == way && log.role(u, "from") == from &&
                 log.role(u, "to") == to && log.cites(u, r.since_event) && log.year(u) == *r.until;
            ++closings[u];
        } else if (ok) {
            ok = r.until_event == 0;
        }
        if (!ok) {
            return road ? "corrupt table 'relation': road row s" + text(r.a_id) + "-s" + text(r.b_id) +
                              " does not fit its events"
                        : "corrupt table 'relation': sea_route row si" + text(r.a_id) + "-si" + text(r.b_id) +
                              " does not fit its events";
        }
        if (!opened_by.emplace(r.since_event, &r).second) {
            const std::string k(log.key(r.since_event));
            return "corrupt table 'event': " + std::string(road ? "road_built" : "sea_route_opened") + " e" +
                   text(r.since_event) + (road ? " and its path disagree" : " and its harbours disagree");
        }
    }
    // R4 to R11 and R13, in id order.
    std::set<std::pair<std::int64_t, std::int64_t>> voyaged, landed;
    std::set<std::pair<std::int64_t, std::int64_t>> passes_done;  // border pairs with a 143
    std::map<std::int64_t, std::int64_t> gate_of;                 // battle -> gate
    for (const db::EventRow& er : t.events) {
        const std::int64_t e = er.id;
        const std::string_view k = log.key(e);
        const std::int64_t y = er.year;
        const std::string at = "corrupt table 'event': ";
        if (k == "road_built") {
            const std::string why = at + "road_built e" + text(e) + " and its path disagree";
            const auto it = opened_by.find(e);
            if (it == opened_by.end() || it->second->kind != "road") {
                return why;
            }
            const std::int64_t b = log.role(e, "builder");
            const std::int64_t p = log.role(e, "partner");
            const std::int64_t from = log.role(e, "from");
            const std::int64_t to = log.role(e, "to");
            const std::vector<std::int64_t> path = log.roles(e, "region");
            const std::int64_t motive = log.value(e, "motive");
            const std::int64_t borders = log.value(e, "borders");
            const std::int64_t bridges = log.value(e, "bridges");
            const std::int64_t passes = log.value(e, "passes");
            const std::int64_t cuts = log.value(e, "cuts");
            const std::int64_t works = log.value(e, "works");
            bool ok = static_cast<std::int64_t>(path.size()) == borders + 1 && !path.empty() &&
                      path.front() == region_of(from) && path.back() == region_of(to) &&
                      bridges + passes + cuts <= borders &&
                      works == (cuts > 0 ? 3 : passes > 0 ? 2 : bridges > 0 ? 1 : 0) &&
                      ((motive <= 2) == (p != 0));
            for (std::size_t i = 1; ok && i < path.size(); ++i) {
                ok = border_pairs.count({std::min(path[i - 1], path[i]), std::max(path[i - 1], path[i])}) != 0;
            }
            std::int64_t n143 = 0;
            bool cause_ok = motive >= 3;
            const db::CivilizationRow* cb = civ(b);
            const db::CivilizationRow* cp = civ(p);
            for (const std::int64_t c : log.causes(e)) {
                const std::string_view ck = log.key(c);
                n143 += ck == "pass_improved" ? 1 : 0;
                if (motive == 1 && ck == "trade_opened") {
                    const std::int64_t a1 = log.role(c, "partner_a"), a2 = log.role(c, "partner_b");
                    cause_ok = cause_ok || (std::min(a1, a2) == std::min(b, p) && std::max(a1, a2) == std::max(b, p));
                }
                if (motive == 2 && cb != nullptr && cp != nullptr) {
                    if (cb->race != cp->race && ck == "peoples_met") {
                        const std::int64_t r1 = log.role(c, "race_a"), r2 = log.role(c, "race_b");
                        cause_ok = cause_ok || (std::min(r1, r2) == std::min(cb->race, cp->race) &&
                                                std::max(r1, r2) == std::max(cb->race, cp->race));
                    }
                    if (cb->race == cp->race && (c == cb->founding_event || c == cp->founding_event)) {
                        cause_ok = true;
                    }
                }
            }
            ok = ok && cause_ok && n143 == passes && owned_at(from, y, b) && owned_at(to, y, p != 0 ? p : b);
            if (!ok) {
                return why;
            }
        } else if (k == "pass_improved") {
            const std::string why = at + "pass_improved e" + text(e) + " and its pass disagree";
            const std::vector<std::int64_t> regs = log.roles(e, "region");
            if (regs.size() != 2) {
                return why;
            }
            const auto key = std::make_pair(std::min(regs[0], regs[1]), std::max(regs[0], regs[1]));
            const auto br = border_row.find(key);
            const std::int64_t pass = log.value(e, "pass");
            bool ok = br != border_row.end() && br->second->walk_pairs == 0 && br->second->pass_id == pass &&
                      pass > 0 && passes_done.insert(key).second;
            if (ok) {
                const auto pr = pass_of.find(pass);
                ok = pr != pass_of.end() && pr->second->capped == log.value(e, "capped");  // 13.2 R5: the row is required
            }
            if (!ok) {
                return why;
            }
            // Cited by exactly one 142 of the same year and builder whose path crosses it: checked
            // forward (the 142 follows its 143s).
            std::int64_t citing = 0;
            for (std::int64_t f = e + 1; f <= static_cast<std::int64_t>(t.events.size()) && log.year(f) == y; ++f) {
                if (log.key(f) == "road_built" && log.cites(f, e) && log.role(f, "builder") == log.role(e, "builder")) {
                    const std::vector<std::int64_t> path = log.roles(f, "region");
                    for (std::size_t i = 1; i < path.size(); ++i) {
                        if (std::min(path[i - 1], path[i]) == key.first && std::max(path[i - 1], path[i]) == key.second) {
                            ++citing;
                            break;
                        }
                    }
                }
            }
            if (citing != 1) {
                return why;
            }
        } else if (k == "harbour_built") {
            const std::int64_t s = log.role(e, "site");
            const db::SiteRow* h = site(s);
            const std::int64_t town = log.role(e, "settlement");
            if (h == nullptr || h->kind != HARBOUR || h->origin_event != e || h->settlement != town ||
                !owned_at(town, y, log.role(e, "civilization"))) {
                return at + "harbour_built e" + text(e) + " and its harbour disagree";
            }
        } else if (k == "voyage") {
            const std::int64_t c = log.role(e, "civilization");
            const db::SiteRow* h = site(log.role(e, "site"));
            const std::int64_t l = log.value(e, "landmass");
            const bool ok = h != nullptr && h->kind == HARBOUR && h->founder_civ == c && open_at(*h, y) &&
                            l == landmass(er.region) && l != landmass(h->region) && voyaged.insert({c, l}).second &&
                            log.cites(e, h->origin_event);
            if (!ok) {
                return at + "voyage e" + text(e) + " and its harbour disagree";
            }
        } else if (k == "landfall") {
            const std::int64_t c = log.role(e, "civilization");
            const std::int64_t s = log.role(e, "settlement");
            const db::SettlementRow* town = settlement(s);
            const std::int64_t l = log.value(e, "landmass");
            bool voyage_ok = false;
            for (const std::int64_t v : log.causes(e)) {
                if (log.key(v) == "voyage" && log.role(v, "civilization") == c && log.value(v, "landmass") == l &&
                    log.role(v, "site") == log.role(e, "site")) {
                    voyage_ok = true;
                }
            }
            // Reading I-5: the founding is cited and of a year at or before the landfall's.
            const bool ok = town != nullptr && town->founder_civ == c && log.cites(e, town->founding_event) &&
                            log.year(town->founding_event) <= y && voyage_ok && l == landmass(town->region) &&
                            landed.insert({c, l}).second;
            if (!ok) {
                return at + "landfall e" + text(e) + " and its voyage disagree";
            }
        } else if (k == "sea_route_opened") {
            const std::vector<std::int64_t> sites = log.roles(e, "site");
            const std::int64_t b = log.role(e, "builder"), p = log.role(e, "partner");
            bool ok = sites.size() == 2;
            if (ok) {
                const db::SiteRow* hb = site(sites[0]);
                const db::SiteRow* hp = site(sites[1]);
                ok = hb != nullptr && hp != nullptr && hb->kind == HARBOUR && hp->kind == HARBOUR &&
                     hb->founder_civ == b && hp->founder_civ == p && open_at(*hb, y) && open_at(*hp, y);
            }
            bool trade = false;
            for (const std::int64_t c : log.causes(e)) {
                if (log.key(c) == "trade_opened") {
                    const std::int64_t a1 = log.role(c, "partner_a"), a2 = log.role(c, "partner_b");
                    trade = trade || (std::min(a1, a2) == std::min(b, p) && std::max(a1, a2) == std::max(b, p));
                }
            }
            const auto it = opened_by.find(e);
            if (!ok || !trade || it == opened_by.end() || it->second->kind != "sea_route") {
                return at + "sea_route_opened e" + text(e) + " and its harbours disagree";
            }
        } else if (k == "road_abandoned") {
            const std::string why = at + "road_abandoned e" + text(e) + " and its road disagree";
            const std::int64_t way = log.value(e, "way");
            const db::RelationRow* closed = nullptr;
            std::int64_t n = 0;
            for (const db::RelationRow& r : t.relations) {
                if (r.until && r.until_event == e && (r.kind == "road" || r.kind == "sea_route")) {
                    ++n;
                    closed = &r;
                }
            }
            if (n != 1 || closed == nullptr || (way == 1) != (closed->kind == "road") || !log.cites(e, closed->since_event) ||
                log.value(e, "years") != y - closed->since) {
                return why;
            }
            const std::int64_t reason = log.value(e, "reason");
            if (reason == 2) {
                bool ended = false;
                for (const std::int64_t c : {log.role(e, "builder"), log.role(e, "partner")}) {
                    const db::CivilizationRow* cr = civ(c);
                    ended = ended || (cr != nullptr && cr->ended_year && *cr->ended_year <= y);
                }
                if (!ended) {
                    return why;
                }
            } else if (reason == 0) {
                bool ruined = false;
                for (const std::int64_t s : {log.role(e, "from"), log.role(e, "to")}) {
                    const db::SettlementRow* sr = settlement(s);
                    ruined = ruined || (sr != nullptr && sr->ruined_year && *sr->ruined_year <= y);
                }
                if (way == 2) {
                    for (const std::int64_t s : {closed->a_id, closed->b_id}) {
                        const db::SiteRow* h = site(s);
                        ruined = ruined || (h != nullptr && h->ended_year && *h->ended_year <= y);
                    }
                }
                if (!ruined) {
                    return why;
                }
            }
        } else if (is_battle(k)) {
            // R11.
            bool crossing = false;
            for (const std::int64_t c : log.causes(e)) {
                const std::string_view ck = log.key(c);
                crossing = crossing || ck == "voyage" || ck == "sea_route_opened";
            }
            const std::int64_t landing = log.value(e, "landing");
            if ((k == "battle_at_pass" && crossing) || (landing >= 0 && (landing == 1) != crossing)) {
                return at + "battle e" + text(e) + " and its crossing disagree";
            }
            // R13.
            const std::int64_t gate = log.value(e, "gate");
            if (gate > 0) {
                bool road = false;
                for (const std::int64_t c : log.causes(e)) {
                    if (log.key(c) == "road_built") {
                        const std::vector<std::int64_t> regs = log.roles(c, "region");
                        road = road || std::find(regs.begin(), regs.end(), er.region) != regs.end();
                    }
                }
                const bool parity = gate > 4 || (gate - 1) % 2 == (er.region + y) % 2;
                if (landing == 1 || !road || !parity) {
                    return at + "battle e" + text(e) + " and its gate disagree";
                }
                gate_of[e] = gate;
            }
        } else if (k == "siege") {
            for (const std::int64_t c : log.causes(e)) {
                const auto g = gate_of.find(c);
                if (g != gate_of.end() && (g->second == 1 || g->second == 2)) {
                    return at + "battle e" + text(c) + " and its gate disagree";
                }
            }
        }
        // Reading I-8: R11 binds the battles only; a way kind is also cited by a disposition_turned
        // (through RelationsSubsystem::credit, 6.4 item 6) and by the kinds of this stage.
    }
    (void)closings;
    // R12.
    for (const db::EventRow& er : t.events) {
        const std::string_view k = log.key(er.id);
        if (k != "became_village" && k != "became_town" && k != "became_city") {
            continue;
        }
        const std::int64_t s = er.settlement;
        for (const std::int64_t c : log.causes(er.id)) {
            const std::string_view ck = log.key(c);
            if (ck != "road_built" && ck != "sea_route_opened") {
                continue;
            }
            const auto it = opened_by.find(c);
            bool ok = it != opened_by.end();
            if (ok) {
                const db::RelationRow& r = *it->second;
                // Reading I-22: in force at the event; a row closed in the promotion's year by a later event
                // still serves it (9.2: peoples reads the working routes as the last roads pass left them).
                ok = r.since <= er.year &&
                     (!r.until || er.year < *r.until || (er.year == *r.until && r.until_event > er.id)) &&
                     (log.role(c, "from") == s || log.role(c, "to") == s);
            }
            if (!ok) {
                return "corrupt table 'event': promotion e" + text(er.id) + " cites a road that does not serve it";
            }
        }
    }
    return std::nullopt;
}

}  // namespace worldgen::history
