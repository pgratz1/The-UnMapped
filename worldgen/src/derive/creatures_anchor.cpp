// P6-08a 5 and 6 (generator 0.57.0): the anchors, the three passes and the
// floor of the stage `creatures`, and the stage itself.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/creatures_internal.hpp"
#include "derive/marks_internal.hpp"
#include "derive/moods_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/derive/creatures.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/stages/creatures.hpp"
#include "worldgen/stages/moods.hpp"

namespace worldgen::derive {

namespace {

using namespace creatures_detail;
using moods_detail::num;

[[noreturn]] void fail(const std::string& what) {
    throw FatalError("creatures: " + what);
}

constexpr int PASS_S = 1, PASS_B = 2, PASS_W = 3, PASS_H = 4;  // the key word w0 of 12 ([r2] H is 4)

struct Raw {
    std::int64_t kind = 0, seq = 0, anchor = 0, weight = 0;  // weight: weight x prize fit
    std::size_t cell = 0;
    std::int64_t event = 0, ref = 0;
};

struct Instance {
    int pass = 0;
    std::int64_t a = 0, b = 0;  // the draw keys (pass, a, b, 0)
    std::int64_t role = 0, site = 0, fill = 0;
    std::vector<Raw> raws;  // ascending kind
    bool placed = false;
    std::vector<std::int64_t> anchors;  // the anchors of the instance (pass S), for the report
};

// The fill class of an anchor (5), as the fill field's value.
std::int64_t fill_of_class(const CreaturesTuning& t, std::string_view cls) {
    if (cls == "battlefield") return t.fill_battlefield;
    if (cls == "barrow") return t.fill_barrow;
    if (cls == "tomb") return t.fill_tomb;
    if (cls == "fortress") return t.fill_fortress;
    if (cls == "mine") return t.fill_mine;
    if (cls == "lair") return t.fill_lair;
    if (cls == "den") return t.fill_den;
    if (cls == "temple") return t.fill_temple;
    if (cls == "shrine") return t.fill_shrine;
    if (cls == "sanctum") return t.fill_sanctum;
    if (cls == "tower") return t.fill_tower;
    if (cls == "crossing") return t.fill_crossing;
    return t.fill_wild;
}

std::string_view origin_class(std::int64_t origin) {
    switch (origin) {
        case ORIGIN_TOMB: return "tomb";
        case ORIGIN_MINE: return "mine";
        case ORIGIN_FALLEN_FORTRESS: return "fortress";
        case ORIGIN_CULT_SANCTUM: return "sanctum";
        default: return "lair";
    }
}

class Builder {
public:
    Builder(const CreaturesInput& in, const CreaturesTuning& t)
        : in_(in), t_(t), facts_(*in.history), cells_(in, t),
          sites_(moods_detail::site_views(in.history->sites, in.derived_sites)) {
        const std::size_t nk = in.kinds.size();
        rules_.resize(nk);
        for (const db::CreatureRuleTableRow& r : in.rules) {
            if (r.kind < 1 || static_cast<std::size_t>(r.kind) > nk) {
                fail("rule of kind " + num(r.kind) + " names no kind");
            }
            rules_[static_cast<std::size_t>(r.kind - 1)].push_back(&r);
        }
        counts_.assign(nk, 0);
        cells_of_.resize(nk);
        taken_.assign(static_cast<std::size_t>(in.n) * static_cast<std::size_t>(in.n), 0U);
        const std::int64_t scale = checked_mul(std::int64_t{in.n}, std::int64_t{in.n}) / 1048576;
        scale_ = std::max<std::int64_t>(1, scale);
    }

    void use_kin(std::span<const CreatureKin> kin) { set_kin(kin); }

    CreaturesOutput run() {
        site_instances();
        bridge_instances();
        heart_instances();  // [r2] 6.3a: after pass B, before pass W
        wild_instances();
        friendly_pass();  // lead ruling L-10: the friendly kinds first, in a keyed order per world
        for (Instance& inst : instances_) {
            pass(inst);
        }
        CreaturesOutput out;
        out.floor = floor();
        out.places = std::move(places_);
        // P6-09a 14: the anchor instances at which a kind gave way.
        for (const Instance& inst : instances_) {
            bool gave_way = false;
            for (const Raw& r : inst.raws) {
                gave_way = gave_way || kin_blocked(r);
            }
            out.kin_removed += gave_way ? 1 : 0;
        }
        return out;
    }

    // [r2] 5 and 17: the eligible mine and lair dungeons, the heart
    // instances and the clear cells (no draw).
    CreatureEligibility eligibility() {
        site_instances();
        heart_instances();
        CreatureEligibility e;
        for (const Instance& inst : instances_) {
            if (inst.pass == PASS_H) {
                ++e.hearts;
                continue;
            }
            const db::DungeonTableRow* d = moods_detail::dungeon_of(in_.dungeons, inst.site);
            if (d == nullptr) {
                continue;
            }
            for (const std::int64_t a : inst.anchors) {
                if (a == ANCHOR_MINE && d->origin == ORIGIN_MINE) {
                    e.mines.push_back(inst.site);
                } else if (a == ANCHOR_LAIR && d->origin == ORIGIN_LAIR) {
                    e.lairs.push_back(inst.site);
                }
            }
        }
        e.clear = cells_.clear;
        return e;
    }

private:
    const CreaturesInput& in_;
    const CreaturesTuning& t_;
    marks_detail::MarkFacts facts_;
    CellFacts cells_;
    std::vector<moods_detail::SiteView> sites_;
    std::vector<std::vector<const db::CreatureRuleTableRow*>> rules_;
    std::vector<std::int64_t> counts_;
    std::vector<std::vector<std::size_t>> cells_of_;
    std::vector<std::uint8_t> taken_;
    std::int64_t scale_ = 1;
    std::int64_t friendly_ = 0;  // [r2] places of friendly kinds made so far
    std::vector<std::int64_t> friendly_regions_;  // [r4] L-18: regions of the friendly places, in placing order
    std::vector<Instance> instances_;
    std::vector<db::CreaturePlaceTableRow> places_;
    // P6-09a 14: per creature kind (index id - 1), empty or one flag per
    // region id: 1 where a living named kin has its lair_site.
    std::vector<std::vector<std::uint8_t>> kin_regions_;

    void set_kin(std::span<const CreatureKin> kin) {
        kin_regions_.assign(in_.kinds.size(), {});
        const std::size_t regions = in_.regions.size() + 1;
        for (const CreatureKin& pair : kin) {
            std::vector<std::uint8_t>& flags = kin_regions_[static_cast<std::size_t>(pair.creature - 1)];
            for (const db::MonsterRow& m : in_.history->monsters) {  // ascending id
                if (m.kind != pair.monster || (m.status != 1 && m.status != 2) || m.lair_site == 0) {
                    continue;
                }
                for (const db::SiteRow& s : in_.history->sites) {
                    if (s.id == m.lair_site && s.region >= 1 && static_cast<std::size_t>(s.region) < regions) {
                        if (flags.empty()) {
                            flags.assign(regions, 0);
                        }
                        flags[static_cast<std::size_t>(s.region)] = 1;
                    }
                }
            }
        }
    }

    // 14: the raw's kind gives way at its cell: the cell's region holds the
    // lair of a living named monster of its kin.
    [[nodiscard]] bool kin_blocked(const Raw& r) const {
        const auto ki = static_cast<std::size_t>(r.kind - 1);
        if (ki >= kin_regions_.size() || kin_regions_[ki].empty()) {
            return false;
        }
        const std::size_t region = in_.region_layer[r.cell];
        return region < kin_regions_[ki].size() && kin_regions_[ki][region] != 0;
    }

    [[nodiscard]] const db::CreatureKindTableRow& kind(std::int64_t id) const {
        return in_.kinds[static_cast<std::size_t>(id - 1)];
    }

    [[nodiscard]] std::size_t cell_of(std::int64_t x, std::int64_t y) const {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(in_.n) + static_cast<std::size_t>(x);
    }

    [[nodiscard]] bool usable(std::size_t c) const {
        return cells_.clear[c] != 0U && in_.region_layer[c] >= 1U;
    }

    [[nodiscard]] std::int64_t battle_dead(std::int64_t event) const {
        const db::EventRow* e = facts_.event(event);
        return e != nullptr ? facts_.value(*e, "winner_dead") + facts_.value(*e, "loser_dead") : 0;
    }

    // h(s) (5).
    [[nodiscard]] std::int64_t h_event(const moods_detail::SiteView& s) const {
        if (s.ended_year) {
            return s.ending_event;
        }
        const db::SettlementRow* t = s.settlement > 0 ? marks_detail::by_id(in_.history->settlements, s.settlement) : nullptr;
        if (t != nullptr && t->ruined_year) {
            return t->ruin_event;
        }
        return s.origin_event;
    }

    // --- pass S ------------------------------------------------------------------------------

    void site_instances() {
        const history::EventCatalogue& cat = history::compiled_event_catalogue();
        const auto kind_id = [&cat](std::string_view name) {
            const history::KindDef* k = cat.find(name);
            return k != nullptr ? k->id : -1;
        };
        const std::int64_t k_delve = kind_id("delving_deepened"), k_taken = kind_id("tower_taken_up"),
                           k_left = kind_id("tower_abandoned");
        std::vector<std::pair<std::int64_t, std::int64_t>> depth, tower_last;  // (site, value)
        for (const db::EventRow& e : in_.history->events) {  // ascending id
            if (e.year > in_.end_year) {
                continue;
            }
            if (e.kind == k_delve) {
                depth.emplace_back(facts_.role_first(e, "site"), facts_.value(e, "depth"));
            } else if (e.kind == k_taken || e.kind == k_left) {
                tower_last.emplace_back(facts_.role_first(e, "site"), e.kind);
            }
        }
        std::stable_sort(depth.begin(), depth.end());
        std::stable_sort(tower_last.begin(), tower_last.end(),
                         [](const auto& x, const auto& y) { return x.first < y.first; });
        const auto depth_of = [&depth](std::int64_t site) {
            std::int64_t d = 0;
            for (auto it = std::lower_bound(depth.begin(), depth.end(), std::make_pair(site, std::int64_t{-1}));
                 it != depth.end() && it->first == site; ++it) {
                d = std::max(d, it->second);
            }
            return d;
        };
        const auto tower_empty = [&tower_last, k_left](std::int64_t site) {
            std::int64_t last = 0;
            for (const auto& [s, k] : tower_last) {
                if (s == site) {
                    last = k;  // stable order: the event of largest id last
                }
            }
            return last == k_left;
        };
        std::vector<std::pair<std::int64_t, std::size_t>> prize_at;  // (site, index), ascending
        for (std::size_t i = 0; i < in_.prizes.size(); ++i) {
            prize_at.emplace_back(in_.prizes[i].site, i);
        }
        std::stable_sort(prize_at.begin(), prize_at.end(),
                         [](const auto& x, const auto& y) { return x.first < y.first; });

        for (const moods_detail::SiteView& s : sites_) {
            if (s.x < 0 || s.y < 0 || s.x >= in_.n || s.y >= in_.n) {
                continue;
            }
            const std::size_t c = cell_of(s.x, s.y);
            if (!usable(c)) {
                continue;
            }
            const db::DungeonTableRow* d = moods_detail::dungeon_of(in_.dungeons, s.id);
            if (d != nullptr && d->inhabitant_type >= 1 && d->inhabitant_type <= 5) {
                continue;
            }
            bool ruined = true;
            if (s.settlement > 0) {
                const db::SettlementRow* t = marks_detail::by_id(in_.history->settlements, s.settlement);
                if (t == nullptr) {
                    fail("site s" + num(s.id) + " names no settlement " + num(s.settlement));
                }
                ruined = t->ruined_year.has_value();
            }
            // Prizes of the dungeon: the class mask and the smallest evil artifact.
            std::int64_t mask = 0, relic = 0, relic_event = 0;
            if (d != nullptr) {
                for (auto it = std::lower_bound(prize_at.begin(), prize_at.end(), std::make_pair(s.id, std::size_t{0}),
                                                [](const auto& x, const auto& y) { return x.first < y.first; });
                     it != prize_at.end() && it->first == s.id; ++it) {
                    const db::DungeonPrizeRow& p = in_.prizes[it->second];
                    std::int64_t cls = 0;
                    if (p.kind == PRIZE_ARTIFACT) {
                        const db::ArtifactRow* a = marks_detail::by_id(in_.history->artifacts, p.ref);
                        if (a == nullptr) {
                            fail("prize " + num(p.id) + " names no artifact " + num(p.ref));
                        }
                        const db::ArtifactKindRow* ak = marks_detail::by_id(in_.artifact_kinds, a->kind);
                        cls = ak != nullptr ? ak->artifact_class : 0;
                        if (facts_.evil(*a) && (relic == 0 || a->id < relic)) {
                            relic = a->id;
                            relic_event = p.source_event;
                        }
                    } else if (p.kind == 3) {
                        cls = p.subkind;
                    } else if (p.kind == 4) {
                        cls = p.subkind + 5;
                    } else if (p.kind == 2) {
                        cls = 11;
                    }
                    if (cls >= 1 && cls <= 11) {
                        mask |= std::int64_t{1} << cls;
                    }
                }
            }
            std::vector<AnchorFacts> anchors;
            std::string_view cls0;
            const auto add = [&](std::int64_t anchor, std::string_view cls, std::int64_t event, std::int64_t god,
                                 std::int64_t strength, std::int64_t ref, std::int64_t profane) {
                if (anchors.empty()) {
                    cls0 = cls;
                }
                anchors.push_back(AnchorFacts{anchor, god, strength, event, ref, profane});
            };
            if (s.derived) {
                if (s.kind == 11) {
                    add(ANCHOR_BATTLEFIELD, "battlefield", s.origin_event, 0, battle_dead(s.origin_event), 0, 0);
                } else if (s.kind == 12) {
                    add(ANCHOR_BARROW, d != nullptr ? "tomb" : "barrow", s.origin_event, 0,
                        battle_dead(s.origin_event), 0, 0);
                } else if (s.kind == 13) {
                    add(ANCHOR_TOMB, "tomb", s.origin_event, 0, 0, 0, 0);
                }
            }
            if (d != nullptr && d->origin == ORIGIN_FALLEN_FORTRESS && ruined) {
                add(ANCHOR_FORTRESS, "fortress", h_event(s), 0, 0, 0, 0);
            }
            if (d != nullptr && d->origin == ORIGIN_MINE && ruined && (s.ended_year || s.settlement == 0 || ruined)) {
                add(ANCHOR_MINE, "mine", h_event(s), 0, s.derived ? 0 : depth_of(s.id), 0, 0);
            }
            if (!s.derived && s.kind == 1 && d != nullptr && d->origin == ORIGIN_LAIR && ruined) {
                add(ANCHOR_LAIR, "lair", h_event(s), 0, 0, 0, 0);
            }
            if (s.derived && s.kind == SITE_KIND_DEN && d != nullptr) {
                add(ANCHOR_DEN, "den", s.origin_event, 0, 0, 0, 0);
            }
            if (!s.derived && s.kind == 6 && s.ended_year && ruined) {
                add(ANCHOR_TEMPLE, d != nullptr ? "sanctum" : "temple", h_event(s), temple_god(s), 0, 0, 0);
            }
            if (!s.derived && s.kind == 5) {
                const db::EventRow* e = facts_.event(s.origin_event);
                add(ANCHOR_SHRINE, "shrine", s.origin_event, e != nullptr ? facts_.role_first(*e, "actor") : 0, 0, 0,
                    e != nullptr ? facts_.value(*e, "profane") : 0);
            }
            if (!s.derived && s.kind == 7 && d != nullptr && ruined) {
                const db::EventRow* e = facts_.event(s.origin_event);
                add(ANCHOR_SANCTUM, "sanctum", h_event(s), e != nullptr ? facts_.role_first(*e, "god") : 0, 0, 0, 0);
            }
            if (!s.derived && s.kind == 4 && (s.ended_year || tower_empty(s.id))) {
                add(ANCHOR_TOWER, "tower", h_event(s), 0, 0, 0, 0);
            }
            if (d != nullptr && relic != 0 && ruined) {
                const db::ArtifactRow* a = marks_detail::by_id(in_.history->artifacts, relic);
                add(ANCHOR_RELIC, origin_class(d->origin), relic_event, a->god, 0, relic, 0);
            }
            if (anchors.empty()) {
                continue;
            }
            Instance inst;
            inst.pass = PASS_S;
            inst.a = s.id;
            inst.site = s.id;
            inst.role = d == nullptr ? ROLE_HAUNT : (d->inhabitant_type == 0 ? ROLE_TENANT : ROLE_SUCCESSOR);
            for (const AnchorFacts& af : anchors) {
                inst.anchors.push_back(af.anchor);
            }
            inst.fill = inst.role == ROLE_SUCCESSOR ? t_.successor_permille : fill_of_class(t_, cls0);
            for (std::size_t ki = 0; ki < rules_.size(); ++ki) {
                if (inst.role == ROLE_SUCCESSOR && in_.kinds[ki].nature == NATURE_UNDEAD) {
                    continue;
                }
                std::optional<Raw> best;
                for (const AnchorFacts& af : anchors) {
                    const bool has_god = af.god != 0;
                    const std::int64_t camp = has_god ? facts_.camp(af.god) : 0;
                    for (const db::CreatureRuleTableRow* r : rules_[ki]) {
                        if (r->anchor != af.anchor || !site_matches(*r, af, camp, has_god, mask) ||
                            !cell_matches(cells_, in_, *r, c)) {
                            continue;
                        }
                        const std::int64_t w = r->prize != 0 ? checked_mul(r->weight, t_.prize_fit_permille) / 1000
                                                             : r->weight;
                        if (!best || w > best->weight || (w == best->weight && r->seq < best->seq)) {
                            best = Raw{r->kind, r->seq, r->anchor, w, c, af.event, af.ref};
                        }
                    }
                }
                if (best) {
                    inst.raws.push_back(*best);
                }
            }
            instances_.push_back(std::move(inst));
        }
    }

    [[nodiscard]] std::int64_t temple_god(const moods_detail::SiteView& s) const {
        const db::EventRow* e = facts_.event(s.origin_event);
        if (e == nullptr) {
            return 0;
        }
        const db::FactionRow* f = marks_detail::by_id(in_.factions, facts_.role_first(*e, "faction"));
        return f != nullptr ? f->god : 0;
    }

    // --- pass B ------------------------------------------------------------------------------

    [[nodiscard]] bool bridge_cell(std::size_t c) const {
        const std::uint8_t w = in_.water[c];
        return w == 2U || w == 3U || (w == 1U && std::int64_t{in_.river[c]} >= t_.bridge_river_class);
    }

    void bridge_instances() {
        for (const CreatureRoad& road : in_.roads) {  // ascending id
            if (!road.ended_year || road.kind == 4) {
                continue;
            }
            std::int64_t run = 0;
            std::size_t i = 0;
            const std::vector<std::int32_t>& chain = road.cells;
            while (i < chain.size()) {
                if (!bridge_cell(static_cast<std::size_t>(chain[i]))) {
                    ++i;
                    continue;
                }
                std::size_t j = i;
                bool open_water = false;
                while (j < chain.size() && bridge_cell(static_cast<std::size_t>(chain[j]))) {
                    const std::uint8_t w = in_.water[static_cast<std::size_t>(chain[j])];
                    open_water = open_water || w == 2U || w == 3U;
                    ++j;
                }
                const std::int64_t this_run = run++;
                const auto c = static_cast<std::size_t>(chain[i + (j - i) / 2]);
                i = j;
                if ((road.trace == 4 && open_water) || !usable(c)) {
                    // Reading E-6 (lead ruling L-7): on a ferry road a run that holds
                    // a cell of water 2 or 3 is the crossing and no bridge.
                    continue;
                }
                Instance inst;
                inst.pass = PASS_B;
                inst.a = road.id;
                inst.b = this_run;
                inst.role = ROLE_CROSSING;
                inst.fill = t_.fill_crossing;
                const AnchorFacts af{ANCHOR_CROSSING, 0, 0, road.ending_event, road.id, 0};
                for (std::size_t ki = 0; ki < rules_.size(); ++ki) {
                    std::optional<Raw> best;
                    for (const db::CreatureRuleTableRow* r : rules_[ki]) {
                        if (r->anchor != ANCHOR_CROSSING || !site_matches(*r, af, 0, false, 0) ||
                            !cell_matches(cells_, in_, *r, c)) {
                            continue;
                        }
                        if (!best || r->weight > best->weight || (r->weight == best->weight && r->seq < best->seq)) {
                            best = Raw{r->kind, r->seq, r->anchor, r->weight, c, road.ending_event, road.id};
                        }
                    }
                    if (best) {
                        inst.raws.push_back(*best);
                    }
                }
                instances_.push_back(std::move(inst));
            }
        }
    }

    // --- [r2] pass H: mood hearts (6.3a) ------------------------------------------------------

    void heart_instances() {
        std::vector<std::size_t> dungeon_cells;  // cells of sites with a dungeon row
        for (const db::DungeonTableRow& d : in_.dungeons) {
            const moods_detail::SiteView* s = moods_detail::site_view(sites_, d.site);
            if (s != nullptr && s->x >= 0 && s->y >= 0 && s->x < in_.n && s->y < in_.n) {
                dungeon_cells.push_back(cell_of(s->x, s->y));
            }
        }
        std::stable_sort(dungeon_cells.begin(), dungeon_cells.end());
        for (const db::LandMoodTableRow& h : in_.moods) {  // ascending id
            if (h.radius < 1 || !land_mood_holds(h, in_.end_year) || h.source == MOOD_SRC_RELIC_REST ||
                h.source == MOOD_SRC_RESTLESS || h.source == MOOD_SRC_FAE_TOWN || h.source == MOOD_SRC_FAIR_RELIC) {
                continue;
            }
            if (h.x < 0 || h.y < 0 || h.x >= in_.n || h.y >= in_.n) {
                continue;
            }
            const std::size_t c = cell_of(h.x, h.y);
            if (!usable(c) || in_.water[c] != 0U ||
                std::binary_search(dungeon_cells.begin(), dungeon_cells.end(), c)) {
                continue;
            }
            Instance inst;
            inst.pass = PASS_H;
            inst.a = h.id;
            inst.role = ROLE_HEART;
            inst.fill = h.mood == MOOD_CORRUPTED ? t_.fill_heart_corrupted
                                                 : (h.mood == MOOD_ENCHANTED ? t_.fill_heart_enchanted
                                                                             : t_.fill_heart_hallowed);
            const AnchorFacts af{ANCHOR_HEART, 0, 0, h.event, h.id, 0};
            for (std::size_t ki = 0; ki < rules_.size(); ++ki) {
                std::optional<Raw> best;
                for (const db::CreatureRuleTableRow* r : rules_[ki]) {
                    if (r->anchor != ANCHOR_HEART || (r->sources != 0 && ((r->sources >> h.source) & 1) == 0) ||
                        !site_matches(*r, af, 0, false, 0) || !cell_matches(cells_, in_, *r, c)) {
                        continue;
                    }
                    if (!best || r->weight > best->weight || (r->weight == best->weight && r->seq < best->seq)) {
                        best = Raw{r->kind, r->seq, r->anchor, r->weight, c, h.event, h.id};
                    }
                }
                if (best) {
                    inst.raws.push_back(*best);
                }
            }
            instances_.push_back(std::move(inst));
        }
    }

    // --- pass W ------------------------------------------------------------------------------

    void wild_instances() {
        const std::int64_t n = in_.n, pc = t_.patch_cells;
        const std::int64_t per_row = (n + pc - 1) / pc;
        for (std::int64_t py = 0; py < per_row; ++py) {
            for (std::int64_t px = 0; px < per_row; ++px) {
                const std::int64_t x0 = px * pc, y0 = py * pc;
                const std::int64_t x1 = std::min(n, x0 + pc), y1 = std::min(n, y0 + pc);
                Instance inst;
                inst.pass = PASS_W;
                inst.a = py * per_row + px;
                inst.role = ROLE_WILD;
                inst.fill = t_.fill_wild;
                for (std::size_t ki = 0; ki < rules_.size(); ++ki) {
                    const db::CreatureRuleTableRow* best = nullptr;
                    for (const db::CreatureRuleTableRow* r : rules_[ki]) {
                        if (r->anchor != ANCHOR_WILD) {
                            continue;
                        }
                        std::int64_t count = 0;
                        for (std::int64_t y = y0; y < y1 && count < r->min_cells; ++y) {
                            for (std::int64_t x = x0; x < x1 && count < r->min_cells; ++x) {
                                const std::size_t c = cell_of(x, y);
                                if (usable(c) && cell_matches(cells_, in_, *r, c)) {
                                    ++count;
                                }
                            }
                        }
                        if (count >= r->min_cells &&
                            (best == nullptr || r->weight > best->weight ||
                             (r->weight == best->weight && r->seq < best->seq))) {
                            best = r;
                        }
                    }
                    if (best != nullptr) {
                        inst.raws.push_back(Raw{best->kind, best->seq, ANCHOR_WILD, best->weight,
                                                representative(*best, x0, y0, x1, y1), 0, 0});
                    }
                }
                instances_.push_back(std::move(inst));
            }
        }
    }

    // 6.4: the cell of Q nearest the floor of its mean, ties by smaller index.
    [[nodiscard]] std::size_t representative(const db::CreatureRuleTableRow& r, std::int64_t x0, std::int64_t y0,
                                             std::int64_t x1, std::int64_t y1) const {
        std::int64_t count = 0, sx = 0, sy = 0;
        for (std::int64_t y = y0; y < y1; ++y) {
            for (std::int64_t x = x0; x < x1; ++x) {
                const std::size_t c = cell_of(x, y);
                if (usable(c) && cell_matches(cells_, in_, r, c)) {
                    ++count;
                    sx += x;
                    sy += y;
                }
            }
        }
        const std::int64_t mx = sx / count, my = sy / count;
        std::size_t best = 0;
        std::int64_t best_d = -1;
        for (std::int64_t y = y0; y < y1; ++y) {
            for (std::int64_t x = x0; x < x1; ++x) {
                const std::size_t c = cell_of(x, y);
                if (!usable(c) || !cell_matches(cells_, in_, r, c)) {
                    continue;
                }
                const std::int64_t d = (x - mx) * (x - mx) + (y - my) * (y - my);
                if (best_d < 0 || d < best_d || (d == best_d && c < best)) {
                    best_d = d;
                    best = c;
                }
            }
        }
        return best;
    }

    // --- 6.1 candidates, the passes and the floor --------------------------------------------

    struct Candidate {
        const Raw* raw = nullptr;
        std::int64_t weight = 0;
    };

    [[nodiscard]] bool kept(const Raw& r) const {
        const auto ki = static_cast<std::size_t>(r.kind - 1);
        const db::CreatureKindTableRow& k = in_.kinds[ki];
        if (kin_blocked(r)) {  // P6-09a 14: in every pass and the floor
            return false;
        }
        if (k.world_max > 0 && counts_[ki] >= checked_mul(k.world_max, scale_)) {
            return false;
        }
        if (k.temper == TEMPER_FRIENDLY && friendly_ >= t_.friendly_max) {  // [r2] 6.5a: unscaled
            return false;
        }
        if (k.temper == TEMPER_FRIENDLY && counts_[ki] > 0) {  // L-10: at most one place per friendly kind
            return false;
        }
        if (k.temper == TEMPER_FRIENDLY && in_friendly_region(r.cell)) {  // [r4] L-18 (a), (b): never one region
            return false;
        }
        const std::int64_t n = in_.n;
        const std::int64_t x = static_cast<std::int64_t>(r.cell) % n, y = static_cast<std::int64_t>(r.cell) / n;
        for (const std::size_t c : cells_of_[ki]) {
            const std::int64_t dx = static_cast<std::int64_t>(c) % n - x, dy = static_cast<std::int64_t>(c) / n - y;
            if (std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy) <= t_.kind_gap_cells) {
                return false;
            }
        }
        return true;
    }

    // [r4] L-18 (a): the region of cell c (the `region` a place there would
    // store) already holds a friendly place.
    [[nodiscard]] bool in_friendly_region(std::size_t c) const {
        const std::int64_t g = std::int64_t{in_.region_layer[c]};
        return std::find(friendly_regions_.begin(), friendly_regions_.end(), g) != friendly_regions_.end();
    }

    [[nodiscard]] std::int64_t effective(const Raw& r) const {
        const auto ki = static_cast<std::size_t>(r.kind - 1);
        return counts_[ki] == 0 ? checked_mul(r.weight, t_.new_kind_permille) / 1000 : r.weight;
    }

    // Passes S, B, H and W: no friendly kind is a candidate there (L-10); the
    // friendly pass and the floor place them.
    [[nodiscard]] std::vector<Candidate> candidates(const Instance& inst) const {
        std::vector<Candidate> out;
        for (const Raw& r : inst.raws) {
            if (kind(r.kind).temper != TEMPER_FRIENDLY && kept(r)) {
                out.push_back(Candidate{&r, effective(r)});
            }
        }
        return out;
    }

    // Lead ruling L-10: one keyed permutation of the friendly kinds per world
    // (stream 175, keys (5, kind, 0, 0), ascending draw, ties by kind id).
    // Walking it, each kind is placed at its best eligible anchor (criterion
    // 0's order: pass H, S, W, B, then larger effective weight, then instance
    // order), no fill draw, count group_min, until friendly_max are placed.
    void friendly_pass() {
        std::vector<std::pair<std::uint64_t, std::int64_t>> order;  // (draw, kind id)
        for (const db::CreatureKindTableRow& k : in_.kinds) {
            if (k.temper == TEMPER_FRIENDLY) {
                order.emplace_back(history::draw(stream_key(in_.seed, streams::derive_creatures_kind), 5U,
                                                 encode_i64(k.id), 0U, 0U),
                                   k.id);
            }
        }
        std::stable_sort(order.begin(), order.end());
        for (const auto& [d, id] : order) {
            static_cast<void>(d);
            if (friendly_ >= t_.friendly_max) {
                break;
            }
            Instance* best_inst = nullptr;
            const Raw* best_raw = nullptr;
            std::tuple<int, std::int64_t, std::size_t> best_key{};
            for (std::size_t i = 0; i < instances_.size(); ++i) {
                Instance& inst = instances_[i];
                if (inst.placed) {
                    continue;
                }
                for (const Raw& r : inst.raws) {
                    if (r.kind != id || taken_[r.cell] != 0U || !kept(r)) {
                        continue;
                    }
                    const std::tuple<int, std::int64_t, std::size_t> key{friendly_pass_rank(inst.pass), -effective(r), i};
                    if (best_raw == nullptr || key < best_key) {
                        best_key = key;
                        best_inst = &inst;
                        best_raw = &r;
                    }
                }
            }
            if (best_raw != nullptr) {
                place(*best_inst, *best_raw, kind(id).group_min, 0);
            }
        }
    }

    void pass(Instance& inst) {
        if (inst.placed) {  // L-10: an anchor the friendly pass took
            return;
        }
        const std::vector<Candidate> cands = candidates(inst);
        if (cands.empty()) {
            return;
        }
        const auto w0 = static_cast<std::uint64_t>(inst.pass);
        const std::uint64_t a = encode_i64(inst.a), b = encode_i64(inst.b);
        const std::uint64_t fill = history::draw(stream_key(in_.seed, streams::derive_creatures_fill), w0, a, b, 0);
        if (!(static_cast<std::int64_t>(fill % 1000U) < inst.fill)) {
            return;
        }
        std::vector<std::int64_t> weights;
        for (const Candidate& c : cands) {
            weights.push_back(c.weight);
        }
        const std::size_t pick =
            history::weighted(history::draw(stream_key(in_.seed, streams::derive_creatures_kind), w0, a, b, 0), weights);
        const Raw& r = *cands[pick].raw;
        const db::CreatureKindTableRow& k = kind(r.kind);
        const auto span = static_cast<std::uint64_t>(k.group_max - k.group_min + 1);
        const std::uint64_t nd = history::draw(stream_key(in_.seed, streams::derive_creatures_count), w0, a, b, 0);
        const std::int64_t count = k.group_min + static_cast<std::int64_t>(nd % span);
        if (taken_[r.cell] != 0U) {
            return;
        }
        place(inst, r, count, 0);
    }

    // 7.1: the mood row that explains a place.
    [[nodiscard]] std::int64_t mood_of(const db::CreatureRuleTableRow& rule, std::size_t c) const {
        const std::int32_t n = in_.n;
        const auto x = static_cast<std::int32_t>(static_cast<std::int64_t>(c) % n);
        const auto y = static_cast<std::int32_t>(static_cast<std::int64_t>(c) / n);
        for (const db::LandMoodTableRow& m : in_.moods) {  // ascending id
            if (!land_mood_holds(m, in_.end_year)) {
                continue;
            }
            if (rule.focus >= 1 && rule.focus <= 3) {
                if (m.source == MOOD_SRC_RING + rule.focus - 1 &&
                    land_mood_covers(m, x, y, in_.region_layer, in_.biome_layer, in_.woodland, n)) {
                    return m.id;
                }
            } else if (rule.mood >= 2 && rule.mood <= 4) {
                if (m.mood == rule.mood - 1 &&
                    land_mood_covers(m, x, y, in_.region_layer, in_.biome_layer, in_.woodland, n)) {
                    return m.id;
                }
            } else if (rule.mood == 5) {
                if (m.source == MOOD_SRC_BLIGHT && land_mood_core_covers(m, x, y)) {
                    return m.id;
                }
            }
        }
        return 0;
    }

    [[nodiscard]] const db::CreatureRuleTableRow& rule_of(const Raw& r) const {
        for (const db::CreatureRuleTableRow* p : rules_[static_cast<std::size_t>(r.kind - 1)]) {
            if (p->seq == r.seq) {
                return *p;
            }
        }
        fail("no rule k" + num(r.kind) + "." + num(r.seq));
    }

    void place(Instance& inst, const Raw& r, std::int64_t count, std::int64_t floor) {
        const db::CreatureRuleTableRow& rule = rule_of(r);
        db::CreaturePlaceTableRow p;
        p.id = static_cast<std::int64_t>(places_.size()) + 1;
        p.kind = r.kind;
        p.role = inst.role;
        p.anchor = r.anchor;
        p.rule = r.seq;
        p.site = inst.site;
        p.ref = r.ref;
        p.region = std::int64_t{in_.region_layer[r.cell]};
        p.x = static_cast<std::int64_t>(r.cell) % in_.n;
        p.y = static_cast<std::int64_t>(r.cell) / in_.n;
        p.count = count;
        p.mood = r.anchor == ANCHOR_HEART ? r.ref : mood_of(rule, r.cell);  // [r2] 7.1: a heart's own row
        if (r.anchor == ANCHOR_WILD) {
            const db::LandMoodTableRow* m = p.mood > 0 ? &in_.moods[static_cast<std::size_t>(p.mood - 1)] : nullptr;
            p.event = m != nullptr ? m->event : 0;
        } else {
            p.event = r.event;
        }
        p.floor = floor;
        places_.push_back(p);
        taken_[r.cell] = 1U;
        const auto ki = static_cast<std::size_t>(r.kind - 1);
        ++counts_[ki];
        if (kind(r.kind).temper == TEMPER_FRIENDLY) {
            ++friendly_;
            friendly_regions_.push_back(p.region);  // [r4] L-18
        }
        cells_of_[ki].push_back(r.cell);
        inst.placed = true;
    }

    // [r2] criterion 0's pass order among friendly candidates: H, S, W, B.
    [[nodiscard]] static int friendly_pass_rank(int pass) {
        switch (pass) {
            case PASS_H: return 0;
            case PASS_S: return 1;
            case PASS_W: return 2;
            default: return 3;
        }
    }

    struct Shortage {
        bool places = false, kinds = false, gentle = false, friendly = false;
        [[nodiscard]] bool any() const { return places || kinds || gentle || friendly; }
    };

    [[nodiscard]] Shortage shortage() const {
        std::int64_t kinds = 0, gentle = 0;
        for (const std::int64_t c : counts_) {
            kinds += c > 0 ? 1 : 0;
        }
        for (const db::CreaturePlaceTableRow& p : places_) {
            gentle += kind(p.kind).temper != TEMPER_HOSTILE ? 1 : 0;
        }
        return Shortage{static_cast<std::int64_t>(places_.size()) < t_.floor_places, kinds < t_.floor_kinds,
                        gentle < t_.floor_gentle, friendly_ < t_.friendly_min};
    }

    // 6.6: the floor (no draw). A candidate is taken only when it serves a
    // shortage (impl notes, reading E-13).
    CreatureFloor floor() {
        CreatureFloor f;
        using Key = std::tuple<int, int, int, int, std::int64_t, std::size_t, std::int64_t>;
        while (true) {
            const Shortage sh = shortage();
            if (!sh.any()) {
                break;
            }
            Instance* best_inst = nullptr;
            const Raw* best_raw = nullptr;
            Key best_key{};
            for (std::size_t i = 0; i < instances_.size(); ++i) {
                Instance& inst = instances_[i];
                if (inst.placed) {
                    continue;
                }
                for (const Raw& r : inst.raws) {
                    if (taken_[r.cell] != 0U || !kept(r)) {
                        continue;
                    }
                    const db::CreatureKindTableRow& k = kind(r.kind);
                    const bool is_new = counts_[static_cast<std::size_t>(r.kind - 1)] == 0;
                    const bool gentle = k.temper != TEMPER_HOSTILE;
                    const bool friendly = k.temper == TEMPER_FRIENDLY;
                    if (!sh.places && !(sh.kinds && is_new) && !(sh.gentle && gentle) && !(sh.friendly && friendly)) {
                        continue;
                    }
                    const bool f0 = sh.friendly && friendly;
                    const Key key{f0 ? 0 : 1, f0 ? friendly_pass_rank(inst.pass) : 0,
                                  !f0 && sh.kinds && is_new ? 0 : (f0 ? 0 : 1),
                                  !f0 && sh.gentle && gentle ? 0 : (f0 ? 0 : 1), -effective(r), i, r.kind};
                    if (best_raw == nullptr || key < best_key) {
                        best_key = key;
                        best_inst = &inst;
                        best_raw = &r;
                    }
                }
            }
            if (best_raw == nullptr) {
                break;
            }
            place(*best_inst, *best_raw, kind(best_raw->kind).group_min, 1);
            ++f.added;
        }
        std::int64_t kinds = 0, gentle = 0;
        for (const std::int64_t c : counts_) {
            kinds += c > 0 ? 1 : 0;
        }
        for (const db::CreaturePlaceTableRow& p : places_) {
            gentle += kind(p.kind).temper != TEMPER_HOSTILE ? 1 : 0;
        }
        f.short_places = std::max<std::int64_t>(0, t_.floor_places - static_cast<std::int64_t>(places_.size()));
        f.short_kinds = std::max<std::int64_t>(0, t_.floor_kinds - kinds);
        f.short_gentle = std::max<std::int64_t>(0, t_.floor_gentle - gentle);
        f.friendly_short = std::max<std::int64_t>(0, t_.friendly_min - friendly_);
        return f;
    }
};

}  // namespace

CreaturesOutput derive_creatures(const CreaturesInput& input, const CreaturesTuning& t, std::string_view kin) {
    if (input.history == nullptr) {
        fail("input precondition: no history");
    }
    const std::size_t cells = static_cast<std::size_t>(input.n) * static_cast<std::size_t>(input.n);
    if (input.region_layer.size() != cells || input.biome_layer.size() != cells || input.water.size() != cells ||
        input.river.size() != cells || input.lake.size() != cells || input.elevation.size() != cells ||
        input.timber.size() != cells || input.rock_cells.size() != cells || input.rock_district.size() != cells ||
        input.woodland.size() != 256U) {
        fail("input precondition: a layer is not " + num(input.n) + " x " + num(input.n) + " cells");
    }
    for (std::size_t i = 0; i < input.kinds.size(); ++i) {
        if (input.kinds[i].id != static_cast<std::int64_t>(i) + 1) {
            fail("input precondition: creature kinds are not 1 to n");
        }
    }
    std::string problem;
    const std::optional<std::vector<CreatureKin>> pairs =
        creature_kin_from(kin, input.kinds, input.history->monster_kinds, problem);
    if (!pairs) {
        fail("input precondition: " + problem);
    }
    Builder builder(input, t);
    builder.use_kin(*pairs);
    return builder.run();
}

CreatureEligibility creature_eligibility(const CreaturesInput& input, const CreaturesTuning& t) {
    if (input.history == nullptr) {
        fail("input precondition: no history");
    }
    return Builder(input, t).eligibility();
}

}  // namespace worldgen::derive

namespace worldgen::stages {

void run_creatures(StageContext& context) {
    for (const std::string_view s : MOODS_PREREQUISITES) {
        if (!context.stage_ran(s)) {
            throw FatalError("creatures: input precondition: stage " + std::string(s) + " did not run in this run");
        }
    }
    if (!context.stage_ran(MOODS_STAGE)) {
        throw FatalError("creatures: input precondition: stage moods did not run in this run");
    }
    using derive::moods_detail::layer_as;
    const derive::CreaturesTuning t = derive::creatures_tuning_from(context.content());
    const auto n = static_cast<std::int32_t>(context.map_size());
    const std::vector<std::uint16_t> region = layer_as<std::uint16_t>(context.layer("region"), "region", "creatures");
    const std::vector<std::uint8_t> biome = layer_as<std::uint8_t>(context.layer("biome"), "biome", "creatures");
    const std::vector<std::uint8_t> water = layer_as<std::uint8_t>(context.layer("water"), "water", "creatures");
    const std::vector<std::uint8_t> river = layer_as<std::uint8_t>(context.layer("river"), "river", "creatures");
    const std::vector<std::uint32_t> lake = layer_as<std::uint32_t>(context.layer("lake"), "lake", "creatures");
    const std::vector<std::int16_t> elevation =
        layer_as<std::int16_t>(context.layer("elevation"), "elevation", "creatures");
    const std::vector<std::uint8_t> timber = layer_as<std::uint8_t>(context.layer("timber"), "timber", "creatures");
    const std::vector<std::uint16_t> district =
        layer_as<std::uint16_t>(context.layer("rock_district"), "rock_district", "creatures");
    const std::vector<std::uint8_t> rock_cells =
        derive::rock_cells_mask(elevation, water, n, derive::rock_tuning_from(context.content()));
    const std::vector<std::uint8_t> woodland = derive::mood_woodland_table(context.biomes());
    std::vector<derive::CreatureRoad> roads;
    for (const db::RoadTableRow& r : context.roads()) {
        db::Result<std::vector<std::int32_t>> cells = derive::decode_points(r.points, n);
        if (!cells.ok()) {
            throw FatalError("creatures: road " + db::format_i64(r.id) + ": " + cells.error().message);
        }
        roads.push_back(derive::CreatureRoad{r.id, r.kind, r.trace, r.ending_event, r.ended_year, std::move(cells).value()});
    }
    derive::MarksInput h;
    h.n = n;
    h.end_year = context.history_params().span;
    h.regions = context.regions();
    h.events = context.events();
    h.event_participants = context.event_participants();
    h.event_values = context.event_values();
    h.event_causes = context.event_causes();
    h.settlements = context.settlements();
    h.census = context.settlement_census();
    h.sites = context.sites();
    h.monsters = context.monsters();
    h.monster_kinds = context.monster_kinds();
    h.artifacts = context.artifacts();
    h.artifact_holdings = context.artifact_holdings();
    h.gods = context.gods();
    const derive::CreatureData data = derive::creature_data_from(context.content(), context.biomes());
    derive::CreaturesInput in;
    in.seed = context.seed();
    in.n = n;
    in.end_year = h.end_year;
    in.region_layer = region;
    in.biome_layer = biome;
    in.water = water;
    in.river = river;
    in.lake = lake;
    in.elevation = elevation;
    in.timber = timber;
    in.rock_cells = rock_cells;
    in.rock_district = district;
    in.districts = context.rock_districts();
    in.regions = context.regions();
    in.biomes = context.biomes();
    in.woodland = woodland;
    in.history = &h;
    in.factions = context.factions();
    in.artifact_kinds = context.artifact_kinds();
    in.dungeons = context.dungeons();
    in.prizes = context.dungeon_prizes();
    in.derived_sites = context.derived_sites();
    in.plans = context.site_plans();
    in.roads = roads;
    in.moods = context.land_moods();
    in.kinds = data.kinds;
    in.rules = data.rules;
    const std::string kin = derive::creatures_kin_text(context.content());  // P6-09a 4.3, 14
    const derive::CreaturesOutput out = derive::derive_creatures(in, t, kin);
    for (const db::CreatureKindTableRow& k : data.kinds) {
        context.write_creature_kind(k);
    }
    for (const db::CreatureRuleTableRow& r : data.rules) {
        context.write_creature_rule(r);
    }
    for (const db::CreaturePlaceTableRow& p : out.places) {
        context.write_creature_place(p);
    }
    for (std::size_t k = 0; k < derive::CREATURES_FIELD_COUNT; ++k) {
        context.set_meta_integer(derive::creatures_meta_key(k), derive::creatures_field(t, k));
    }
    context.set_meta_integer(derive::CREATURES_META_FLOOR_ADDED, out.floor.added);
    context.set_meta_integer(derive::CREATURES_META_SHORT_PLACES, out.floor.short_places);
    context.set_meta_integer(derive::CREATURES_META_SHORT_KINDS, out.floor.short_kinds);
    context.set_meta_integer(derive::CREATURES_META_SHORT_GENTLE, out.floor.short_gentle);
    context.set_meta_integer(derive::CREATURES_META_FRIENDLY_SHORT, out.floor.friendly_short);
    context.set_meta_text(derive::CREATURES_META_KIN, kin);  // P6-09a 10
    context.set_meta_integer(derive::CREATURES_META_KIN_REMOVED, out.kin_removed);
}

}  // namespace worldgen::stages
