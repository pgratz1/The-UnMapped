// P6-06 5: the fate of a place (plunder_target, place_fate).

#include "worldgen/derive/places.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace worldgen::derive {

namespace {

template <class Row>
const Row* row_by_id(std::span<const Row> rows, std::int64_t id) {
    const auto it = std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t k) { return r.id < k; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

std::int64_t sacked_kind() {
    static const std::int64_t id = [] {
        const history::KindDef* d = history::compiled_event_catalogue().find("sacked");
        if (d == nullptr) {
            fatal("places: the event catalogue has no kind sacked");
        }
        return d->id;
    }();
    return id;
}

template <class Row, class Key>
bool in_order(std::span<const Row> rows, const Key& key) {
    for (std::size_t i = 1; i < rows.size(); ++i) {
        if (!(key(rows[i - 1]) < key(rows[i]))) {
            return false;
        }
    }
    return true;
}

}  // namespace

void check_place_world(const PlaceWorld& w) {
    const auto by_id = [](const auto& r) { return r.id; };
    const char* bad = nullptr;
    if (!in_order(w.settlements, by_id)) {
        bad = "settlement";
    } else if (!in_order(w.civilizations, by_id)) {
        bad = "civilization";
    } else if (!in_order(w.events, by_id)) {
        bad = "event";
    } else if (!in_order(w.event_participants,
                         [](const db::EventParticipantRow& p) { return std::make_pair(p.event, p.seq); })) {
        bad = "event_participant";
    } else if (!in_order(w.sites, by_id)) {
        bad = "site";
    } else if (!in_order(w.derived_sites, by_id)) {
        bad = "derived_site";
    }
    if (bad != nullptr) {
        throw FatalError(std::string("places: ") + bad + " rows are not in key order");
    }
}

std::int64_t first_in_role(std::span<const db::EventParticipantRow> participants, const db::EventRow& e,
                           std::string_view role) {
    const history::KindDef* k = history::compiled_event_catalogue().find_id(e.kind);
    const history::RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
    if (r == nullptr) {
        return 0;
    }
    const auto lo = std::lower_bound(participants.begin(), participants.end(), e.id,
                                     [](const db::EventParticipantRow& p, std::int64_t id) { return p.event < id; });
    for (auto it = lo; it != participants.end() && it->event == e.id; ++it) {  // ascending seq
        if (it->role == r->seq) {
            return it->entity_id;
        }
    }
    return 0;
}

bool settlement_stands(const PlaceWorld& w, std::int64_t settlement) {
    const db::SettlementRow* u = row_by_id(w.settlements, settlement);
    return u != nullptr && !u->ruined_year;
}

bool site_open_at_end(const PlaceWorld& w, std::int64_t site) {
    if (const db::SiteRow* s = row_by_id(w.sites, site)) {
        return !s->ended_year;
    }
    return row_by_id(w.derived_sites, site) != nullptr;  // derived sites never end (P6-04 S-R12)
}

std::int64_t site_settlement(const PlaceWorld& w, std::int64_t site) {
    if (const db::SiteRow* s = row_by_id(w.sites, site)) {
        return s->settlement;
    }
    if (const db::DerivedSiteRow* d = row_by_id(w.derived_sites, site)) {
        return d->settlement;
    }
    throw FatalError("places: site s" + db::format_i64(site) + " does not exist");
}

Plunder plunder_target(const PlaceWorld& w, std::int64_t settlement) {
    Plunder out;
    const db::SettlementRow* u = row_by_id(w.settlements, settlement);
    if (u == nullptr || !u->ruined_year || u->ruin_event == 0) {
        return out;
    }
    const db::EventRow* sack = row_by_id(w.events, u->ruin_event);
    if (sack == nullptr || sack->kind != sacked_kind()) {
        return out;  // ruined by another kind of event
    }
    out.sack = sack->id;
    out.sacker = first_in_role(w.event_participants, *sack, "attacker");
    const db::CivilizationRow* s = row_by_id(w.civilizations, out.sacker);
    const std::int64_t c = s != nullptr ? s->capital : 0;
    if (s != nullptr && !s->ended_year && c != 0 && c != u->id && settlement_stands(w, c)) {
        out.kind = PlunderKind::capital;
        out.capital = c;
    } else {
        out.kind = PlunderKind::lost;
    }
    return out;
}

PlaceFate place_fate(const PlaceWorld& w, std::int64_t site, std::int64_t event, const FateOptions& o) {
    const std::int64_t u = site_settlement(w, site);
    if (o.plunder && u != 0) {
        const Plunder p = plunder_target(w, u);
        if (p.kind == PlunderKind::capital) {  // F1
            return PlaceFate{1, false, FATE_PLUNDERED, 0, p.capital, site, p.sack};
        }
        if (p.kind == PlunderKind::lost) {  // F2
            return PlaceFate{2, true, 0, 0, 0, 0, 0};
        }
    }
    if (site_open_at_end(w, site) && (u == 0 || settlement_stands(w, u)) && !o.keeper_ended) {  // F3
        return PlaceFate{3, false, FATE_KEPT, site, u, 0, event};
    }
    return PlaceFate{4, false, FATE_LEFT, site, u, 0, event};  // F4
}

std::int64_t ruin_site_of(const PlaceWorld& w, std::int64_t settlement) {
    for (const db::DerivedSiteRow& d : w.derived_sites) {  // ascending id: the first is the smallest
        if (d.kind == 15 && d.settlement == settlement) {
            return d.id;
        }
    }
    return 0;
}

PlaceFate settlement_fate(const PlaceWorld& w, std::int64_t settlement, std::int64_t event, const FateOptions& o) {
    const db::SettlementRow* u = row_by_id(w.settlements, settlement);
    if (u == nullptr) {
        throw FatalError("places: settlement u" + db::format_i64(settlement) + " does not exist");
    }
    const auto left = [&w, u, event](int rule, bool lost) {
        return PlaceFate{rule, lost, FATE_LEFT, ruin_site_of(w, u->id), u->id, 0,
                         u->ruin_event != 0 ? u->ruin_event : event};
    };
    if (o.plunder) {
        const Plunder p = plunder_target(w, u->id);
        if (p.kind == PlunderKind::capital) {  // S1
            return PlaceFate{1, false, FATE_PLUNDERED, 0, p.capital, ruin_site_of(w, u->id), p.sack};
        }
        if (p.kind == PlunderKind::lost) {  // S2
            return left(2, true);
        }
    }
    if (settlement_stands(w, u->id)) {  // S3
        return PlaceFate{3, false, FATE_KEPT, 0, u->id, 0, event};
    }
    return left(4, false);  // S4
}

}  // namespace worldgen::derive
