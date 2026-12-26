// Stage P6-09b matter, 15: the reader checks GM0 and GM2 to GM8 over the
// stored rows. Each check runs over all rows in key order before the next, so
// the first error is of the first failing check and names its first misfit
// row. GM5 to GM8 recompute the stage's result (derive_matters' one
// implementation) from the stored tables, with the tuning from meta and the
// kind data from matter_kind.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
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
        if (!in_range(p.role, 1, 7) || !in_range(p.form, 1, 4) || (p.seq == 1) != (p.role == MATTER_PLACE_HEART)) {
            return out_of_place("matter_place", p.matter);
        }
    }
    if (auto bad = check_seq(tb.actors, "matter_actor", matters)) return bad;
    for (const db::MatterActorRow& a : tb.actors) {
        if (!in_range(a.role, 1, 9) || std::find(ACTORS.begin(), ACTORS.end(), a.type) == ACTORS.end()) {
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
        if (k.matter != 1 || !in_range(k.cls, 1, 3) || std::find(KEYS.begin(), KEYS.end(), k.type) == KEYS.end()) {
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
    for (const db::MatterActorRow& a : tb.actors) {
        if (!mf.entity_exists(a.type, a.ref)) return missing("matter_actor", a.matter, "ref");
        if (!event(a.event)) return missing("matter_actor", a.matter, "event");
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
                                                 const MatterInput* input) {
    if (!ran) {  // GM0
        const bool empty = tb.kinds.empty() && tb.matters.empty() && tb.places.empty() && tb.actors.empty() &&
                           tb.events.empty() && tb.keys.empty() && tb.dungeons.empty() && tb.hooks.empty();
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
    // GM5: each matter's (kind, subject) holds at E, tested alone.
    std::int64_t skipped = 0;
    const std::vector<matter_detail::Cand> shipped = matter_detail::build_candidates(mf, t, false, skipped);
    std::optional<std::vector<matter_detail::Cand>> relaxed;
    for (const db::MatterRow& m : tb.matters) {
        bool holds = false;
        const auto same = [&m](const matter_detail::Cand& c) {
            return c.kind == m.kind && c.subject_type == m.subject_type && c.subject == m.subject;
        };
        if (m.kind >= MATTER_KIND_GREAT_DELVE) {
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
    const MatterResult want = matter_detail::run_matters(mf, t).result;
    for (const db::MatterRow& m : tb.matters) {
        const bool floor_kind = m.kind >= MATTER_KIND_GREAT_DELVE;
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
    return std::nullopt;
}

}  // namespace worldgen::derive
