// P6-07 12: the reader checks of the chronicles (C0, C2 to C6) and of the
// quest hooks (H0, H2 to H9), each list in its order, the first failure
// returned. C1 and H1 (the meta keys) are the loader's, before these. A
// FatalError of places.hpp comes back with the table prefix (10.3).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "derive/hooks_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/places.hpp"

namespace worldgen::derive {

namespace {

using hooks_detail::by_id;
using hooks_detail::HookFacts;
using hooks_detail::num;

std::string kid(const db::ChronicleRow& r) {
    return "chronicle: k" + num(r.id);
}

std::string hid(std::int64_t id) {
    return "quest_hook: h" + num(id);
}

bool site_exists(const HooksInput& in, std::int64_t s) {
    return by_id(in.sites, s) != nullptr || by_id(in.derived_sites, s) != nullptr;
}

std::optional<std::string> chronicle_problem(std::span<const db::ChronicleRow> rows, const HookCheckWorld& w,
                                             const HooksInput* input) {
    if (!w.ran) {  // C0
        if (!rows.empty()) {
            return std::string("chronicle: rows in a world without hooks");
        }
        return std::nullopt;
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {  // C2
        const db::ChronicleRow& r = rows[i];
        bool ok = r.id == static_cast<std::int64_t>(i) + 1;
        if (ok && i > 0) {
            ok = std::make_pair(rows[i - 1].kind, rows[i - 1].subject) < std::make_pair(r.kind, r.subject);
        }
        if (!ok) {
            return kid(r) + " is out of place";
        }
    }
    static const HooksInput NONE{};
    const HooksInput& in = input != nullptr ? *input : NONE;
    if (input != nullptr) {  // 10.1 before the first lookup
        check_place_world(PlaceWorld{in.settlements, in.civilizations, in.events, in.event_participants, in.sites,
                                     in.derived_sites});
        check_hooks_input(in);  // P6-07b A3 (its error is returned as quest_hook's)
    }
    for (const db::ChronicleRow& r : rows) {  // C3
        const char* missing = nullptr;
        if (r.kind != CHRONICLE_ANNALS && r.kind != CHRONICLE_ROLL) {
            missing = "kind";
        } else if (r.subject_type != (r.kind == CHRONICLE_ANNALS ? 3 : 7)) {
            missing = "subject_type";
        } else if (r.kind == CHRONICLE_ANNALS ? by_id(in.civilizations, r.subject) == nullptr
                                              : by_id(in.factions, r.subject) == nullptr) {
            missing = "subject";
        } else if (r.state < CHRONICLE_KEPT || r.state > CHRONICLE_CARRIED) {
            missing = "state";
        } else if (r.site != 0 && !site_exists(in, r.site)) {
            missing = "site";
        } else if (r.settlement != 0 && by_id(in.settlements, r.settlement) == nullptr) {
            missing = "settlement";
        } else if (r.from_site != 0 && !site_exists(in, r.from_site)) {
            missing = "from_site";
        } else if (by_id(in.events, r.event) == nullptr) {
            missing = "event";
        }
        if (missing != nullptr) {
            return kid(r) + " names a missing " + missing;
        }
    }
    for (const db::ChronicleRow& r : rows) {  // C4
        bool ok = r.state != CHRONICLE_PLUNDERED || (r.kind == CHRONICLE_ROLL && r.site == 0);  // L-H7
        ok = ok && (r.state != CHRONICLE_CARRIED || (r.kind == CHRONICLE_ROLL && r.site == 0));
        if (!ok) {
            return kid(r) + " has state " + num(r.state);
        }
    }
    if (input == nullptr) {
        return std::nullopt;
    }
    const HookFacts facts(in);
    const ChroniclesResult want = hooks_detail::chronicles_of(facts, w.meta.tuning);
    std::map<std::pair<std::int64_t, std::int64_t>, std::pair<const db::ChronicleRow*, const db::ChronicleRow*>> by_key;
    for (const db::ChronicleRow& r : want.rows) by_key[{r.kind, r.subject}].first = &r;
    for (const db::ChronicleRow& r : rows) by_key[{r.kind, r.subject}].second = &r;
    for (const auto& [key, pair] : by_key) {  // C5, ascending (kind, subject)
        if (pair.first == nullptr || pair.second == nullptr || !(*pair.first == *pair.second)) {
            return "chronicle: rows disagree at " + num(key.first) + "/" + num(key.second);
        }
    }
    if (w.meta.no_place != want.no_place) {  // C6
        return "meta: chronicles.no_place is " + num(w.meta.no_place) + " and does not fit the chronicles";
    }
    if (w.meta.survived != want.survived) {
        return "meta: chronicles.survived is " + num(w.meta.survived) + " and does not fit the chronicles";
    }
    return std::nullopt;
}

// H4: the row of an entity of type `type` exists (types 1 to 13 and 20 to 23).
bool resolves(const HooksInput& in, std::span<const db::ChronicleRow> chronicles, std::int64_t type,
              std::int64_t id) {
    switch (type) {
        case 1: return by_id(in.races, id) != nullptr;
        case 3: return by_id(in.civilizations, id) != nullptr;
        case 4: return by_id(in.settlements, id) != nullptr;
        case 5: return by_id(in.regions, id) != nullptr;
        case 6: return by_id(in.figures, id) != nullptr;
        case 7: return by_id(in.factions, id) != nullptr;
        case 8: return by_id(in.monsters, id) != nullptr;
        case 9: return site_exists(in, id);
        case 10: return by_id(in.artifacts, id) != nullptr;
        case HOOK_TYPE_ROAD: return by_id(in.roads, id) != nullptr;
        case HOOK_TYPE_CHRONICLE: return by_id(chronicles, id) != nullptr;
        case HOOK_TYPE_CREATURE: return by_id(in.creature_places, id) != nullptr;  // [r2] P6-08a 12a.4
        case PARAM_TYPE_EVENT: return by_id(in.events, id) != nullptr;
        case PARAM_TYPE_PRIZE: return by_id(in.dungeon_prizes, id) != nullptr;
        case PARAM_TYPE_BOOK: return by_id(in.books, id) != nullptr;
        case PARAM_TYPE_COPY: return by_id(in.spellbooks, id) != nullptr;
        case 2: return by_id(in.gods, id) != nullptr;
        default: return false;
    }
}

bool target_type_allowed(const HookTemplate& t, std::int64_t type) {
    if (t.target_type != 0) {
        return type == t.target_type;
    }
    return t.number == 11 ? (type == 3 || type == 4) : (type == 4 || type == 5);
}

std::optional<std::string> hook_problem(const HookTables& tb, const HookCheckWorld& w, const HooksInput* input,
                                        std::span<const db::ChronicleRow> chronicles) {
    if (!w.ran) {  // H0
        if (!tb.templates.empty() || !tb.template_params.empty() || !tb.hooks.empty() || !tb.params.empty()) {
            return std::string("quest_hook: rows in a world without hooks");
        }
        return std::nullopt;
    }
    // H2
    const std::span<const HookTemplate> cat = hook_templates();
    const std::size_t nt = std::max(tb.templates.size(), cat.size());
    for (std::size_t i = 0; i < nt; ++i) {
        if (i >= tb.templates.size()) {
            return "quest_template: t" + num(static_cast<std::int64_t>(i) + 1) + " does not match the catalogue";
        }
        const db::QuestTemplateRow& r = tb.templates[i];
        bool ok = i < cat.size() && r.id == cat[i].number && r.key == cat[i].key && r.cls == cat[i].cls &&
                  r.target_type == cat[i].target_type && hook_form_valid(r.form) && hook_title_valid(r.title) &&
                  r.cap >= 0 && r.cap <= 1000;
        if (!ok) {
            return "quest_template: t" + num(r.id) + " does not match the catalogue";
        }
    }
    {
        const std::vector<db::QuestTemplateParamRow> want = quest_template_param_rows();
        std::set<std::int64_t> templ;
        for (const auto& p : want) templ.insert(p.templ);
        for (const auto& p : tb.template_params) templ.insert(p.templ);
        for (const std::int64_t t : templ) {
            std::vector<db::QuestTemplateParamRow> a, b;
            for (const auto& p : want) if (p.templ == t) a.push_back(p);
            for (const auto& p : tb.template_params) if (p.templ == t) b.push_back(p);
            if (a != b) {
                return "quest_template: t" + num(t) + " does not match the catalogue";
            }
        }
    }
    // H3
    std::map<std::int64_t, std::vector<const db::QuestHookParamRow*>> params_of;
    for (const db::QuestHookParamRow& p : tb.params) params_of[p.hook].push_back(&p);
    for (std::size_t i = 0; i < tb.hooks.size(); ++i) {
        const db::QuestHookRow& r = tb.hooks[i];
        bool ok = r.id == static_cast<std::int64_t>(i) + 1 && (r.fallback == 0 || r.fallback == 1) &&
                  (r.floor == 0 || r.floor == 1);
        if (ok && i > 0) {
            const db::QuestHookRow& q = tb.hooks[i - 1];
            ok = std::make_tuple(q.templ, q.target_type, q.target_id, q.giver_type, q.giver_id) <
                 std::make_tuple(r.templ, r.target_type, r.target_id, r.giver_type, r.giver_id);
        }
        if (ok) {
            const HookTemplate* t = hook_template(static_cast<int>(r.templ));
            const std::size_t n = t != nullptr ? t->params.size() : 0;
            const auto it = params_of.find(r.id);
            const std::size_t have = it == params_of.end() ? 0 : it->second.size();
            ok = have == n;
            for (std::size_t s = 0; ok && s < n; ++s) {
                ok = it->second[s]->seq == static_cast<std::int64_t>(s) + 1;
            }
        }
        if (!ok) {
            return hid(r.id) + " is out of place";
        }
    }
    for (const auto& [hook, ps] : params_of) {
        if (hook < 1 || hook > static_cast<std::int64_t>(tb.hooks.size())) {
            return hid(hook) + " is out of place";
        }
    }
    static const HooksInput NONE{};
    const HooksInput& in = input != nullptr ? *input : NONE;
    if (input != nullptr) {  // 10.1 before the first lookup
        check_place_world(PlaceWorld{in.settlements, in.civilizations, in.events, in.event_participants, in.sites,
                                     in.derived_sites});
        check_hooks_input(in);  // P6-07b 9.2: the new first step after check_place_world
    }
    const auto param_values = [&params_of](std::int64_t hook) {
        std::vector<std::int64_t> v;
        const auto it = params_of.find(hook);
        if (it != params_of.end()) {
            for (const db::QuestHookParamRow* p : it->second) v.push_back(p->value);
        }
        return v;
    };
    // H4
    for (const db::QuestHookRow& r : tb.hooks) {
        const HookTemplate* t = hook_template(static_cast<int>(r.templ));
        const char* missing = nullptr;
        std::string param_key;
        const std::vector<std::int64_t> pv = param_values(r.id);
        const db::EventRow* e = by_id(in.events, r.event);
        if (t == nullptr) {
            missing = "template";
        } else if (r.giver_type != 3 && r.giver_type != 4 && r.giver_type != 6 && r.giver_type != 7) {
            missing = "giver_type";
        } else if (!resolves(in, chronicles, r.giver_type, r.giver_id)) {
            missing = "giver_id";
        } else if (!target_type_allowed(*t, r.target_type)) {
            missing = "target_type";
        } else if (!resolves(in, chronicles, r.target_type, r.target_id)) {
            missing = "target_id";
        } else if (r.site != 0 && !site_exists(in, r.site)) {
            missing = "site";
        } else if (r.settlement != 0 && by_id(in.settlements, r.settlement) == nullptr) {
            missing = "settlement";
        } else if (by_id(in.regions, r.region) == nullptr) {
            missing = "region";
        } else if (e == nullptr) {
            missing = "event";
        } else {
            for (std::size_t s = 0; s < t->params.size() && s < pv.size() && param_key.empty(); ++s) {
                const std::int64_t type = t->params[s].type;
                if (type != 0 && pv[s] != 0 && !resolves(in, chronicles, type, pv[s])) {
                    param_key = std::string(t->params[s].key);
                }
            }
        }
        if (missing == nullptr && param_key.empty() && t != nullptr) {
            // The place's cell: the site's, else the settlement's (T1 with no
            // site stores its holding's cell, checked by H8), else the region's seed.
            std::int64_t pr = 0, px = 0, py = 0;
            bool check = true;
            if (const db::SiteRow* s = r.site != 0 ? by_id(in.sites, r.site) : nullptr) {
                pr = s->region, px = s->x, py = s->y;
            } else if (const db::DerivedSiteRow* d = r.site != 0 ? by_id(in.derived_sites, r.site) : nullptr) {
                pr = d->region, px = d->x, py = d->y;
            } else if (t->number == HOOK_TEMPLATE_CREATURE) {
                // [r2] P6-08a 12a.4: a T26 row with site 0 has its place's cell.
                const db::CreaturePlaceTableRow* p = by_id(in.creature_places, r.target_id);
                pr = p->region, px = p->x, py = p->y;
            } else if (t->number == 1) {
                // P6-07b A2: a T1 row with site 0 has its open holding's cell.
                check = false;
                for (const db::ArtifactHoldingRow& h : in.artifact_holdings) {
                    if (h.artifact == r.target_id && !h.to_year) {
                        pr = h.region, px = h.x, py = h.y;
                        check = true;
                        break;
                    }
                }
            } else if (const db::SettlementRow* u = r.settlement != 0 ? by_id(in.settlements, r.settlement) : nullptr) {
                pr = u->region, px = u->x, py = u->y;
            } else if (const db::RegionRow* g = by_id(in.regions, r.region)) {
                pr = g->id, px = g->seed_x, py = g->seed_y;
            }
            if (check && r.region != pr) missing = "region";
            else if (check && r.x != px) missing = "x";
            else if (check && r.y != py) missing = "y";
            else if (r.year != e->year) missing = "year";
        }
        if (missing != nullptr || !param_key.empty()) {
            return hid(r.id) + " names a missing " + (missing != nullptr ? std::string(missing) : param_key);
        }
    }
    if (input == nullptr) {
        return std::nullopt;
    }
    const HookFacts facts(in);
    for (const db::QuestHookRow& r : tb.hooks) {  // H5
        if (!facts.giver_ok(r.giver_type, r.giver_id)) {
            return hid(r.id) + " has a giver gone at E";
        }
    }
    const hooks_detail::HooksRun run = hooks_detail::run_hooks(facts, chronicles, w.meta.tuning);
    for (const db::QuestHookRow& r : tb.hooks) {  // H6
        const auto it = run.holds.find(static_cast<int>(r.templ));
        if (it == run.holds.end() || it->second.count({r.target_type, r.target_id, r.event}) == 0) {
            return hid(r.id) + " does not hold at E";
        }
    }
    const bool floor_due = w.meta.tuning.floor == 1 && (run.result.regular_rows < w.meta.tuning.floor_hooks ||
                                                        run.result.regular_templates < w.meta.tuning.floor_templates);
    for (const db::QuestHookRow& r : tb.hooks) {  // H7
        if (r.floor == 1 && !floor_due) {
            return hid(r.id) + " is a floor row it should not be";
        }
    }
    // H8: by sort key, ascending; a mismatch names the template of the first differing key.
    using Key = std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t, std::int64_t>;
    std::map<Key, std::pair<std::size_t, std::size_t>> by_key;  // index + 1 in want, in have (0 none)
    const auto key_of = [](const db::QuestHookRow& r) {
        return Key{r.templ, r.target_type, r.target_id, r.giver_type, r.giver_id};
    };
    for (std::size_t i = 0; i < run.result.rows.size(); ++i) by_key[key_of(run.result.rows[i])].first = i + 1;
    for (std::size_t i = 0; i < tb.hooks.size(); ++i) by_key[key_of(tb.hooks[i])].second = i + 1;
    std::map<std::int64_t, std::vector<std::int64_t>> want_params;
    for (const db::QuestHookParamRow& p : run.result.params) want_params[p.hook].push_back(p.value);
    for (const auto& [key, ix] : by_key) {
        bool same = ix.first != 0 && ix.second != 0;
        if (same) {
            db::QuestHookRow a = run.result.rows[ix.first - 1];
            const db::QuestHookRow& b = tb.hooks[ix.second - 1];
            const std::vector<std::int64_t> pa = want_params[a.id];
            a.id = b.id;
            same = a == b && pa == param_values(b.id);
        }
        if (!same) {
            return "quest_hook: rows disagree at t" + num(std::get<0>(key));
        }
    }
    const hooks_detail::HooksRun& h = run;  // H9, in key order
    const std::pair<std::string_view, std::pair<std::int64_t, std::int64_t>> counts[] = {
        {"capped", {w.meta.capped, h.result.capped}},
        {"fallback", {w.meta.fallback, h.result.fallback}},
        {"floor_added", {w.meta.floor_added, h.result.floor_added}},
        {"floor_short", {w.meta.floor_short, h.result.floor_short}},
        {"skipped", {w.meta.skipped, h.result.skipped}},
        {"variety_short", {w.meta.variety_short, h.result.variety_short}},
    };
    for (const auto& [name, v] : counts) {
        if (v.first != v.second) {
            return "meta: hooks." + std::string(name) + " is " + num(v.first) + " and does not fit the hooks";
        }
    }
    return std::nullopt;
}

std::optional<std::string> with_prefix(const FatalError& e, std::string_view prefix) {
    const std::string what = e.what();
    return what.starts_with(prefix) ? what : std::string(prefix) + ": " + what;
}

}  // namespace

std::optional<std::string> chronicle_tables_problem(std::span<const db::ChronicleRow> rows,
                                                    const HookCheckWorld& world, const HooksInput* input) {
    try {
        return chronicle_problem(rows, world, input);
    } catch (const FatalError& e) {
        // P6-07b A3: an input out of key order is returned as quest_hook's.
        const std::string what = e.what();
        if (what.starts_with("hooks: input ")) {
            return "quest_hook: " + what;
        }
        return with_prefix(e, "chronicle");
    }
}

std::optional<std::string> hook_tables_problem(const HookTables& tables, const HookCheckWorld& world,
                                               const HooksInput* input, std::span<const db::ChronicleRow> chronicles) {
    try {
        return hook_problem(tables, world, input, chronicles);
    } catch (const FatalError& e) {
        return with_prefix(e, "quest_hook");
    }
}

}  // namespace worldgen::derive
