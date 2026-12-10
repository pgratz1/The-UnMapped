// FA-03 12.2 (schema 18): the reader checks G1 to G12 of the guilds, one
// function for both history readers (HistoryView::load and the digest's
// read_history_tables), called after the faith checks, so both give the
// same first error. FA-03a 5 (generator 0.38.0): G10 and G11 amended, G13.

#include <algorithm>
#include <array>
#include <span>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/guilds.hpp"

namespace worldgen::history {

namespace {

std::string text(std::int64_t v) {
    return db::format_i64(v);
}

constexpr std::int64_t FACTION_TYPE = 7;
constexpr std::int64_t SETTLEMENT_TYPE = 4;

// Lookups over the stored log, by event id.
class GLog {
public:
    explicit GLog(const GuildTables& t)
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
    // Every entity of role `name`, in participant order.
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
    [[nodiscard]] bool role_names(std::int64_t e, std::string_view name, std::int64_t id) const {
        if (name.empty()) {
            return false;
        }
        const std::vector<std::int64_t> v = roles(e, name);
        return std::find(v.begin(), v.end(), id) != v.end();
    }
    // The causes of e, in stored order (ascending).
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
    const GuildTables& t_;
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
    {"guild_founded", "fit", 0, 8},
    {"guild_founded", "renegade", 0, 1},
    {"guild_founded", "guild_kind", 1, 6},
    {"guild_founded", "telling", 0, 2},
    {"guild_founded", "occasion", 0, 8},  // FA-03a 3.3
    {"guild_founded", "band", 0, 8},
    {"guild_founded", "opener", 0, 16},  // FA-05 12
    {"chapter_opened", "how", 0, 5},
    {"chapter_opened", "link", 0, 3},
    {"chapter_opened", "telling", 0, 2},
    {"guild_driven_out", "motive", 0, 2},
    {"guild_driven_out", "chapters", 1, std::numeric_limits<std::int64_t>::max()},
    {"guild_driven_out", "telling", 0, 2},
    {"guild_house_moved", "how", 0, 2},
    {"guild_house_moved", "opened", 0, 1},
    {"guild_house_moved", "telling", 0, 2},
};

std::int64_t end_of(const db::RelationRow& r) {
    return r.until ? *r.until : std::numeric_limits<std::int64_t>::max();
}

// The figure roles a fit code allows (G9).
bool fit_role(std::int64_t fit, std::int64_t role) {
    switch (fit) {
        case 0:
        case 6: return role == 3;
        case 1:
        case 5: return role == 4;
        case 2: return role == 5;
        case 3: return role == 2;
        case 4:
        case 7: return role == 2 || role == 3 || role == 4;
        case 8: return role == 9;
        default: return false;
    }
}

}  // namespace

// FA-03a 1.1: the occasion classes, in class order, then kind id.
std::span<const GuildOccasionKind> guild_occasion_kinds() noexcept {
    static constexpr std::array<GuildOccasionKind, 15> KINDS = {{
        {"peace", 1, "winner", "loser"},
        {"truce", 1, "parties", ""},
        {"war_won", 1, "winner", "loser"},
        {"sacked", 2, "attacker", "defender"},
        {"settlement_captured", 2, "attacker", "defender"},
        {"famine", 3, "civilization", ""},
        {"plague_outbreak", 3, "civilization", ""},
        {"monster_raid", 4, "civilization", ""},
        {"settlement_overrun", 4, "civilization", ""},
        {"divine_monster", 4, "civilization", ""},
        {"cult_suppressed", 5, "civilization", ""},
        {"trade_opened", 6, "partner_a", "partner_b"},
        {"artifact_corrupted", 7, "civilization", ""},
        {"tyranny", 7, "civilization", ""},
        {"succession_disputed", 8, "civilization", ""},
    }};
    return KINDS;
}

std::int64_t guild_occasion_of(std::string_view kind) noexcept {
    for (const GuildOccasionKind& k : guild_occasion_kinds()) {
        if (k.kind == kind) {
            return k.occasion;
        }
    }
    return 0;
}

std::int64_t guild_band(std::int64_t fit, std::int64_t guild_kind, std::int64_t side) noexcept {
    if (fit == 0) {
        return side == 2 ? 2 : 1;
    }
    return fit == 8 ? 2 + guild_kind : 0;
}

std::optional<std::string> guild_tables_problem(const GuildTables& t) {
    if (t.catalogue == nullptr) {
        return std::nullopt;
    }
    const GLog log(t);
    const auto faction = [&t](std::int64_t k) -> const db::FactionRow* {
        return k >= 1 && static_cast<std::uint64_t>(k) <= t.factions.size() &&
                       t.factions[static_cast<std::size_t>(k - 1)].id == k
                   ? &t.factions[static_cast<std::size_t>(k - 1)]
                   : nullptr;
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
    // The owner of settlement u at year y: its latest census row at or
    // before y (reading F-I10: also the row before y, as a change later in
    // the same year is booked at y).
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
    // An owner change of u booked at year y (G6).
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
    // The ranges of the new values, in event order.
    for (const db::EventValueRow& v : t.values) {
        const std::string_view k = log.key(v.event);
        if (k.empty()) {
            continue;
        }
        const KindDef* kd = t.catalogue->find(k);
        for (const Range& r : RANGES) {
            if (k == r.kind && kd != nullptr && v.seq == kd->value_seq(r.value) && (v.value < r.lo || v.value > r.hi)) {
                return event_at(v.event) + "value " + std::string(r.value) + " " + text(v.value) + " outside " +
                       text(r.lo) + " to " + (r.hi == std::numeric_limits<std::int64_t>::max() ? std::string("any") : text(r.hi));
            }
        }
    }
    // G1: the guild_kind rows.
    std::set<std::int64_t> kind_ids;
    for (std::size_t i = 0; i < t.guild_kinds.size(); ++i) {
        const db::GuildKindRow& r = t.guild_kinds[i];
        if (r.id != static_cast<std::int64_t>(i) + 1 || r.id > 6 || r.side < 0 || r.side > 2 || r.hidden < 0 ||
            r.hidden > 1 || r.min_kind < 1 || r.min_kind > 5) {
            return "corrupt table 'guild_kind': row " + text(r.id) + ": guild_kind row " + text(r.id) +
                   " is not an echo of the data";
        }
        kind_ids.insert(r.id);
    }
    // G3, G2: the faction rows.
    std::set<std::int64_t> subkinds;
    for (const db::FactionRow& r : t.factions) {
        const std::string at = "corrupt table 'faction': row " + text(r.id) + ": ";
        // FA-04 13.2 (O2): kind 3, an order, with a charge 1 to 5; two orders may share one.
        const bool kind_ok = (r.kind == 1 && r.subkind == 0) ||
                             (r.kind == 2 && kind_ids.count(r.subkind) != 0 && subkinds.insert(r.subkind).second) ||
                             (r.kind == 3 && r.subkind >= 1 && r.subkind <= 6);  // FA-04 r2: charge 6 hunt
        if (!kind_ok) {
            return at + "faction fa" + text(r.id) + " kind " + text(r.kind) + " subkind " + text(r.subkind) +
                   " is not allowed";
        }
        if (r.kind != 2) {
            continue;
        }
        const db::SiteRow* seat = site(r.seat);
        const bool ok = r.god == 0 && figure(r.founder) != nullptr && seat != nullptr && seat->kind == 8 &&
                        seat->origin_event == r.founding_event && log.key(r.founding_event) == "guild_founded" &&
                        log.role(r.founding_event, "guild") == r.id && log.year(r.founding_event) == r.founded_year &&
                        r.status == 1 && r.ending == 0 && !r.ended_year && r.ending_event == 0;
        if (!ok) {
            return at + "guild fa" + text(r.id) + " columns do not fit its founding";
        }
    }
    // G4 to G6: the chapter rows in key order.
    std::vector<const db::RelationRow*> chapters;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "chapter") {
            continue;
        }
        // FA-04 13.2: G4 to G6 apply to the chapter rows of guilds only; O5 checks an order's.
        if (const db::FactionRow* of = faction(r.a_id); r.a_type == FACTION_TYPE && of != nullptr && of->kind == 3) {
            continue;
        }
        const std::string at = relation_at(r);
        const std::int64_t s = r.since_event;
        const std::string_view sk = log.key(s);
        const db::FactionRow* f = faction(r.a_id);
        const bool names = log.role(s, "guild") == r.a_id && log.role(s, "settlement") == r.b_id;
        const bool since_ok =
            r.a_type == FACTION_TYPE && f != nullptr && f->kind == 2 && r.b_type == SETTLEMENT_TYPE && names &&
            log.year(s) == r.since &&
            (sk == "guild_founded" || sk == "chapter_opened" || (sk == "guild_house_moved" && log.value(s, "opened") == 1));
        if (!since_ok) {
            return at + "chapter since_event " + text(s) + " does not open it";
        }
        for (const db::RelationRow* o : chapters) {
            if (o->a_id == r.a_id && o->b_id == r.b_id && std::max(o->since, r.since) < std::min(end_of(*o), end_of(r))) {
                return at + "chapter rows overlap for fa" + text(r.a_id) + " in s" + text(r.b_id) + " in " +
                       text(std::max(o->since, r.since));
            }
        }
        chapters.push_back(&r);
        if (r.until) {
            const std::int64_t u = r.until_event;
            const std::string_view uk = log.key(u);
            bool ok = false;
            if (uk == "guild_driven_out") {
                ok = log.role(u, "guild") == r.a_id && owned_at(r.b_id, log.year(u), log.role(u, "civilization"));
            } else if (log.row(u) != nullptr) {
                const std::int64_t b = r.b_id;
                const bool ruin = std::any_of(t.settlements.begin(), t.settlements.end(),
                                              [b, u](const db::SettlementRow& x) { return x.id == b && x.ruin_event == u; });
                ok = log.names_settlement(u, b) || ruin || owner_changed(b, log.year(u));
            }
            if (!ok) {
                return at + "chapter until_event " + text(u) + " does not close it";
            }
        }
    }
    // G7: the guild houses in id order.
    for (const db::SiteRow& r : t.sites) {
        if (r.kind != 8) {
            continue;
        }
        const std::int64_t o = r.origin_event;
        const std::string_view ok_kind = log.key(o);
        const db::EventRow* oe = log.row(o);
        bool ok = (ok_kind == "guild_founded" || ok_kind == "guild_house_moved") && log.role(o, "site") == r.id &&
                  oe != nullptr && oe->settlement == r.settlement;
        if (ok && r.ending != 0) {
            ok = r.ending == 7 && log.key(r.ending_event) == "guild_house_moved" &&
                 log.role(r.ending_event, "former") == r.id && r.ended_year &&
                 log.year(r.ending_event) == *r.ended_year;
        }
        if (!ok) {
            return "corrupt table 'site': row " + text(r.id) + ": guild house si" + text(r.id) +
                   " does not fit its events";
        }
    }
    // G8: the founders of record in id order.
    for (const db::FigureRow& r : t.figures) {
        if (r.role != 9) {
            continue;
        }
        if (log.key(r.start_event) != "guild_founded" || log.role(r.start_event, "founder") != r.id ||
            log.value(r.start_event, "fit") != 8) {
            return "corrupt table 'figure': row " + text(r.id) + ": founder f" + text(r.id) +
                   " was not recorded by its founding";
        }
    }
    // G9 to G12: the events in id order.
    std::set<std::int64_t> returned;  // FA-03a G10: the 134 cited by a return
    for (const db::EventRow& e : t.events) {
        const std::string_view k = log.key(e.id);
        if (k != "guild_founded" && k != "chapter_opened" && k != "guild_driven_out" && k != "guild_house_moved") {
            continue;
        }
        const std::string at = event_at(e.id);
        const std::int64_t g = log.role(e.id, "guild");
        std::int64_t opened = 0, opened_fit = 0, closed = 0, closed_fit = 0;
        for (const db::RelationRow* r : chapters) {
            if (r->since_event == e.id) {
                ++opened;
                opened_fit += r->a_id == g && r->b_id == log.role(e.id, "settlement") ? 1 : 0;
            }
            if (r->until && r->until_event == e.id) {
                ++closed;
                closed_fit += r->a_id == g ? 1 : 0;
            }
        }
        if (k == "guild_founded") {
            const db::FactionRow* f = faction(g);
            const db::FigureRow* fig = figure(log.role(e.id, "founder"));
            const bool ok = opened == 1 && opened_fit == 1 && f != nullptr && fig != nullptr &&
                            f->founder == fig->id && fit_role(log.value(e.id, "fit"), fig->role) &&
                            log.value(e.id, "guild_kind") == f->subkind;
            if (!ok) {
                return at + "guild_founded e" + text(e.id) + " and its guild disagree";
            }
        } else if (k == "chapter_opened") {
            const std::int64_t how = log.value(e.id, "how");
            const bool from = log.role(e.id, "from") != 0;
            bool ok = opened == 1 && opened_fit == 1 && from == (how == 1) &&
                      (log.value(e.id, "link") == 0) == (how != 1);
            // FA-03a 5 G10: a return cites exactly its 134, of an earlier year, of the same guild and realm, and
            // no other return cites it.
            if (ok && how == 5) {
                const std::vector<std::int64_t> cs = log.causes(e.id);
                const std::int64_t d = cs.size() == 1 ? cs.front() : 0;
                ok = d != 0 && log.key(d) == "guild_driven_out" && log.year(d) < e.year && log.role(d, "guild") == g &&
                     log.role(d, "civilization") == log.role(e.id, "civilization") && returned.insert(d).second;
            }
            if (!ok) {
                return at + "chapter_opened e" + text(e.id) + " and its row disagree";
            }
        } else if (k == "guild_driven_out") {
            const std::int64_t c = log.role(e.id, "civilization");
            bool ok = closed == log.value(e.id, "chapters") && closed_fit == closed;
            std::vector<std::int64_t> towns;
            for (const db::RelationRow* r : chapters) {
                if (ok && r->until && r->until_event == e.id) {
                    ok = owned_at(r->b_id, e.year, c);
                    towns.push_back(r->b_id);
                }
            }
            // FA-03a 5 G11: its settlement participants are the closed rows' towns, ascending.
            std::stable_sort(towns.begin(), towns.end());
            ok = ok && log.roles(e.id, "settlement") == towns;
            if (!ok) {
                return at + "guild_driven_out e" + text(e.id) + " and its rows disagree";
            }
        } else {
            const db::SiteRow* h = site(log.role(e.id, "site"));
            const db::SiteRow* former = site(log.role(e.id, "former"));
            const bool opens = opened == 1 && opened_fit == 1;
            const bool ok = h != nullptr && h->kind == 8 && h->origin_event == e.id && h->settlement == e.settlement &&
                            former != nullptr && former->kind == 8 && former->ending == 7 &&
                            former->ending_event == e.id && (log.value(e.id, "opened") == 1) == opens &&
                            (opened == 0 || opens);
            if (!ok) {
                return at + "guild_house_moved e" + text(e.id) + " and its houses disagree";
            }
        }
    }
    // FA-03a 5 G13: every founding's occasion and band, in event id order.
    for (const db::EventRow& e : t.events) {
        if (log.key(e.id) != "guild_founded") {
            continue;
        }
        const std::int64_t o = log.value(e.id, "occasion");
        const std::int64_t b = log.value(e.id, "band");
        const std::int64_t c = log.role(e.id, "civilization");
        std::int64_t matching = 0;
        std::int64_t occasion_year = 0;  // FA-05 13: the year of the qualifying cause of class o
        bool any_class = false;
        for (const std::int64_t x : log.causes(e.id)) {
            const std::string_view xk = log.key(x);
            for (const GuildOccasionKind& k : guild_occasion_kinds()) {
                if (k.kind != xk) {
                    continue;
                }
                // Integration reading 1 (tests reading R-T1): only a cause of a class kind that names the founding
                // realm in the class's role, of a year not after the founding, counts; a founder's deed of a class
                // kind naming another realm is allowed beside o = 0 (1.1's fallback clause).
                if (log.year(x) > e.year || !(log.role_names(x, k.role_a, c) || log.role_names(x, k.role_b, c))) {
                    continue;
                }
                any_class = true;
                if (k.occasion == o) {
                    ++matching;
                    occasion_year = log.year(x);
                }
            }
        }
        const std::int64_t kind = log.value(e.id, "guild_kind");
        std::int64_t side = -1;
        for (const db::GuildKindRow& r : t.guild_kinds) {
            side = r.id == kind ? r.side : side;
        }
        bool occasion_ok = o == 0 ? !any_class : matching == 1;
        // FA-05 13 (the spec's "G10 (amended)", read as G13, impl reading I-4), when the catalogue holds opener:
        // opener as 5.3 from occasion, the cited occasion's year and the 132's year.
        if (const std::int64_t opener = log.value(e.id, "opener"); occasion_ok && opener != -1) {
            occasion_ok = opener == guild_opener(o, occasion_year, e.year);
        }
        if (!occasion_ok || b != guild_band(log.value(e.id, "fit"), kind, side)) {
            return event_at(e.id) + "guild_founded e" + text(e.id) + " occasion " + text(o) + " band " + text(b) +
                   " and its causes disagree";
        }
    }
    return std::nullopt;
}

}  // namespace worldgen::history
