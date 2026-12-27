// Stage matter, P6-09e 12.5 (docs/specs/p6-09e-matter-sides.md): the
// settlements where a matter and its sides are heard of. No draw; every
// "nearest, then the smaller id" is a strict comparison over an ascending
// scan of the settlements.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "derive/matter_internal.hpp"

namespace worldgen::derive::matter_detail {

namespace {

// 12.5: the smallest seq of a place of form 2 with that settlement, else of
// form 1 whose site's settlement is it; 0 none.
int place_holding(const Composed& m, Id settlement) {
    for (std::size_t i = 0; i < m.places.size(); ++i) {
        if (m.places[i].loc.form == MATTER_FORM_SETTLEMENT && m.places[i].loc.settlement == settlement) {
            return static_cast<int>(i) + 1;
        }
    }
    for (std::size_t i = 0; i < m.places.size(); ++i) {
        if (m.places[i].loc.form == MATTER_FORM_SITE && m.places[i].loc.settlement == settlement) {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

// The side's realm c of 12.5; 0 none (a cult).
Id realm_of_side(const MatterFacts& mf, const SideOut& s) {
    const HookFacts& f = mf.f;
    if (s.open_type == T_CIV) {
        return s.open_ref;
    }
    if (s.open_type == T_FACTION && mf.is_order(s.open_ref)) {
        const db::FactionRow* o = by_id(f.in.factions, s.open_ref);
        const Id served = mf.serves(s.open_ref);
        if (served != 0 && f.live(served)) {
            return served;
        }
        return o != nullptr && f.live(o->civ) ? o->civ : 0;
    }
    if (s.open_type == T_FIGURE) {
        const db::FigureRow* g = by_id(f.in.figures, s.open_ref);
        return g != nullptr && f.live(g->civ) ? g->civ : 0;
    }
    return 0;
}

}  // namespace

void compose_rumours(const MatterFacts& mf, const MatterTuning& t, Composed& m) {
    const HookFacts& f = mf.f;
    const Loc& heart = m.cand.heart;
    m.rumours.clear();
    std::set<std::pair<int, Id>> stored;  // (side, settlement)
    const auto add = [&](int side, int source, Id settlement, const Ref& point) {
        if (settlement == 0 || !f.stands(settlement) || !stored.insert({side, settlement}).second) {
            return false;
        }
        RumourOut r;
        r.side = side;
        r.source = source;
        r.settlement = settlement;
        r.point_type = point.first;
        r.point_ref = point.second;
        r.place = place_holding(m, settlement);
        m.rumours.push_back(r);
        return true;
    };
    // The approach town: the settlement of the matter's approach place.
    Id approach = 0;
    for (const PlaceOut& p : m.places) {
        if (p.role == MATTER_PLACE_APPROACH && p.loc.settlement != 0) {
            approach = p.loc.settlement;
            break;
        }
    }
    add(0, MATTER_RUMOUR_APPROACH, approach, MatterFacts::heart_entity(heart));
    for (std::size_t i = 0; i < m.sides.size(); ++i) {
        const SideOut& s = m.sides[i];
        const int side = static_cast<int>(i) + 1;
        if (s.open_type == 0 || t.rumours_per_side <= 0) {
            continue;
        }
        const Ref opener{s.open_type, s.open_ref};
        std::int64_t rows = 0;
        // Source 1: the seat.
        if (s.place != 0) {
            const Loc& court = m.places[static_cast<std::size_t>(s.place - 1)].loc;
            Id town = court.settlement != 0 && f.stands(court.settlement) ? court.settlement : 0;
            if (town == 0) {
                town = f.nearest_town(hooks_detail::Place{0, 0, court.region, court.x, court.y}, 0);
            }
            rows += add(side, MATTER_RUMOUR_SEAT, town, opener) ? 1 : 0;
        }
        // Source 2: the border: the side's standing town nearest the heart.
        if (rows < t.rumours_per_side) {
            const db::SettlementRow* best = nullptr;
            std::int64_t nearest = 0;
            const auto offer = [&](const db::SettlementRow& u) {
                if (u.ruined_year) {
                    return;
                }
                const std::int64_t d = HookFacts::d2(u.x, u.y, heart.x, heart.y);
                if (best == nullptr || d < nearest) {  // ascending id: a tie keeps the smaller
                    best = &u;
                    nearest = d;
                }
            };
            if (s.open_type == T_FACTION && mf.is_cult(s.open_ref)) {
                for (const Id u : mf.hidden_towns(s.open_ref, true)) {
                    if (const db::SettlementRow* row = by_id(f.in.settlements, u)) {
                        offer(*row);
                    }
                }
            } else if (const Id c = realm_of_side(mf, s); c != 0) {
                for (const db::SettlementRow& u : f.in.settlements) {
                    if (u.owner_civ == c) {
                        offer(u);
                    }
                }
            }
            // Reading T-17 (lead ruling L-E11): a border town equal to the seat is not stored twice.
            if (best != nullptr) {
                rows += add(side, MATTER_RUMOUR_BORDER, best->id, {s.want_type, s.want_ref}) ? 1 : 0;
            }
        }
        // Source 3: the approach town, only when the two gave no row.
        if (rows == 0) {
            add(side, MATTER_RUMOUR_APPROACH, approach, opener);
        }
    }
}

}  // namespace worldgen::derive::matter_detail
