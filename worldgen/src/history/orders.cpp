// The knightly orders (spec docs/specs/fa-04-knightly-orders.md 3 to 9):
// the scan of new events, founding, seats, the fall of the served realm, the
// loss of a seat, fighting beside the realm, masters and chapters.
//
// The open chapter rows are mirrored in chapters_, the open seats in seats_,
// so no loop runs over State::relations(); keys are copied before a relation
// is closed. Loops over civilizations and settlements run by id up to a
// count taken before the loop (P3-04 6.9); loops over orders run over ids
// copied first.

#include "worldgen/history/orders.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "chance.hpp"
#include "conflict_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/history/artifacts.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/figures.hpp"
#include "worldgen/history/monsters.hpp"
#include "worldgen/history/pantheon.hpp"
#include "worldgen/history/peoples.hpp"

namespace worldgen::history {

using namespace conflict_detail;

namespace {

// T6 only for the last year E - 1 (3.2).
constexpr std::array<Step, 3> STEPS = {Step::t4, Step::t6, Step::q4};

// The streams of 11.1 (153 to 158), index into keys_.
enum OrderStream : std::size_t { FOUND = 0, NAME, SEAT_NAME, FATE, MASTER, CHAPTER };
constexpr std::array<std::string_view, 6> STREAM_NAMES = {
    streams::hist_orders_found, streams::hist_orders_name,   streams::hist_orders_seat_name,
    streams::hist_orders_fate,  streams::hist_orders_master, streams::hist_orders_chapter,
};

constexpr std::int64_t FACTION_TYPE = static_cast<std::int64_t>(EntityType::faction);
constexpr std::int64_t CIV_TYPE = static_cast<std::int64_t>(EntityType::civilization);
constexpr std::int64_t GOD_TYPE = static_cast<std::int64_t>(EntityType::god);
constexpr std::int64_t SETTLEMENT_TYPE = static_cast<std::int64_t>(EntityType::settlement);
constexpr std::int64_t SITE_TYPE = static_cast<std::int64_t>(EntityType::site);
constexpr std::int64_t ARTIFACT_TYPE = static_cast<std::int64_t>(EntityType::artifact);

constexpr std::int64_t SEAT_KIND = 9;            // site.kind of an order seat
constexpr std::int64_t ABANDONED = 7, TAKEN = 9;  // site.ending
constexpr std::int64_t RULER_FIT = 0, HERO_FIT = 1, CHAMPION_FIT = 2;
constexpr std::int64_t HERO_ROLE = 4, CHAMPION_ROLE = 6;
constexpr std::int64_t ALIVE = 1, IN_EXILE_STATUS = 2;

RelationKey order_key(std::int64_t o, std::int64_t b_type, std::int64_t b, std::string_view kind) {
    return RelationKey{FACTION_TYPE, o, b_type, b, std::string(kind)};
}

Participant order_role(std::int64_t o) {
    return Participant{"order", EntityType::faction, o};
}

std::int64_t charge_index(std::string_view word) {
    const std::span<const std::string_view> w = data::order_charge_words();
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (w[i] == word) {
            return static_cast<std::int64_t>(i);
        }
    }
    fail("history: orders: charge '" + std::string(word) + "' is unknown");
}

std::int64_t fit_code(std::string_view word) {
    const std::span<const std::string_view> w = data::order_founder_words();
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (w[i] == word) {
            return static_cast<std::int64_t>(i);
        }
    }
    fail("history: orders: founder '" + std::string(word) + "' is unknown");
}

std::vector<std::string> strings_of(const data::Value& v) {
    std::vector<std::string> out;
    for (const data::Value& x : v.as_array()) {
        out.push_back(x.as_string());
    }
    return out;
}

std::vector<std::int64_t> sorted_unique(std::vector<std::int64_t> v) {
    v.erase(std::remove(v.begin(), v.end(), std::int64_t{0}), v.end());
    std::stable_sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

// FA-04a 3.3: the settlement.ending code of a settlement whose ruin event is `ruin` (5 when 0), as the engine
// writes the column (P5-02 8.3).
std::int64_t ruin_code(const StepContext& ctx, std::int64_t ruin) {
    if (ruin == 0) {
        return 5;
    }
    std::vector<std::string_view> kinds;
    for (const std::int64_t c : ctx.event_causes(ruin)) {
        kinds.push_back(ctx.event_kind(c));
    }
    return settlement_ending_code(ctx.event_kind(ruin), kinds);
}

bool is_battle(std::string_view k) {
    return k == "battle" || k == "battle_at_pass" || k == "allied_battle" || k == "battle_led";
}

}  // namespace

// --- Data (11.3, 11.4) ------------------------------------------------------------------------------------

OrdersTuning orders_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::HISTORY_KIND, data::HISTORY_ORDERS_ID);
    if (d == nullptr) {
        fail("history: tuning: the content has no definition history.orders");
    }
    const data::Record& r = d->record;
    OrdersTuning t;
    t.enabled = r.get_int("enabled");
    t.open_permille = r.get_int("open_permille");
    t.close_permille = r.get_int("close_permille");
    t.great_war_battles = r.get_int("great_war_battles");
    t.great_war_years = r.get_int("great_war_years");
    const data::Record& fp = r.get_record("found_permille");
    const data::Record& fo = r.get_record("founders");
    const data::Record& em = r.get_record("emblems");
    for (const std::string_view w : data::order_charge_words()) {
        const auto i = static_cast<std::size_t>(charge_index(w));
        t.found_permille[i] = fp.get_int(w);
        t.founders[i].clear();
        for (const data::Value& x : fo.get_array(w)) {
            t.founders[i].push_back(fit_code(x.as_string()));
        }
        t.emblems[i].clear();
        for (const data::Value& x : em.get_array(w)) {
            t.emblems[i].push_back(x.as_string());
        }
    }
    t.realm_orders_max = r.get_int("realm_orders_max");
    t.world_orders_max = r.get_int("world_orders_max");
    t.seat_spacing = r.get_int("seat_spacing");
    const data::Record& fate = r.get_record("fate");
    t.fate_watch = fate.get_int("watch");
    t.fate_exile = fate.get_int("exile");
    t.fate_end = fate.get_int("end");
    t.master_permille = r.get_int("master_permille");
    t.chapter_permille = r.get_int("chapter_permille");
    t.chapter_max = r.get_int("chapter_max");
    t.battle_permille = r.get_int("battle_permille");  // FA-04a 7.1
    t.seat_battle_permille = r.get_int("seat_battle_permille");
    t.master_battle_permille = r.get_int("master_battle_permille");
    t.side_battle_max = r.get_int("side_battle_max");
    t.late_window = r.get_int("late_window");        // FA-05 10 (C1)
    t.hunt_seat_only = r.get_int("hunt_seat_only");  // FA-05 11 (C2)
    for (const data::Value& x : r.get_array("default_forms")) {
        t.default_forms.push_back(x.as_string());
    }
    for (const data::Value& x : r.get_array("default_holy_forms")) {
        t.default_holy_forms.push_back(x.as_string());
    }
    for (const data::Value& x : r.get_array("default_seat_forms")) {
        t.default_seat_forms.push_back(x.as_string());
    }
    return t;
}

std::vector<OrderCultureForms> order_culture_forms_from(const data::ContentSet& content) {
    std::vector<OrderCultureForms> out;
    const data::KindContent* cultures = content.find_kind(data::CULTURE_KIND);
    if (cultures == nullptr) {
        return out;
    }
    for (const data::Definition& d : cultures->definitions) {  // canonical id order
        const data::Record& naming = d.record.get_record("naming");
        OrderCultureForms f;
        f.culture = d.id;
        if (const data::Value* v = naming.find("order_forms")) {
            f.forms = strings_of(*v);
        }
        if (const data::Value* v = naming.find("order_holy_forms")) {
            f.holy_forms = strings_of(*v);
        }
        if (const data::Value* v = naming.find("order_seat_forms")) {
            f.seat_forms = strings_of(*v);
        }
        out.push_back(std::move(f));
    }
    return out;
}

// --- The subsystem ---------------------------------------------------------------------------------------

OrdersSubsystem::OrdersSubsystem(PeoplesSubsystem& peoples, const data::ContentSet& content)
    : peoples_(peoples), tuning_(orders_tuning_from(content)), forms_(order_culture_forms_from(content)) {}

// FA-04a 5: the seam applies the data check of FA-04 11.3 that refuses `ruler` among the hunt's founders, with
// its message, so no path reaches hunt_founder's loop with the ruler fit.
OrdersSubsystem::OrdersSubsystem(PeoplesSubsystem& peoples, OrdersTuning tuning, std::vector<OrderCultureForms> forms)
    : peoples_(peoples), tuning_(std::move(tuning)), forms_(std::move(forms)) {
    for (const std::int64_t fit : tuning_.founders[static_cast<std::size_t>(HUNT_ORDER - 1)]) {
        if (fit == RULER_FIT) {
            fail("history: orders: orders founders hunt word ruler is unknown");
        }
    }
}

std::span<const Step> OrdersSubsystem::steps() const {
    return STEPS;
}

void OrdersSubsystem::prepare(const StepContext& ctx) {
    if (prepared_) {
        return;
    }
    prepared_ = true;
    const HistoryInputs& in = ctx.inputs();
    for (std::size_t i = 0; i < STREAM_NAMES.size(); ++i) {
        keys_[i] = stream_key(in.seed, STREAM_NAMES[i]);
    }
    end_year_ = in.params.span;
    y_open_ = floor_div(checked_mul(end_year_, tuning_.open_permille), 1000);
    y_close_ = floor_div(checked_mul(end_year_, tuning_.close_permille), 1000);
    for (const db::RaceRow& row : in.races) {  // FA-05 10
        if (row.awakening_year) {
            awakening_[row.id] = *row.awakening_year;
        }
    }
    for (const db::CultureRow& row : in.cultures) {  // id order
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (forms_[i].culture == row.key) {
                culture_forms_[row.id] = i;
                break;
            }
        }
    }
}

void OrdersSubsystem::require_seams() const {
    if (figures_ == nullptr) {
        fail("history: orders: the figures are not set");
    }
    if (pantheon_ == nullptr) {
        fail("history: orders: the pantheon is not set");
    }
    if (sites_ == nullptr) {
        fail("history: orders: the sites are not set");
    }
}

bool OrdersSubsystem::live(const StepContext& ctx, std::int64_t civ) const {
    if (civ < 1 || civ > civ_count(ctx.state())) {
        return false;
    }
    const Civilization& c = ctx.state().civ(civ);
    return !c.ended_year && ctx.visible(c);
}

bool OrdersSubsystem::budget(const StepContext& ctx, std::int64_t civ) const {
    return ctx.step() != Step::q4 || ctx.quiet_events_left(civ) > 0;
}

std::int64_t OrdersSubsystem::over_step(const StepContext& ctx, std::int64_t p) const {
    return ctx.step() == Step::q4 ? std::min<std::int64_t>(1000, checked_mul(p, ctx.years())) : p;
}

// 1: a standing visible settlement of civ with no open seat.
bool OrdersSubsystem::free_town(const StepContext& ctx, std::int64_t settlement, std::int64_t civ) const {
    if (settlement < 1 || settlement > settlement_count(ctx.state())) {
        return false;
    }
    const Settlement& s = ctx.state().settlement(settlement);
    return standing(s) && ctx.visible(s) && s.owner_civ == civ && seat_towns_.count(settlement) == 0;
}

// cap(c) as FA-03 F-I4: the capital when standing, visible and owned by c; 0 otherwise.
std::int64_t OrdersSubsystem::cap_of(const StepContext& ctx, std::int64_t civ) const {
    if (civ < 1 || civ > civ_count(ctx.state())) {
        return 0;
    }
    const std::int64_t cap = ctx.state().civ(civ).capital;
    if (cap == 0) {
        return 0;
    }
    const Settlement& s = ctx.state().settlement(cap);
    return standing(s) && ctx.visible(s) && s.owner_civ == civ ? cap : 0;
}

// The most populous free town of civ (in `region` when not 0), smallest id at a tie; 0 none.
std::int64_t OrdersSubsystem::most_populous_free(const StepContext& ctx, std::int64_t civ,
                                                 std::int64_t region) const {
    const State& state = ctx.state();
    const std::int64_t ns = settlement_count(state);
    std::int64_t best = 0, best_pop = -1;
    for (std::int64_t id = 1; id <= ns; ++id) {
        const Settlement& s = state.settlement(id);
        if ((region == 0 || s.region == region) && free_town(ctx, id, civ) && s.population > best_pop) {
            best = id;
            best_pop = s.population;
        }
    }
    return best;
}

// 4.4: the sum of the populations of civ's standing visible settlements.
std::int64_t OrdersSubsystem::population(const StepContext& ctx, std::int64_t civ) const {
    const State& state = ctx.state();
    const std::int64_t ns = settlement_count(state);
    std::int64_t pop = 0;
    for (std::int64_t id = 1; id <= ns; ++id) {
        const Settlement& s = state.settlement(id);
        if (s.owner_civ == civ && standing(s) && ctx.visible(s)) {
            pop = checked_add(pop, s.population);
        }
    }
    return pop;
}

std::int64_t OrdersSubsystem::master_of(std::int64_t o) const {
    const auto m = masters_.find(o);
    if (m == masters_.end() || m->second == 0) {
        return 0;
    }
    return figures_->brief(m->second).alive ? m->second : 0;
}

bool OrdersSubsystem::is_master(std::int64_t f) const {
    for (const auto& [id, o] : orders_) {
        if (o.state != DISBANDED && master_of(id) == f) {
            return true;
        }
    }
    return false;
}

std::int64_t OrdersSubsystem::serving_count(std::int64_t civ) const {
    std::int64_t n = 0;
    for (const auto& [id, o] : orders_) {
        (void)id;
        n += o.state != DISBANDED && o.serves == civ ? 1 : 0;
    }
    return n;
}

OrdersSubsystem::Place OrdersSubsystem::town_place(const StepContext& ctx, std::int64_t settlement) const {
    const Settlement& s = ctx.state().settlement(settlement);
    return Place{settlement, s.region, s.x, s.y};
}

// FA-04a 3.4: a town of civ is exposed when its region or a neighbour of it is owned by a civilization e such
// that an open war of wars() has civ and e as its two principals. No conflict set: never exposed.
// FA-05 10 (C1): a civilization's founding window. With late_window 1 and A = its race's awakening year after the
// world's Y_open: [A + (E - A) open_permille / 1000, A + (E - A) close_permille / 1000); else the world's window.
std::pair<std::int64_t, std::int64_t> OrdersSubsystem::window_of(const StepContext& ctx, std::int64_t civ) const {
    if (tuning_.late_window == 1 && civ != 0) {
        const auto it = awakening_.find(ctx.state().civ(civ).race);
        if (it != awakening_.end() && it->second > y_open_) {
            const std::int64_t a = it->second;
            const std::int64_t span = end_year_ - a;
            return {a + floor_div(checked_mul(span, tuning_.open_permille), 1000),
                    a + floor_div(checked_mul(span, tuning_.close_permille), 1000)};
        }
    }
    return {y_open_, y_close_};
}

// FA-05 7 item 11 (FA-04a audit A4): the foe set is computed once per new_seat_place by foes_of.
std::set<std::int64_t> OrdersSubsystem::foes_of(std::int64_t civ) const {
    std::set<std::int64_t> foes;
    if (conflict_ == nullptr) {
        return foes;
    }
    for (const ConflictWar& w : conflict_->wars()) {
        if (w.open && (w.attacker == civ || w.defender == civ)) {
            foes.insert(w.attacker == civ ? w.defender : w.attacker);
        }
    }
    return foes;
}

bool OrdersSubsystem::exposed(const StepContext& ctx, std::int64_t settlement, const std::set<std::int64_t>& foes) const {
    if (foes.empty()) {
        return false;
    }
    const std::int64_t r = ctx.state().settlement(settlement).region;
    const auto foe_owned = [&](std::int64_t region) {
        const std::int64_t owner = ctx.state().region(region).owner;
        return owner != 0 && foes.count(owner) != 0;
    };
    if (foe_owned(r)) {
        return true;
    }
    if (ctx.geo().has_region(r)) {
        for (const GeoView::Neighbour& nb : ctx.geo().region(r).neighbours) {
            if (foe_owned(nb.region)) {
                return true;
            }
        }
    }
    return false;
}

// 5.2 as amended by FA-04a 3.4: cap(r) when a free town not exposed; else the most populous free town of r not
// exposed (smallest id at a tie); else cap(r) when a free town; else the most populous free town of r; else none.
std::optional<OrdersSubsystem::Place> OrdersSubsystem::new_seat_place(const StepContext& ctx,
                                                                      std::int64_t civ) const {
    const std::int64_t cap = cap_of(ctx, civ);
    const bool cap_free = cap != 0 && free_town(ctx, cap, civ);
    const std::set<std::int64_t> foes = foes_of(civ);
    std::int64_t u = 0;
    if (cap_free && !exposed(ctx, cap, foes)) {
        u = cap;
    }
    if (u == 0) {
        const State& state = ctx.state();
        const std::int64_t ns = settlement_count(state);
        std::int64_t best_pop = -1;
        for (std::int64_t id = 1; id <= ns; ++id) {
            const Settlement& s = state.settlement(id);
            if (free_town(ctx, id, civ) && s.population > best_pop && !exposed(ctx, id, foes)) {
                u = id;
                best_pop = s.population;
            }
        }
    }
    if (u == 0) {
        u = cap_free ? cap : most_populous_free(ctx, civ, 0);
    }
    if (u == 0) {
        return std::nullopt;
    }
    return town_place(ctx, u);
}

// FA-04a 1.2 item 4: the battle's region is the seat's region or a neighbour of it.
bool OrdersSubsystem::near_region(const StepContext& ctx, std::int64_t br, std::int64_t r) const {
    if (br == r) {
        return true;
    }
    if (ctx.geo().has_region(br)) {
        for (const GeoView::Neighbour& nb : ctx.geo().region(br).neighbours) {
            if (nb.region == r) {
                return true;
            }
        }
    }
    return false;
}

// FA-04a 1.2: the orders fighting beside principal c in a battle in region R (no draw).
std::vector<OrderTerm> OrdersSubsystem::battle_terms(const StepContext& ctx, std::int64_t c, std::int64_t R) const {
    std::vector<OrderTerm> out;
    if (tuning_.enabled == 0 || tuning_.side_battle_max == 0 || figures_ == nullptr || sites_ == nullptr) {
        return out;
    }
    for (const auto& [id, o] : orders_) {  // ascending faction id
        if ((o.state != SERVING && o.state != IN_EXILE) || o.serves != c || o.created_serial >= ctx.serial()) {
            continue;
        }
        const std::optional<MonstersSubsystem::SiteBrief> seat = sites_->site_brief(o.seat);
        if (!seat || !seat->open) {
            continue;
        }
        bool held = false;
        if (seat->settlement != 0) {
            const Settlement& u = ctx.state().settlement(seat->settlement);
            held = standing(u) && u.owner_civ == c;
        } else {
            held = ctx.state().region(seat->region).owner == c;
        }
        if (!held || !near_region(ctx, R, seat->region)) {
            continue;
        }
        // FA-05 11 (C2): a hunt order fights only in its seat's own region.
        if (o.charge == HUNT_ORDER && tuning_.hunt_seat_only == 1 && R != seat->region) {
            continue;
        }
        const bool at_seat = R == seat->region;
        const std::int64_t m = master_of(id);
        const bool master = m != 0 && figures_->standing(m).status == ALIVE;
        const std::int64_t b = checked_add(checked_add(tuning_.battle_permille, at_seat ? tuning_.seat_battle_permille : 0),
                                           master ? tuning_.master_battle_permille : 0);
        if (b == 0) {
            continue;
        }
        out.push_back(OrderTerm{id, b, o.serves_event, at_seat});
    }
    return out;
}

void OrdersSubsystem::touch(std::int64_t o, std::int64_t event) {
    Order& x = orders_.at(o);
    x.last_event = std::max(x.last_event, event);
}

// --- The run (3.2) ----------------------------------------------------------------------------------------

void OrdersSubsystem::run(StepContext& ctx) {
    if (tuning_.enabled == 0) {
        return;
    }
    prepare(ctx);
    require_seams();
    if (ctx.step() == Step::t6) {
        // FA-05 1 (H1): step 5 runs in T6 of every tick year, after conflict's T6, so each 137 has its battle's
        // year. In E - 1, steps 1 to 4 run first, then 5, then the record founding (FA-04 4.4).
        if (ctx.year() == end_year_ - 1 && !swept_) {
            swept_ = true;
            scan(ctx);
            chapter_closings(ctx);
            fallen(ctx, true);
            seats_lost(ctx);
            fought(ctx);
            if (stats_.founded == 0) {
                record_founding(ctx);
            }
            return;
        }
        fought(ctx);
        return;
    }
    scan(ctx);
    chapter_closings(ctx);
    fallen(ctx, false);
    seats_lost(ctx);
    masters(ctx);
    chapters(ctx);
    foundings(ctx);
    if (stats_.founded == 0 && ctx.year() >= y_close_) {
        record_founding(ctx);
    }
}

// --- 3.3 The scan -------------------------------------------------------------------------------------------

void OrdersSubsystem::scan(const StepContext& ctx) {
    entries_.clear();
    const std::int64_t last = ctx.last_event_id();
    for (std::int64_t e = scanned_ + 1; e <= last; ++e) {
        const std::string_view k = ctx.event_kind(e);
        const std::int64_t year = ctx.event_year(e);
        const bool kept = year >= y_open_;
        if (is_battle(k)) {
            const std::int64_t pass = k == "battle" ? 0 : ctx.event_value(e, "pass");
            if (kept && pass > 0) {
                Entry x;
                x.event = e;
                x.civ = ctx.event_participant(e, "winner");
                x.charge = PASS_ORDER;
                x.region = ctx.event_region(e);
                entries_.push_back(x);
            }
            continue;
        }
        if (!kept) {
            continue;
        }
        if (k == "peace" || k == "truce" || k == "war_won") {
            if (conflict_ == nullptr) {
                continue;
            }
            const std::vector<ConflictWar>& wars = conflict_->wars();
            for (std::size_t i = 0; i < wars.size(); ++i) {
                const ConflictWar& w = wars[i];
                if (w.end_event != e) {
                    continue;
                }
                const bool great = checked_add(w.won[0], w.won[1]) >= tuning_.great_war_battles ||
                                   year - w.start >= tuning_.great_war_years;
                if (great) {
                    for (const std::int64_t c : {w.attacker, w.defender}) {
                        Entry x;
                        x.event = e;
                        x.civ = c;
                        x.charge = BORDER_ORDER;
                        x.war = static_cast<std::int64_t>(i) + 1;
                        x.foe = c == w.attacker ? w.defender : w.attacker;
                        entries_.push_back(x);
                    }
                }
                break;
            }
        } else if (k == "divine_champion" || k == "divine_mark" || k == "cult_adopted") {
            if (k == "divine_mark" && ctx.event_value(e, "profane") != 0) {
                continue;
            }
            Entry x;
            x.event = e;
            x.civ = ctx.event_participant(e, "civilization");
            x.charge = HOLY_ORDER;
            x.god = ctx.event_participant(e, k == "cult_adopted" ? "god" : "actor");
            x.site = k == "divine_champion" ? 0 : ctx.event_participant(e, "site");
            entries_.push_back(x);
        } else if (k == "deep_sealed" || k == "warren_sealed") {
            Entry x;
            x.event = e;
            x.civ = ctx.event_participant(e, "civilization");
            x.charge = HORROR_ORDER;
            x.lair = ctx.event_participant(e, "lair");
            x.settlement = ctx.event_settlement(e);
            entries_.push_back(x);
        } else if (k == "artifact_made") {
            if (artifacts_ == nullptr) {
                continue;
            }
            const std::int64_t a = ctx.event_participant(e, "artifact");
            const std::int64_t cls = artifacts_->artifact_class(a);
            if (cls != 3 && cls != 4) {
                continue;
            }
            Entry x;
            x.event = e;
            x.civ = ctx.event_participant(e, "civilization");
            x.charge = RELIC_ORDER;
            x.artifact = a;
            entries_.push_back(x);
        } else if (k == "monster_slain_by_hero") {
            // r2 4.1: a monster slain by the realm's hero or champion; the slayer realm, its hero and the monster.
            Entry x;
            x.event = e;
            x.civ = ctx.event_participant(e, "slayer");
            x.charge = HUNT_ORDER;
            x.slayer = ctx.event_participant(e, "hero");
            x.monster = ctx.event_participant(e, "monster");
            entries_.push_back(x);
        }
    }
    scanned_ = last;
    // FA-05 10 (C1), amending FA-04 4.1: an event gives an entry only when its year is at least Y_open(c). With
    // late_window 0 every Y_open(c) is the world's, which the scan above already applied.
    if (tuning_.late_window == 1) {
        std::vector<Entry> kept;
        for (const Entry& x : entries_) {
            if (ctx.event_year(x.event) >= window_of(ctx, x.civ).first) {
                kept.push_back(x);
            }
        }
        entries_ = std::move(kept);
    }
    stats_.occasions += static_cast<std::int64_t>(entries_.size());
}

// --- 4. Founding --------------------------------------------------------------------------------------------

// 2.2: the first candidate of the charge's founder list for civ (no draw).
std::optional<OrdersSubsystem::Founder> OrdersSubsystem::founder_for(const StepContext& ctx, std::int64_t charge,
                                                                     std::int64_t civ) const {
    for (const std::int64_t fit : tuning_.founders[static_cast<std::size_t>(charge - 1)]) {
        if (fit == RULER_FIT) {
            // Reading I-22: a reign that began later in a quiet step than the step's year cannot found at it.
            const FigureView::ReignBrief rb = figures_->reign_brief(civ);
            if (rb.number == 0 || rb.start > ctx.year()) {
                continue;
            }
            const std::int64_t f = figures_->ruler_figure(civ);
            if (f != 0) {
                return Founder{f, RULER_FIT, false};
            }
            return Founder{figures_->next_figure_id(), RULER_FIT, true};
        }
        const std::int64_t f = fit == HERO_FIT ? figures_->realm_hero(civ) : figures_->champion_of(civ);
        if (!fit_ok(f, fit)) {
            continue;
        }
        return Founder{f, fit, false};
    }
    return std::nullopt;
}

// 2.2 rows 1 and 2: a hero (role 4) or champion (role 6) of standing status 1, not bearer_corrupted, and master of
// no order not ended.
bool OrdersSubsystem::fit_ok(std::int64_t f, std::int64_t fit) const {
    if (f == 0) {
        return false;
    }
    const FigureView::Standing st = figures_->standing(f);
    const std::int64_t role = fit == HERO_FIT ? HERO_ROLE : CHAMPION_ROLE;
    return st.role == role && st.status == ALIVE && !st.bearer_corrupted && !is_master(f);
}

// 2.2 "Charge 6" (r2): the only possible founder is the 88's slayer H, as the realm's hero (fit 1) or its champion
// (fit 2) at the pass, in the order of founders.hunt, alive by brief and passing that row's tests (no draw).
std::optional<OrdersSubsystem::Founder> OrdersSubsystem::hunt_founder(const Entry& x) const {
    const std::int64_t h = x.slayer;
    if (h == 0 || !figures_->brief(h).alive) {
        return std::nullopt;
    }
    for (const std::int64_t fit : tuning_.founders[static_cast<std::size_t>(HUNT_ORDER - 1)]) {
        const std::int64_t now = fit == HERO_FIT       ? figures_->realm_hero(x.civ)
                                 : fit == CHAMPION_FIT ? figures_->champion_of(x.civ)
                                                       : 0;  // a ruler never founds a hunt order (11.3)
        if (now == h && fit_ok(h, fit)) {
            return Founder{h, fit, false};
        }
    }
    return std::nullopt;
}

// 5.1: the seat place at a founding.
std::optional<OrdersSubsystem::Place> OrdersSubsystem::seat_place(const StepContext& ctx, const Entry& x) const {
    const std::int64_t c = x.civ;
    const auto cap_free = [&]() -> std::int64_t {
        const std::int64_t u = cap_of(ctx, c);
        return u != 0 && free_town(ctx, u, c) ? u : 0;
    };
    std::int64_t u = 0;
    switch (x.charge) {
        case BORDER_ORDER: {
            if (x.war != 0 && conflict_ != nullptr) {
                const std::vector<std::int64_t> fought =
                    conflict_->wars()[static_cast<std::size_t>(x.war - 1)].fought;  // ascending
                for (const std::int64_t r : fought) {
                    if (ctx.state().region(r).owner != c) {
                        continue;
                    }
                    u = most_populous_free(ctx, c, r);
                    if (u != 0) {
                        break;
                    }
                }
            }
            if (u == 0) {
                u = cap_free();
            }
            if (u == 0) {
                u = most_populous_free(ctx, c, 0);  // also for the record founding with no war (4.4, reading R-T8)
            }
            break;
        }
        case PASS_ORDER: {
            const std::int64_t r = x.region;
            if (r == 0 || ctx.state().region(r).owner != c) {
                return std::nullopt;
            }
            // Reading O-R9 (I-2): the pass's col cell is not among the history inputs; the region's highest free
            // cell kept more than seat_spacing from every open seat.
            std::vector<MonstersSubsystem::HeightCell> avoid;
            for (const auto& [site, order] : seats_) {
                (void)order;
                if (const std::optional<MonstersSubsystem::SiteBrief> b = sites_->site_brief(site)) {
                    avoid.push_back(MonstersSubsystem::HeightCell{b->x, b->y});
                }
            }
            const std::optional<MonstersSubsystem::HeightCell> cell =
                sites_->height_cell(ctx, r, avoid, tuning_.seat_spacing);
            if (!cell) {
                return std::nullopt;
            }
            return Place{0, r, cell->x, cell->y};
        }
        case HOLY_ORDER: {
            if (x.site != 0) {
                if (const std::optional<MonstersSubsystem::SiteBrief> b = sites_->site_brief(x.site);
                    b && b->settlement != 0 && free_town(ctx, b->settlement, c)) {
                    u = b->settlement;
                }
            }
            if (u == 0) {
                u = cap_free();
            }
            break;
        }
        case HORROR_ORDER:
            u = x.settlement != 0 && free_town(ctx, x.settlement, c) ? x.settlement : 0;
            break;
        case RELIC_ORDER:
        case HUNT_ORDER:  // r2 5.1: as 5
            u = cap_free();
            if (u == 0) {
                u = most_populous_free(ctx, c, 0);
            }
            break;
        default: fail("history: orders: charge " + int_text(x.charge) + " is not 1 to 6");
    }
    if (u == 0) {
        return std::nullopt;
    }
    return town_place(ctx, u);
}

void OrdersSubsystem::foundings(StepContext& ctx) {
    const std::int64_t y = ctx.year();
    // FA-05 10 (C1): the first skip of 4.2 is per entry, Y_open(c) <= Y < Y_close(c); with late_window 0 it is the
    // world's window for every entry, so the pass returns at once outside it.
    if (tuning_.late_window == 0 && (y < y_open_ || y >= y_close_)) {
        return;
    }
    std::set<std::int64_t> founded_for;  // realms that founded an order in this pass
    const std::vector<Entry> list = entries_;
    for (const Entry& x : list) {
        const std::int64_t c = x.civ;
        if (const auto [lo, hi] = window_of(ctx, c); y < lo || y >= hi) {
            continue;
        }
        if (!live(ctx, c) || founded_for.count(c) != 0) {
            continue;
        }
        if (serving_count(c) >= tuning_.realm_orders_max || stats_.founded >= tuning_.world_orders_max) {
            continue;
        }
        bool same = false;
        for (const auto& [id, o] : orders_) {
            (void)id;
            same = same || (o.state != DISBANDED && o.serves == c && o.charge == x.charge);
        }
        if (same) {
            continue;  // also covers 4.2's holy test (an order of charge 3 sworn to that god serving c)
        }
        if ((x.charge == HORROR_ORDER && sworn_lairs_.count(x.lair) != 0) ||
            (x.charge == RELIC_ORDER && sworn_artifacts_.count(x.artifact) != 0)) {
            continue;
        }
        const std::optional<Founder> f = x.charge == HUNT_ORDER ? hunt_founder(x) : founder_for(ctx, x.charge, c);
        if (!f) {
            continue;
        }
        const std::optional<Place> p = seat_place(ctx, x);
        if (!p || !budget(ctx, c)) {
            continue;
        }
        const std::int64_t pm = tuning_.found_permille[static_cast<std::size_t>(x.charge - 1)];
        stats_.draws += 1;
        if (chance_detail::chance_pm(ctx.draw(keys_[FOUND], word(x.event), word(c), word(x.charge)), pm)) {
            found(ctx, x, *f, *p, false, x.event);
            founded_for.insert(c);
        }
    }
}

// 4.4: the record founding (no draw).
void OrdersSubsystem::record_founding(StepContext& ctx) {
    const State& state = ctx.state();
    const std::int64_t nc = civ_count(state);
    std::int64_t c = 0, best_pop = -1;
    for (std::int64_t id = 1; id <= nc; ++id) {
        if (!live(ctx, id) || cap_of(ctx, id) == 0) {
            continue;
        }
        // 2.2 "a realm with no reign is skipped" (reading R-T8), and L-O8: the reign has begun by the founding year.
        if (const FigureView::ReignBrief rb = figures_->reign_brief(id); rb.number == 0 || rb.start > ctx.year()) {
            continue;
        }
        const std::int64_t pop = population(ctx, id);
        if (pop > best_pop) {
            c = id;
            best_pop = pop;
        }
    }
    if (c == 0) {
        return;  // waits: no live realm with a standing capital and a reign
    }
    if (ctx.step() != Step::t6 && !budget(ctx, c)) {
        return;
    }
    Entry x;
    x.civ = c;
    x.charge = BORDER_ORDER;
    std::int64_t cause = state.civ(c).founding_event;
    if (conflict_ != nullptr) {
        const std::vector<ConflictWar>& wars = conflict_->wars();
        for (std::size_t i = 0; i < wars.size(); ++i) {
            const ConflictWar& w = wars[i];
            if (w.end_event != 0 && (w.attacker == c || w.defender == c) && w.end_event >= cause) {
                x.war = static_cast<std::int64_t>(i) + 1;
                x.foe = w.attacker == c ? w.defender : w.attacker;
                cause = w.end_event;
            }
        }
    }
    const std::optional<Place> p = seat_place(ctx, x);
    if (!p) {
        return;
    }
    const std::int64_t ruler = figures_->ruler_figure(c);
    const Founder f = ruler != 0 ? Founder{ruler, RULER_FIT, false} : Founder{figures_->next_figure_id(), RULER_FIT, true};
    x.event = cause;
    found(ctx, x, f, *p, true, cause);
}

// 4.3: the writes of a founding, in order.
void OrdersSubsystem::found(StepContext& ctx, const Entry& x, const Founder& f, const Place& p, bool record,
                            std::int64_t cause) {
    const std::int64_t y = ctx.year();
    const std::int64_t o = pantheon_->next_faction_id();
    const std::int64_t h = sites_->next_site_id();
    const std::int64_t fig = f.record_reign ? figures_->next_figure_id() : f.figure;
    const std::int64_t c = x.civ;
    const std::int64_t culture = ctx.state().civ(c).culture;
    // 2: names.
    const std::string place = place_name(ctx, p);
    NameResult n = order_name(ctx, o, x.charge, culture, x.god, place);
    std::string seat = seat_name(ctx, h, culture, n.emblem, place);
    // 3: the event.
    EventSpec e = point_event(ctx, "order_founded", p.region, p.settlement);
    e.participants = {order_role(o), Participant{"founder", EntityType::figure, fig}, civ_role("civilization", c),
                      Participant{"site", EntityType::site, h}};
    if (x.charge == HOLY_ORDER) {
        e.participants.push_back(Participant{"god", EntityType::god, x.god});
        if (x.site != 0) {
            e.participants.push_back(Participant{"guarded", EntityType::site, x.site});
        }
    }
    if (x.charge == HORROR_ORDER && x.lair != 0) {
        e.participants.push_back(Participant{"guarded", EntityType::site, x.lair});
    }
    if (x.charge == RELIC_ORDER) {
        e.participants.push_back(Participant{"artifact", EntityType::artifact, x.artifact});
    }
    if (x.charge == BORDER_ORDER && x.foe != 0) {
        e.participants.push_back(civ_role("foe", x.foe));
    }
    if (x.charge == HUNT_ORDER) {
        e.participants.push_back(Participant{"monster", EntityType::monster, x.monster});  // r2 role 9
    }
    // FA-04a 3.1: the border founding's war (0 when not charge 1, a record founding, or another cause kind).
    std::int64_t war = 0;
    if (x.charge == BORDER_ORDER && !record && cause != 0) {
        const std::string_view ck = ctx.event_kind(cause);
        if (ck == "truce") {
            war = 3;
        } else if (ck == "peace" || ck == "war_won") {
            war = ctx.event_participant(cause, "winner") == c ? 1 : (ctx.event_participant(cause, "loser") == c ? 2 : 0);
        }
    }
    e.values = {x.charge, f.fit, record ? 1 : 0, o % 3, war};
    e.causes = sorted_unique({cause});
    const std::int64_t ev = ctx.append(e);
    // 4: a ruler founder records the deed.
    if (f.fit == RULER_FIT) {
        figures_->found_order(ctx, fig, c, ev);
    }
    // 5: the seat.
    Order ord;
    ord.id = o;
    ord.charge = x.charge;
    ord.civ = c;
    ord.god = x.charge == HOLY_ORDER ? x.god : 0;
    ord.culture = culture;
    ord.founding_event = ev;
    ord.last_event = ev;
    ord.serves = c;
    ord.serves_event = ev;
    ord.state = SERVING;
    ord.created_serial = ctx.serial();
    ord.name = n.name;
    ord.emblem = n.emblem;
    switch (x.charge) {
        case BORDER_ORDER: ord.oath_type = CIV_TYPE; ord.oath = c; break;
        case PASS_ORDER: ord.oath_type = SITE_TYPE; ord.oath = h; break;
        case HOLY_ORDER: ord.oath_type = GOD_TYPE; ord.oath = x.god; break;
        case HORROR_ORDER: ord.oath_type = SITE_TYPE; ord.oath = x.lair; break;
        case RELIC_ORDER: ord.oath_type = ARTIFACT_TYPE; ord.oath = x.artifact; break;
        case HUNT_ORDER: ord.oath_type = CIV_TYPE; ord.oath = c; break;  // r2 2.1: sworn to the realm
        default: fail("history: orders: charge " + int_text(x.charge) + " is not 1 to 6");
    }
    orders_[o] = ord;
    MonstersSubsystem::SiteSpec spec;
    spec.id = h;
    spec.kind = SEAT_KIND;
    spec.name = std::move(seat);
    spec.region = p.region;
    spec.x = p.x;
    spec.y = p.y;
    spec.settlement = p.settlement;
    spec.founder_civ = c;
    spec.origin_year = y;
    spec.origin_event = ev;
    sites_->open_site(spec);
    seats_[h] = o;
    if (p.settlement != 0) {
        seat_towns_.insert(p.settlement);
    }
    orders_.at(o).seat = h;
    orders_.at(o).seat_event = ev;
    // 6: the faction row.
    db::FactionRow row;
    row.id = o;
    row.name = n.name;
    row.kind = 3;
    row.subkind = x.charge;
    row.civ = c;
    row.god = ord.god;
    row.founder = fig;
    row.seat = h;
    row.founded_year = y;
    row.founding_event = ev;
    row.ending_event = 0;
    row.ending = 0;
    row.status = SERVING;
    pantheon_->add_faction_seam(row);
    // 7: the oath and the service.
    ctx.state().open_relation(order_key(o, ord.oath_type, ord.oath, "sworn"), ev);
    ctx.state().open_relation(order_key(o, CIV_TYPE, c, "serves"), ev);
    // 8: the master.
    masters_[o] = fig;
    if (x.charge == HORROR_ORDER) {
        sworn_lairs_.insert(x.lair);
    }
    if (x.charge == RELIC_ORDER) {
        sworn_artifacts_.insert(x.artifact);
    }
    stats_.founded += 1;
    stats_.record += record ? 1 : 0;
    stats_.by_charge[static_cast<std::size_t>(x.charge - 1)] += 1;
    stats_.by_fit[static_cast<std::size_t>(f.fit)] += 1;
}

// --- 5, 6. Seats, the fall of the realm and the loss of a seat ----------------------------------------------

void OrdersSubsystem::open_seat(StepContext& ctx, std::int64_t h, std::int64_t o, const Place& p, std::int64_t civ,
                                std::int64_t event) {
    const Order& ord = orders_.at(o);
    std::string name = seat_name(ctx, h, ord.culture, ord.emblem, place_name(ctx, p));
    MonstersSubsystem::SiteSpec spec;
    spec.id = h;
    spec.kind = SEAT_KIND;
    spec.name = std::move(name);
    spec.region = p.region;
    spec.x = p.x;
    spec.y = p.y;
    spec.settlement = p.settlement;
    spec.founder_civ = civ;
    spec.origin_year = ctx.year();
    spec.origin_event = event;
    sites_->open_site(spec);
    seats_[h] = o;
    if (p.settlement != 0) {
        seat_towns_.insert(p.settlement);
    }
    orders_.at(o).seat = h;
    orders_.at(o).seat_event = event;
}

void OrdersSubsystem::end_seat(StepContext& ctx, std::int64_t o, std::int64_t event, std::int64_t ending) {
    const std::int64_t h = orders_.at(o).seat;
    if (h == 0) {
        return;
    }
    if (const std::optional<MonstersSubsystem::SiteBrief> b = sites_->site_brief(h); b && b->open) {
        sites_->end_site_seam(h, ctx.year(), event, ending);
        if (b->settlement != 0) {
            seat_towns_.erase(b->settlement);
        }
    }
    seats_.erase(h);
    orders_.at(o).seat = 0;
}

// The disbanding writes of 6.1 and 6.2 (after the seat is ended): every row of o in force closes with `event`.
void OrdersSubsystem::disband(StepContext& ctx, std::int64_t o, std::int64_t event) {
    Order& ord = orders_.at(o);
    if (ord.serves != 0) {
        ctx.state().close_relation(order_key(o, CIV_TYPE, ord.serves, "serves"), event);
    }
    ctx.state().close_relation(order_key(o, ord.oath_type, ord.oath, "sworn"), event);
    std::vector<std::int64_t> towns;
    for (auto it = chapters_.lower_bound({o, 0}); it != chapters_.end() && it->first.first == o; ++it) {
        towns.push_back(it->first.second);
    }
    for (const std::int64_t u : towns) {
        close_chapter(ctx, o, u, event);
    }
    Order& w = orders_.at(o);
    w.serves = 0;
    w.serves_event = 0;
    w.state = DISBANDED;
    pantheon_->order_state_seam(o, DISBANDED, ctx.year(), event, 3);
}

// 6.3: the host of an order whose served realm `fallen` fell by `ending` (no draw).
std::int64_t OrdersSubsystem::host_for(const StepContext& ctx, const Order& ord, std::int64_t fallen_civ,
                                       std::int64_t ending) const {
    const State& state = ctx.state();
    const std::int64_t taker = ending != 0 ? std::max(ctx.event_participant(ending, "conqueror"),
                                                      ctx.event_participant(ending, "taker"))
                                           : 0;
    const std::int64_t race = state.civ(fallen_civ).race;
    const std::int64_t nc = civ_count(state);
    for (int cls = 1; cls <= 3; ++cls) {
        if (cls == 1 && ord.charge != HOLY_ORDER) {
            continue;
        }
        if (cls == 3 && relations_ == nullptr) {
            continue;
        }
        std::int64_t best = 0, best_pop = -1;
        for (std::int64_t c = 1; c <= nc; ++c) {
            if (c == fallen_civ || c == taker || !live(ctx, c) || !new_seat_place(ctx, c)) {
                continue;
            }
            bool in = false;
            if (cls == 1) {
                const DivineView::Faith fa = pantheon_->faith(c);
                in = fa.faction != 0 && pantheon_->faction_god(fa.faction) == ord.god;
            } else if (cls == 2) {
                in = state.civ(c).race == race;
            } else {
                const std::int64_t r = state.civ(c).race;
                in = r != race && relations_->band(race, r) == 2;
            }
            if (!in) {
                continue;
            }
            const std::int64_t pop = population(ctx, c);
            if (pop > best_pop) {
                best = c;
                best_pop = pop;
            }
        }
        if (best != 0) {
            return best;
        }
    }
    return 0;
}

// 6.1 (step 3).
void OrdersSubsystem::fallen(StepContext& ctx, bool last_year) {
    std::vector<std::int64_t> ids;
    for (const auto& [id, o] : orders_) {
        if (o.state == SERVING || o.state == IN_EXILE) {
            ids.push_back(id);
        }
    }
    for (const std::int64_t o : ids) {
        const Order ord = orders_.at(o);  // a copy: no reference is held across the writes
        const std::int64_t s = ord.serves;
        const Civilization civ = ctx.state().civ(s);
        if (!civ.ended_year) {
            continue;
        }
        if (!last_year && !budget(ctx, s)) {
            continue;  // waits for a later step
        }
        const std::int64_t x = civ.ending_event;
        const std::optional<MonstersSubsystem::SiteBrief> seat = sites_->site_brief(ord.seat);
        bool watch_ok = false;
        if (seat && seat->open) {
            if (seat->settlement == 0) {
                watch_ok = true;
            } else {
                const Settlement& u = ctx.state().settlement(seat->settlement);
                watch_ok = !standing(u) || u.owner_civ == 0;
            }
        }
        const std::int64_t host = host_for(ctx, ord, s, x);
        const std::int64_t w_watch = watch_ok ? tuning_.fate_watch : 0;
        const std::int64_t w_exile = host != 0 ? tuning_.fate_exile : 0;
        const std::int64_t total = w_watch + w_exile + tuning_.fate_end;
        std::int64_t outcome = 2;
        if (total != tuning_.fate_end) {
            const auto u = static_cast<std::int64_t>(ctx.draw(keys_[FATE], word(o), word(x), 0) %
                                                     static_cast<std::uint64_t>(total));
            if (watch_ok && u < w_watch) {
                outcome = 0;
            } else if (host != 0 && u < w_watch + w_exile) {
                outcome = 1;
            }
        }
        std::optional<Place> to;
        std::int64_t h2 = 0;
        if (outcome == 1) {
            to = new_seat_place(ctx, host);
            if (!to) {
                outcome = 2;
            } else {
                h2 = sites_->next_site_id();
            }
        }
        const std::int64_t region = seat ? seat->region : 0;
        const std::int64_t town = seat ? seat->settlement : 0;
        EventSpec e = point_event(ctx, "order_bereft", region, town);
        e.participants = {order_role(o), civ_role("civilization", s), Participant{"former", EntityType::site, ord.seat}};
        if (outcome == 1) {
            e.participants.push_back(civ_role("host", host));
            e.participants.push_back(Participant{"site", EntityType::site, h2});
        }
        e.values = {outcome, (o + s) % 3};
        e.causes = sorted_unique({x});
        const std::int64_t ev = ctx.append(e);
        touch(o, ev);
        ctx.state().close_relation(order_key(o, CIV_TYPE, s, "serves"), ev);
        orders_.at(o).serves = 0;
        orders_.at(o).serves_event = 0;
        stats_.fates[static_cast<std::size_t>(outcome)] += 1;
        if (outcome == 0) {
            orders_.at(o).state = WATCH;
            pantheon_->order_state_seam(o, WATCH, std::nullopt, 0, 0);
        } else if (outcome == 1) {
            end_seat(ctx, o, ev, ABANDONED);
            open_seat(ctx, h2, o, *to, host, ev);
            ctx.state().open_relation(order_key(o, CIV_TYPE, host, "serves"), ev);
            Order& w = orders_.at(o);
            w.serves = host;
            w.serves_event = ev;
            w.state = host == w.civ ? SERVING : IN_EXILE;
            pantheon_->order_state_seam(o, w.state, std::nullopt, 0, 0);
        } else {
            end_seat(ctx, o, ev, ABANDONED);
            disband(ctx, o, ev);
        }
    }
}

// 6.2 (step 4; no draw).
void OrdersSubsystem::seats_lost(StepContext& ctx) {
    std::vector<std::int64_t> ids;
    for (const auto& [id, o] : orders_) {
        if (o.state == SERVING || o.state == IN_EXILE) {
            ids.push_back(id);
        }
    }
    for (const std::int64_t o : ids) {
        const Order ord = orders_.at(o);
        const std::int64_t s = ord.serves;
        if (s == 0 || ctx.state().civ(s).ended_year) {
            continue;
        }
        const std::optional<MonstersSubsystem::SiteBrief> seat = sites_->site_brief(ord.seat);
        if (!seat || !seat->open) {
            continue;
        }
        std::int64_t how = -1, x = 0, taker = 0, ruin = 0;
        if (seat->settlement != 0) {
            const Settlement u = ctx.state().settlement(seat->settlement);
            if (!standing(u)) {
                how = 0;
                x = u.ruin_event != 0 ? u.ruin_event : u.owner_event;
                ruin = ruin_code(ctx, u.ruin_event);  // FA-04a 3.3
            } else if (u.owner_civ != s) {
                how = 1;
                x = u.owner_event;
                taker = u.owner_civ;
            }
        } else {
            const RegionState r = ctx.state().region(seat->region);
            if (r.owner != s) {
                how = 2;
                x = r.owner_event;
                taker = r.owner;
            }
        }
        if (how < 0) {
            continue;
        }
        if (x == 0) {
            x = ord.last_event;
        }
        if (x < ord.seat_event) {
            continue;  // an ending event older than the seat's origin waits (FA-02 7.1)
        }
        if (!budget(ctx, s)) {
            continue;
        }
        const std::optional<Place> to = new_seat_place(ctx, s);
        const std::int64_t outcome = to ? 0 : 1;
        const std::int64_t h2 = to ? sites_->next_site_id() : 0;
        EventSpec e = point_event(ctx, "order_seat_lost", seat->region, seat->settlement);
        e.participants = {order_role(o), civ_role("civilization", s), Participant{"former", EntityType::site, ord.seat}};
        if (outcome == 0) {
            e.participants.push_back(Participant{"site", EntityType::site, h2});
        }
        if (taker != 0) {
            e.participants.push_back(civ_role("taker", taker));
        }
        e.values = {how, outcome, (o + ord.seat) % 3, ruin};
        e.causes = sorted_unique({x});
        const std::int64_t ev = ctx.append(e);
        touch(o, ev);
        end_seat(ctx, o, ev, TAKEN);
        stats_.seats_lost[static_cast<std::size_t>(outcome)] += 1;
        if (outcome == 0) {
            open_seat(ctx, h2, o, *to, s, ev);
        } else {
            disband(ctx, o, ev);
        }
    }
}

// --- 7. Fighting beside the realm (a record) --------------------------------------------------------------

// FA-04a 2 (replaces FA-04 7): the order parts recorded by conflict's battles since the last pass, grouped by
// (battle, side) in record order; one 137 per group at most, only when an order's part mattered (decisive or at its
// seat), at most one per order and war. No draw.
void OrdersSubsystem::fought(StepContext& ctx) {
    if (conflict_ == nullptr) {
        return;
    }
    // A copy of the unread tail before the writes. FA-05 7 item 9 (FA-04a audit A2): records are appended in
    // ascending battle id, so the tail starts at the first record past parts_seen_.
    const std::vector<OrderPart>& all = conflict_->order_parts();
    const auto tail = std::upper_bound(all.begin(), all.end(), parts_seen_,
                                       [](std::int64_t seen, const OrderPart& r) { return seen < r.battle; });
    const std::vector<OrderPart> parts(tail, all.end());
    std::size_t i = 0;
    while (i < parts.size()) {
        std::size_t j = i;
        while (j < parts.size() && parts[j].battle == parts[i].battle && parts[j].civ == parts[i].civ) {
            ++j;
        }
        // The group [i, j): one battle side.
        std::optional<OrderPart> best;
        for (std::size_t k = i; k < j; ++k) {
            const OrderPart& r = parts[k];
            const auto it = orders_.find(r.order);
            if (it == orders_.end()) {
                continue;
            }
            const Order& o = it->second;
            if ((o.state != SERVING && o.state != IN_EXILE) || o.serves != r.civ || fought_.count({r.order, r.war}) != 0 ||
                !(r.decisive || r.at_seat)) {
                continue;
            }
            if (!best || r.strength > best->strength || (r.strength == best->strength && r.order < best->order)) {
                best = r;
            }
        }
        i = j;
        if (!best || !budget(ctx, best->civ)) {
            continue;
        }
        const OrderPart r = *best;
        const std::int64_t o = r.order;
        const std::int64_t m = master_of(o);
        EventSpec e = point_event(ctx, "order_fought", ctx.event_region(r.battle), 0);
        e.participants = {order_role(o), civ_role("civilization", r.civ), civ_role("enemy", r.enemy)};
        if (m != 0) {
            e.participants.push_back(Participant{"master", EntityType::figure, m});
        }
        const std::int64_t telling = (o + r.battle) % 3;
        // FA-05 5.1: clause 0 away from the seat, else 1 + telling.
        e.values = {r.won ? 1 : 0, r.at_seat ? 1 : 0, telling, r.decisive ? 1 : 0, r.strength,
                    r.at_seat ? 1 + telling : 0};
        e.causes = {r.battle};
        const std::int64_t ev = ctx.append(e);
        touch(o, ev);
        fought_.insert({o, r.war});
        stats_.fought += 1;
        stats_.fought_decisive += r.decisive ? 1 : 0;
        stats_.fought_at_seat += r.at_seat ? 1 : 0;
    }
    if (!parts.empty()) {
        parts_seen_ = parts.back().battle;
    }
}

// --- 8. Masters -----------------------------------------------------------------------------------------

void OrdersSubsystem::masters(StepContext& ctx) {
    std::vector<std::int64_t> ids;
    for (const auto& [id, o] : orders_) {
        if (o.state == SERVING || o.state == IN_EXILE) {
            ids.push_back(id);
        }
    }
    for (const std::int64_t o : ids) {
        const Order ord = orders_.at(o);
        const std::int64_t old = masters_[o];
        const bool dead = old == 0 || !figures_->brief(old).alive;
        const bool exiled = !dead && figures_->standing(old).status == IN_EXILE_STATUS;
        if (!dead && !exiled) {
            continue;
        }
        const std::int64_t s = ord.serves;
        std::int64_t f = 0, fit = 0;
        if (ord.charge == HOLY_ORDER) {
            if (const std::int64_t ch = figures_->champion_of(s); ch != 0) {
                const FigureView::Standing st = figures_->standing(ch);
                if (st.role == CHAMPION_ROLE && st.status == ALIVE && !is_master(ch)) {
                    f = ch;
                    fit = CHAMPION_FIT;
                }
            }
        }
        if (f == 0) {
            if (const std::int64_t hero = figures_->realm_hero(s); hero != 0) {
                const FigureView::Standing st = figures_->standing(hero);
                if (st.role == HERO_ROLE && st.status == ALIVE && !st.bearer_corrupted && !is_master(hero)) {
                    f = hero;
                    fit = HERO_FIT;
                }
            }
        }
        if (f == 0 || !budget(ctx, s)) {
            continue;  // no draw
        }
        if (!chance_detail::chance_pm(ctx.draw(keys_[MASTER], word(o), 0, 0), over_step(ctx, tuning_.master_permille))) {
            continue;
        }
        std::int64_t cause = old != 0 ? figures_->figure_death_event(old) : 0;
        if (cause == 0 && old != 0) {
            cause = figures_->standing(old).exile_event;
        }
        if (cause == 0) {
            cause = ord.founding_event;
        }
        // FA-04a 3.7: the vacancy by the cause's kind; the former master (set by every founding).
        const std::string_view ck = ctx.event_kind(cause);
        const std::int64_t vacancy = vacancy_of(ck);
        EventSpec e = point_event(ctx, "order_master", 0, 0);
        e.participants = {order_role(o), Participant{"figure", EntityType::figure, f}, civ_role("civilization", s)};
        if (old != 0) {
            e.participants.push_back(Participant{"former", EntityType::figure, old});
        }
        e.values = {fit, (o + f) % 3, vacancy};
        e.causes = {cause};
        const std::int64_t ev = ctx.append(e);
        touch(o, ev);
        masters_[o] = f;
        stats_.masters += 1;
    }
}

// --- 9. Chapters --------------------------------------------------------------------------------------------

void OrdersSubsystem::close_chapter(StepContext& ctx, std::int64_t o, std::int64_t u, std::int64_t event) {
    ctx.state().close_relation(order_key(o, SETTLEMENT_TYPE, u, "chapter"), event);
    chapters_.erase({o, u});
    stats_.chapters_closed += 1;
}

// 9.2 (step 2; no event, no draw).
void OrdersSubsystem::chapter_closings(StepContext& ctx) {
    const std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::int64_t>> rows(chapters_.begin(),
                                                                                          chapters_.end());
    for (const auto& [key, opened] : rows) {
        const auto [o, u] = key;
        const Settlement s = ctx.state().settlement(u);
        std::int64_t ev = 0;
        if (!standing(s)) {
            ev = s.ruin_event != 0 ? s.ruin_event : s.owner_event;
        } else {
            const DivineView::Faith fa = s.owner_civ != 0 ? pantheon_->faith(s.owner_civ) : DivineView::Faith{};
            const std::int64_t god = fa.faction != 0 ? pantheon_->faction_god(fa.faction) : 0;
            if (s.owner_civ == 0 || god != orders_.at(o).god) {
                ev = fa.event > opened ? fa.event : s.owner_event;
            }
        }
        if (ev == 0 || ev < opened) {
            continue;  // an ending event older than the row's opening waits
        }
        close_chapter(ctx, o, u, ev);
    }
}

// 9.1 (step 7).
void OrdersSubsystem::chapters(StepContext& ctx) {
    std::vector<std::int64_t> ids;
    for (const auto& [id, o] : orders_) {
        if (o.charge == HOLY_ORDER && (o.state == SERVING || o.state == IN_EXILE)) {
            ids.push_back(id);
        }
    }
    const std::int64_t nc = civ_count(ctx.state());
    for (const std::int64_t o : ids) {
        const Order ord = orders_.at(o);
        std::int64_t n = 0;
        for (auto it = chapters_.lower_bound({o, 0}); it != chapters_.end() && it->first.first == o; ++it) {
            ++n;
        }
        if (n >= tuning_.chapter_max) {
            continue;
        }
        for (std::int64_t a = 1; a <= nc; ++a) {
            if (a == ord.serves || !live(ctx, a)) {
                continue;
            }
            const DivineView::Faith fa = pantheon_->faith(a);
            if (fa.faction == 0 || pantheon_->faction_god(fa.faction) != ord.god) {
                continue;
            }
            const std::int64_t cap = cap_of(ctx, a);
            if (cap == 0) {
                continue;
            }
            bool has = false;
            for (auto it = chapters_.lower_bound({o, 0}); it != chapters_.end() && it->first.first == o; ++it) {
                has = has || ctx.state().settlement(it->first.second).owner_civ == a;
            }
            if (has || !budget(ctx, a)) {
                continue;
            }
            if (!chance_detail::chance_pm(ctx.draw(keys_[CHAPTER], word(o), word(a), 0),
                                          over_step(ctx, tuning_.chapter_permille))) {
                continue;
            }
            const Settlement u = ctx.state().settlement(cap);
            EventSpec e = point_event(ctx, "order_chapter", u.region, cap);
            e.participants = {order_role(o), civ_role("civilization", a),
                              Participant{"settlement", EntityType::settlement, cap},
                              Participant{"god", EntityType::god, ord.god}};
            e.values = {(o + a) % 3};
            e.causes = sorted_unique({fa.event, ord.founding_event});
            const std::int64_t ev = ctx.append(e);
            touch(o, ev);
            ctx.state().open_relation(order_key(o, SETTLEMENT_TYPE, cap, "chapter"), ev);
            chapters_[{o, cap}] = ev;
            stats_.chapters_opened += 1;
            break;  // at most one opening per order and step
        }
    }
}

}  // namespace worldgen::history
