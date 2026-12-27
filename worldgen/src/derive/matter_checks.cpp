// Stage P6-09b matter, 15, amended by P6-09e 16 (twelve tables; GM9 the
// sides and GM10 the rumours and the dark side, run after GM4 and before
// GM5): the reader checks GM0 and GM2 to GM10 over the
// stored rows. Each check runs over all rows in key order before the next, so
// the first error is of the first failing check and names its first misfit
// row. GM5 to GM8 recompute the stage's result (derive_matters' one
// implementation) from the stored tables, with the tuning from meta and the
// kind data from matter_kind.

#include <algorithm>
#include <array>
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

#include "derive/matter_internal.hpp"

namespace worldgen::derive {

namespace {

using matter_detail::by_id;
using matter_detail::Id;
using matter_detail::MatterFacts;
using matter_detail::num;

std::string out_of_place(std::string_view table, Id matter) {
    return std::string(table) + ": m" + num(matter) + " is out of place";
}

std::string missing(std::string_view table, Id matter, std::string_view column) {
    return std::string(table) + ": m" + num(matter) + " names a missing " + std::string(column);
}

bool in_range(Id v, Id lo, Id hi) {
    return v >= lo && v <= hi;
}

// GM2: the kind rows against the catalogue; the data of the rows on success.
std::optional<std::string> check_kinds(std::span<const db::MatterKindRow> rows, std::vector<MatterKindData>& data) {
    const std::span<const MatterKind> kinds = matter_kinds();
    for (std::size_t i = 0; i < kinds.size() || i < rows.size(); ++i) {
        const Id id = i < rows.size() ? rows[i].id : static_cast<Id>(i) + 1;
        const std::string bad = "matter_kind: k" + num(id) + " does not match the catalogue";
        if (i >= rows.size() || i >= kinds.size()) {
            return bad;
        }
        const db::MatterKindRow& r = rows[i];
        const MatterKind& k = kinds[i];
        if (r.id != k.number || r.key != k.key || r.floor_only != (k.floor_only ? 1 : 0) ||
            !matter_label_valid(r.label) || !in_range(r.base, 0, 5000) || !in_range(r.enabled, 0, 1)) {
            return bad;
        }
        std::vector<std::string> forms = matter_forms_split(r.forms);
        if (forms.empty() || forms.size() > 8) {
            return bad;
        }
        for (const std::string& f : forms) {
            if (matter_form_problem(f)) {
                return bad;
            }
        }
        data.push_back(MatterKindData{r.label, r.base, r.enabled, std::move(forms)});
    }
    return std::nullopt;
}

// The child rows of a table are in key order with seq 1, 2, ... per matter,
// each of a matter that exists.
template <class Row>
std::optional<std::string> check_seq(std::span<const Row> rows, std::string_view table, Id matters) {
    Id last_matter = 0, last_seq = 0;
    for (const Row& r : rows) {
        const bool next = r.matter == last_matter ? r.seq == last_seq + 1 : (r.matter > last_matter && r.seq == 1);
        if (!in_range(r.matter, 1, matters) || !next) {
            return out_of_place(table, r.matter);
        }
        last_matter = r.matter;
        last_seq = r.seq;
    }
    return std::nullopt;
}

// GM3: ids, codes, order and the shape of each matter.
std::optional<std::string> check_shape(const MatterTables& tb) {
    const auto matters = static_cast<Id>(tb.matters.size());
    constexpr std::array<Id, 7> SUBJECTS = {1, 3, 7, 8, 10, 20, 24};
    constexpr std::array<Id, 6> ACTORS = {1, 2, 3, 6, 7, 8};
    constexpr std::array<Id, 4> KEYS = {10, 12, 21, 23};
    for (std::size_t i = 0; i < tb.matters.size(); ++i) {
        const db::MatterRow& m = tb.matters[i];
        if (m.id != static_cast<Id>(i) + 1 || !in_range(m.kind, 1, MATTER_KIND_COUNT) || !in_range(m.state, 1, 3) ||
            !in_range(m.floor, 0, m.id == 1 ? 4 : 0) ||
            std::find(SUBJECTS.begin(), SUBJECTS.end(), m.subject_type) == SUBJECTS.end()) {
            return out_of_place("matter", m.id);
        }
    }
    if (auto bad = check_seq(tb.places, "matter_place", matters)) return bad;
    for (const db::MatterPlaceRow& p : tb.places) {
        if (!in_range(p.role, 1, MATTER_PLACE_COUNT) || !in_range(p.form, 1, 4) || (p.seq == 1) != (p.role == MATTER_PLACE_HEART)) {
            return out_of_place("matter_place", p.matter);
        }
    }
    if (auto bad = check_seq(tb.actors, "matter_actor", matters)) return bad;
    for (const db::MatterActorRow& a : tb.actors) {
        if (!in_range(a.role, 1, MATTER_ROLE_COUNT) || std::find(ACTORS.begin(), ACTORS.end(), a.type) == ACTORS.end() ||
            a.side < 0 || !in_range(a.stance, 0, 10) || !in_range(a.want, 0, 12) || a.ending < 0) {
            return out_of_place("matter_actor", a.matter);
        }
    }
    std::pair<Id, Id> last{0, 0};
    for (const db::MatterEventRow& e : tb.events) {
        const std::pair<Id, Id> key{e.matter, e.event};
        if (!in_range(e.matter, 1, matters) || !(last < key) || !in_range(e.role, 1, 4)) {
            return out_of_place("matter_event", e.matter);
        }
        last = key;
    }
    if (auto bad = check_seq(tb.keys, "matter_key", matters)) return bad;
    for (const db::MatterKeyRow& k : tb.keys) {
        if (k.matter != 1 || !in_range(k.cls, 1, 3) || std::find(KEYS.begin(), KEYS.end(), k.type) == KEYS.end() ||
            !in_range(k.reason, 1, 8)) {
            return out_of_place("matter_key", k.matter);
        }
    }
    Id last_structure = 0;
    for (const db::MatterDungeonRow& d : tb.dungeons) {
        const bool free = d.matter == 0 && d.tie == 0;
        const bool tied = in_range(d.matter, 1, matters) && in_range(d.tie, 1, d.matter == 1 ? 5 : 1);
        if (d.structure <= last_structure || (!free && !tied)) {
            return out_of_place("matter_dungeon", d.matter);
        }
        last_structure = d.structure;
    }
    last = {0, 0};
    for (const db::MatterHookRow& h : tb.hooks) {
        const std::pair<Id, Id> key{h.matter, h.hook};
        if (!in_range(h.matter, 1, matters) || !(last < key) || !in_range(h.tie, 1, 3)) {
            return out_of_place("matter_hook", h.matter);
        }
        last = key;
    }
    // P6-09e 15.2: the four new tables.
    if (auto bad = check_seq(tb.sides, "matter_side", matters)) return bad;
    for (const db::MatterSideRow& d : tb.sides) {
        // Lead ruling L-E17: the code in range only; a want 12 off the dark side is GM10's.
        const bool want = in_range(d.want, 1, 10) || d.want == MATTER_WANT_UNLEASH;
        const bool open = d.open_type == 0 || d.open_type == matter_detail::T_CIV ||
                          d.open_type == matter_detail::T_FIGURE || d.open_type == matter_detail::T_FACTION;
        if (!in_range(d.rule, 1, 11) || !want || !open || !in_range(d.service, 0, 7) || d.lead < 1 || d.ending < 1 ||
            d.voice < 0 || d.place < 0 || d.service_hook < 0) {
            return out_of_place("matter_side", d.matter);
        }
    }
    if (auto bad = check_seq(tb.endings, "matter_ending", matters)) return bad;
    for (const db::MatterEndingRow& e : tb.endings) {
        if (!in_range(e.outcome, 1, 12) || !in_range(e.seal, 0, 2) || e.side < 0 ||
            (e.outcome == MATTER_WANT_UNLEASH && (e.side == 0 || e.seal != MATTER_SEAL_LOOSED))) {
            return out_of_place("matter_ending", e.matter);
        }
    }
    std::tuple<Id, Id, Id, Id, Id> last_link{0, 0, 0, 0, 0};
    for (const db::MatterLinkRow& l : tb.links) {
        const std::tuple<Id, Id, Id, Id, Id> key{l.a, l.b, l.tie, l.type, l.ref};
        if (!(last_link < key) || !in_range(l.tie, 1, MATTER_LINK_COUNT) ||
            (l.type == 0) != (l.tie == MATTER_LINK_HOOK)) {
            return out_of_place("matter_link", l.a);
        }
        last_link = key;
    }
    if (auto bad = check_seq(tb.rumours, "matter_rumour", matters)) return bad;
    constexpr std::array<Id, 9> POINTS = {1, 3, 4, 5, 6, 7, 8, 9, 10};
    for (const db::MatterRumourRow& r : tb.rumours) {
        if (r.side < 0 || !in_range(r.source, 1, MATTER_RUMOUR_COUNT) || r.place < 0 ||
            std::find(POINTS.begin(), POINTS.end(), r.point_type) == POINTS.end()) {
            return out_of_place("matter_rumour", r.matter);
        }
    }
    // Every matter has its heart and at least one event.
    for (const db::MatterRow& m : tb.matters) {
        const bool heart = std::any_of(tb.places.begin(), tb.places.end(),
                                       [&m](const db::MatterPlaceRow& p) { return p.matter == m.id && p.seq == 1; });
        const bool event = std::any_of(tb.events.begin(), tb.events.end(),
                                       [&m](const db::MatterEventRow& e) { return e.matter == m.id; });
        if (!heart) return out_of_place("matter_place", m.id);
        if (!event) return out_of_place("matter_event", m.id);
    }
    return std::nullopt;
}

// GM4: every reference resolves; a place's cell is its entity's.
// every_great: every great structure must have its row (not with tuning
// `enabled` 0, when the stage writes matter_kind only, 13.2).
std::optional<std::string> check_refs(const MatterTables& tb, const MatterFacts& mf, bool every_great) {
    const HooksInput& w = mf.in.world;
    const auto event = [&mf](Id e) { return mf.f.event(e) != nullptr; };
    for (const db::MatterRow& m : tb.matters) {
        bool subject = false;
        switch (m.subject_type) {
            case PARAM_TYPE_EVENT: subject = event(m.subject); break;
            case TYPE_STRUCTURE: subject = by_id(mf.in.structures, m.subject) != nullptr; break;
            case matter_detail::T_ARTIFACT: subject = by_id(w.artifacts, m.subject) != nullptr; break;
            default: subject = mf.entity_exists(m.subject_type, m.subject); break;
        }
        if (!subject) return missing("matter", m.id, "subject");
        if (!event(m.event)) return missing("matter", m.id, "event");
        if (!event(m.origin_event)) return missing("matter", m.id, "origin_event");
        if (m.chronicle != 0 && by_id(mf.in.chronicles, m.chronicle) == nullptr) {
            return missing("matter", m.id, "chronicle");
        }
    }
    std::vector<Id> places(tb.matters.size() + 1, 0);
    for (const db::MatterPlaceRow& p : tb.places) {
        ++places[static_cast<std::size_t>(p.matter)];
        if (p.site != 0 && !mf.f.site_exists(p.site)) return missing("matter_place", p.matter, "site");
        if (p.settlement != 0 && by_id(w.settlements, p.settlement) == nullptr) {
            return missing("matter_place", p.matter, "settlement");
        }
        if (by_id(w.regions, p.region) == nullptr) return missing("matter_place", p.matter, "region");
        if (p.structure != 0 && by_id(mf.in.structures, p.structure) == nullptr) {
            return missing("matter_place", p.matter, "structure");
        }
        matter_detail::Loc want;
        if (p.form == MATTER_FORM_SITE) {
            want = mf.site_loc(p.site);
        } else if (p.form == MATTER_FORM_SETTLEMENT) {
            want = mf.settlement_loc(p.settlement);
        } else if (p.form == MATTER_FORM_REGION) {
            want = mf.region_loc(p.region);
        } else {
            want = matter_detail::Loc{MATTER_FORM_CELL, 0, 0, p.region, p.x, p.y};
        }
        const matter_detail::Loc have{static_cast<int>(p.form), p.site, p.settlement, p.region, p.x, p.y};
        if (!(want == have)) {
            return missing("matter_place", p.matter,
                           p.form == MATTER_FORM_SITE ? "site" : (p.form == MATTER_FORM_SETTLEMENT ? "settlement" : "region"));
        }
    }
    // P6-09e 16: a (type, id) pair resolves to a row of its type; (0, 0) is none.
    const auto resolves = [&](Id type, Id id) {
        if (type == 0 && id == 0) return true;
        switch (type) {
            case matter_detail::T_SETTLEMENT: return by_id(w.settlements, id) != nullptr;
            case hooks_detail::T_REGION: return by_id(w.regions, id) != nullptr;
            case matter_detail::T_SITE: return mf.f.site_exists(id);
            case matter_detail::T_ARTIFACT: return by_id(w.artifacts, id) != nullptr;
            case HOOK_TYPE_CHRONICLE: return by_id(mf.in.chronicles, id) != nullptr;
            case PARAM_TYPE_EVENT: return event(id);
            case PARAM_TYPE_PRIZE: return by_id(w.dungeon_prizes, id) != nullptr;
            case PARAM_TYPE_COPY: return by_id(w.spellbooks, id) != nullptr;
            case TYPE_STRUCTURE: return by_id(mf.in.structures, id) != nullptr;
            default: return mf.entity_exists(type, id);
        }
    };
    const std::size_t n = tb.matters.size() + 1;
    std::vector<Id> actors(n, 0), sides(n, 0), endings(n, 0);
    for (const db::MatterActorRow& a : tb.actors) ++actors[static_cast<std::size_t>(a.matter)];
    for (const db::MatterSideRow& d : tb.sides) ++sides[static_cast<std::size_t>(d.matter)];
    for (const db::MatterEndingRow& e : tb.endings) ++endings[static_cast<std::size_t>(e.matter)];
    for (const db::MatterActorRow& a : tb.actors) {
        const auto at = static_cast<std::size_t>(a.matter);
        if (!mf.entity_exists(a.type, a.ref)) return missing("matter_actor", a.matter, "ref");
        if (!event(a.event)) return missing("matter_actor", a.matter, "event");
        if (a.side > sides[at]) return missing("matter_actor", a.matter, "side");
        if (!resolves(a.toward_type, a.toward)) return missing("matter_actor", a.matter, "toward");
        if (!resolves(a.want_type, a.want_ref)) return missing("matter_actor", a.matter, "want_ref");
        if (a.ending > endings[at]) return missing("matter_actor", a.matter, "ending");
    }
    for (const db::MatterEventRow& e : tb.events) {
        if (!event(e.event)) return missing("matter_event", e.matter, "event");
    }
    for (const db::MatterKeyRow& k : tb.keys) {
        bool ref = false;
        switch (k.type) {
            case matter_detail::T_ARTIFACT: ref = by_id(w.artifacts, k.ref) != nullptr; break;
            case HOOK_TYPE_CHRONICLE: ref = by_id(mf.in.chronicles, k.ref) != nullptr; break;
            case PARAM_TYPE_PRIZE: ref = by_id(w.dungeon_prizes, k.ref) != nullptr; break;
            case PARAM_TYPE_COPY: ref = by_id(w.spellbooks, k.ref) != nullptr; break;
            default: break;
        }
        if (!ref) return missing("matter_key", k.matter, "ref");
        if (k.place < 1 || k.place > places[static_cast<std::size_t>(k.matter)]) {
            return missing("matter_key", k.matter, "place");
        }
        if (k.holder_civ != 0 && by_id(w.civilizations, k.holder_civ) == nullptr) {
            return missing("matter_key", k.matter, "holder_civ");
        }
        if (!resolves(k.reason_type, k.reason_ref)) return missing("matter_key", k.matter, "reason_ref");
    }
    for (const db::MatterSideRow& d : tb.sides) {
        const auto at = static_cast<std::size_t>(d.matter);
        if (d.lead > actors[at]) return missing("matter_side", d.matter, "lead");
        if (d.voice > actors[at]) return missing("matter_side", d.matter, "voice");
        if (d.place > places[at]) return missing("matter_side", d.matter, "place");
        if (d.ending > endings[at]) return missing("matter_side", d.matter, "ending");
        if (d.want_ref == 0 || !resolves(d.want_type, d.want_ref)) return missing("matter_side", d.matter, "want_ref");
        if (!resolves(d.open_type, d.open_ref)) return missing("matter_side", d.matter, "open_ref");
        if (!resolves(d.service_type, d.service_ref)) return missing("matter_side", d.matter, "service_ref");
        if (d.service_hook != 0 && by_id(mf.in.quest_hooks, d.service_hook) == nullptr) {
            return missing("matter_side", d.matter, "service_hook");
        }
    }
    for (const db::MatterEndingRow& e : tb.endings) {
        const auto at = static_cast<std::size_t>(e.matter);
        if (e.object == 0 || !resolves(e.object_type, e.object)) return missing("matter_ending", e.matter, "object");
        if (!resolves(e.gainer_type, e.gainer)) return missing("matter_ending", e.matter, "gainer");
        if (!resolves(e.loser_type, e.loser)) return missing("matter_ending", e.matter, "loser");
        if (e.side > sides[at]) return missing("matter_ending", e.matter, "side");
    }
    for (const db::MatterLinkRow& l : tb.links) {
        const bool ref = l.tie == MATTER_LINK_HOOK ? by_id(mf.in.quest_hooks, l.ref) != nullptr
                                                   : (l.ref != 0 && resolves(l.type, l.ref));
        if (!ref) return missing("matter_link", l.a, "ref");
    }
    for (const db::MatterRumourRow& r : tb.rumours) {
        const auto at = static_cast<std::size_t>(r.matter);
        if (by_id(w.settlements, r.settlement) == nullptr) return missing("matter_rumour", r.matter, "settlement");
        if (r.side > sides[at]) return missing("matter_rumour", r.matter, "side");
        if (r.point_ref == 0 || !resolves(r.point_type, r.point_ref)) return missing("matter_rumour", r.matter, "point_ref");
        if (r.place > places[at]) return missing("matter_rumour", r.matter, "place");
    }
    std::size_t g = 0;
    const std::vector<Id>& greats = mf.greats();
    for (const db::MatterDungeonRow& d : tb.dungeons) {  // a great one, and every great one present
        if (g >= greats.size() || greats[g] != d.structure) {
            return missing("matter_dungeon", d.matter, "structure");
        }
        ++g;
    }
    if (every_great && g < greats.size()) {
        return missing("matter_dungeon", 0, "structure");
    }
    for (const db::MatterHookRow& h : tb.hooks) {
        if (by_id(mf.in.quest_hooks, h.hook) == nullptr) return missing("matter_hook", h.matter, "hook");
    }
    return std::nullopt;
}

using Pair = std::pair<Id, Id>;

// The rows of one matter in a table in key order.
template <class Row>
std::span<const Row> rows_of(std::span<const Row> rows, Id matter) {
    const auto lo = std::lower_bound(rows.begin(), rows.end(), matter,
                                     [](const Row& r, Id m) { return r.matter < m; });
    const auto hi = std::upper_bound(lo, rows.end(), matter, [](Id m, const Row& r) { return m < r.matter; });
    return rows.subspan(static_cast<std::size_t>(lo - rows.begin()), static_cast<std::size_t>(hi - lo));
}

Pair heart_of(std::span<const db::MatterPlaceRow> places) {
    const db::MatterPlaceRow& h = places.front();
    if (h.form == MATTER_FORM_SITE) return {matter_detail::T_SITE, h.site};
    if (h.form == MATTER_FORM_SETTLEMENT) return {matter_detail::T_SETTLEMENT, h.settlement};
    return {hooks_detail::T_REGION, h.region};
}

// GM9 (P6-09e 16): the sides, endings, stances and voices of each matter; the links.
// `want` is the recomputation of GM6 and GM7. The loser clause fills it when it meets an actor only
// a co-lead's place could excuse (lead ruling L-E46); the caller reuses it, so it is computed once.
std::optional<std::string> check_sides(const MatterTables& tb, const MatterFacts& mf, const MatterTuning& t,
                                       std::optional<MatterResult>& want) {
    const auto bad = [](std::string_view table, Id matter) {
        return std::string(table) + ": m" + num(matter) + " breaks the sides";
    };
    for (const db::MatterRow& m : tb.matters) {
        const auto actors = rows_of(tb.actors, m.id);
        const auto sides = rows_of(tb.sides, m.id);
        const auto endings = rows_of(tb.endings, m.id);
        const auto keys = rows_of(tb.keys, m.id);
        const Pair heart = heart_of(rows_of(tb.places, m.id));
        if (endings.size() < 2) return bad("matter_ending", m.id);
        std::set<Pair> leads;
        for (const db::MatterSideRow& d : sides) {
            const db::MatterEndingRow& e = endings[static_cast<std::size_t>(d.ending - 1)];
            bool fits = e.side == d.seq || d.rule == MATTER_SIDE_RULE_FALLBACK;  // lead ruling L-E6
            if (!fits && e.side != 0 && e.side < d.seq) {
                const db::MatterActorRow& lead = actors[static_cast<std::size_t>(d.lead - 1)];
                fits = e.outcome == d.want && e.object_type == d.want_type && e.object == d.want_ref &&
                       e.gainer_type == lead.type && e.gainer == lead.ref;
            }
            const db::MatterActorRow& lead = actors[static_cast<std::size_t>(d.lead - 1)];
            if (!fits || !leads.insert({lead.type, lead.ref}).second) return bad("matter_side", m.id);
        }
        for (const db::MatterActorRow& a : actors) {
            if (a.stance != 0) {
                const Pair q{a.toward_type, a.toward};
                bool known = q == Pair{m.subject_type, m.subject} || q == heart;
                for (const db::MatterActorRow& o : actors) known = known || q == Pair{o.type, o.ref};
                for (const db::MatterKeyRow& k : keys) known = known || q == Pair{k.type, k.ref};
                if (!known) return bad("matter_actor", m.id);
            }
            // r3: no actor of a side, but its lead, its co-leads and its voice, is the loser of that
            // side's ending (the part of bar B1 that the stored rows show without history). A co-lead
            // is a lead of its side (lead ruling L-E46), but no column stores it (9.2.2): the list is
            // that of the recomputation, which runs here, before its place at GM6, only for an actor
            // that nothing else excuses; a world without one is checked in the order it always was.
            // A stored row that differs from the recomputation is still refused by GM7. This check
            // never runs without the recomputation's inputs: matter_tables_problem returns "the
            // tables cannot be checked without the history" before GM4, so there is no load in which
            // a co-lead cannot be told from a plain member.
            if (a.side != 0) {
                const db::MatterSideRow& d = sides[static_cast<std::size_t>(a.side - 1)];
                const db::MatterEndingRow& e = endings[static_cast<std::size_t>(d.ending - 1)];
                if (d.lead != a.seq && d.voice != a.seq && e.loser != 0 && e.loser_type == a.type && e.loser == a.ref) {
                    if (!want) {
                        want = matter_detail::run_matters(mf, t).result;
                    }
                    const MatterCoLead self{m.id, a.side, a.seq};
                    if (std::find(want->co_leads.begin(), want->co_leads.end(), self) == want->co_leads.end()) {
                        return bad("matter_actor", m.id);
                    }
                }
            }
            if (a.role == MATTER_ROLE_VOICE) {
                const auto spoken = std::count_if(sides.begin(), sides.end(),
                                                  [&a](const db::MatterSideRow& d) { return d.voice == a.seq; });
                if (a.type != matter_detail::T_FIGURE || !mf.f.alive(a.ref) || spoken != 1) {
                    return bad("matter_actor", m.id);
                }
            }
        }
    }
    const auto matters = static_cast<Id>(tb.matters.size());
    for (const db::MatterLinkRow& l : tb.links) {
        if (!in_range(l.a, 1, matters) || !in_range(l.b, 1, matters) || l.a >= l.b) return bad("matter_link", l.a);
    }
    return std::nullopt;
}

// GM10 (P6-09e 16): the rumours of each matter, then its dark side.
std::optional<std::string> check_rumours(const MatterTables& tb, const MatterFacts& mf, const MatterTuning& t) {
    for (const db::MatterRow& m : tb.matters) {
        const auto places = rows_of(tb.places, m.id);
        const auto sides = rows_of(tb.sides, m.id);
        const Pair heart = heart_of(places);
        std::set<Pair> seen;
        std::map<Id, std::int64_t> per_side;
        for (const db::MatterRumourRow& r : rows_of(tb.rumours, m.id)) {
            bool fits = mf.f.stands(r.settlement) && seen.insert({r.side, r.settlement}).second;
            const Pair point{r.point_type, r.point_ref};
            if (r.side == 0) {
                fits = fits && r.source == MATTER_RUMOUR_APPROACH && point == heart;
            } else {
                const db::MatterSideRow& d = sides[static_cast<std::size_t>(r.side - 1)];
                fits = fits && d.open_type != 0 && ++per_side[r.side] <= t.rumours_per_side &&
                       point == (r.source == MATTER_RUMOUR_BORDER ? Pair{d.want_type, d.want_ref}
                                                                 : Pair{d.open_type, d.open_ref});
            }
            if (r.place != 0) {
                const db::MatterPlaceRow& p = places[static_cast<std::size_t>(r.place - 1)];
                fits = fits && (p.form == MATTER_FORM_SITE || p.form == MATTER_FORM_SETTLEMENT) &&
                       p.settlement == r.settlement;
            }
            if (!fits) return "matter_rumour: m" + num(m.id) + " breaks the rumours";
        }
    }
    for (const db::MatterRow& m : tb.matters) {
        const auto actors = rows_of(tb.actors, m.id);
        const auto sides = rows_of(tb.sides, m.id);
        const std::string bad = "matter_side: m" + num(m.id) + " breaks the dark side";
        Id dark = 0, dark_ending = 0;
        for (const db::MatterSideRow& d : sides) {
            if (d.rule != MATTER_SIDE_RULE_DARK) continue;
            const db::MatterActorRow& lead = actors[static_cast<std::size_t>(d.lead - 1)];
            const db::FactionRow* cult =
                lead.type == matter_detail::T_FACTION ? by_id(mf.in.world.factions, lead.ref) : nullptr;
            const bool party = (cult != nullptr && mf.is_cult(cult->id) && mf.evil_god(cult->god)) ||
                               (lead.type == matter_detail::T_CIV && mf.evil_realm(lead.ref));
            const bool kind = m.kind == MATTER_KIND_HORROR_AWAKE || m.kind == MATTER_KIND_HORROR_SEALED ||
                              m.kind == MATTER_KIND_DARK_RELIC || m.kind == MATTER_KIND_SCOURGE;
            if (dark != 0 || !kind || !party) return bad;
            dark = d.seq;
            dark_ending = d.ending;
        }
        for (const db::MatterSideRow& d : sides) {
            if (d.want == MATTER_WANT_UNLEASH && d.seq != dark) return bad;
        }
        for (const db::MatterActorRow& a : actors) {
            if (a.want == MATTER_WANT_UNLEASH && (dark == 0 || a.side != dark)) return bad;
        }
        for (const db::MatterEndingRow& e : rows_of(tb.endings, m.id)) {
            if (e.outcome == MATTER_WANT_UNLEASH && (dark == 0 || e.seq != dark_ending)) return bad;
        }
    }
    return std::nullopt;
}

// GM7: the first row of a table that differs from the recomputation.
template <class Row, class IdFn>
std::optional<Id> first_difference(std::span<const Row> have, const std::vector<Row>& want, const IdFn& id) {
    for (std::size_t i = 0; i < have.size() || i < want.size(); ++i) {
        if (i >= have.size()) return id(want[i]);
        if (i >= want.size() || !(have[i] == want[i])) return id(have[i]);
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::string> matter_tables_problem(const MatterTables& tb, bool ran, const MatterMeta& meta,
                                                 const MatterInput* input, std::vector<MatterCoLead>* co_leads) {
    if (!ran) {  // GM0
        const bool empty = tb.kinds.empty() && tb.matters.empty() && tb.places.empty() && tb.actors.empty() &&
                           tb.events.empty() && tb.keys.empty() && tb.dungeons.empty() && tb.hooks.empty() &&
                           tb.sides.empty() && tb.endings.empty() && tb.links.empty() && tb.rumours.empty();
        return empty ? std::nullopt : std::optional<std::string>("matter: rows in a world without the stage");
    }
    std::vector<MatterKindData> kinds;
    if (auto bad = check_kinds(tb.kinds, kinds)) return bad;  // GM2
    if (auto bad = check_shape(tb)) return bad;               // GM3
    if (input == nullptr) {
        return std::optional<std::string>("matter: the tables cannot be checked without the history");
    }
    MatterInput in = *input;
    in.kinds = kinds;
    const MatterFacts mf(in);
    if (auto bad = check_refs(tb, mf, meta.tuning.enabled != 0)) return bad;  // GM4
    const MatterTuning& t = meta.tuning;
    std::optional<MatterResult> recomputed_early;  // filled by GM9 only where its loser clause needs the co-leads
    if (auto bad = check_sides(tb, mf, t, recomputed_early)) return bad;  // GM9
    if (auto bad = check_rumours(tb, mf, t)) return bad;  // GM10
    // GM5: each matter's (kind, subject) holds at E, tested alone.
    std::int64_t skipped = 0;
    const std::vector<matter_detail::Cand> shipped = matter_detail::build_candidates(mf, t, false, skipped);
    std::optional<std::vector<matter_detail::Cand>> relaxed;
    for (const db::MatterRow& m : tb.matters) {
        bool holds = false;
        const auto same = [&m](const matter_detail::Cand& c) {
            return c.kind == m.kind && c.subject_type == m.subject_type && c.subject == m.subject;
        };
        if (m.kind == MATTER_KIND_GREAT_DELVE || m.kind == MATTER_KIND_ELDER_SEAT) {
            const std::optional<matter_detail::Cand> c = matter_detail::floor_candidate(mf, t, static_cast<int>(m.kind));
            holds = c && same(*c);
        } else if (m.id == 1 && m.floor == 2) {
            if (!relaxed) {
                relaxed = matter_detail::build_candidates(mf, t, true, skipped);
            }
            holds = std::any_of(relaxed->begin(), relaxed->end(), same);
        } else {
            holds = std::any_of(shipped.begin(), shipped.end(), same);
        }
        if (!holds) {
            return "matter: m" + num(m.id) + " does not hold at E";
        }
    }
    // GM6: the ladder step; no lesser matter of a floor kind.
    const MatterResult want = recomputed_early ? std::move(*recomputed_early) : matter_detail::run_matters(mf, t).result;
    for (const db::MatterRow& m : tb.matters) {
        const bool floor_kind = m.kind == MATTER_KIND_GREAT_DELVE || m.kind == MATTER_KIND_ELDER_SEAT;
        if ((m.id == 1 && m.floor != want.counts.floor) || (m.id > 1 && floor_kind)) {
            return "matter: m" + num(m.id) + " has floor " + num(m.floor);
        }
    }
    // GM7: every row equals the recomputation.
    const auto disagree = [](std::string_view table, Id id) {
        return std::string(table) + ": rows disagree at m" + num(id);
    };
    if (auto d = first_difference(tb.matters, want.matters, [](const db::MatterRow& r) { return r.id; })) {
        return disagree("matter", *d);
    }
    if (auto d = first_difference(tb.places, want.places, [](const db::MatterPlaceRow& r) { return r.matter; })) {
        return disagree("matter_place", *d);
    }
    if (auto d = first_difference(tb.actors, want.actors, [](const db::MatterActorRow& r) { return r.matter; })) {
        return disagree("matter_actor", *d);
    }
    if (auto d = first_difference(tb.events, want.events, [](const db::MatterEventRow& r) { return r.matter; })) {
        return disagree("matter_event", *d);
    }
    if (auto d = first_difference(tb.keys, want.keys, [](const db::MatterKeyRow& r) { return r.matter; })) {
        return disagree("matter_key", *d);
    }
    if (auto d = first_difference(tb.dungeons, want.dungeons, [](const db::MatterDungeonRow& r) { return r.structure; })) {
        return "matter_dungeon: rows disagree at x" + num(*d);
    }
    if (auto d = first_difference(tb.hooks, want.hooks, [](const db::MatterHookRow& r) { return r.matter; })) {
        return disagree("matter_hook", *d);
    }
    if (auto d = first_difference(tb.sides, want.sides, [](const db::MatterSideRow& r) { return r.matter; })) {
        return disagree("matter_side", *d);
    }
    if (auto d = first_difference(tb.endings, want.endings, [](const db::MatterEndingRow& r) { return r.matter; })) {
        return disagree("matter_ending", *d);
    }
    if (auto d = first_difference(tb.links, want.links, [](const db::MatterLinkRow& r) { return r.a; })) {
        return disagree("matter_link", *d);
    }
    if (auto d = first_difference(tb.rumours, want.rumours, [](const db::MatterRumourRow& r) { return r.matter; })) {
        return disagree("matter_rumour", *d);
    }
    // GM8: the counts.
    MatterMeta recomputed;
    recomputed.tuning = t;
    recomputed.counts = want.counts;
    for (const std::string& key : matter_meta_keys()) {
        const std::int64_t have = matter_meta_value(meta, key);
        if (have != matter_meta_value(recomputed, key)) {
            return "meta: " + key + " is " + num(have) + " and does not fit the matters";
        }
    }
    if (co_leads != nullptr) {  // r3 17: the co-leads of 9.2.2, which no column stores
        *co_leads = want.co_leads;
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
