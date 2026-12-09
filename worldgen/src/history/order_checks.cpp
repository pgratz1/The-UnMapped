// FA-04 13.2 (schema 19): the reader checks O1 to O13 of the knightly
// orders, one function for both history readers (HistoryView::load and the
// digest's read_history_tables), called after the guild checks, so both give
// the same first error. FA-04a 11 (generator 0.41.0) amends O7, O8, O9 and
// O11 and adds O14 (a battle's order causes).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/orders.hpp"

namespace worldgen::history {

namespace {

std::string text(std::int64_t v) {
    return db::format_i64(v);
}

constexpr std::int64_t GOD_TYPE = 2;
constexpr std::int64_t CIV_TYPE = 3;
constexpr std::int64_t SETTLEMENT_TYPE = 4;
constexpr std::int64_t FACTION_TYPE = 7;
constexpr std::int64_t SITE_TYPE = 9;
constexpr std::int64_t ARTIFACT_TYPE = 10;

// Lookups over the stored log, by event id.
class OLog {
public:
    explicit OLog(const OrderTables& t)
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
        // FA-05 7 item 7: row() indexes by id - 1; the readers keep this
        // unreachable.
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
    // The first entity of role `name`, 0 none.
    [[nodiscard]] std::int64_t role(std::int64_t e, std::string_view name) const noexcept {
        const db::EventRow* er = row(e);
        const KindDef* k = er != nullptr ? t_.catalogue->find_id(er->kind) : nullptr;
        const RoleDef* r = k != nullptr ? k->find_role(name) : nullptr;
        if (r == nullptr) {
            return 0;
        }
        const auto [a, b] = parts_[static_cast<std::size_t>(e - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t_.participants[i].role == r->seq) {
                return t_.participants[i].entity_id;
            }
        }
        return 0;
    }
    // FA-05 13 (O15): every entity of role `name`, ascending.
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
        std::stable_sort(out.begin(), out.end());
        return out;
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
    [[nodiscard]] bool names_settlement(std::int64_t e, std::int64_t u) const noexcept {
        const db::EventRow* er = row(e);
        if (er == nullptr) {
            return false;
        }
        if (er->settlement == u) {
            return true;
        }
        const auto [a, b] = parts_[static_cast<std::size_t>(e - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t_.participants[i].entity_type == SETTLEMENT_TYPE && t_.participants[i].entity_id == u) {
                return true;
            }
        }
        return false;
    }
    // The value of key `name`, -1 none.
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
        return -1;
    }

private:
    const OrderTables& t_;
    std::vector<std::pair<std::size_t, std::size_t>> parts_, vals_, causes_;
};

std::string event_at(std::int64_t e) {
    return "corrupt table 'event': row " + text(e) + ": ";
}

std::string relation_at(const db::RelationRow& r) {
    return "corrupt table 'relation': row (" + text(r.a_type) + ", " + text(r.a_id) + ", " + text(r.b_type) + ", " +
           text(r.b_id) + ", " + r.kind + ", " + text(r.since) + "): ";
}

struct Range {
    std::string_view kind, value;
    std::int64_t lo, hi;
};
constexpr Range RANGES[] = {
    {"order_founded", "charge", 1, 6},   {"order_founded", "fit", 0, 2},    {"order_founded", "record", 0, 1},
    {"order_founded", "telling", 0, 2},  {"order_fought", "won", 0, 1},     {"order_fought", "at_seat", 0, 1},
    {"order_fought", "telling", 0, 2},   {"order_seat_lost", "how", 0, 2},  {"order_seat_lost", "outcome", 0, 1},
    {"order_seat_lost", "telling", 0, 2}, {"order_bereft", "outcome", 0, 2}, {"order_bereft", "telling", 0, 2},
    {"order_master", "fit", 1, 2},       {"order_master", "telling", 0, 2}, {"order_chapter", "telling", 0, 2},
    // FA-04a 7.2.
    {"order_founded", "war", 0, 3},      {"order_fought", "decisive", 0, 1}, {"order_fought", "strength", 0, 1500},
    {"order_seat_lost", "ruin", 0, 6},   {"order_master", "vacancy", 0, 3},
    // FA-05 12.
    {"order_fought", "clause", 0, 3},
};

bool is_battle_kind(std::string_view k) {
    return k == "battle" || k == "battle_at_pass" || k == "allied_battle" || k == "battle_led";
}

bool is_order_kind(std::string_view k) {
    return k == "order_founded" || k == "order_fought" || k == "order_seat_lost" || k == "order_bereft" ||
           k == "order_master" || k == "order_chapter";
}

// A relation in force at event e by the log's order: opened by an earlier (or the same) event and not closed by
// one at or before e.
bool in_force_at(const db::RelationRow& r, std::int64_t e) {
    return r.since_event <= e && (!r.until || r.until_event > e);
}

}  // namespace

std::optional<std::string> order_tables_problem(const OrderTables& t) {
    if (t.catalogue == nullptr) {
        return std::nullopt;
    }
    const OLog log(t);
    const auto faction = [&t](std::int64_t k) -> const db::FactionRow* {
        return k >= 1 && static_cast<std::uint64_t>(k) <= t.factions.size() &&
                       t.factions[static_cast<std::size_t>(k - 1)].id == k
                   ? &t.factions[static_cast<std::size_t>(k - 1)]
                   : nullptr;
    };
    const auto order = [&faction](std::int64_t k) -> const db::FactionRow* {
        const db::FactionRow* f = faction(k);
        return f != nullptr && f->kind == 3 ? f : nullptr;
    };
    const auto site = [&t](std::int64_t s) -> const db::SiteRow* {
        return s >= 1 && static_cast<std::uint64_t>(s) <= t.sites.size() && t.sites[static_cast<std::size_t>(s - 1)].id == s
                   ? &t.sites[static_cast<std::size_t>(s - 1)]
                   : nullptr;
    };
    const auto figure = [&t](std::int64_t f) -> const db::FigureRow* {
        return f >= 1 && static_cast<std::uint64_t>(f) <= t.figures.size() &&
                       t.figures[static_cast<std::size_t>(f - 1)].id == f
                   ? &t.figures[static_cast<std::size_t>(f - 1)]
                   : nullptr;
    };
    const auto civ = [&t](std::int64_t c) -> const db::CivilizationRow* {
        for (const db::CivilizationRow& r : t.civilizations) {
            if (r.id == c) {
                return &r;
            }
        }
        return nullptr;
    };
    // The owner of settlement u at year y by the census, as FA-03 F-I10 (also the row before y).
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
    const auto owner_changed = [&t](std::int64_t u, std::int64_t y) {
        const auto lo = std::lower_bound(t.census.begin(), t.census.end(), u,
                                         [](const db::SettlementCensusRow& r, std::int64_t s) { return r.settlement < s; });
        std::int64_t prev = -1;
        for (auto it = lo; it != t.census.end() && it->settlement == u; ++it) {
            if (it->year == y && prev != -1 && it->owner_civ != prev) {
                return true;
            }
            prev = it->owner_civ;
        }
        return false;
    };
    // The value ranges of kinds 136 to 141, in event order.
    for (const db::EventValueRow& v : t.values) {
        const std::string_view k = log.key(v.event);
        if (!is_order_kind(k)) {
            continue;
        }
        const KindDef* kd = t.catalogue->find(k);
        for (const Range& r : RANGES) {
            if (k == r.kind && kd != nullptr && v.seq == kd->value_seq(r.value) && (v.value < r.lo || v.value > r.hi)) {
                return event_at(v.event) + "value " + std::string(r.value) + " " + text(v.value) + " outside " +
                       text(r.lo) + " to " + text(r.hi);
            }
        }
    }
    // O1, O2: the order factions in id order.
    for (const db::FactionRow& r : t.factions) {
        if (r.kind != 3) {
            continue;
        }
        const std::string at = "corrupt table 'faction': row " + text(r.id) + ": ";
        const std::int64_t fe = r.founding_event;
        const db::SiteRow* seat = site(r.seat);
        const bool o1 = r.subkind >= 1 && r.subkind <= 6 && (r.god != 0) == (r.subkind == 3) &&
                        log.key(fe) == "order_founded" && log.role(fe, "order") == r.id &&
                        log.year(fe) == r.founded_year && log.value(fe, "charge") == r.subkind &&
                        log.role(fe, "founder") == r.founder && figure(r.founder) != nullptr && seat != nullptr &&
                        seat->kind == 9 && seat->origin_event == fe && (r.subkind != 3 || log.role(fe, "god") == r.god);
        if (!o1) {
            return at + "order fa" + text(r.id) + " columns do not fit its founding";
        }
        bool o2 = r.status == 1 || r.status == 3 || r.status == 4 || r.status == 5;
        if (o2 && r.status == 3) {
            const std::int64_t x = r.ending_event;
            const std::string_view xk = log.key(x);
            o2 = r.ending == 3 && log.role(x, "order") == r.id && r.ended_year && log.year(x) == *r.ended_year &&
                 ((xk == "order_seat_lost" && log.value(x, "outcome") == 1) ||
                  (xk == "order_bereft" && log.value(x, "outcome") == 2));
        } else if (o2) {
            o2 = r.ending == 0 && !r.ended_year && r.ending_event == 0;
        }
        if (!o2) {
            return at + "order fa" + text(r.id) + " state does not fit its events";
        }
    }
    // O3: the sworn rows in key order.
    std::map<std::int64_t, std::int64_t> sworn_count;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "sworn") {
            continue;
        }
        const db::FactionRow* f = r.a_type == FACTION_TYPE ? order(r.a_id) : nullptr;
        bool ok = f != nullptr && r.since_event == f->founding_event;
        if (ok) {
            const std::int64_t fe = f->founding_event;
            switch (f->subkind) {
                case 1: ok = r.b_type == CIV_TYPE && r.b_id == log.role(fe, "civilization"); break;
                case 2: ok = r.b_type == SITE_TYPE && r.b_id == log.role(fe, "site"); break;
                case 3: ok = r.b_type == GOD_TYPE && r.b_id == log.role(fe, "god"); break;
                case 4: ok = r.b_type == SITE_TYPE && r.b_id == log.role(fe, "guarded"); break;
                case 6: ok = r.b_type == CIV_TYPE && r.b_id == log.role(fe, "civilization"); break;  // r2 hunt
                default: ok = r.b_type == ARTIFACT_TYPE && r.b_id == log.role(fe, "artifact"); break;
            }
            ok = ok && (!r.until || (f->status == 3 && r.until_event == f->ending_event));
            ok = ok && ++sworn_count[f->id] == 1;
        }
        if (!ok) {
            return relation_at(r) + "sworn row of fa" + text(r.a_id) + " does not fit its oath";
        }
    }
    for (const db::FactionRow& r : t.factions) {
        if (r.kind == 3 && sworn_count[r.id] != 1) {
            return "corrupt table 'faction': row " + text(r.id) + ": sworn row of fa" + text(r.id) +
                   " does not fit its oath";
        }
    }
    // O4: the serves rows in key order.
    std::vector<const db::RelationRow*> serves;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "serves") {
            continue;
        }
        const db::FactionRow* f = r.a_type == FACTION_TYPE ? order(r.a_id) : nullptr;
        const std::int64_t s = r.since_event;
        const std::string_view sk = log.key(s);
        bool ok = f != nullptr && r.b_type == CIV_TYPE && log.role(s, "order") == r.a_id &&
                  log.year(s) == r.since &&
                  ((sk == "order_founded" && log.role(s, "civilization") == r.b_id) ||
                   (sk == "order_bereft" && log.value(s, "outcome") == 1 && log.role(s, "host") == r.b_id));
        if (ok && r.until) {
            const std::int64_t u = r.until_event;
            const std::string_view uk = log.key(u);
            ok = log.role(u, "order") == r.a_id && log.year(u) == *r.until &&
                 ((uk == "order_bereft" && log.role(u, "civilization") == r.b_id) ||
                  (uk == "order_seat_lost" && log.value(u, "outcome") == 1));
        }
        for (const db::RelationRow* o : serves) {
            if (ok && o->a_id == r.a_id) {
                const std::int64_t o_end = o->until ? o->until_event : std::numeric_limits<std::int64_t>::max();
                const std::int64_t r_end = r.until ? r.until_event : std::numeric_limits<std::int64_t>::max();
                ok = std::max(o->since_event, r.since_event) >= std::min(o_end, r_end);
            }
        }
        if (!ok) {
            return relation_at(r) + "serves row of fa" + text(r.a_id) + " does not fit its events";
        }
        serves.push_back(&r);
    }
    // O5: the chapter rows of orders in key order.
    std::vector<const db::RelationRow*> chapters;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "chapter" || r.a_type != FACTION_TYPE) {
            continue;
        }
        const db::FactionRow* f = order(r.a_id);
        if (f == nullptr) {
            continue;  // a guild's (G4 to G6)
        }
        const std::int64_t s = r.since_event;
        bool ok = f->subkind == 3 && r.b_type == SETTLEMENT_TYPE && log.key(s) == "order_chapter" &&
                  log.role(s, "order") == r.a_id && log.role(s, "settlement") == r.b_id && log.year(s) == r.since;
        if (!ok) {
            return relation_at(r) + "order chapter since_event " + text(s) + " does not open it";
        }
        if (r.until) {
            const std::int64_t u = r.until_event;
            const std::string_view uk = log.key(u);
            const std::int64_t b = r.b_id;
            const bool ruin = std::any_of(t.settlements.begin(), t.settlements.end(),
                                          [b, u](const db::SettlementRow& x) { return x.id == b && x.ruin_event == u; });
            // Reading I-9: the event that opened the owner's faith is a cult_adopted, cult_founded or faith_changed.
            const bool faith = uk == "cult_adopted" || uk == "cult_founded" || uk == "faith_changed";
            ok = log.row(u) != nullptr && u >= s &&
                 (log.names_settlement(u, b) || ruin || owner_changed(b, log.year(u)) || faith ||
                  (f->status == 3 && u == f->ending_event));
            if (!ok) {
                return relation_at(r) + "order chapter until_event " + text(u) + " does not close it";
            }
        }
        chapters.push_back(&r);
    }
    // O6: the order seats in id order.
    for (const db::SiteRow& r : t.sites) {
        if (r.kind != 9) {
            continue;
        }
        const std::int64_t o = r.origin_event;
        const std::string_view ok_kind = log.key(o);
        const db::EventRow* oe = log.row(o);
        bool ok = (ok_kind == "order_founded" || ok_kind == "order_seat_lost" || ok_kind == "order_bereft") &&
                  log.role(o, "site") == r.id && oe != nullptr &&
                  (ok_kind != "order_founded" || oe->settlement == r.settlement);  // reading I-8: a 138 or 139 is
                                                                                   // placed at the former seat
        if (ok && r.ending != 0) {
            const std::int64_t x = r.ending_event;
            const std::string_view xk = log.key(x);
            ok = r.ended_year && log.year(x) == *r.ended_year && log.role(x, "former") == r.id &&
                 ((r.ending == 7 && xk == "order_bereft" && log.value(x, "outcome") >= 1) ||
                  (r.ending == 9 && xk == "order_seat_lost"));
        }
        if (!ok) {
            return "corrupt table 'site': row " + text(r.id) + ": order seat si" + text(r.id) + " does not fit its events";
        }
    }
    // O7 to O12: the events in id order.
    std::set<std::pair<std::int64_t, std::int64_t>> fought;        // (order, war)
    std::set<std::pair<std::int64_t, std::int64_t>> fought_sides;  // FA-04a: (battle, civilization)
    std::map<std::int64_t, std::int64_t> master_of;                // FA-04a O11: the order's master so far
    for (const db::EventRow& e : t.events) {
        const std::string_view k = log.key(e.id);
        if (!is_order_kind(k)) {
            continue;
        }
        const std::string at = event_at(e.id);
        const std::int64_t o = log.role(e.id, "order");
        const db::FactionRow* f = order(o);
        const std::int64_t c = log.role(e.id, "civilization");
        const auto serves_in_force = [&](std::int64_t to) {
            return std::any_of(serves.begin(), serves.end(), [&](const db::RelationRow* r) {
                return r->a_id == o && r->b_id == to && in_force_at(*r, e.id);
            });
        };
        if (k == "order_founded") {
            const db::FigureRow* fig = figure(log.role(e.id, "founder"));
            const std::int64_t fit = log.value(e.id, "fit");
            const std::int64_t ch = log.value(e.id, "charge");
            const std::int64_t want_role = fit == 0 ? 1 : (fit == 1 ? 4 : 6);
            const std::int64_t mon = log.role(e.id, "monster");
            bool ok = f != nullptr && fig != nullptr && fig->role == want_role && fig->civ == c &&
                      (log.role(e.id, "god") != 0) == (ch == 3) && (log.role(e.id, "artifact") != 0) == (ch == 5) &&
                      (mon != 0) == (ch == 6) && (log.role(e.id, "foe") == 0 || ch == 1) &&
                      log.causes(e.id).size() == 1;
            if (ok) {  // FA-04a 3.1: war from the cause and record
                const std::int64_t x = log.causes(e.id).front();
                const std::string_view xk = log.key(x);
                std::int64_t want = 0;
                if (ch == 1 && log.value(e.id, "record") != 1) {
                    if (xk == "truce") {
                        want = 3;
                    } else if (xk == "peace" || xk == "war_won") {
                        want = log.role(x, "winner") == c ? 1 : (log.role(x, "loser") == c ? 2 : 0);
                    }
                }
                const std::int64_t war = log.value(e.id, "war");
                ok = war == want || (war == -1 && want == 0);  // -1: a catalogue without the value
            }
            if (ok && ch == 6) {  // r2: the cause is the slaying by the founder, for the realm, of the monster
                const std::int64_t x = log.causes(e.id).front();
                ok = (fit == 1 || fit == 2) && log.key(x) == "monster_slain_by_hero" &&
                     log.role(x, "hero") == log.role(e.id, "founder") && log.role(x, "slayer") == c &&
                     log.role(x, "monster") == mon;
            }
            if (!ok) {
                return at + "order_founded e" + text(e.id) + " and its order disagree";
            }
            master_of[o] = log.role(e.id, "founder");
        } else if (k == "order_fought") {
            const std::vector<std::int64_t> cs = log.causes(e.id);
            const std::int64_t b = cs.size() == 1 ? cs.front() : 0;
            const std::string_view bk = log.key(b);
            const bool battle = bk == "battle" || bk == "battle_at_pass" || bk == "allied_battle" || bk == "battle_led";
            const std::int64_t enemy = log.role(e.id, "enemy");
            const std::int64_t won = log.value(e.id, "won");
            bool ok = f != nullptr && serves_in_force(c) && battle &&
                      ((won == 1 && log.role(b, "winner") == c && log.role(b, "loser") == enemy) ||
                       (won == 0 && log.role(b, "loser") == c && log.role(b, "winner") == enemy));
            std::int64_t war = 0;
            for (const std::int64_t x : log.causes(b)) {
                if (war == 0 && log.key(x) == "war_declared") {
                    war = x;
                }
            }
            ok = ok && war != 0 && fought.insert({o, war}).second;
            // FA-04a 6 item 4: decisive or at its seat, decisive only when won, one per battle and civilization.
            const std::int64_t decisive = log.value(e.id, "decisive");
            if (ok && decisive != -1) {
                ok = (decisive == 1 || log.value(e.id, "at_seat") == 1) && (decisive == 0 || won == 1) &&
                     fought_sides.insert({b, c}).second;
            }
            // FA-05 13 (O8 amended), when the catalogue holds clause: the 137 has its battle's year, and clause is
            // 0 away from the seat, else 1 + telling.
            if (const std::int64_t clause = log.value(e.id, "clause"); ok && clause != -1) {
                const std::int64_t want = log.value(e.id, "at_seat") == 1 ? 1 + log.value(e.id, "telling") : 0;
                ok = log.year(b) == e.year && clause == want;
            }
            if (!ok) {
                return at + "order_fought e" + text(e.id) + " and its battle disagree";
            }
        } else if (k == "order_seat_lost") {
            const db::SiteRow* former = site(log.role(e.id, "former"));
            const db::SiteRow* h = site(log.role(e.id, "site"));
            const std::int64_t outcome = log.value(e.id, "outcome");
            bool ok = f != nullptr && former != nullptr && former->kind == 9 && former->ending == 9 &&
                      former->ending_event == e.id;
            ok = ok && (outcome == 0 ? h != nullptr && h->kind == 9 && h->origin_event == e.id : h == nullptr);
            ok = ok && (outcome != 1 || (f->status == 3 && f->ending_event == e.id));
            // FA-04a 3.3: ruin is the settlement.ending of the former seat's settlement when how is 0, else 0.
            if (const std::int64_t ruin = log.value(e.id, "ruin"); ok && ruin != -1) {
                std::int64_t want = 0;
                if (log.value(e.id, "how") == 0) {
                    want = -1;
                    for (const db::SettlementRow& u : t.settlements) {
                        want = u.id == former->settlement ? u.ending : want;
                    }
                }
                ok = ruin == want;
            }
            if (!ok) {
                return at + "order_seat_lost e" + text(e.id) + " and its seat disagree";
            }
        } else if (k == "order_bereft") {
            const db::CivilizationRow* fallen = civ(c);
            const std::int64_t outcome = log.value(e.id, "outcome");
            const std::int64_t host = log.role(e.id, "host");
            const db::SiteRow* h = site(log.role(e.id, "site"));
            const db::SiteRow* former = site(log.role(e.id, "former"));
            bool ok = f != nullptr && fallen != nullptr && fallen->ended_year && *fallen->ended_year <= e.year &&
                      std::any_of(serves.begin(), serves.end(), [&](const db::RelationRow* r) {
                          return r->a_id == o && r->b_id == c && r->until && r->until_event == e.id;
                      });
            if (ok && outcome == 1) {
                ok = host != 0 && h != nullptr && h->origin_event == e.id &&
                     std::any_of(serves.begin(), serves.end(), [&](const db::RelationRow* r) {
                         return r->a_id == o && r->b_id == host && r->since_event == e.id;
                     });
            } else if (ok && outcome == 0) {
                ok = host == 0 && h == nullptr && former != nullptr && former->ending == 0;
            } else if (ok) {
                ok = host == 0 && h == nullptr && f->status == 3 && f->ending_event == e.id;
            }
            if (!ok) {
                return at + "order_bereft e" + text(e.id) + " and its rows disagree";
            }
        } else if (k == "order_master") {
            const db::FigureRow* fig = figure(log.role(e.id, "figure"));
            const std::int64_t fit = log.value(e.id, "fit");
            bool ok = f != nullptr && fig != nullptr && fig->role == (fit == 1 ? 4 : 6) && fig->civ == c &&
                      fig->office_from <= e.year && (!fig->died || *fig->died >= e.year) && serves_in_force(c);
            // FA-04a 3.7: former is the previous master; vacancy agrees with the cause's kind.
            if (const std::int64_t vacancy = log.value(e.id, "vacancy"); ok && vacancy != -1) {
                const auto prev = master_of.find(o);
                const std::vector<std::int64_t> cs = log.causes(e.id);
                const std::string_view ck = cs.size() == 1 ? log.key(cs.front()) : std::string_view();
                const std::int64_t want = vacancy_of(ck);
                ok = prev != master_of.end() && log.role(e.id, "former") == prev->second && !ck.empty() &&
                     vacancy == want;
            }
            master_of[o] = log.role(e.id, "figure");
            if (!ok) {
                return at + "order_master e" + text(e.id) + " and its figure disagree";
            }
        } else {
            const std::int64_t u = log.role(e.id, "settlement");
            std::int64_t opened = 0;
            for (const db::RelationRow* r : chapters) {
                opened += r->since_event == e.id && r->a_id == o && r->b_id == u ? 1 : 0;
            }
            const bool ok = f != nullptr && f->subkind == 3 && log.role(e.id, "god") == f->god &&
                            owned_at(u, e.year, c) && opened == 1;
            if (!ok) {
                return at + "order_chapter e" + text(e.id) + " and its row disagree";
            }
        }
    }
    // O14 (FA-04a 11, 6 item 2): every battle cause of kind 136 or 139 is the service event of an order then
    // serving the battle's winner, founded before the battle, whose seat in force at the battle lies in the
    // battle's region or a neighbour of it (table region_border).
    std::set<std::pair<std::int64_t, std::int64_t>> neighbours;
    for (const db::RegionBorderRow& r : t.borders) {
        neighbours.insert({r.a, r.b});
        neighbours.insert({r.b, r.a});
    }
    for (const db::EventRow& e : t.events) {
        if (!is_battle_kind(log.key(e.id))) {
            continue;
        }
        const std::int64_t winner = log.role(e.id, "winner");
        for (const std::int64_t x : log.causes(e.id)) {
            const std::string_view xk = log.key(x);
            if (xk != "order_founded" && xk != "order_bereft") {
                continue;
            }
            const std::int64_t k = log.role(x, "order");
            const db::FactionRow* f = order(k);
            bool ok = f != nullptr && f->founding_event < e.id &&
                      std::any_of(serves.begin(), serves.end(), [&](const db::RelationRow* r) {
                          return r->a_id == k && r->since_event == x && r->b_id == winner && in_force_at(*r, e.id);
                      });
            if (ok) {
                ok = std::any_of(t.sites.begin(), t.sites.end(), [&](const db::SiteRow& s) {
                    const std::string_view sk = log.key(s.origin_event);
                    return s.kind == 9 && log.role(s.origin_event, "order") == k &&
                           (sk == "order_founded" || sk == "order_seat_lost" || sk == "order_bereft") &&
                           s.origin_event < e.id && (s.ending == 0 || s.ending_event >= e.id) &&
                           (s.region == e.region || neighbours.count({e.region, s.region}) != 0);
                });
            }
            if (!ok) {
                return event_at(e.id) + "battle e" + text(e.id) + " cites order fa" + text(k) +
                       " that did not fight beside its winner";
            }
        }
    }
    // O15 (FA-05 13), when the catalogue holds the battle value ordered: a battle's order participants are exactly
    // the orders of its causes of kind 136 or 139 (their service events, O14), ascending, and ordered is 1 exactly
    // when there is one.
    for (const db::EventRow& e : t.events) {
        if (!is_battle_kind(log.key(e.id))) {
            continue;
        }
        const std::int64_t ordered = log.value(e.id, "ordered");
        if (ordered == -1) {
            continue;
        }
        std::vector<std::int64_t> want;
        for (const std::int64_t x : log.causes(e.id)) {
            const std::string_view xk = log.key(x);
            if (xk == "order_founded" || xk == "order_bereft") {
                want.push_back(log.role(x, "order"));
            }
        }
        std::stable_sort(want.begin(), want.end());
        if (log.roles(e.id, "order") != want || ordered != (want.empty() ? 0 : 1)) {
            return event_at(e.id) + "battle e" + text(e.id) + " names orders that do not match its causes";
        }
    }
    // O13: the status at E agrees with the rows in force at E.
    for (const db::FactionRow& r : t.factions) {
        if (r.kind != 3) {
            continue;
        }
        std::int64_t to = 0;
        for (const db::RelationRow* s : serves) {
            to = s->a_id == r.id && !s->until ? s->b_id : to;
        }
        const db::SiteRow* seat = nullptr;
        for (const db::SiteRow& s : t.sites) {
            if (s.kind == 9 && s.ending == 0) {
                const std::string_view ok_kind = log.key(s.origin_event);
                if (log.role(s.origin_event, "order") == r.id &&
                    (ok_kind == "order_founded" || ok_kind == "order_seat_lost" || ok_kind == "order_bereft")) {
                    seat = &s;
                }
            }
        }
        bool ok = false;
        switch (r.status) {
            case 1: ok = to == r.civ && seat != nullptr; break;
            case 4: ok = to != 0 && to != r.civ && seat != nullptr; break;
            case 5: ok = to == 0 && seat != nullptr; break;
            default: ok = to == 0 && seat == nullptr; break;
        }
        if (!ok) {
            return "corrupt table 'faction': row " + text(r.id) + ": order fa" + text(r.id) + " status " +
                   text(r.status) + " does not fit its rows at the end";
        }
    }
    (void)t.end_year;
    return std::nullopt;
}

}  // namespace worldgen::history
