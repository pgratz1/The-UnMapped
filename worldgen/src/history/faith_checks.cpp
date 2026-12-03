// FA-02 12.2 (schema 17): the reader checks F1 to F8 of the hidden_in and
// faith_of relation rows and of kinds 129 to 131 (with the faith exposures
// of kind 117), one function for both history readers (HistoryView::load and
// the digest's read_history_tables), called after the vassal checks, so both
// give the same first error.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace worldgen::history {

namespace {

std::string text(std::int64_t v) {
    return db::format_i64(v);
}

constexpr std::int64_t FACTION_TYPE = 7;
constexpr std::int64_t SETTLEMENT_TYPE = 4;
constexpr std::int64_t CIV_TYPE = 3;

// Lookups over the stored log, by event id.
class FLog {
public:
    explicit FLog(const FaithTables& t) : t_(t), parts_(t.events.size()), vals_(t.events.size()), causes_(t.events.size()) {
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
    }

    [[nodiscard]] const db::EventRow* row(std::int64_t e) const noexcept {
        return e >= 1 && static_cast<std::uint64_t>(e) <= t_.events.size() ? &t_.events[static_cast<std::size_t>(e - 1)]
                                                                            : nullptr;
    }
    [[nodiscard]] std::int64_t year(std::int64_t e) const noexcept {
        const db::EventRow* r = row(e);
        return r != nullptr ? r->year : -1;
    }
    [[nodiscard]] const KindDef* kind(std::int64_t e) const noexcept {
        const db::EventRow* r = row(e);
        return r != nullptr ? t_.catalogue->find_id(r->kind) : nullptr;
    }
    [[nodiscard]] std::string_view key(std::int64_t e) const noexcept {
        const KindDef* k = kind(e);
        return k != nullptr ? std::string_view(k->key) : std::string_view();
    }
    [[nodiscard]] std::int64_t role(std::int64_t e, std::string_view name) const noexcept {
        const KindDef* k = kind(e);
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
    [[nodiscard]] std::int64_t value(std::int64_t e, std::string_view name) const noexcept {
        const KindDef* k = kind(e);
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

private:
    const FaithTables& t_;
    std::vector<std::pair<std::size_t, std::size_t>> parts_, vals_, causes_;
};

std::string relation_at(const db::RelationRow& r) {
    return "corrupt table 'relation': row (" + text(r.a_type) + ", " + text(r.a_id) + ", " + text(r.b_type) + ", " +
           text(r.b_id) + ", " + r.kind + ", " + text(r.since) + "): ";
}

std::string event_at(std::int64_t e) {
    return "corrupt table 'event': row " + text(e) + ": ";
}

struct Range {
    std::string_view kind, value;
    std::int64_t lo, hi;
};
constexpr Range RANGES[] = {
    {"cult_hidden", "telling", 0, 2},
    {"faith_changed", "overlord", 0, 1},
    {"faith_changed", "telling", 0, 2},
    {"cult_uncovered", "telling", 0, 2},
    {"cult_uncovered", "refuge", 0, 2},  // r2
};

std::int64_t end_of(const db::RelationRow& r) {
    return r.until ? *r.until : std::numeric_limits<std::int64_t>::max();
}

bool in_force(const db::RelationRow& r, std::int64_t y) {
    return r.since <= y && (!r.until || y < *r.until);
}

}  // namespace

std::optional<std::string> faith_tables_problem(const FaithTables& t) {
    if (t.catalogue == nullptr) {
        return std::nullopt;
    }
    const FLog log(t);
    const auto ending_of = [&t](std::int64_t civ) -> std::int64_t {
        const auto it = std::lower_bound(t.civ_ids.begin(), t.civ_ids.end(), civ);
        if (it == t.civ_ids.end() || *it != civ || t.civ_endings.size() != t.civ_ids.size()) {
            return 0;
        }
        return t.civ_endings[static_cast<std::size_t>(it - t.civ_ids.begin())];
    };
    const auto site_of = [&t](std::int64_t s) -> const db::SiteRow* {
        return s >= 1 && static_cast<std::uint64_t>(s) <= t.sites.size() && t.sites[static_cast<std::size_t>(s - 1)].id == s
                   ? &t.sites[static_cast<std::size_t>(s - 1)]
                   : nullptr;
    };
    const auto faction = [&t](std::int64_t k) -> const db::FactionRow* {
        return k >= 1 && static_cast<std::uint64_t>(k) <= t.factions.size() &&
                       t.factions[static_cast<std::size_t>(k - 1)].id == k
                   ? &t.factions[static_cast<std::size_t>(k - 1)]
                   : nullptr;
    };
    // The ranges of the new values, in event order.
    for (const db::EventValueRow& v : t.values) {
        const KindDef* k = log.kind(v.event);
        if (k == nullptr) {
            continue;
        }
        for (const Range& r : RANGES) {
            if (k->key == r.kind && v.seq == k->value_seq(r.value) && (v.value < r.lo || v.value > r.hi)) {
                return event_at(v.event) + "value " + std::string(r.value) + " " + text(v.value) + " outside " +
                       text(r.lo) + " to " + text(r.hi);
            }
        }
    }
    // F1, F2, F5: the hidden_in rows in key order.
    std::vector<const db::RelationRow*> hidden;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "hidden_in") {
            continue;
        }
        const std::string at = relation_at(r);
        const std::int64_t s = r.since_event;
        if (r.a_type != FACTION_TYPE || r.b_type != SETTLEMENT_TYPE || log.key(s) != "cult_hidden" ||
            log.year(s) != r.since || log.role(s, "faction") != r.a_id || log.role(s, "settlement") != r.b_id) {
            return at + "hidden_in since_event " + text(s) + " is not a cult_hidden of the pair";
        }
        for (const db::RelationRow* o : hidden) {
            if (o->a_id == r.a_id && o->b_id == r.b_id && std::max(o->since, r.since) < std::min(end_of(*o), end_of(r))) {
                return at + "hidden_in rows overlap for fa" + text(r.a_id) + " in s" + text(r.b_id) + " in " +
                       text(std::max(o->since, r.since));
            }
        }
        hidden.push_back(&r);
        const db::FactionRow* f = faction(r.a_id);
        // F5 (integration, reading F-T14 / L-F4): a row closed by the faction's ending event may carry the year of
        // the step that closed it (P3-04 dates a closing at its bookkeeping), later than ended_year.
        if (f != nullptr && f->status == 3 &&
            (!r.until || !f->ended_year || (*r.until > *f->ended_year && r.until_event != f->ending_event))) {
            return at + "hidden_in of an ended faction fa" + text(r.a_id);
        }
        // F4, the row's part.
        if (r.until && log.key(r.until_event) == "cult_uncovered" &&
            (log.role(r.until_event, "faction") != r.a_id || log.role(r.until_event, "settlement") != r.b_id)) {
            return at + "cult_uncovered does not close its hiding";
        }
    }
    // F6: the faith_of rows in key order.
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "faith_of") {
            continue;
        }
        const std::string at = relation_at(r);
        const std::int64_t s = r.since_event;
        const std::string_view sk = log.key(s);
        const bool since_ok = r.a_type == FACTION_TYPE && r.b_type == CIV_TYPE &&
                              (sk == "cult_adopted" || sk == "faith_changed") && log.role(s, "faction") == r.a_id &&
                              log.role(s, "civilization") == r.b_id;
        bool until_ok = true;
        if (r.until) {
            const std::int64_t u = r.until_event;
            const db::FactionRow* f = faction(r.a_id);
            until_ok = (log.key(u) == "faith_changed" && log.role(u, "civilization") == r.b_id &&
                        log.role(u, "former") == r.a_id) ||
                       (u != 0 && u == ending_of(r.b_id)) || (f != nullptr && u != 0 && u == f->ending_event);
        }
        if (!since_ok || !until_ok) {
            return at + "faith_of since_event " + text(s) + " or until_event " + text(r.until_event) + " does not fit";
        }
    }
    // F10 (r2): a refuge ends with its faction (sites in id order).
    for (const db::SiteRow& r : t.sites) {
        if (r.kind != 7 || log.key(r.origin_event) != "cult_uncovered") {
            continue;
        }
        const db::FactionRow* f = faction(log.role(r.origin_event, "faction"));
        const bool ok = f != nullptr && (f->status != 3 ? r.ending == 0 && !r.ended_year
                                                        : r.ending == 7 && r.ending_event == f->ending_event &&
                                                              r.ended_year == f->ended_year);
        if (!ok) {
            return "corrupt table 'site': row " + text(r.id) + ": refuge si" + text(r.id) +
                   " does not end with its faction";
        }
    }
    // F3, F4, F7, F8, F9: the events in id order.
    for (const db::EventRow& e : t.events) {
        const std::string_view k = log.key(e.id);
        const std::string at = event_at(e.id);
        const std::vector<std::int64_t> causes = log.causes(e.id);
        const auto cites = [&causes](std::int64_t x) {
            return x != 0 && std::find(causes.begin(), causes.end(), x) != causes.end();
        };
        if (k == "cult_hidden") {
            const auto opened = static_cast<std::int64_t>(std::count_if(
                hidden.begin(), hidden.end(), [&e](const db::RelationRow* r) { return r->since_event == e.id; }));
            const std::int64_t c = causes.size() == 1 ? causes.front() : 0;
            if (opened != 1 || c == 0 || log.key(c) != "cult_suppressed" || log.year(c) != e.year ||
                log.role(c, "faction") != log.role(e.id, "faction") ||
                log.role(c, "civilization") != log.role(e.id, "civilization")) {
                return at + "cult_hidden and its cause disagree";
            }
        } else if (k == "cult_uncovered") {
            const db::RelationRow* closed = nullptr;
            std::int64_t n = 0;
            for (const db::RelationRow* r : hidden) {
                if (r->until && r->until_event == e.id) {
                    closed = r;
                    ++n;
                }
            }
            if (n != 1 || !cites(closed->since_event)) {
                return at + "cult_uncovered does not close its hiding";
            }
            // F9 (r2): the refuge.
            const std::int64_t refuge = log.value(e.id, "refuge");
            const std::int64_t s = log.role(e.id, "site");
            const db::SiteRow* site = site_of(s);
            const std::int64_t fk = log.role(e.id, "faction");
            bool ok = (refuge == 0) == (s == 0);
            if (ok && refuge == 1) {
                ok = site != nullptr && site->kind == 7 && site->origin_event == e.id && site->region == e.region &&
                     site->settlement == 0 && site->founder_civ == log.role(e.id, "civilization");
            } else if (ok && refuge == 2) {
                const std::string_view ok_kind = site != nullptr ? log.key(site->origin_event) : std::string_view();
                ok = site != nullptr && site->kind == 7 && site->region == e.region && site->origin_event < e.id &&
                     site->origin_year <= e.year && (!site->ended_year || *site->ended_year > e.year) &&
                     (ok_kind == "cult_suppressed" || ok_kind == "cult_uncovered") &&
                     log.role(site->origin_event, "faction") == fk;
            }
            if (!ok) {
                return at + "cult_uncovered e" + text(e.id) + " and its refuge disagree";
            }
        } else if (k == "faith_changed") {
            const std::int64_t c = log.role(e.id, "civilization");
            const std::int64_t f = log.role(e.id, "faction");
            const std::int64_t former = log.role(e.id, "former");
            const db::RelationRow* closed = nullptr;
            const db::RelationRow* opened = nullptr;
            const db::RelationRow* cult = nullptr;
            for (const db::RelationRow& r : t.relations) {
                if (r.a_type != FACTION_TYPE || r.b_type != CIV_TYPE || r.b_id != c) {
                    continue;
                }
                if (r.kind == "faith_of" && r.a_id == former && r.until && r.until_event == e.id) {
                    closed = &r;
                } else if (r.kind == "faith_of" && r.a_id == f && r.since_event == e.id) {
                    opened = &r;
                } else if (r.kind == "cult_in" && r.a_id == f && r.since_event < e.id &&
                           (!r.until || r.until_event > e.id)) {
                    cult = &r;
                }
            }
            bool ok = former != f && closed != nullptr && opened != nullptr && cult != nullptr &&
                      cites(cult->since_event) && cites(closed->since_event);
            if (ok && log.value(e.id, "overlord") == 1) {
                ok = std::any_of(causes.begin(), causes.end(), [&](std::int64_t x) {
                    return log.key(x) == "vassal_submitted" && log.role(x, "vassal") == c;
                });
            }
            if (!ok) {
                return at + "faith_changed and its rows disagree";
            }
        } else if (k == "artifact_corrupted") {
            // F8: a 117 by faith exposure cites the event that opened the
            // realm's faith in force at its year.
            const std::int64_t c = log.role(e.id, "civilization");
            for (const std::int64_t x : causes) {
                const std::string_view xk = log.key(x);
                if (xk != "cult_adopted" && xk != "faith_changed") {
                    continue;
                }
                const bool fits = std::any_of(t.relations.begin(), t.relations.end(), [&](const db::RelationRow& r) {
                    return r.kind == "faith_of" && r.b_type == CIV_TYPE && r.b_id == c && r.since_event == x &&
                           in_force(r, e.year);
                });
                if (!fits) {
                    return at + "artifact_corrupted: ar" + text(log.role(e.id, "artifact")) + " not kept by c" +
                           text(c) + " in " + text(e.year);  // P5-11's text
                }
            }
        }
    }
    return std::nullopt;
}

}  // namespace worldgen::history
