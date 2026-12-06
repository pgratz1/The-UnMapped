// The six guilds (spec docs/specs/fa-03-guilds.md 1 to 8): founding,
// chapters, the mother house, driving out and the end of history; with the
// follow-ups of docs/specs/fa-03a-guild-followups.md 1 (occasions, the record
// year, towns and returns on a driving-out, the drive rate per million, the
// new house town).
//
// The open chapter rows are mirrored in chapters_, so no loop runs over
// State::relations(); keys are copied before a relation is closed. Loops
// over civilizations and settlements run by id up to a count taken before
// the loop (P3-04 6.9).

#include "worldgen/history/guilds.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "conflict_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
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

// T6 only for the last year E - 1 (3.1).
constexpr std::array<Step, 3> STEPS = {Step::t4, Step::t6, Step::q4};

// The streams of 10.1 (143 to 150) and FA-03a 2.2 (151, 152), index into keys_.
enum GuildStream : std::size_t { FOUND = 0, PLACE, NAME, HOUSE_NAME, GROW, SPREAD, WORD, DRIVE, RECORD_YEAR, RETURN };
constexpr std::array<std::string_view, 10> STREAM_NAMES = {
    streams::hist_guilds_found, streams::hist_guilds_place,  streams::hist_guilds_name,
    streams::hist_guilds_house_name, streams::hist_guilds_grow, streams::hist_guilds_spread,
    streams::hist_guilds_word,  streams::hist_guilds_drive, streams::hist_guilds_record_year,
    streams::hist_guilds_return,
};

constexpr std::int64_t ONE_RAW = std::int64_t{1} << 32;
constexpr std::int64_t PPM = 1000000;

// FA-03a 1.4: chance_ppm, the project's chance_scaled(u, p, 1000000).
bool chance_ppm(std::uint64_t u, std::int64_t p) {
    const std::int64_t raw = std::min(ONE_RAW, floor_div(checked_mul(std::max<std::int64_t>(0, p), ONE_RAW), PPM));
    return chance(u, Fx::from_raw(raw));
}

constexpr std::int64_t FACTION_TYPE = static_cast<std::int64_t>(EntityType::faction);
constexpr std::int64_t SETTLEMENT_TYPE = static_cast<std::int64_t>(EntityType::settlement);

// Founder kinds (fit codes, 2).
enum Fit : std::int64_t {
    GENERAL_FIT = 0,
    HERO_FIT = 1,
    TOWER_CASTER = 2,
    EXILED_CLAIMANT = 3,
    EXILE = 4,
    FORSWORN = 5,
    BUTCHER = 6,
    DEED_EXILE = 7,
    RECORDED = 8
};

// Figure roles and statuses (P5-06 9.1).
constexpr std::int64_t CLAIMANT = 2, GENERAL = 3, HERO = 4, CASTER = 5;
constexpr std::int64_t ALIVE = 1, IN_EXILE = 2;

RelationKey chapter_key(std::int64_t g, std::int64_t u) {
    return RelationKey{FACTION_TYPE, g, SETTLEMENT_TYPE, u, "chapter"};
}

Participant guild_role(std::int64_t g) {
    return Participant{"guild", EntityType::faction, g};
}

std::int64_t side_code(std::string_view side) {
    return side == "bright" ? 1 : (side == "dark" ? 2 : 0);
}

std::int64_t fit_code(std::string_view word) {
    const std::span<const std::string_view> words = data::guild_founder_words();
    for (std::size_t i = 0; i < words.size(); ++i) {
        if (words[i] == word) {
            return static_cast<std::int64_t>(i);
        }
    }
    fail("history: guilds: founder kind '" + std::string(word) + "' is unknown");
}

std::int64_t occasion_code(std::string_view word) {
    const std::span<const std::string_view> words = data::guild_occasion_words();
    for (std::size_t i = 0; i < words.size(); ++i) {
        if (words[i] == word) {
            return static_cast<std::int64_t>(i) + 1;
        }
    }
    fail("history: guilds: occasion '" + std::string(word) + "' is unknown");
}

}  // namespace

// --- Data (10.2, 10.4) ------------------------------------------------------------------------------------

GuildsTuning guilds_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::HISTORY_KIND, data::HISTORY_GUILDS_ID);
    if (d == nullptr) {
        fail("history: tuning: the content has no definition history.guilds");
    }
    const data::Record& r = d->record;
    GuildsTuning t;
    t.enabled = r.get_int("enabled");
    t.found_permille = r.get_int("found_permille");
    t.founder_skill_min = r.get_int("founder_skill_min");
    t.founder_battles_min = r.get_int("founder_battles_min");
    t.founder_slain_min = r.get_int("founder_slain_min");
    t.grow_permille = r.get_int("grow_permille");
    t.realm_chapters_max = r.get_int("realm_chapters_max");
    t.reopen_years = r.get_int("reopen_years");
    t.spread_permille = r.get_int("spread_permille");
    t.spread_step_max = r.get_int("spread_step_max");
    t.word_permille = r.get_int("word_permille");
    t.word_years = r.get_int("word_years");
    const data::Record& m = r.get_record("drive_motive_permille");
    t.drive_motive_permille = {m.get_int("just"), m.get_int("dark"), m.get_int("war")};
    t.return_years = r.get_int("return_years");
    t.drive_ppm = r.get_int("drive_ppm");  // FA-03a 3.1
    t.record_span_permille = r.get_int("record_span_permille");
    t.record_margin_years = r.get_int("record_margin_years");
    t.occasion_years = r.get_int("occasion_years");
    t.return_permille = r.get_int("return_permille");
    return t;
}

std::vector<GuildDef> guild_defs_from(const data::ContentSet& content) {
    std::vector<GuildDef> out;
    const data::KindContent* defs = content.find_kind(data::GUILD_KIND);
    if (defs == nullptr) {
        return out;
    }
    const auto strings = [](const data::Record& r, std::string_view field) {
        std::vector<std::string> v;
        for (const data::Value& x : r.get_array(field)) {
            v.push_back(x.as_string());
        }
        return v;
    };
    for (const data::Definition& d : defs->definitions) {
        const data::Record& r = d.record;
        GuildDef g;
        g.key = d.id;
        g.order = r.get_int("order");
        g.title = r.get_string("title");
        g.noun = r.get_string("noun");
        g.work = r.get_string("work");
        g.side = side_code(r.get_string("side"));
        g.hidden = r.get_int("hidden");
        for (const std::string& w : strings(r, "founders")) {
            g.founders.push_back(fit_code(w));
        }
        const std::string& ages = r.get_string("founder_ages");
        g.founder_ages = ages == "general" ? GENERAL : (ages == "hero" ? HERO : CASTER);
        g.min_kind = r.get_int("min_kind");
        g.open_permille = r.get_int("open_permille");
        g.late_permille = r.get_int("late_permille");
        g.forms = strings(r, "forms");
        g.emblems = strings(r, "emblems");
        g.house_forms = strings(r, "house_forms");
        for (const std::string& w : strings(r, "occasions")) {  // FA-03a 3.2
            g.occasions.push_back(occasion_code(w));
        }
        out.push_back(std::move(g));
    }
    std::stable_sort(out.begin(), out.end(), [](const GuildDef& a, const GuildDef& b) { return a.order < b.order; });
    return out;
}

// --- The subsystem ---------------------------------------------------------------------------------------

GuildsSubsystem::GuildsSubsystem(PeoplesSubsystem& peoples, const data::ContentSet& content)
    : peoples_(peoples), tuning_(guilds_tuning_from(content)), defs_(guild_defs_from(content)) {}

GuildsSubsystem::GuildsSubsystem(PeoplesSubsystem& peoples, GuildsTuning tuning, std::vector<GuildDef> defs)
    : peoples_(peoples), tuning_(std::move(tuning)), defs_(std::move(defs)) {
    std::stable_sort(defs_.begin(), defs_.end(), [](const GuildDef& a, const GuildDef& b) { return a.order < b.order; });
}

std::span<const Step> GuildsSubsystem::steps() const {
    return STEPS;
}

std::vector<db::GuildKindRow> GuildsSubsystem::guild_kind_rows() const {
    std::vector<db::GuildKindRow> out;
    for (const GuildDef& d : defs_) {
        out.push_back(db::GuildKindRow{d.order, d.key, d.title, d.noun, d.side, d.hidden, d.min_kind, d.work});
    }
    return out;
}

void GuildsSubsystem::prepare(const StepContext& ctx) {
    if (prepared_) {
        return;
    }
    prepared_ = true;
    if (defs_.size() > 6) {  // FA-03a 1.8 (FA-03 audit A3)
        fail("history: guilds: more than six guild definitions");
    }
    const HistoryInputs& in = ctx.inputs();
    for (std::size_t i = 0; i < STREAM_NAMES.size(); ++i) {
        keys_[i] = stream_key(in.seed, STREAM_NAMES[i]);
    }
    end_year_ = in.params.span;
    for (const db::RaceRow& r : in.races) {  // id order
        const std::int64_t side = r.camp == 2 ? 2 : 1;
        race_sides_.emplace_back(r.id, side);
        if (r.present == 1) {
            side_present_[static_cast<std::size_t>(side)] = true;
        }
    }
    for (const db::CultureRow& row : in.cultures) {
        const data::Definition* d = ctx.content().find(data::CULTURE_KIND, row.key);
        if (d == nullptr) {
            continue;
        }
        const data::Value* gf = d->record.get_record("naming").find("guild_forms");
        if (gf == nullptr) {
            continue;
        }
        const data::Record& r = gf->as_record();
        for (std::size_t i = 0; i < r.size(); ++i) {
            std::vector<std::string> forms;
            for (const data::Value& v : r.value_at(i).as_array()) {
                forms.push_back(v.as_string());
            }
            if (!forms.empty()) {
                culture_forms_[row.id][r.name_at(i)] = std::move(forms);
            }
        }
    }
    for (std::size_t i = 0; i < defs_.size(); ++i) {
        if (defs_[i].order != static_cast<std::int64_t>(i) + 1) {
            fail("history: guilds: guild definitions are not six with order 1 to 6");
        }
    }
    record_years(ctx);
}

// FA-03a 1.2: Y_rec(s) = Y_from + D(151; s, 0, 0 at year Y_open) mod (Y_to - Y_from + 1), a pure function of
// the seed, s and Y_open, so a resumed world computes the same.
void GuildsSubsystem::record_years(const StepContext& ctx) {
    (void)ctx;
    const std::int64_t e = end_year_;
    for (std::int64_t s = 1; s <= static_cast<std::int64_t>(defs_.size()); ++s) {
        const GuildDef& d = def(s);
        const std::int64_t y_open = floor_div(checked_mul(e, d.open_permille), 1000);
        const std::int64_t y_late = floor_div(checked_mul(e, d.late_permille), 1000);
        const std::int64_t y_to = std::max(y_open, y_late - tuning_.record_margin_years);
        const std::int64_t width = std::max<std::int64_t>(0, y_late - y_open);
        const std::int64_t y_from =
            std::max(y_open, y_to - floor_div(checked_mul(width, tuning_.record_span_permille), 1000));
        const auto n = static_cast<std::uint64_t>(y_to - y_from + 1);
        const std::uint64_t u = history::draw(keys_[RECORD_YEAR], word(y_open), word(s), 0, 0);
        record_year_[static_cast<std::size_t>(s)] = y_from + static_cast<std::int64_t>(u % n);
    }
}

const GuildDef& GuildsSubsystem::def(std::int64_t kind) const {
    if (kind < 1 || static_cast<std::size_t>(kind) > defs_.size()) {
        fail("history: guilds: guild kind " + int_text(kind) + " does not exist");
    }
    return defs_[static_cast<std::size_t>(kind - 1)];
}

std::int64_t GuildsSubsystem::civ_side(const StepContext& ctx, std::int64_t civ) const {
    const std::int64_t race = ctx.state().civ(civ).race;
    const auto it = std::lower_bound(race_sides_.begin(), race_sides_.end(), std::pair<std::int64_t, std::int64_t>{race, -1});
    if (it == race_sides_.end() || it->first != race) {
        fail("history: guilds: race " + int_text(race) + " does not exist");
    }
    return it->second;
}

bool GuildsSubsystem::live(const StepContext& ctx, std::int64_t civ) const {
    if (civ < 1 || civ > civ_count(ctx.state())) {
        return false;
    }
    const Civilization& c = ctx.state().civ(civ);
    return !c.ended_year && ctx.visible(c);
}

bool GuildsSubsystem::of_side(const StepContext& ctx, std::int64_t side, std::int64_t civ) const {
    return side == 0 || civ_side(ctx, civ) == side;
}

bool GuildsSubsystem::barred(std::int64_t g, std::int64_t c, std::int64_t year) const {
    const auto it = bars_.find({g, c});
    return it != bars_.end() && year < it->second;
}

bool GuildsSubsystem::standing_visible(const StepContext& ctx, std::int64_t settlement) const {
    if (settlement < 1 || settlement > settlement_count(ctx.state())) {
        return false;
    }
    const Settlement& s = ctx.state().settlement(settlement);
    return standing(s) && ctx.visible(s);
}

std::int64_t GuildsSubsystem::capital_ok(const StepContext& ctx, std::int64_t civ) const {
    const std::int64_t cap = ctx.state().civ(civ).capital;
    return cap != 0 && standing_visible(ctx, cap) && ctx.state().settlement(cap).owner_civ == civ ? cap : 0;
}

std::int64_t GuildsSubsystem::seat_of(const StepContext& ctx, std::int64_t civ) const {
    if (civ < 1 || civ > civ_count(ctx.state())) {
        return 0;
    }
    if (const std::int64_t cap = capital_ok(ctx, civ); cap != 0) {
        return cap;
    }
    const State& state = ctx.state();
    const std::int64_t ns = settlement_count(state);
    std::int64_t best = 0, best_pop = -1;
    for (std::int64_t id = 1; id <= ns; ++id) {
        const Settlement& s = state.settlement(id);
        if (s.owner_civ == civ && standing(s) && ctx.visible(s) && s.population > best_pop) {
            best = id;
            best_pop = s.population;
        }
    }
    return best;
}

std::vector<std::int64_t> GuildsSubsystem::reach(const StepContext& ctx, std::int64_t g) const {
    std::set<std::int64_t> out;
    for (auto it = chapters_.lower_bound({g, 0}); it != chapters_.end() && it->first.first == g; ++it) {
        const std::int64_t o = ctx.state().settlement(it->first.second).owner_civ;
        if (o != 0) {
            out.insert(o);
        }
    }
    return {out.begin(), out.end()};
}

std::int64_t GuildsSubsystem::chapters_in(const StepContext& ctx, std::int64_t g, std::int64_t civ) const {
    std::int64_t n = 0;
    for (auto it = chapters_.lower_bound({g, 0}); it != chapters_.end() && it->first.first == g; ++it) {
        n += ctx.state().settlement(it->first.second).owner_civ == civ ? 1 : 0;
    }
    return n;
}

std::int64_t GuildsSubsystem::first_chapter_event(const StepContext& ctx, std::int64_t g, std::int64_t civ) const {
    for (auto it = chapters_.lower_bound({g, 0}); it != chapters_.end() && it->first.first == g; ++it) {
        if (ctx.state().settlement(it->first.second).owner_civ == civ) {
            return it->second;  // ascending settlement: the smallest
        }
    }
    return 0;
}

std::vector<GuildsSubsystem::Link> GuildsSubsystem::links(std::int64_t a) const {
    std::vector<Link> out;
    if (alliances_ != nullptr) {
        for (const auto& [c, ev] : alliances_->partners(a)) {  // ascending
            out.push_back(Link{c, ev});
        }
    }
    if (vassals_ != nullptr) {
        const auto add_link = [&out](std::int64_t c, std::int64_t ev) {
            if (c == 0 || std::any_of(out.begin(), out.end(), [c](const Link& l) { return l.civ == c; })) {
                return;  // a partner keeps the partner's event
            }
            out.push_back(Link{c, ev});
        };
        if (const std::int64_t o = vassals_->overlord(a); o != 0) {
            add_link(o, vassals_->bond_event(a));
        }
        const std::span<const std::int64_t> vs = vassals_->vassals(a);
        const std::vector<std::int64_t> vassal_ids(vs.begin(), vs.end());
        for (const std::int64_t v : vassal_ids) {
            add_link(v, vassals_->bond_event(v));
        }
        std::stable_sort(out.begin(), out.end(), [](const Link& x, const Link& y) { return x.civ < y.civ; });
    }
    return out;
}

bool GuildsSubsystem::budget(const StepContext& ctx, std::int64_t civ) const {
    return ctx.step() != Step::q4 || ctx.quiet_events_left(civ) > 0;
}

std::int64_t GuildsSubsystem::over_step(const StepContext& ctx, std::int64_t p) const {
    return ctx.step() == Step::q4 ? std::min<std::int64_t>(1000, checked_mul(p, ctx.years())) : p;
}

// FA-03a 1.1: among the events of the log with year in [Y - occasion_years, Y] whose kind is of a class listed
// in the guild kind's occasions and that name civ in that class's role, the one with the largest id. The log
// is in year order: a binary search finds the window's first event; the scan runs down from the last.
GuildsSubsystem::Occasion GuildsSubsystem::occasion(const StepContext& ctx, std::int64_t kind,
                                                    std::int64_t civ) const {
    const std::vector<std::int64_t>& listed = def(kind).occasions;
    if (tuning_.occasion_years == 0 || listed.empty() || civ == 0) {
        return {};
    }
    const std::int64_t y = ctx.year();
    const std::int64_t lo = y - tuning_.occasion_years;
    const std::int64_t last = ctx.last_event_id();
    std::int64_t a = 1, b = last + 1;
    while (a < b) {
        const std::int64_t m = a + (b - a) / 2;
        if (ctx.event_year(m) < lo) {
            a = m + 1;
        } else {
            b = m;
        }
    }
    const auto names = [&ctx, civ](std::int64_t ev, std::string_view role) {
        if (role.empty()) {
            return false;
        }
        const std::vector<std::int64_t> ids = ctx.event_participants(ev, role);
        return std::find(ids.begin(), ids.end(), civ) != ids.end();
    };
    for (std::int64_t id = last; id >= a; --id) {
        const std::int64_t year = ctx.event_year(id);
        if (year > y || year < lo) {
            continue;
        }
        const std::string_view key = ctx.event_kind(id);
        for (const GuildOccasionKind& k : guild_occasion_kinds()) {
            if (k.kind != key) {
                continue;
            }
            if (std::find(listed.begin(), listed.end(), k.occasion) == listed.end()) {
                break;
            }
            if (names(id, k.role_a) || names(id, k.role_b)) {
                return Occasion{k.occasion, id};
            }
            break;
        }
    }
    return {};
}

// --- The run (3.1) ----------------------------------------------------------------------------------------

void GuildsSubsystem::run(StepContext& ctx) {
    if (tuning_.enabled == 0) {
        return;
    }
    prepare(ctx);
    if (figures_ == nullptr || pantheon_ == nullptr || sites_ == nullptr) {
        fail("history: guilds: the figures, the pantheon and the sites must be set");
    }
    if (ctx.step() == Step::t6) {
        if (ctx.year() != end_year_ - 1 || swept_) {
            return;
        }
        swept_ = true;
        closings(ctx);
        house_moves(ctx);
        foundings(ctx, true);  // 4.4
        end_sweep(ctx);
        return;
    }
    closings(ctx);
    driving_out(ctx);
    house_moves(ctx);
    returns(ctx);  // FA-03a 1.3
    capitals(ctx);
    growth(ctx);
    spread(ctx);
    foundings(ctx, false);
}

// --- 4. Founding --------------------------------------------------------------------------------------------

std::int64_t GuildsSubsystem::wild_place(const StepContext& ctx, std::int64_t side, std::int64_t region) const {
    (void)side;
    if (region == 0) {
        return 0;
    }
    const State& state = ctx.state();
    const std::int64_t ns = settlement_count(state);
    std::int64_t best = 0, best_pop = -1;
    for (std::int64_t id = 1; id <= ns; ++id) {
        const Settlement& s = state.settlement(id);
        if (s.region == region && standing(s) && ctx.visible(s) && live(ctx, s.owner_civ) && s.population > best_pop) {
            best = id;
            best_pop = s.population;
        }
    }
    return best;
}

std::int64_t GuildsSubsystem::place_of(const StepContext& ctx, std::int64_t side, std::int64_t fit,
                                       std::int64_t f) const {
    const FigureView::Standing st = figures_->standing(f);
    std::int64_t p = 0;
    switch (fit) {
        case GENERAL_FIT:
        case HERO_FIT:
        case BUTCHER: p = seat_of(ctx, st.civ); break;
        case TOWER_CASTER: {
            std::int64_t t = 0;
            if (st.tower != 0) {
                if (const std::optional<MonstersSubsystem::SiteBrief> b = sites_->site_brief(st.tower)) {
                    t = b->settlement;
                }
            }
            p = t != 0 && standing_visible(ctx, t) ? t : seat_of(ctx, st.civ);
            break;
        }
        case EXILED_CLAIMANT:
        case EXILE:
        case DEED_EXILE: p = st.host != 0 ? seat_of(ctx, st.host) : wild_place(ctx, side, st.place_region); break;
        case FORSWORN: p = wild_place(ctx, side, st.place_region); break;
        default: fail("history: guilds: fit " + int_text(fit) + " has no place");
    }
    if (p == 0) {
        return 0;
    }
    const std::int64_t owner = ctx.state().settlement(p).owner_civ;
    return live(ctx, owner) && of_side(ctx, side, owner) ? p : 0;
}

std::vector<GuildsSubsystem::Candidate> GuildsSubsystem::candidates(const StepContext& ctx, std::int64_t kind,
                                                                    const std::vector<std::int64_t>& living,
                                                                    const std::set<std::int64_t>& tried) const {
    const GuildDef& d = def(kind);
    const std::int64_t side = guilds_side(kind);
    std::vector<Candidate> out;
    for (const std::int64_t fit : d.founders) {  // data order
        struct Entry {
            std::int64_t id = 0, a = 0, b = 0;  // sort keys, descending
        };
        std::vector<Entry> list;
        for (const std::int64_t f : living) {  // ascending id
            if (founders_.count(f) != 0 || tried.count(f) != 0) {
                continue;
            }
            const FigureView::Standing st = figures_->standing(f);
            const bool own_ok = live(ctx, st.civ) && of_side(ctx, side, st.civ);
            bool ok = false;
            Entry e{f, 0, 0};
            switch (fit) {
                case GENERAL_FIT:
                    ok = st.role == GENERAL && st.status == ALIVE && !st.bearer_corrupted && own_ok &&
                         (st.skill >= tuning_.founder_skill_min || st.battles_won >= tuning_.founder_battles_min);
                    e.a = st.battles_won;
                    e.b = st.skill;
                    break;
                case HERO_FIT:
                    ok = st.role == HERO && st.status == ALIVE && !st.bearer_corrupted && own_ok &&
                         st.slain >= tuning_.founder_slain_min;
                    e.a = st.slain;
                    break;
                case TOWER_CASTER: ok = st.role == CASTER && st.status == ALIVE && st.tower != 0 && own_ok; break;
                case EXILED_CLAIMANT: ok = st.role == CLAIMANT && st.status == IN_EXILE && st.host != 0; break;
                case EXILE:
                    ok = (st.role == CLAIMANT || st.role == GENERAL || st.role == HERO) && st.status == IN_EXILE &&
                         st.host != 0 && !st.bearer_corrupted;
                    break;
                case FORSWORN: ok = st.role == HERO && st.bearer_corrupted; break;
                case BUTCHER: ok = st.role == GENERAL && st.status == ALIVE && st.bearer_corrupted && own_ok; break;
                case DEED_EXILE: {
                    ok = (st.role == GENERAL || st.role == HERO) && st.status == IN_EXILE && st.exile_event != 0;
                    if (ok) {
                        const std::vector<std::int64_t> causes = ctx.event_causes(st.exile_event);
                        ok = std::any_of(causes.begin(), causes.end(), [&ctx](std::int64_t x) {
                            return ctx.event_kind(x) == "artifact_corrupted";
                        });
                    }
                    break;
                }
                default: break;
            }
            if (ok) {
                list.push_back(e);
            }
        }
        std::stable_sort(list.begin(), list.end(), [](const Entry& x, const Entry& y) {
            if (x.a != y.a) {
                return x.a > y.a;
            }
            if (x.b != y.b) {
                return x.b > y.b;
            }
            return x.id < y.id;
        });
        for (const Entry& e : list) {
            const std::int64_t p = place_of(ctx, side, fit, e.id);
            if (p != 0) {
                out.push_back(Candidate{e.id, fit, p});
                return out;  // the first whose place exists
            }
        }
    }
    return out;
}

std::int64_t GuildsSubsystem::guilds_side(std::int64_t kind) const {
    const std::int64_t k = def(kind).side;
    return k != 0 && side_present_[static_cast<std::size_t>(k)] ? k : 0;
}

void GuildsSubsystem::foundings(StepContext& ctx, bool last_year) {
    const std::int64_t y = ctx.year();
    const std::int64_t e = end_year_;
    figures_->sync_deeds(ctx);
    const std::vector<std::int64_t> living = figures_->living_figures();
    std::set<std::int64_t> tried;
    for (std::int64_t s = 1; s <= static_cast<std::int64_t>(defs_.size()); ++s) {
        if (by_kind_[static_cast<std::size_t>(s)] != 0) {
            continue;
        }
        const GuildDef& d = def(s);
        const std::int64_t y_open = floor_div(checked_mul(e, d.open_permille), 1000);
        if (!last_year && y < y_open) {
            continue;
        }
        std::int64_t side = guilds_side(s);
        const std::vector<Candidate> found_list = candidates(ctx, s, living, tried);
        const std::optional<Candidate> cand =
            found_list.empty() ? std::nullopt : std::optional<Candidate>(found_list.front());
        if (cand) {
            tried.insert(cand->figure);  // a figure is a candidate for at most one guild in a step
        }
        if (!last_year && y < record_year_[static_cast<std::size_t>(s)]) {  // FA-03a 1.2
            if (!cand) {
                continue;
            }
            const std::int64_t owner = ctx.state().settlement(cand->place).owner_civ;
            if (!budget(ctx, owner)) {
                continue;
            }
            const std::int64_t p = over_step(ctx, tuning_.found_permille);
            if (chance_pm(ctx.draw(keys_[FOUND], word(s), 0, 0), p)) {
                found(ctx, s, cand->figure, cand->fit, cand->place, side, occasion(ctx, s, owner));
            }
            continue;
        }
        if (cand) {
            const std::int64_t owner = ctx.state().settlement(cand->place).owner_civ;
            if (!budget(ctx, owner)) {
                continue;
            }
            found(ctx, s, cand->figure, cand->fit, cand->place, side, occasion(ctx, s, owner));
            continue;
        }
        // 4.3: a founder of record.
        const auto pick_realms = [&](std::int64_t sd) {
            std::vector<std::int64_t> out;
            const std::int64_t nc = civ_count(ctx.state());
            for (std::int64_t c = 1; c <= nc; ++c) {
                if (live(ctx, c) && of_side(ctx, sd, c) && capital_ok(ctx, c) != 0) {
                    out.push_back(c);
                }
            }
            return out;
        };
        std::vector<std::int64_t> realms = pick_realms(side);
        if (realms.empty() && last_year && side != 0) {
            side = 0;  // 4.4: no realm of its side lives; founded as a renegade
            realms = pick_realms(side);
        }
        if (realms.empty()) {
            continue;  // waits for a later step
        }
        // FA-03a 1.1: the draw runs over C_occ, the realms with an occasion, when it is not empty.
        std::vector<std::int64_t> with_occasion;
        std::map<std::int64_t, Occasion> occasions;
        for (const std::int64_t c : realms) {
            const Occasion o = occasion(ctx, s, c);
            if (o.occasion != 0) {
                with_occasion.push_back(c);
                occasions[c] = o;
            }
        }
        if (!with_occasion.empty()) {
            realms = std::move(with_occasion);
        }
        std::vector<std::int64_t> weights;
        std::int64_t total = 0;
        const State& state = ctx.state();
        const std::int64_t ns = settlement_count(state);
        for (const std::int64_t c : realms) {
            std::int64_t pop = 0;
            for (std::int64_t id = 1; id <= ns; ++id) {
                const Settlement& u = state.settlement(id);
                if (u.owner_civ == c && standing(u) && ctx.visible(u)) {
                    pop += u.population;
                }
            }
            weights.push_back(std::max<std::int64_t>(1, pop));
            total += weights.back();
        }
        const std::uint64_t u = ctx.draw(keys_[PLACE], word(s), 0, 0) % static_cast<std::uint64_t>(total);
        std::int64_t chosen = realms.back();
        std::uint64_t cumulative = 0;
        for (std::size_t i = 0; i < realms.size(); ++i) {
            cumulative += static_cast<std::uint64_t>(weights[i]);
            if (cumulative > u) {
                chosen = realms[i];
                break;
            }
        }
        if (!budget(ctx, chosen)) {
            continue;
        }
        const auto oc = occasions.find(chosen);
        found(ctx, s, 0, RECORDED, capital_ok(ctx, chosen), side, oc != occasions.end() ? oc->second : Occasion{});
    }
}

void GuildsSubsystem::found(StepContext& ctx, std::int64_t s, std::int64_t f, std::int64_t fit, std::int64_t place,
                            std::int64_t side, Occasion occ) {
    const GuildDef& d = def(s);
    const std::int64_t y = ctx.year();
    const std::int64_t g = pantheon_->next_faction_id();
    const std::int64_t h = sites_->next_site_id();
    if (fit == RECORDED) {
        f = figures_->next_figure_id();
    }
    // Copies of the place's fields (no reference is held across the writes).
    const Settlement p = ctx.state().settlement(place);
    const std::int64_t c = p.owner_civ;
    const std::int64_t culture = ctx.state().civ(c).culture;
    const bool renegade = d.side != 0 && side == 0;
    const std::int64_t cause = fit == RECORDED ? p.founding_event : figures_->standing(f).deed_event;
    EventSpec e = point_event(ctx, "guild_founded", p.region, place);
    e.participants = {guild_role(g), Participant{"founder", EntityType::figure, f}, civ_role("civilization", c),
                      Participant{"settlement", EntityType::settlement, place},
                      Participant{"site", EntityType::site, h}};
    // FA-03a 1.1: the values occasion and band; the occasion joins the causes (fit 8: in place of P's founding).
    e.values = {fit, renegade ? 1 : 0, s, g % 3, occ.occasion, guild_band(fit, s, d.side)};
    if (occ.occasion == 0) {
        e.causes = {cause};
    } else {
        std::vector<std::int64_t> causes = {fit == RECORDED ? occ.event : cause, occ.event};
        causes.erase(std::remove(causes.begin(), causes.end(), std::int64_t{0}), causes.end());
        std::stable_sort(causes.begin(), causes.end());
        causes.erase(std::unique(causes.begin(), causes.end()), causes.end());
        e.causes = std::move(causes);
    }
    const std::int64_t ev = ctx.append(e);
    if (fit == RECORDED) {
        figures_->raise_founder(ctx, f, c, d.founder_ages, ev);
    }
    Guild gr;
    gr.id = g;
    gr.kind = s;
    gr.civ = c;
    gr.founder = f;
    gr.founded_year = y;
    gr.founding_event = ev;
    gr.side = side;
    gr.renegade = renegade;
    NameResult n = guild_name(ctx, s, culture, place, f);
    gr.name = std::move(n.name);
    gr.emblem = std::move(n.emblem);
    std::string house = house_name(ctx, gr, h, place);
    MonstersSubsystem::SiteSpec spec;
    spec.id = h;
    spec.kind = 8;
    spec.name = std::move(house);
    spec.region = p.region;
    spec.x = p.x;
    spec.y = p.y;
    spec.settlement = place;
    spec.founder_civ = c;
    spec.origin_year = y;
    spec.origin_event = ev;
    sites_->open_site(spec);
    db::FactionRow row;
    row.id = g;
    row.name = gr.name;
    row.kind = 2;
    row.subkind = s;
    row.civ = c;
    row.god = 0;
    row.founder = f;
    row.seat = h;
    row.founded_year = y;
    row.founding_event = ev;
    row.ending_event = 0;
    row.ending = 0;
    row.status = 1;
    pantheon_->add_faction_seam(row);
    gr.house = h;
    gr.house_settlement = place;
    gr.house_event = ev;
    guilds_[g] = std::move(gr);
    by_kind_[static_cast<std::size_t>(s)] = g;
    ctx.state().open_relation(chapter_key(g, place), ev);
    chapters_[{g, place}] = ev;
    founders_.insert(f);
    stats_.founded += 1;
    stats_.renegade += renegade ? 1 : 0;
    stats_.by_fit[static_cast<std::size_t>(fit)] += 1;
    stats_.by_occasion[static_cast<std::size_t>(occ.occasion)] += 1;
}

// --- 5. Chapters --------------------------------------------------------------------------------------------

void GuildsSubsystem::open_chapter(StepContext& ctx, std::int64_t g, std::int64_t u, std::int64_t how,
                                   std::int64_t from, std::int64_t link, std::vector<std::int64_t> causes) {
    const Settlement s = ctx.state().settlement(u);
    EventSpec e = point_event(ctx, "chapter_opened", s.region, u);
    e.participants = {guild_role(g), civ_role("civilization", s.owner_civ),
                      Participant{"settlement", EntityType::settlement, u}};
    if (how == 1) {
        e.participants.push_back(civ_role("from", from));
    }
    e.values = {how, link, (g + u) % 3};
    causes.erase(std::remove(causes.begin(), causes.end(), std::int64_t{0}), causes.end());
    std::stable_sort(causes.begin(), causes.end());
    causes.erase(std::unique(causes.begin(), causes.end()), causes.end());
    e.causes = std::move(causes);
    const std::int64_t ev = ctx.append(e);
    ctx.state().open_relation(chapter_key(g, u), ev);
    chapters_[{g, u}] = ev;
    stats_.chapters_opened += 1;
    stats_.by_how[static_cast<std::size_t>(how)] += 1;
}

void GuildsSubsystem::close_chapter(StepContext& ctx, std::int64_t g, std::int64_t u, std::int64_t event) {
    ctx.state().close_relation(chapter_key(g, u), event);
    chapters_.erase({g, u});
    closed_at_[{g, u}] = ctx.year();
    closed_by_[{g, u}] = event;
    stats_.chapters_closed += 1;
}

void GuildsSubsystem::closings(StepContext& ctx) {
    std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::int64_t>> rows(chapters_.begin(),
                                                                                    chapters_.end());
    for (const auto& [key, opened] : rows) {
        const auto [g, u] = key;
        const Settlement s = ctx.state().settlement(u);
        const std::int64_t side = guilds_.at(g).side;
        std::int64_t ev = 0;
        if (!standing(s)) {
            ev = s.ruin_event != 0 ? s.ruin_event : s.owner_event;
        } else if (s.owner_civ == 0 || (side != 0 && !of_side(ctx, side, s.owner_civ))) {
            ev = s.owner_event;  // reading F-I5: an ownerless town closes every guild's chapter
        }
        if (ev == 0 || ev < opened) {
            continue;  // an ending event older than the row's opening waits
        }
        close_chapter(ctx, g, u, ev);
    }
}

void GuildsSubsystem::capitals(StepContext& ctx) {
    const std::int64_t y = ctx.year();
    std::vector<std::int64_t> ids;
    for (const auto& [g, gr] : guilds_) {
        (void)gr;
        ids.push_back(g);
    }
    for (const std::int64_t g : ids) {
        for (const std::int64_t c : reach(ctx, g)) {
            if (!live(ctx, c) || barred(g, c, y)) {
                continue;
            }
            const std::int64_t cap = capital_ok(ctx, c);
            if (cap == 0 || chapters_.count({g, cap}) != 0 || !budget(ctx, c)) {
                continue;
            }
            open_chapter(ctx, g, cap, 3, 0, 0, {first_chapter_event(ctx, g, c)});
        }
    }
}

void GuildsSubsystem::growth(StepContext& ctx) {
    const std::int64_t y = ctx.year();
    std::vector<std::int64_t> ids;
    for (const auto& [g, gr] : guilds_) {
        (void)gr;
        ids.push_back(g);
    }
    const State& state = ctx.state();
    for (const std::int64_t g : ids) {
        const std::int64_t min_kind = def(guilds_.at(g).kind).min_kind;
        for (const std::int64_t c : reach(ctx, g)) {
            if (!live(ctx, c) || barred(g, c, y) || chapters_in(ctx, g, c) >= tuning_.realm_chapters_max) {
                continue;
            }
            std::int64_t best = 0, best_pop = -1;
            const std::int64_t ns = settlement_count(state);
            for (std::int64_t id = 1; id <= ns; ++id) {
                const Settlement& s = state.settlement(id);
                if (s.owner_civ != c || !standing(s) || !ctx.visible(s) ||
                    static_cast<std::int64_t>(s.kind) < min_kind || chapters_.count({g, id}) != 0) {
                    continue;
                }
                if (const auto it = closed_at_.find({g, id});
                    it != closed_at_.end() && it->second > y - tuning_.reopen_years) {
                    continue;
                }
                if (s.population > best_pop) {
                    best = id;
                    best_pop = s.population;
                }
            }
            if (best == 0 || !budget(ctx, c)) {
                continue;  // no draw
            }
            if (chance_pm(ctx.draw(keys_[GROW], word(g), word(c), 0), over_step(ctx, tuning_.grow_permille))) {
                open_chapter(ctx, g, best, 0, 0, 0, {first_chapter_event(ctx, g, c)});
            }
        }
    }
}

void GuildsSubsystem::spread(StepContext& ctx) {
    const std::int64_t y = ctx.year();
    std::vector<std::int64_t> ids;
    for (const auto& [g, gr] : guilds_) {
        (void)gr;
        ids.push_back(g);
    }
    for (const std::int64_t g : ids) {
        const std::int64_t side = guilds_.at(g).side;
        const std::int64_t founded = guilds_.at(g).founded_year;
        const std::int64_t founding = guilds_.at(g).founding_event;
        const std::vector<std::int64_t> sources = reach(ctx, g);  // S, a snapshot
        const std::set<std::int64_t> source_set(sources.begin(), sources.end());
        // The opening events of the sources' first chapters, taken with S.
        std::map<std::int64_t, std::int64_t> first_event;
        for (const std::int64_t c : sources) {
            first_event[c] = first_chapter_event(ctx, g, c);
        }
        std::int64_t n = 0;
        const std::int64_t nc = civ_count(ctx.state());
        for (std::int64_t a = 1; a <= nc && n < tuning_.spread_step_max; ++a) {
            if (!live(ctx, a) || !of_side(ctx, side, a) || source_set.count(a) != 0 || barred(g, a, y)) {
                continue;
            }
            const std::int64_t t = seat_of(ctx, a);
            if (t == 0) {
                continue;
            }
            std::int64_t from = 0, link_event = 0;
            for (const Link& l : links(a)) {  // ascending civilization
                if (source_set.count(l.civ) != 0) {
                    from = l.civ;
                    link_event = l.event;
                    break;
                }
            }
            if (from != 0) {
                if (!budget(ctx, a)) {
                    continue;
                }
                if (chance_pm(ctx.draw(keys_[SPREAD], word(g), word(a), 0), over_step(ctx, tuning_.spread_permille))) {
                    std::int64_t code = 1;
                    if (link_event != 0) {
                        const std::string_view k = ctx.event_kind(link_event);
                        code = k == "trade_opened" ? 2 : (k == "vassal_submitted" ? 3 : 1);
                    }
                    open_chapter(ctx, g, t, 1, from, code, {first_event[from], link_event});
                    ++n;
                }
            } else if (y - founded >= tuning_.word_years) {
                if (!budget(ctx, a)) {
                    continue;
                }
                if (chance_pm(ctx.draw(keys_[WORD], word(g), word(a), 0), over_step(ctx, tuning_.word_permille))) {
                    open_chapter(ctx, g, t, 2, 0, 0, {founding});
                    ++n;
                }
            }
        }
    }
}

// --- 6. The mother house ---------------------------------------------------------------------------------

void GuildsSubsystem::house_moves(StepContext& ctx) {
    const std::int64_t y = ctx.year();
    std::vector<std::int64_t> ids;
    for (const auto& [g, gr] : guilds_) {
        (void)gr;
        ids.push_back(g);
    }
    const State& state = ctx.state();
    for (const std::int64_t g : ids) {
        const std::int64_t v = guilds_.at(g).house_settlement;
        if (chapters_.count({g, v}) != 0) {
            continue;
        }
        const std::int64_t side = guilds_.at(g).side;
        const std::int64_t closing = closed_by_.at({g, v});
        const std::int64_t how = ctx.event_kind(closing) == "guild_driven_out"
                                     ? 2
                                     : (closing == state.settlement(v).ruin_event ? 0 : 1);
        // FA-03a 1.5: the most populous member of the set that holds no open house of another guild, else of
        // the set as before.
        std::set<std::int64_t> other_houses;
        for (const auto& [h, hr] : guilds_) {
            if (h != g) {
                other_houses.insert(hr.house_settlement);
            }
        }
        const auto choose = [&state, &other_houses](const std::vector<std::int64_t>& set) {
            std::int64_t any = 0, any_pop = -1, vacant = 0, vacant_pop = -1;
            for (const std::int64_t id : set) {  // ascending settlement id
                const std::int64_t pop = state.settlement(id).population;
                if (pop > any_pop) {
                    any = id;
                    any_pop = pop;
                }
                if (other_houses.count(id) == 0 && pop > vacant_pop) {
                    vacant = id;
                    vacant_pop = pop;
                }
            }
            return vacant != 0 ? vacant : any;
        };
        std::vector<std::int64_t> u_set;
        for (auto it = chapters_.lower_bound({g, 0}); it != chapters_.end() && it->first.first == g; ++it) {
            const Settlement& s = state.settlement(it->first.second);
            if (standing(s) && ctx.visible(s) && live(ctx, s.owner_civ) && of_side(ctx, side, s.owner_civ)) {
                u_set.push_back(s.id);
            }
        }
        std::int64_t best = choose(u_set);
        std::int64_t opened = 0;
        if (best == 0) {
            opened = 1;
            const std::int64_t ns = settlement_count(state);
            for (int pass = 0; pass < 2 && best == 0; ++pass) {
                std::vector<std::int64_t> fallback;
                for (std::int64_t id = 1; id <= ns; ++id) {
                    const Settlement& s = state.settlement(id);
                    if (!standing(s) || !ctx.visible(s) || !live(ctx, s.owner_civ)) {
                        continue;
                    }
                    if (pass == 0 && (!of_side(ctx, side, s.owner_civ) || barred(g, s.owner_civ, y))) {
                        continue;
                    }
                    fallback.push_back(id);
                }
                best = choose(fallback);
            }
            if (best == 0) {
                continue;  // no live realm at all: the rule waits
            }
            // Integration L-G9: the fallback may land on a town that already holds an open chapter of g (one 5.1
            // has not closed, U having refused it: not visible, an owner that is not live or not of the side, a
            // closing that waits); the house then moves into that chapter and opens none (opened 0), as G12 reads.
            if (chapters_.count({g, best}) != 0) {
                opened = 0;
            }
        }
        const std::int64_t owner = state.settlement(best).owner_civ;
        if (!budget(ctx, owner)) {
            continue;
        }
        const std::int64_t h = sites_->next_site_id();
        const std::int64_t former = guilds_.at(g).house;
        std::string name = house_name(ctx, guilds_.at(g), h, best);
        const Settlement u = state.settlement(best);
        EventSpec e = point_event(ctx, "guild_house_moved", u.region, best);
        e.participants = {guild_role(g), civ_role("civilization", owner),
                          Participant{"settlement", EntityType::settlement, best},
                          Participant{"site", EntityType::site, h}, Participant{"former", EntityType::site, former},
                          Participant{"from_settlement", EntityType::settlement, v}};
        e.values = {how, opened, (g + h) % 3};
        e.causes = {closing};
        const std::int64_t ev = ctx.append(e);
        sites_->end_site_seam(former, y, ev, 7);
        MonstersSubsystem::SiteSpec spec;
        spec.id = h;
        spec.kind = 8;
        spec.name = std::move(name);
        spec.region = u.region;
        spec.x = u.x;
        spec.y = u.y;
        spec.settlement = best;
        spec.founder_civ = owner;
        spec.origin_year = y;
        spec.origin_event = ev;
        sites_->open_site(spec);
        Guild& gr = guilds_.at(g);
        gr.house = h;
        gr.house_settlement = best;
        gr.house_event = ev;
        if (opened == 1) {
            ctx.state().open_relation(chapter_key(g, best), ev);
            chapters_[{g, best}] = ev;
        }
        stats_.houses_moved += 1;
    }
}

// --- 7. Driven out ----------------------------------------------------------------------------------------

void GuildsSubsystem::driving_out(StepContext& ctx) {
    const std::int64_t y = ctx.year();
    std::vector<std::int64_t> ids;
    for (const auto& [g, gr] : guilds_) {
        (void)gr;
        ids.push_back(g);
    }
    for (const std::int64_t g : ids) {
        const std::vector<std::int64_t> r = reach(ctx, g);
        if (r.size() < 2) {
            continue;
        }
        const std::int64_t kind = guilds_.at(g).kind;
        const std::int64_t founding_realm = guilds_.at(g).civ;
        const bool hidden = def(kind).hidden == 1;
        for (const std::int64_t c : r) {
            if (!live(ctx, c)) {
                continue;
            }
            const FigureView::ReignBrief rb = figures_->reign_brief(c);
            std::int64_t m = -1, cause = 0;
            if (rb.corrupt_event != 0 && kind != 6) {
                m = 1;
                cause = rb.corrupt_event;
            }
            if (m < 0 && conflict_ != nullptr && founding_realm != c && live(ctx, founding_realm)) {
                // Reading F-I6: the founding realm is a principal of an open war of c on the other side.
                for (const ConflictWar& w : conflict_->wars()) {  // declaration order: ascending
                    if (!w.open || (w.attacker != founding_realm && w.defender != founding_realm)) {
                        continue;
                    }
                    const std::int64_t foe_side = w.attacker == founding_realm ? 1 : 0;  // 1 attacker's, 0 defender's
                    std::int64_t c_side = -1;
                    if (w.attacker == c) {
                        c_side = 1;
                    } else if (w.defender == c) {
                        c_side = 0;
                    } else {
                        for (const ConflictAlly& a : w.allies) {
                            if (a.open && a.civ == c) {
                                c_side = a.side;
                            }
                        }
                    }
                    if (c_side >= 0 && c_side != foe_side) {
                        m = 2;
                        cause = w.declared;
                        break;
                    }
                }
            }
            if (m < 0 && hidden && figures_->temper(c) == 4) {
                m = 0;
                if (rb.figure != 0) {
                    const std::int64_t se = figures_->figure_start_event(rb.figure);
                    if (se != 0 && ctx.event_kind(se) == "came_to_rule") {
                        cause = se;
                    }
                }
            }
            if (m < 0 || !budget(ctx, c)) {
                continue;  // no motive: no draw
            }
            // FA-03a 1.4: per million per guild, realm and step; Q4: min(1000000, p x L).
            std::int64_t p = std::min<std::int64_t>(
                PPM, floor_div(checked_mul(tuning_.drive_ppm, tuning_.drive_motive_permille[static_cast<std::size_t>(m)]),
                               1000));
            if (ctx.step() == Step::q4) {
                p = std::min<std::int64_t>(PPM, checked_mul(p, ctx.years()));
            }
            if (!chance_ppm(ctx.draw(keys_[DRIVE], word(g), word(c), 0), p)) {
                continue;
            }
            std::vector<std::int64_t> towns;
            for (auto it = chapters_.lower_bound({g, 0}); it != chapters_.end() && it->first.first == g; ++it) {
                if (ctx.state().settlement(it->first.second).owner_civ == c) {
                    towns.push_back(it->first.second);  // ascending settlement
                }
            }
            std::vector<std::int64_t> causes = {first_chapter_event(ctx, g, c), cause};
            causes.erase(std::remove(causes.begin(), causes.end(), std::int64_t{0}), causes.end());
            std::stable_sort(causes.begin(), causes.end());
            causes.erase(std::unique(causes.begin(), causes.end()), causes.end());
            EventSpec e = point_event(ctx, "guild_driven_out", 0, 0);
            e.participants = {civ_role("civilization", c), guild_role(g)};
            for (const std::int64_t u : towns) {  // FA-03a 1.3: the towns, ascending
                e.participants.push_back(Participant{"settlement", EntityType::settlement, u});
            }
            e.values = {m, static_cast<std::int64_t>(towns.size()), (g + c) % 3};
            e.causes = std::move(causes);
            const std::int64_t ev = ctx.append(e);
            for (const std::int64_t u : towns) {
                close_chapter(ctx, g, u, ev);
            }
            bars_[{g, c}] = y + tuning_.return_years;
            pending_[{g, c}] = ev;  // FA-03a 1.3
            stats_.driven_out += 1;
            break;  // at most one per guild and step
        }
    }
}

// --- FA-03a 1.3: returns ------------------------------------------------------------------------------------

void GuildsSubsystem::returns(StepContext& ctx) {
    const std::int64_t y = ctx.year();
    const std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::int64_t>> entries(pending_.begin(),
                                                                                             pending_.end());
    const State& state = ctx.state();
    for (const auto& [key, driven] : entries) {  // ascending (g, c)
        const auto [g, c] = key;
        if (barred(g, c, y)) {
            continue;
        }
        const std::vector<std::int64_t> r = reach(ctx, g);
        const bool reached = std::find(r.begin(), r.end(), c) != r.end();
        const std::int64_t side = guilds_.at(g).side;
        if (!live(ctx, c) || reached || !of_side(ctx, side, c)) {
            stats_.returns_dropped += reached ? 1 : 0;
            pending_.erase(key);  // no event, no draw
            continue;
        }
        if (ctx.event_year(driven) >= y) {
            continue;  // reading: a return comes in a later year than its driving-out (G10)
        }
        // t: the most populous of c's standing visible towns the 134 named, else cap(c), else c's most populous.
        std::int64_t t = 0, t_pop = -1;
        for (const std::int64_t u : ctx.event_participants(driven, "settlement")) {
            if (standing_visible(ctx, u) && state.settlement(u).owner_civ == c && state.settlement(u).population > t_pop) {
                t = u;
                t_pop = state.settlement(u).population;
            }
        }
        if (t == 0) {
            t = seat_of(ctx, c);
        }
        if (t == 0 || !budget(ctx, c)) {
            continue;  // waits
        }
        const std::int64_t p = over_step(ctx, tuning_.return_permille);
        if (chance_pm(ctx.draw(keys_[RETURN], word(g), word(c), 0), p)) {
            open_chapter(ctx, g, t, 5, 0, 0, {driven});
            pending_.erase(key);
            stats_.returns += 1;
        }
    }
}

// --- 8. The end of history ------------------------------------------------------------------------------

void GuildsSubsystem::end_sweep(StepContext& ctx) {
    const std::int64_t y = ctx.year();
    std::vector<std::int64_t> ids;
    for (const auto& [g, gr] : guilds_) {
        (void)gr;
        ids.push_back(g);
    }
    for (const std::int64_t g : ids) {
        if (guilds_.at(g).renegade) {
            continue;
        }
        const std::int64_t side = guilds_.at(g).side;
        const std::int64_t founding = guilds_.at(g).founding_event;
        const std::int64_t nc = civ_count(ctx.state());
        for (std::int64_t c = 1; c <= nc; ++c) {
            if (!live(ctx, c) || !of_side(ctx, side, c) || barred(g, c, y)) {
                continue;
            }
            const std::int64_t cap = capital_ok(ctx, c);
            if (cap == 0 || chapters_.count({g, cap}) != 0) {
                continue;
            }
            open_chapter(ctx, g, cap, 4, 0, 0, {founding});
        }
    }
}

}  // namespace worldgen::history
