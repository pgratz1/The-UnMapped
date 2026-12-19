// P6-07 4: the placed chronicles, a realm's annals at its last capital
// (settlement_fate, places.hpp) and an order's roll of battles at its last
// seat (place_fate), rows ascending (kind, subject).

#include <cstddef>
#include <cstdint>
#include <vector>

#include "derive/hooks_internal.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/places.hpp"

namespace worldgen::derive {

namespace hooks_detail {

namespace {

// 4.1 annals of c, or nothing.
void annals_of(const HookFacts& f, const HooksTuning& t, const PlaceWorld& w, const db::CivilizationRow& c,
               ChroniclesResult& r) {
    if (c.capital == 0) {
        return;
    }
    const std::int64_t from = c.founded_year;
    const std::int64_t to = c.ended_year ? *c.ended_year : f.in.end_year;
    if (to - from < t.annals_min_years) {
        return;
    }
    std::int64_t events = 0;
    for (const std::int64_t id : f.of_entity(T_CIV, c.id)) {
        const db::EventRow* e = f.event(id);
        events += e != nullptr && e->year >= from && e->year <= to ? 1 : 0;
    }
    // L-H7: annals are never plundered (plunder 0 whatever the tuning), so
    // only S3 (kept) and S4 (left at the ruin) apply and none counts as survived.
    const PlaceFate fate = settlement_fate(w, c.capital, c.founding_event, FateOptions{false, false});
    r.rows.push_back(db::ChronicleRow{0, CHRONICLE_ANNALS, T_CIV, c.id, from, to, events, fate.state, fate.site,
                                      fate.settlement, fate.from_site, fate.event});
}

// 4.1 the roll of battles of o, or nothing.
void roll_of_order(const HookFacts& f, const HooksTuning& t, const PlaceWorld& w, const db::FactionRow& o,
                   ChroniclesResult& r) {
    const std::int64_t k137 = HookFacts::kind("order_fought");
    std::int64_t battles = 0;
    for (const std::int64_t id : f.of_entity(T_FACTION, o.id)) {
        const db::EventRow* e = f.event(id);
        battles += e != nullptr && e->kind == k137 && f.names(*e, "order", o.id) ? 1 : 0;
    }
    if (battles < t.roll_min_battles) {
        return;
    }
    const std::int64_t l = f.last_seat(o.id);
    if (l == 0) {
        ++r.no_place;
        return;
    }
    const std::int64_t from = o.founded_year;
    const std::int64_t to = o.ended_year ? *o.ended_year : f.in.end_year;
    db::ChronicleRow row{0, CHRONICLE_ROLL, T_FACTION, o.id, from, to, battles, 0, 0, 0, 0, 0};
    const db::SiteRow* ls = by_id(f.in.sites, l);
    const bool ended = o.ended_year.has_value();
    if (!ended && f.site_open(l)) {  // R1
        row.state = CHRONICLE_KEPT;
        row.site = l;
        row.settlement = site_settlement(w, l);
        row.event = ls != nullptr ? ls->origin_event : 0;
        r.rows.push_back(row);
        return;
    }
    if (o.status == 4) {  // R2
        std::int64_t host = 0;
        for (const db::RelationRow* sv : f.relations("serves")) {
            if (!sv->until && sv->a_type == T_FACTION && sv->a_id == o.id) {
                host = sv->b_type == T_CIV ? sv->b_id : 0;
                break;
            }
        }
        std::int64_t bereft = 0;
        const std::vector<std::int64_t>& evs = f.of_entity(T_FACTION, o.id);
        const std::int64_t k139 = HookFacts::kind("order_bereft");
        for (auto it = evs.rbegin(); it != evs.rend() && bereft == 0; ++it) {
            const db::EventRow* e = f.event(*it);
            if (e != nullptr && e->kind == k139 && f.names(*e, "order", o.id) && f.value(*e, "outcome") == 1) {
                bereft = e->id;
            }
        }
        if (f.live(host) && f.cap(host) != 0 && bereft != 0) {
            row.state = CHRONICLE_CARRIED;
            row.site = 0;
            row.settlement = f.cap(host);
            row.from_site = l;
            row.event = bereft;
            r.rows.push_back(row);
            return;
        }
    }
    // R3
    std::int64_t e = ls != nullptr ? ls->ending_event : 0;
    if (e == 0) e = o.ending_event;
    if (e == 0 && ls != nullptr) e = ls->origin_event;
    const PlaceFate fate = place_fate(w, l, e, FateOptions{t.plunder == 1, ended});
    if (fate.lost) {
        ++r.survived;
        row.state = CHRONICLE_LEFT;
        row.site = l;
        row.settlement = site_settlement(w, l);
        row.event = e;
    } else {
        row.state = fate.state;
        row.site = fate.site;
        row.settlement = fate.settlement;
        row.from_site = fate.from_site;
        row.event = fate.event;
    }
    r.rows.push_back(row);
}

}  // namespace

ChroniclesResult chronicles_of(const HookFacts& f, const HooksTuning& t) {
    const PlaceWorld w = f.place_world();
    ChroniclesResult r;
    if (t.annals == 1) {
        for (const db::CivilizationRow& c : f.in.civilizations) {  // ascending subject
            annals_of(f, t, w, c, r);
        }
    }
    if (t.rolls == 1) {
        for (const db::FactionRow& o : f.in.factions) {  // ascending subject
            if (o.kind == 3) {
                roll_of_order(f, t, w, o, r);
            }
        }
    }
    for (std::size_t i = 0; i < r.rows.size(); ++i) {  // 4.3: kind 1 rows, then kind 2, each ascending subject
        r.rows[i].id = static_cast<std::int64_t>(i) + 1;
    }
    return r;
}

}  // namespace hooks_detail

ChroniclesResult derive_chronicles(const HooksInput& input, const HooksTuning& t) {
    const hooks_detail::HookFacts facts(input);
    return hooks_detail::chronicles_of(facts, t);
}

}  // namespace worldgen::derive
