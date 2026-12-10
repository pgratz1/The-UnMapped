// FA-01 15.2 (schema 16): the reader checks of the vassal relation rows and
// of kinds 121 to 128, 40, 43 and 92, one function for both history readers
// (HistoryView::load and the digest's read_history_tables), called after the
// artifact checks, so both give the same first error.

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

// Lookups over the stored log, by event id.
class VLog {
public:
    explicit VLog(const VassalTables& t)
        : t_(t), parts_(t.events.size()), vals_(t.events.size()), causes_(t.events.size()),
          cited_by_(t.events.size()) {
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
        for (const db::EventCauseRow& c : t.causes) {
            if (c.cause >= 1 && static_cast<std::uint64_t>(c.cause) <= cited_by_.size()) {
                cited_by_[static_cast<std::size_t>(c.cause - 1)].push_back(c.event);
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
    [[nodiscard]] const std::vector<std::int64_t>& cited_by(std::int64_t e) const {
        static const std::vector<std::int64_t> none;
        return row(e) != nullptr ? cited_by_[static_cast<std::size_t>(e - 1)] : none;
    }

private:
    const VassalTables& t_;
    std::vector<std::pair<std::size_t, std::size_t>> parts_, vals_, causes_;
    std::vector<std::vector<std::int64_t>> cited_by_;
};

struct Bond {
    std::int64_t vassal = 0, overlord = 0, since = 0, since_event = 0;
    std::optional<std::int64_t> until;
    const db::RelationRow* row = nullptr;
};

std::string relation_at(const db::RelationRow& r) {
    return "corrupt table 'relation': row (" + text(r.a_type) + ", " + text(r.a_id) + ", " + text(r.b_type) + ", " +
           text(r.b_id) + ", " + r.kind + ", " + text(r.since) + "): ";
}

std::string event_at(std::int64_t e) {
    return "corrupt table 'event': row " + text(e) + ": ";
}

// The ranges of the values of 15.2 V12 and of kinds 121 to 128 (P5-03 16.4's
// form); hi -1: no maximum.
struct Range {
    std::string_view kind, value;
    std::int64_t lo, hi;
};
constexpr Range RANGES[] = {
    {"region_renamed", "rule", 1, 8},     {"blight", "strength", 1, 3},
    {"vassal_submitted", "how", 0, 1},    {"vassal_submitted", "telling", 0, 2},
    {"vassal_tribute", "people", 1, -1},  {"vassal_tribute", "periods", 0, -1},
    {"vassal_tribute", "forfeit", 0, 1},  {"vassal_tribute", "telling", 0, 2},
    {"vassal_joined_war", "side", 0, 1},  {"vassal_joined_war", "telling", 0, 2},
    {"vassal_refused", "motive", 0, 5},   {"vassal_refused", "counted", 0, 1},
    {"vassal_rebelled", "motive", 0, 7},  {"vassal_rebelled", "telling", 0, 2},
    {"vassal_freed", "how", 0, 6},        {"vassal_freed", "telling", 0, 2},
    {"vassal_absorbed", "years", 0, -1},  {"vassal_absorbed", "telling", 0, 2},
    {"overlord_defended", "telling", 0, 2},
};

}  // namespace

std::optional<std::string> vassal_tables_problem(const VassalTables& t) {
    if (t.catalogue == nullptr) {
        return std::nullopt;
    }
    const VLog log(t);
    const auto ending_of = [&t](std::int64_t civ) -> std::int64_t {
        const auto it = std::lower_bound(t.civ_ids.begin(), t.civ_ids.end(), civ);
        if (it == t.civ_ids.end() || *it != civ || t.civ_endings.size() != t.civ_ids.size()) {
            return 0;
        }
        return t.civ_endings[static_cast<std::size_t>(it - t.civ_ids.begin())];
    };
    // V1 to V3, rows in key order.
    std::vector<Bond> bonds;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "vassal") {
            continue;
        }
        const std::string at = relation_at(r);
        const std::int64_t s = r.since_event;
        if (r.a_type != 3 || r.b_type != 3 || r.a_id == r.b_id || log.key(s) != "vassal_submitted" ||
            log.year(s) != r.since || log.role(s, "vassal") != r.a_id || log.role(s, "overlord") != r.b_id) {
            return at + "vassal since_event " + text(s) + " is not a vassal_submitted of the pair";
        }
        if (r.until) {
            const std::int64_t u = r.until_event;
            const std::string_view uk = log.key(u);
            const bool ends = ((uk == "vassal_freed" || uk == "vassal_absorbed") && log.role(u, "vassal") == r.a_id &&
                               log.role(u, "overlord") == r.b_id) ||
                              (u != 0 && (u == ending_of(r.a_id) || u == ending_of(r.b_id)));
            if (!ends) {
                return at + "vassal until_event " + text(u) + " does not end the bond";
            }
        }
        const Bond mine{r.a_id, r.b_id, r.since, s, r.until, &r};
        const auto end_of = [](const Bond& b) { return b.until ? *b.until : std::numeric_limits<std::int64_t>::max(); };
        for (const Bond& o : bonds) {
            const bool overlap = std::max(mine.since, o.since) < std::min(end_of(mine), end_of(o));
            if (!overlap) {
                continue;
            }
            std::int64_t c = 0;
            if (o.vassal == mine.vassal) {
                c = mine.vassal;
            } else if (o.overlord == mine.vassal) {
                c = mine.vassal;
            } else if (o.vassal == mine.overlord) {
                c = mine.overlord;
            }
            if (c != 0) {  // both rows fail; the first in key order is named (ruling L-V1)
                return relation_at(*o.row) + "vassal rows overlap for c" + text(c) + " in " +
                       text(std::max(mine.since, o.since));
            }
        }
        bonds.push_back(mine);
    }
    // The bond of (v, o) in force in year y (since <= y <= until; reading V-R7), or nullptr.
    const auto bond_at = [&bonds](std::int64_t v, std::int64_t o, std::int64_t y) -> const Bond* {
        for (const Bond& b : bonds) {
            if (b.vassal == v && b.overlord == o && b.since <= y && (!b.until || y <= *b.until)) {
                return &b;
            }
        }
        return nullptr;
    };
    // The values' ranges (V12 and the new kinds), in event order.
    for (const db::EventValueRow& v : t.values) {
        const KindDef* k = log.kind(v.event);
        if (k == nullptr) {
            continue;
        }
        for (const Range& r : RANGES) {
            if (k->key == r.kind && v.seq == k->value_seq(r.value) &&
                (v.value < r.lo || (r.hi >= 0 && v.value > r.hi))) {
                return event_at(v.event) + "value " + std::string(r.value) + " " + text(v.value) + " outside " +
                       text(r.lo) + " to " + (r.hi >= 0 ? text(r.hi) : std::string("its maximum"));
            }
        }
    }
    // V4 to V11, events in id order.
    for (const db::EventRow& e : t.events) {
        const std::string_view k = log.key(e.id);
        const std::string at = event_at(e.id);
        const std::vector<std::int64_t> causes = log.causes(e.id);
        const auto cites = [&](auto pred) { return std::any_of(causes.begin(), causes.end(), pred); };
        if (k == "vassal_submitted") {
            const std::int64_t v = log.role(e.id, "vassal");
            const std::int64_t o = log.role(e.id, "overlord");
            const auto opened = static_cast<std::int64_t>(
                std::count_if(bonds.begin(), bonds.end(), [&e](const Bond& b) { return b.since_event == e.id; }));
            const std::int64_t how = log.value(e.id, "how");
            bool ok = opened == 1;
            if (ok && how == 0) {
                ok = cites([&](std::int64_t c) {
                    const std::string_view ck = log.key(c);
                    return (ck == "peace" || ck == "war_won") && log.role(c, "loser") == v && log.role(c, "winner") == o;
                });
            } else if (ok && how == 1) {
                ok = cites([&](std::int64_t c) {
                    const std::string_view ck = log.key(c);
                    return (ck == "claim" || ck == "claim_settlements") && log.role(c, "claimant") == o &&
                           log.role(c, "holder") == v;
                });
            }
            if (!ok) {
                return at + "vassal_submitted how " + text(how) + " and its cause disagree";
            }
            continue;
        }
        std::int64_t pv = 0;
        std::int64_t po = 0;
        if (k == "vassal_tribute") {
            pv = log.role(e.id, "payer");
            po = log.role(e.id, "payee");
        } else if (k == "vassal_joined_war" || k == "vassal_refused" || k == "overlord_defended") {
            pv = log.role(e.id, "vassal");
            po = log.role(e.id, "overlord");
        } else if (k == "vassal_rebelled") {
            pv = log.role(e.id, "rebel");
            po = log.role(e.id, "overlord");
        }
        if (pv != 0 || po != 0) {
            const Bond* b = bond_at(pv, po, e.year);
            if (b == nullptr) {  // V5
                return at + std::string(k) + " outside a bond";
            }
            if (k == "vassal_tribute") {  // V6
                const std::int64_t forfeit = log.value(e.id, "forfeit");
                const std::int64_t periods = log.value(e.id, "periods");
                bool ok = false;
                if (forfeit == 0) {
                    ok = periods >= 1 && cites([&](std::int64_t c) { return c == b->since_event; });
                } else if (forfeit == 1) {
                    ok = periods == 0 && cites([&](std::int64_t c) {
                             return log.key(c) == "vassal_refused" && log.role(c, "vassal") == pv &&
                                    log.role(c, "overlord") == po && log.value(c, "counted") == 1;
                         });
                }
                if (!ok) {
                    return at + "vassal_tribute forfeit " + text(forfeit) + " and its cause disagree";
                }
            } else if (k == "vassal_rebelled") {  // V8
                bool ok = false;
                for (const std::int64_t c : log.cited_by(e.id)) {
                    const std::string_view ck = log.key(c);
                    if ((ck != "claim" && ck != "claim_settlements") || log.year(c) != e.year ||
                        log.role(c, "claimant") != pv || log.role(c, "holder") != po) {
                        continue;
                    }
                    for (const std::int64_t w : log.cited_by(c)) {
                        ok = ok || (log.key(w) == "war_declared" && log.role(w, "attacker") == pv);
                    }
                }
                if (!ok) {
                    return at + "vassal_rebelled without its war";
                }
            } else {  // V7
                const std::int64_t enemy = log.role(e.id, "enemy");
                const std::int64_t principal = k == "overlord_defended" ? pv : po;
                bool ok = cites([&](std::int64_t c) {
                    if (log.key(c) != "war_declared") {
                        return false;
                    }
                    const std::int64_t a = log.role(c, "attacker");
                    const std::int64_t d = log.role(c, "defender");
                    const bool pair = (a == principal && d == enemy) || (a == enemy && d == principal);
                    if (!pair) {
                        return false;
                    }
                    return k != "vassal_joined_war" || log.value(e.id, "side") == (d == principal ? 0 : 1);
                });
                if (!ok) {
                    return at + std::string(k) + " does not follow its war";
                }
            }
            continue;
        }
        if (k == "vassal_freed") {  // V9
            const std::int64_t v = log.role(e.id, "vassal");
            const std::int64_t o = log.role(e.id, "overlord");
            const std::int64_t how = log.value(e.id, "how");
            bool ok = true;
            if (how == 0 || how == 1) {
                ok = cites([&](std::int64_t c) {
                    const std::string_view ck = log.key(c);
                    if (how == 0 && ck == "civ_conquered") {
                        return log.role(c, "civilization") == o && log.role(c, "conqueror") == v;
                    }
                    if (ck != "peace" && ck != "war_won" && ck != "truce") {
                        return false;
                    }
                    // The war the ending closed: its war row (rebel, overlord).
                    for (const db::RelationRow& r : t.relations) {
                        if (r.kind != "war" || r.a_id != v || r.b_id != o || r.until_event != c) {
                            continue;
                        }
                        for (const std::int64_t claim : log.causes(r.since_event)) {
                            const std::string_view kk = log.key(claim);
                            if (kk != "claim" && kk != "claim_settlements") {
                                continue;
                            }
                            for (const std::int64_t x : log.causes(claim)) {
                                if (log.key(x) == "vassal_rebelled" && log.role(x, "rebel") == v &&
                                    log.role(x, "overlord") == o) {
                                    return true;
                                }
                            }
                        }
                    }
                    return false;
                });
            } else if (how == 2) {
                ok = cites([&](std::int64_t c) { return c != 0 && c == ending_of(o); });
            } else if (how == 3) {
                ok = cites([&](std::int64_t c) { return log.key(c) == "vassal_submitted" && log.role(c, "vassal") == o; });
            } else if (how == 5) {
                // FA-01a 5 V9: the bond's vassal_submitted and exactly one other event, a
                // vassal_joined_war of the pair or a war_declared of the overlord.
                const Bond* b = nullptr;
                for (const Bond& x : bonds) {
                    if (x.vassal == v && x.overlord == o && x.row->until && x.row->until_event == e.id) {
                        b = &x;
                    }
                }
                if (b == nullptr) {
                    b = bond_at(v, o, e.year);
                }
                ok = b != nullptr && causes.size() == 2 &&
                     std::find(causes.begin(), causes.end(), b->since_event) != causes.end();
                if (ok) {
                    const std::int64_t r = causes[0] == b->since_event ? causes[1] : causes[0];
                    const std::string_view rk = log.key(r);
                    ok = (rk == "vassal_joined_war" && log.role(r, "vassal") == v && log.role(r, "overlord") == o) ||
                         (rk == "war_declared" && (log.role(r, "attacker") == o || log.role(r, "defender") == o));
                }
            }
            if (!ok) {
                return at + "vassal_freed how " + text(how) + " and its cause disagree";
            }
        } else if (k == "vassal_absorbed") {  // V10
            if (ending_of(log.role(e.id, "vassal")) != e.id) {
                return at + "vassal_absorbed is not the vassal's end";
            }
        } else if (k == "settlements_ceded") {  // V11
            const bool ok = cites([&](std::int64_t c) {
                const std::string_view ck = log.key(c);
                return ck == "peace" || ck == "war_won" || ck == "vassal_submitted" || ck == "vassal_refused";
            });
            if (!ok) {
                return at + "settlements_ceded without its cause";
            }
        }
    }
    // V14 (FA-01a 5): the causes of a rebellion's motive, events in id order.
    for (const db::EventRow& e : t.events) {
        if (log.key(e.id) != "vassal_rebelled") {
            continue;
        }
        const std::int64_t motive = log.value(e.id, "motive");
        if (motive != 3 && motive != 6 && motive != 7) {
            continue;
        }
        const std::int64_t v = log.role(e.id, "rebel");
        const std::int64_t o = log.role(e.id, "overlord");
        const std::vector<std::int64_t> causes = log.causes(e.id);
        // FA-05 13 (V14 tightened, FA-01a audit A1): motive 3 cites a turn into hatred (change 0) between the
        // rebel's and the overlord's races, either order.
        const auto race_of = [&t](std::int64_t civ) {
            for (const db::CivilizationRow& r : t.civilizations) {
                if (r.id == civ) {
                    return r.race;
                }
            }
            return std::int64_t{0};
        };
        const std::int64_t rv = race_of(v), ro = race_of(o);
        // Integration ruling L-C3 (proposed): the tightened form only with 0.42.0's catalogue (battle holds `ordered`),
        // as FA-04a I-9 for new checks, so that a world or fixture of an older catalogue keeps FA-01a's V14.
        const KindDef* battle_kind = t.catalogue->find("battle");
        const bool tight = battle_kind != nullptr && battle_kind->value_seq("ordered") > 0;
        bool ok = false;
        for (const std::int64_t c : causes) {
            const std::string_view ck = log.key(c);
            if (motive == 3) {
                const std::int64_t a = log.role(c, "race_a"), b = log.role(c, "race_b");
                ok = ok || (ck == "disposition_turned" &&
                            (!tight || (log.value(c, "change") == 0 && ((a == rv && b == ro) || (a == ro && b == rv)))));
            } else if (motive == 7) {
                ok = ok || (ck == "vassal_refused" && log.role(c, "vassal") == v && log.role(c, "overlord") == o &&
                            log.value(c, "counted") == 1);
            } else if (ck == "war_declared" && log.role(c, "defender") == v && log.role(c, "attacker") != o) {
                bool defended = false;
                for (std::int64_t x = c + 1; x < e.id && !defended; ++x) {
                    defended = log.key(x) == "overlord_defended" && log.role(x, "overlord") == o &&
                               log.role(x, "vassal") == v;
                }
                ok = ok || !defended;
            }
        }
        if (!ok) {
            return event_at(e.id) + "vassal_rebelled motive " + text(motive) + " and its cause disagree";
        }
    }
    return std::nullopt;
}

}  // namespace worldgen::history
