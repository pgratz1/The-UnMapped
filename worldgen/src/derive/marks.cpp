// Stage P6-05 marks (spec docs/specs/p6-05-land-marks.md 3 to 5, 8, 9): the
// tuning, the shared lookups, the sources M1 to M15 of 4.2 in the order of 5,
// and the stage, which writes the rows and the meta keys of 9.3.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "derive/marks_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/math.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/marks.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/stages/marks.hpp"

namespace worldgen::derive {

namespace marks_detail {

void fail(const std::string& what) {
    throw FatalError("marks: " + what);
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

const MarkKinds& mark_kinds() {
    static const MarkKinds kinds = [] {
        const history::EventCatalogue& c = history::compiled_event_catalogue();
        const auto id = [&c](std::string_view key) {
            const history::KindDef* d = c.find(key);
            if (d == nullptr) {
                fail("the event catalogue has no kind " + std::string(key));
            }
            return d->id;
        };
        MarkKinds k;
        k.battle = id("battle");
        k.battle_at_pass = id("battle_at_pass");
        k.allied_battle = id("allied_battle");
        k.battle_led = id("battle_led");
        k.plague = id("plague");
        k.plague_spread = id("plague_spread");
        k.plague_outbreak = id("plague_outbreak");
        k.famine = id("famine");
        k.sacked = id("sacked");
        k.refuge_hidden = id("refuge_hidden");
        k.region_renamed = id("region_renamed");
        k.monster_raid = id("monster_raid");
        k.settlement_overrun = id("settlement_overrun");
        k.blight = id("blight");
        k.hold_lost = id("hold_lost");
        k.cult_suppressed = id("cult_suppressed");
        k.cult_uncovered = id("cult_uncovered");
        return k;
    }();
    return kinds;
}

MarkFacts::MarkFacts(const MarksInput& input) : in(input), catalogue_(history::compiled_event_catalogue()) {}

std::int64_t MarkFacts::role_first(const db::EventRow& e, std::string_view role) const {
    const history::KindDef* k = catalogue_.find_id(e.kind);
    const history::RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
    if (r == nullptr) {
        return 0;
    }
    const auto [lo, hi] = event_range(in.event_participants, e.id);
    for (std::size_t i = lo; i < hi; ++i) {  // ascending seq
        if (in.event_participants[i].role == r->seq) {
            return in.event_participants[i].entity_id;
        }
    }
    return 0;
}

std::int64_t MarkFacts::value(const db::EventRow& e, std::string_view key) const {
    const history::KindDef* k = catalogue_.find_id(e.kind);
    const std::int64_t seq = k != nullptr ? k->value_seq(key) : 0;
    if (seq < 1) {
        return 0;
    }
    const auto [lo, hi] = event_range(in.event_values, e.id);
    for (std::size_t i = lo; i < hi; ++i) {
        if (in.event_values[i].seq == seq) {
            return in.event_values[i].value;
        }
    }
    return 0;
}

std::int64_t MarkFacts::first_monster(std::int64_t event) const {
    const auto [lo, hi] = event_range(in.event_participants, event);
    for (std::size_t i = lo; i < hi; ++i) {  // ascending seq
        if (in.event_participants[i].entity_type == static_cast<std::int64_t>(history::EntityType::monster)) {
            return in.event_participants[i].entity_id;
        }
    }
    return 0;
}

std::int64_t MarkFacts::monster_cause(std::int64_t event) const {
    const auto [lo, hi] = event_range(in.event_causes, event);
    std::vector<std::int64_t> causes;
    for (std::size_t i = lo; i < hi; ++i) {
        causes.push_back(in.event_causes[i].cause);
    }
    std::stable_sort(causes.begin(), causes.end());
    for (const std::int64_t c : causes) {
        const std::int64_t m = first_monster(c);
        if (m != 0) {
            return m;
        }
    }
    return 0;
}

std::int64_t MarkFacts::might(std::int64_t monster) const {
    const db::MonsterRow* m = by_id(in.monsters, monster);
    const db::MonsterKindRow* k = m != nullptr ? by_id(in.monster_kinds, m->kind) : nullptr;
    return k != nullptr ? k->might : 0;
}

std::int64_t MarkFacts::settlement_of(const db::EventRow& e) const {
    return e.settlement != 0 ? e.settlement : role_first(e, "settlement");
}

std::int64_t MarkFacts::peak(const db::SettlementRow& s) const {
    const auto lo = std::lower_bound(in.census.begin(), in.census.end(), s.id,
                                     [](const db::SettlementCensusRow& r, std::int64_t id) { return r.settlement < id; });
    bool any = false;
    std::int64_t best = 0;
    for (auto it = lo; it != in.census.end() && it->settlement == s.id; ++it) {
        best = any ? std::max(best, it->population) : it->population;
        any = true;
    }
    return any ? best : s.population;
}

std::int64_t MarkFacts::camp(std::int64_t god) const {
    const db::GodRow* g = by_id(in.gods, god);
    return g != nullptr ? g->camp : 0;
}

std::int64_t MarkFacts::region_at(std::int64_t x, std::int64_t y) const {
    if (!inside(x, y)) {
        return -1;
    }
    const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(in.n) + static_cast<std::size_t>(x);
    return at < in.region_layer.size() ? in.region_layer[at] : -1;
}

std::optional<std::int64_t> parse_marks_value(const std::optional<std::string>& text, std::size_t k) {
    if (!text) {
        return std::nullopt;
    }
    const std::optional<std::uint64_t> v = db::parse_canonical_u64(*text);
    if (!v || *v > 1000000U) {
        return std::nullopt;
    }
    const auto x = static_cast<std::int64_t>(*v);
    const std::string_view name = marks_field_names()[k];
    // The loader's ranges (8).
    std::int64_t lo = 1, hi = 128;
    if (name == "raid_min_dead") {
        lo = 0;
        hi = 1000000;
    } else if (name.ends_with("_unit")) {
        hi = 100000;
    } else if (name.ends_with("_base") || name == "relic_radius") {
        hi = 64;
    }
    if (x < lo || x > hi) {
        return std::nullopt;
    }
    return x;
}

}  // namespace marks_detail

using marks_detail::fail;
using marks_detail::MarkFacts;
using marks_detail::num;

namespace {

constexpr std::array<std::string_view, MARKS_FIELD_COUNT> FIELD_NAMES = {
    "battle_base",     "battle_unit",     "battle_max",      "plague_base", "plague_unit", "plague_max",
    "famine_base",     "famine_unit",     "famine_max",      "sack_base",   "sack_unit",   "sack_max",
    "ruin_base",       "ruin_unit",       "ruin_max",        "raid_min_dead", "raid_base",   "raid_unit",
    "raid_max",        "ravage_base",     "ravage_unit",
    "ravage_max",      "refuge_base",     "refuge_unit",     "refuge_max",  "blight_radius_1", "blight_radius_2",
    "blight_radius_3", "dark_base",       "dark_unit",       "dark_max",    "horror_base", "horror_unit",
    "horror_max",      "relic_radius",
};

std::int64_t* field_ptr(MarksTuning& t, std::size_t k) noexcept {
    std::int64_t* const fields[MARKS_FIELD_COUNT] = {
        &t.battle_base,     &t.battle_unit,     &t.battle_max,  &t.plague_base, &t.plague_unit, &t.plague_max,
        &t.famine_base,     &t.famine_unit,     &t.famine_max,  &t.sack_base,   &t.sack_unit,   &t.sack_max,
        &t.ruin_base,       &t.ruin_unit,       &t.ruin_max,    &t.raid_min_dead, &t.raid_base,   &t.raid_unit,
        &t.raid_max,        &t.ravage_base,     &t.ravage_unit,
        &t.ravage_max,      &t.refuge_base,     &t.refuge_unit, &t.refuge_max,  &t.blight_radius_1,
        &t.blight_radius_2, &t.blight_radius_3, &t.dark_base,   &t.dark_unit,   &t.dark_max,    &t.horror_base,
        &t.horror_unit,     &t.horror_max,      &t.relic_radius,
    };
    return fields[k];
}

}  // namespace

const std::array<std::string_view, MARKS_FIELD_COUNT>& marks_field_names() noexcept {
    return FIELD_NAMES;
}

std::int64_t marks_field(const MarksTuning& t, std::size_t k) noexcept {
    MarksTuning copy = t;
    return k < MARKS_FIELD_COUNT ? *field_ptr(copy, k) : 0;
}

void set_marks_field(MarksTuning& t, std::size_t k, std::int64_t v) noexcept {
    if (k < MARKS_FIELD_COUNT) {
        *field_ptr(t, k) = v;
    }
}

std::string marks_meta_key(std::size_t k) {
    return std::string(MARKS_META_PREFIX) + std::string(FIELD_NAMES.at(k));
}

MarksTuning marks_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_MARKS_ID);
    if (d == nullptr) {
        fatal("marks: tuning: the content has no definition derive.marks");
    }
    MarksTuning t;
    for (std::size_t k = 0; k < MARKS_FIELD_COUNT; ++k) {
        set_marks_field(t, k, d->record.get_int(FIELD_NAMES[k]));
    }
    return t;
}

std::int64_t isqrt_i64(std::int64_t n) {
    if (n < 0) {
        fatal("isqrt_i64: negative argument");
    }
    return static_cast<std::int64_t>(isqrt_u64(static_cast<std::uint64_t>(n)));
}

std::int64_t mark_radius(std::int64_t base, std::int64_t unit, std::int64_t max, std::int64_t s) {
    if (unit < 1) {
        fatal("mark_radius: unit below 1");
    }
    const std::int64_t q = s > 0 ? s / unit : 0;
    return std::min(max, base + isqrt_i64(q));
}

std::string_view mark_kind_word(std::int64_t kind) noexcept {
    switch (kind) {
        case 1: return "battlefield";
        case 2: return "plague";
        case 3: return "famine";
        case 4: return "sacked";
        case 5: return "ruin";
        case 6: return "ravaged";
        case 7: return "refuge";
        case 8: return "corrupted";
        default: return "";
    }
}

std::string_view mark_source_word(int source) noexcept {
    switch (source) {
        case 1: return "battle";
        case 2: return "plague";
        case 3: return "famine";
        case 4: return "sack";
        case 5: return "ruin";
        case 6: return "raid";
        case 7: return "overrun";
        case 8: return "ravaged land";
        case 9: return "hidden refuge";
        case 10: return "sanctum";
        case 11: return "blight";
        case 12: return "horror's land";
        case 13: return "dark sanctum";
        case 14: return "hold lost";
        case 15: return "cursed relic";
        default: return "";
    }
}

std::vector<MarkIntent> derive_marks(const MarksInput& input, const MarksTuning& t) {
    const MarkFacts facts(input);
    const marks_detail::MarkKinds& k = marks_detail::mark_kinds();
    std::vector<MarkIntent> out;
    const auto point = [&](int source, std::int64_t kind, std::int64_t x, std::int64_t y, std::int64_t year,
                           std::int64_t event, std::int64_t strength, std::int64_t radius, std::int64_t key) {
        const std::int64_t region = facts.region_at(x, y);
        if (region < 0) {
            fail("e" + num(event) + " has no place");
        }
        out.push_back(MarkIntent{db::LandMarkTableRow{0, kind, region, x, y, radius, year, event, strength}, source, key});
    };
    const auto settlement_point = [&](int source, std::int64_t kind, const db::EventRow& e, std::int64_t strength,
                                      std::int64_t radius) {
        const db::SettlementRow* s = marks_detail::by_id(input.settlements, facts.settlement_of(e));
        if (s == nullptr) {
            fail("e" + num(e.id) + " has no place");
        }
        point(source, kind, s->x, s->y, e.year, e.id, strength, radius, 0);
    };
    std::size_t bf = 0;  // battlefields ascend by battle, as events do
    for (const db::EventRow& e : input.events) {
        if (k.is_battle(e.kind)) {  // M1
            while (bf < input.battlefields.size() && input.battlefields[bf].battle < e.id) {
                ++bf;
            }
            if (bf >= input.battlefields.size() || input.battlefields[bf].battle != e.id) {
                fail("e" + num(e.id) + " has no place");
            }
            const std::int64_t dead = facts.value(e, "winner_dead") + facts.value(e, "loser_dead");
            point(SOURCE_M1, MARK_BATTLEFIELD, input.battlefields[bf].x, input.battlefields[bf].y, e.year, e.id, dead,
                  mark_radius(t.battle_base, t.battle_unit, t.battle_max, dead), 0);
        } else if (k.is_plague(e.kind)) {  // M2
            const std::int64_t dead = facts.value(e, "dead");
            if (dead > 0) {
                settlement_point(SOURCE_M2, MARK_PLAGUE, e, dead,
                                 mark_radius(t.plague_base, t.plague_unit, t.plague_max, dead));
            }
        } else if (e.kind == k.famine) {  // M3
            const std::int64_t dead = facts.value(e, "dead");
            if (dead > 0) {
                settlement_point(SOURCE_M3, MARK_FAMINE, e, dead,
                                 mark_radius(t.famine_base, t.famine_unit, t.famine_max, dead));
            }
        } else if (e.kind == k.sacked) {  // M4
            const std::int64_t dead = facts.value(e, "dead");
            settlement_point(SOURCE_M4, MARK_SACKED, e, dead, mark_radius(t.sack_base, t.sack_unit, t.sack_max, dead));
        } else if (e.kind == k.monster_raid) {  // M6
            // P6-06a 3.1: sized by its dead, like a battlefield.
            const std::int64_t dead = facts.value(e, "dead");
            if (dead >= t.raid_min_dead) {
                settlement_point(SOURCE_M6, MARK_RAVAGED, e, dead,
                                 mark_radius(t.raid_base, t.raid_unit, t.raid_max, dead));
            }
        } else if (e.kind == k.settlement_overrun) {  // M7
            const std::int64_t might = facts.might(facts.role_first(e, "monster"));
            settlement_point(SOURCE_M7, MARK_RAVAGED, e, might,
                             mark_radius(t.ravage_base, t.ravage_unit, t.ravage_max, might));
        } else if (e.kind == k.region_renamed) {  // M8, M12
            const std::int64_t rule = facts.value(e, "rule");
            if (rule == 7 || rule == 8) {
                const db::RegionRow* r = marks_detail::by_id(input.regions, e.region);
                if (r == nullptr) {
                    fail("e" + num(e.id) + " has no place");
                }
                const std::int64_t might = facts.might(facts.monster_cause(e.id));
                out.push_back(MarkIntent{db::LandMarkTableRow{0, rule == 7 ? MARK_RAVAGED : MARK_CORRUPTED, r->id,
                                                              r->seed_x, r->seed_y, 0, e.year, e.id, might},
                                         rule == 7 ? SOURCE_M8 : SOURCE_M12, 0});
            }
        } else if (e.kind == k.refuge_hidden) {  // M9
            // P6-06a 3.1 (K-R1): years stood, max(1, end - year), the end
            // the town's ruin or E, the measure of M10 and M13.
            const db::SettlementRow* s = marks_detail::by_id(input.settlements, facts.settlement_of(e));
            if (s == nullptr) {
                fail("e" + num(e.id) + " has no place");
            }
            const std::int64_t years = std::max<std::int64_t>(1, s->ruined_year.value_or(input.end_year) - e.year);
            settlement_point(SOURCE_M9, MARK_REFUGE, e, years,
                             mark_radius(t.refuge_base, t.refuge_unit, t.refuge_max, years));
        } else if (e.kind == k.blight) {  // M11
            const db::SiteRow* s = marks_detail::by_id(input.sites, facts.role_first(e, "site"));
            if (s == nullptr) {
                fail("e" + num(e.id) + " has no place");
            }
            const std::int64_t strength = facts.value(e, "strength");
            if (strength < 1 || strength > 3) {
                fail("e" + num(e.id) + " has blight strength " + num(strength) + ", not 1 to 3");
            }
            const std::int64_t radius =
                strength == 1 ? t.blight_radius_1 : (strength == 2 ? t.blight_radius_2 : t.blight_radius_3);
            point(SOURCE_M11, MARK_CORRUPTED, s->x, s->y, e.year, e.id, strength, radius, 0);
        } else if (e.kind == k.hold_lost) {  // M14
            const std::int64_t might = facts.might(facts.role_first(e, "monster"));
            settlement_point(SOURCE_M14, MARK_CORRUPTED, e, might,
                             mark_radius(t.horror_base, t.horror_unit, t.horror_max, might));
        }
    }
    for (const db::SettlementRow& s : input.settlements) {  // M5
        if (!s.ruined_year) {
            continue;
        }
        if (s.ruin_event == 0) {
            fail("settlement t" + num(s.id) + " has no ruin event");
        }
        const std::int64_t peak = facts.peak(s);
        point(SOURCE_M5, MARK_RUIN, s.x, s.y, *s.ruined_year, s.ruin_event, peak,
              mark_radius(t.ruin_base, t.ruin_unit, t.ruin_max, peak), s.id);
    }
    for (const db::SiteRow& s : input.sites) {  // M10, M13
        if (s.kind != 7) {
            continue;
        }
        const db::EventRow* e = facts.event(s.origin_event);
        const std::int64_t god = e != nullptr ? facts.role_first(*e, "god") : 0;
        if (god == 0) {
            fail("sanctum s" + num(s.id) + " has no god");
        }
        const std::int64_t span = std::max<std::int64_t>(1, s.ended_year.value_or(input.end_year) - s.origin_year);
        const bool dark = facts.camp(god) == 2;
        point(dark ? SOURCE_M13 : SOURCE_M10, dark ? MARK_CORRUPTED : MARK_REFUGE, s.x, s.y, s.origin_year,
              s.origin_event, span,
              dark ? mark_radius(t.dark_base, t.dark_unit, t.dark_max, span)
                   : mark_radius(t.refuge_base, t.refuge_unit, t.refuge_max, span),
              s.id);
    }
    for (const db::ArtifactHoldingRow& h : input.artifact_holdings) {  // M15, ascending (artifact, seq)
        if (h.to_year || h.state != 4 || !facts.inside(h.x, h.y)) {
            continue;
        }
        const db::ArtifactRow* a = marks_detail::by_id(input.artifacts, h.artifact);
        if (a == nullptr || !facts.evil(*a)) {
            continue;
        }
        point(SOURCE_M15, MARK_CORRUPTED, h.x, h.y, h.from_year, h.event, 0, t.relic_radius, a->id);
    }
    // 5: ascending (event, kind, key), numbered 1, 2, ...
    std::stable_sort(out.begin(), out.end(), [](const MarkIntent& a, const MarkIntent& b) {
        return std::make_tuple(a.row.event, a.row.kind, a.key) < std::make_tuple(b.row.event, b.row.kind, b.key);
    });
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i].row.id = static_cast<std::int64_t>(i) + 1;
        if (i > 0 && std::make_tuple(out[i - 1].row.event, out[i - 1].row.kind, out[i - 1].key) ==
                         std::make_tuple(out[i].row.event, out[i].row.kind, out[i].key)) {
            fail("two marks share e" + num(out[i].row.event) + ", kind " + num(out[i].row.kind) + " and key " +
                 num(out[i].key));
        }
    }
    return out;
}

MarksHistoryRows marks_history_rows(const history::LoadedHistory& history) {
    MarksHistoryRows out;
    for (const history::HistoryView::Event& e : history.view.events()) {
        out.events.push_back(e.row);
        for (const db::EventParticipantRow& p : e.participants) {
            out.event_participants.push_back(p);
        }
        for (std::size_t k = 0; k < e.values.size(); ++k) {
            out.event_values.push_back(db::EventValueRow{e.row.id, static_cast<std::int64_t>(k) + 1, e.values[k]});
        }
        std::vector<std::int64_t> causes = e.causes;
        std::stable_sort(causes.begin(), causes.end());
        for (const std::int64_t c : causes) {
            out.event_causes.push_back(db::EventCauseRow{e.row.id, c});
        }
    }
    return out;
}

MarksInput marks_input_of(const history::LoadedHistory& history, const MarksHistoryRows& rows, std::int32_t n) {
    MarksInput in;
    in.n = n;
    in.end_year = history.tables.end_year;
    in.events = rows.events;
    in.event_participants = rows.event_participants;
    in.event_values = rows.event_values;
    in.event_causes = rows.event_causes;
    in.settlements = history.tables.settlements;
    in.census = history.tables.census;
    in.sites = history.tables.sites;
    in.monsters = history.tables.monsters;
    in.monster_kinds = history.tables.monster_kinds;
    in.artifacts = history.tables.artifacts;
    in.artifact_holdings = history.tables.artifact_holdings;
    in.gods = history.tables.gods;
    return in;
}

}  // namespace worldgen::derive

namespace worldgen::stages {

namespace {

std::vector<std::int64_t> layer_values(const StageContext& context, std::string_view name) {
    const db::LayerGrid& g = context.layer(name);
    std::vector<std::int64_t> out;
    std::visit(
        [&out](const auto& v) {
            out.reserve(v.size());
            for (const auto x : v) {
                out.push_back(static_cast<std::int64_t>(x));
            }
        },
        g.values);
    return out;
}

}  // namespace

void run_marks(StageContext& context) {
    if (context.regions().empty()) {
        derive::marks_detail::fail("input precondition: no region rows");
    }
    const derive::MarksTuning t = derive::marks_tuning_from(context.content());
    const std::vector<std::int64_t> region = layer_values(context, "region");
    // P6-04's battlefields, from the derived rows of the same run: the
    // battlefield of battle b is the kind-11 row whose origin event is b
    // (P6-04 5.1, one per battle; SiteIndex::battlefield_of on a loaded world).
    std::vector<derive::BattlefieldCell> fields;
    for (const db::DerivedSiteRow& d : context.derived_sites()) {
        if (d.kind == 11) {
            fields.push_back(derive::BattlefieldCell{d.origin_event, d.x, d.y});
        }
    }
    std::stable_sort(fields.begin(), fields.end(), [](const derive::BattlefieldCell& a, const derive::BattlefieldCell& b) {
        return a.battle < b.battle;
    });
    derive::MarksInput in;
    in.n = static_cast<std::int32_t>(context.map_size());
    // E: the history's end year. meta.history_end_year is written from
    // param.history_span and the reader refuses a world where they differ
    // (P3-04 9.4), so the span is the same value the reader takes from the
    // history tables (impl notes).
    in.end_year = context.history_params().span;
    in.region_layer = region;
    in.regions = context.regions();
    in.events = context.events();
    in.event_participants = context.event_participants();
    in.event_values = context.event_values();
    in.event_causes = context.event_causes();
    in.settlements = context.settlements();
    in.census = context.settlement_census();
    in.sites = context.sites();
    in.monsters = context.monsters();
    in.monster_kinds = context.monster_kinds();
    in.artifacts = context.artifacts();
    in.artifact_holdings = context.artifact_holdings();
    in.gods = context.gods();
    in.battlefields = fields;
    const std::vector<derive::MarkIntent> marks = derive::derive_marks(in, t);
    for (const derive::MarkIntent& m : marks) {
        context.write_land_mark(m.row);
    }
    for (std::size_t k = 0; k < derive::MARKS_FIELD_COUNT; ++k) {
        context.set_meta_integer(derive::marks_meta_key(k), derive::marks_field(t, k));
    }
}

}  // namespace worldgen::stages
