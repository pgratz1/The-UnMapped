// P6-08a 14.2, 14.3: CreatureIndex and creature_why_text.

#include "worldgen/inspect/creature_index.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "inspect/derived_world.hpp"
#include "derive/marks_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/creatures.hpp"
#include "worldgen/derive/moods.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/land_mood_index.hpp"
#include "worldgen/stages/elevation.hpp"

namespace worldgen::inspect {

namespace {

template <std::size_t N>
std::string_view word_at(const std::array<std::string_view, N>& w, int code) {
    return code >= 1 && static_cast<std::size_t>(code) <= N ? w[static_cast<std::size_t>(code - 1)] : std::string_view{};
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

}  // namespace

std::string_view creature_nature_word(int nature) noexcept {
    return word_at(derive::creature_nature_words(), nature);
}
std::string_view creature_temper_word(int temper) noexcept {
    return word_at(derive::creature_temper_words(), temper);
}
std::string_view creature_anchor_word(int anchor) noexcept {
    return word_at(derive::creature_anchor_words(), anchor);
}
std::string_view creature_role_word(int role) noexcept {
    return word_at(derive::creature_role_words(), role);
}
std::string_view creature_quest_word(int quest) noexcept {
    const auto& w = derive::creature_quest_words();
    return quest >= 0 && static_cast<std::size_t>(quest) < w.size() ? w[static_cast<std::size_t>(quest)]
                                                                     : std::string_view{};
}

namespace {

// 14.2: the year from which each place is shown, the latest of its event's
// year and its site's origin_year (a site of history or a derived site), 0
// when it has neither; in place order.
std::vector<std::int64_t> shown_from_years(const std::vector<CreaturePlaceRow>& places,
                                           const history::LoadedHistory& history,
                                           const std::vector<db::DerivedSiteRow>& derived) {
    std::vector<std::int64_t> out;
    out.reserve(places.size());
    for (const CreaturePlaceRow& p : places) {
        std::int64_t from = 0;
        if (const history::HistoryView::Event* e = history.view.event(p.event); e != nullptr) {
            from = std::max(from, e->row.year);
        }
        if (p.site != 0) {
            if (const db::SiteRow* s = derive::marks_detail::by_id(std::span<const db::SiteRow>(history.tables.sites), p.site);
                s != nullptr) {
                from = std::max(from, s->origin_year);
            } else if (const db::DerivedSiteRow* d =
                           derive::marks_detail::by_id(std::span<const db::DerivedSiteRow>(derived), p.site);
                       d != nullptr) {
                from = std::max(from, d->origin_year);
            }
        }
        out.push_back(from);
    }
    return out;
}

}  // namespace

namespace {

// [r2] 14.3: the role and mood phrases of a place, names resolved.
class PhraseMaker {
public:
    PhraseMaker(const history::LoadedHistory& h, std::span<const db::RoadTableRow> roads,
                std::span<const db::LandMoodTableRow> moods, std::span<const db::DerivedSiteRow> derived,
                std::int64_t end_year)
        : h_(h), roads_(roads), moods_(moods), derived_(derived), end_(end_year) {}

    [[nodiscard]] std::string settlement_name(std::int64_t id) const {
        const db::SettlementRow* s =
            derive::marks_detail::by_id(std::span<const db::SettlementRow>(h_.tables.settlements), id);
        return s != nullptr ? s->name : std::string();
    }
    [[nodiscard]] std::string region_name(std::int64_t region) const {
        const std::string* n = h_.view.region_name_at_year(region, end_);
        return n != nullptr ? *n : std::string();
    }
    // W(s): "of <settlement>" or "in <region name at E>".
    [[nodiscard]] std::string where_site(std::int64_t site, std::int64_t region) const {
        std::int64_t settlement = 0;
        if (const db::SiteRow* s = derive::marks_detail::by_id(std::span<const db::SiteRow>(h_.tables.sites), site);
            s != nullptr) {
            settlement = s->settlement;
        } else if (const db::DerivedSiteRow* d = derive::marks_detail::by_id(derived_, site); d != nullptr) {
            settlement = d->settlement;
        }
        return settlement > 0 ? "of " + settlement_name(settlement) : "in " + region_name(region);
    }
    // The battle's year and "near <settlement>" or "in <region name at E>".
    [[nodiscard]] std::string battle(std::int64_t event, std::int64_t region) const {
        const history::HistoryView::Event* e = h_.view.event(event);
        if (e == nullptr) {
            return "in " + region_name(region);
        }
        return num(e->row.year) + " " +
               (e->row.settlement > 0 ? "near " + settlement_name(e->row.settlement) : "in " + region_name(region));
    }

    [[nodiscard]] std::string role(const CreaturePlaceRow& p, const CreatureRuleRow& r, const CreaturePlaceText& t) const {
        const std::string w = p.site != 0 ? where_site(p.site, p.region) : std::string();
        switch (p.anchor) {
            case derive::ANCHOR_BATTLEFIELD: return "on the battlefield of " + battle(p.event, p.region);
            case derive::ANCHOR_BARROW: return "at a barrow of the battle of " + battle(p.event, p.region);
            case derive::ANCHOR_TOMB: return "at a tomb " + w;
            case derive::ANCHOR_FORTRESS: return "in the fallen fortress " + w;
            case derive::ANCHOR_MINE: return "in the abandoned mine " + w;
            case derive::ANCHOR_LAIR: return "in the old lair " + w;
            case derive::ANCHOR_DEN: return "in the den " + w;
            case derive::ANCHOR_TEMPLE: return "in the fallen temple " + w;
            case derive::ANCHOR_SANCTUM: return "in the sanctum " + w;
            case derive::ANCHOR_TOWER: return "in the abandoned tower " + w;
            case derive::ANCHOR_SHRINE: return std::string("at the ") + (t.profane != 0 ? "profane" : "sacred") + " shrine " + w;
            case derive::ANCHOR_RELIC: {
                const db::ArtifactRow* a =
                    derive::marks_detail::by_id(std::span<const db::ArtifactRow>(h_.tables.artifacts), p.ref);
                return "drawn to " + (a != nullptr ? a->name : std::string()) + " " + w;
            }
            case derive::ANCHOR_WILD: {
                std::string out = "in the wilds of " + region_name(p.region) + " (" + t.biome;
                if (r.height_min != -1000 || r.height_max != 5000) {
                    out += ", " + num(t.height_m) + " m";
                }
                if (r.rock != 0 && t.rock >= 1 && t.rock <= 6) {
                    out += ", " + std::string(derive::creature_rock_words()[static_cast<std::size_t>(t.rock - 1)]) + " rock";
                }
                return out + ")";
            }
            case derive::ANCHOR_CROSSING: {
                const db::RoadTableRow* road = derive::marks_detail::by_id(roads_, p.ref);
                if (road != nullptr && road->from_settlement > 0 && road->to_settlement > 0) {
                    return "at the broken bridge on the road from " + settlement_name(road->from_settlement) + " to " +
                           settlement_name(road->to_settlement);
                }
                return "at a broken bridge in " + region_name(p.region);
            }
            case derive::ANCHOR_HEART: {
                const db::LandMoodTableRow* m = derive::marks_detail::by_id(moods_, p.ref);
                const std::string in = " in " + region_name(p.region);
                if (m == nullptr) {
                    return "at a heart of a mood" + in;
                }
                if (derive::is_focus_source(m->source)) {
                    return "at a fae " + std::string(derive::creature_focus_words()[static_cast<std::size_t>(
                                             m->source - derive::MOOD_SRC_RING + 1)]) + in;
                }
                if (m->source == derive::MOOD_SRC_BLIGHT) {
                    return "in the heart of a blight" + in;
                }
                return "on " + std::string(derive::mood_word_of(m->mood)) + " ground of the " +
                       std::string(derive::mood_source_word_of(m->source)) + in;
            }
            default: return std::string();
        }
    }

    [[nodiscard]] std::string mood(const CreaturePlaceRow& p, const CreatureRuleRow& r) const {
        if (p.mood == 0 || p.anchor == derive::ANCHOR_HEART) {
            return std::string();
        }
        const db::LandMoodTableRow* m = derive::marks_detail::by_id(moods_, p.mood);
        if (m == nullptr) {
            return std::string();
        }
        if (r.focus >= 1 && r.focus <= 3) {
            return "at a fae " + std::string(derive::creature_focus_words()[static_cast<std::size_t>(r.focus)]);
        }
        if (r.mood == 5) {
            return "in the heart of a blight";
        }
        return "on " + std::string(derive::mood_word_of(m->mood)) + " ground (" +
               std::string(derive::mood_source_word_of(m->source)) + ")";
    }

private:
    const history::LoadedHistory& h_;
    std::span<const db::RoadTableRow> roads_;
    std::span<const db::LandMoodTableRow> moods_;
    std::span<const db::DerivedSiteRow> derived_;
    std::int64_t end_ = 0;
};

}  // namespace

db::Result<CreatureIndex> CreatureIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                              const SiteIndex* sites, const LandMoodIndex* moods,
                                              const RoadIndex* /*roads*/, const RockIndex* /*rock*/,
                                              const PlanIndex* /*plans*/) {
    try {
        // 15.2: land_mood_tables_problem first. A given LandMoodIndex was
        // loaded through LandMoodIndex::load, which ran it already.
        if (moods == nullptr) {
            db::Result<LandMoodIndex> lm = LandMoodIndex::load(world, history, sites, nullptr);
            if (!lm.ok()) {
                return lm.error();
            }
        }
        db::Result<std::vector<db::CreatureKindTableRow>> kinds = db::read_creature_kind_rows(world);
        if (!kinds.ok()) {
            return kinds.error();
        }
        db::Result<std::vector<db::CreatureRuleTableRow>> rules = db::read_creature_rule_rows(world);
        if (!rules.ok()) {
            return rules.error();
        }
        db::Result<std::vector<db::CreaturePlaceTableRow>> places = db::read_creature_place_rows(world);
        if (!places.ok()) {
            return places.error();
        }
        const std::vector<std::string> stages = world.stages();
        const auto ran = [&stages](std::string_view s) { return std::find(stages.begin(), stages.end(), s) != stages.end(); };
        derive::CreatureCheckWorld w;
        w.n = static_cast<std::int32_t>(world.map_size());
        w.creatures_ran = ran("creatures");
        w.moods_ran = ran("moods");
        if (w.creatures_ran) {
            w.meta = derive::creatures_meta_from([&world](const std::string& key) { return world.meta(key); });
            if (w.meta.bad_key) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + *w.meta.bad_key + "' (stage creatures)"};
            }
        }
        const bool any = !kinds.value().empty() || !rules.value().empty() || !places.value().empty();
        if (any && history == nullptr) {
            return db::Error{db::ErrorCode::corrupt_layer, "creature: the tables have rows but no history was given"};
        }
        auto dw = std::make_unique<detail::DerivedWorld>();
        std::optional<derive::CreaturesInput> input;
        const bool loaded = history != nullptr && (any || (w.creatures_ran && w.moods_ran));
        if (loaded) {
            if (const std::optional<db::Error> e = detail::load_derived_world(world, *history, true, *dw)) {
                return *e;
            }
            input = detail::creatures_input_of(*dw, *history, kinds.value(), rules.value());
        }
        if (const std::optional<std::string> bad = derive::creature_tables_problem(
                kinds.value(), rules.value(), places.value(), w, input ? &*input : nullptr)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        CreatureIndex ix;
        ix.has_creatures_ = w.creatures_ran;
        for (const db::CreatureKindTableRow& k : kinds.value()) {
            ix.kinds_.push_back(CreatureKindRow{k.id, k.key, k.name, k.plural, k.noun, static_cast<int>(k.nature),
                                                static_cast<int>(k.temper), k.might, static_cast<int>(k.group_min),
                                                static_cast<int>(k.group_max), static_cast<int>(k.world_max),
                                                static_cast<int>(k.quest)});
        }
        for (const db::CreatureRuleTableRow& r : rules.value()) {
            ix.rules_.push_back(CreatureRuleRow{
                r.kind, static_cast<int>(r.seq), static_cast<int>(r.anchor), static_cast<int>(r.weight), r.biomes,
                static_cast<int>(r.height_min), static_cast<int>(r.height_max), static_cast<int>(r.rock),
                static_cast<int>(r.timber_min), static_cast<int>(r.water), static_cast<int>(r.mood),
                static_cast<int>(r.focus), static_cast<int>(r.camp), static_cast<int>(r.profane), r.prize,
                r.strength_min, static_cast<int>(r.min_cells), r.sources});
        }
        for (const db::CreaturePlaceTableRow& p : places.value()) {
            ix.places_.push_back(CreaturePlaceRow{p.id, p.kind, static_cast<int>(p.role), static_cast<int>(p.anchor),
                                                  static_cast<int>(p.rule), p.site, p.ref, p.region,
                                                  static_cast<std::int32_t>(p.x), static_cast<std::int32_t>(p.y),
                                                  static_cast<int>(p.count), p.event, p.mood, static_cast<int>(p.floor)});
        }
        if (loaded) {
            ix.dungeons_ = dw->dungeons;
            ix.from_years_ = shown_from_years(ix.places_, *history, dw->derived);
            const derive::marks_detail::MarkFacts facts(dw->marks_input);
            db::Result<std::vector<db::RoadTableRow>> road_rows = db::read_road_rows(world);
            if (!road_rows.ok()) {
                return road_rows.error();
            }
            const PhraseMaker phrases(*history, road_rows.value(), dw->moods, dw->derived, dw->marks_input.end_year);
            for (const CreaturePlaceRow& p : ix.places_) {
                CreaturePlaceText t;
                const std::size_t c = static_cast<std::size_t>(p.y) * static_cast<std::size_t>(dw->n) +
                                      static_cast<std::size_t>(p.x);
                const db::BiomeRow* b = derive::marks_detail::by_id(std::span<const db::BiomeRow>(dw->biomes),
                                                                    std::int64_t{dw->biome[c]});
                t.biome = b != nullptr ? b->name : std::string();
                const std::int64_t mm = worldgen::height_mm(std::int32_t{dw->elevation[c]});
                t.height_m = static_cast<int>(mm >= 0 ? mm / 1000 : -((-mm + 999) / 1000));
                if (dw->rock_cells[c] != 0U) {
                    const db::RockDistrictTableRow* d = derive::marks_detail::by_id(
                        std::span<const db::RockDistrictTableRow>(dw->districts), std::int64_t{dw->district[c]});
                    t.rock = d != nullptr ? static_cast<int>(d->character) + 1 : 0;
                }
                if (p.role == derive::ROLE_SUCCESSOR) {
                    const auto it = std::lower_bound(ix.dungeons_.begin(), ix.dungeons_.end(), p.site,
                                                     [](const db::DungeonTableRow& d, std::int64_t s) { return d.site < s; });
                    if (it != ix.dungeons_.end() && it->site == p.site) {
                        if (it->inhabitant_type == 6) {
                            const db::BeastRow* be = derive::marks_detail::by_id(
                                std::span<const db::BeastRow>(history->tables.beasts), it->inhabitant);
                            t.after = "the " + (be != nullptr ? be->plural : std::string("beasts"));  // 14.3: `the <beast plural>`
                        } else if (it->inhabitant_type == 7) {
                            const db::MonsterKindRow* mk = derive::marks_detail::by_id(
                                std::span<const db::MonsterKindRow>(history->tables.monster_kinds), it->inhabitant);
                            t.after = mk != nullptr ? mk->noun : std::string("a monster");
                        }
                    }
                }
                if (p.anchor == derive::ANCHOR_SHRINE) {
                    for (const db::SiteRow& s : history->tables.sites) {
                        if (s.id == p.site) {
                            const db::EventRow* e = facts.event(s.origin_event);
                            t.profane = e != nullptr ? static_cast<int>(facts.value(*e, "profane")) : 0;
                        }
                    }
                }
                if (const CreatureRuleRow* rr = ix.rule(p.kind, p.rule); rr != nullptr) {
                    t.role_phrase = phrases.role(p, *rr, t);
                    t.mood_phrase = phrases.mood(p, *rr);
                }
                ix.texts_.push_back(std::move(t));
            }
        }
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the creatures"};
    } catch (const FatalError& e) {
        return db::Error{db::ErrorCode::corrupt_layer, std::string("creature: ") + e.what()};
    }
}

CreatureIndex CreatureIndex::from_rows(std::vector<CreatureKindRow> kinds, std::vector<CreatureRuleRow> rules,
                                       std::vector<CreaturePlaceRow> places, std::vector<db::DungeonTableRow> dungeons) {
    CreatureIndex ix;
    std::stable_sort(kinds.begin(), kinds.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
    std::stable_sort(rules.begin(), rules.end(),
                     [](const auto& a, const auto& b) { return std::make_pair(a.kind, a.seq) < std::make_pair(b.kind, b.seq); });
    std::stable_sort(places.begin(), places.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
    std::stable_sort(dungeons.begin(), dungeons.end(), [](const auto& a, const auto& b) { return a.site < b.site; });
    ix.has_creatures_ = true;
    ix.kinds_ = std::move(kinds);
    ix.rules_ = std::move(rules);
    ix.places_ = std::move(places);
    ix.dungeons_ = std::move(dungeons);
    return ix;
}

const CreatureKindRow* CreatureIndex::kind(std::int64_t id) const noexcept {
    const auto it = std::lower_bound(kinds_.begin(), kinds_.end(), id,
                                     [](const CreatureKindRow& r, std::int64_t v) { return r.id < v; });
    return it != kinds_.end() && it->id == id ? &*it : nullptr;
}

std::vector<const CreatureRuleRow*> CreatureIndex::rules_of(std::int64_t kind) const {
    std::vector<const CreatureRuleRow*> out;
    for (const CreatureRuleRow& r : rules_) {
        if (r.kind == kind) {
            out.push_back(&r);
        }
    }
    return out;
}

const CreatureRuleRow* CreatureIndex::rule(std::int64_t kind, int seq) const noexcept {
    for (const CreatureRuleRow& r : rules_) {
        if (r.kind == kind && r.seq == seq) {
            return &r;
        }
    }
    return nullptr;
}

const CreaturePlaceRow* CreatureIndex::place(std::int64_t id) const noexcept {
    const auto it = std::lower_bound(places_.begin(), places_.end(), id,
                                     [](const CreaturePlaceRow& r, std::int64_t v) { return r.id < v; });
    return it != places_.end() && it->id == id ? &*it : nullptr;
}

const CreaturePlaceRow* CreatureIndex::of_site(std::int64_t site) const noexcept {
    if (site == 0) {
        return nullptr;
    }
    for (const CreaturePlaceRow& p : places_) {
        if (p.site == site) {
            return &p;
        }
    }
    return nullptr;
}

std::vector<std::int64_t> CreatureIndex::at_cell(std::int32_t x, std::int32_t y) const {
    std::vector<std::int64_t> out;
    for (const CreaturePlaceRow& p : places_) {
        if (p.x == x && p.y == y) {
            out.push_back(p.id);
        }
    }
    return out;
}

std::vector<std::int64_t> CreatureIndex::in_region(std::int64_t region) const {
    std::vector<std::int64_t> out;
    for (const CreaturePlaceRow& p : places_) {
        if (p.region == region) {
            out.push_back(p.id);
        }
    }
    return out;
}

std::vector<std::int64_t> CreatureIndex::friendly() const {
    std::vector<std::int64_t> out;
    for (const CreaturePlaceRow& p : places_) {
        const CreatureKindRow* k = kind(p.kind);
        if (k != nullptr && k->temper == derive::TEMPER_FRIENDLY) {
            out.push_back(p.id);
        }
    }
    return out;
}

std::vector<std::int64_t> CreatureIndex::of_kind(std::int64_t kind) const {
    std::vector<std::int64_t> out;
    for (const CreaturePlaceRow& p : places_) {
        if (p.kind == kind) {
            out.push_back(p.id);
        }
    }
    return out;
}

std::int64_t CreatureIndex::shown_from(std::int64_t id) const noexcept {
    return id >= 1 && static_cast<std::size_t>(id) <= from_years_.size() ? from_years_[static_cast<std::size_t>(id - 1)]
                                                                        : 0;
}

const CreaturePlaceText* CreatureIndex::place_text(std::int64_t id) const noexcept {
    return id >= 1 && static_cast<std::size_t>(id) <= texts_.size() ? &texts_[static_cast<std::size_t>(id - 1)] : nullptr;
}

Occupant CreatureIndex::occupant_of(std::int64_t site) const {
    const CreaturePlaceRow* p = of_site(site);
    if (p != nullptr && (p->role == derive::ROLE_TENANT || p->role == derive::ROLE_SUCCESSOR)) {
        return Occupant{8, p->id};
    }
    const auto it = std::lower_bound(dungeons_.begin(), dungeons_.end(), site,
                                     [](const db::DungeonTableRow& d, std::int64_t s) { return d.site < s; });
    if (it != dungeons_.end() && it->site == site && it->inhabitant_type != 0) {
        return Occupant{static_cast<int>(it->inhabitant_type), it->inhabitant};
    }
    return Occupant{};
}

std::string creature_why_text(const CreatureIndex& creatures, const SiteIndex& /*sites*/,
                              const LandMoodIndex& /*moods*/, const CreaturePlaceRow& p) {
    const CreatureKindRow* k = creatures.kind(p.kind);
    const CreatureRuleRow* r = creatures.rule(p.kind, p.rule);
    if (k == nullptr || r == nullptr) {
        return "";
    }
    const CreaturePlaceText* t = creatures.place_text(p.id);
    // [r2] 14.3: the subject, one capital rule for single and group.
    std::string out = p.count == 1 ? k->noun : num(p.count) + " " + k->plural;
    if (!out.empty() && out[0] >= 'a' && out[0] <= 'z') {
        out[0] = static_cast<char>(out[0] - 'a' + 'A');
    }
    out += " (" + std::string(creature_temper_word(k->temper)) + "), ";
    if (t != nullptr) {
        out += t->role_phrase;
        if (!t->mood_phrase.empty()) {
            out += ", " + t->mood_phrase;
        }
        if (p.role == derive::ROLE_SUCCESSOR && !t->after.empty()) {
            out += ", after " + t->after;
        }
    } else {
        out += "at a " + std::string(creature_anchor_word(p.anchor));  // an index without a world: no names
    }
    if (p.floor == 1) {
        out += " (floor)";
    }
    return out + ".";
}

std::string creature_why_text(const CreatureIndex& creatures, const SiteIndex& sites, const LandMoodIndex& moods,
                              const RoadIndex& /*roads*/, const history::LoadedHistory& /*history*/,
                              const CreaturePlaceRow& place) {
    return creature_why_text(creatures, sites, moods, place);
}

}  // namespace worldgen::inspect
