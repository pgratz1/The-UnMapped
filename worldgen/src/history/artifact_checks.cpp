// P5-11 9 (schema 15): the reader checks of the artifact tables, one
// function for both history readers (HistoryView::load and the digest's
// read_history_tables), as monster_tables_problem and
// pantheon_tables_problem.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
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

// The holder type of each state (6.2): 1 kept by a realm (3), 2 borne by a
// figure (6), 3 hoarded by a monster (8), 4 lost (4, 5 or 9), 5 buried with
// a figure (6), 6 enshrined at a site (9).
bool holder_type_fits(std::int64_t state, std::int64_t type) noexcept {
    switch (state) {
        case 1: return type == 3;
        case 2: return type == 6;
        case 3: return type == 8;
        case 4: return type == 4 || type == 5 || type == 9;
        case 5: return type == 6;
        case 6: return type == 9;
        default: return false;
    }
}

// Lookups over the stored log, by event id (ids 1, 2, ... checked before).
class Log {
public:
    explicit Log(const ArtifactTables& t) : t_(t), parts_(t.events.size()), vals_(t.events.size()),
                                            causes_(t.events.size()) {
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
    [[nodiscard]] const KindDef* kind(std::int64_t e) const noexcept {
        const db::EventRow* r = row(e);
        return r != nullptr ? t_.catalogue->find_id(r->kind) : nullptr;
    }
    [[nodiscard]] std::string_view key(std::int64_t e) const noexcept {
        const KindDef* k = kind(e);
        return k != nullptr ? std::string_view(k->key) : std::string_view();
    }
    // The first participant of `role`, 0 none; the number of them.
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
    [[nodiscard]] std::int64_t count(std::int64_t e, std::string_view name) const noexcept {
        const KindDef* k = kind(e);
        const RoleDef* r = k != nullptr ? k->find_role(name) : nullptr;
        if (r == nullptr) {
            return 0;
        }
        std::int64_t n = 0;
        const auto [a, b] = parts_[static_cast<std::size_t>(e - 1)];
        for (std::size_t i = a; i < b; ++i) {
            n += t_.participants[i].role == r->seq ? 1 : 0;
        }
        return n;
    }
    // The value of `key`, -1 when absent.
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
    // The causes of e, in stored order.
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
    [[nodiscard]] bool caused_by(std::int64_t e, std::int64_t cause) const noexcept {
        if (row(e) == nullptr) {
            return false;
        }
        const auto [a, b] = causes_[static_cast<std::size_t>(e - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t_.causes[i].cause == cause) {
                return true;
            }
        }
        return false;
    }

private:
    const ArtifactTables& t_;
    std::vector<std::pair<std::size_t, std::size_t>> parts_, vals_, causes_;
};

bool has(std::span<const std::int64_t> sorted, std::int64_t id) {
    return std::binary_search(sorted.begin(), sorted.end(), id);
}

template <class Row>
bool dense_has(std::span<const Row> rows, std::int64_t id) {
    return id >= 1 && static_cast<std::uint64_t>(id) <= rows.size() && rows[static_cast<std::size_t>(id - 1)].id == id;
}

std::optional<std::string> kind_rows_problem(const ArtifactTables& t) {
    for (std::size_t i = 0; i < t.kinds.size(); ++i) {
        const db::ArtifactKindRow& k = t.kinds[i];
        const std::string at = "corrupt table 'artifact_kind': row " + text(k.id) + ": ";
        const std::int64_t c = k.artifact_class;
        if (k.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + text(k.id) + " is not " + text(static_cast<std::int64_t>(i) + 1);
        }
        if (c < 1 || c > 5) return at + "class " + text(c) + " outside 1 to 5";
        if (k.battle_permille < 0 || k.battle_permille > 500) {
            return at + "battle_permille " + text(k.battle_permille) + " outside 0 to 500";
        }
        if (k.battle_permille != 0 && c != 1 && c != 2) {
            return at + "battle_permille " + text(k.battle_permille) + " needs arms or armour";
        }
        if (k.hunt_permille < 0 || k.hunt_permille > 1000) {
            return at + "hunt_permille " + text(k.hunt_permille) + " outside 0 to 1000";
        }
        if (k.hunt_permille != 0 && (c == 3 || c == 4)) {
            return at + "hunt_permille " + text(k.hunt_permille) + " of regalia or a relic";
        }
        if (k.claim_permille < 0 || k.claim_permille > 1000) {
            return at + "claim_permille " + text(k.claim_permille) + " outside 0 to 1000";
        }
    }
    return std::nullopt;
}

std::optional<std::string> artifact_rows_problem(const ArtifactTables& t, const Log& log) {
    for (std::size_t i = 0; i < t.artifacts.size(); ++i) {
        const db::ArtifactRow& a = t.artifacts[i];
        const std::string at = "corrupt table 'artifact': row " + text(a.id) + ": ";
        if (a.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + text(a.id) + " is not " + text(static_cast<std::int64_t>(i) + 1);
        }
        if (!dense_has(t.kinds, a.kind)) return at + "kind " + text(a.kind) + " is not a row of artifact_kind";
        if (!has(t.civ_ids, a.civ)) return at + "unknown civilization " + text(a.civ);
        if (a.maker_kind < 1 || a.maker_kind > 4) return at + "maker_kind " + text(a.maker_kind) + " outside 1 to 4";
        if (a.deep < 0 || a.deep > 1) return at + "deep " + text(a.deep) + " outside 0 to 1";
        if (a.deep == 1 && a.maker_kind > 2) return at + "deep 1 for maker_kind " + text(a.maker_kind);
        const db::EventRow* made = log.row(a.made_event);
        if (made == nullptr || log.key(a.made_event) != "artifact_made" || log.role(a.made_event, "artifact") != a.id) {
            return at + "made_event " + text(a.made_event) + " is not an artifact_made naming it";
        }
        if (made->year != a.made_year) {
            return at + "made_event " + text(a.made_event) + " is not of year " + text(a.made_year);
        }
        const bool smith = a.maker_kind == 1 || a.maker_kind == 2;
        const db::FigureRow* maker = dense_has(t.figures, a.maker) ? &t.figures[static_cast<std::size_t>(a.maker - 1)]
                                                                   : nullptr;
        std::int64_t maker_civ = 0;
        if (smith || a.maker_kind == 3) {
            if (maker == nullptr || maker->role != (smith ? 8 : 5) || (smith && maker->start_event != a.made_event)) {
                return at + "maker " + text(a.maker) + " is not its " + (smith ? "smith" : "caster");
            }
            maker_civ = a.maker_kind == 2 ? log.role(a.made_event, "maker_realm") : maker->civ;
            if (a.god != 0) return at + "god " + text(a.god) + " for maker_kind " + text(a.maker_kind);
        } else {
            if (a.maker != 0) return at + "maker " + text(a.maker) + " for a god-given artifact";
            if (!dense_has(t.gods, a.god)) return at + "god " + text(a.god) + " is not a god";
        }
        const bool agree = log.role(a.made_event, "civilization") == a.civ &&
                           log.role(a.made_event, "maker") == a.maker && log.role(a.made_event, "god") == a.god &&
                           a.maker_civ == maker_civ && log.role(a.made_event, "site") == a.maker_site &&
                           log.value(a.made_event, "maker_kind") == a.maker_kind &&
                           log.value(a.made_event, "deep") == a.deep;
        if (!agree) return at + "made_event " + text(a.made_event) + " disagrees with the row";
        if (a.maker_site != 0 && !dense_has(t.sites, a.maker_site)) {
            return at + "maker_site " + text(a.maker_site) + " is not a site";
        }
        // Lead ruling (P5-11 reading 2): a cause of the making, not the first.
        if (!log.caused_by(a.made_event, a.occasion_event)) {
            return at + "occasion_event " + text(a.occasion_event) + " is not a cause of the making";
        }
    }
    return std::nullopt;
}

bool holder_exists(const ArtifactTables& t, std::int64_t type, std::int64_t id) {
    switch (type) {
        case 3: return has(t.civ_ids, id);
        case 4: return dense_has(t.settlements, id);
        case 5: return has(t.region_ids, id);
        case 6: return dense_has(t.figures, id);
        case 8: return dense_has(t.monsters, id);
        case 9: return dense_has(t.sites, id);
        default: return false;
    }
}

std::optional<std::string> one_holding_problem(const ArtifactTables& t, const Log& log, const db::ArtifactHoldingRow& h) {
    const std::string at = "corrupt table 'artifact_holding': holding " + text(h.seq) + " of artifact " +
                           text(h.artifact) + ": ";
    if (h.to_year && h.from_year > *h.to_year) {
        return at + "from_year " + text(h.from_year) + " above to_year " + text(*h.to_year);
    }
    const db::EventRow* e = log.row(h.event);
    if (e == nullptr || e->year != h.from_year) return at + "event " + text(h.event) + " is not of year " + text(h.from_year);
    if (h.state < 1 || h.state > 6) return at + "state " + text(h.state) + " outside 1 to 6";
    if (!holder_type_fits(h.state, h.holder_type)) {
        return at + "holder_type " + text(h.holder_type) + " for state " + text(h.state);
    }
    if (!holder_exists(t, h.holder_type, h.holder)) {
        return at + "holder " + text(h.holder) + " of type " + text(h.holder_type) + " does not exist";
    }
    if (h.state <= 3) {
        if (h.region != 0 || h.settlement != 0 || h.site != 0 || h.x != 0 || h.y != 0) {
            return at + "place columns not 0 for state " + text(h.state);
        }
        return std::nullopt;
    }
    if (!has(t.region_ids, h.region)) return at + "region " + text(h.region) + " is not a region";
    if (h.x < 0 || h.y < 0 || (t.map_size > 0 && (h.x >= t.map_size || h.y >= t.map_size))) {
        return at + "cell (" + text(h.x) + ", " + text(h.y) + ") outside the map";
    }
    if (h.holder_type == 9 && h.site != h.holder) return at + "site " + text(h.site) + " is not the holder";
    if (h.holder_type == 4 && h.settlement != h.holder) {
        return at + "settlement " + text(h.settlement) + " is not the holder";
    }
    return std::nullopt;
}

std::optional<std::string> holding_rows_problem(const ArtifactTables& t, const Log& log) {
    std::size_t i = 0;
    for (const db::ArtifactRow& a : t.artifacts) {
        std::int64_t seq = 0;
        const db::ArtifactHoldingRow* last = nullptr;
        while (i < t.holdings.size() && t.holdings[i].artifact == a.id) {
            const db::ArtifactHoldingRow& h = t.holdings[i];
            const std::string at = "corrupt table 'artifact_holding': holding " + text(h.seq) + " of artifact " +
                                   text(a.id) + ": ";
            if (h.seq != seq + 1) return at + "seq not consecutive";
            if (h.seq == 1 && (h.from_year != a.made_year || h.event != a.made_event)) {
                return at + "the first holding does not open with the making";
            }
            if (last != nullptr && (last->to_year != h.from_year || last->until_event != h.event)) {
                return "corrupt table 'artifact_holding': holding " + text(last->seq) + " of artifact " + text(a.id) +
                       ": does not close where holding " + text(h.seq) + " opens";
            }
            const bool open = i + 1 == t.holdings.size() || t.holdings[i + 1].artifact != a.id;
            if (!open && (!h.to_year || h.until_event == 0)) return at + "closed holding without to_year";
            if (open && (h.to_year || h.until_event != 0)) return at + "the last holding is not open";
            if (std::optional<std::string> why = one_holding_problem(t, log, h)) {
                return why;
            }
            last = &h;
            seq = h.seq;
            ++i;
        }
        if (last == nullptr) {
            return "corrupt table 'artifact_holding': artifact " + text(a.id) + " has no holding";
        }
        if (a.status != last->state) {
            return "corrupt table 'artifact': row " + text(a.id) + ": status " + text(a.status) +
                   " is not the last holding's state " + text(last->state);
        }
    }
    if (i < t.holdings.size()) {
        const db::ArtifactHoldingRow& h = t.holdings[i];
        return "corrupt table 'artifact_holding': holding " + text(h.seq) + " of artifact " + text(h.artifact) +
               ": not an artifact, or out of order";
    }
    return std::nullopt;
}

// r4 9: a holding of state 6 at site s counts for 117's third check when s
// is open at `year`, its origin_event names a faction k of the artifact's
// god, and c has a faith_of row of k in force at `year`.
bool faith_enshrined(const ArtifactTables& t, const Log& log, const db::ArtifactRow& art, std::int64_t s,
                     std::int64_t c, std::int64_t year) {
    if (!dense_has(t.sites, s)) {
        return false;
    }
    const db::SiteRow& site = t.sites[static_cast<std::size_t>(s - 1)];
    if (site.ended_year && *site.ended_year < year) {
        return false;
    }
    const std::int64_t k = log.role(site.origin_event, "faction");
    if (k == 0 || log.role(site.origin_event, "god") != art.god) {
        return false;
    }
    constexpr auto faction_type = static_cast<std::int64_t>(EntityType::faction);
    constexpr auto civ_type = static_cast<std::int64_t>(EntityType::civilization);
    return std::any_of(t.relations.begin(), t.relations.end(), [&](const db::RelationRow& r) {
        return r.kind == "faith_of" && r.a_type == faction_type && r.a_id == k && r.b_type == civ_type &&
               r.b_id == c && r.since <= year && (!r.until || *r.until >= year);
    });
}

// r2 9: the checks of kind 117 (artifact_corrupted), in their order, after
// every check above. The artifact exists (the participant check).
std::optional<std::string> one_corrupted_problem(const ArtifactTables& t, const Log& log, const db::EventRow& e) {
    const std::string at = "corrupt table 'event': row " + text(e.id) + ": ";
    const std::int64_t temper = log.value(e.id, "temper");
    if (temper != 1 && temper != 3) {
        return at + "artifact_corrupted temper " + text(temper) + " is not 1 or 3";
    }
    const std::int64_t a = log.role(e.id, "artifact");
    const std::int64_t c = log.role(e.id, "civilization");
    if (!dense_has(t.artifacts, a)) {
        return at + "artifact_corrupted: ar" + text(a) + " is not of an evil god";
    }
    const db::ArtifactRow& art = t.artifacts[static_cast<std::size_t>(a - 1)];
    const std::int64_t g = log.role(e.id, "god");
    const auto god = std::find_if(t.gods.begin(), t.gods.end(), [g](const db::GodRow& x) { return x.id == g; });
    if (g == 0 || g != art.god || god == t.gods.end() || god->camp != 2) {
        return at + "artifact_corrupted: ar" + text(a) + " is not of an evil god";
    }
    const auto lo = std::lower_bound(t.holdings.begin(), t.holdings.end(), a,
                                     [](const db::ArtifactHoldingRow& h, std::int64_t x) { return h.artifact < x; });
    const db::ArtifactHoldingRow* kept = nullptr;
    for (auto it = lo; it != t.holdings.end() && it->artifact == a; ++it) {
        const bool in_year = it->from_year <= e.year && (!it->to_year || *it->to_year >= e.year);
        const bool by_c = (it->state == 1 && it->holder == c) ||
                          (it->state == 6 && faith_enshrined(t, log, art, it->site, c, e.year));  // r4
        if (in_year && by_c) {
            kept = &*it;
        }
    }
    if (kept == nullptr) {
        return at + "artifact_corrupted: ar" + text(a) + " not kept by c" + text(c) + " in " + text(e.year);
    }
    if (!log.caused_by(e.id, kept->event) || !log.caused_by(e.id, art.made_event)) {
        return at + "artifact_corrupted: ar" + text(a) + " does not cite its holding and making";
    }
    return std::nullopt;
}

// r3 9: the checks of kind 118 (bearer_corrupted), in their order.
std::optional<std::string> one_bearer_problem(const ArtifactTables& t, const Log& log, const db::EventRow& e,
                                              std::set<std::int64_t>& named) {
    const std::string at = "corrupt table 'event': row " + text(e.id) + ": ";
    const std::int64_t role = log.value(e.id, "role");
    const std::int64_t f = log.role(e.id, "figure");
    const db::FigureRow* fig = dense_has(t.figures, f) ? &t.figures[static_cast<std::size_t>(f - 1)] : nullptr;
    if ((role != 3 && role != 4) || fig == nullptr || fig->role != role) {
        return at + "bearer_corrupted role " + text(role) + " is not the figure's";
    }
    const std::int64_t a = log.role(e.id, "artifact");
    if (!dense_has(t.artifacts, a)) {
        return at + "bearer_corrupted: ar" + text(a) + " is not of an evil god";
    }
    const db::ArtifactRow& art = t.artifacts[static_cast<std::size_t>(a - 1)];
    const std::int64_t g = log.role(e.id, "god");
    const auto god = std::find_if(t.gods.begin(), t.gods.end(), [g](const db::GodRow& x) { return x.id == g; });
    if (g == 0 || g != art.god || god == t.gods.end() || god->camp != 2) {
        return at + "bearer_corrupted: ar" + text(a) + " is not of an evil god";
    }
    const auto lo = std::lower_bound(t.holdings.begin(), t.holdings.end(), a,
                                     [](const db::ArtifactHoldingRow& h, std::int64_t x) { return h.artifact < x; });
    const db::ArtifactHoldingRow* borne = nullptr;
    for (auto it = lo; it != t.holdings.end() && it->artifact == a; ++it) {
        if (it->state == 2 && it->holder == f && it->from_year <= e.year && (!it->to_year || *it->to_year >= e.year)) {
            borne = &*it;
        }
    }
    if (borne == nullptr) {
        return at + "bearer_corrupted: ar" + text(a) + " not borne by f" + text(f) + " in " + text(e.year);
    }
    if (fig->born > e.year || (fig->died && *fig->died < e.year) || !named.insert(f).second) {
        return at + "bearer_corrupted: f" + text(f) + " dead or corrupted twice";
    }
    if (!log.caused_by(e.id, borne->event) || !log.caused_by(e.id, art.made_event)) {
        return at + "bearer_corrupted: ar" + text(a) + " does not cite its holding and making";
    }
    return std::nullopt;
}

// P5-11a 11: the checks of kind 119 (artifact_cast_out), in their order,
// after those of 118. The artifact exists (the participant check).
std::optional<std::string> one_cast_out_problem(const ArtifactTables& t, const Log& log, const db::EventRow& e) {
    const std::string at = "corrupt table 'event': row " + text(e.id) + ": ";
    const std::int64_t role = log.value(e.id, "role");
    const std::int64_t f = log.role(e.id, "figure");
    const std::int64_t c = log.role(e.id, "civilization");
    const db::FigureRow* fig = dense_has(t.figures, f) ? &t.figures[static_cast<std::size_t>(f - 1)] : nullptr;
    if ((role != 1 && role != 3 && role != 4) || fig == nullptr || fig->role != role) {
        return at + "artifact_cast_out role " + text(role) + " is not the figure's";
    }
    const std::int64_t a = log.role(e.id, "artifact");
    if (!dense_has(t.artifacts, a)) {
        return at + "artifact_cast_out: ar" + text(a) + " is not of an evil god";
    }
    const db::ArtifactRow& art = t.artifacts[static_cast<std::size_t>(a - 1)];
    const std::int64_t g = log.role(e.id, "god");
    const auto god = std::find_if(t.gods.begin(), t.gods.end(), [g](const db::GodRow& x) { return x.id == g; });
    if (g == 0 || g != art.god || god == t.gods.end() || god->camp != 2) {
        return at + "artifact_cast_out: ar" + text(a) + " is not of an evil god";
    }
    const auto lo = std::lower_bound(t.holdings.begin(), t.holdings.end(), a,
                                     [](const db::ArtifactHoldingRow& h, std::int64_t x) { return h.artifact < x; });
    const db::ArtifactHoldingRow* closed = nullptr;
    const db::ArtifactHoldingRow* opened = nullptr;
    for (auto it = lo; it != t.holdings.end() && it->artifact == a; ++it) {
        closed = it->until_event == e.id ? &*it : closed;
        opened = it->event == e.id ? &*it : opened;
    }
    const bool held = closed != nullptr && (role == 1 ? (closed->state == 1 && closed->holder == c)
                                                      : (closed->state == 2 && closed->holder == f));
    if (!held) {
        return at + "artifact_cast_out: ar" + text(a) + " not held by c" + text(c) + " or f" + text(f) + " before e" +
               text(e.id);
    }
    const auto on_cell = [&](const auto& rows, std::int64_t id, const db::ArtifactHoldingRow& h) {
        return id == 0 || (dense_has(rows, id) && rows[static_cast<std::size_t>(id - 1)].x == h.x &&
                           rows[static_cast<std::size_t>(id - 1)].y == h.y);
    };
    const bool placed = opened != nullptr && opened->state == 4 && opened->holder_type == 5 &&
                        opened->holder == e.region && opened->region == e.region && opened->x >= 0 && opened->y >= 0 &&
                        (t.map_size == 0 || (opened->x < t.map_size && opened->y < t.map_size)) &&
                        on_cell(t.settlements, opened->settlement, *opened) && on_cell(t.sites, opened->site, *opened);
    if (!placed) {
        return at + "artifact_cast_out: ar" + text(a) + " not lost by e" + text(e.id) + " at a definite place";
    }
    bool of_c = false;
    if (role == 1) {
        constexpr auto fig_type = static_cast<std::int64_t>(EntityType::figure);
        constexpr auto civ_type = static_cast<std::int64_t>(EntityType::civilization);
        of_c = std::any_of(t.relations.begin(), t.relations.end(), [&](const db::RelationRow& r) {
            return r.kind == "ruled" && r.a_type == fig_type && r.a_id == f && r.b_type == civ_type && r.b_id == c &&
                   r.since <= e.year && (!r.until || *r.until >= e.year);
        });
    } else {
        of_c = fig->civ == c && fig->born <= e.year && (!fig->died || *fig->died >= e.year);
    }
    if (!of_c) {
        return at + "artifact_cast_out: f" + text(f) + " not of c" + text(c) + " at e" + text(e.id);
    }
    std::int64_t last = 0;  // the artifact's largest-id event 117 or 118 below e
    for (const db::EventRow& x : t.events) {
        if (x.id >= e.id) {
            break;
        }
        const std::string_view k = log.key(x.id);
        if ((k == "artifact_corrupted" || k == "bearer_corrupted") && log.role(x.id, "artifact") == a) {
            last = x.id;
        }
    }
    if (!log.caused_by(e.id, closed->event) || !log.caused_by(e.id, art.made_event) ||
        (last != 0 && !log.caused_by(e.id, last))) {
        return at + "artifact_cast_out: ar" + text(a) + " does not cite its holding, making and last corruption";
    }
    return std::nullopt;
}

// P5-11b 8: the deed of an event 117 of civilization c is an event of d's
// kind naming c in its role (1 war_declared attacker, 2 claim or
// claim_settlements claimant, 3 alliance_betrayed betrayer with motive 4, 4
// people_expelled civilization with turned 1, 5 cult_suppressed
// civilization, 6 exiled civilization with driven not 0, 7 tyranny
// civilization).
bool is_deed_event(const Log& log, std::int64_t x, std::int64_t d, std::int64_t c) {
    const std::string_view k = log.key(x);
    switch (d) {
        case 1: return k == "war_declared" && log.role(x, "attacker") == c;
        case 2: return (k == "claim" || k == "claim_settlements") && log.role(x, "claimant") == c;
        case 3: return k == "alliance_betrayed" && log.role(x, "betrayer") == c && log.value(x, "motive") == 4;
        case 4: return k == "people_expelled" && log.role(x, "civilization") == c && log.value(x, "turned") == 1;
        case 5: return k == "cult_suppressed" && log.role(x, "civilization") == c;
        case 6: return k == "exiled" && log.role(x, "civilization") == c && log.value(x, "driven") > 0;
        case 7: return k == "tyranny" && log.role(x, "civilization") == c;
        default: return false;
    }
}

// Whether ruler f reigns over c in `year` (its ruled row).
bool rules_in(const ArtifactTables& t, std::int64_t f, std::int64_t c, std::int64_t year) {
    constexpr auto fig_type = static_cast<std::int64_t>(EntityType::figure);
    constexpr auto civ_type = static_cast<std::int64_t>(EntityType::civilization);
    return std::any_of(t.relations.begin(), t.relations.end(), [&](const db::RelationRow& r) {
        return r.kind == "ruled" && r.a_type == fig_type && r.a_id == f && r.b_type == civ_type && r.b_id == c &&
               r.since <= year && (!r.until || *r.until >= year);
    });
}

// P5-11b 8, checks 1 to 6 in their order, after P5-11a's.
std::optional<std::string> deed_problem(const ArtifactTables& t, const Log& log) {
    const auto at = [](std::int64_t e) { return "corrupt table 'event': row " + text(e) + ": "; };
    // The events citing each event 117, ascending.
    std::vector<std::vector<std::int64_t>> cited_by(t.events.size() + 1);
    for (const db::EventCauseRow& r : t.causes) {
        if (r.cause >= 1 && static_cast<std::uint64_t>(r.cause) <= t.events.size() &&
            log.key(r.cause) == "artifact_corrupted") {
            cited_by[static_cast<std::size_t>(r.cause)].push_back(r.event);
        }
    }
    const auto year_of = [&](std::int64_t e) { return log.row(e) != nullptr ? log.row(e)->year : -1; };
    const auto corruption_of = [&](std::int64_t e, std::int64_t c, std::int64_t year) {
        std::vector<std::int64_t> out;
        for (const std::int64_t x : log.causes(e)) {
            if (log.key(x) == "artifact_corrupted" && log.role(x, "civilization") == c &&
                (year < 0 || year_of(x) == year)) {
                out.push_back(x);
            }
        }
        return out;
    };
    // 1. The deed of each event 117.
    for (const db::EventRow& e : t.events) {
        if (log.key(e.id) != "artifact_corrupted") {
            continue;
        }
        // A value the stored catalogue does not have (a world before 0.33.0)
        // reads as 0 here and below.
        // A deed outside 1 to 7 has no deed kind and so no deed event (8.1's
        // one message for the check).
        const std::int64_t d = std::max<std::int64_t>(0, log.value(e.id, "deed"));
        if (d == 0) {
            continue;
        }
        const std::int64_t c = log.role(e.id, "civilization");
        bool found = false;
        for (const std::int64_t x : cited_by[static_cast<std::size_t>(e.id)]) {
            found = found || (x > e.id && year_of(x) == e.year && is_deed_event(log, x, d, c));
        }
        if (!found) {
            return at(e.id) + "artifact_corrupted deed " + text(d) + " has no deed event";
        }
    }
    for (const db::EventRow& e : t.events) {
        const std::string_view k = log.key(e.id);
        if (k == "tyranny") {  // 2.
            const std::int64_t c = log.role(e.id, "civilization");
            std::int64_t n117 = 0;
            for (const std::int64_t x : log.causes(e.id)) {
                n117 += log.key(x) == "artifact_corrupted" ? 1 : 0;
            }
            const std::vector<std::int64_t> mine = corruption_of(e.id, c, e.year);
            bool ok = n117 == 1 && mine.size() == 1;
            if (ok) {
                const std::int64_t x = mine.front();
                const std::int64_t temper = log.value(x, "temper");
                const std::int64_t act = log.value(e.id, "act");
                const std::int64_t ruler = log.role(e.id, "ruler");
                ok = log.value(x, "deed") == 7 && log.role(x, "artifact") == log.role(e.id, "artifact") &&
                     ((temper == 1 && (act == 1 || act == 2)) || (temper == 3 && (act == 3 || act == 4))) &&
                     (ruler == 0 || rules_in(t, ruler, c, e.year));
            }
            if (!ok) {
                return at(e.id) + "tyranny does not follow its corruption";
            }
        } else if (k == "alliance_betrayed") {  // 3.
            const std::int64_t m = log.value(e.id, "motive");
            const std::int64_t c = log.role(e.id, "betrayer");
            bool ok = true;
            if (m == 4) {
                bool any = false;
                for (const std::int64_t x : corruption_of(e.id, c, e.year)) {
                    const std::int64_t d = log.value(x, "deed");
                    any = any || d == 1 || d == 3;
                }
                ok = any;
            } else {
                for (const std::int64_t x : log.causes(e.id)) {
                    if (log.key(x) != "artifact_corrupted") {
                        continue;
                    }
                    bool via_war = false;
                    for (const std::int64_t w : log.causes(e.id)) {
                        via_war = via_war || (log.key(w) == "war_declared" && log.caused_by(w, x));
                    }
                    ok = ok && via_war;
                }
            }
            if (!ok) {
                return at(e.id) + "alliance_betrayed motive " + text(m) + " and its corruption disagree";
            }
        } else if (k == "exiled") {  // 4.
            const std::int64_t v = std::max<std::int64_t>(0, log.value(e.id, "driven"));
            const std::int64_t f = log.role(e.id, "figure");
            const std::int64_t c = log.role(e.id, "civilization");
            bool ok = v == 0 || v == 3 || v == 4;
            if (ok && v != 0) {
                const bool role_ok = dense_has(t.figures, f) && t.figures[static_cast<std::size_t>(f - 1)].role == v;
                bool deed6 = false;
                for (const std::int64_t x : corruption_of(e.id, c, -1)) {
                    deed6 = deed6 || log.value(x, "deed") == 6;
                }
                ok = role_ok && deed6;
            } else if (ok) {
                bool dispute = false;
                for (const std::int64_t x : log.causes(e.id)) {
                    dispute = dispute || log.key(x) == "succession_disputed";
                }
                ok = dispute;
            }
            if (!ok) {
                return at(e.id) + "exiled driven " + text(v) + " and its causes disagree";
            }
        } else if (k == "people_expelled") {  // 5.
            const std::int64_t v = std::max<std::int64_t>(0, log.value(e.id, "turned"));
            const std::int64_t c = log.role(e.id, "civilization");
            bool ok = v == 0 || v == 1;
            if (ok && v == 1) {
                bool deed4 = false;
                for (const std::int64_t x : corruption_of(e.id, c, -1)) {
                    deed4 = deed4 || log.value(x, "deed") == 4;
                }
                ok = deed4;
            }
            if (!ok) {
                return at(e.id) + "people_expelled turned and its causes disagree";
            }
        } else if (k == "figure_died" && log.value(e.id, "how") != 2) {  // 6., as FA-01 15.2 V13 replaces it
            for (const std::int64_t x : log.causes(e.id)) {
                const std::string_view xk = log.key(x);
                if (xk == "artifact_corrupted" || xk == "artifact_cast_out" || xk == "vassal_submitted" ||
                    xk == "vassal_rebelled" || xk == "vassal_freed" || xk == "vassal_absorbed" ||
                    xk == "order_founded") {  // FA-04 lead ruling L-O7: an order's founding is such a deed
                    return at(e.id) + "figure_died cites a deed of its life";
                }
            }
        }
    }
    return std::nullopt;
}

std::optional<std::string> corrupted_problem(const ArtifactTables& t, const Log& log) {
    for (const db::EventRow& e : t.events) {
        if (log.key(e.id) != "artifact_corrupted") {
            continue;
        }
        if (std::optional<std::string> why = one_corrupted_problem(t, log, e)) {
            return why;
        }
    }
    std::set<std::int64_t> named;  // r3: figures named by an earlier 118
    for (const db::EventRow& e : t.events) {
        if (log.key(e.id) != "bearer_corrupted") {
            continue;
        }
        if (std::optional<std::string> why = one_bearer_problem(t, log, e, named)) {
            return why;
        }
    }
    for (const db::EventRow& e : t.events) {
        if (log.key(e.id) != "artifact_cast_out") {
            continue;
        }
        if (std::optional<std::string> why = one_cast_out_problem(t, log, e)) {
            return why;
        }
    }
    return deed_problem(t, log);
}

std::optional<std::string> event_problem(const ArtifactTables& t, const Log& log) {
    for (const db::FigureRow& f : t.figures) {
        if (f.role == 8 && !(log.key(f.start_event) == "artifact_made" && log.role(f.start_event, "maker") == f.id)) {
            return "corrupt table 'figure': row " + text(f.id) + ": start_event " + text(f.start_event) +
                   " is not an artifact_made naming it as maker";
        }
    }
    for (const db::EventValueRow& v : t.values) {
        const KindDef* k = log.kind(v.event);
        if (k == nullptr || k->id < 111 || k->id > 116 || v.seq < 1 ||
            v.seq > static_cast<std::int64_t>(k->values.size())) {
            continue;
        }
        const std::string& name = k->values[static_cast<std::size_t>(v.seq - 1)];
        std::int64_t lo = 0;
        std::int64_t hi = 0;
        if (name == "maker_kind") {
            lo = 1;
            hi = 4;
        } else if (name == "deep") {
            hi = 1;
        } else if (name == "gift") {  // P5-11a 6.3
            lo = 1;
            hi = 3;
        } else if (name == "how") {
            lo = 1;
            hi = k->key == "artifact_taken" ? 4 : k->key == "artifact_hoarded" ? 3 : 2;
        } else {
            continue;
        }
        if (v.value < lo || v.value > hi) {
            return "corrupt table 'event_value': row (" + text(v.event) + ", " + text(v.seq) + "): " + name + " " +
                   text(v.value) + " outside " + text(lo) + " to " + text(hi);
        }
    }
    for (const db::EventRow& e : t.events) {
        if (log.key(e.id) != "artifact_made") {
            continue;
        }
        const std::int64_t mk = log.value(e.id, "maker_kind");
        const bool ok = (log.count(e.id, "maker") == 1) == (mk >= 1 && mk <= 3) &&
                        (log.count(e.id, "god") == 1) == (mk == 4) && (log.count(e.id, "maker_realm") == 1) == (mk == 2);
        if (!ok) {
            return "corrupt table 'event': row " + text(e.id) + ": artifact_made roles and maker_kind disagree";
        }
    }
    // P5-11a 6.3: gift 1 (maker_kind 1 to 3), 2 (a god not of camp 2), 3 (an evil god).
    for (const db::EventRow& e : t.events) {
        if (log.key(e.id) != "artifact_made") {
            continue;
        }
        const std::int64_t mk = log.value(e.id, "maker_kind");
        const std::int64_t g = log.role(e.id, "god");
        const auto god = std::find_if(t.gods.begin(), t.gods.end(), [g](const db::GodRow& x) { return x.id == g; });
        const bool evil = god != t.gods.end() && god->camp == 2;
        const std::int64_t want = mk == 4 ? (evil ? 3 : 2) : 1;
        if (log.value(e.id, "gift") != want) {
            return "corrupt table 'event': row " + text(e.id) + ": artifact_made gift " +
                   text(log.value(e.id, "gift")) + " does not match maker_kind and the god's camp";
        }
    }
    for (const db::EventParticipantRow& p : t.participants) {
        if (p.entity_type != static_cast<std::int64_t>(EntityType::artifact)) {
            continue;
        }
        if (!dense_has(t.artifacts, p.entity_id) ||
            t.artifacts[static_cast<std::size_t>(p.entity_id - 1)].made_event > p.event) {
            return "corrupt table 'event_participant': row (" + text(p.event) + ", " + text(p.seq) + "): artifact " +
                   text(p.entity_id) + " does not exist";
        }
    }
    return corrupted_problem(t, log);
}

}  // namespace

std::optional<std::string> artifact_tables_problem(const ArtifactTables& t) {
    if (t.catalogue == nullptr) {
        return std::nullopt;
    }
    const Log log(t);
    if (std::optional<std::string> why = kind_rows_problem(t)) {
        return why;
    }
    if (std::optional<std::string> why = artifact_rows_problem(t, log)) {
        return why;
    }
    if (std::optional<std::string> why = holding_rows_problem(t, log)) {
        return why;
    }
    return event_problem(t, log);
}

}  // namespace worldgen::history
