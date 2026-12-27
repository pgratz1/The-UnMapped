// Stage matter, P6-09e 12.4 (docs/specs/p6-09e-matter-sides.md): the links
// between the stored matters, one row per shared thing of each pair a < b.
// The rows are gathered in an ordered set and leave it ascending
// (a, b, tie, type, ref).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <set>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/matter_internal.hpp"

namespace worldgen::derive::matter_detail {

namespace {

struct Shared {
    std::set<Ref> entities;   // the actors and the subject
    std::set<Ref> places;     // (9, site) or (4, settlement)
    std::set<Id> own;         // artifacts: the subject or a key
    std::set<Id> touched;     // artifacts: the subject, a key or the toward of an actor
    std::set<Id> hooks;
    std::vector<Ref> leads;   // side order
};

Shared shared_of(const Composed& m) {
    Shared s;
    s.entities.insert({m.cand.subject_type, m.cand.subject});
    if (m.cand.subject_type == T_ARTIFACT) {
        s.own.insert(m.cand.subject);
    }
    for (const ActorOut& a : m.actors) {
        s.entities.insert({a.type, a.id});
        if (a.toward_type == T_ARTIFACT && a.toward != 0) {
            s.touched.insert(a.toward);
        }
    }
    for (const PlaceOut& p : m.places) {
        if (p.loc.site != 0) {
            s.places.insert({T_SITE, p.loc.site});
        } else if (p.loc.settlement != 0) {
            s.places.insert({T_SETTLEMENT, p.loc.settlement});
        }
    }
    for (const KeyOut& k : m.keys) {
        if (k.type == T_ARTIFACT) {
            s.own.insert(k.ref);
        }
    }
    s.touched.insert(s.own.begin(), s.own.end());
    for (const auto& [hook, tie] : m.hooks) {
        s.hooks.insert(hook);
    }
    for (const SideOut& side : m.sides) {
        s.leads.emplace_back(side.lead_type, side.lead);
    }
    return s;
}

}  // namespace

std::vector<db::MatterLinkRow> matter_links(const MatterFacts& mf, std::span<const Composed* const> matters) {
    std::vector<Shared> shared;
    shared.reserve(matters.size());
    for (const Composed* m : matters) {
        shared.push_back(shared_of(*m));
    }
    std::set<std::tuple<Id, Id, Id, Id, Id>> rows;
    for (std::size_t i = 0; i < matters.size(); ++i) {
        for (std::size_t j = i + 1; j < matters.size(); ++j) {
            const Shared& a = shared[i];
            const Shared& b = shared[j];
            const Id ia = static_cast<Id>(i) + 1, ib = static_cast<Id>(j) + 1;
            for (const Ref& e : a.entities) {
                if (e.second != 0 && b.entities.count(e) != 0) {
                    rows.insert({ia, ib, MATTER_LINK_ENTITY, e.first, e.second});
                }
            }
            for (const Ref& p : a.places) {
                if (b.places.count(p) != 0) {
                    rows.insert({ia, ib, MATTER_LINK_PLACE, p.first, p.second});
                }
            }
            const auto artifacts = [&](const Shared& one, const Shared& other) {
                for (const Id art : one.own) {
                    const Ref r{T_ARTIFACT, art};
                    if (other.touched.count(art) != 0 && !(a.entities.count(r) != 0 && b.entities.count(r) != 0)) {
                        rows.insert({ia, ib, MATTER_LINK_ARTIFACT, T_ARTIFACT, art});
                    }
                }
            };
            artifacts(a, b);
            artifacts(b, a);
            for (const Id h : a.hooks) {
                if (b.hooks.count(h) != 0) {
                    rows.insert({ia, ib, MATTER_LINK_HOOK, 0, h});
                }
            }
            // Tie 5: the tests 1 to 5 of 8 with X the union of both event sets.
            std::vector<Id> x;
            std::set_union(matters[i]->cand.x.begin(), matters[i]->cand.x.end(), matters[j]->cand.x.begin(),
                           matters[j]->cand.x.end(), std::back_inserter(x));
            const auto stances = [&](const Shared& one, const Shared& other) {
                for (const Ref& p : one.leads) {
                    for (const Ref& q : other.leads) {
                        if (stance_between(mf, p, q, x, 5) != 0) {
                            rows.insert({ia, ib, MATTER_LINK_STANCE, p.first, p.second});
                        }
                    }
                }
            };
            stances(a, b);
            stances(b, a);
        }
    }
    std::vector<db::MatterLinkRow> out;
    out.reserve(rows.size());
    for (const auto& [ia, ib, tie, type, ref] : rows) {
        out.push_back(db::MatterLinkRow{ia, ib, tie, type, ref});
    }
    return out;
}

}  // namespace worldgen::derive::matter_detail
