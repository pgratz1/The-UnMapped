// Figures (spec docs/specs/p5-06-figures.md): ruling lines, rulers named by
// deed, disputed successions and exiles, generals, heroes, casters, regnal
// numbers and epithets.
//
// Every collection is a vector indexed by id or a std::map keyed by ids;
// loops over State run by id up to a count taken before the loop; relations
// are closed on key copies (6.13 item 1).

#include "worldgen/history/figures.hpp"

#include <algorithm>
#include <array>
#include <set>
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
#include "worldgen/history/monsters.hpp"
#include "worldgen/history/peoples.hpp"
#include "worldgen/history/renaming.hpp"
#include "worldgen/stages/regions.hpp"

namespace worldgen::history {

using namespace conflict_detail;

namespace {

constexpr std::array<Step, 4> STEPS = {Step::t3, Step::t4, Step::t6, Step::q4};

constexpr std::int64_t FIG = static_cast<std::int64_t>(EntityType::figure);
constexpr std::int64_t CIV = static_cast<std::int64_t>(EntityType::civilization);

// The streams of 3, in the order of 14, index into keys_.
enum FigureStream : std::size_t {
    REIGN = 0,
    REGNAL,
    LIFE,
    APPOINT,
    SKILL,
    FALL,
    EXILE,
    HERO,
    CASTER,
    BOOK,
    BLIGHT,
    TOWER_NAME,
    NAMES_PERSON,
    NAMES_BOOK,
    HERO_FALL_UNUSED,  // hist.monsters.hero_fall is drawn by the monsters
};
constexpr std::array<std::string_view, 15> STREAM_NAMES = {
    streams::hist_figures_reign,      streams::hist_figures_regnal,  streams::hist_figures_life,
    streams::hist_figures_appoint,    streams::hist_figures_skill,   streams::hist_figures_fall,
    streams::hist_figures_exile,      streams::hist_figures_hero,    streams::hist_figures_caster,
    streams::hist_figures_book,       streams::hist_figures_blight,  streams::hist_figures_tower_name,
    streams::hist_names_person,       streams::hist_names_book,      streams::hist_monsters_hero_fall,
};

constexpr std::array<std::string_view, TEMPERS> TEMPER_KEYS = {"steady", "warlike", "peaceable", "grasping", "just"};
constexpr std::array<std::string_view, 15> DEED_KEYS = {
    "founded_years", "wars_won",         "conquests",  "betrayals", "realm_fell", "reign_permille", "battles_won",
    "battles_unbeaten", "slew_might", "exiled",    "books",     "blights",    "corrupted", "cast_out",
    "order"};  // FA-04 3.4: a ruler who founded a knightly order
constexpr std::array<std::string_view, 5> ROLE_KEYS = {"ruler", "claimant", "general", "hero", "caster"};
constexpr std::string_view ROOT_SLOT = "{root}";
constexpr std::string_view SLAYER = "{slayer}";

enum Role : std::int64_t {
    RULER = 1,
    CLAIMANT = 2,
    GENERAL = 3,
    HERO_ROLE = 4,
    CASTER_ROLE = 5,
    CHAMPION_ROLE = 6,  // P5-08 9
    PROPHET_ROLE = 7,
    SMITH_ROLE = 8,  // P5-11 9
    FOUNDER_ROLE = 9,  // FA-03 3.2
};
enum Status : std::int64_t { ALIVE = 1, IN_EXILE = 2, DIED = 3, FELL = 4, SLAIN = 5, FELL_WITH_REALM = 6 };

bool chance_ppm(std::uint64_t u, std::int64_t p) {
    constexpr std::int64_t ONE_RAW = std::int64_t{1} << 32;
    const std::int64_t raw =
        std::min(ONE_RAW, floor_div(checked_mul(std::max<std::int64_t>(0, p), ONE_RAW), 1000000));
    return chance(u, Fx::from_raw(raw));
}

std::size_t index_of(std::span<const std::string_view> keys, std::string_view key) {
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (keys[i] == key) {
            return i;
        }
    }
    fail("history: figures: '" + std::string(key) + "' is not a known key");
}

std::array<std::int64_t, TEMPERS> temper_record(const data::Record& r) {
    std::array<std::int64_t, TEMPERS> out{};
    for (std::size_t t = 0; t < TEMPERS; ++t) {
        out[t] = r.get_int(TEMPER_KEYS[t]);
    }
    return out;
}

RelationKey figure_civ_key(std::int64_t figure, std::int64_t civ, std::string_view kind) {
    return RelationKey{FIG, figure, CIV, civ, std::string(kind)};
}

RelationKey figure_pair_key(std::int64_t a, std::int64_t b, std::string_view kind) {
    return RelationKey{FIG, a, FIG, b, std::string(kind)};
}

Participant fig_role(std::string_view role, std::int64_t figure) {
    return Participant{role, EntityType::figure, figure};
}

}  // namespace

std::span<const std::string_view> figure_deed_keys() noexcept {
    return DEED_KEYS;
}

FiguresTuning figures_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::HISTORY_KIND, data::HISTORY_FIGURES_ID);
    if (d == nullptr) {
        fail("history: tuning: the content has no definition history.figures");
    }
    const data::Record& r = d->record;
    FiguresTuning t;
    t.name_rulers = r.get_bool("name_rulers");
    t.reign_min_permille = r.get_int("reign_min_permille");
    t.reign_span_permille = r.get_int("reign_span_permille");
    t.accession_age_permille = r.get_int("accession_age_permille");
    t.accession_span_permille = r.get_int("accession_span_permille");
    t.temper_strain_permille = temper_record(r.get_record("temper_strain_permille"));
    t.temper_allied_permille = temper_record(r.get_record("temper_allied_permille"));
    t.temper_spoils_permille = temper_record(r.get_record("temper_spoils_permille"));
    t.short_reign_permille = r.get_int("short_reign_permille");
    t.short_reign_split_permille = r.get_int("short_reign_split_permille");
    t.exile_permille = r.get_int("exile_permille");
    t.exile_hops = r.get_int("exile_hops");
    t.general_scale_permille = r.get_int("general_scale_permille");
    t.skill_min = r.get_int("skill_min");
    t.skill_max = r.get_int("skill_max");
    t.career_permille = r.get_int("career_permille");
    t.fall_loser_permille = r.get_int("fall_loser_permille");
    t.fall_winner_permille = r.get_int("fall_winner_permille");
    t.general_age_permille = r.get_int("general_age_permille");
    t.general_age_span_permille = r.get_int("general_age_span_permille");
    t.hero_age_permille = r.get_int("hero_age_permille");
    t.hero_age_span_permille = r.get_int("hero_age_span_permille");
    t.life_min_permille = r.get_int("life_min_permille");
    t.life_span_permille = r.get_int("life_span_permille");
    t.hero_scale_permille = r.get_int("hero_scale_permille");
    t.hero_hunt_permille = r.get_int("hero_hunt_permille");
    t.hero_might_permille = r.get_int("hero_might_permille");
    t.hero_fall_permille = r.get_int("hero_fall_permille");
    t.caster_ppm = r.get_int("caster_ppm");
    t.caster_age_permille = r.get_int("caster_age_permille");
    t.caster_age_span_permille = r.get_int("caster_age_span_permille");
    t.book_permille = r.get_int("book_permille");
    t.books_max = r.get_int("books_max");
    t.blight_ppm = r.get_int("blight_ppm");
    t.blight_toll_permille = r.get_int("blight_toll_permille");
    t.blight_strong_dead = r.get_int("blight_strong_dead");  // FA-01 13.3
    t.blight_great_dead = r.get_int("blight_great_dead");
    t.regnal_max = r.get_int("regnal_max");
    for (const data::Value& v : r.get_array("epithets")) {
        const data::Record& e = v.as_record();
        EpithetRule rule;
        rule.role = static_cast<std::int64_t>(index_of(ROLE_KEYS, e.get_string("role"))) + 1;
        rule.deed = static_cast<std::int64_t>(index_of(DEED_KEYS, e.get_string("deed")));
        rule.min = e.get_int("min");
        rule.substantial = e.get_int("substantial");
        rule.text = e.get_string("text");
        t.epithets.push_back(std::move(rule));
    }
    t.epithet_repeat_max = r.get_int("epithet_repeat_max");
    t.tower_spacing_permille = r.get_int("tower_spacing_permille");
    t.hero_return_years = r.get_int("hero_return_years");
    t.tower_lapse_years = r.get_int("tower_lapse_years");  // P5-08 12.6
    t.smith_age_permille = r.get_int("smith_age_permille");  // P5-11 4.3
    t.smith_age_span_permille = r.get_int("smith_age_span_permille");
    return t;
}

// --- Setup ------------------------------------------------------------------------------------------

FiguresSubsystem::FiguresSubsystem(PeoplesSubsystem& peoples, const data::ContentSet& content)
    : FiguresSubsystem(peoples, figures_tuning_from(content)) {}

FiguresSubsystem::FiguresSubsystem(PeoplesSubsystem& peoples, FiguresTuning tuning)
    : peoples_(peoples), tuning_(std::move(tuning)) {
    if (tuning_.skill_min > tuning_.skill_max) {
        fail("history: figures: skill_min is above skill_max");
    }
}

std::span<const Step> FiguresSubsystem::steps() const {
    return STEPS;
}

void FiguresSubsystem::prepare(const StepContext& ctx) {
    if (prepared_) {
        return;
    }
    const HistoryInputs& in = ctx.inputs();
    for (std::size_t i = 0; i < STREAM_NAMES.size(); ++i) {
        keys_[i] = stream_key(in.seed, STREAM_NAMES[i]);
    }
    end_year_ = in.params.span;
    for (const db::RaceRow& row : in.races) {
        const data::Definition* d = ctx.content().find(data::RACE_KIND, row.key);
        if (d == nullptr) {
            fail("history: figures: race '" + row.key + "' is not in the content");
        }
        RaceData r;
        r.id = row.id;
        r.lifespan = std::max<std::int64_t>(1, row.lifespan_years);
        r.generation = std::max<std::int64_t>(1, row.generation_years);
        r.awakening = row.awakening_year.value_or(0);
        r.temper_weights = temper_record(d->record.get_record("temper_weights"));
        r.general = d->record.get_int("general_permille");
        r.hero = d->record.get_int("hero_permille");
        r.magic = d->record.get_int("magic_permille");
        // 7.2: mean_r, once per race.
        std::int64_t sum_w = 0;
        std::int64_t sum = 0;
        for (std::size_t t = 0; t < TEMPERS; ++t) {
            sum_w = checked_add(sum_w, r.temper_weights[t]);
            sum = checked_add(sum, checked_mul(r.temper_weights[t], tuning_.temper_strain_permille[t]));
        }
        r.mean_strain = sum_w > 0 ? floor_div(sum, sum_w) : 1000;
        races_.push_back(r);
    }
    std::stable_sort(races_.begin(), races_.end(), [](const RaceData& a, const RaceData& b) { return a.id < b.id; });
    for (const db::CultureRow& row : in.cultures) {
        const data::Definition* d = ctx.content().find(data::CULTURE_KIND, row.key);
        if (d == nullptr) {
            fail("history: figures: culture '" + row.key + "' is not in the content");
        }
        cultures_.push_back(CultureData{row.id, row.key, culture_naming_from(d->record.get_record("naming"))});
    }
    std::stable_sort(cultures_.begin(), cultures_.end(),
                     [](const CultureData& a, const CultureData& b) { return a.id < b.id; });
    if (sites_ != nullptr) {
        for (const MonsterKindDef& k : sites_->kinds()) {
            monster_kinds_.emplace_back(k.might, k.slayer_epithet);
        }
    }
    placenames_ = stages::placename_data_from(ctx.content());
    prepared_ = true;
}

const FiguresSubsystem::RaceData& FiguresSubsystem::race(std::int64_t race_id) const {
    const auto it = std::lower_bound(races_.begin(), races_.end(), race_id,
                                     [](const RaceData& r, std::int64_t id) { return r.id < id; });
    if (it == races_.end() || it->id != race_id) {
        fail("history: figures: race " + int_text(race_id) + " does not exist");
    }
    return *it;
}

const FiguresSubsystem::CultureData& FiguresSubsystem::culture(std::int64_t culture_id) const {
    const auto it = std::lower_bound(cultures_.begin(), cultures_.end(), culture_id,
                                     [](const CultureData& c, std::int64_t id) { return c.id < id; });
    if (it == cultures_.end() || it->id != culture_id) {
        fail("history: figures: culture " + int_text(culture_id) + " does not exist");
    }
    return *it;
}

FiguresSubsystem::Figure& FiguresSubsystem::figure(std::int64_t id) {
    if (id < 1 || static_cast<std::size_t>(id) > figures_.size()) {
        fail("history: figures: figure " + int_text(id) + " does not exist");
    }
    return figures_[static_cast<std::size_t>(id - 1)];
}

const FiguresSubsystem::Figure& FiguresSubsystem::figure(std::int64_t id) const {
    if (id < 1 || static_cast<std::size_t>(id) > figures_.size()) {
        fail("history: figures: figure " + int_text(id) + " does not exist");
    }
    return figures_[static_cast<std::size_t>(id - 1)];
}

FiguresSubsystem::Line& FiguresSubsystem::line(std::int64_t civ) {
    if (civ < 1) {
        fail("history: figures: civilization " + int_text(civ) + " does not exist");
    }
    if (static_cast<std::size_t>(civ) > lines_.size()) {
        lines_.resize(static_cast<std::size_t>(civ));
        hero_.resize(static_cast<std::size_t>(civ), 0);
        caster_.resize(static_cast<std::size_t>(civ), 0);
        last_caster_death_.resize(static_cast<std::size_t>(civ), 0);
        champion_.resize(static_cast<std::size_t>(civ), 0);
    }
    return lines_[static_cast<std::size_t>(civ - 1)];
}

const FiguresSubsystem::Line* FiguresSubsystem::line_if(std::int64_t civ) const {
    if (civ < 1 || static_cast<std::size_t>(civ) > lines_.size() || !lines_[static_cast<std::size_t>(civ - 1)].has) {
        return nullptr;
    }
    return &lines_[static_cast<std::size_t>(civ - 1)];
}

bool FiguresSubsystem::alive_visible(const StepContext& ctx, std::int64_t civ) const {
    const Civilization& c = ctx.state().civ(civ);
    return !c.ended_year && ctx.visible(c);
}

FiguresSubsystem::Tally& FiguresSubsystem::tally_of(std::int64_t civ) {
    Line& l = line(civ);
    if (l.reign.figure != 0) {
        return figure(l.reign.figure).tally;
    }
    return l.reign.tally;
}

// --- FigureView (7.1) ------------------------------------------------------------------------------

std::int64_t FiguresSubsystem::strain_permille(std::int64_t civ) const {
    const Line* l = line_if(civ);
    if (l == nullptr) {
        return 1000;
    }
    const auto t = static_cast<std::size_t>(tau(*l));
    return floor_div(checked_mul(tuning_.temper_strain_permille[t], 1000),
                     std::max<std::int64_t>(1, race(l->race).mean_strain));
}

std::int64_t FiguresSubsystem::allied_strain_permille(std::int64_t civ) const {
    const Line* l = line_if(civ);
    return l == nullptr ? 1000 : tuning_.temper_allied_permille[static_cast<std::size_t>(tau(*l))];
}

std::int64_t FiguresSubsystem::spoils_permille(std::int64_t civ) const {
    const Line* l = line_if(civ);
    return l == nullptr ? 0 : tuning_.temper_spoils_permille[static_cast<std::size_t>(tau(*l))];
}

std::int64_t FiguresSubsystem::temper(std::int64_t civ) const {
    const Line* l = line_if(civ);
    return l == nullptr ? -1 : tau(*l);
}

// P5-11 r2 7.7: the one place the corrupted temper enters.
std::int64_t FiguresSubsystem::tau(const Line& l) noexcept {
    return l.reign.corrupt_temper >= 0 ? l.reign.corrupt_temper : l.reign.temper;
}

FigureView::ReignBrief FiguresSubsystem::reign_brief(std::int64_t civ) const {
    const Line* l = line_if(civ);
    if (l == nullptr) {
        return {};
    }
    return ReignBrief{l->reign.number,         l->reign.start,          l->reign.figure, l->reign.corrupt_event,
                      l->reign.corrupt_artifact, l->reign.temper, l->reign.corrupt_temper};
}

std::int64_t FiguresSubsystem::reign_permille(std::int64_t civ, std::int64_t year) const {
    const Line* l = line_if(civ);
    if (l == nullptr || l->reign.number == 0) {
        return 0;
    }
    return floor_div(checked_mul(std::max<std::int64_t>(0, year - l->reign.start), 1000),
                     std::max<std::int64_t>(1, race(l->race).generation));
}

std::int64_t FiguresSubsystem::spoils_permille_drawn(std::int64_t civ) const {
    const Line* l = line_if(civ);
    // P5-11b 9 (P5-11a audit A1): 0 with no reign.
    return l == nullptr || l->reign.number == 0
               ? 0
               : tuning_.temper_spoils_permille[static_cast<std::size_t>(l->reign.temper)];
}

void FiguresSubsystem::cast_out(StepContext& ctx, std::int64_t f, std::int64_t c, std::int64_t event) {
    const std::string refusal = "history: figures: cast_out: figure " + int_text(f) + " of civilization " +
                                int_text(c) + " cannot cast out by event " + int_text(event);
    if (figure_exists(f) && figure(f).role != RULER) {
        const Figure& x = figure(f);
        if ((x.status != ALIVE && x.status != IN_EXILE) || (x.role != GENERAL && x.role != HERO_ROLE) ||
            x.bearer_corrupted) {
            fail(refusal);
        }
        figure(f).bearer_cast_out = true;
        return;
    }
    const Line* l = line_if(c);
    if (l == nullptr || l->reign.number == 0 || ctx.state().civ(c).ended_year || l->reign.corrupt_event != 0) {
        fail(refusal);
    }
    const std::int64_t reigning = l->reign.figure;  // copied before name_reign appends a figure
    // 6.4 rule 3 (with artifact_cast_out): an unnamed reign is named by the deed.
    if (reigning == 0) {
        if (!tuning_.name_rulers || f != next_figure_id()) {
            fail(refusal);
        }
        const std::int64_t id = name_reign(ctx, c, event);
        if (id != f) {
            fail(refusal);
        }
        ctx.state().open_relation(figure_civ_key(id, c, "ruled"), event);
    } else if (reigning != f) {
        fail(refusal);
    }
    tally_of(c).cast_out = 1;
}

// FA-04 3.4: the ruler of c founds a knightly order with its order_founded `event` (the deed order). A recorded
// reign must be `figure`'s; an unnamed one is recorded by the deed with id `figure` (the next figure id) and
// start_event `event`, as cast_out records a ruler (P5-11a 5.4), with no epithet.
void FiguresSubsystem::found_order(StepContext& ctx, std::int64_t f, std::int64_t c, std::int64_t event) {
    const std::string refusal = "history: figures: found_order: figure " + int_text(f) + " of civilization " +
                                int_text(c) + " cannot found an order by event " + int_text(event);
    const Line* l = line_if(c);
    if (l == nullptr || l->reign.number == 0 || ctx.state().civ(c).ended_year) {
        fail(refusal);
    }
    const std::int64_t reigning = l->reign.figure;  // copied before name_reign appends a figure
    if (reigning == 0) {
        if (f != next_figure_id()) {
            fail(refusal);
        }
        const std::int64_t id = name_reign(ctx, c, event);
        if (id != f) {
            fail(refusal);
        }
        ctx.state().open_relation(figure_civ_key(id, c, "ruled"), event);
    } else if (reigning != f) {
        fail(refusal);
    }
    tally_of(c).order = 1;
}

std::int64_t FiguresSubsystem::figure_death_event(std::int64_t f) const {
    return figure_exists(f) ? figure(f).death_event : 0;
}

std::int64_t FiguresSubsystem::realm_hero(std::int64_t civ) const {
    return civ >= 1 && static_cast<std::size_t>(civ) <= hero_.size() ? hero_[static_cast<std::size_t>(civ - 1)] : 0;
}

void FiguresSubsystem::corrupt_reign(StepContext& ctx, std::int64_t c, std::int64_t artifact, std::int64_t temper,
                                     std::int64_t event) {
    const Line* l = line_if(c);
    if (l == nullptr || ctx.state().civ(c).ended_year || l->reign.corrupt_event != 0 ||
        (temper != 1 && temper != 3)) {
        fail("history: figures: corrupt_reign: civilization " + int_text(c) + " cannot be corrupted by event " +
             int_text(event));
    }
    // 6.4 rule 3 (with artifact_corrupted): an unnamed reign is named by the deed.
    if (l->reign.figure == 0 && tuning_.name_rulers) {
        const std::int64_t f = name_reign(ctx, c, event);
        ctx.state().open_relation(figure_civ_key(f, c, "ruled"), event);
    }
    Line& lw = line(c);
    lw.reign.corrupt_temper = temper;
    lw.reign.corrupt_event = event;
    lw.reign.corrupt_artifact = artifact;
    tally_of(c).corrupted = 1;  // was_corrupted, with the reign's other tallies
}

void FiguresSubsystem::lift_corruption(std::int64_t c) {
    if (c < 1 || static_cast<std::size_t>(c) > lines_.size()) {
        return;
    }
    Reign& r = lines_[static_cast<std::size_t>(c - 1)].reign;
    r.corrupt_temper = -1;
    r.corrupt_event = 0;
    r.corrupt_artifact = 0;
}

void FiguresSubsystem::corrupt_bearer(StepContext& ctx, std::int64_t f, std::int64_t event) {
    if (!figure_exists(f) || figure(f).status != ALIVE || (figure(f).role != GENERAL && figure(f).role != HERO_ROLE) ||
        figure(f).bearer_corrupted) {
        fail("history: figures: corrupt_bearer: figure " + int_text(f) + " cannot be corrupted by event " +
             int_text(event));
    }
    Figure& x = figure(f);
    x.bearer_corrupted = true;
    if (x.role != HERO_ROLE) {
        return;  // a general keeps serving its war
    }
    // An outlaw in the wilds: status 2 without host, its place the event's
    // region (6.9: its death is `how` 2 there); no longer its realm's hero.
    x.status = IN_EXILE;
    x.host = 0;
    x.host_region = ctx.event_region(event);
    const auto ci = static_cast<std::size_t>(x.civ - 1);
    if (x.civ >= 1 && ci < hero_.size() && hero_[ci] == f) {
        hero_[ci] = 0;
    }
}

std::int64_t FiguresSubsystem::split_bonus_permille(std::int64_t civ, std::int64_t year) const {
    const Line* l = line_if(civ);
    if (l == nullptr) {
        return 0;
    }
    // 7.4 with P5-04a 11 item 8 (P5-06 audit A3): the crisis year, passed by
    // the caller, against the current reign's start.
    const std::int64_t short_years =
        floor_div(checked_mul(tuning_.short_reign_permille, race(l->race).generation), 1000);
    return year - l->reign.start < short_years ? tuning_.short_reign_split_permille : 0;
}

FigureView::General FiguresSubsystem::general_of(std::int64_t war, std::int64_t civ) const {
    const auto it = wars_.find(war);
    if (it == wars_.end()) {
        return {};
    }
    const KnownWar& w = it->second;
    const std::int64_t f = civ == w.attacker ? w.general[0] : (civ == w.defender ? w.general[1] : 0);
    if (f == 0) {
        return {};
    }
    return General{f, figure(f).skill};
}

FigureView::Hero FiguresSubsystem::hero_of(std::int64_t civ) const {
    std::int64_t f = 0;
    if (civ >= 1 && static_cast<std::size_t>(civ) <= hero_.size()) {
        f = hero_[static_cast<std::size_t>(civ - 1)];
    }
    // P5-08 7.5 (lead ruling PN5): a living champion hunts ahead of the hero.
    if (const std::int64_t ch = champion_of(civ); ch != 0) {
        f = ch;
    }
    if (f == 0) {
        return {};
    }
    return Hero{f, tuning_.hero_hunt_permille, tuning_.hero_might_permille, tuning_.hero_fall_permille};
}

std::int64_t FiguresSubsystem::champion_of(std::int64_t civ) const {
    if (civ < 1 || static_cast<std::size_t>(civ) > champion_.size()) {
        return 0;
    }
    const std::int64_t f = champion_[static_cast<std::size_t>(civ - 1)];
    return f != 0 && figure(f).status == ALIVE ? f : 0;
}

std::int64_t FiguresSubsystem::caster_of(std::int64_t civ) const {
    if (civ < 1 || static_cast<std::size_t>(civ) > caster_.size()) {
        return 0;
    }
    const std::int64_t f = caster_[static_cast<std::size_t>(civ - 1)];
    return f != 0 && figure(f).status == ALIVE ? f : 0;
}

std::int64_t FiguresSubsystem::ruler_figure(std::int64_t civ) const {
    const Line* l = line_if(civ);
    if (l == nullptr || l->reign.figure == 0) {
        return 0;
    }
    return figure(l->reign.figure).status == ALIVE ? l->reign.figure : 0;
}

void FiguresSubsystem::raise_divine(StepContext& ctx, std::int64_t f, std::int64_t role, std::int64_t c,
                                    std::int64_t event, std::string_view epithet) {
    prepare(ctx);
    if (f != next_figure_id() || (role != CHAMPION_ROLE && role != PROPHET_ROLE)) {
        fail("history: figures: raise_divine: figure " + int_text(f) + " of role " + int_text(role) +
             " is not the next champion or prophet");
    }
    (void)line(c);  // the per-civilization vectors
    const std::int64_t id = new_figure(ctx, role, c);
    if (role == CHAMPION_ROLE) {
        life_draws(ctx, id, tuning_.hero_age_permille, tuning_.hero_age_span_permille);
    } else {
        life_draws(ctx, id, tuning_.caster_age_permille, tuning_.caster_age_span_permille);
    }
    draw_person_name(ctx, id);
    Figure& fig = figure(id);
    fig.start_event = event;
    if (role == CHAMPION_ROLE) {
        fig.skill = std::max<std::int64_t>(1, tuning_.skill_max);
        fig.epithet = std::string(epithet);
        champion_[static_cast<std::size_t>(c - 1)] = id;
        champion_to_war(ctx, id, c, event);
    }
}

void FiguresSubsystem::raise_maker(StepContext& ctx, std::int64_t f, std::int64_t c, std::int64_t event) {
    prepare(ctx);
    if (f != next_figure_id()) {
        fail("history: figures: raise_maker: figure " + int_text(f) + " is not the next figure");
    }
    (void)line(c);  // the per-civilization vectors
    const std::int64_t id = new_figure(ctx, SMITH_ROLE, c);
    life_draws(ctx, id, tuning_.smith_age_permille, tuning_.smith_age_span_permille);
    draw_person_name(ctx, id);
    figure(id).start_event = event;
}

void FiguresSubsystem::raise_founder(StepContext& ctx, std::int64_t f, std::int64_t c, std::int64_t ages,
                                     std::int64_t event) {
    prepare(ctx);
    if (f != next_figure_id() || ages < GENERAL || ages > CASTER_ROLE) {
        fail("history: figures: raise_founder: figure " + int_text(f) + " is not the next figure");
    }
    (void)line(c);  // the per-civilization vectors
    const std::int64_t id = new_figure(ctx, FOUNDER_ROLE, c);
    if (ages == GENERAL) {
        life_draws(ctx, id, tuning_.general_age_permille, tuning_.general_age_span_permille);
    } else if (ages == HERO_ROLE) {
        life_draws(ctx, id, tuning_.hero_age_permille, tuning_.hero_age_span_permille);
    } else {
        life_draws(ctx, id, tuning_.caster_age_permille, tuning_.caster_age_span_permille);
    }
    draw_person_name(ctx, id);
    figure(id).start_event = event;
}

std::vector<std::int64_t> FiguresSubsystem::living_figures() const {
    std::vector<std::int64_t> out;
    for (const Figure& x : figures_) {  // ascending id
        if (x.status == ALIVE || x.status == IN_EXILE) {
            out.push_back(x.id);
        }
    }
    return out;
}

FigureView::Standing FiguresSubsystem::standing(std::int64_t f) const {
    if (!figure_exists(f)) {
        return {};
    }
    const Figure& x = figure(f);
    Standing s;
    s.role = x.role;
    s.civ = x.civ;
    s.status = x.status;
    s.skill = x.role == GENERAL ? x.skill : 0;
    s.battles_won = x.battles_won;
    s.slain = x.slain;
    s.tower = caster_site(f);
    s.host = x.status == IN_EXILE ? x.host : 0;
    // Reading F-I3: the region of an exile or outlaw (status 2); 0 otherwise
    // (the guilds read a capital's region from the state themselves).
    s.place_region = x.status == IN_EXILE ? x.host_region : 0;
    s.deed_event = x.deed_event != 0 ? x.deed_event : x.start_event;
    s.exile_event = x.exile_event;
    s.bearer_corrupted = x.bearer_corrupted;
    return s;
}

void FiguresSubsystem::sync_deeds(const StepContext& ctx) {
    const std::int64_t last = ctx.last_event_id();
    for (std::int64_t e = deed_cursor_; e <= last; ++e) {
        const std::string_view k = ctx.event_kind(e);
        std::array<std::string_view, 2> roles{};
        if (k == "battle_led") {
            roles = {"winner_general", "loser_general"};
        } else if (k == "hero_rose" || k == "tower_founded" || k == "exiled" || k == "bearer_corrupted") {
            roles = {"figure", ""};
        } else if (k == "monster_slain_by_hero") {
            roles = {"hero", ""};
        } else {
            continue;
        }
        for (const std::string_view r : roles) {
            if (r.empty()) {
                continue;
            }
            for (const std::int64_t f : ctx.event_participants(e, r)) {
                if (figure_exists(f)) {
                    figure(f).deed_event = e;  // ascending: the largest id
                    if (k == "exiled") {
                        figure(f).exile_event = e;
                    }
                }
            }
        }
    }
    deed_cursor_ = last + 1;
}

std::string_view FiguresSubsystem::figure_name(std::int64_t f) const {
    return figure_exists(f) ? std::string_view(figure(f).name) : std::string_view();
}

std::int64_t FiguresSubsystem::figure_start_event(std::int64_t f) const {
    return figure_exists(f) ? figure(f).start_event : 0;
}

FigureView::Brief FiguresSubsystem::brief(std::int64_t f) const {
    if (!figure_exists(f)) {
        return {};
    }
    const Figure& x = figure(f);
    return Brief{x.role,
                 x.civ,
                 x.status == ALIVE || x.status == IN_EXILE,
                 x.death_region,
                 x.death_settlement,
                 x.role == GENERAL ? x.skill : 0,
                 x.slew_might,
                 x.status};
}

std::int64_t FiguresSubsystem::caster_site(std::int64_t f) const {
    if (f == 0) {
        return 0;
    }
    for (const TowerSite& t : towers_) {  // ascending site id
        if (!t.ended && t.master == f) {
            return t.site;
        }
    }
    return 0;
}

bool FiguresSubsystem::figure_exists(std::int64_t f) const {
    return f >= 1 && static_cast<std::size_t>(f) <= figures_.size();
}

// --- The run (6.1) ------------------------------------------------------------------------------------

void FiguresSubsystem::run(StepContext& ctx) {
    prepare(ctx);
    year_ = ctx.year();
    (void)line(civ_count(ctx.state()) > 0 ? civ_count(ctx.state()) : 1);  // the per-civilization vectors
    switch (ctx.step()) {
        case Step::t3:
            read_log(ctx);
            tower_endings(ctx);  // P5-04a 21.4: after the log, before the rises
            lines_tick(ctx);
            deaths_of_age(ctx);
            vacancies(ctx);
            caster_rises(ctx);
            books(ctx);
            blights(ctx);
            break;
        case Step::t4: read_log(ctx); break;
        case Step::t6:
            read_log(ctx);
            tower_endings(ctx);
            stand_down(ctx);
            if (ctx.year() == end_year_ - 1 && !ended_) {
                present(ctx);
                epithets(ctx);
                ended_ = true;
            }
            break;
        case Step::q4:
            read_log(ctx);
            tower_endings(ctx);
            stand_down(ctx);
            lines_quiet(ctx);
            deaths_of_age(ctx);
            books(ctx);
            break;
        default: break;
    }
}

// --- The log (6.2) ------------------------------------------------------------------------------------

void FiguresSubsystem::read_log(StepContext& ctx) {
    const std::int64_t last = ctx.last_event_id();
    std::set<std::int64_t> handled;  // civ_seceded handled with their crisis
    for (std::int64_t e = cursor_; e <= last; ++e) {
        const std::string_view k = ctx.event_kind(e);
        if (k == "civ_founded") {
            on_founded(ctx, ctx.event_participant(e, "civilization"), e);
        } else if (k == "succession_crisis") {
            on_crisis(ctx, e, last);
            for (std::int64_t x = e + 1; x <= last; ++x) {
                if (ctx.event_kind(x) == "civ_seceded") {
                    const std::vector<std::int64_t> causes = ctx.event_causes(x);
                    if (std::find(causes.begin(), causes.end(), e) != causes.end()) {
                        handled.insert(x);
                    }
                }
            }
        } else if (k == "civ_seceded") {
            if (handled.count(e) == 0) {
                // P5-04a 11 item 8 (P5-06 audit A1): a secession citing a crisis
                // read in an earlier range is that crisis's split, not a founding.
                std::int64_t crisis = 0;
                for (const std::int64_t c : ctx.event_causes(e)) {
                    if (crisis == 0 && pending_crises_.count(c) != 0) {
                        crisis = c;
                    }
                }
                if (crisis != 0) {
                    pending_crises_.erase(crisis);
                    const std::int64_t c2 = ctx.event_participant(e, "civilization");
                    if (c2 != 0) {
                        start_reign(ctx, c2, 1, ctx.year());  // the new realm's first reign (6.5 item 2)
                    }
                } else {
                    on_founded(ctx, ctx.event_participant(e, "civilization"), e);  // a guard (6.2)
                }
            }
        } else if (k == "war_declared") {
            if (answered_.erase(e) == 0) {  // P5-11b 4.2: a deed's war was read in its own step
                on_war_declared(ctx, e);
            }
        } else if (k == "alliance_betrayed") {
            const std::int64_t c = ctx.event_participant(e, "betrayer");
            if (line(c).has && line(c).reign.figure == 0 && tuning_.name_rulers && !ctx.state().civ(c).ended_year) {
                const std::int64_t f = name_reign(ctx, c, e);
                ctx.state().open_relation(figure_civ_key(f, c, "ruled"), e);
            }
            if (line(c).has) {
                tally_of(c).betrayals += 1;
            }
        } else if (k == "ally_refused" && ctx.event_value(e, "motive") == 5) {
            // P5-04a 4.4: a grasping refusal names its ruler (the deed of 6.4 rule 3).
            const std::int64_t c = ctx.event_participant(e, "ally");
            if (line(c).has && line(c).reign.figure == 0 && tuning_.name_rulers && !ctx.state().civ(c).ended_year) {
                const std::int64_t f = name_reign(ctx, c, e);
                ctx.state().open_relation(figure_civ_key(f, c, "ruled"), e);
            }
        } else if (k == "spoils_shared" || k == "spoils_withheld" || k == "deep_woken" || k == "deep_sealed" ||
                   k == "cult_adopted" || k == "cult_suppressed" || k == "faith_changed" ||
                   k == "guild_driven_out") {
            // P5-07 6.9: a waking and a sealing name their ruler (role
            // civilization); P5-08 6.5: so do a faith and a suppression;
            // FA-03 7: and a guild driven out.
            const bool civ_role_kind = k == "deep_woken" || k == "deep_sealed" || k == "cult_adopted" ||
                                       k == "cult_suppressed" || k == "faith_changed" ||  // FA-02 5.2
                                       k == "guild_driven_out";
            const std::int64_t c = ctx.event_participant(e, civ_role_kind ? "civilization" : "principal");
            // P5-08 (reading): the pantheon runs after the figures, so a cult
            // event of a quiet step is read in the next step; a reign that
            // began after the event's year is not the event's ruler.
            const bool reign_after = line(c).has && ctx.event_year(e) < line(c).reign.start;
            if (line(c).has && line(c).reign.figure == 0 && tuning_.name_rulers && !ctx.state().civ(c).ended_year &&
                !reign_after) {
                const std::int64_t f = name_reign(ctx, c, e);
                ctx.state().open_relation(figure_civ_key(f, c, "ruled"), e);
            }
        } else if (k == "peace" || k == "war_won") {
            const std::int64_t c = ctx.event_participant(e, "winner");
            if (c != 0 && line(c).has) {
                tally_of(c).wars_won += 1;
            }
        } else if (k == "civ_conquered") {
            const std::int64_t c = ctx.event_participant(e, "conqueror");
            if (c != 0 && line(c).has) {
                tally_of(c).conquests += 1;
            }
            on_realm_end(ctx, ctx.event_participant(e, "civilization"), e);
        } else if (k == "civ_ended") {
            on_realm_end(ctx, ctx.event_participant(e, "civilization"), e);
        } else if (k == "vassal_submitted" || k == "vassal_rebelled" || k == "vassal_freed" ||
                   k == "vassal_absorbed") {
            // FA-01 8.5: the deeds of vassalage name their rulers (the vassal
            // and the overlord of a submission, the rebel, a vassal freed by
            // war or truce, the overlord that absorbs).
            std::vector<std::int64_t> named;
            if (k == "vassal_submitted") {
                named = {ctx.event_participant(e, "vassal"), ctx.event_participant(e, "overlord")};
            } else if (k == "vassal_rebelled") {
                named = {ctx.event_participant(e, "rebel")};
            } else if (k == "vassal_freed") {
                const std::int64_t how = ctx.event_value(e, "how");
                if (how == 0 || how == 1) {
                    named = {ctx.event_participant(e, "vassal")};
                }
            } else {
                named = {ctx.event_participant(e, "overlord")};
            }
            for (const std::int64_t c : named) {
                const bool reign_after = c != 0 && line(c).has && ctx.event_year(e) < line(c).reign.start;
                if (c != 0 && line(c).has && line(c).reign.figure == 0 && tuning_.name_rulers &&
                    !ctx.state().civ(c).ended_year && !reign_after) {
                    const std::int64_t f = name_reign(ctx, c, e);
                    ctx.state().open_relation(figure_civ_key(f, c, "ruled"), e);
                }
            }
            if (k == "vassal_absorbed") {
                on_realm_end(ctx, ctx.event_participant(e, "vassal"), e);  // FA-01 6.4
            }
        } else if (k == "battle_led") {
            on_battle_led(ctx, e);
        } else if (k == "monster_raid") {
            on_raid(ctx, e);
        } else if (k == "monster_slain_by_hero") {
            const std::int64_t f = ctx.event_participant(e, "hero");
            const std::int64_t m = ctx.event_participant(e, "monster");
            Figure& h = figure(f);
            h.slain += 1;
            if (sites_ != nullptr) {
                const std::size_t kind = sites_->monster_kind_of(m);
                const std::int64_t might = kind < monster_kinds_.size() ? monster_kinds_[kind].first : 0;
                if (might >= h.slew_might) {  // the last slain at a tie
                    h.slew_might = might;
                    h.slew_kind = kind;
                }
            }
        } else if (k == "hero_slain") {
            const std::int64_t f = ctx.event_participant(e, "figure");
            Figure& h = figure(f);
            h.status = SLAIN;
            h.died = ctx.event_year(e);
            h.death_event = e;
            h.death_region = ctx.event_region(e);
            h.death_settlement = 0;
            // P5-08 7.5: a champion slain while it commands stands down.
            if (h.serving != 0) {
                const auto it = wars_.find(h.serving);
                if (it != wars_.end()) {
                    for (std::size_t s = 0; s < 2; ++s) {
                        if (it->second.general[s] == f) {
                            it->second.general[s] = 0;
                            it->second.vacant[s] = true;
                        }
                    }
                }
                figure(f).serving = 0;
                close_relations_of(ctx, f, e);
            }
            if (h.civ >= 1 && static_cast<std::size_t>(h.civ) <= hero_.size() &&
                hero_[static_cast<std::size_t>(h.civ - 1)] == f) {
                hero_[static_cast<std::size_t>(h.civ - 1)] = 0;
            }
        }
    }
    cursor_ = last + 1;
}

void FiguresSubsystem::on_founded(StepContext& ctx, std::int64_t c, std::int64_t event) {
    if (c == 0) {
        return;
    }
    start_reign(ctx, c, 1, ctx.year());
    if (!tuning_.name_rulers || ctx.step() == Step::q4) {
        return;  // reading R21: a founding read in a quiet step names no founder there
    }
    const std::int64_t f = name_reign(ctx, c, 0);
    EventSpec e = point_event(ctx, "came_to_rule", ctx.state().civ(c).home_region, 0);
    e.participants = {fig_role("figure", f), civ_role("civilization", c)};
    e.causes = {event};
    const std::int64_t ev = ctx.append(e);
    figure(f).start_event = ev;
    ctx.state().open_relation(figure_civ_key(f, c, "ruled"), ev);
}

void FiguresSubsystem::on_war_declared(StepContext& ctx, std::int64_t w) {
    const std::int64_t a = ctx.event_participant(w, "attacker");
    const std::int64_t b = ctx.event_participant(w, "defender");
    if (!line(a).has) {
        start_reign(ctx, a, 1, ctx.year());  // a guard: every realm has a line from its founding
    }
    if (line(a).reign.figure == 0 && tuning_.name_rulers && !ctx.state().civ(a).ended_year) {
        const std::int64_t f = name_reign(ctx, a, w);
        ctx.state().open_relation(figure_civ_key(f, a, "ruled"), w);
    }
    tally_of(a).wars_declared += 1;
    KnownWar kw;
    kw.attacker = a;
    kw.defender = b;
    kw.goal = ctx.event_region(w);
    wars_[w] = kw;
    if (conflict_ == nullptr || ctx.step() != Step::t3) {
        return;  // 6.6: generals are named in T3 only
    }
    for (std::size_t side = 0; side < 2; ++side) {
        const std::int64_t c = side == 0 ? a : b;
        if (!ctx.state().civ(c).ended_year) {
            appoint(ctx, w, side);
        }
    }
}

void FiguresSubsystem::on_realm_end(StepContext& ctx, std::int64_t c, std::int64_t event) {
    if (c == 0 || !line(c).has) {
        return;
    }
    if (line(c).reign.figure == 0 && tuning_.name_rulers) {
        const std::int64_t f = name_reign(ctx, c, event);
        ctx.state().open_relation(figure_civ_key(f, c, "ruled"), event);
    }
    const std::int64_t f = line(c).reign.figure;
    if (f != 0) {
        ctx.state().close_relation(figure_civ_key(f, c, "ruled"), event);
        Figure& r = figure(f);
        r.status = FELL_WITH_REALM;
        r.died = ctx.event_year(event);
        r.death_event = event;
        r.death_region = ctx.event_region(event);
        r.death_settlement = 0;
        r.realm_fell = true;
        close_relations_of(ctx, f, event, true);
    }
    Line& l = line(c);
    if (l.log_index < reign_log_.size()) {
        reign_log_[l.log_index].end = ctx.event_year(event);
    }
    l.has = false;
}

// --- Lines (6.3) --------------------------------------------------------------------------------------

FiguresSubsystem::Reign FiguresSubsystem::draw_reign(const StepContext& ctx, std::int64_t c, std::int64_t n,
                                                     std::int64_t s) const {
    const RaceData& r = race(ctx.state().civ(c).race);
    const std::uint64_t k = keys_[REIGN];
    Reign out;
    out.number = n;
    out.start = s;
    const auto span_len = static_cast<std::uint64_t>(tuning_.reign_span_permille + 1);
    const auto span_age = static_cast<std::uint64_t>(tuning_.accession_span_permille + 1);
    const std::int64_t len = floor_div(
        checked_mul(r.generation,
                    checked_add(tuning_.reign_min_permille,
                                static_cast<std::int64_t>(pick(ctx.draw_at(k, s, word(c), word(n), 0), span_len)))),
        1000);
    out.end = checked_add(s, std::max<std::int64_t>(1, len));
    out.age = floor_div(
        checked_mul(r.lifespan,
                    checked_add(tuning_.accession_age_permille,
                                static_cast<std::int64_t>(pick(ctx.draw_at(k, s, word(c), word(n), 1), span_age)))),
        1000);
    out.temper = static_cast<std::int64_t>(weighted(ctx.draw_at(k, s, word(c), word(n), 2), r.temper_weights));
    return out;
}

void FiguresSubsystem::start_reign(const StepContext& ctx, std::int64_t c, std::int64_t n, std::int64_t s) {
    Reign r = draw_reign(ctx, c, n, s);
    Line& l = line(c);
    if (l.has && l.log_index < reign_log_.size()) {
        reign_log_[l.log_index].end = s;
    }
    l.has = true;
    l.race = ctx.state().civ(c).race;
    l.reign = r;
    l.log_index = reign_log_.size();
    reign_log_.push_back(ReignRecord{c, n, s, r.end, r.temper, 0});
    stats_.reigns += 1;
}

void FiguresSubsystem::lines_tick(StepContext& ctx) {
    const std::int64_t nc = civ_count(ctx.state());
    const std::int64_t y = ctx.year();
    for (std::int64_t c = 1; c <= nc; ++c) {
        if (ctx.state().civ(c).ended_year || !line(c).has || line(c).reign.end > y) {
            continue;
        }
        if (line(c).reign.figure != 0) {
            die(ctx, line(c).reign.figure, 0);
        }
        start_reign(ctx, c, line(c).reign.number + 1, y);
    }
}

void FiguresSubsystem::lines_quiet(StepContext& ctx) {
    const std::int64_t nc = civ_count(ctx.state());
    const std::int64_t y = ctx.year();
    const std::int64_t z = y + ctx.years() - 1;
    for (std::int64_t c = 1; c <= nc; ++c) {
        if (ctx.state().civ(c).ended_year || !line(c).has) {
            continue;
        }
        while (line(c).reign.end <= z) {
            std::int64_t s = 0;
            if (line(c).reign.figure != 0) {
                if (ctx.quiet_events_left(c) <= 0) {
                    break;  // the death waits for the next step; the reign goes on
                }
                die(ctx, line(c).reign.figure, 0);
                s = y;
            } else {
                s = std::max(y, line(c).reign.end);
            }
            start_reign(ctx, c, line(c).reign.number + 1, s);
        }
    }
}

// --- Naming (6.4, 6.11, 6.14) ---------------------------------------------------------------------------

std::int64_t FiguresSubsystem::new_figure(StepContext& ctx, std::int64_t role, std::int64_t c) {
    const auto id = static_cast<std::int64_t>(figures_.size()) + 1;
    if (id > MAX_FIGURES) {
        fail("history: bound: figures exceed 100000");
    }
    const Civilization& civ = ctx.state().civ(c);
    Figure f;
    f.id = id;
    f.role = role;
    f.race = civ.race;
    f.culture = civ.culture;
    f.civ = c;
    f.office_from = ctx.year();
    figures_.push_back(std::move(f));
    return id;
}

void FiguresSubsystem::draw_person_name(StepContext& ctx, std::int64_t id) {
    const CultureData& cu = culture(figure(id).culture);
    const NameChoice choice = choose_name(cu.naming, peoples_.name_filter(), cu.key, NameKind::person,
                                          ctx.inputs().seed, word(cu.id), word(id), peoples_.mutable_name_registry());
    Figure& f = figure(id);
    f.name = choice.name;
    std::string base = choice.name;
    if (choice.fallback) {  // reading R16: a fallback's root drops the numeral
        const std::size_t sp = base.rfind(' ');
        if (sp != std::string::npos) {
            base.resize(sp);
        }
    }
    f.root = realm_root(base, cu.naming.person_forms);
    f.regnal_fallback = choice.fallback;
}

void FiguresSubsystem::life_draws(const StepContext& ctx, std::int64_t id, std::int64_t age_permille,
                                  std::int64_t age_span_permille) {
    Figure& f = figure(id);
    const RaceData& r = race(f.race);
    const std::int64_t y = ctx.year();
    const std::uint64_t k = keys_[LIFE];
    const std::int64_t age0 = floor_div(
        checked_mul(r.lifespan, checked_add(age_permille, static_cast<std::int64_t>(pick(
                                                              ctx.draw_at(k, y, word(id), 0, 0),
                                                              static_cast<std::uint64_t>(age_span_permille + 1))))),
        1000);
    f.born = std::max(r.awakening, y - age0);
    const std::int64_t life = floor_div(
        checked_mul(r.lifespan,
                    checked_add(tuning_.life_min_permille,
                                static_cast<std::int64_t>(pick(ctx.draw_at(k, y, word(id), 0, 1),
                                                               static_cast<std::uint64_t>(tuning_.life_span_permille + 1))))),
        1000);
    f.planned_death = std::max(y + 1, checked_add(f.born, life));
}

std::int64_t FiguresSubsystem::name_reign(StepContext& ctx, std::int64_t c, std::int64_t record) {
    const std::int64_t id = new_figure(ctx, RULER, c);
    const Reign reign = line(c).reign;
    const RaceData& r = race(ctx.state().civ(c).race);
    {
        Figure& f = figure(id);
        f.reign_no = reign.number;
        f.temper = reign.temper;
        f.office_from = reign.start;
        f.born = std::max(r.awakening, reign.start - reign.age);
        f.planned_death = reign.end;
        f.start_event = record;
        f.tally = reign.tally;
    }
    // 6.14: a name of the line reused with a regnal number.
    const CultureData& cu = culture(ctx.state().civ(c).culture);
    bool reused = false;
    if (cu.naming.regnal_permille > 0) {
        std::vector<std::size_t> eligible;
        NameRegistry& registry = peoples_.mutable_name_registry();
        const Line& l = line(c);
        for (std::size_t i = 0; i < l.names.size(); ++i) {
            const auto& [x, k] = l.names[i];
            if (k < tuning_.regnal_max && !registry.contains(x + " " + roman(static_cast<std::uint64_t>(k + 1)))) {
                eligible.push_back(i);
            }
        }
        const std::uint64_t key = keys_[REGNAL];
        if (!eligible.empty() &&
            chance_pm(ctx.draw(key, word(c), word(reign.number), 0), cu.naming.regnal_permille)) {
            const std::size_t i =
                eligible[static_cast<std::size_t>(pick(ctx.draw(key, word(c), word(reign.number), 1), eligible.size()))];
            Line& lw = line(c);
            const std::string x = lw.names[i].first;
            const std::int64_t k = lw.names[i].second + 1;
            lw.names[i].second = k;
            registry.add(x + " " + roman(static_cast<std::uint64_t>(k)));
            Figure& f = figure(id);
            f.name = x;
            f.root = realm_root(x, cu.naming.person_forms);
            f.regnal = k;
            reused = true;
            stats_.regnal += 1;
        }
    }
    if (!reused) {
        draw_person_name(ctx, id);
        if (!figure(id).regnal_fallback) {
            line(c).names.emplace_back(figure(id).name, 1);
        }
    }
    line(c).reign.figure = id;
    line(c).reign.tally = Tally{};
    if (line(c).log_index < reign_log_.size()) {
        reign_log_[line(c).log_index].figure = id;
    }
    stats_.named += 1;
    return id;
}

// --- Disputed successions and exiles (6.5) ---------------------------------------------------------------

std::int64_t FiguresSubsystem::reach(const StepContext& ctx, std::int64_t from, std::int64_t to) const {
    const PeoplesGeo& g = peoples_.geo();
    const std::int64_t nr = g.region_count();
    if (conflict_ == nullptr) {
        fail("history: figures: exile reach without the conflict subsystem");
    }
    // Spec 6.5 r3: the presence of P3-06 5.1 as amended by r9 20.1 (a hidden
    // fled refuge does not count, and a held region with one drops out), read
    // from the conflict subsystem's one definition.
    const auto presence = [&](std::int64_t civ) {
        std::vector<std::uint8_t> in(static_cast<std::size_t>(nr) + 1, 0);
        for (const std::int64_t r : conflict_->presence_of(ctx, civ)) {
            if (r >= 1 && r <= nr) {
                in[static_cast<std::size_t>(r)] = 1;
            }
        }
        return in;
    };
    const std::vector<std::uint8_t> pa = presence(from);
    const std::vector<std::uint8_t> pb = presence(to);
    std::vector<std::int64_t> dist(static_cast<std::size_t>(nr) + 1, -1);
    std::vector<std::int64_t> queue;
    for (std::int64_t r = 1; r <= nr; ++r) {
        if (pa[static_cast<std::size_t>(r)] != 0) {
            dist[static_cast<std::size_t>(r)] = 0;
            queue.push_back(r);
        }
    }
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const std::int64_t u = queue[head];
        const std::int64_t du = dist[static_cast<std::size_t>(u)];
        if (pb[static_cast<std::size_t>(u)] != 0) {
            return du;  // breadth first: the first reached is the nearest
        }
        if (du >= tuning_.exile_hops) {
            continue;
        }
        for (const PeoplesNeighbour& v : g.neighbours(u)) {
            std::int64_t& dv = dist[static_cast<std::size_t>(v.region)];
            if (dv < 0) {
                dv = du + 1;
                queue.push_back(v.region);
            }
        }
    }
    return -1;
}

void FiguresSubsystem::on_crisis(StepContext& ctx, std::int64_t e, std::int64_t last) {
    const std::int64_t c = ctx.event_participant(e, "civilization");
    const std::int64_t y = ctx.year();
    std::int64_t sigma = 0;
    for (std::int64_t x = e + 1; x <= last && sigma == 0; ++x) {
        if (ctx.event_kind(x) == "civ_seceded") {
            const std::vector<std::int64_t> causes = ctx.event_causes(x);
            if (std::find(causes.begin(), causes.end(), e) != causes.end()) {
                sigma = x;
            }
        }
    }
    if (sigma == 0) {
        pending_crises_.insert(e);  // P5-04a 11 item 8 (A1): a later secession may cite it
    }
    if (!line(c).has) {
        start_reign(ctx, c, 1, y);  // a guard
    }
    // 1. The reign ends, unless it started in this year (6.3).
    std::int64_t dead = 0;
    if (line(c).reign.start != y) {
        dead = line(c).reign.figure;
        if (dead != 0) {
            die(ctx, dead, 1);
        }
        start_reign(ctx, c, line(c).reign.number + 1, y);
    }
    const std::int64_t c2 = sigma != 0 ? ctx.event_participant(sigma, "civilization") : 0;
    if (c2 != 0) {
        start_reign(ctx, c2, 1, y);  // the new realm's first reign
    }
    if (!tuning_.name_rulers) {
        return;
    }
    const bool exile = sigma == 0 && chance_pm(ctx.draw(keys_[EXILE], word(e), word(c), 0), tuning_.exile_permille);
    if (sigma == 0 && !exile) {
        return;  // 4. nothing is named
    }
    // The winner: the new reign of c (or, in the year of an accession, the
    // current one, named already or now).
    const bool winner_new = line(c).reign.figure == 0;
    const std::int64_t fw = winner_new ? name_reign(ctx, c, 0) : line(c).reign.figure;
    std::int64_t fc = 0;
    if (c2 != 0) {
        fc = name_reign(ctx, c2, 0);
    } else {
        fc = new_figure(ctx, CLAIMANT, c);
        life_draws(ctx, fc, tuning_.accession_age_permille, tuning_.accession_span_permille);
        draw_person_name(ctx, fc);
    }
    EventSpec d = point_event(ctx, "succession_disputed", ctx.event_region(e), ctx.event_settlement(e));
    d.participants = {civ_role("civilization", c), fig_role("ruler", fw), fig_role("claimant", fc)};
    if (c2 != 0) {
        d.participants.push_back(civ_role("new_realm", c2));
        d.causes = {e, sigma};
    } else {
        d.causes = {e};
    }
    d.values = {c2 != 0 ? 1 : 0};
    const std::int64_t ev = ctx.append(d);
    stats_.disputes += 1;
    if (winner_new) {
        figure(fw).start_event = ev;
        ctx.state().open_relation(figure_civ_key(fw, c, "ruled"), ev);
    }
    figure(fc).start_event = ev;
    if (c2 != 0) {
        ctx.state().open_relation(figure_civ_key(fc, c2, "ruled"), ev);
    }
    ctx.state().open_relation(figure_pair_key(std::min(fw, fc), std::max(fw, fc), "rival"), ev);
    if (dead != 0) {
        ctx.state().open_relation(figure_pair_key(dead, fw, "parent"), ev);
        ctx.state().open_relation(figure_pair_key(dead, fc, "parent"), ev);
    }
    if (c2 != 0) {
        return;
    }
    // 3. The exile: the friendliest realm in reach not at war with c.
    const std::int64_t host = exile_host(ctx, c);
    std::int64_t region = ctx.event_region(e);
    if (host != 0 && ctx.state().civ(host).capital != 0) {
        region = ctx.state().settlement(ctx.state().civ(host).capital).region;
    }
    EventSpec x = point_event(ctx, "exiled", region, 0);
    x.participants = {fig_role("figure", fc), civ_role("civilization", c)};
    if (host != 0) {
        x.participants.push_back(civ_role("host", host));
    }
    x.values = {host != 0 ? 1 : 0, 0};  // P5-11b 6.1: driven 0
    x.causes = {ev};
    (void)ctx.append(x);
    Figure& f = figure(fc);
    f.status = IN_EXILE;
    f.exiled = true;
    f.host = host;
    f.host_region = host != 0 ? region : 0;
    stats_.exiles += 1;
}

std::int64_t FiguresSubsystem::exile_host(const StepContext& ctx, std::int64_t c) const {
    std::int64_t host = 0;
    if (conflict_ != nullptr) {
        std::int64_t best = 0;
        const std::int64_t nc = civ_count(ctx.state());
        for (std::int64_t h = 1; h <= nc; ++h) {
            if (h == c || !alive_visible(ctx, h) || conflict_->at_war(c, h)) {
                continue;
            }
            const std::int64_t hops = reach(ctx, c, h);
            if (hops < 0 || hops > tuning_.exile_hops) {
                continue;
            }
            const std::int64_t disp = conflict_->disposition_of(ctx, c, h);
            if (host == 0 || disp > best) {
                host = h;
                best = disp;
            }
        }
    }
    return host;
}

// --- The dark deed's seams (P5-11b 4.1 E, 4.2) ----------------------------------------------------------

void FiguresSubsystem::answer_declaration(StepContext& ctx, std::int64_t w) {
    prepare(ctx);
    (void)line(civ_count(ctx.state()) > 0 ? civ_count(ctx.state()) : 1);  // the per-civilization vectors
    on_war_declared(ctx, w);
    answered_.insert(w);
}

std::int64_t FiguresSubsystem::exile_target(std::int64_t c) const {
    std::int64_t idle = 0;
    for (const Figure& f : figures_) {  // ascending id
        if (f.role != GENERAL || f.civ != c || f.status != ALIVE) {
            continue;
        }
        if (f.serving != 0) {
            return f.id;
        }
        idle = idle == 0 ? f.id : idle;
    }
    if (idle != 0) {
        return idle;
    }
    if (c >= 1 && static_cast<std::size_t>(c) <= hero_.size()) {
        const std::int64_t h = hero_[static_cast<std::size_t>(c - 1)];
        if (h != 0 && figure(h).status == ALIVE && !figure(h).bearer_corrupted) {
            return h;
        }
    }
    return 0;
}

std::int64_t FiguresSubsystem::deed_exile(StepContext& ctx, std::int64_t c, std::int64_t f, std::int64_t cause) {
    if (f == 0 || exile_target(c) != f) {
        fail("history: figures: deed_exile: figure " + int_text(f) + " of civilization " + int_text(c) +
             " cannot be driven out");
    }
    const std::int64_t host = exile_host(ctx, c);
    std::int64_t region = ctx.event_region(cause);
    if (host != 0 && ctx.state().civ(host).capital != 0) {
        region = ctx.state().settlement(ctx.state().civ(host).capital).region;
    }
    const Figure f0 = figure(f);
    EventSpec x = point_event(ctx, "exiled", region, 0);
    x.participants = {fig_role("figure", f), civ_role("civilization", c)};
    if (host != 0) {
        x.participants.push_back(civ_role("host", host));
    }
    x.values = {host != 0 ? 1 : 0, f0.role};
    x.causes = {cause, f0.start_event};
    std::stable_sort(x.causes.begin(), x.causes.end());
    x.causes.erase(std::unique(x.causes.begin(), x.causes.end()), x.causes.end());
    const std::int64_t ev = ctx.append(x);
    if (f0.serving != 0) {
        const auto it = wars_.find(f0.serving);
        if (it != wars_.end()) {
            for (std::size_t s = 0; s < 2; ++s) {
                if (it->second.general[s] == f) {
                    it->second.general[s] = 0;
                    it->second.vacant[s] = true;
                }
            }
        }
        const RelationKey served = figure_civ_key(f, c, "served");
        if (ctx.state().relations().count(served) != 0) {
            ctx.state().close_relation(served, ev);
        }
    }
    Figure& fw = figure(f);
    fw.serving = 0;
    fw.status = IN_EXILE;
    fw.exiled = true;
    fw.host = host;
    fw.host_region = host != 0 ? region : 0;
    const auto ci = static_cast<std::size_t>(c - 1);
    if (c >= 1 && ci < hero_.size() && hero_[ci] == f) {
        hero_[ci] = 0;
    }
    stats_.exiles += 1;
    return ev;
}

// --- Lives and deaths (6.9) ---------------------------------------------------------------------------

void FiguresSubsystem::close_relations_of(StepContext& ctx, std::int64_t id, std::int64_t event, bool rivals_only) {
    std::vector<RelationKey> keys;
    for (const auto& [key, open] : ctx.state().relations()) {
        (void)open;
        const bool mine = (key.a_type == FIG && key.a_id == id) || (key.b_type == FIG && key.b_id == id);
        const bool kind = key.kind == "rival" || (!rivals_only && (key.kind == "ruled" || key.kind == "served"));
        if (mine && kind) {
            keys.push_back(key);
        }
    }
    for (const RelationKey& k : keys) {
        ctx.state().close_relation(k, event);
    }
}

void FiguresSubsystem::die(StepContext& ctx, std::int64_t id, std::int64_t how) {
    const State& state = ctx.state();
    const Figure f0 = figure(id);
    std::int64_t region = ctx.event_region(f0.start_event);
    std::int64_t settlement = 0;
    const Civilization& civ = state.civ(f0.civ);
    const bool realm_alive = !civ.ended_year && civ.capital != 0;
    if (f0.status == IN_EXILE) {
        if (f0.host != 0 && !state.civ(f0.host).ended_year && state.civ(f0.host).capital != 0) {
            region = state.settlement(state.civ(f0.host).capital).region;
        } else if (f0.host_region != 0) {
            region = f0.host_region;  // reading R6: the host's capital at the exile
        }
    } else if (f0.role == CASTER_ROLE && f0.tower != 0 && sites_ != nullptr) {
        region = ctx.event_region(f0.tower_event);
    } else if (f0.role == SMITH_ROLE) {
        // P5-11 6.4: a smith dies at the place of its artifact_made.
    } else if (realm_alive) {
        region = state.settlement(civ.capital).region;
        if (f0.role == RULER) {
            settlement = civ.capital;
        }
    }
    const std::int64_t y = ctx.year();
    EventSpec e = point_event(ctx, "figure_died", region, settlement);
    e.participants = {fig_role("figure", id), civ_role("civilization", f0.civ)};
    e.values = {f0.status == IN_EXILE ? 2 : how, std::max<std::int64_t>(0, y - f0.born)};
    e.causes = {f0.start_event};
    // P5-11b 5.5 (L-B6) as FA-01 10 F3 amends it: a figure named by a deed of
    // its life (kinds 117, 119, 121, 125, 126, 127, and 136 by L-O7) that dies other than in
    // exile cites its realm's founding, not the deed.
    if (f0.status != IN_EXILE && civ.founding_event != 0 && f0.start_event != 0) {
        const std::string_view sk = ctx.event_kind(f0.start_event);
        if (sk == "artifact_corrupted" || sk == "artifact_cast_out" || sk == "vassal_submitted" ||
            sk == "vassal_rebelled" || sk == "vassal_freed" || sk == "vassal_absorbed" ||
            sk == "order_founded") {  // FA-04 lead ruling L-O7: a ruler recorded by found_order
            e.causes = {civ.founding_event};
        }
    }
    const std::int64_t ev = ctx.append(e);
    Figure& f = figure(id);
    f.status = DIED;
    f.died = y;
    f.death_event = ev;
    f.death_region = region;
    f.death_settlement = settlement;
    close_relations_of(ctx, id, ev);
    if (f.serving != 0) {
        const auto it = wars_.find(f.serving);
        if (it != wars_.end()) {
            for (std::size_t s = 0; s < 2; ++s) {
                if (it->second.general[s] == id) {
                    it->second.general[s] = 0;
                }
            }
        }
        f.serving = 0;
    }
    const auto ci = static_cast<std::size_t>(f.civ - 1);
    if (ci < hero_.size() && hero_[ci] == id) {
        hero_[ci] = 0;
    }
    if (ci < caster_.size() && caster_[ci] == id) {
        caster_[ci] = 0;
    }
    // P5-08 12.6: the master's death on its tower; the realm's last caster.
    if (f.role == CASTER_ROLE) {
        if (ci < last_caster_death_.size()) {
            last_caster_death_[ci] = ev;
        }
        const auto it = std::lower_bound(towers_.begin(), towers_.end(), f.tower,
                                         [](const TowerSite& t, std::int64_t s) { return t.site < s; });
        if (f.tower != 0 && it != towers_.end() && it->site == f.tower && it->master == id) {
            it->master_died = y;
            it->master_death = ev;
        }
    }
}

void FiguresSubsystem::deaths_of_age(StepContext& ctx) {
    const bool quiet = ctx.step() == Step::q4;
    const std::int64_t last = ctx.year() + ctx.years() - 1;
    const auto n = static_cast<std::int64_t>(figures_.size());
    for (std::int64_t id = 1; id <= n; ++id) {
        const Figure& f = figure(id);
        if (f.role == RULER || (f.status != ALIVE && f.status != IN_EXILE) || f.planned_death > last) {
            continue;
        }
        if (quiet && ctx.quiet_events_left(f.civ) <= 0) {
            continue;  // it waits
        }
        die(ctx, id, 0);
    }
}

// --- Generals (6.6) -------------------------------------------------------------------------------------

void FiguresSubsystem::appoint_champion(StepContext& ctx, std::int64_t w, std::size_t side, std::int64_t ch,
                                        std::int64_t extra_cause) {
    const KnownWar& kw0 = wars_.at(w);
    const std::int64_t c = side == 0 ? kw0.attacker : kw0.defender;
    const std::int64_t enemy = side == 0 ? kw0.defender : kw0.attacker;
    const bool again = figure(ch).first_command != 0;
    if (!again) {
        figure(ch).first_command = ctx.year();
    }
    EventSpec e = point_event(ctx, "general_appointed", kw0.goal, 0);
    e.participants = {fig_role("figure", ch), civ_role("civilization", c), civ_role("enemy", enemy)};
    e.values = {again ? 1 : 0};
    e.causes = {w};
    if (extra_cause != 0) {
        e.causes.push_back(extra_cause);  // the divine_champion, later than the declaration
    }
    const std::int64_t ev = ctx.append(e);
    figure(ch).serving = w;
    ctx.state().open_relation(figure_civ_key(ch, c, "served"), ev);
    KnownWar& kwc = wars_.at(w);
    kwc.general[side] = ch;
    kwc.vacant[side] = false;
    kwc.champion_waits[side] = false;
    stats_.appointments += 1;
}

// P5-08 7.5 (lead ruling PN5): a champion raised while its realm is a
// principal of open wars commands, at once, the open war of smallest id whose
// side has no general (causes: the war, then the divine_champion); else it
// waits on each open war whose side has a living general, and takes the post
// in the next T3 after that general dies (vacancies). Joined allies have no
// general (P5-06 6.6), so an ally's war gives no post.
void FiguresSubsystem::champion_to_war(StepContext& ctx, std::int64_t ch, std::int64_t c, std::int64_t event) {
    if (conflict_ == nullptr || ctx.state().civ(c).ended_year) {
        return;
    }
    std::vector<std::pair<std::int64_t, std::size_t>> waits;
    for (const auto& [w, kw] : wars_) {
        if (!conflict_->war_open(w)) {
            continue;
        }
        for (std::size_t side = 0; side < 2; ++side) {
            if ((side == 0 ? kw.attacker : kw.defender) != c) {
                continue;
            }
            if (kw.general[side] == 0) {
                appoint_champion(ctx, w, side, ch, event);
                return;
            }
            waits.emplace_back(w, side);
        }
    }
    for (const auto& [w, side] : waits) {
        wars_.at(w).champion_waits[side] = true;
    }
}

void FiguresSubsystem::appoint(StepContext& ctx, std::int64_t w, std::size_t side) {
    KnownWar& kw0 = wars_.at(w);
    const std::int64_t c = side == 0 ? kw0.attacker : kw0.defender;
    const std::int64_t enemy = side == 0 ? kw0.defender : kw0.attacker;
    const std::int64_t v = kw0.vacancy[side];
    const RaceData& r = race(ctx.state().civ(c).race);
    const std::int64_t p = floor_div(checked_mul(r.general, tuning_.general_scale_permille), 1000);
    const std::int64_t y = ctx.year();
    // P5-08 7.5: a living champion not serving another war is appointed with
    // no draw.
    if (const std::int64_t ch = champion_of(c); ch != 0 && figure(ch).serving == 0) {
        appoint_champion(ctx, w, side, ch, 0);
        return;
    }
    if (!chance_pm(ctx.draw(keys_[APPOINT], word(w), word(c), word(v)), p)) {
        return;
    }
    const std::int64_t career = floor_div(checked_mul(r.lifespan, tuning_.career_permille), 1000);
    std::int64_t g = 0;
    const auto n = static_cast<std::int64_t>(figures_.size());
    for (std::int64_t id = 1; id <= n && g == 0; ++id) {
        const Figure& f = figure(id);
        if (f.role == GENERAL && f.civ == c && f.status == ALIVE && f.serving == 0 && y - f.first_command <= career) {
            g = id;
        }
    }
    const bool again = g != 0;
    if (!again) {
        g = new_figure(ctx, GENERAL, c);
        life_draws(ctx, g, tuning_.general_age_permille, tuning_.general_age_span_permille);
        draw_person_name(ctx, g);
        Figure& f = figure(g);
        // Lead ruling G7: a skill is at least 1.
        f.skill = std::max<std::int64_t>(
            1, tuning_.skill_min + static_cast<std::int64_t>(pick(ctx.draw(keys_[SKILL], word(g), 0, 0),
                                                                  static_cast<std::uint64_t>(tuning_.skill_max -
                                                                                             tuning_.skill_min + 1))));
        f.first_command = y;
    }
    EventSpec e = point_event(ctx, "general_appointed", kw0.goal, 0);
    e.participants = {fig_role("figure", g), civ_role("civilization", c), civ_role("enemy", enemy)};
    e.values = {again ? 1 : 0};
    e.causes = {w};
    const std::int64_t ev = ctx.append(e);
    if (!again) {
        figure(g).start_event = ev;
    }
    figure(g).serving = w;
    ctx.state().open_relation(figure_civ_key(g, c, "served"), ev);
    KnownWar& kw = wars_.at(w);
    kw.general[side] = g;
    kw.vacant[side] = false;
    stats_.appointments += 1;
}

void FiguresSubsystem::vacancies(StepContext& ctx) {
    if (conflict_ == nullptr) {
        return;
    }
    std::vector<std::int64_t> ids;
    for (const auto& [w, kw] : wars_) {
        (void)kw;
        ids.push_back(w);
    }
    for (const std::int64_t w : ids) {
        if (!conflict_->war_open(w)) {
            continue;
        }
        for (std::size_t side = 0; side < 2; ++side) {
            KnownWar& kw = wars_.at(w);
            const std::int64_t c = side == 0 ? kw.attacker : kw.defender;
            if (kw.champion_waits[side] && kw.general[side] != 0) {
                continue;  // the general still serves
            }
            if (kw.champion_waits[side] && !kw.vacant[side]) {
                // P5-08 7.5 (lead ruling PN5): the general died; the waiting
                // champion takes the post once, with no draw.
                kw.champion_waits[side] = false;
                const std::int64_t ch = champion_of(c);
                if (ch != 0 && figure(ch).serving == 0 && !ctx.state().civ(c).ended_year) {
                    appoint_champion(ctx, w, side, ch, 0);
                }
                continue;
            }
            if (!kw.vacant[side] || kw.general[side] != 0 || ctx.state().civ(c).ended_year) {
                continue;
            }
            kw.vacancy[side] += 1;
            appoint(ctx, w, side);
        }
    }
}

void FiguresSubsystem::on_battle_led(StepContext& ctx, std::int64_t b) {
    const std::vector<std::int64_t> causes = ctx.event_causes(b);
    // P5-04a 9.2: a battle may also cite an arms_sold; its war is the war_declared cause.
    std::int64_t w = 0;
    for (const std::int64_t c : causes) {
        if (ctx.event_kind(c) == "war_declared") {
            w = c;
            break;
        }
    }
    const std::int64_t winner = ctx.event_participant(b, "winner");
    const std::int64_t loser = ctx.event_participant(b, "loser");
    for (std::size_t r = 0; r < 2; ++r) {
        const std::int64_t f = ctx.event_participant(b, r == 0 ? "winner_general" : "loser_general");
        if (f == 0) {
            continue;
        }
        Figure& g = figure(f);
        if (r == 0) {
            g.battles_won += 1;
        } else {
            g.battles_lost += 1;
        }
        const std::int64_t p = r == 0 ? tuning_.fall_winner_permille : tuning_.fall_loser_permille;
        if (!chance_pm(ctx.draw(keys_[FALL], word(b), word(f), 0), p)) {
            continue;
        }
        const std::int64_t c = figure(f).civ;
        EventSpec e = point_event(ctx, "fell_in_battle", ctx.event_region(b), 0);
        e.participants = {fig_role("figure", f), civ_role("civilization", c),
                          civ_role("enemy", r == 0 ? loser : winner)};
        e.causes = {b};
        const std::int64_t ev = ctx.append(e);
        Figure& h = figure(f);
        h.status = FELL;
        h.died = ctx.year();
        h.death_event = ev;
        h.death_region = ctx.event_region(b);
        h.death_settlement = 0;
        h.serving = 0;
        close_relations_of(ctx, f, ev);
        const auto it = wars_.find(w);
        if (it != wars_.end()) {
            for (std::size_t s = 0; s < 2; ++s) {
                if (it->second.general[s] == f) {
                    it->second.general[s] = 0;
                    it->second.vacant[s] = true;
                }
            }
        }
        stats_.falls += 1;
    }
}

void FiguresSubsystem::stand_down(StepContext& ctx) {
    if (conflict_ == nullptr) {
        return;
    }
    std::vector<std::int64_t> ids;
    for (const auto& [w, kw] : wars_) {
        (void)kw;
        ids.push_back(w);
    }
    for (const std::int64_t w : ids) {
        if (conflict_->war_open(w)) {
            continue;
        }
        // Lead ruling G6 (R45): a war closed by a principal's end stands its
        // generals down with that realm's ending event. Only a war closed
        // without an end event of its own takes it: a war that ended by its
        // own peace, war_won or truce keeps that event even when a side ends
        // later in the same step (an end event that is the realm's end is
        // already that event).
        std::int64_t end = conflict_->war_end_event(w);
        if (end == 0) {
            const KnownWar& k0 = wars_.at(w);
            const Civilization& ca = ctx.state().civ(k0.attacker);
            const Civilization& cd = ctx.state().civ(k0.defender);
            if (ca.ended_year && ca.ending_event != 0) {
                end = ca.ending_event;
            } else if (cd.ended_year && cd.ending_event != 0) {
                end = cd.ending_event;
            }
        }
        for (std::size_t s = 0; s < 2; ++s) {
            KnownWar& kw = wars_.at(w);
            const std::int64_t g = kw.general[s];
            if (g == 0) {
                continue;
            }
            const std::int64_t c = s == 0 ? kw.attacker : kw.defender;
            ctx.state().close_relation(figure_civ_key(g, c, "served"), end);
            figure(g).serving = 0;
            wars_.at(w).general[s] = 0;
        }
        wars_.erase(w);
    }
}

// --- Heroes (6.7) -----------------------------------------------------------------------------------------

void FiguresSubsystem::on_raid(StepContext& ctx, std::int64_t r) {
    const std::int64_t c = ctx.event_participant(r, "civilization");
    const std::int64_t m = ctx.event_participant(r, "monster");
    // P5-04a 21.5 item 3: g = year(r) - year(p), p the raid of m with the
    // largest id below r (the log is read in id order); 0 with no such raid.
    const std::int64_t y_r = ctx.event_year(r);
    std::int64_t g = 0;
    if (const auto it = last_raid_year_.find(m); it != last_raid_year_.end()) {
        g = y_r - it->second;
    }
    last_raid_year_[m] = y_r;
    if (c == 0 || !alive_visible(ctx, c) || hero_[static_cast<std::size_t>(c - 1)] != 0) {
        return;
    }
    const RaceData& ra = race(ctx.state().civ(c).race);
    const std::int64_t p = floor_div(checked_mul(ra.hero, tuning_.hero_scale_permille), 1000);
    if (!chance_pm(ctx.draw(keys_[HERO], word(r), word(c), 0), p)) {
        return;
    }
    const std::int64_t f = new_figure(ctx, HERO_ROLE, c);
    life_draws(ctx, f, tuning_.hero_age_permille, tuning_.hero_age_span_permille);
    draw_person_name(ctx, f);
    EventSpec e = point_event(ctx, "hero_rose", ctx.event_region(r), ctx.event_settlement(r));
    e.participants = {fig_role("figure", f), civ_role("civilization", c),
                      Participant{"monster", EntityType::monster, m}};
    e.values = {g >= tuning_.hero_return_years ? g : 0};  // quiet
    e.causes = {r};
    figure(f).start_event = ctx.append(e);
    hero_[static_cast<std::size_t>(c - 1)] = f;
    stats_.heroes += 1;
}

// --- Casters (6.8) ------------------------------------------------------------------------------------------

void FiguresSubsystem::caster_rises(StepContext& ctx) {
    if (sites_ == nullptr) {
        return;
    }
    const std::int64_t nc = civ_count(ctx.state());
    for (std::int64_t c = 1; c <= nc; ++c) {
        if (!alive_visible(ctx, c) || caster_[static_cast<std::size_t>(c - 1)] != 0) {
            continue;
        }
        const RaceData& r = race(ctx.state().civ(c).race);
        const std::int64_t p = floor_div(checked_mul(tuning_.caster_ppm, r.magic), 1000);
        if (!chance_ppm(ctx.draw(keys_[CASTER], word(c), 0, 0), p)) {
            continue;
        }
        const std::int64_t t = ctx.state().civ(c).capital;
        if (t == 0) {
            continue;
        }
        const Settlement seat = ctx.state().settlement(t);
        // P5-08 12.6 item 1: an open kind 4 site of c at t (a library) or in
        // t's region (a tower), the smallest id, is taken up instead.
        std::size_t taken = towers_.size();
        for (std::size_t i = 0; i < towers_.size() && taken == towers_.size(); ++i) {
            const TowerSite& ts = towers_[i];
            if (!ts.ended && ts.civ == c && ts.master_death != 0 &&
                (ts.settlement == t || (ts.settlement == 0 && ts.region == seat.region))) {
                taken = i;
            }
        }
        if (taken < towers_.size()) {
            take_up_tower(ctx, c, t, taken);
            continue;
        }
        const bool library = seat.kind == SettlementKind::city && libraries_.count(t) == 0;
        std::int64_t x = seat.x;
        std::int64_t yc = seat.y;
        if (!library) {
            // P5-04a 21.4: more than D cells (Chebyshev) from every kind 4
            // site of c, open or ended, in site id order; D = 0: none kept clear.
            const std::int64_t d = floor_div(checked_mul(tuning_.tower_spacing_permille, ctx.inputs().map_size), 1000);
            std::vector<MonstersSubsystem::HeightCell> avoid;
            if (d > 0) {
                for (const TowerSite& ts : towers_) {
                    if (ts.civ == c) {
                        avoid.push_back(MonstersSubsystem::HeightCell{ts.x, ts.y});
                    }
                }
            }
            const std::optional<MonstersSubsystem::HeightCell> cell = sites_->height_cell(ctx, seat.region, avoid, d);
            if (!cell) {
                continue;  // no free cell: no rise (the caster draw is made; no figure)
            }
            x = cell->x;
            yc = cell->y;
        }
        const std::int64_t f = new_figure(ctx, CASTER_ROLE, c);
        life_draws(ctx, f, tuning_.caster_age_permille, tuning_.caster_age_span_permille);
        draw_person_name(ctx, f);
        const std::int64_t s = sites_->next_site_id();
        const CultureData& cu = culture(ctx.state().civ(c).culture);
        const std::vector<std::string>& forms = library ? cu.naming.library_forms : cu.naming.tower_forms;
        if (forms.empty()) {
            fail("history: figures: culture '" + cu.key + "' has no tower or library forms");
        }
        const std::uint64_t nf = forms.size();
        const std::uint64_t start = pick(ctx.draw(keys_[TOWER_NAME], word(s), 0, 0), nf);
        NameRegistry& registry = peoples_.mutable_name_registry();
        const std::string root = figure(f).root;
        const std::array<SlotValue, 1> slots = {SlotValue{ROOT_SLOT, root}};
        std::string name;
        for (std::uint64_t j = 0; j < nf && name.empty(); ++j) {
            RenamedName filled = fill_slots(forms[static_cast<std::size_t>((start + j) % nf)], slots);
            if (stages::renamed_region_name_valid(filled.name, filled.joins, placenames_) &&
                !registry.contains(filled.name)) {
                name = std::move(filled.name);
            }
        }
        if (name.empty()) {
            const std::string base = fill_slots(forms[static_cast<std::size_t>(start)], slots).name;
            for (std::uint64_t k = 2; name.empty(); ++k) {
                std::string candidate = base + " " + roman(k);
                if (candidate.size() > NAME_MAX_BYTES) {
                    fail("names: a name longer than 64 bytes");
                }
                if (!registry.contains(candidate)) {
                    name = std::move(candidate);
                }
            }
        }
        registry.add(name);
        EventSpec e = point_event(ctx, "tower_founded", seat.region, library ? t : 0);
        e.participants = {fig_role("figure", f), civ_role("civilization", c),
                          Participant{"site", EntityType::site, s}};
        e.values = {library ? 1 : 0};
        // P5-08 12.6 item 2: also the death of c's last caster, ascending.
        e.causes = {std::max(seat.founding_event, ctx.state().civ(c).founding_event)};
        const std::int64_t last_death = last_caster_death_[static_cast<std::size_t>(c - 1)];
        if (last_death != 0 && last_death != e.causes.front()) {
            e.causes.push_back(last_death);
            std::stable_sort(e.causes.begin(), e.causes.end());
        }
        const std::int64_t ev = ctx.append(e);
        MonstersSubsystem::SiteSpec spec;
        spec.id = s;
        spec.kind = 4;
        spec.name = name;
        spec.region = seat.region;
        spec.x = x;
        spec.y = yc;
        spec.settlement = library ? t : 0;
        spec.founder_civ = c;
        spec.origin_year = ctx.year();
        spec.origin_event = ev;
        sites_->open_site(spec);
        towers_.push_back(TowerSite{s, c, library ? t : 0, seat.region, x, yc, ctx.year(), false, f, 0, 0});
        if (library) {
            libraries_.insert(t);
        }
        Figure& g = figure(f);
        g.start_event = ev;
        g.tower = s;
        g.tower_event = ev;
        caster_[static_cast<std::size_t>(c - 1)] = f;
        stats_.casters += 1;
    }
}

// P5-08 12.6 item 1: a new caster of c takes up towers_[index]; its
// figure, life and name draws as a founding's, no site and no name draw.
void FiguresSubsystem::take_up_tower(StepContext& ctx, std::int64_t c, std::int64_t t, std::size_t index) {
    const TowerSite ts = towers_[index];
    const std::int64_t f = new_figure(ctx, CASTER_ROLE, c);
    life_draws(ctx, f, tuning_.caster_age_permille, tuning_.caster_age_span_permille);
    draw_person_name(ctx, f);
    EventSpec e = point_event(ctx, "tower_taken_up", ts.region, ts.settlement != 0 ? t : 0);
    e.participants = {fig_role("figure", f), civ_role("civilization", c), Participant{"site", EntityType::site, ts.site}};
    e.causes = {ts.master_death};
    const std::int64_t ev = ctx.append(e);
    TowerSite& live = towers_[index];
    live.master = f;
    live.master_died = 0;
    live.master_death = 0;
    Figure& g = figure(f);
    g.start_event = ev;
    g.tower = ts.site;
    g.tower_event = ev;
    caster_[static_cast<std::size_t>(c - 1)] = f;
    stats_.casters += 1;
    stats_.towers_taken_up += 1;
}

bool FiguresSubsystem::tower_open(std::int64_t site) const {
    const auto it = std::lower_bound(towers_.begin(), towers_.end(), site,
                                     [](const TowerSite& t, std::int64_t id) { return t.site < id; });
    return it != towers_.end() && it->site == site && !it->ended;
}

// P5-04a 21.4: each open kind 4 site ascending by id ends, with no event of
// its own, when its realm has ended (5) or when the realm lost the land (4):
// a library's settlement is not standing or not the realm's, a tower's
// region is not the realm's. The ended year is the ending event's year.
void FiguresSubsystem::tower_endings(StepContext& ctx) {
    if (sites_ == nullptr) {
        return;
    }
    const State& state = ctx.state();
    const std::size_t n = towers_.size();
    for (std::size_t i = 0; i < n; ++i) {
        const TowerSite ts = towers_[i];
        if (ts.ended) {
            continue;
        }
        std::int64_t ending = 0;
        std::int64_t ev = 0;
        const Civilization& civ = state.civ(ts.civ);
        if (civ.ended_year) {
            ending = 5;
            ev = civ.ending_event;
        } else if (ts.settlement != 0) {
            const Settlement& t = state.settlement(ts.settlement);
            if (!conflict_detail::standing(t)) {
                ending = 4;
                ev = t.ruin_event;
            } else if (t.owner_civ != ts.civ) {
                ending = 4;
                ev = t.owner_event;
            }
        } else if (state.region(ts.region).owner != ts.civ) {
            ending = 4;
            ev = state.region(ts.region).owner_event;
        }
        // Reading: an ending event older than the site (a tower raised in a
        // region the realm did not own) waits for the next change of owner.
        if (ending != 0 && ev != 0 && ctx.event_year(ev) >= ts.origin_year) {
            sites_->end_site_seam(ts.site, ctx.event_year(ev), ev, ending);
            towers_[i].ended = true;
            continue;
        }
        // P5-08 12.6 item 3: the lapse, after the tests for 5 and 4.
        if (tuning_.tower_lapse_years <= 0 || ts.master_death == 0 ||
            ctx.year() < checked_add(ts.master_died, tuning_.tower_lapse_years)) {
            continue;
        }
        if (ctx.step() == Step::q4 && ctx.quiet_events_left(ts.civ) <= 0) {
            continue;  // it waits
        }
        EventSpec e = point_event(ctx, "tower_abandoned", ts.region, ts.settlement);
        e.participants = {Participant{"site", EntityType::site, ts.site}, civ_role("civilization", ts.civ),
                          fig_role("figure", ts.master)};
        e.causes = {ts.master_death};
        const std::int64_t lapse = ctx.append(e);
        sites_->end_site_seam(ts.site, ctx.year(), lapse, 7);
        towers_[i].ended = true;
        stats_.towers_abandoned += 1;
    }
}

void FiguresSubsystem::books(StepContext& ctx) {
    const bool quiet = ctx.step() == Step::q4;
    const std::int64_t p =
        quiet ? std::min<std::int64_t>(1000, checked_mul(tuning_.book_permille, ctx.years())) : tuning_.book_permille;
    const auto n = static_cast<std::int64_t>(figures_.size());
    for (std::int64_t id = 1; id <= n; ++id) {
        const Figure& f = figure(id);
        if (f.role != CASTER_ROLE || f.status != ALIVE || f.books >= tuning_.books_max || f.tower == 0 ||
            !tower_open(f.tower)) {  // P5-04a 21.4: no book from an ended tower
            continue;
        }
        if (!chance_pm(ctx.draw(keys_[BOOK], word(id), 0, 0), p) || (quiet && ctx.quiet_events_left(f.civ) <= 0)) {
            continue;
        }
        const auto k = static_cast<std::int64_t>(books_.size()) + 1;
        if (k > MAX_BOOKS) {
            fail("history: bound: books exceed 100000");
        }
        const CultureData& cu = culture(f.culture);
        const std::vector<std::string>& titles = cu.naming.book_titles;
        if (titles.empty()) {
            fail("history: figures: culture '" + cu.key + "' has no book titles");
        }
        const std::uint64_t nt = titles.size();
        const std::uint64_t start = pick(ctx.draw(keys_[NAMES_BOOK], word(k), 0, 0), nt);
        NameRegistry& registry = peoples_.mutable_name_registry();
        std::string title;
        for (std::uint64_t j = 0; j < nt && title.empty(); ++j) {
            const std::string& candidate = titles[static_cast<std::size_t>((start + j) % nt)];
            if (!registry.contains(candidate)) {
                title = candidate;
            }
        }
        for (std::uint64_t j = 2; title.empty(); ++j) {
            std::string candidate = titles[static_cast<std::size_t>(start)] + " " + roman(j);
            if (candidate.size() > NAME_MAX_BYTES) {
                fail("names: a name longer than 64 bytes");
            }
            if (!registry.contains(candidate)) {
                title = std::move(candidate);
            }
        }
        registry.add(title);
        const std::int64_t tower_event = f.tower_event;
        const std::int64_t last_book = f.last_book;
        const std::int64_t site = f.tower;
        const std::int64_t civ = f.civ;
        EventSpec e = point_event(ctx, "book_written", ctx.event_region(tower_event), 0);
        e.participants = {fig_role("figure", id), civ_role("civilization", civ),
                          Participant{"site", EntityType::site, site}};
        e.causes = {tower_event};
        if (last_book != 0) {
            e.causes.push_back(last_book);
        }
        const std::int64_t ev = ctx.append(e);
        books_.push_back(BookState{k, title, id, site, ctx.year(), ev});
        Figure& g = figure(id);
        g.books += 1;
        g.last_book = ev;
        stats_.books += 1;
    }
}

void FiguresSubsystem::blights(StepContext& ctx) {
    const auto n = static_cast<std::int64_t>(figures_.size());
    for (std::int64_t id = 1; id <= n; ++id) {
        const Figure f = figure(id);
        if (f.role != CASTER_ROLE || f.status != ALIVE || f.blights > 0 || f.tower == 0 || !tower_open(f.tower)) {
            continue;  // P5-04a 21.4: no blight from an ended tower
        }
        if (!chance_ppm(ctx.draw(keys_[BLIGHT], word(id), 0, 0), tuning_.blight_ppm)) {
            continue;
        }
        const std::int64_t region = ctx.event_region(f.tower_event);
        State& state = ctx.state();
        std::vector<std::pair<std::int64_t, std::int64_t>> struck;  // (settlement, dead)
        std::int64_t total = 0;
        const std::int64_t ns = settlement_count(state);
        for (std::int64_t u = 1; u <= ns; ++u) {
            const Settlement& s = state.settlement(u);
            if (s.region != region || !conflict_detail::standing(s) || !ctx.visible(s)) {
                continue;
            }
            const std::int64_t dead = floor_div(checked_mul(s.population, tuning_.blight_toll_permille), 1000);
            if (dead > 0) {
                struck.emplace_back(u, dead);
                total = checked_add(total, dead);
            }
        }
        for (const auto& [u, dead] : struck) {
            state.set_population(u, state.settlement(u).population - dead);
        }
        EventSpec e = point_event(ctx, "blight", region, 0);
        e.participants = {fig_role("figure", id), civ_role("civilization", f.civ),
                          Participant{"site", EntityType::site, f.tower}};
        // FA-01 9.2: the strength, 1 to 3, from the dead.
        const std::int64_t strength = 1 + (total >= tuning_.blight_strong_dead ? 1 : 0) +
                                      (total >= tuning_.blight_great_dead ? 1 : 0);
        e.values = {total, strength};
        e.causes = {f.tower_event};
        const std::int64_t ev = ctx.append(e);
        for (const auto& [u, dead] : struck) {
            (void)dead;
            peoples_.note_reduction(u, ev);
        }
        figure(id).blights += 1;
        stats_.blights += 1;
    }
}

// --- The present and the epithets (6.12, 6.10) -----------------------------------------------------------------

void FiguresSubsystem::present(StepContext& ctx) {
    if (!tuning_.name_rulers) {
        return;
    }
    const std::int64_t nc = civ_count(ctx.state());
    for (std::int64_t c = 1; c <= nc; ++c) {
        if (ctx.state().civ(c).ended_year || !line(c).has || line(c).reign.figure != 0) {
            continue;
        }
        const std::int64_t f = name_reign(ctx, c, 0);
        const Civilization& civ = ctx.state().civ(c);
        const std::int64_t region =
            civ.capital != 0 ? ctx.state().settlement(civ.capital).region : civ.home_region;
        EventSpec e = point_event(ctx, "reigned_at_end", region, 0);
        e.participants = {fig_role("figure", f), civ_role("civilization", c)};
        const std::int64_t ev = ctx.append(e);
        figure(f).start_event = ev;
        ctx.state().open_relation(figure_civ_key(f, c, "ruled"), ev);
    }
}

std::int64_t FiguresSubsystem::deed_value(const StepContext& ctx, const Figure& f, std::int64_t deed) const {
    switch (deed) {
        case 0: {  // founded_years
            if (f.role != RULER || f.reign_no != 1) {
                return 0;
            }
            const Civilization& c = ctx.state().civ(f.civ);
            const std::int64_t end = c.ended_year ? *c.ended_year : end_year_;
            return std::max<std::int64_t>(0, end - c.founded_year);
        }
        case 1: return f.tally.wars_won;
        case 2: return f.tally.conquests;
        case 3: return f.tally.betrayals;
        case 4: return f.realm_fell ? 1 : 0;
        case 5: {  // reign_permille
            if (f.role != RULER) {
                return 0;
            }
            const std::int64_t end = f.died ? *f.died : end_year_;
            return floor_div(checked_mul(std::max<std::int64_t>(0, end - f.office_from), 1000),
                             race(f.race).generation);
        }
        case 6: return f.battles_won;
        case 7: return f.battles_lost == 0 ? f.battles_won : 0;
        case 8: return f.slew_might;
        case 9: return f.exiled ? 1 : 0;
        case 10: return f.books;
        case 11: return f.blights;
        case 12: {  // P5-11 r2 4.3; r3: generals and heroes by bearer_corrupted
            if (f.role == RULER) {
                return f.tally.corrupted;
            }
            return (f.role == GENERAL || f.role == HERO_ROLE) && f.bearer_corrupted ? 1 : 0;
        }
        case 13: {  // P5-11a 5.4: cast_out
            if (f.role == RULER) {
                return f.tally.cast_out;
            }
            return (f.role == GENERAL || f.role == HERO_ROLE) && f.bearer_cast_out ? 1 : 0;
        }
        case 14: return f.role == RULER ? f.tally.order : 0;  // FA-04 3.4: order
        default: return 0;
    }
}

void FiguresSubsystem::epithets(const StepContext& ctx) {
    // Closing order: the dead by death event, then the living by id.
    std::vector<std::pair<std::int64_t, std::int64_t>> order;  // (key, id)
    for (const Figure& f : figures_) {
        order.emplace_back(f.died ? f.death_event : std::int64_t{0}, f.id);
    }
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) {
        const bool da = a.first != 0;
        const bool db = b.first != 0;
        if (da != db) {
            return da;  // the dead first
        }
        return da ? a.first < b.first : a.second < b.second;
    });
    std::map<std::string, std::int64_t> bearers;
    for (const auto& [key, id] : order) {
        (void)key;
        const Figure& f = figure(id);
        if (f.role == CHAMPION_ROLE || f.role == PROPHET_ROLE || f.role == SMITH_ROLE || f.role == FOUNDER_ROLE) {
            continue;  // P5-08 6.5: a champion keeps its epithet; a prophet (P5-11: a smith; FA-03: a founder) has none
        }
        std::string chosen;
        for (const EpithetRule& rule : tuning_.epithets) {
            if (rule.role != f.role) {
                continue;
            }
            std::string text = rule.text;
            if (text == SLAYER) {
                if (f.slew_might == 0 || f.slew_kind >= monster_kinds_.size()) {
                    continue;
                }
                text = monster_kinds_[f.slew_kind].second;
                if (text.empty()) {
                    continue;
                }
            }
            const std::int64_t v = deed_value(ctx, f, rule.deed);
            const auto it = bearers.find(text);
            const std::int64_t b = it == bearers.end() ? 0 : it->second;
            if ((rule.substantial > 0 && v >= rule.substantial) || (v >= rule.min && b < tuning_.epithet_repeat_max)) {
                chosen = std::move(text);
                break;
            }
        }
        if (!chosen.empty()) {
            bearers[chosen] += 1;
            figure(id).epithet = std::move(chosen);
        }
    }
}

// --- Rows (9.1, 9.3) ---------------------------------------------------------------------------------------------

std::vector<db::FigureRow> FiguresSubsystem::figure_rows() const {
    std::vector<db::FigureRow> out;
    for (const Figure& f : figures_) {
        db::FigureRow r;
        r.id = f.id;
        r.name = f.name;
        r.epithet = f.epithet;
        r.role = f.role;
        r.race = f.race;
        r.culture = f.culture;
        r.civ = f.civ;
        r.born = f.born;
        r.office_from = f.office_from;
        r.start_event = f.start_event;
        r.died = f.died;
        r.death_event = f.death_event;
        r.death_region = f.death_region;
        r.death_settlement = f.death_settlement;
        r.status = f.status;
        r.reign_no = f.reign_no;
        r.regnal = f.regnal;
        r.temper = f.temper;
        r.skill = f.skill;
        out.push_back(std::move(r));
    }
    return out;
}

std::vector<db::BookRow> FiguresSubsystem::book_rows() const {
    std::vector<db::BookRow> out;
    for (const BookState& b : books_) {
        out.push_back(db::BookRow{b.id, b.title, b.author, b.site, b.year, b.event});
    }
    return out;
}

}  // namespace worldgen::history
