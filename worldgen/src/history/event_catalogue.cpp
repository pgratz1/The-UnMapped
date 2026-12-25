// The event catalogue, the template grammar and the renderer (spec P3-04
// section 8).

#include "worldgen/history/event_catalogue.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <cstddef>
#include <new>
#include <utility>

#include "worldgen/core/error.hpp"
#include "worldgen/core/roman.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/history/digest.hpp"  // P6-01 5: read_history_tables

namespace worldgen::history {

namespace {

[[noreturn]] void fail(const std::string& message) {
    throw FatalError(message);
}

std::string int_text(std::int64_t v) {
    return db::format_i64(v);
}

// P3-04 r12 20.3: a value as rendered in a sentence, with a comma between
// groups of three digits from |v| >= 1000 (after the sign).
std::string grouped_text(std::int64_t v) {
    const std::string digits = int_text(v);
    const std::size_t sign = !digits.empty() && digits.front() == '-' ? 1U : 0U;
    const std::size_t n = digits.size() - sign;
    if (n <= 3U) {
        return digits;
    }
    std::string out = digits.substr(0, sign);
    for (std::size_t i = 0; i < n; ++i) {
        if (i > 0U && (n - i) % 3U == 0U) {
            out += ',';
        }
        out += digits[sign + i];
    }
    return out;
}

// P3-04 r17 21.1: a value in a sentence; one to nine as lower-case
// words, every other value as grouped_text.
std::string sentence_value_text(std::int64_t v) {
    static constexpr std::string_view WORDS[] = {"one", "two", "three", "four", "five",
                                                 "six", "seven", "eight", "nine"};
    if (v >= 1 && v <= 9) {
        return std::string(WORDS[static_cast<std::size_t>(v - 1)]);
    }
    return grouped_text(v);
}

std::string size_text(std::size_t v) {
    return db::format_u64(static_cast<std::uint64_t>(v));
}

// [a-z][a-z0-9_]*
bool is_key(std::string_view s) noexcept {
    if (s.empty() || s.front() < 'a' || s.front() > 'z') {
        return false;
    }
    for (const char c : s) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    return true;
}

RoleDef role(std::int64_t seq, std::string_view name, EntityType type, std::int64_t min_count,
             std::int64_t max_count) {
    return RoleDef{seq, std::string(name), type, min_count, max_count};
}

// The kinds of P3-04 8.2, in id order. Later specs append here.
EventCatalogue build_compiled() {
    EventCatalogue c;
    c.kinds.push_back(KindDef{1, "awakening", false, 1, 0,
                              {role(1, "race", EntityType::race, 1, 1), role(2, "creator", EntityType::god, 1, 1)},
                              {}, 0, {}});
    c.kinds.push_back(KindDef{2, "civ_founded", true, 1, 0,
                              {role(1, "civilization", EntityType::civilization, 1, 1),
                               role(2, "race", EntityType::race, 1, 1)},
                              {}, 0, {}});
    c.kinds.push_back(KindDef{3, "settlement_founded", false, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "founder", EntityType::civilization, 1, 1)},
                              {"population"}, 0, {}});
    c.kinds.push_back(KindDef{4, "quiet_era", false, 1, 0, {role(1, "civilization", EntityType::civilization, 1, 1)},
                              {"years", "generations"}, 0, {}});
    c.kinds.push_back(KindDef{5, "flare_up", true, 0, 0, {}, {"years"}, 0, {}});
    // P3-05 section 11: kinds 6 to 19, every one with a region and a settlement
    // use of 1 and every role count 1-1.
    const auto settlement_and_civ = [] {
        return std::vector<RoleDef>{role(1, "settlement", EntityType::settlement, 1, 1),
                                    role(2, "civilization", EntityType::civilization, 1, 1)};
    };
    c.kinds.push_back(KindDef{6, "colony_founded", false, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "founder", EntityType::civilization, 1, 1),
                               role(3, "origin", EntityType::settlement, 1, 1)},
                              {"population"}, 0, {}});
    c.kinds.push_back(KindDef{7, "became_village", true, 1, 1, settlement_and_civ(), {"population"}, 0, {}});
    c.kinds.push_back(KindDef{8, "became_town", true, 1, 1, settlement_and_civ(), {"population"}, 0, {}});
    c.kinds.push_back(KindDef{9, "became_city", true, 1, 1, settlement_and_civ(), {"population"}, 0, {}});
    c.kinds.push_back(KindDef{10, "settlement_dwindled", false, 1, 1, settlement_and_civ(), {"population"}, 0, {}});
    c.kinds.push_back(KindDef{11, "famine", false, 1, 1, settlement_and_civ(), {"dead", "population"}, 0, {}});
    c.kinds.push_back(KindDef{12, "plague", false, 1, 1, settlement_and_civ(), {"dead", "population"}, 0, {}});
    c.kinds.push_back(KindDef{13, "plague_spread", true, 1, 1, settlement_and_civ(), {"dead", "population"}, 0, {}});
    c.kinds.push_back(KindDef{14, "succession_crisis", false, 1, 1,
                              {role(1, "civilization", EntityType::civilization, 1, 1)}, {}, 0, {}});
    c.kinds.push_back(KindDef{15, "civ_seceded", true, 1, 1,
                              {role(1, "civilization", EntityType::civilization, 1, 1),
                               role(2, "from", EntityType::civilization, 1, 1)},
                              {"settlements"}, 0, {}});
    c.kinds.push_back(KindDef{16, "settlement_abandoned", true, 1, 1, settlement_and_civ(), {"survivors"}, 0, {}});
    c.kinds.push_back(KindDef{17, "capital_moved", true, 1, 1,
                              {role(1, "civilization", EntityType::civilization, 1, 1),
                               role(2, "settlement", EntityType::settlement, 1, 1)},
                              {}, 0, {}});
    c.kinds.push_back(KindDef{18, "civ_ended", true, 1, 1,
                              {role(1, "civilization", EntityType::civilization, 1, 1)}, {}, 0, {}});
    c.kinds.push_back(KindDef{19, "ruin_faded", true, 1, 1, {role(1, "settlement", EntityType::settlement, 1, 1)},
                              {}, 0, {}});
    // P3-06 section 11: kinds 20 to 30, every one caused, every role count
    // 1-1 except parties 2-2.
    const auto two = [](std::string_view first, std::string_view second) {
        return std::vector<RoleDef>{role(1, first, EntityType::civilization, 1, 1),
                                    role(2, second, EntityType::civilization, 1, 1)};
    };
    c.kinds.push_back(KindDef{20, "claim", true, 1, 0, two("claimant", "holder"), {}, 0, {}});
    c.kinds.push_back(KindDef{21, "war_declared", true, 1, 0, two("attacker", "defender"), {}, 0, {}});
    // FA-05 2.1, 12 (generator 0.42.0): role `order` (faction, 0 to 12) and value `ordered` on the battle kinds.
    const auto battle_roles = [&two] {
        std::vector<RoleDef> r = two("winner", "loser");
        r.push_back(role(3, "order", EntityType::faction, 0, 12));
        return r;
    };
    // P6-02 11.1 (generator 0.44.0): values landing and gate on 22, 71 and 85.
    c.kinds.push_back(KindDef{22, "battle", true, 1, 0, battle_roles(),
                              {"winner_dead", "loser_dead", "ordered", "landing", "gate"}, 0, {}});
    c.kinds.push_back(KindDef{23, "battle_at_pass", true, 1, 0, battle_roles(),
                              {"winner_dead", "loser_dead", "pass", "ordered"}, 0, {}});
    c.kinds.push_back(KindDef{24, "siege", true, 1, 1, two("attacker", "defender"), {"fell"}, 0, {}});
    c.kinds.push_back(KindDef{25, "sacked", true, 1, 1, two("attacker", "defender"), {"dead", "survivors"}, 0, {}});
    c.kinds.push_back(
        KindDef{26, "settlement_captured", true, 1, 1, two("attacker", "defender"), {"dead", "fled"}, 0, {}});
    c.kinds.push_back(KindDef{27, "peace", true, 0, 0, two("winner", "loser"), {"years"}, 0, {}});
    c.kinds.push_back(KindDef{28, "truce", true, 0, 0, {role(1, "parties", EntityType::civilization, 2, 2)},
                              {"years"}, 0, {}});
    c.kinds.push_back(KindDef{29, "region_ceded", true, 1, 0, two("from", "to"), {}, 0, {}});
    c.kinds.push_back(KindDef{30, "civ_conquered", true, 1, 0, two("civilization", "conqueror"), {}, 0, {}});
    // P3-05 r6 section 11 (generator 0.17.0): kind 31, an abandonment whose
    // survivors reached another settlement.
    c.kinds.push_back(KindDef{31, "settlement_abandoned_to", true, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "civilization", EntityType::civilization, 1, 1),
                               role(3, "destination", EntityType::settlement, 1, 1)},
                              {"settled", "lost"}, 0, {}});
    // P3-06 r9 20.9 (P3-09, generator 0.18.0): kind 32, the survivors of a
    // fallen last refuge found a hidden settlement; kind 33, a loser with no
    // region to cede pays people.
    c.kinds.push_back(KindDef{32, "refugees_settled", true, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "founder", EntityType::civilization, 1, 1),
                               role(3, "origin", EntityType::settlement, 1, 1)},
                              {"population"}, 0, {}});
    c.kinds.push_back(KindDef{33, "tribute", true, 0, 0, two("payer", "payee"), {"people"}, 0, {}});
    // P3-06 r10 20.15, 20.17, 20.22 (P3-09 r3): a war won where the loser did
    // not sue for peace, a search that found no one, a last refuge that held.
    c.kinds.push_back(KindDef{34, "war_won", true, 0, 0, two("winner", "loser"), {"years"}, 0, {}});
    c.kinds.push_back(KindDef{35, "search_abandoned", true, 1, 0, two("searcher", "hidden"), {"years"}, 0, {}});
    c.kinds.push_back(KindDef{36, "refuge_held", true, 1, 1, two("attacker", "defender"), {"reason"}, 0, {}});
    // P3-04 r12 20.4 (P3-10, generator 0.19.0): kind 37, an outbreak with its
    // total toll (P3-05 22.1; replaces kind 12); kind 38, one quiet line for
    // the world per quiet phase row (20.1; replaces kind 4).
    c.kinds.push_back(
        KindDef{37, "plague_outbreak", false, 1, 1, settlement_and_civ(), {"dead", "population", "total", "reached"}, 0, {}});
    c.kinds.push_back(KindDef{38, "quiet_stretch", false, 0, 0, {role(1, "realm", EntityType::civilization, 1, 0)},
                              {"years", "realms"}, 0, {}});
    // P3-04 r17 21.2 (P3-11, generator 0.20.0): kind 39, a claim on the
    // settlements of a holder that does not hold the region (P3-06 23.2);
    // kind 40, the foothold cession of P3-06 22.5 item 3.2 (23.3).
    c.kinds.push_back(KindDef{39, "claim_settlements", true, 1, 0,
                              {role(1, "claimant", EntityType::civilization, 1, 1),
                               role(2, "holder", EntityType::civilization, 1, 1),
                               role(3, "settlement", EntityType::settlement, 1, 0)},
                              {}, 0, {}});
    c.kinds.push_back(KindDef{40, "settlements_ceded", true, 1, 0,
                              {role(1, "from", EntityType::civilization, 1, 1),
                               role(2, "to", EntityType::civilization, 1, 1),
                               role(3, "settlement", EntityType::settlement, 1, 0)},
                              {}, 0, {}});
    // P3-04 r19 22.2 (P5-01, generator 0.21.0): kind 41, a claim dropped at a
    // declaration with no allowed goal (P3-06 24.3); kind 42, the years a
    // fled refuge stays hidden, as a span (P3-06 24.4).
    c.kinds.push_back(KindDef{41, "claim_dropped", true, 1, 0, two("claimant", "holder"), {}, 0, {}});
    c.kinds.push_back(KindDef{42, "refuge_hidden", true, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "founder", EntityType::civilization, 1, 1)},
                              {}, 0, {}});
    // P3-04 r21 23.2 (P5-12, generator 0.22.0): kind 43, a region renamed by
    // history, caused by its defining event.
    c.kinds.push_back(KindDef{43, "region_renamed", true, 1, 2, {role(1, "namer", EntityType::civilization, 0, 1)},
                              {"rule"}, 0, {}});  // FA-01 9.1: rule
    // P5-02 10.1 (generator 0.23.0): kinds 44 to 55, beasts, monsters and
    // sites.
    const auto monster_role = [] { return role(1, "monster", EntityType::monster, 1, 1); };
    // P6-09a 8.1 (generator 0.61.0): value floor on 44, curse on 48, maimed on 51.
    c.kinds.push_back(KindDef{44, "monster_appeared", false, 1, 0,
                              {monster_role(), role(2, "lair", EntityType::site, 1, 1)}, {"floor"}, 0, {}});
    c.kinds.push_back(KindDef{45, "undead_rose", true, 1, 2,
                              {monster_role(), role(2, "lair", EntityType::site, 1, 1)}, {}, 0, {}});
    c.kinds.push_back(KindDef{46, "monster_woke", true, 1, 0, {monster_role()}, {}, 0, {}});
    c.kinds.push_back(KindDef{47, "monster_slept", true, 1, 0,
                              {monster_role(), role(2, "lair", EntityType::site, 1, 1)}, {}, 0, {}});
    c.kinds.push_back(KindDef{48, "monster_raid", true, 1, 1,
                              {monster_role(), role(2, "civilization", EntityType::civilization, 1, 1)},
                              {"dead", "plunder", "curse"}, 0, {}});
    c.kinds.push_back(KindDef{49, "settlement_overrun", true, 1, 1,
                              {monster_role(), role(2, "civilization", EntityType::civilization, 1, 1),
                               role(3, "lair", EntityType::site, 1, 1)},
                              {"survivors"}, 0, {}});
    c.kinds.push_back(KindDef{50, "monster_slain", true, 1, 0,
                              {monster_role(), role(2, "slayer", EntityType::civilization, 1, 1)}, {"hunters"}, 0, {}});
    c.kinds.push_back(KindDef{51, "monster_driven_off", true, 1, 0,
                              {monster_role(), role(2, "civilization", EntityType::civilization, 1, 1)}, {"maimed", "moved"}, 0,
                              {}});
    c.kinds.push_back(KindDef{52, "monster_died", true, 1, 0, {monster_role()}, {}, 0, {}});
    c.kinds.push_back(KindDef{53, "beasts_bold", false, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "civilization", EntityType::civilization, 1, 1)},
                              {"beast", "dead"}, 0, {}});
    c.kinds.push_back(KindDef{54, "outpost_built", true, 1, 0,
                              {role(1, "civilization", EntityType::civilization, 1, 1),
                               role(2, "enemy", EntityType::civilization, 1, 1), role(3, "site", EntityType::site, 1, 1)},
                              {}, 0, {}});
    c.kinds.push_back(KindDef{55, "outpost_abandoned", false, 1, 0,
                              {role(1, "civilization", EntityType::civilization, 1, 1),
                               role(2, "site", EntityType::site, 1, 1)},
                              {"reason"}, 0, {}});
    // P5-03 11.3 (generator 0.24.0): kind 56, a small place left for fear of
    // a monster; 8.1: kinds 57 to 62, race relations, mixed settlements and
    // migrations. P5-03a 10.4 (generator 0.25.0): the values sealed (57),
    // standing and majority (60), standing and years (62) appended.
    c.kinds.push_back(KindDef{56, "settlement_fled", true, 1, 1,
                              {monster_role(), role(2, "civilization", EntityType::civilization, 1, 1)}, {}, 0, {}});
    const auto two_races = [] {
        return std::vector<RoleDef>{role(1, "race_a", EntityType::race, 1, 1), role(2, "race_b", EntityType::race, 1, 1)};
    };
    c.kinds.push_back(KindDef{57, "peoples_met", true, 1, 0, two_races(), {"disposition", "band", "sealed"}, 0, {}});
    c.kinds.push_back(KindDef{58, "disposition_turned", true, 0, 0, two_races(), {"disposition", "band", "change"}, 0, {}});
    c.kinds.push_back(KindDef{59, "refugees_arrived", true, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "civilization", EntityType::civilization, 1, 1),
                               role(3, "origin", EntityType::settlement, 1, 1), role(4, "race", EntityType::race, 1, 1)},
                              {"people", "standing"}, 0, {}});
    c.kinds.push_back(KindDef{60, "settlement_mixed", true, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "civilization", EntityType::civilization, 1, 1),
                               role(3, "race", EntityType::race, 1, 1), role(4, "ruling", EntityType::race, 1, 1)},
                              {"share", "standing", "majority"}, 0, {}});
    c.kinds.push_back(KindDef{61, "standing_changed", true, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "civilization", EntityType::civilization, 1, 1),
                               role(3, "race", EntityType::race, 1, 1)},
                              {"standing", "share"}, 0, {}});
    c.kinds.push_back(KindDef{62, "people_expelled", true, 1, 1,
                              {role(1, "settlement", EntityType::settlement, 1, 1),
                               role(2, "civilization", EntityType::civilization, 1, 1),
                               role(3, "race", EntityType::race, 1, 1)},
                              {"people", "standing", "years", "turned"}, 0, {}});  // P5-11b 6.1: turned
    // P5-04 8.1 (generator 0.26.0): kinds 63 to 78, alliances, trade, the
    // spoils of allied wars, mines and arms.
    const auto civ = [](std::int64_t seq, std::string_view name, std::int64_t lo = 1, std::int64_t hi = 1) {
        return role(seq, name, EntityType::civilization, lo, hi);
    };
    const auto pair_of = [&civ](std::string_view a, std::string_view b) {
        return std::vector<RoleDef>{civ(1, a), civ(2, b)};
    };
    const auto pair_foe = [&civ] {
        return std::vector<RoleDef>{civ(1, "ally_a"), civ(2, "ally_b"), civ(3, "foe", 0, 1)};
    };
    const auto call = [&civ] { return std::vector<RoleDef>{civ(1, "ally"), civ(2, "partner"), civ(3, "enemy")}; };
    const auto spoils = [&civ] { return std::vector<RoleDef>{civ(1, "principal"), civ(2, "ally"), civ(3, "enemy")}; };
    c.kinds.push_back(KindDef{63, "alliance_formed", true, 0, 0, pair_foe(), {"basis", "term", "band"}, 0, {}});
    c.kinds.push_back(KindDef{64, "alliance_renewed", true, 0, 0, pair_foe(), {"basis"}, 0, {}});
    c.kinds.push_back(KindDef{65, "alliance_lapsed", true, 0, 0, pair_of("ally_a", "ally_b"), {"reason"}, 0, {}});
    c.kinds.push_back(KindDef{66, "alliance_broken", true, 0, 0, pair_of("ally_a", "ally_b"), {"reason"}, 0, {}});
    c.kinds.push_back(KindDef{67, "alliance_betrayed", true, 0, 0, pair_of("betrayer", "betrayed"), {"motive", "years"}, 0, {}});
    c.kinds.push_back(KindDef{68, "ally_joined_war", true, 0, 0, call(), {"side"}, 0, {}});
    c.kinds.push_back(KindDef{69, "ally_refused", true, 0, 0, call(), {"motive", "count"}, 0, {}});
    c.kinds.push_back(KindDef{70, "ally_withdrew", true, 0, 0, call(), {}, 0, {}});
    c.kinds.push_back(KindDef{71, "allied_battle", true, 1, 0,
                              {civ(1, "winner"), civ(2, "loser"), civ(3, "winner_ally", 0, 16),
                               civ(4, "loser_ally", 0, 16), role(5, "order", EntityType::faction, 0, 12)},
                              {"winner_dead", "loser_dead", "pass", "ordered", "landing", "gate"}, 0,
                              {}});  // FA-05 2.1; P6-02 11.1
    c.kinds.push_back(KindDef{72, "trade_opened", true, 0, 0, pair_of("partner_a", "partner_b"), {}, 0, {}});
    c.kinds.push_back(KindDef{73, "trade_broken", true, 0, 0, pair_of("partner_a", "partner_b"), {"reason"}, 0, {}});
    c.kinds.push_back(KindDef{74, "spoils_shared", true, 1, 0, spoils(), {"share"}, 0, {}});
    c.kinds.push_back(KindDef{75, "spoils_withheld", true, 1, 0, spoils(), {"share", "grievance"}, 0, {}});
    c.kinds.push_back(KindDef{76, "alliance_spurned", true, 1, 0, pair_of("ally", "principal"), {"reason", "years"}, 0, {}});
    c.kinds.push_back(KindDef{77, "mine_opened", true, 1, 1,
                              {civ(1, "civilization"), role(2, "site", EntityType::site, 1, 1)}, {}, 0, {}});
    c.kinds.push_back(KindDef{78, "arms_sold", true, 0, 0,
                              {civ(1, "seller"), civ(2, "buyer"), role(3, "site", EntityType::site, 1, 1)}, {}, 0, {}});
    // P5-06 8.1 (generator 0.27.0): kinds 79 to 92, the figures.
    const auto fig = [](std::int64_t seq, std::string_view name, std::int64_t lo = 1, std::int64_t hi = 1) {
        return role(seq, name, EntityType::figure, lo, hi);
    };
    const auto fig_civ = [&fig, &civ] { return std::vector<RoleDef>{fig(1, "figure"), civ(2, "civilization")}; };
    const auto fig_civ_site = [&fig, &civ] {
        return std::vector<RoleDef>{fig(1, "figure"), civ(2, "civilization"), role(3, "site", EntityType::site, 1, 1)};
    };
    c.kinds.push_back(KindDef{79, "came_to_rule", true, 1, 0, fig_civ(), {}, 0, {}});
    c.kinds.push_back(KindDef{80, "figure_died", true, 1, 2, fig_civ(), {"how", "age"}, 0, {}});
    c.kinds.push_back(KindDef{81, "succession_disputed", true, 1, 2,
                              {civ(1, "civilization"), fig(2, "ruler"), fig(3, "claimant"), civ(4, "new_realm", 0, 1)},
                              {"outcome"}, 0, {}});
    c.kinds.push_back(KindDef{82, "exiled", true, 1, 0, {fig(1, "figure"), civ(2, "civilization"), civ(3, "host", 0, 1)},
                              {"hosted", "driven"}, 0, {}});  // P5-11b 6.1: driven
    c.kinds.push_back(KindDef{83, "reigned_at_end", false, 1, 0, fig_civ(), {}, 0, {}});
    c.kinds.push_back(KindDef{84, "general_appointed", true, 1, 0,
                              {fig(1, "figure"), civ(2, "civilization"), civ(3, "enemy")}, {"again"}, 0, {}});
    c.kinds.push_back(KindDef{85, "battle_led", true, 1, 0,
                              {civ(1, "winner"), civ(2, "loser"), civ(3, "winner_ally", 0, 16),
                               civ(4, "loser_ally", 0, 16), fig(5, "winner_general", 0, 1),
                               fig(6, "loser_general", 0, 1), role(7, "order", EntityType::faction, 0, 12)},
                              {"winner_dead", "loser_dead", "pass", "ordered", "landing", "gate"}, 0,
                              {}});  // FA-05 2.1; P6-02 11.1
    c.kinds.push_back(KindDef{86, "fell_in_battle", true, 1, 0,
                              {fig(1, "figure"), civ(2, "civilization"), civ(3, "enemy")}, {}, 0, {}});
    c.kinds.push_back(KindDef{87, "hero_rose", true, 1, 1,
                              {fig(1, "figure"), civ(2, "civilization"), role(3, "monster", EntityType::monster, 1, 1)},
                              {"quiet"}, 0, {}});  // P5-04a 21.5 item 3
    c.kinds.push_back(KindDef{88, "monster_slain_by_hero", true, 1, 0,
                              {role(1, "monster", EntityType::monster, 1, 1), civ(2, "slayer"), fig(3, "hero")},
                              {"hunters"}, 0, {}});
    c.kinds.push_back(KindDef{89, "hero_slain", true, 1, 0,
                              {fig(1, "figure"), civ(2, "civilization"), role(3, "monster", EntityType::monster, 1, 1)},
                              {}, 0, {}});
    c.kinds.push_back(KindDef{90, "tower_founded", true, 1, 2, fig_civ_site(), {"library"}, 0, {}});
    c.kinds.push_back(KindDef{91, "book_written", true, 1, 0, fig_civ_site(), {}, 0, {}});
    c.kinds.push_back(KindDef{92, "blight", true, 1, 0, fig_civ_site(), {"dead", "strength"}, 0, {}});  // FA-01 9.2
    // P5-07 8.1 (generator 0.29.0): kinds 93 to 96, the mountain depths.
    const auto site_role = [](std::int64_t seq, std::string_view name, std::int64_t lo = 1, std::int64_t hi = 1) {
        return role(seq, name, EntityType::site, lo, hi);
    };
    const auto mon = [](std::int64_t seq) { return role(seq, "monster", EntityType::monster, 1, 1); };
    c.kinds.push_back(KindDef{93, "delving_deepened", true, 1, 1, {civ(1, "civilization"), site_role(2, "site")},
                              {"depth", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{94, "deep_woken", true, 1, 1,
                              {mon(1), civ(2, "civilization"), site_role(3, "site", 0, 1), site_role(4, "lair")},
                              {"depth", "telling"}, 0, {}});  // r2: no site at a warren
    c.kinds.push_back(KindDef{95, "deep_sealed", true, 1, 1,
                              {civ(1, "civilization"), mon(2), site_role(3, "site"), site_role(4, "lair")},
                              {"telling"}, 0, {}});
    c.kinds.push_back(KindDef{96, "hold_lost", true, 1, 1,
                              {mon(1), civ(2, "civilization"), site_role(3, "lair"), site_role(4, "site", 0, 1)},
                              {"dead", "survivors", "telling"}, 0, {}});
    // P5-07 r2 8.1: the allies' aid (6.11) and the goblin deep warrens (6.10).
    c.kinds.push_back(KindDef{97, "ally_aided_hold", true, 1, 1,
                              {civ(1, "ally"), civ(2, "partner"), mon(3),
                               role(4, "origin", EntityType::settlement, 1, 1)},
                              {"telling"}, 0, {}});
    c.kinds.push_back(KindDef{98, "warren_delved", true, 1, 1, {civ(1, "civilization")}, {"depth", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{99, "warren_sealed", true, 1, 1, {civ(1, "civilization"), mon(2), site_role(3, "lair")},
                              {"telling"}, 0, {}});
    // P5-08 8.1 (generator 0.30.0): kinds 100 to 110, the pantheon and cults.
    const auto god = [](std::int64_t seq, std::string_view name) { return role(seq, name, EntityType::god, 1, 1); };
    const auto faction = [](std::int64_t seq) { return role(seq, "faction", EntityType::faction, 1, 1); };
    c.kinds.push_back(KindDef{100, "divine_bless", false, 1, 0, {god(1, "actor"), civ(2, "civilization")},
                              {"effect", "years", "telling", "divine_script"}, 0, {}});
    c.kinds.push_back(KindDef{101, "divine_curse", false, 1, 0, {god(1, "actor"), civ(2, "civilization")},
                              {"effect", "dead", "years", "telling", "divine_script"}, 0, {}});
    c.kinds.push_back(KindDef{102, "divine_champion", false, 1, 0,
                              {god(1, "actor"), fig(2, "figure"), civ(3, "civilization")}, {"telling", "divine_script"},
                              0, {}});
    c.kinds.push_back(KindDef{103, "divine_monster", false, 1, 0,
                              {god(1, "actor"), mon(2), civ(3, "civilization"), site_role(4, "lair")},
                              {"telling", "divine_script"}, 0, {}});
    c.kinds.push_back(KindDef{104, "divine_mark", false, 1, 2,
                              {god(1, "actor"), civ(2, "civilization"), site_role(3, "site")},
                              {"profane", "telling", "divine_script"}, 0, {}});
    c.kinds.push_back(KindDef{105, "cult_founded", true, 1, 1,
                              {faction(1), god(2, "god"), civ(3, "civilization"), fig(4, "founder"),
                               site_role(5, "site")},
                              {"telling"}, 0, {}});
    c.kinds.push_back(KindDef{106, "cult_spread", true, 1, 0,
                              {faction(1), god(2, "god"), civ(3, "civilization"), civ(4, "from")}, {}, 0, {}});
    c.kinds.push_back(KindDef{107, "cult_adopted", true, 1, 1,
                              {faction(1), god(2, "god"), civ(3, "civilization"), site_role(4, "site", 0, 1)}, {}, 0,
                              {}});
    c.kinds.push_back(KindDef{108, "cult_suppressed", true, 1, 0,
                              {faction(1), god(2, "god"), civ(3, "civilization"), site_role(4, "sanctum", 0, 1)},
                              {"hidden"}, 0, {}});
    c.kinds.push_back(KindDef{109, "tower_taken_up", true, 1, 2,
                              {fig(1, "figure"), civ(2, "civilization"), site_role(3, "site")}, {}, 0, {}});
    c.kinds.push_back(KindDef{110, "tower_abandoned", true, 1, 2,
                              {site_role(1, "site"), civ(2, "civilization"), fig(3, "figure")}, {}, 0, {}});
    // P5-11 8.1 (generator 0.31.0): kinds 111 to 116, the artifacts.
    const auto art = [] { return role(1, "artifact", EntityType::artifact, 1, 1); };
    const auto mon_opt = [](std::int64_t seq) { return role(seq, "monster", EntityType::monster, 0, 1); };
    c.kinds.push_back(KindDef{111, "artifact_made", true, 1, 2,
                              {art(), civ(2, "civilization"), fig(3, "maker", 0, 1),
                               role(4, "god", EntityType::god, 0, 1), civ(5, "maker_realm", 0, 1),
                               site_role(6, "site", 0, 1)},
                              {"maker_kind", "deep", "gift"}, 0, {}});  // P5-11a 6.3: gift
    c.kinds.push_back(KindDef{112, "artifact_taken", true, 1, 2,
                              {art(), civ(2, "taker"), civ(3, "from"), fig(4, "figure", 0, 1)}, {"how"}, 0, {}});
    c.kinds.push_back(KindDef{113, "artifact_lost", true, 1, 2,
                              {art(), civ(2, "civilization"), fig(3, "figure", 0, 1)}, {}, 0, {}});
    c.kinds.push_back(KindDef{114, "artifact_hoarded", true, 1, 2,
                              {art(), mon(2), civ(3, "civilization"), fig(4, "figure", 0, 1)}, {"how"}, 0, {}});
    c.kinds.push_back(KindDef{115, "artifact_recovered", true, 1, 0,
                              {art(), civ(2, "civilization"), fig(3, "figure", 0, 1), mon_opt(4),
                               civ(5, "from", 0, 1)},
                              {"how"}, 0, {}});
    c.kinds.push_back(KindDef{116, "artifact_buried", true, 1, 2,
                              {art(), fig(2, "figure"), civ(3, "civilization")}, {}, 0, {}});
    // P5-11 r2 8.4: kind 117, a ruler turned by an evil artifact its realm keeps.
    c.kinds.push_back(KindDef{117, "artifact_corrupted", true, 1, 2,
                              {art(), civ(2, "civilization"), role(3, "god", EntityType::god, 1, 1)},
                              {"temper", "deed"}, 0, {}});  // P5-11b 6.1: deed
    // P5-11 r3 8.5: kind 118, a general or hero turned by the evil artifact it bears.
    c.kinds.push_back(KindDef{118, "bearer_corrupted", true, 1, 0,
                              {art(), fig(2, "figure"), civ(3, "civilization"), role(4, "god", EntityType::god, 1, 1)},
                              {"role"}, 0, {}});
    // P5-11a 10.1 (generator 0.32.0): kind 119, an evil artifact cast out by
    // the ruler, general or hero it tempted.
    c.kinds.push_back(KindDef{119, "artifact_cast_out", true, 1, 0,
                              {art(), civ(2, "civilization"), role(3, "god", EntityType::god, 1, 1), fig(4, "figure")},
                              {"role"}, 0, {}});
    // P5-11b 6.1 (generator 0.33.0): kind 120, a corrupted ruler's cruelty
    // inside its realm (deed 7).
    c.kinds.push_back(KindDef{120, "tyranny", true, 1, 2,
                              {civ(1, "civilization"), fig(2, "ruler", 0, 1), role(3, "artifact", EntityType::artifact, 1, 1)},
                              {"act"}, 0, {}});
    // FA-01 14.1 (generator 0.34.0): kinds 121 to 128, vassalage.
    c.kinds.push_back(KindDef{121, "vassal_submitted", true, 1, 0, pair_of("vassal", "overlord"), {"how", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{122, "vassal_tribute", true, 0, 0, pair_of("payer", "payee"),
                              {"people", "periods", "forfeit", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{123, "vassal_joined_war", true, 0, 0, {civ(1, "vassal"), civ(2, "overlord"), civ(3, "enemy")},
                              {"side", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{124, "vassal_refused", true, 0, 0, {civ(1, "vassal"), civ(2, "overlord"), civ(3, "enemy")},
                              {"motive", "counted"}, 0, {}});
    c.kinds.push_back(KindDef{125, "vassal_rebelled", true, 1, 0, pair_of("rebel", "overlord"), {"motive", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{126, "vassal_freed", true, 0, 0, pair_of("vassal", "overlord"), {"how", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{127, "vassal_absorbed", true, 1, 2, pair_of("vassal", "overlord"), {"years", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{128, "overlord_defended", true, 0, 0,
                              {civ(1, "overlord"), civ(2, "vassal"), civ(3, "enemy")}, {"telling"}, 0, {}});
    // FA-02 11.1 (generator 0.36.0): kinds 129 to 131, the faiths.
    const auto town = [](std::int64_t seq) { return role(seq, "settlement", EntityType::settlement, 1, 1); };
    c.kinds.push_back(KindDef{129, "cult_hidden", true, 1, 1, {faction(1), god(2, "god"), civ(3, "civilization"), town(4)},
                              {"telling"}, 0, {}});
    c.kinds.push_back(KindDef{130, "faith_changed", true, 1, 1,
                              {civ(1, "civilization"), role(2, "faction", EntityType::faction, 1, 1), god(3, "god"),
                               role(4, "former", EntityType::faction, 1, 1), god(5, "former_god"),
                               site_role(6, "site", 0, 1)},
                              {"overlord", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{131, "cult_uncovered", true, 1, 1,
                              {faction(1), god(2, "god"), civ(3, "civilization"), town(4), site_role(5, "site", 0, 1)},
                              {"telling", "refuge"}, 0, {}});  // r2: the refuge
    // FA-03 11.1 (generator 0.37.0): kinds 132 to 135, the guilds.
    const auto guild = [](std::int64_t seq) { return role(seq, "guild", EntityType::faction, 1, 1); };
    c.kinds.push_back(KindDef{132, "guild_founded", true, 1, 1,
                              {guild(1), fig(2, "founder"), civ(3, "civilization"), town(4), site_role(5, "site")},
                              {"fit", "renegade", "guild_kind", "telling", "occasion", "band", "opener"}, 0,
                              {}});  // FA-03a 3.3; FA-05 5.3: opener
    c.kinds.push_back(KindDef{133, "chapter_opened", true, 1, 1,
                              {guild(1), civ(2, "civilization"), town(3), civ(4, "from", 0, 1)},
                              {"how", "link", "telling"}, 0, {}});
    // FA-03a 1.3, 3.3 (generator 0.38.0): role 3 settlement, one per closed chapter.
    c.kinds.push_back(KindDef{134, "guild_driven_out", true, 0, 0,
                              {civ(1, "civilization"), guild(2), role(3, "settlement", EntityType::settlement, 1, 0)},
                              {"motive", "chapters", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{135, "guild_house_moved", true, 1, 1,
                              {guild(1), civ(2, "civilization"), town(3), site_role(4, "site"), site_role(5, "former"),
                               role(6, "from_settlement", EntityType::settlement, 1, 1)},
                              {"how", "opened", "telling"}, 0, {}});
    // FA-04 12.1 (generator 0.39.0): kinds 136 to 141, the knightly orders.
    const auto order = [](std::int64_t seq) { return role(seq, "order", EntityType::faction, 1, 1); };
    c.kinds.push_back(KindDef{136, "order_founded", true, 1, 2,
                              {order(1), fig(2, "founder"), civ(3, "civilization"), site_role(4, "site"),
                               role(5, "god", EntityType::god, 0, 1), site_role(6, "guarded", 0, 1),
                               role(7, "artifact", EntityType::artifact, 0, 1), civ(8, "foe", 0, 1),
                               role(9, "monster", EntityType::monster, 0, 1)},  // FA-04 r2: the hunt's monster
                              {"charge", "fit", "record", "telling", "war"}, 0, {}});  // FA-04a 3.1: value 5 war
    c.kinds.push_back(KindDef{137, "order_fought", true, 1, 0,
                              {order(1), civ(2, "civilization"), civ(3, "enemy"), fig(4, "master", 0, 1)},
                              {"won", "at_seat", "telling", "decisive", "strength", "clause"}, 0,
                              {}});  // FA-04a 2; FA-05 5.1: clause
    c.kinds.push_back(KindDef{138, "order_seat_lost", true, 1, 2,
                              {order(1), civ(2, "civilization"), site_role(3, "former"), site_role(4, "site", 0, 1),
                               civ(5, "taker", 0, 1)},
                              {"how", "outcome", "telling", "ruin"}, 0, {}});  // FA-04a 3.3: value 4 ruin
    c.kinds.push_back(KindDef{139, "order_bereft", true, 1, 2,
                              {order(1), civ(2, "civilization"), site_role(3, "former"), civ(4, "host", 0, 1),
                               site_role(5, "site", 0, 1)},
                              {"outcome", "telling"}, 0, {}});
    // FA-04a 3.7: role 4 former (the master whose vacancy this fills), value 3 vacancy.
    c.kinds.push_back(KindDef{140, "order_master", true, 0, 0,
                              {order(1), fig(2, "figure"), civ(3, "civilization"), fig(4, "former")},
                              {"fit", "telling", "vacancy"}, 0, {}});
    c.kinds.push_back(KindDef{141, "order_chapter", true, 1, 1,
                              {order(1), civ(2, "civilization"), town(3), role(4, "god", EntityType::god, 1, 1)},
                              {"telling"}, 0, {}});
    // P6-02 11.1 (generator 0.44.0): kinds 142 to 148, roads, passes and the sea. Lead ruling L-R12: the
    // value `opener` (seq 8, 0 to 10) on 142, a catalogue row only (FA-03a R-g7).
    const auto reg = [](std::int64_t seq, std::int64_t lo, std::int64_t hi) {
        return role(seq, "region", EntityType::region, lo, hi);
    };
    const auto stl = [](std::int64_t seq, std::string_view name) {
        return role(seq, name, EntityType::settlement, 1, 1);
    };
    c.kinds.push_back(KindDef{142, "road_built", true, 1, 1,
                              {civ(1, "builder"), civ(2, "partner", 0, 1), stl(3, "from"), stl(4, "to"), reg(5, 2, 16)},
                              {"motive", "borders", "bridges", "passes", "cuts", "works", "telling", "opener"}, 0, {}});
    c.kinds.push_back(KindDef{143, "pass_improved", true, 1, 0, {civ(1, "builder"), reg(2, 2, 2)},
                              {"pass", "capped", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{144, "harbour_built", true, 1, 1,
                              {civ(1, "civilization"), town(2), site_role(3, "site")}, {"motive", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{145, "voyage", true, 1, 0,
                              {civ(1, "civilization"), site_role(2, "site"), town(3), civ(4, "met", 0, 4)},
                              {"landmass", "distance", "peopled", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{146, "landfall", true, 1, 1, {civ(1, "civilization"), town(2), site_role(3, "site")},
                              {"landmass", "peopled", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{147, "sea_route_opened", true, 1, 1,
                              {civ(1, "builder"), civ(2, "partner"), stl(3, "from"), stl(4, "to"),
                               site_role(5, "site", 2, 2)},
                              {"distance", "telling"}, 0, {}});
    c.kinds.push_back(KindDef{148, "road_abandoned", true, 1, 1,
                              {civ(1, "builder"), civ(2, "partner", 0, 1), stl(3, "from"), stl(4, "to")},
                              {"reason", "way", "years", "telling"}, 0, {}});
    // P6-09a 8.1 (generator 0.61.0): kind 149, a driven-off monster takes a new lair.
    c.kinds.push_back(KindDef{149, "monster_moved", true, 1, 0,
                              {role(1, "monster", EntityType::monster, 1, 1), site_role(2, "lair"),
                               site_role(3, "former")},
                              {}, 0, {}});
    return c;
}

// The compile-time rules of 8.2: ids 1, 2, ...; keys distinct and of the
// key grammar; within a kind, role and value keys distinct from each other
// and of the grammar, role seqs 1, 2, ..., counts sane, uses 0 to 2.
void check_compiled(const EventCatalogue& c) {
    for (std::size_t i = 0; i < c.kinds.size(); ++i) {
        const KindDef& k = c.kinds[i];
        if (k.id != static_cast<std::int64_t>(i) + 1 || !is_key(k.key)) {
            fail("compiled_event_catalogue: kind " + int_text(k.id) + " has a bad id or key");
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (c.kinds[j].key == k.key) {
                fail("compiled_event_catalogue: kind key '" + k.key + "' is used twice");
            }
        }
        if (k.region_use < 0 || k.region_use > 2 || k.settlement_use < 0 || k.settlement_use > 2) {
            fail("compiled_event_catalogue: kind '" + k.key + "' has a region or settlement use outside 0 to 2");
        }
        std::vector<std::string_view> names;
        for (std::size_t r = 0; r < k.roles.size(); ++r) {
            const RoleDef& d = k.roles[r];
            if (d.seq != static_cast<std::int64_t>(r) + 1 || !is_key(d.role) || d.min_count < 0 || d.max_count < 0 ||
                (d.max_count != 0 && d.max_count < d.min_count)) {
                fail("compiled_event_catalogue: kind '" + k.key + "' has a bad role '" + d.role + "'");
            }
            names.push_back(d.role);
        }
        for (const std::string& v : k.values) {
            if (!is_key(v)) {
                fail("compiled_event_catalogue: kind '" + k.key + "' has a bad value key '" + v + "'");
            }
            names.push_back(v);
        }
        std::vector<std::string_view> sorted = names;
        std::stable_sort(sorted.begin(), sorted.end());
        if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) {
            fail("compiled_event_catalogue: kind '" + k.key + "' repeats a role or value key");
        }
    }
}

// --- Template grammar (8.4) -----------------------------------------------------

enum class TokenType : std::uint8_t {
    literal,
    role,
    value,
    choice,
    year,
    end_year,
    region,
    settlement,
    causes,
    region_former,  // r21 23.1
    beast,          // P5-02 10.3: {@beast}
    beast_bold,     // P5-03 13: {@beast:bold}
    book,           // P5-06 7.9: {@book}
};

// kind: P5-02 10.3; raid: P5-03 9.5; its, aside, where: P5-03a 7.1.
// under: P5-06 7.9.
// died: P5-04a 10 item 5.
// titled: P5-08 8.2.
// bare: P5-11b 5.4.
enum class Form : std::uint8_t {
    name,
    plural,
    adjective,
    all,
    kind,
    raid,
    its,
    aside,
    where,
    with,
    against,
    under,
    died,
    titled,
    bare
};

struct Token {
    TokenType type = TokenType::literal;
    std::string text;           // literal text, or the role / value key
    Form form = Form::name;     // role
    std::string word_one;       // choice: the word for 1
    std::string word_other;     // choice: the word otherwise
    std::string word_zero;      // three-word choice (r10): the word for 0
    bool three = false;         // three-word choice: w0 | w1 | w2, '#' is the value
    // P5-03 8.2: the four-word choice w0 | w1 | w2 | w3 (w2 for 2, w3 for
    // every other value; word_other holds w3, word_two w2).
    bool four = false;
    std::string word_two;
    // P5-04a 8.5: with five to eight words, every word in order (word i for
    // value i, 0 <= i < n - 1, the last word otherwise); empty below five.
    std::vector<std::string> words_n;
    // r12 20.2, {@causes:key=cword,...|before|after}: (kind key, cword) in
    // template order; the two words in word_one (before) and word_other (after).
    std::vector<std::pair<std::string, std::string>> cause_words;
};

struct Parsed {
    std::vector<Token> tokens;
    std::optional<std::string> problem;
};

// The word of a choice of three or more words for value v (r10, P5-03 8.2,
// P5-04a 8.5).
const std::string& choice_word(const Token& t, std::int64_t v) {
    if (!t.words_n.empty()) {
        const auto n = static_cast<std::int64_t>(t.words_n.size());
        return v >= 0 && v < n - 1 ? t.words_n[static_cast<std::size_t>(v)] : t.words_n.back();
    }
    return v == 0 ? t.word_zero : v == 1 ? t.word_one : (t.four && v == 2) ? t.word_two : t.word_other;
}

bool is_word(std::string_view w) noexcept {
    return w.find_first_of("{}|?") == std::string_view::npos;
}

// r12 20.2: a cword is one or more bytes other than { } | ? , =.
bool is_cause_word(std::string_view w) noexcept {
    return !w.empty() && w.find_first_of("{}|?,=") == std::string_view::npos;
}

// r12 20.2: the body after "@causes:"; false when it does not match the grammar.
bool parse_causes(std::string_view rest, Token& out) {
    const std::size_t bar = rest.find('|');
    if (bar == std::string_view::npos) {
        return false;
    }
    const std::string_view entries = rest.substr(0, bar);
    const std::string_view words = rest.substr(bar + 1);
    const std::size_t bar2 = words.find('|');
    if (bar2 == std::string_view::npos) {
        return false;
    }
    const std::string_view before = words.substr(0, bar2);
    const std::string_view after = words.substr(bar2 + 1);
    if (after.find('|') != std::string_view::npos || !is_word(before) || !is_word(after)) {
        return false;
    }
    std::vector<std::pair<std::string, std::string>> list;
    std::size_t from = 0;
    while (true) {
        const std::size_t comma = entries.find(',', from);
        const std::string_view entry =
            entries.substr(from, comma == std::string_view::npos ? std::string_view::npos : comma - from);
        const std::size_t eq = entry.find('=');
        if (eq == std::string_view::npos) {
            return false;
        }
        const std::string_view key = entry.substr(0, eq);
        const std::string_view word = entry.substr(eq + 1);
        if (!is_key(key) || !is_cause_word(word)) {
            return false;
        }
        for (const auto& [k, w] : list) {
            if (k == key) {
                return false;  // the same key twice
            }
        }
        list.emplace_back(std::string(key), std::string(word));
        if (comma == std::string_view::npos) {
            break;
        }
        from = comma + 1;
    }
    out.type = TokenType::causes;
    out.cause_words = std::move(list);
    out.word_one = std::string(before);
    out.word_other = std::string(after);
    return true;
}

// Classifies a placeholder body at byte `at`; a problem or a token.
std::optional<std::string> classify(const KindDef& kind, std::string_view body, std::size_t at, Token& out) {
    const std::string where = " at byte " + size_text(at);
    const std::string unknown = "unknown placeholder '{" + std::string(body) + "}'" + where;
    constexpr std::string_view CAUSES = "@causes:";
    if (body.size() >= CAUSES.size() && body.compare(0, CAUSES.size(), CAUSES) == 0) {
        if (!parse_causes(body.substr(CAUSES.size()), out)) {
            return unknown;
        }
        return std::nullopt;
    }
    if (!body.empty() && body.front() == '@') {
        if (body == "@year") {
            out.type = TokenType::year;
        } else if (body == "@end_year") {
            out.type = TokenType::end_year;
        } else if (body == "@region") {
            if (kind.region_use != 1) {
                return "{@region} needs a kind with a region" + where;
            }
            out.type = TokenType::region;
        } else if (body == "@region_former") {  // r21 23.1
            if (kind.region_use != 1) {
                return "{@region_former} needs a kind with a region" + where;
            }
            out.type = TokenType::region_former;
        } else if (body == "@settlement") {
            if (kind.settlement_use != 1) {
                return "{@settlement} needs a kind with a settlement" + where;
            }
            out.type = TokenType::settlement;
        } else if (body == "@beast" || body == "@beast:bold") {  // P5-02 10.3; P5-03 13
            if (kind.value_seq("beast") == 0) {
                return "{" + std::string(body) + "} needs a kind with a value 'beast'" + where;
            }
            out.type = body == "@beast" ? TokenType::beast : TokenType::beast_bold;
        } else if (body == "@book") {  // P5-06 7.9
            if (kind.key != "book_written") {
                return "{@book} needs the kind book_written" + where;
            }
            out.type = TokenType::book;
        } else {
            return unknown;
        }
        return std::nullopt;
    }
    if (const std::size_t q = body.find('?'); q != std::string_view::npos) {
        const std::string_view name = body.substr(0, q);
        const std::string_view rest = body.substr(q + 1);
        // Two words w1|w2, (r10) three words w0|w1|w2, (P5-03 8.2) four
        // words w0|w1|w2|w3 or (P5-04a 8.5) five to eight; more bars are
        // unknown.
        std::vector<std::string_view> words;
        std::size_t from = 0;
        while (true) {
            const std::size_t bar = rest.find('|', from);
            words.push_back(rest.substr(from, bar == std::string_view::npos ? std::string_view::npos : bar - from));
            if (bar == std::string_view::npos) {
                break;
            }
            from = bar + 1;
        }
        // P5-04a 8.5; P5-08 12.3 (lead ruling): up to nine; FA-05 5.3: up to seventeen (the 132's opener).
        if (words.size() > 17U) {
            return "choice of " + size_text(words.size()) + " words" + where;
        }
        if (words.size() < 2U || kind.value_seq(name) == 0) {
            return unknown;
        }
        for (const std::string_view w : words) {
            if (!is_word(w)) {
                return unknown;
            }
        }
        out.type = TokenType::choice;
        out.text = std::string(name);
        if (words.size() >= 5U) {
            out.three = true;
            out.four = true;
            for (const std::string_view w : words) {
                out.words_n.emplace_back(w);
            }
            out.word_zero = std::string(words[0]);
            out.word_one = std::string(words[1]);
            out.word_two = std::string(words[2]);
            out.word_other = std::string(words.back());
        } else if (words.size() == 4U) {
            out.three = true;  // the three-word rules (w0, w1, '#') hold
            out.four = true;
            out.word_zero = std::string(words[0]);
            out.word_one = std::string(words[1]);
            out.word_two = std::string(words[2]);
            out.word_other = std::string(words[3]);
        } else if (words.size() == 3U) {
            out.three = true;
            out.word_zero = std::string(words[0]);
            out.word_one = std::string(words[1]);
            out.word_other = std::string(words[2]);
        } else {
            out.word_one = std::string(words[0]);
            out.word_other = std::string(words[1]);
        }
        return std::nullopt;
    }
    std::string_view name = body;
    std::optional<std::string_view> form;
    if (const std::size_t colon = body.find(':'); colon != std::string_view::npos) {
        name = body.substr(0, colon);
        form = body.substr(colon + 1);
    }
    const RoleDef* r = kind.find_role(name);
    if (r == nullptr) {
        if (!form && kind.value_seq(name) != 0) {
            out.type = TokenType::value;
            out.text = std::string(name);
            return std::nullopt;
        }
        return unknown;
    }
    out.type = TokenType::role;
    out.text = std::string(name);
    out.form = Form::name;
    if (form) {
        if (*form == "name") {
            out.form = Form::name;
        } else if (*form == "plural") {
            out.form = Form::plural;
        } else if (*form == "adjective") {
            out.form = Form::adjective;
        } else if (*form == "all") {
            out.form = Form::all;
        } else if (*form == "kind") {  // P5-02 10.3
            out.form = Form::kind;
        } else if (*form == "raid") {  // P5-03 9.5
            out.form = Form::raid;
        } else if (*form == "its") {  // P5-03a 7.1
            out.form = Form::its;
        } else if (*form == "aside") {
            out.form = Form::aside;
        } else if (*form == "where") {
            out.form = Form::where;
        } else if (*form == "died") {  // P5-04a 10 item 5
            out.form = Form::died;
        } else if (*form == "with") {  // P5-04 8.2
            out.form = Form::with;
        } else if (*form == "against") {
            out.form = Form::against;
        } else if (*form == "under") {  // P5-06 7.9
            out.form = Form::under;
        } else if (*form == "titled") {  // P5-08 8.2
            out.form = Form::titled;
        } else if (*form == "bare") {  // P5-11b 5.4
            out.form = Form::bare;
        } else {
            return unknown;
        }
    }
    if ((out.form == Form::plural || out.form == Form::adjective) && r->type != EntityType::race) {
        return "form '" + std::string(*form) + "' needs a race role" + where;
    }
    if (out.form == Form::kind && r->type != EntityType::monster && r->type != EntityType::artifact) {
        return "form 'kind' needs a monster or artifact role" + where;  // P5-11 7.6
    }
    if (out.form == Form::raid && r->type != EntityType::monster) {
        return "form 'raid' needs a monster role" + where;
    }
    if ((out.form == Form::its || out.form == Form::aside || out.form == Form::where || out.form == Form::died) &&
        r->type != EntityType::monster) {
        return "form '" + std::string(*form) + "' needs a monster role" + where;
    }
    if (out.form == Form::titled && r->type != EntityType::god) {
        return "form 'titled' needs a god role" + where;
    }
    if (out.form == Form::bare && r->type != EntityType::figure) {
        return "form 'bare' needs a figure role" + where;
    }
    if (out.form == Form::under && r->type != EntityType::figure && r->type != EntityType::civilization) {
        return "form 'under' needs a figure or civilization role" + where;
    }
    // P5-11 7.6: titled, like all, renders nothing for a role with no participant.
    if (r->min_count == 0 && out.form != Form::all && out.form != Form::with && out.form != Form::against &&
        out.form != Form::under && out.form != Form::titled) {
        return "role '" + r->role + "' may have no participant" + where;
    }
    return std::nullopt;
}

Parsed parse_template(const KindDef& kind, std::string_view t) {
    Parsed p;
    std::string literal;
    const auto flush = [&] {
        if (!literal.empty()) {
            Token token;
            token.text = std::move(literal);
            p.tokens.push_back(std::move(token));
            literal.clear();
        }
    };
    std::size_t i = 0;
    while (i < t.size()) {
        const auto b = static_cast<unsigned char>(t[i]);
        if (b >= 0x80U) {
            p.problem = "non-ASCII byte at byte " + size_text(i);
            return p;
        }
        if (t[i] == '}') {
            if (i + 1 < t.size() && t[i + 1] == '}') {
                literal += '}';
                i += 2;
                continue;
            }
            p.problem = "unmatched } at byte " + size_text(i);
            return p;
        }
        if (t[i] != '{') {
            literal += t[i];
            ++i;
            continue;
        }
        if (i + 1 < t.size() && t[i + 1] == '{') {
            literal += '{';
            i += 2;
            continue;
        }
        // A placeholder: its body runs to the next '}'; a '{' before it, or
        // no '}', leaves it unclosed.
        const std::size_t close = t.find_first_of("{}", i + 1);
        if (close == std::string_view::npos || t[close] == '{') {
            p.problem = "unclosed placeholder at byte " + size_text(i);
            return p;
        }
        const std::string_view body = t.substr(i + 1, close - i - 1);
        for (std::size_t k = 0; k < body.size(); ++k) {
            if (static_cast<unsigned char>(body[k]) >= 0x80U) {
                p.problem = "non-ASCII byte at byte " + size_text(i + 1 + k);
                return p;
            }
        }
        Token token;
        if (std::optional<std::string> why = classify(kind, body, i, token)) {
            p.problem = std::move(why);
            return p;
        }
        flush();
        p.tokens.push_back(std::move(token));
        i = close + 1;
    }
    flush();
    if (t.empty()) {
        p.problem = "the template is empty";
    }
    return p;
}

// --- history.report (4.2) ---------------------------------------------------------

const data::Definition* report_definition(const data::ContentSet& content) {
    return content.find(data::HISTORY_KIND, data::HISTORY_REPORT_ID);
}

}  // namespace

std::string_view entity_type_key(EntityType type) noexcept {
    switch (type) {
        case EntityType::race: return "race";
        case EntityType::god: return "god";
        case EntityType::civilization: return "civilization";
        case EntityType::settlement: return "settlement";
        case EntityType::region: return "region";
        case EntityType::figure: return "figure";
        case EntityType::faction: return "faction";
        case EntityType::monster: return "monster";
        case EntityType::site: return "site";
        case EntityType::artifact: return "artifact";
    }
    return "";
}

std::optional<EntityType> entity_type_from_code(std::int64_t code) noexcept {
    if (code < 1 || code > 10) {
        return std::nullopt;
    }
    return static_cast<EntityType>(code);
}

const RoleDef* KindDef::find_role(std::string_view name) const noexcept {
    for (const RoleDef& r : roles) {
        if (r.role == name) {
            return &r;
        }
    }
    return nullptr;
}

std::int64_t KindDef::value_seq(std::string_view key_name) const noexcept {
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (values[i] == key_name) {
            return static_cast<std::int64_t>(i) + 1;
        }
    }
    return 0;
}

bool catalogue_holds_value(const EventCatalogue& c, std::string_view kind, std::string_view value) noexcept {
    const KindDef* k = c.find(kind);
    return k != nullptr && k->value_seq(value) > 0;
}

bool value_untold_when_zero(std::string_view kind, std::string_view value) noexcept {
    return (kind == "monster_appeared" && value == "floor") || (kind == "monster_raid" && value == "curse") ||
           (kind == "monster_driven_off" && (value == "maimed" || value == "moved"));  // moved: critic round, L-A55
}

bool value_omitted_when_zero(std::string_view kind, std::string_view value) noexcept {
    // P6-09a 8.1: floor, curse and maimed are written only where they apply.
    if (value_untold_when_zero(kind, value)) {
        return true;
    }
    return (kind == "battle" || kind == "allied_battle" || kind == "battle_led") &&
           (value == "landing" || value == "gate");
}

bool catalogue_holds_role(const EventCatalogue& c, std::string_view kind, std::string_view role) noexcept {
    const KindDef* k = c.find(kind);
    return k != nullptr && k->find_role(role) != nullptr;
}

bool catalogue_from_042(const EventCatalogue& c) noexcept {
    return catalogue_holds_value(c, "battle", "ordered");
}

const KindDef* EventCatalogue::find(std::string_view key) const noexcept {
    for (const KindDef& k : kinds) {
        if (k.key == key) {
            return &k;
        }
    }
    return nullptr;
}

const KindDef* EventCatalogue::find_id(std::int64_t id) const noexcept {
    if (id < 1 || static_cast<std::uint64_t>(id) > kinds.size()) {
        return nullptr;
    }
    const KindDef& k = kinds[static_cast<std::size_t>(id - 1)];
    return k.id == id ? &k : nullptr;
}

const EventCatalogue& compiled_event_catalogue() {
    static const EventCatalogue catalogue = [] {
        EventCatalogue c = build_compiled();
        check_compiled(c);
        return c;
    }();
    return catalogue;
}

std::optional<std::string> template_problem(const KindDef& kind, std::string_view text) {
    return parse_template(kind, text).problem;
}

std::vector<std::string> report_events_problems(const data::Record& report) {
    const EventCatalogue& compiled = compiled_event_catalogue();
    std::vector<std::string> out;
    const std::vector<data::Value>& events = report.get_array("events");
    std::vector<std::string> keys;
    for (std::size_t i = 0; i < events.size(); ++i) {
        const data::Record& e = events[i].as_record();
        const std::string& key = e.get_string("kind");
        keys.push_back(key);
        const std::string at = "events[" + size_text(i) + "]: ";
        const KindDef* kind = compiled.find(key);
        if (kind == nullptr) {
            out.push_back(at + "kind '" + key + "' is not an event kind");
            continue;
        }
        const auto first = std::find(keys.begin(), keys.end() - 1, key);
        if (first != keys.end() - 1) {
            out.push_back(at + "kind '" + key + "' is already listed at events[" +
                          size_text(static_cast<std::size_t>(first - keys.begin())) + "]");
            continue;
        }
        if (std::optional<std::string> why = template_problem(*kind, e.get_string("template"))) {
            out.push_back(at + "template: " + *why);
        }
    }
    for (const KindDef& k : compiled.kinds) {
        if (std::find(keys.begin(), keys.end(), k.key) == keys.end()) {
            out.push_back("event kind '" + k.key + "' has no entry");
        }
    }
    return out;
}

EventCatalogue event_catalogue(const data::ContentSet& content) {
    const data::Definition* report = report_definition(content);
    if (report == nullptr) {
        fail("history: report: the content has no definition history.report");
    }
    if (const std::vector<std::string> problems = report_events_problems(report->record); !problems.empty()) {
        fail("history: report: " + problems.front());
    }
    EventCatalogue c = compiled_event_catalogue();
    const std::vector<data::Value>& events = report->record.get_array("events");
    for (KindDef& k : c.kinds) {
        for (const data::Value& v : events) {
            const data::Record& e = v.as_record();
            if (e.get_string("kind") == k.key) {
                k.salience = e.get_int("salience");
                k.templ = e.get_string("template");
                break;
            }
        }
    }
    return c;
}

CatalogueRows catalogue_rows(const EventCatalogue& catalogue) {
    CatalogueRows rows;
    for (const KindDef& k : catalogue.kinds) {
        rows.kinds.push_back(db::EventKindRow{k.id, k.key, k.caused ? 1 : 0, k.region_use, k.settlement_use,
                                              k.salience, k.templ});
        for (const RoleDef& r : k.roles) {
            rows.roles.push_back(db::EventKindRoleRow{k.id, r.seq, r.role, static_cast<std::int64_t>(r.type),
                                                      r.min_count, r.max_count});
        }
        for (std::size_t i = 0; i < k.values.size(); ++i) {
            rows.values.push_back(db::EventKindValueRow{k.id, static_cast<std::int64_t>(i) + 1, k.values[i]});
        }
    }
    return rows;
}

namespace {

template <class T>
T take(db::Result<T> result, std::string_view prefix) {
    if (!result.ok()) {
        fail(std::string(prefix) + result.error().message);
    }
    return std::move(result).value();
}

}  // namespace

EventCatalogue read_event_catalogue(const db::WorldReader& world) {
    const std::string prefix = "read_event_catalogue: ";
    const std::vector<db::EventKindRow> kinds = take(db::read_event_kind_rows(world), prefix);
    const std::vector<db::EventKindRoleRow> roles = take(db::read_event_kind_role_rows(world), prefix);
    const std::vector<db::EventKindValueRow> values = take(db::read_event_kind_value_rows(world), prefix);
    EventCatalogue c;
    for (const db::EventKindRow& k : kinds) {
        if (k.id != static_cast<std::int64_t>(c.kinds.size()) + 1) {
            fail(prefix + "event_kind ids are not 1, 2, ... at id " + int_text(k.id));
        }
        c.kinds.push_back(KindDef{k.id, k.key, k.caused != 0, k.region_use, k.settlement_use, {}, {}, k.salience,
                                  k.template_text});
    }
    for (const db::EventKindRoleRow& r : roles) {
        KindDef* k = r.kind >= 1 && static_cast<std::uint64_t>(r.kind) <= c.kinds.size()
                         ? &c.kinds[static_cast<std::size_t>(r.kind - 1)]
                         : nullptr;
        const std::optional<EntityType> type = entity_type_from_code(r.entity_type);
        if (k == nullptr || r.seq != static_cast<std::int64_t>(k->roles.size()) + 1 || !type) {
            fail(prefix + "event_kind_role row (" + int_text(r.kind) + ", " + int_text(r.seq) + ") is not valid");
        }
        k->roles.push_back(RoleDef{r.seq, r.role, *type, r.min_count, r.max_count});
    }
    for (const db::EventKindValueRow& v : values) {
        KindDef* k = v.kind >= 1 && static_cast<std::uint64_t>(v.kind) <= c.kinds.size()
                         ? &c.kinds[static_cast<std::size_t>(v.kind - 1)]
                         : nullptr;
        if (k == nullptr || v.seq != static_cast<std::int64_t>(k->values.size()) + 1) {
            fail(prefix + "event_kind_value row (" + int_text(v.kind) + ", " + int_text(v.seq) + ") is not valid");
        }
        k->values.push_back(v.key);
    }
    return c;
}

// --- HistoryView ----------------------------------------------------------------------

namespace {

// P5-03 9.5, 13: a '|'-joined phrase list, split.
std::vector<std::string> split_phrases(const std::string& list) {
    std::vector<std::string> parts;
    std::size_t from = 0;
    while (true) {
        const std::size_t bar = list.find('|', from);
        parts.push_back(list.substr(from, bar == std::string::npos ? std::string::npos : bar - from));
        if (bar == std::string::npos) {
            break;
        }
        from = bar + 1;
    }
    return parts;
}

template <class T>
const T* find_by_id(const std::vector<std::pair<std::int64_t, T>>& items, std::int64_t id) noexcept {
    const auto it = std::lower_bound(items.begin(), items.end(), id,
                                     [](const std::pair<std::int64_t, T>& e, std::int64_t v) { return e.first < v; });
    return it != items.end() && it->first == id ? &it->second : nullptr;
}

}  // namespace

namespace {

// A problem found by HistoryView::load: the whole message.
struct ViewProblem {
    std::string message;
};

[[noreturn]] void view_fail(const std::string& message) {
    throw ViewProblem{message};
}

}  // namespace

db::Result<HistoryView> HistoryView::load(const db::WorldReader& world) {
    // P6-01 5 (FA-05 audit A3): the digest reader's checks first, so that both
    // readers give the same first error on every file the digest refuses. A
    // file without a history goes on exactly as before.
    {
        db::Result<HistoryTables> digest = read_history_tables(world);
        if (!digest.ok() && digest.error().code != db::ErrorCode::history_missing) {
            return digest.error();
        }
    }
    std::optional<db::Error> reader_error;
    try {
        const auto read = [&reader_error](auto result, std::string_view table) {
            if (!result.ok()) {
                reader_error = result.error();
                (void)table;
                throw ViewProblem{reader_error->message};
            }
            return std::move(result).value();
        };
        HistoryView v;
        // The stored catalogue, checked as read_event_catalogue checks it.
        const std::vector<db::EventKindRow> kind_rows = read(db::read_event_kind_rows(world), db::EVENT_KIND_TABLE);
        const std::vector<db::EventKindRoleRow> role_rows =
            read(db::read_event_kind_role_rows(world), db::EVENT_KIND_ROLE_TABLE);
        const std::vector<db::EventKindValueRow> value_rows =
            read(db::read_event_kind_value_rows(world), db::EVENT_KIND_VALUE_TABLE);
        for (const db::EventKindRow& k : kind_rows) {
            if (k.id != static_cast<std::int64_t>(v.catalogue_.kinds.size()) + 1) {
                view_fail("corrupt table 'event_kind': row " + int_text(k.id) + ": id not consecutive");
            }
            v.catalogue_.kinds.push_back(KindDef{k.id, k.key, k.caused != 0, k.region_use, k.settlement_use, {}, {},
                                                 k.salience, k.template_text});
        }
        for (const db::EventKindRoleRow& r : role_rows) {
            KindDef* k = r.kind >= 1 && static_cast<std::uint64_t>(r.kind) <= v.catalogue_.kinds.size()
                             ? &v.catalogue_.kinds[static_cast<std::size_t>(r.kind - 1)]
                             : nullptr;
            const std::optional<EntityType> type = entity_type_from_code(r.entity_type);
            if (k == nullptr || r.seq != static_cast<std::int64_t>(k->roles.size()) + 1 || !type) {
                view_fail("corrupt table 'event_kind_role': row (" + int_text(r.kind) + ", " + int_text(r.seq) +
                          "): not a role of a stored kind");
            }
            k->roles.push_back(RoleDef{r.seq, r.role, *type, r.min_count, r.max_count});
        }
        for (const db::EventKindValueRow& r : value_rows) {
            KindDef* k = r.kind >= 1 && static_cast<std::uint64_t>(r.kind) <= v.catalogue_.kinds.size()
                             ? &v.catalogue_.kinds[static_cast<std::size_t>(r.kind - 1)]
                             : nullptr;
            if (k == nullptr || r.seq != static_cast<std::int64_t>(k->values.size()) + 1) {
                view_fail("corrupt table 'event_kind_value': row (" + int_text(r.kind) + ", " + int_text(r.seq) +
                          "): not a value key of a stored kind");
            }
            k->values.push_back(r.key);
        }
        for (const KindDef& k : v.catalogue_.kinds) {
            if (std::optional<std::string> why = template_problem(k, k.templ)) {
                view_fail("corrupt table 'event_kind': row " + int_text(k.id) + ": template: " + *why);
            }
        }
        for (const db::RaceRow& r : read(db::read_race_rows(world), db::RACE_TABLE)) {
            v.races_.emplace_back(r.id, RaceNames{r.name, r.plural, r.adjective, r.generation_years});
        }
        for (const db::GodRow& r : read(db::read_god_rows(world), db::GOD_TABLE)) {
            v.gods_.emplace_back(r.id, r.name);
            v.god_titles_.emplace_back(r.id, r.title);  // schema 14
            v.god_rows_.push_back(r);
        }
        std::vector<std::pair<std::int64_t, std::int64_t>> civ_endings;  // P5-04 9.1: (id, ending_event)
        const std::vector<db::CivilizationRow> civilization_rows =
            read(db::read_civilization_rows(world), db::CIVILIZATION_TABLE);  // FA-04 13.2: O10
        for (const db::CivilizationRow& r : civilization_rows) {
            v.civilizations_.emplace_back(r.id, r.name);
            v.civilization_info_.emplace_back(r.id, CivilizationInfo{r.race, r.founded_year});
            civ_endings.emplace_back(r.id, r.ending_event);  // P5-04 9.1
        }
        const std::vector<db::SettlementRow> settlement_rows = read(db::read_settlement_rows(world), db::SETTLEMENT_TABLE);
        for (const db::SettlementRow& r : settlement_rows) {
            v.settlements_.emplace_back(r.id, r.name);
        }
        for (const db::RegionRow& r : read(db::read_region_rows(world), db::REGION_TABLE)) {
            v.regions_.emplace_back(r.id, r.name);
        }
        // P5-02 10.3 (schema 9): the names of monsters and sites, the nouns
        // of the monster kinds, the plurals of the beasts. Rows in primary-key
        // order (ids are checked by monster_tables_problem below).
        v.beast_rows_ = read(db::read_beast_rows(world), db::BEAST_TABLE);
        v.monster_kind_rows_ = read(db::read_monster_kind_rows(world), db::MONSTER_KIND_TABLE);
        v.monster_rows_ = read(db::read_monster_rows(world), db::MONSTER_TABLE);
        v.site_rows_ = read(db::read_site_rows(world), db::SITE_TABLE);
        for (const db::BeastRow& r : v.beast_rows_) {
            v.beast_plurals_.emplace_back(r.id, r.plural);
            v.beast_phrases_.emplace_back(r.id, split_phrases(r.bold_phrases));  // P5-03 13
        }
        for (const db::MonsterKindRow& r : v.monster_kind_rows_) {
            v.monster_kind_nouns_.emplace_back(r.id, r.noun);
            v.monster_kind_phrases_.emplace_back(r.id, split_phrases(r.raid_phrases));  // P5-03 9.5
        }
        for (const db::MonsterRow& r : v.monster_rows_) {
            v.monsters_.emplace_back(r.id, MonsterNames{r.name, r.kind});
        }
        for (const db::SiteRow& r : v.site_rows_) {
            v.sites_.emplace_back(r.id, r.name);
        }
        // P5-06 (schema 12): figures by display name, books by event.
        v.figure_rows_ = read(db::read_figure_rows(world), db::FIGURE_TABLE);
        v.book_rows_ = read(db::read_book_rows(world), db::BOOK_TABLE);
        for (const db::FigureRow& r : v.figure_rows_) {
            v.figures_.emplace_back(r.id, figure_display_name(r));
            db::FigureRow plain = r;
            plain.epithet.clear();
            v.figure_plain_.push_back(figure_display_name(plain));
        }
        v.epithet_event_.assign(v.figure_rows_.size(), 0);
        for (const db::BookRow& r : v.book_rows_) {
            v.book_titles_.emplace_back(r.event, r.title);
        }
        std::stable_sort(v.book_titles_.begin(), v.book_titles_.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        const auto ascending = [](const auto& list) {
            for (std::size_t i = 1; i < list.size(); ++i) {
                if (list[i].first <= list[i - 1].first) {
                    return false;
                }
            }
            return true;
        };
        if (!ascending(v.figures_)) {
            v.figures_.clear();  // P5-06 9.4 F1 reports the row
        }
        // P5-08 9 (schema 14): factions by name.
        v.faction_rows_ = read(db::read_faction_rows(world), db::FACTION_TABLE);
        for (const db::FactionRow& r : v.faction_rows_) {
            v.factions_.emplace_back(r.id, r.name);
        }
        // P5-11 9 (schema 15): artifacts by name, and the form kind of each.
        v.artifact_kind_rows_ = read(db::read_artifact_kind_rows(world), db::ARTIFACT_KIND_TABLE);
        v.artifact_rows_ = read(db::read_artifact_rows(world), db::ARTIFACT_TABLE);
        for (const db::ArtifactRow& r : v.artifact_rows_) {
            v.artifacts_.emplace_back(r.id, r.name);
            const db::ArtifactKindRow* k = nullptr;
            for (const db::ArtifactKindRow& x : v.artifact_kind_rows_) {
                k = x.id == r.kind ? &x : k;
            }
            if (k == nullptr) {
                continue;  // reported by artifact_tables_problem below
            }
            const char first = k->noun.empty() ? ' ' : k->noun.front();
            const bool vowel = first == 'a' || first == 'e' || first == 'i' || first == 'o' || first == 'u';
            v.artifact_kind_texts_.emplace_back(r.id, std::string(vowel ? "an " : "a ") + k->noun +
                                                          (r.deep == 1 ? " of deep iron" : ""));
        }
        if (!ascending(v.artifacts_) || !ascending(v.artifact_kind_texts_)) {
            v.artifacts_.clear();  // artifact_tables_problem reports the row
            v.artifact_kind_texts_.clear();
        }
        if (!ascending(v.factions_) || !ascending(v.god_titles_)) {
            v.factions_.clear();  // the pantheon checks report the row
            v.god_titles_.clear();
        }
        if (!ascending(v.beast_plurals_) || !ascending(v.monster_kind_nouns_) || !ascending(v.monsters_) ||
            !ascending(v.sites_)) {
            // A file whose ids do not ascend is refused by the 11.4 checks;
            // the lookups above need sorted ids, so they are cleared here and
            // the checks report the row (P5-02 11.4).
            v.beast_plurals_.clear();
            v.monster_kind_nouns_.clear();
            v.beast_phrases_.clear();
            v.monster_kind_phrases_.clear();
            v.monsters_.clear();
            v.sites_.clear();
        }
        std::vector<db::RaceRow> race_rows = read(db::read_race_rows(world), db::RACE_TABLE);
        std::vector<std::int64_t> culture_ids;
        for (const db::CultureRow& r : read(db::read_culture_rows(world), db::CULTURE_TABLE)) {
            culture_ids.push_back(r.id);
        }
        for (const db::EventRow& r : read(db::read_event_rows(world), db::EVENT_TABLE)) {
            const std::string at = "corrupt table 'event': row " + int_text(r.id) + ": ";
            if (r.id != static_cast<std::int64_t>(v.events_.size()) + 1) {
                view_fail(at + "id not consecutive");
            }
            const KindDef* kind = v.catalogue_.find_id(r.kind);
            if (kind == nullptr) {
                view_fail(at + "kind " + int_text(r.kind) + " is not an event kind");
            }
            if ((r.region != 0 || kind->region_use == 1) && find_by_id(v.regions_, r.region) == nullptr) {
                view_fail(at + "region " + int_text(r.region) + " does not exist");
            }
            if ((r.settlement != 0 || kind->settlement_use == 1) && find_by_id(v.settlements_, r.settlement) == nullptr) {
                view_fail(at + "settlement " + int_text(r.settlement) + " does not exist");
            }
            v.events_.push_back(Event{r, {}, {}, {}});
        }
        const auto event_of = [&v](std::int64_t id, std::string_view table, const std::string& key) -> Event& {
            if (id < 1 || static_cast<std::uint64_t>(id) > v.events_.size()) {
                view_fail("corrupt table '" + std::string(table) + "': row " + key + ": event " + int_text(id) +
                          " does not exist");
            }
            return v.events_[static_cast<std::size_t>(id - 1)];
        };
        for (const db::EventParticipantRow& r :
             read(db::read_event_participant_rows(world), db::EVENT_PARTICIPANT_TABLE)) {
            const std::string key = "(" + int_text(r.event) + ", " + int_text(r.seq) + ")";
            Event& e = event_of(r.event, db::EVENT_PARTICIPANT_TABLE, key);
            const KindDef& kind = *v.catalogue_.find_id(e.row.kind);
            const std::string at = "corrupt table 'event_participant': row " + key + ": ";
            if (r.seq != static_cast<std::int64_t>(e.participants.size()) + 1) {
                view_fail(at + "seq not consecutive");
            }
            if (r.role < 1 || static_cast<std::uint64_t>(r.role) > kind.roles.size()) {
                view_fail(at + "role " + int_text(r.role) + " is not a role of kind '" + kind.key + "'");
            }
            const std::optional<EntityType> type = entity_type_from_code(r.entity_type);
            if (!type || *type != kind.roles[static_cast<std::size_t>(r.role - 1)].type) {
                view_fail(at + "entity type " + int_text(r.entity_type) + " is not the role's");
            }
            // P5-02 11.4: a monster or site participant is checked with the
            // tables of schema 9 below.
            // P5-06 9.4 E1: a figure participant likewise.
            // P5-08 9 (integration E5): a god or faction participant is
            // checked by pantheon_tables_problem, so both readers give the
            // same first error.
            if (*type != EntityType::monster && *type != EntityType::site && *type != EntityType::figure &&
                *type != EntityType::god && *type != EntityType::faction && *type != EntityType::artifact &&
                v.name(*type, r.entity_id) == nullptr) {
                view_fail(at + std::string(entity_type_key(*type)) + " " + int_text(r.entity_id) + " does not exist");
            }
            e.participants.push_back(r);
        }
        for (const db::EventValueRow& r : read(db::read_event_value_rows(world), db::EVENT_VALUE_TABLE)) {
            const std::string key = "(" + int_text(r.event) + ", " + int_text(r.seq) + ")";
            Event& e = event_of(r.event, db::EVENT_VALUE_TABLE, key);
            const KindDef& vk = *v.catalogue_.find_id(e.row.kind);
            // L-R8: a value stored only where it applies reads as 0 when its row is missing.
            while (r.seq > static_cast<std::int64_t>(e.values.size()) + 1 && e.values.size() < vk.values.size() &&
                   value_omitted_when_zero(vk.key, vk.values[e.values.size()])) {
                e.values.push_back(0);
            }
            if (r.seq != static_cast<std::int64_t>(e.values.size()) + 1 || e.values.size() >= vk.values.size()) {
                view_fail("corrupt table 'event_value': row " + key + ": seq is not the next value key of the kind");
            }
            e.values.push_back(r.value);
        }
        for (const db::EventCauseRow& r : read(db::read_event_cause_rows(world), db::EVENT_CAUSE_TABLE)) {
            const std::string key = "(" + int_text(r.event) + ", " + int_text(r.cause) + ")";
            Event& e = event_of(r.event, db::EVENT_CAUSE_TABLE, key);
            if (r.cause < 1 || r.cause >= r.event) {
                view_fail("corrupt table 'event_cause': row " + key + ": cause not below event");
            }
            e.causes.push_back(r.cause);
        }
        for (Event& e : v.events_) {
            const KindDef& kind = *v.catalogue_.find_id(e.row.kind);
            while (e.values.size() < kind.values.size() && value_omitted_when_zero(kind.key, kind.values[e.values.size()])) {
                e.values.push_back(0);  // L-R8
            }
            if (e.values.size() != kind.values.size()) {
                view_fail("corrupt table 'event_value': event " + int_text(e.row.id) + " lacks a value of its kind");
            }
            // Every role a template may name without :all has a participant.
            for (const RoleDef& r : kind.roles) {
                std::int64_t n = 0;
                for (const db::EventParticipantRow& p : e.participants) {
                    n += p.role == r.seq ? 1 : 0;
                }
                if (n < r.min_count || (r.max_count != 0 && n > r.max_count)) {
                    view_fail("corrupt table 'event_participant': event " + int_text(e.row.id) + " has " +
                              int_text(n) + " participants of role '" + r.role + "', expected " +
                              int_text(r.min_count) + " to " +
                              (r.max_count == 0 ? std::string("any") : int_text(r.max_count)));
                }
            }
        }
        // FA-05 7 item 12 (FA-04 audit A5): the generic relation checks, at the point of the digest reader's
        // sequence (after the event checks, before the region_name checks).
        std::vector<db::RelationRow> relation_rows_read;  // P6-01 7 item 2: also the P5-04 9.1 rows below
        {
            const auto ids = [](const auto& items) {
                std::vector<std::int64_t> out;
                out.reserve(items.size());
                for (const auto& item : items) {
                    out.push_back(item.first);
                }
                return out;
            };
            const std::vector<std::int64_t> races = ids(v.races_), gods = ids(v.gods_),
                                            civs = ids(v.civilizations_), towns = ids(v.settlements_),
                                            regions = ids(v.regions_);
            std::int64_t end_year = 0;
            if (const std::optional<std::string> text = world.meta(db::META_HISTORY_END_YEAR)) {
                if (const std::optional<std::uint64_t> y = db::parse_canonical_u64(*text); y && *y <= 1000000000U) {
                    end_year = static_cast<std::int64_t>(*y);
                }
            }
            relation_rows_read = read(db::read_relation_rows(world), db::RELATION_TABLE);  // P6-01 7 item 2: read once
            const std::vector<db::RelationRow>& rows = relation_rows_read;
            if (std::optional<std::string> why =
                    relation_rows_problem(rows, RelationIds{races, gods, civs, towns, regions},
                                          static_cast<std::int64_t>(v.events_.size()), end_year)) {
                view_fail(*why);
            }
        }
        // r21 23.1 (schema 8): table region_name, checked as P3-07 r21 26.6.
        v.region_names_ = read(db::read_region_name_rows(world), db::REGION_NAME_TABLE);
        {
            std::vector<std::int64_t> region_ids;
            for (const auto& [id, name] : v.regions_) {
                region_ids.push_back(id);
            }
            std::vector<db::EventRow> event_rows;
            for (const Event& e : v.events_) {
                event_rows.push_back(e.row);
            }
            std::int64_t end_year = 0;
            if (const std::optional<std::string> text = world.meta(db::META_HISTORY_END_YEAR)) {
                if (const std::optional<std::uint64_t> y = db::parse_canonical_u64(*text); y && *y <= 1000000000U) {
                    end_year = static_cast<std::int64_t>(*y);
                }
            }
            const KindDef* renamed = v.catalogue_.find("region_renamed");
            if (std::optional<std::string> why = region_name_rows_problem(
                    v.region_names_, region_ids, culture_ids, end_year, event_rows, renamed != nullptr ? renamed->id : 0)) {
                view_fail(*why);
            }
        }
        // P5-02 11.4 (schema 9), after the region_name checks.
        {
            std::vector<db::EventRow> event_rows;
            std::vector<db::EventParticipantRow> participants;
            std::vector<db::EventValueRow> values;
            std::vector<db::EventCauseRow> causes;
            for (const Event& e : v.events_) {
                event_rows.push_back(e.row);
                participants.insert(participants.end(), e.participants.begin(), e.participants.end());
                for (std::size_t i = 0; i < e.values.size(); ++i) {
                    values.push_back(db::EventValueRow{e.row.id, static_cast<std::int64_t>(i) + 1, e.values[i]});
                }
                for (const std::int64_t c : e.causes) {
                    causes.push_back(db::EventCauseRow{e.row.id, c});
                }
            }
            std::vector<std::int64_t> region_ids;
            for (const auto& [id, name] : v.regions_) {
                region_ids.push_back(id);
            }
            std::vector<std::int64_t> civ_ids;
            for (const auto& [id, name] : v.civilizations_) {
                civ_ids.push_back(id);
            }
            std::stable_sort(civ_ids.begin(), civ_ids.end());
            std::int64_t end_year = 0;
            std::int64_t map_size = 0;
            if (const std::optional<std::string> text = world.meta(db::META_HISTORY_END_YEAR)) {
                if (const std::optional<std::uint64_t> y = db::parse_canonical_u64(*text); y && *y <= 1000000000U) {
                    end_year = static_cast<std::int64_t>(*y);
                }
            }
            if (const std::optional<std::string> text = world.meta(db::META_PARAM_MAP_SIZE)) {
                if (const std::optional<std::uint64_t> n = db::parse_canonical_u64(*text); n && *n <= 65536U) {
                    map_size = static_cast<std::int64_t>(*n);
                }
            }
            MonsterTables mt;
            mt.beasts = v.beast_rows_;
            mt.monster_kinds = v.monster_kind_rows_;
            const std::vector<db::BeastPopulationRow> populations =
                read(db::read_beast_population_rows(world), db::BEAST_POPULATION_TABLE);
            mt.beast_populations = populations;
            mt.monsters = v.monster_rows_;
            mt.sites = v.site_rows_;
            mt.settlements = settlement_rows;
            mt.region_ids = region_ids;
            mt.civ_ids = civ_ids;
            mt.end_year = end_year;
            mt.map_size = map_size;
            mt.events = event_rows;
            mt.participants = participants;
            mt.values = values;
            mt.causes = causes;
            mt.catalogue = &v.catalogue_;
            // P5-03 16.4 (schema 10).
            const std::vector<db::RaceRelationRow> race_relations =
                read(db::read_race_relation_rows(world), db::RACE_RELATION_TABLE);
            const std::vector<db::SettlementRaceRow> settlement_races =
                read(db::read_settlement_race_rows(world), db::SETTLEMENT_RACE_TABLE);
            std::vector<std::int64_t> race_ids = v.race_ids();
            mt.race_relations = race_relations;
            mt.settlement_races = settlement_races;
            mt.race_ids = race_ids;
            // P5-04 9.1 (schema 11).
            const std::vector<db::RelationRow>& relation_rows = relation_rows_read;  // P6-01 7 item 2
            std::stable_sort(civ_endings.begin(), civ_endings.end());
            std::vector<std::int64_t> ending_of;
            for (const auto& [id, ending] : civ_endings) {
                (void)id;
                ending_of.push_back(ending);
            }
            mt.relations = relation_rows;
            mt.civ_endings = ending_of;
            if (std::optional<std::string> why = monster_tables_problem(mt)) {
                view_fail(*why);
            }
            // P5-06 9.4 (schema 12), after P5-04's checks.
            std::vector<std::int64_t> sorted_cultures = culture_ids;
            std::stable_sort(sorted_cultures.begin(), sorted_cultures.end());
            FigureTables ft;
            ft.figures = v.figure_rows_;
            ft.books = v.book_rows_;
            ft.relations = relation_rows;
            ft.races = race_rows;
            ft.culture_ids = sorted_cultures;
            ft.civ_ids = civ_ids;
            ft.civ_endings = ending_of;
            ft.region_ids = region_ids;
            ft.settlements = settlement_rows;
            ft.sites = v.site_rows_;
            ft.events = event_rows;
            ft.participants = participants;
            ft.values = values;
            ft.catalogue = &v.catalogue_;
            ft.end_year = end_year;
            if (std::optional<std::string> why = figure_tables_problem(ft)) {
                view_fail(*why);
            }
            // P5-08 9 (schema 14), after P5-06's checks.
            PantheonTables pt;
            pt.gods = v.god_rows_;
            pt.races = race_rows;
            pt.factions = v.faction_rows_;
            pt.figures = v.figure_rows_;
            pt.sites = v.site_rows_;
            pt.civ_ids = civ_ids;
            pt.events = event_rows;
            pt.participants = participants;
            pt.values = values;
            pt.catalogue = &v.catalogue_;
            if (std::optional<std::string> why = pantheon_tables_problem(pt)) {
                view_fail(*why);
            }
            // P5-11 9 (schema 15), after P5-08's checks.
            const std::vector<db::ArtifactHoldingRow> holdings =
                read(db::read_artifact_holding_rows(world), db::ARTIFACT_HOLDING_TABLE);
            ArtifactTables at;
            at.kinds = v.artifact_kind_rows_;
            at.artifacts = v.artifact_rows_;
            at.holdings = holdings;
            at.figures = v.figure_rows_;
            at.gods = v.god_rows_;
            at.monsters = v.monster_rows_;
            at.sites = v.site_rows_;
            at.settlements = settlement_rows;
            at.civ_ids = civ_ids;
            at.region_ids = region_ids;
            at.map_size = map_size;
            at.events = event_rows;
            at.participants = participants;
            at.values = values;
            at.causes = causes;
            at.relations = relation_rows;
            at.catalogue = &v.catalogue_;
            if (std::optional<std::string> why = artifact_tables_problem(at)) {
                view_fail(*why);
            }
            // FA-01 15.2 (schema 16), after the artifact checks.
            VassalTables vt;
            vt.events = event_rows;
            vt.participants = participants;
            vt.values = values;
            vt.causes = causes;
            vt.relations = relation_rows;
            vt.civ_ids = civ_ids;
            vt.civ_endings = ending_of;
            vt.catalogue = &v.catalogue_;
            vt.civilizations = civilization_rows;  // FA-05 13 (V14)
            if (std::optional<std::string> why = vassal_tables_problem(vt)) {
                view_fail(*why);
            }
            // FA-02 12.2 (schema 17), after the vassal checks.
            FaithTables fat;
            fat.events = event_rows;
            fat.participants = participants;
            fat.values = values;
            fat.causes = causes;
            fat.relations = relation_rows;
            fat.factions = v.faction_rows_;
            fat.sites = v.site_rows_;
            fat.civ_ids = civ_ids;
            fat.civ_endings = ending_of;
            fat.catalogue = &v.catalogue_;
            if (std::optional<std::string> why = faith_tables_problem(fat)) {
                view_fail(*why);
            }
            // FA-03 12.2 (schema 18), after the faith checks.
            {
                const std::vector<db::SettlementCensusRow> census =
                    read(db::read_settlement_census_rows(world), db::SETTLEMENT_CENSUS_TABLE);
                v.guild_kind_rows_ = read(db::read_guild_kind_rows(world), db::GUILD_KIND_TABLE);
                GuildTables gt;
                gt.events = event_rows;
                gt.participants = participants;
                gt.values = values;
                gt.causes = causes;
                gt.relations = relation_rows;
                gt.factions = v.faction_rows_;
                gt.sites = v.site_rows_;
                gt.figures = v.figure_rows_;
                gt.settlements = settlement_rows;
                gt.census = census;
                gt.guild_kinds = v.guild_kind_rows_;
                gt.catalogue = &v.catalogue_;
                if (std::optional<std::string> why = guild_tables_problem(gt)) {
                    view_fail(*why);
                }
                // FA-04 13.2 (schema 19), after the guild checks.
                OrderTables ot;
                ot.events = event_rows;
                ot.participants = participants;
                ot.values = values;
                ot.causes = causes;
                ot.relations = relation_rows;
                ot.factions = v.faction_rows_;
                ot.sites = v.site_rows_;
                ot.figures = v.figure_rows_;
                ot.settlements = settlement_rows;
                ot.census = census;
                ot.civilizations = civilization_rows;
                const std::vector<db::RegionBorderRow> border_rows =
                    read(db::read_region_border_rows(world), db::REGION_BORDER_TABLE);  // FA-04a 11 O14
                ot.borders = border_rows;
                ot.end_year = end_year;
                ot.catalogue = &v.catalogue_;
                if (std::optional<std::string> why = order_tables_problem(ot)) {
                    view_fail(*why);
                }
                // P6-02 13.2 (schema 21), after the order checks.
                const std::vector<db::RegionRow> road_regions = read(db::read_region_rows(world), db::REGION_TABLE);
                std::vector<db::PassRow> road_passes;
                if (std::optional<std::string> why = read_road_pass_rows(world, road_passes)) {
                    view_fail(*why);
                }
                RoadTables rt;
                rt.events = event_rows;
                rt.participants = participants;
                rt.values = values;
                rt.causes = causes;
                rt.relations = relation_rows;
                rt.sites = v.site_rows_;
                rt.settlements = settlement_rows;
                rt.census = census;
                rt.civilizations = civilization_rows;
                rt.regions = road_regions;
                rt.borders = border_rows;
                rt.passes = road_passes;
                rt.end_year = end_year;
                rt.catalogue = &v.catalogue_;
                if (std::optional<std::string> why = road_tables_problem(rt)) {
                    view_fail(*why);
                }
            }
            v.relation_rows_ = relation_rows;  // FA-01a 4.2
            for (const db::RelationRow& r : relation_rows) {
                if (r.kind == "ruled" && r.a_type == static_cast<std::int64_t>(EntityType::figure) &&
                    r.b_type == static_cast<std::int64_t>(EntityType::civilization)) {
                    v.reigns_.push_back(Reign{r.b_id, r.since_event, r.until_event, r.a_id});
                }
            }
            std::stable_sort(v.reigns_.begin(), v.reigns_.end(), [](const Reign& a, const Reign& b) {
                return std::tie(a.civ, a.since) < std::tie(b.civ, b.since);
            });
            v.epithet_events(event_rows, participants);
        }
        v.region_name_range_.assign(v.regions_.size(), {0, 0});
        for (std::size_t i = 0; i < v.region_names_.size(); ++i) {
            // Region ids are 1, 2, ... in valid worlds; find by search otherwise.
            const auto it = std::lower_bound(
                v.regions_.begin(), v.regions_.end(), v.region_names_[i].region,
                [](const std::pair<std::int64_t, std::string>& a, std::int64_t r) { return a.first < r; });
            auto& range = v.region_name_range_[static_cast<std::size_t>(it - v.regions_.begin())];
            if (range.first == range.second) {
                range = {i, i};
            }
            range.second = i + 1;
        }
        return v;
    } catch (const ViewProblem& p) {
        if (reader_error) {
            return *reader_error;
        }
        return db::Error{db::ErrorCode::corrupt_layer, p.message};
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the history tables"};
    }
}

std::vector<std::int64_t> HistoryView::race_ids() const {
    std::vector<std::int64_t> out;
    for (const auto& [id, names] : races_) {
        out.push_back(id);
    }
    return out;
}

const HistoryView::Event* HistoryView::event(std::int64_t id) const noexcept {
    if (id < 1 || static_cast<std::uint64_t>(id) > events_.size()) {
        return nullptr;
    }
    return &events_[static_cast<std::size_t>(id - 1)];
}

const std::string* HistoryView::name(EntityType type, std::int64_t id) const noexcept {
    switch (type) {
        case EntityType::race: {
            const RaceNames* r = find_by_id(races_, id);
            return r != nullptr ? &r->name : nullptr;
        }
        case EntityType::god: return find_by_id(gods_, id);
        case EntityType::civilization: return find_by_id(civilizations_, id);
        case EntityType::settlement: return find_by_id(settlements_, id);
        case EntityType::region: return find_by_id(regions_, id);
        case EntityType::monster: {  // P5-02 10.3
            const MonsterNames* m = find_by_id(monsters_, id);
            return m != nullptr ? &m->name : nullptr;
        }
        case EntityType::site: return find_by_id(sites_, id);
        case EntityType::figure: return find_by_id(figures_, id);  // P5-06 7.9: the display name
        case EntityType::faction: return find_by_id(factions_, id);  // P5-08 9: faction.name
        case EntityType::artifact: return find_by_id(artifacts_, id);  // P5-11 7.6: artifact.name
    }
    return nullptr;
}

const std::string* HistoryView::god_title(std::int64_t id) const noexcept {
    return find_by_id(god_titles_, id);
}

const std::string* HistoryView::artifact_kind_text(std::int64_t artifact) const noexcept {
    return find_by_id(artifact_kind_texts_, artifact);
}

// P5-11a 6.2: the earning events, from the participants in (event, seq)
// order (so the first found is the smallest).
void HistoryView::epithet_events(std::span<const db::EventRow> events,
                                 std::span<const db::EventParticipantRow> participants) {
    const KindDef* k117 = catalogue_.find("artifact_corrupted");
    const KindDef* k118 = catalogue_.find("bearer_corrupted");
    const KindDef* k119 = catalogue_.find("artifact_cast_out");
    if (k117 == nullptr || k118 == nullptr || k119 == nullptr) {
        return;
    }
    const std::int64_t civ117 = k117->find_role("civilization")->seq;
    const std::int64_t fig118 = k118->find_role("figure")->seq;
    const std::int64_t fig119 = k119->find_role("figure")->seq;
    const std::size_t n = figure_rows_.size();
    std::vector<std::int64_t> corrupt(n, 0), cast(n, 0);
    const auto note = [n](std::vector<std::int64_t>& at, std::int64_t f, std::int64_t e) {
        if (f >= 1 && static_cast<std::uint64_t>(f) <= n && at[static_cast<std::size_t>(f - 1)] == 0) {
            at[static_cast<std::size_t>(f - 1)] = e;
        }
    };
    for (const db::EventParticipantRow& p : participants) {
        if (p.event < 1 || static_cast<std::uint64_t>(p.event) > events.size()) {
            continue;
        }
        const std::int64_t kind = events[static_cast<std::size_t>(p.event - 1)].kind;
        if (kind == k117->id && p.role == civ117) {
            note(corrupt, ruler_at_event(p.entity_id, p.event), p.event);
        } else if (kind == k118->id && p.role == fig118) {
            note(corrupt, p.entity_id, p.event);
        } else if (kind == k119->id && p.role == fig119) {
            note(cast, p.entity_id, p.event);
        }
    }
    epithet_by_corruption_.assign(epithet_event_.size(), 0);
    for (std::size_t i = 0; i < n && i < epithet_event_.size(); ++i) {
        if (!figure_rows_[i].epithet.empty()) {
            epithet_event_[i] = corrupt[i] != 0 ? corrupt[i] : cast[i];
            epithet_by_corruption_[i] = corrupt[i] != 0 ? 1 : 0;
        }
    }
}

std::int64_t HistoryView::epithet_event(std::int64_t figure) const noexcept {
    return figure >= 1 && static_cast<std::uint64_t>(figure) <= epithet_event_.size()
               ? epithet_event_[static_cast<std::size_t>(figure - 1)]
               : 0;
}

const std::string* HistoryView::figure_name_at_event(std::int64_t figure, std::int64_t event) const noexcept {
    const std::int64_t earned = epithet_event(figure);
    // P5-11b 5.4: the corruption that earns the epithet is told before the
    // name changes (e = epithet_event of kind 117 or 118).
    const bool by_corruption = figure >= 1 && static_cast<std::uint64_t>(figure) <= epithet_by_corruption_.size() &&
                               epithet_by_corruption_[static_cast<std::size_t>(figure - 1)] != 0;
    const bool before = event < earned || (event == earned && by_corruption);
    if (earned != 0 && before && static_cast<std::uint64_t>(figure) <= figure_plain_.size()) {
        return &figure_plain_[static_cast<std::size_t>(figure - 1)];
    }
    return name(EntityType::figure, figure);
}

const std::string* HistoryView::figure_plain_name(std::int64_t figure) const noexcept {
    if (figure < 1 || static_cast<std::uint64_t>(figure) > figure_plain_.size()) {
        return nullptr;
    }
    return &figure_plain_[static_cast<std::size_t>(figure - 1)];
}

std::int64_t HistoryView::ruler_at_event(std::int64_t civ, std::int64_t event) const noexcept {
    auto it = std::lower_bound(reigns_.begin(), reigns_.end(), civ,
                               [](const Reign& r, std::int64_t c) { return r.civ < c; });
    for (; it != reigns_.end() && it->civ == civ && it->since <= event; ++it) {
        if (it->until == 0 || event <= it->until) {
            return it->figure;
        }
    }
    return 0;
}

const std::string* HistoryView::book_title_of_event(std::int64_t event) const noexcept {
    const auto it = std::lower_bound(book_titles_.begin(), book_titles_.end(), event,
                                     [](const auto& b, std::int64_t e) { return b.first < e; });
    return it != book_titles_.end() && it->first == event ? &it->second : nullptr;
}

const std::string* HistoryView::monster_noun(std::int64_t monster) const noexcept {
    const MonsterNames* m = find_by_id(monsters_, monster);
    if (m == nullptr) {
        return nullptr;
    }
    return find_by_id(monster_kind_nouns_, m->kind);
}

const db::MonsterKindRow* HistoryView::monster_kind_row(std::int64_t monster) const noexcept {
    const MonsterNames* m = find_by_id(monsters_, monster);
    if (m == nullptr) {
        return nullptr;
    }
    const auto it = std::lower_bound(monster_kind_rows_.begin(), monster_kind_rows_.end(), m->kind,
                                     [](const db::MonsterKindRow& r, std::int64_t id) { return r.id < id; });
    return it != monster_kind_rows_.end() && it->id == m->kind ? &*it : nullptr;
}

const std::string* HistoryView::beast_plural(std::int64_t beast) const noexcept {
    return find_by_id(beast_plurals_, beast);
}

namespace {

// Phrase number ((event - 1) mod n), or nullptr when there is none.
const std::string* phrase_of(const std::vector<std::string>* list, std::int64_t event) {
    if (list == nullptr || list->empty()) {
        return nullptr;
    }
    const auto n = static_cast<std::int64_t>(list->size());
    const std::int64_t k = event >= 1 ? (event - 1) % n : 0;
    return &(*list)[static_cast<std::size_t>(k)];
}

}  // namespace

const std::string* HistoryView::monster_raid_phrase(std::int64_t monster, std::int64_t event) const noexcept {
    const MonsterNames* m = find_by_id(monsters_, monster);
    if (m == nullptr) {
        return nullptr;
    }
    return phrase_of(find_by_id(monster_kind_phrases_, m->kind), event);
}

const std::string* HistoryView::beast_bold_phrase(std::int64_t beast, std::int64_t event) const noexcept {
    return phrase_of(find_by_id(beast_phrases_, beast), event);
}

const std::string* HistoryView::race_plural(std::int64_t id) const noexcept {
    const RaceNames* r = find_by_id(races_, id);
    return r != nullptr ? &r->plural : nullptr;
}

const std::string* HistoryView::race_adjective(std::int64_t id) const noexcept {
    const RaceNames* r = find_by_id(races_, id);
    return r != nullptr ? &r->adjective : nullptr;
}

std::int64_t HistoryView::race_generation_years(std::int64_t id) const noexcept {
    const RaceNames* r = find_by_id(races_, id);
    return r != nullptr ? r->generation_years : 0;
}

std::optional<HistoryView::CivilizationInfo> HistoryView::civilization_info(std::int64_t id) const noexcept {
    const CivilizationInfo* c = find_by_id(civilization_info_, id);
    if (c == nullptr) {
        return std::nullopt;
    }
    return *c;
}

const std::string* HistoryView::region_name_at_event(std::int64_t region, std::int64_t event) const noexcept {
    const auto it = std::lower_bound(regions_.begin(), regions_.end(), region,
                                     [](const std::pair<std::int64_t, std::string>& a, std::int64_t r) {
                                         return a.first < r;
                                     });
    if (it == regions_.end() || it->first != region) {
        return nullptr;
    }
    const std::string* out = &it->second;
    if (region_name_range_.size() == regions_.size()) {
        const auto [first, last] = region_name_range_[static_cast<std::size_t>(it - regions_.begin())];
        for (std::size_t i = first; i < last; ++i) {
            if (region_names_[i].event <= event) {
                out = &region_names_[i].name;
            }
        }
    }
    return out;
}

const std::string* HistoryView::region_name_at_year(std::int64_t region, std::int64_t year) const noexcept {
    const auto it = std::lower_bound(regions_.begin(), regions_.end(), region,
                                     [](const std::pair<std::int64_t, std::string>& a, std::int64_t r) {
                                         return a.first < r;
                                     });
    if (it == regions_.end() || it->first != region) {
        return nullptr;
    }
    const std::string* out = &it->second;
    if (region_name_range_.size() == regions_.size()) {
        const auto [first, last] = region_name_range_[static_cast<std::size_t>(it - regions_.begin())];
        for (std::size_t i = first; i < last; ++i) {
            if (region_names_[i].from_year <= year) {
                out = &region_names_[i].name;
            }
        }
    }
    return out;
}

namespace {

bool is_region_name_text(std::string_view name) noexcept {
    if (name.empty() || name.size() > 64U) {
        return false;
    }
    for (const char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == ' ' || c == '\'' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool sorted_has(std::span<const std::int64_t> ids, std::int64_t id) noexcept {
    return std::binary_search(ids.begin(), ids.end(), id);
}

}  // namespace

std::optional<std::string> region_name_rows_problem(std::span<const db::RegionNameRow> rows,
                                                    std::span<const std::int64_t> region_ids,
                                                    std::span<const std::int64_t> culture_ids, std::int64_t end_year,
                                                    std::span<const db::EventRow> events, std::int64_t renamed_kind) {
    const db::RegionNameRow* previous = nullptr;
    for (const db::RegionNameRow& r : rows) {
        const std::string at = "corrupt table 'region_name': row (" + int_text(r.region) + ", " +
                               int_text(r.from_year) + "): ";
        // P5-02 21.3 A1: rows strictly ascending in (region, from_year).
        if (previous != nullptr && std::pair(r.region, r.from_year) <= std::pair(previous->region, previous->from_year)) {
            return at + "not above the previous row";
        }
        previous = &r;
        if (!sorted_has(region_ids, r.region)) {
            return at + "unknown region " + int_text(r.region);
        }
        if (r.from_year < 0 || r.from_year > end_year - 1) {
            return at + "from_year " + int_text(r.from_year) + " outside 0 to " + int_text(end_year - 1);
        }
        if (!is_region_name_text(r.name)) {
            return at + "name is not a name";
        }
        if (r.culture != 0 && !sorted_has(culture_ids, r.culture)) {
            return at + "unknown culture " + int_text(r.culture);
        }
        const bool event_ok = renamed_kind != 0 && r.event >= 1 && static_cast<std::uint64_t>(r.event) <= events.size() &&
                              events[static_cast<std::size_t>(r.event - 1)].kind == renamed_kind &&
                              events[static_cast<std::size_t>(r.event - 1)].region == r.region &&
                              events[static_cast<std::size_t>(r.event - 1)].year == r.from_year;
        if (!event_ok) {
            return at + "event " + int_text(r.event) + " is not a region_renamed of this region and year";
        }
    }
    if (renamed_kind != 0) {
        // P5-02 21.3 A2: one pass marks the events with a row (every row's
        // event is an event, checked above), one pass tests the kind's events.
        std::vector<std::uint8_t> has(events.size() + 1, 0);
        for (const db::RegionNameRow& r : rows) {
            has[static_cast<std::size_t>(r.event)] = 1;
        }
        for (const db::EventRow& e : events) {
            if (e.kind != renamed_kind) {
                continue;
            }
            const bool has_row = e.id >= 1 && static_cast<std::size_t>(e.id) < has.size() &&
                                 has[static_cast<std::size_t>(e.id)] != 0;
            if (!has_row) {
                return "corrupt table 'event': row " + int_text(e.id) + ": region_renamed without a region_name row";
            }
        }
    }
    return std::nullopt;
}

// --- P5-02 11.4 ------------------------------------------------------------------------------

namespace {

bool is_definition_id(std::string_view s) noexcept {
    return s.size() <= 64U && is_key(s);
}

bool is_display_name(std::string_view s) noexcept {
    if (s.empty() || s.size() > 32U || !(s.front() >= 'A' && s.front() <= 'Z')) {
        return false;
    }
    return std::all_of(s.begin(), s.end(),
                       [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == ' '; });
}

bool is_plural(std::string_view s) noexcept {
    if (s.empty() || s.size() > 32U || s.front() == ' ' || s.back() == ' ') {
        return false;
    }
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == ' ' ? s[i + 1] == ' ' : !(s[i] >= 'a' && s[i] <= 'z')) {
            return false;
        }
    }
    return true;
}

bool is_noun(std::string_view s) noexcept {
    if (s.size() > 48U || !(s.substr(0, 2) == "a " || s.substr(0, 3) == "an ")) {
        return false;
    }
    return std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || c == ' ' || c == '\''; });
}

// P5-03 16.4: 1 to 4 phrases joined with '|', each of 1 to 48 bytes of the
// phrase grammar (lower-case letters, single spaces, ' and -, starting and
// ending with a letter).
bool is_phrase_list(std::string_view s) noexcept {
    std::size_t count = 0;
    std::size_t from = 0;
    while (true) {
        const std::size_t bar = s.find('|', from);
        const std::string_view p = s.substr(from, bar == std::string_view::npos ? std::string_view::npos : bar - from);
        const auto lower = [](char c) { return c >= 'a' && c <= 'z'; };
        if (p.empty() || p.size() > 48U || !lower(p.front()) || !lower(p.back())) {
            return false;
        }
        for (std::size_t i = 0; i < p.size(); ++i) {
            const char c = p[i];
            const bool ok = lower(c) || c == '\'' || c == '-' || (c == ' ' && p[i + 1] != ' ');
            if (!ok) {
                return false;
            }
        }
        ++count;
        if (bar == std::string_view::npos) {
            break;
        }
        from = bar + 1;
    }
    return count >= 1U && count <= 4U;
}

// A monster or site name: ASCII letters, space, ' and -, 1 to 64 bytes.
bool is_entity_name(std::string_view s) noexcept {
    return is_region_name_text(s);
}

}  // namespace

std::int64_t settlement_ending_code(std::string_view ruin_kind, std::span<const std::string_view> cause_kinds) noexcept {
    if (ruin_kind == "sacked") {
        return 1;
    }
    if (ruin_kind == "settlement_overrun" || ruin_kind == "hold_lost") {  // P5-07 6.6
        return 2;
    }
    if (ruin_kind == "settlement_abandoned" || ruin_kind == "settlement_abandoned_to") {
        // P5-03 11.3: fled for fear of a monster, tested before 3 and 4.
        if (std::find(cause_kinds.begin(), cause_kinds.end(), std::string_view("settlement_fled")) != cause_kinds.end()) {
            return 6;
        }
        bool famine = false;
        for (const std::string_view k : cause_kinds) {
            if (k == "plague" || k == "plague_spread" || k == "plague_outbreak") {
                return 3;
            }
            famine = famine || k == "famine";
        }
        if (famine) {
            return 4;
        }
    }
    return 5;
}

namespace {

// P5-03 16.4: the tables race_relation and settlement_race and the events
// of the race relations, after the checks of P5-02 11.4.
template <class KindKey, class ParticipantOf>
std::optional<std::string> relation_tables_problem(const MonsterTables& t, const KindKey& kind_key,
                                                   const ParticipantOf& participant) {
    const auto n_events = static_cast<std::int64_t>(t.events.size());
    const std::string range = " outside 0 to " + int_text(t.end_year - 1);
    // The peoples_met event of each pair (index into a small list).
    std::vector<std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t>> met;  // (a, b, year, event)
    for (const db::EventRow& e : t.events) {
        if (kind_key(e.id) != "peoples_met") {
            continue;
        }
        const std::int64_t a = participant(e.id, "race_a");
        const std::int64_t b = participant(e.id, "race_b");
        for (const auto& [ma, mb, my, me] : met) {
            if (ma == a && mb == b) {
                return "corrupt table 'event': row " + int_text(e.id) + ": " + int_text(a) + "-" + int_text(b) +
                       " met twice";
            }
            (void)my;
            (void)me;
        }
        met.emplace_back(a, b, e.year, e.id);
    }
    const auto met_of = [&met](std::int64_t a, std::int64_t b) -> const std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t>* {
        for (const auto& m : met) {
            if (std::get<0>(m) == a && std::get<1>(m) == b) {
                return &m;
            }
        }
        return nullptr;
    };
    // race_relation.
    const db::RaceRelationRow* prev = nullptr;
    for (const db::RaceRelationRow& r : t.race_relations) {
        const std::string at = "corrupt table 'race_relation': row (" + int_text(r.race_a) + ", " + int_text(r.race_b) +
                               ", " + int_text(r.year) + "): ";
        if (prev != nullptr && std::tie(r.race_a, r.race_b, r.year) <= std::tie(prev->race_a, prev->race_b, prev->year)) {
            return at + "not above the previous row";
        }
        if (!sorted_has(t.race_ids, r.race_a)) return at + "unknown race " + int_text(r.race_a);
        if (!sorted_has(t.race_ids, r.race_b)) return at + "unknown race " + int_text(r.race_b);
        if (r.race_a >= r.race_b) {
            return at + "race_a " + int_text(r.race_a) + " is not below race_b " + int_text(r.race_b);
        }
        if (r.year < 0 || r.year > t.end_year - 1) return at + "year " + int_text(r.year) + range;
        if (r.disposition < -4000 || r.disposition > 4000) {
            return at + "disposition " + int_text(r.disposition) + " outside -4000 to 4000";
        }
        if (r.band < 0 || r.band > 2) return at + "band " + int_text(r.band) + " outside 0 to 2";
        const bool same_pair = prev != nullptr && prev->race_a == r.race_a && prev->race_b == r.race_b;
        if (same_pair && prev->disposition == r.disposition && prev->band == r.band) {
            return at + "equals the previous row of this pair";
        }
        if (!same_pair) {
            const auto* m = met_of(r.race_a, r.race_b);
            if (m == nullptr || std::get<2>(*m) != r.year) {
                return at + "first row is not at its meeting";
            }
        }
        prev = &r;
    }
    // settlement_race.
    const auto n_settlements = static_cast<std::int64_t>(t.settlements.size());
    const db::SettlementRaceRow* sp = nullptr;
    std::size_t first_of_settlement = 0;
    const auto in_force = [&t](std::size_t from, std::size_t to) -> std::optional<std::string> {
        // Rows [from, to) of one settlement: at the year of each, the shares
        // in force sum to 1000 with one ruling race.
        std::vector<std::int64_t> years;
        for (std::size_t i = from; i < to; ++i) {
            years.push_back(t.settlement_races[i].year);
        }
        std::stable_sort(years.begin(), years.end());
        years.erase(std::unique(years.begin(), years.end()), years.end());
        for (const std::int64_t y : years) {
            std::int64_t sum = 0;
            std::int64_t ruling = 0;
            std::size_t i = from;
            while (i < to) {
                const std::int64_t race = t.settlement_races[i].race;
                const db::SettlementRaceRow* last = nullptr;
                while (i < to && t.settlement_races[i].race == race) {
                    if (t.settlement_races[i].year <= y) {
                        last = &t.settlement_races[i];
                    }
                    ++i;
                }
                if (last != nullptr) {
                    sum += last->share;
                    ruling += last->standing == 3 ? 1 : 0;
                }
            }
            const db::SettlementRaceRow& r0 = t.settlement_races[from];
            const std::string at = "corrupt table 'settlement_race': row (" + int_text(r0.settlement) + ", " +
                                   int_text(r0.race) + ", " + int_text(r0.year) + "): ";
            if (sum != 1000) return at + "shares in force at " + int_text(y) + " sum to " + int_text(sum);
            if (ruling != 1) return at + int_text(ruling) + " ruling races at " + int_text(y);
        }
        return std::nullopt;
    };
    for (std::size_t i = 0; i < t.settlement_races.size(); ++i) {
        const db::SettlementRaceRow& r = t.settlement_races[i];
        const std::string at = "corrupt table 'settlement_race': row (" + int_text(r.settlement) + ", " +
                               int_text(r.race) + ", " + int_text(r.year) + "): ";
        if (sp != nullptr && std::tie(r.settlement, r.race, r.year) <= std::tie(sp->settlement, sp->race, sp->year)) {
            return at + "not above the previous row";
        }
        if (sp != nullptr && sp->settlement != r.settlement) {
            if (std::optional<std::string> why = in_force(first_of_settlement, i)) {
                return why;
            }
            first_of_settlement = i;
        }
        if (r.settlement < 1 || r.settlement > n_settlements ||
            t.settlements[static_cast<std::size_t>(r.settlement - 1)].id != r.settlement) {
            return at + "unknown settlement " + int_text(r.settlement);
        }
        if (!sorted_has(t.race_ids, r.race)) return at + "unknown race " + int_text(r.race);
        const std::int64_t founded = t.settlements[static_cast<std::size_t>(r.settlement - 1)].founded_year;
        if (r.year < founded || r.year > t.end_year - 1) {
            return at + "year " + int_text(r.year) + " outside " + int_text(founded) + " to " + int_text(t.end_year - 1);
        }
        if (r.share < 0 || r.share > 1000) return at + "share " + int_text(r.share) + " outside 0 to 1000";
        if (r.standing < 0 || r.standing > 3) return at + "standing " + int_text(r.standing) + " outside 0 to 3";
        if (r.share == 0 && r.standing != 0) return at + "standing " + int_text(r.standing) + " with share 0";
        if (sp != nullptr && sp->settlement == r.settlement && sp->race == r.race && sp->share == r.share &&
            sp->standing == r.standing) {
            return at + "equals the previous row of this settlement and race";
        }
        sp = &r;
    }
    if (!t.settlement_races.empty()) {
        if (std::optional<std::string> why = in_force(first_of_settlement, t.settlement_races.size())) {
            return why;
        }
    }
    // Events.
    for (const auto& [a, b, year, event] : met) {
        (void)year;
        const bool rows = std::any_of(t.race_relations.begin(), t.race_relations.end(),
                                      [ra = a, rb = b](const db::RaceRelationRow& r) { return r.race_a == ra && r.race_b == rb; });
        if (!rows) {
            return "corrupt table 'event': row " + int_text(event) + ": peoples_met without its rows";
        }
    }
    // P5-03a 10.4: the ranges of the new values, in event order.
    for (const db::EventValueRow& v : t.values) {
        if (v.event < 1 || v.event > n_events) {
            continue;
        }
        const std::string_view k = kind_key(v.event);
        const KindDef* kind = t.catalogue->find(k);
        if (kind == nullptr) {
            continue;
        }
        std::string_view key;
        std::int64_t lo = 0;
        std::int64_t hi = 0;
        if (k == "peoples_met" && v.seq == kind->value_seq("sealed")) {
            key = "sealed";
            hi = 1;
        } else if (k == "settlement_mixed" && v.seq == kind->value_seq("standing")) {
            key = "standing";
            hi = 2;
        } else if (k == "settlement_mixed" && v.seq == kind->value_seq("majority")) {
            key = "majority";
            hi = 1;
        } else if (k == "people_expelled" && v.seq == kind->value_seq("standing")) {
            key = "standing";
            hi = 1;
        } else if (k == "people_expelled" && v.seq == kind->value_seq("years")) {
            key = "years";
            hi = t.end_year - 1;  // reading: years >= 0, and no more than the history
        } else if (k == "disposition_turned" && v.seq == kind->value_seq("change")) {  // P5-04a 14.4
            key = "change";
            hi = 3;
        } else {
            continue;
        }
        if (v.value < lo || v.value > hi) {
            return "corrupt table 'event': row " + int_text(v.event) + ": value " + std::string(key) + " " +
                   int_text(v.value) + " outside " + int_text(lo) + " to " + int_text(hi);
        }
    }
    // The race participants (16.4's last event check) are checked first,
    // in monster_tables_problem: see race_participant_problem.
    (void)n_events;
    return std::nullopt;
}

// P5-04 9.1 (schema 11): the relation rows of alliances, trade and joined
// wars, then the values and citations of kinds 63 to 78, after the checks of
// P5-03 16.4.
template <class KindKey, class ParticipantOf>
std::optional<std::string> alliance_tables_problem(const MonsterTables& t, const KindKey& kind_key,
                                                   const ParticipantOf& participant,
                                                   std::span<const std::pair<std::size_t, std::size_t>> causes) {
    const auto n_events = static_cast<std::int64_t>(t.events.size());
    const auto ending_of = [&t](std::int64_t civ) -> std::int64_t {
        const auto it = std::lower_bound(t.civ_ids.begin(), t.civ_ids.end(), civ);
        if (it == t.civ_ids.end() || *it != civ || t.civ_endings.size() != t.civ_ids.size()) {
            return 0;
        }
        return t.civ_endings[static_cast<std::size_t>(it - t.civ_ids.begin())];
    };
    const auto names_pair = [&](std::int64_t e, std::string_view r1, std::string_view r2, std::int64_t a,
                                std::int64_t b, bool either) {
        const std::int64_t x = participant(e, r1);
        const std::int64_t y = participant(e, r2);
        return (x == a && y == b) || (either && x == b && y == a);
    };
    for (const db::RelationRow& r : t.relations) {
        const bool civs = r.a_type == 3 && r.b_type == 3;
        if (!civs || (r.kind != "alliance" && r.kind != "trade" && r.kind != "war")) {
            continue;
        }
        const std::string at = "corrupt table 'relation': row (" + int_text(r.a_type) + ", " + int_text(r.a_id) + ", " +
                               int_text(r.b_type) + ", " + int_text(r.b_id) + ", " + r.kind + ", " +
                               int_text(r.since) + "): ";
        const std::string_view sk = kind_key(r.since_event);
        if (r.kind == "alliance" &&
            !(sk == "alliance_formed" && names_pair(r.since_event, "ally_a", "ally_b", r.a_id, r.b_id, false))) {
            return at + "alliance since_event " + int_text(r.since_event) + " is not an alliance_formed of the pair";
        }
        if (r.kind == "trade" &&
            !(sk == "trade_opened" && names_pair(r.since_event, "partner_a", "partner_b", r.a_id, r.b_id, false))) {
            return at + "trade since_event " + int_text(r.since_event) + " is not a trade_opened of the pair";
        }
        if (r.kind == "war" &&
            !((sk == "war_declared" && names_pair(r.since_event, "attacker", "defender", r.a_id, r.b_id, false)) ||
              (sk == "ally_joined_war" && names_pair(r.since_event, "ally", "enemy", r.a_id, r.b_id, false)) ||
              // FA-01 4.2, 4.3: a vassal or an overlord joins as an ally does.
              (sk == "vassal_joined_war" && names_pair(r.since_event, "vassal", "enemy", r.a_id, r.b_id, false)) ||
              (sk == "overlord_defended" && names_pair(r.since_event, "overlord", "enemy", r.a_id, r.b_id, false)))) {
            return at + "war since_event " + int_text(r.since_event) +
                   " is not a war_declared or an ally_joined_war of the pair";
        }
        if (r.kind == "alliance" && r.until) {
            const std::string_view uk = kind_key(r.until_event);
            const bool ends = ((uk == "alliance_lapsed" || uk == "alliance_broken") &&
                               names_pair(r.until_event, "ally_a", "ally_b", r.a_id, r.b_id, false)) ||
                              (uk == "alliance_betrayed" &&
                               names_pair(r.until_event, "betrayer", "betrayed", r.a_id, r.b_id, true)) ||
                              (uk == "alliance_spurned" &&
                               names_pair(r.until_event, "ally", "principal", r.a_id, r.b_id, true)) ||
                              (r.until_event != 0 &&
                               (r.until_event == ending_of(r.a_id) || r.until_event == ending_of(r.b_id)));
            if (!ends) {
                return at + "until_event " + int_text(r.until_event) + " does not end the alliance";
            }
        }
    }
    for (const db::EventValueRow& v : t.values) {
        if (v.event < 1 || v.event > n_events) {
            continue;
        }
        const std::string_view k = kind_key(v.event);
        const KindDef* kind = t.catalogue->find(k);
        if (kind == nullptr) {
            continue;
        }
        std::string_view key;
        std::int64_t lo = 0;
        std::int64_t hi = 0;
        if ((k == "alliance_formed" || k == "alliance_renewed") && v.seq == kind->value_seq("basis")) {
            key = "basis";
            hi = 4;
        } else if ((k == "alliance_lapsed" || k == "alliance_broken" || k == "alliance_spurned") &&
                   v.seq == kind->value_seq("reason")) {
            key = "reason";
            hi = k == "alliance_spurned" ? 2 : 1;  // P5-04a 3.6: 2 at once
        } else if (k == "trade_broken" && v.seq == kind->value_seq("reason")) {
            key = "reason";
            hi = 2;
        } else if (k == "ally_joined_war" && v.seq == kind->value_seq("side")) {
            key = "side";
            hi = 1;
        } else if (k == "allied_battle" && v.seq == kind->value_seq("pass")) {
            key = "pass";
            hi = std::numeric_limits<std::int64_t>::max();  // reading: the pass rows are not read here
        } else if ((k == "spoils_shared" || k == "spoils_withheld") && v.seq == kind->value_seq("share")) {
            key = "share";
            lo = 1;
            hi = std::numeric_limits<std::int64_t>::max();
        } else if (k == "alliance_formed" && v.seq == kind->value_seq("term")) {  // P5-04a 14.4
            key = "term";
            lo = 1;
            hi = std::numeric_limits<std::int64_t>::max();
        } else if (k == "alliance_formed" && v.seq == kind->value_seq("band")) {
            key = "band";
            hi = 2;
        } else if (k == "alliance_betrayed" && v.seq == kind->value_seq("motive")) {
            key = "motive";
            hi = 4;  // P5-11b 5.2: 4 turned
        } else if ((k == "alliance_betrayed" || k == "alliance_spurned") && v.seq == kind->value_seq("years")) {
            key = "years";
            hi = t.end_year - 1;
        } else if (k == "ally_refused" && v.seq == kind->value_seq("motive")) {
            key = "motive";
            hi = 7;
        } else if (k == "ally_refused" && v.seq == kind->value_seq("count")) {
            key = "count";
            hi = 100;
        } else if (k == "spoils_withheld" && v.seq == kind->value_seq("grievance")) {
            key = "grievance";
            hi = 2;
        } else {
            continue;
        }
        if (v.value < lo || v.value > hi) {
            return "corrupt table 'event': row " + int_text(v.event) + ": value " + std::string(key) + " " +
                   int_text(v.value) + " outside " + int_text(lo) + " to " +
                   (hi == std::numeric_limits<std::int64_t>::max() ? std::string("its maximum") : int_text(hi));
        }
    }
    // P5-04a 14.4: the value of `key` of event e (values in primary-key
    // order), -1 when absent.
    const auto value_of = [&](std::int64_t e, std::string_view key) -> std::int64_t {
        const KindDef* kd = t.catalogue->find(kind_key(e));
        const std::int64_t seq = kd != nullptr ? kd->value_seq(key) : 0;
        if (seq == 0) {
            return -1;
        }
        const auto it = std::lower_bound(t.values.begin(), t.values.end(), std::make_pair(e, seq),
                                         [](const db::EventValueRow& v, const std::pair<std::int64_t, std::int64_t>& x) {
                                             return v.event != x.first ? v.event < x.first : v.seq < x.second;
                                         });
        return it != t.values.end() && it->event == e && it->seq == seq ? it->value : -1;
    };
    for (const db::EventRow& e : t.events) {
        const std::string_view k = kind_key(e.id);
        if (k == "allied_battle" && participant(e.id, "winner_ally") == 0 && participant(e.id, "loser_ally") == 0) {
            return "corrupt table 'event': row " + int_text(e.id) + ": allied_battle without an ally";
        }
        if (k == "ally_refused" || k == "alliance_spurned") {
            const std::string at = "corrupt table 'event': row " + int_text(e.id) + ": ";
            const auto [c0, c1] = causes[static_cast<std::size_t>(e.id - 1)];
            if (k == "ally_refused") {
                const std::int64_t motive = value_of(e.id, "motive");
                const std::int64_t count = value_of(e.id, "count");
                if (count == 0 && motive != 1 && motive != 2) {
                    return at + "excused refusal with motive " + int_text(motive);
                }
                bool share = false;
                for (std::size_t i = c0; i < c1; ++i) {
                    share = share || kind_key(t.causes[i].cause) == "spoils_withheld";
                }
                if (motive == 7 && !share) {
                    return at + "refusal over spoils without its share";
                }
            } else if (value_of(e.id, "reason") == 2) {
                // At once: a cited share of its year (or of `years` before,
                // when it waited for a quiet budget) whose grievance is 2.
                const std::int64_t years = std::max<std::int64_t>(0, value_of(e.id, "years"));
                bool share = false;
                for (std::size_t i = c0; i < c1; ++i) {
                    const std::int64_t c = t.causes[i].cause;
                    share = share || (kind_key(c) == "spoils_withheld" && value_of(c, "grievance") == 2 &&
                                      t.events[static_cast<std::size_t>(c - 1)].year == e.year - years);
                }
                if (!share) {
                    return at + "spurned at once without its share";
                }
            }
        }
        if (k != "spoils_shared" && k != "spoils_withheld") {
            continue;
        }
        bool ending = false;
        bool join = false;
        const auto [c0, c1] = causes[static_cast<std::size_t>(e.id - 1)];
        for (std::size_t i = c0; i < c1; ++i) {
            const std::int64_t c = t.causes[i].cause;
            const std::string_view ck = kind_key(c);
            ending = ending || ck == "peace" || ck == "war_won" || ck == "civ_conquered";
            join = join || (ck == "ally_joined_war" && participant(c, "ally") == participant(e.id, "ally"));
        }
        if (!ending || !join) {
            return "corrupt table 'event': row " + int_text(e.id) + ": spoils without its war";
        }
    }
    return std::nullopt;
}

// P5-03 16.4: every participant of entity type 1 names a race row. 16.4
// gives no text; the message and the place in the order are those of
// HistoryView::load, which checks every participant's entity as it reads
// table event_participant, before any table of schema 9 or 10 (spec P5-02
// 11.4: the two reads give the same first error).
std::optional<std::string> race_participant_problem(const MonsterTables& t) {
    for (const db::EventParticipantRow& p : t.participants) {
        if (p.entity_type == static_cast<std::int64_t>(EntityType::race) && !sorted_has(t.race_ids, p.entity_id)) {
            return "corrupt table 'event_participant': row (" + int_text(p.event) + ", " + int_text(p.seq) +
                   "): race " + int_text(p.entity_id) + " does not exist";
        }
    }
    return std::nullopt;
}

// P5-07 9 (schema 13; r2: 97 to 99): the deep kinds the checks below read.
bool deep_kind(std::string_view k) noexcept {
    return k == "delving_deepened" || k == "deep_woken" || k == "deep_sealed" || k == "hold_lost" ||
           k == "ally_aided_hold" || k == "warren_delved" || k == "warren_sealed";
}

// P5-07 9 (schema 13): the values and the chains of kinds 93 to 96, after
// the checks of P5-04 9.1. Messages on the event's row.
template <class KindKey, class ParticipantOf>
std::optional<std::string> deep_tables_problem(const MonsterTables& t, const KindKey& kind_key,
                                               const ParticipantOf& participant,
                                               std::span<const std::pair<std::size_t, std::size_t>> causes) {
    const auto n_events = static_cast<std::int64_t>(t.events.size());
    const auto n_sites = static_cast<std::int64_t>(t.sites.size());
    const auto n_settlements = static_cast<std::int64_t>(t.settlements.size());
    constexpr std::int64_t OPEN = std::numeric_limits<std::int64_t>::max();
    for (const db::EventValueRow& v : t.values) {
        if (v.event < 1 || v.event > n_events) {
            continue;
        }
        const std::string_view k = kind_key(v.event);
        if (!deep_kind(k)) {
            continue;
        }
        const KindDef* kind = t.catalogue->find(k);
        if (kind == nullptr) {
            continue;
        }
        std::string_view key;
        std::int64_t lo = 0;
        std::int64_t hi = 0;
        if ((k == "delving_deepened" || k == "deep_woken" || k == "warren_delved") && v.seq == kind->value_seq("depth")) {
            key = "depth";
            lo = 1;
            hi = 3;
        } else if (v.seq == kind->value_seq("telling")) {
            key = "telling";
            // r2: 3 to 5 at a warren; P5-08 12.3: 93 and 98 0 to 8.
            hi = k == "deep_woken" || k == "hold_lost" ? 5 : (k == "delving_deepened" || k == "warren_delved" ? 8 : 2);
        } else if (k == "hold_lost" && v.seq == kind->value_seq("dead")) {
            key = "dead";
            hi = OPEN;
        } else if (k == "hold_lost" && v.seq == kind->value_seq("survivors")) {
            key = "survivors";
            hi = OPEN;
        } else {
            continue;
        }
        if (v.value < lo || v.value > hi) {
            return "corrupt table 'event': row " + int_text(v.event) + ": value " + std::string(key) + " " +
                   int_text(v.value) + " outside " + int_text(lo) + " to " +
                   (hi == OPEN ? std::string("its maximum") : int_text(hi));
        }
    }
    const auto value_of = [&](std::int64_t e, std::string_view key) -> std::int64_t {
        const KindDef* kd = t.catalogue->find(kind_key(e));
        const std::int64_t seq = kd != nullptr ? kd->value_seq(key) : 0;
        if (seq == 0) {
            return -1;
        }
        const auto it = std::lower_bound(t.values.begin(), t.values.end(), std::make_pair(e, seq),
                                         [](const db::EventValueRow& v, const std::pair<std::int64_t, std::int64_t>& x) {
                                             return v.event != x.first ? v.event < x.first : v.seq < x.second;
                                         });
        return it != t.values.end() && it->event == e && it->seq == seq ? it->value : -1;
    };
    const auto cites = [&](std::int64_t e, std::int64_t cause) {
        const auto [c0, c1] = causes[static_cast<std::size_t>(e - 1)];
        for (std::size_t i = c0; i < c1; ++i) {
            if (t.causes[i].cause == cause) {
                return true;
            }
        }
        return false;
    };
    // The ruin event of each settlement (index id): its ruin_event, or for a
    // faded ruin the ruin its ruin_faded cites.
    std::vector<std::int64_t> ruin_of(t.settlements.size() + 1, 0);
    for (const db::SettlementRow& r : t.settlements) {
        if (r.id >= 1 && r.id <= n_settlements && r.status == 3) {
            ruin_of[static_cast<std::size_t>(r.id)] = r.ruin_event;
        }
    }
    for (const db::EventRow& e : t.events) {
        if (kind_key(e.id) == "ruin_faded" && e.settlement >= 1 && e.settlement <= n_settlements &&
            t.settlements[static_cast<std::size_t>(e.settlement - 1)].status == 4) {
            const auto [a, b] = causes[static_cast<std::size_t>(e.id - 1)];
            if (a < b) {
                ruin_of[static_cast<std::size_t>(e.settlement)] = t.causes[a].cause;
            }
        }
    }
    std::vector<std::uint8_t> depths(t.sites.size() + 1, 0);           // per site: bit d of depth d seen
    std::vector<std::int64_t> waking_of_site(t.sites.size() + 1, 0);    // per site: its deep_woken
    std::vector<std::int64_t> waking_of_monster(t.monsters.size() + 1, 0);
    std::vector<std::uint8_t> took(t.monsters.size() + 1, 0);          // a hold_lost seen
    std::vector<std::int64_t> outcome_of_monster(t.monsters.size() + 1, 0);  // P5-08 12.4: its waking's outcome
    // r2: per settlement the depths of its warren_delved, their civilization
    // and its warren waking.
    std::vector<std::uint8_t> warren_depths(t.settlements.size() + 1, 0);
    std::vector<std::int64_t> warren_civ(t.settlements.size() + 1, 0);
    std::vector<std::int64_t> waking_of_warren(t.settlements.size() + 1, 0);
    const auto known_settlement = [&](std::int64_t id) { return id >= 1 && id <= n_settlements; };
    const auto depth_chain = [&](std::vector<std::uint8_t>& all, std::size_t index, std::int64_t d,
                                 const std::string& at) -> std::optional<std::string> {
        if (d < 1 || d > 3) {
            return std::nullopt;
        }
        const auto bit = static_cast<std::uint8_t>(1U << static_cast<unsigned>(d));
        std::uint8_t& seen = all[index];
        if ((seen & bit) != 0) {
            return at + "depth " + int_text(d) + " again";
        }
        if (d > 1 && (seen & static_cast<std::uint8_t>(1U << static_cast<unsigned>(d - 1))) == 0) {
            return at + "depth " + int_text(d) + " without depth " + int_text(d - 1);
        }
        seen = static_cast<std::uint8_t>(seen | bit);
        return std::nullopt;
    };
    const auto mine_of = [&](std::int64_t site, std::int64_t civ) {
        return site >= 1 && site <= n_sites && t.sites[static_cast<std::size_t>(site - 1)].kind == 3 &&
               t.sites[static_cast<std::size_t>(site - 1)].founder_civ == civ;
    };
    for (const db::EventRow& e : t.events) {
        const std::string_view k = kind_key(e.id);
        if (!deep_kind(k)) {
            continue;
        }
        const std::string at = "corrupt table 'event': row " + int_text(e.id) + ": ";
        const std::int64_t s = participant(e.id, "site");
        const std::int64_t c = participant(e.id, "civilization");
        const std::int64_t m = participant(e.id, "monster");
        const bool known_monster = m >= 1 && static_cast<std::uint64_t>(m) <= t.monsters.size();
        if (k == "warren_delved") {  // r2: the chain per settlement, one realm
            if (!known_settlement(e.settlement)) {
                continue;  // the event's settlement is checked by the event table's own checks
            }
            const auto ti = static_cast<std::size_t>(e.settlement);
            if (warren_civ[ti] != 0 && warren_civ[ti] != c) {
                return at + "warren " + int_text(e.settlement) + " delved by two realms";
            }
            warren_civ[ti] = c;
            if (std::optional<std::string> why = depth_chain(warren_depths, ti, value_of(e.id, "depth"), at)) {
                return why;
            }
            continue;
        }
        if (k == "deep_woken" && s == 0) {  // r2: a warren's waking, legal only after a warren_delved
            if (!known_settlement(e.settlement) || warren_civ[static_cast<std::size_t>(e.settlement)] == 0 ||
                warren_civ[static_cast<std::size_t>(e.settlement)] != c) {
                return at + "waking of settlement " + int_text(e.settlement) + " without a warren";
            }
            if (waking_of_warren[static_cast<std::size_t>(e.settlement)] != 0) {
                return at + "a second waking of settlement " + int_text(e.settlement);
            }
            waking_of_warren[static_cast<std::size_t>(e.settlement)] = e.id;
            if (known_monster && waking_of_monster[static_cast<std::size_t>(m)] == 0) {
                waking_of_monster[static_cast<std::size_t>(m)] = e.id;
            }
            continue;
        }
        if (k == "ally_aided_hold") {  // r2: an answer to a waking of its year
            const std::int64_t waking = known_monster ? waking_of_monster[static_cast<std::size_t>(m)] : 0;
            const std::int64_t ally = participant(e.id, "ally");
            const std::int64_t partner = participant(e.id, "partner");
            // P5-08 12.4: it also cites the waking's outcome, of its year.
            const std::int64_t outcome = known_monster ? outcome_of_monster[static_cast<std::size_t>(m)] : 0;
            if (waking == 0 || !cites(e.id, waking) || t.events[static_cast<std::size_t>(waking - 1)].year != e.year ||
                participant(waking, "civilization") != partner || ally == partner || outcome == 0 ||
                !cites(e.id, outcome) || t.events[static_cast<std::size_t>(outcome - 1)].year != e.year) {
                return at + "ally_aided_hold " + int_text(e.id) + " does not answer its waking";
            }
            continue;
        }
        if ((k == "delving_deepened" || k == "deep_woken") && !mine_of(s, c)) {
            return at + "site " + int_text(s) + " is not a mine of " + int_text(c);
        }
        if (k == "delving_deepened") {
            if (std::optional<std::string> why = depth_chain(depths, static_cast<std::size_t>(s), value_of(e.id, "depth"), at)) {
                return why;
            }
            continue;
        }
        if (k == "deep_woken") {
            if (waking_of_site[static_cast<std::size_t>(s)] != 0) {
                return at + "a second waking of site " + int_text(s);
            }
            waking_of_site[static_cast<std::size_t>(s)] = e.id;
            if (known_monster && waking_of_monster[static_cast<std::size_t>(m)] == 0) {
                waking_of_monster[static_cast<std::size_t>(m)] = e.id;
            }
            continue;
        }
        const std::int64_t waking = known_monster ? waking_of_monster[static_cast<std::size_t>(m)] : 0;
        const bool first = k == "deep_sealed" || k == "warren_sealed" || (known_monster && took[static_cast<std::size_t>(m)] == 0);
        if (first && (waking == 0 || !cites(e.id, waking))) {
            return at + std::string(k) + " without its waking";
        }
        if (first && known_monster && outcome_of_monster[static_cast<std::size_t>(m)] == 0) {
            outcome_of_monster[static_cast<std::size_t>(m)] = e.id;
        }
        if (k == "warren_sealed" && participant(waking, "site") != 0) {  // r2: a warren's waking has no site
            return at + std::string(k) + " without its waking";
        }
        if (k == "hold_lost") {
            if (known_monster) {
                took[static_cast<std::size_t>(m)] = 1;
            }
            if (e.settlement < 1 || e.settlement > n_settlements ||
                ruin_of[static_cast<std::size_t>(e.settlement)] != e.id) {
                return at + "hold_lost " + int_text(e.id) + " did not ruin its settlement";
            }
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::string> monster_tables_problem(const MonsterTables& t) {
    if (std::optional<std::string> why = race_participant_problem(t)) {
        return why;
    }
    const EventCatalogue& cat = *t.catalogue;
    const std::int64_t n_events = static_cast<std::int64_t>(t.events.size());
    const auto kind_key = [&](std::int64_t event) -> std::string_view {
        if (event < 1 || event > n_events) {
            return {};
        }
        const KindDef* k = cat.find_id(t.events[static_cast<std::size_t>(event - 1)].kind);
        return k != nullptr ? std::string_view(k->key) : std::string_view();
    };
    const auto year_of = [&](std::int64_t event) {
        return t.events[static_cast<std::size_t>(event - 1)].year;
    };
    // Per event: its participants [first, last) and causes [first, last).
    std::vector<std::pair<std::size_t, std::size_t>> parts(t.events.size(), {0, 0});
    for (std::size_t i = 0; i < t.participants.size(); ++i) {
        const std::int64_t e = t.participants[i].event;
        if (e >= 1 && e <= n_events) {
            auto& r = parts[static_cast<std::size_t>(e - 1)];
            if (r.first == r.second) {
                r = {i, i};
            }
            r.second = i + 1;
        }
    }
    std::vector<std::pair<std::size_t, std::size_t>> causes(t.events.size(), {0, 0});
    for (std::size_t i = 0; i < t.causes.size(); ++i) {
        const std::int64_t e = t.causes[i].event;
        if (e >= 1 && e <= n_events) {
            auto& r = causes[static_cast<std::size_t>(e - 1)];
            if (r.first == r.second) {
                r = {i, i};
            }
            r.second = i + 1;
        }
    }
    // The entity of the first participant of `event` in role `role` of type `type`, 0 none.
    const auto participant = [&](std::int64_t event, std::string_view role) -> std::int64_t {
        if (event < 1 || event > n_events) {
            return 0;
        }
        const KindDef* k = cat.find_id(t.events[static_cast<std::size_t>(event - 1)].kind);
        const RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
        if (r == nullptr) {
            return 0;
        }
        const auto [a, b] = parts[static_cast<std::size_t>(event - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t.participants[i].role == r->seq) {
                return t.participants[i].entity_id;
            }
        }
        return 0;
    };
    const auto names_site = [&](std::int64_t event, std::int64_t site) {
        if (event < 1 || event > n_events) {
            return false;
        }
        const auto [a, b] = parts[static_cast<std::size_t>(event - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t.participants[i].entity_type == static_cast<std::int64_t>(EntityType::site) &&
                t.participants[i].entity_id == site) {
                return true;
            }
        }
        return false;
    };
    const auto n_monsters = static_cast<std::int64_t>(t.monsters.size());
    const auto n_sites = static_cast<std::int64_t>(t.sites.size());
    const auto n_beasts = static_cast<std::int64_t>(t.beasts.size());
    const auto n_kinds = static_cast<std::int64_t>(t.monster_kinds.size());
    const std::string range = " outside 0 to " + int_text(t.end_year - 1);
    // beast.
    for (std::size_t i = 0; i < t.beasts.size(); ++i) {
        const db::BeastRow& r = t.beasts[i];
        const std::string at = "corrupt table 'beast': row " + int_text(r.id) + ": ";
        if (r.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + int_text(r.id) + " is not " + int_text(static_cast<std::int64_t>(i) + 1);
        }
        if (!is_definition_id(r.key)) return at + "key is not a definition id";
        if (!is_display_name(r.name)) return at + "name is not a name";
        if (!is_plural(r.plural)) return at + "plural is not a plural";
        if (r.menace < 0 || r.menace > 1000) return at + "menace " + int_text(r.menace) + " outside 0 to 1000";
        if (r.food < 0 || r.food > 1000) return at + "food " + int_text(r.food) + " outside 0 to 1000";
        if (!is_phrase_list(r.bold_phrases)) return at + "bold_phrases is not a phrase list";  // P5-03 16.4
    }
    // monster_kind.
    for (std::size_t i = 0; i < t.monster_kinds.size(); ++i) {
        const db::MonsterKindRow& r = t.monster_kinds[i];
        const std::string at = "corrupt table 'monster_kind': row " + int_text(r.id) + ": ";
        if (r.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + int_text(r.id) + " is not " + int_text(static_cast<std::int64_t>(i) + 1);
        }
        if (!is_definition_id(r.key)) return at + "key is not a definition id";
        if (!is_display_name(r.name)) return at + "name is not a name";
        if (!is_noun(r.noun)) return at + "noun is not a noun";
        if (r.grouped != 0 && r.grouped != 1) return at + "grouped " + int_text(r.grouped) + " is not 0 or 1";
        if (r.wake < 1 || r.wake > 3) return at + "wake " + int_text(r.wake) + " not 1 to 3";  // P5-07 9
        if (r.might < 1 || r.might > 10000000) return at + "might " + int_text(r.might) + " outside 1 to 10000000";
        if (!is_phrase_list(r.raid_phrases)) return at + "raid_phrases is not a phrase list";  // P5-03 16.4
    }
    // beast_population.
    const db::BeastPopulationRow* prev = nullptr;
    for (const db::BeastPopulationRow& r : t.beast_populations) {
        const std::string at = "corrupt table 'beast_population': row (" + int_text(r.region) + ", " +
                               int_text(r.beast) + ", " + int_text(r.year) + "): ";
        if (prev != nullptr &&
            std::tie(r.region, r.beast, r.year) <= std::tie(prev->region, prev->beast, prev->year)) {
            return at + "not above the previous row";
        }
        if (!sorted_has(t.region_ids, r.region)) return at + "unknown region " + int_text(r.region);
        if (r.beast < 1 || r.beast > n_beasts) return at + "unknown beast " + int_text(r.beast);
        if (r.year < 0 || r.year > t.end_year - 1) return at + "year " + int_text(r.year) + range;
        if (r.count < 0 || r.count > 1000000) return at + "count " + int_text(r.count) + " outside 0 to 1000000";
        if (prev != nullptr && prev->region == r.region && prev->beast == r.beast && prev->count == r.count) {
            return at + "count equals the previous row of this region and beast";
        }
        prev = &r;
    }
    // site.
    const auto n_settlements = static_cast<std::int64_t>(t.settlements.size());
    const auto settlement_of = [&](std::int64_t id) -> const db::SettlementRow* {
        if (id < 1 || id > n_settlements || t.settlements[static_cast<std::size_t>(id - 1)].id != id) {
            return nullptr;
        }
        return &t.settlements[static_cast<std::size_t>(id - 1)];
    };
    std::vector<std::uint8_t> origin_of(t.events.size() + 1, 0);  // events that are a site's origin_event (count)
    for (std::size_t i = 0; i < t.sites.size(); ++i) {
        const db::SiteRow& r = t.sites[i];
        const std::string at = "corrupt table 'site': row " + int_text(r.id) + ": ";
        if (r.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + int_text(r.id) + " is not " + int_text(static_cast<std::int64_t>(i) + 1);
        }
        // P5-08 9; FA-03: 8; FA-04: 9; P6-02 13.1: 10 a harbour.
        if (r.kind < 1 || r.kind > 10) return at + "kind " + int_text(r.kind) + " not 1 to 10";
        if (!sorted_has(t.region_ids, r.region)) return at + "unknown region " + int_text(r.region);
        if (r.x < 0 || r.y < 0 || r.x >= t.map_size || r.y >= t.map_size) {
            return at + "cell " + int_text(r.x) + " " + int_text(r.y) + " outside the map";
        }
        if (r.settlement != 0) {
            const db::SettlementRow* s = settlement_of(r.settlement);
            if (s == nullptr) return at + "unknown settlement " + int_text(r.settlement);
            if ((s->x != r.x || s->y != r.y) && r.kind != 10) {  // P6-02 13.1: a harbour stands at its quay
                return at + "settlement " + int_text(r.settlement) + " is not at the site's cell";
            }
        }
        if (r.kind == 1) {
            if (r.monster < 1 || r.monster > n_monsters) return at + "monster " + int_text(r.monster) + " is not a monster row";
            if (r.founder_civ != 0) return at + "founder_civ " + int_text(r.founder_civ) + " of a lair";
        } else if (r.kind == 2) {
            if (!sorted_has(t.civ_ids, r.founder_civ)) return at + "unknown civilization " + int_text(r.founder_civ);
            if (r.monster != 0) return at + "monster " + int_text(r.monster) + " of an outpost";
        } else if (r.kind == 3) {  // P5-04 9.2: a mine
            if (!sorted_has(t.civ_ids, r.founder_civ)) return at + "unknown civilization " + int_text(r.founder_civ);
            if (r.monster != 0) return at + "mine with a monster";
            if (r.settlement == 0) return at + "mine without a settlement";
        } else if (r.kind == 4) {  // P5-06 9.4: a tower
            if (!sorted_has(t.civ_ids, r.founder_civ)) return at + "unknown civilization " + int_text(r.founder_civ);
            if (r.monster != 0) return at + "tower with a monster";
        } else if (r.kind == 8) {  // FA-03 12.2: a guild house
            if (!sorted_has(t.civ_ids, r.founder_civ)) return at + "unknown civilization " + int_text(r.founder_civ);
            if (r.monster != 0) return at + "guild house with a monster";
            if (r.settlement == 0) return at + "guild house without a settlement";
        } else if (r.kind == 9) {  // FA-04 13.2: an order seat (a town or the wild)
            if (!sorted_has(t.civ_ids, r.founder_civ)) return at + "unknown civilization " + int_text(r.founder_civ);
            if (r.monster != 0) return at + "order seat with a monster";
        } else if (r.kind == 10) {  // P6-02 13.1: a harbour
            if (!sorted_has(t.civ_ids, r.founder_civ)) return at + "unknown civilization " + int_text(r.founder_civ);
            if (r.monster != 0) return at + "harbour with a monster";
            if (r.settlement == 0) return at + "harbour without a settlement";
        } else {  // P5-08 9: a shrine, temple or sanctum
            if (!sorted_has(t.civ_ids, r.founder_civ)) return at + "unknown civilization " + int_text(r.founder_civ);
            if (r.monster != 0) return at + "shrine, temple or sanctum with a monster";
            if (r.kind == 6 && r.settlement == 0) return at + "temple without a settlement";
            if (r.kind == 7 && r.settlement != 0) return at + "sanctum with a settlement";
        }
        if (r.origin_year < 0 || r.origin_year > t.end_year - 1) return at + "origin_year " + int_text(r.origin_year) + range;
        const std::string_view ok = kind_key(r.origin_event);
        // P5-08 9: a lair's origin may be a divine_monster; a shrine's is its
        // divine_mark, a temple's a cult_founded or cult_adopted, a sanctum's
        // a cult_suppressed (checked again by pantheon_tables_problem).
        const bool kind_origin =
            r.kind == 5   ? ok == "divine_mark"
            : r.kind == 6 ? (ok == "cult_founded" || ok == "cult_adopted" || ok == "faith_changed")
            : r.kind == 7 ? (ok == "cult_suppressed" || ok == "cult_uncovered")  // FA-02 r2: a refuge
            : r.kind == 8 ? (ok == "guild_founded" || ok == "guild_house_moved")  // FA-03 12.2
            : r.kind == 9 ? (ok == "order_founded" || ok == "order_seat_lost" || ok == "order_bereft")  // FA-04 13.2
            : r.kind == 10 ? ok == "harbour_built"  // P6-02 13.1
                          : (ok == "monster_appeared" || ok == "undead_rose" || ok == "settlement_overrun" ||
                             ok == "deep_woken" || ok == "outpost_built" || ok == "mine_opened" ||
                             ok == "tower_founded" || (r.kind == 1 && ok == "divine_monster") ||
                             // P6-09a N2: a lair taken by a roaming monster.
                             (r.kind == 1 && ok == "monster_moved" && participant(r.origin_event, "lair") == r.id));
        const bool origin_ok = kind_origin && year_of(r.origin_event) == r.origin_year && names_site(r.origin_event, r.id);
        if (!origin_ok) {
            return at + "origin_event " + int_text(r.origin_event) + " is not an event of its year naming this site";
        }
        if (origin_of[static_cast<std::size_t>(r.origin_event)] < 2) {
            ++origin_of[static_cast<std::size_t>(r.origin_event)];
        }
        if (r.ended_year.has_value() != (r.ending_event != 0) || (r.ending_event != 0) != (r.ending != 0)) {
            return at + "end columns disagree";
        }
        if (r.ended_year) {
            if (*r.ended_year < r.origin_year) return at + "ended_year " + int_text(*r.ended_year) + " before origin_year";
            if (r.ending_event < 1 || r.ending_event > n_events || year_of(r.ending_event) != *r.ended_year) {
                return at + "ending_event " + int_text(r.ending_event) + " is not an event of year " +
                       int_text(*r.ended_year);
            }
        }
        // P5-08 9; FA-04: 9; P6-09a N1: 10, a lair whose monster moved on.
        if (r.ending < 0 || r.ending > 10) return at + "ending " + int_text(r.ending) + " outside 0 to 10";
        // P6-09a N3: only a lair ends with 10, by the monster_moved that names
        // it as the former lair of its monster.
        if (r.ending == 10 &&
            !(r.kind == 1 && kind_key(r.ending_event) == "monster_moved" && participant(r.ending_event, "former") == r.id &&
              participant(r.ending_event, "monster") == r.monster)) {
            return at + "ending_event " + int_text(r.ending_event) + " is not this lair's leaving";
        }
        if (r.kind == 3 && r.ending != 0 && r.ending != 4 && r.ending != 5) {
            return at + "ending " + int_text(r.ending) + " is not 0, 4 or 5 for a mine";
        }
        if (r.kind == 4 && r.ending != 0 && r.ending != 4 && r.ending != 5 && r.ending != 7) {  // P5-04a 21.4, P5-08 9
            return at + "ending " + int_text(r.ending) + " is not 0, 4, 5 or 7 for a tower";
        }
        // P5-08 9; FA-02 r2 12.2: a refuge (a kind 7 opened by a 131) may end with 7.
        const bool refuge = r.kind == 7 && kind_key(r.origin_event) == "cult_uncovered";
        if ((r.kind == 5 || r.kind == 7) && r.ending != 0 && !(refuge && r.ending == 7)) {
            return at + "ending " + int_text(r.ending) + " is not 0 for a " + (r.kind == 5 ? "shrine" : "sanctum");
        }
        if (r.kind == 8 && r.ending != 0 && r.ending != 7) {  // FA-03 12.2
            return at + "ending " + int_text(r.ending) + " is not 0 or 7 for a guild house";
        }
        if (r.kind == 9 && r.ending != 0 && r.ending != 7 && r.ending != 9) {  // FA-04 13.2
            return at + "ending " + int_text(r.ending) + " is not 0, 7 or 9 for an order seat";
        }
        if (r.kind == 10 && r.ending != 0 && r.ending != 4 && r.ending != 5) {  // P6-02 13.1
            return at + "ending " + int_text(r.ending) + " is not 0, 4 or 5 for a harbour";
        }
        if (r.kind != 9 && r.ending == 9) {
            return at + "ending 9 outside 0 to 8";  // FA-04 13.2: code 9 is an order seat's only
        }
        if (r.kind == 6 && r.ending != 0 && r.ending != 4 && r.ending != 7 && r.ending != 8) {
            return at + "ending " + int_text(r.ending) + " is not 0, 4, 7 or 8 for a temple";
        }
        if ((r.kind <= 2) && r.ending > 6 && r.ending != 10) {
            return at + "ending " + int_text(r.ending) + " outside 0 to 6";  // the message of P5-02 11.4
        }
    }
    // monster.
    for (std::size_t i = 0; i < t.monsters.size(); ++i) {
        const db::MonsterRow& r = t.monsters[i];
        const std::string at = "corrupt table 'monster': row " + int_text(r.id) + ": ";
        if (r.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + int_text(r.id) + " is not " + int_text(static_cast<std::int64_t>(i) + 1);
        }
        if (r.kind < 1 || r.kind > n_kinds) return at + "unknown kind " + int_text(r.kind);
        if (!is_entity_name(r.name)) return at + "name is not a name";
        if (r.lair_site < 1 || r.lair_site > n_sites || t.sites[static_cast<std::size_t>(r.lair_site - 1)].kind != 1 ||
            t.sites[static_cast<std::size_t>(r.lair_site - 1)].monster != r.id) {
            return at + "lair_site " + int_text(r.lair_site) + " is not a lair of this monster";
        }
        const std::string_view bk = kind_key(r.born_event);
        // P5-07 9: a kind with wake 3 is born only of its deep_woken, and a
        // deep_woken bears only such a kind.
        const bool deep = t.monster_kinds[static_cast<std::size_t>(r.kind - 1)].wake == 3;
        if (deep && !(bk == "deep_woken" && year_of(r.born_event) == r.born &&
                      participant(r.born_event, "monster") == r.id)) {
            return at + "born_event " + int_text(r.born_event) + " is not the waking of this monster";
        }
        // P5-08 9: or a divine_monster naming it, for a kind with wake 1 or 2.
        if (!deep && !((bk == "monster_appeared" || bk == "undead_rose" || bk == "divine_monster") &&
                       year_of(r.born_event) == r.born && participant(r.born_event, "monster") == r.id)) {
            return at + "born_event " + int_text(r.born_event) + " is not the appearance of this monster in year " +
                   int_text(r.born);
        }
        if (r.status < 1 || r.status > 4) return at + "status " + int_text(r.status) + " outside 1 to 4";
        const bool alive = r.status == 1 || r.status == 2;
        if (alive != !r.died.has_value() || alive != (r.death_event == 0)) return at + "end columns disagree";
        if (r.status == 3) {
            const std::string_view dk = kind_key(r.death_event);  // P5-06 9.4: or by a hero
            const bool ok3 = r.slain_by != 0 && (dk == "monster_slain" || dk == "monster_slain_by_hero") &&
                             year_of(r.death_event) == *r.died && participant(r.death_event, "monster") == r.id &&
                             participant(r.death_event, "slayer") == r.slain_by;
            if (!ok3) return at + "death_event " + int_text(r.death_event) + " is not this monster's slaying";
        } else if (r.slain_by != 0) {
            return at + "slain_by " + int_text(r.slain_by) + " of a monster not slain";
        }
        if (r.status == 4) {
            const bool ok4 = kind_key(r.death_event) == "monster_died" && year_of(r.death_event) == *r.died &&
                             participant(r.death_event, "monster") == r.id;
            if (!ok4) return at + "death_event " + int_text(r.death_event) + " is not this monster's death";
        }
        if (r.hoard < 0) return at + "hoard " + int_text(r.hoard) + " negative";
    }
    // P6-09a N5, N6: a monster's lairs in id order. Its lair_site is the
    // last; an earlier lair is ended, and one of ending 3 or 10 ends in the
    // origin year of the next (at most one open lair at any year).
    {
        std::vector<std::int64_t> last_lair(t.monsters.size() + 1, 0);
        for (const db::SiteRow& s : t.sites) {  // ascending id
            if (s.kind != 1) {
                continue;
            }
            std::int64_t& prev_id = last_lair[static_cast<std::size_t>(s.monster)];
            if (prev_id != 0) {
                const db::SiteRow& a = t.sites[static_cast<std::size_t>(prev_id - 1)];
                const bool joined = a.ended_year.has_value() &&
                                    ((a.ending == 3 || a.ending == 10) ? *a.ended_year == s.origin_year
                                                                       : *a.ended_year <= s.origin_year);
                if (!joined) {
                    return "corrupt table 'site': row " + int_text(a.id) + ": lair overlaps the next lair of monster " +
                           int_text(s.monster);
                }
            }
            prev_id = s.id;
        }
        for (const db::MonsterRow& r : t.monsters) {
            if (last_lair[static_cast<std::size_t>(r.id)] != r.lair_site) {
                return "corrupt table 'monster': row " + int_text(r.id) + ": lair_site " + int_text(r.lair_site) +
                       " is not this monster's last lair";
            }
        }
    }
    // settlement.ending (8.3).
    std::vector<std::int64_t> faded_ruin(t.settlements.size() + 1, 0);
    for (const db::EventRow& e : t.events) {
        if (kind_key(e.id) == "ruin_faded" && e.settlement >= 1 && e.settlement <= n_settlements) {
            const auto [a, b] = causes[static_cast<std::size_t>(e.id - 1)];
            if (a < b) {
                faded_ruin[static_cast<std::size_t>(e.settlement)] = t.causes[a].cause;
            }
        }
    }
    for (const db::SettlementRow& r : t.settlements) {
        std::int64_t expected = 0;
        if (r.status == 3 || r.status == 4) {
            const std::int64_t ruin =
                r.status == 3 ? r.ruin_event
                              : (r.id >= 1 && r.id <= n_settlements ? faded_ruin[static_cast<std::size_t>(r.id)] : 0);
            std::vector<std::string_view> ck;
            if (ruin >= 1 && ruin <= n_events) {
                const auto [a, b] = causes[static_cast<std::size_t>(ruin - 1)];
                for (std::size_t i = a; i < b; ++i) {
                    ck.push_back(kind_key(t.causes[i].cause));
                }
            }
            expected = settlement_ending_code(kind_key(ruin), ck);
        }
        if (r.ending != expected) {
            return "corrupt table 'settlement': row " + int_text(r.id) + ": ending " + int_text(r.ending) +
                   " is not its ruin's ending " + int_text(expected);
        }
    }
    // Events.
    for (const db::EventParticipantRow& p : t.participants) {
        const bool monster = p.entity_type == static_cast<std::int64_t>(EntityType::monster);
        const bool site = p.entity_type == static_cast<std::int64_t>(EntityType::site);
        if ((monster && (p.entity_id < 1 || p.entity_id > n_monsters)) || (site && (p.entity_id < 1 || p.entity_id > n_sites))) {
            return "corrupt table 'event': row " + int_text(p.event) + ": " + (monster ? "monster " : "site ") +
                   int_text(p.entity_id) + " has no row";
        }
    }
    for (const db::EventRow& e : t.events) {
        const std::string_view k = kind_key(e.id);
        if ((k == "monster_appeared" || k == "undead_rose" || k == "settlement_overrun" || k == "deep_woken" ||
             k == "outpost_built" || k == "monster_moved") &&  // P6-09a N2
            origin_of[static_cast<std::size_t>(e.id)] != 1) {
            return "corrupt table 'event': row " + int_text(e.id) + ": " + std::string(k) + " without its site row";
        }
        if (k == "monster_moved") {  // P6-09a N4
            const std::string at = "corrupt table 'event': row " + int_text(e.id) + ": monster_moved " + int_text(e.id);
            const std::int64_t m = participant(e.id, "monster");
            const std::int64_t to = participant(e.id, "lair");
            const std::int64_t from = participant(e.id, "former");
            const auto lair_of = [&](std::int64_t s) {
                return s >= 1 && s <= n_sites && t.sites[static_cast<std::size_t>(s - 1)].kind == 1 &&
                       t.sites[static_cast<std::size_t>(s - 1)].monster == m;
            };
            if (to == from || !lair_of(to) || !lair_of(from) ||
                t.sites[static_cast<std::size_t>(from - 1)].ending_event != e.id) {
                return at + " does not join two lairs of its monster";
            }
            const auto [a, b] = causes[static_cast<std::size_t>(e.id - 1)];
            if (b - a != 1 || kind_key(t.causes[a].cause) != "monster_driven_off" ||
                year_of(t.causes[a].cause) != e.year || participant(t.causes[a].cause, "monster") != m) {
                return at + " is not caused by its driving off";
            }
        }
    }
    std::int64_t floor_appearances = 0;  // P6-09a N8
    for (const db::EventValueRow& v : t.values) {
        if (v.event < 1 || v.event > n_events) {
            continue;
        }
        const KindDef* k = cat.find_id(t.events[static_cast<std::size_t>(v.event - 1)].kind);
        if (k != nullptr && k->value_seq("beast") == v.seq && (v.value < 1 || v.value > n_beasts)) {
            return "corrupt table 'event': row " + int_text(v.event) + ": value beast " + int_text(v.value) +
                   " is not a beast";
        }
        // P6-09a N7: the three values stored only where they apply; N8: one
        // floor appearance in a world.
        if (k != nullptr) {
            const std::string_view vk = v.seq >= 1 && static_cast<std::size_t>(v.seq) <= k->values.size()
                                            ? std::string_view(k->values[static_cast<std::size_t>(v.seq - 1)])
                                            : std::string_view();
            if (value_untold_when_zero(k->key, vk)) {
                const std::int64_t top = vk == "curse" ? 1000 : 1;
                // 0 is the absent row: the view hands the values over with
                // their missing rows filled in, so both readers accept it.
                if (v.value < 0 || v.value > top) {
                    return "corrupt table 'event': row " + int_text(v.event) + ": value " + std::string(vk) + " " +
                           int_text(v.value) + " outside 0 to " + int_text(top);
                }
                if (vk == "floor" && v.value == 1 && ++floor_appearances > 1) {
                    return "corrupt table 'event': row " + int_text(v.event) + ": a second floor appearance";
                }
            }
        }
    }
    if (std::optional<std::string> why = relation_tables_problem(t, kind_key, participant)) {
        return why;
    }
    if (std::optional<std::string> why = alliance_tables_problem(t, kind_key, participant, causes)) {
        return why;
    }
    return deep_tables_problem(t, kind_key, participant, causes);  // P5-07 9
}

// --- P5-06 9.4 ------------------------------------------------------------------------------

std::string_view figure_role_word(std::int64_t role) noexcept {
    switch (role) {
        case 1: return "ruler";
        case 2: return "claimant";
        case 3: return "general";
        case 4: return "hero";
        case 5: return "caster";
        case 6: return "champion";  // P5-08 9
        case 7: return "prophet";
        case 8: return "smith";  // P5-11 9
        case 9: return "founder";  // FA-03 13.1 item 5
        default: return "?";
    }
}

std::string_view figure_temper_word(std::int64_t temper) noexcept {
    switch (temper) {
        case 0: return "steady";
        case 1: return "warlike";
        case 2: return "peaceable";
        case 3: return "grasping";
        case 4: return "just";
        default: return "?";
    }
}

std::string figure_display_name(const db::FigureRow& row) {
    std::string out = row.name;
    if (row.regnal >= 2 && row.regnal <= 100000) {
        out += " ";
        out += roman_numeral(row.regnal);
    }
    if (!row.epithet.empty()) {
        out += " ";
        out += row.epithet;
    }
    return out;
}

namespace {

// P5-06 4.3: the grammar epithet (empty allowed for a row).
bool is_epithet_text(std::string_view text) noexcept {
    if (text.empty()) {
        return true;
    }
    if (text.front() == ' ' || text.back() == ' ') {
        return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == ' ') {
            if (text[i + 1] == ' ') {
                return false;
            }
        } else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '\'')) {
            return false;  // P5-08 (reading): a champion's epithet holds a god's name, which may hold '
        }
    }
    return true;
}

}  // namespace

std::optional<std::string> figure_tables_problem(const FigureTables& t) {
    const EventCatalogue& cat = *t.catalogue;
    const auto n_events = static_cast<std::int64_t>(t.events.size());
    const auto n_figures = static_cast<std::int64_t>(t.figures.size());
    const auto kind_key = [&](std::int64_t event) -> std::string_view {
        if (event < 1 || event > n_events) {
            return {};
        }
        const KindDef* k = cat.find_id(t.events[static_cast<std::size_t>(event - 1)].kind);
        return k != nullptr ? std::string_view(k->key) : std::string_view();
    };
    const auto year_of = [&](std::int64_t event) -> std::optional<std::int64_t> {
        if (event < 1 || event > n_events) {
            return std::nullopt;
        }
        return t.events[static_cast<std::size_t>(event - 1)].year;
    };
    std::vector<std::pair<std::size_t, std::size_t>> parts(t.events.size(), {0, 0});
    for (std::size_t i = 0; i < t.participants.size(); ++i) {
        const std::int64_t e = t.participants[i].event;
        if (e >= 1 && e <= n_events) {
            auto& r = parts[static_cast<std::size_t>(e - 1)];
            if (r.first == r.second) {
                r = {i, i};
            }
            r.second = i + 1;
        }
    }
    const auto participant = [&](std::int64_t event, std::string_view role) -> std::int64_t {
        if (event < 1 || event > n_events) {
            return 0;
        }
        const KindDef* k = cat.find_id(t.events[static_cast<std::size_t>(event - 1)].kind);
        const RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
        if (r == nullptr) {
            return 0;
        }
        const auto [a, b] = parts[static_cast<std::size_t>(event - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t.participants[i].role == r->seq) {
                return t.participants[i].entity_id;
            }
        }
        return 0;
    };
    const auto ending_of = [&t](std::int64_t civ) -> std::int64_t {
        const auto it = std::lower_bound(t.civ_ids.begin(), t.civ_ids.end(), civ);
        if (it == t.civ_ids.end() || *it != civ || t.civ_endings.size() != t.civ_ids.size()) {
            return 0;
        }
        return t.civ_endings[static_cast<std::size_t>(it - t.civ_ids.begin())];
    };
    const auto figure_of = [&](std::int64_t id) -> const db::FigureRow* {
        if (id < 1 || id > n_figures || t.figures[static_cast<std::size_t>(id - 1)].id != id) {
            return nullptr;
        }
        return &t.figures[static_cast<std::size_t>(id - 1)];
    };
    const auto n_settlements = static_cast<std::int64_t>(t.settlements.size());
    // P5-11 r3 7.8 (F28): the figures named by a bearer_corrupted.
    std::set<std::int64_t> outlaws;
    for (const db::EventRow& e : t.events) {
        if (kind_key(e.id) == "bearer_corrupted") {
            outlaws.insert(participant(e.id, "figure"));
        }
    }
    // P5-11b 8.4: the figures named by an exiled of driven 3 or 4.
    std::set<std::int64_t> driven_out;
    for (const db::EventValueRow& v : t.values) {
        if (v.event < 1 || v.event > n_events || kind_key(v.event) != "exiled" || (v.value != 3 && v.value != 4)) {
            continue;
        }
        const KindDef* ek = cat.find("exiled");
        if (ek != nullptr && v.seq == ek->value_seq("driven")) {
            driven_out.insert(participant(v.event, "figure"));
        }
    }
    // figure (F1 to F28).
    std::map<std::string, std::vector<std::int64_t>> by_name;  // earlier ids per name
    std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> last_reign;  // civ -> (reign_no, figure)
    for (std::size_t i = 0; i < t.figures.size(); ++i) {
        const db::FigureRow& r = t.figures[i];
        const std::string at = "corrupt table 'figure': row " + int_text(r.id) + ": ";
        const std::string word(figure_role_word(r.role));
        if (r.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + int_text(r.id) + " is not " + int_text(static_cast<std::int64_t>(i) + 1);
        }
        if (!is_entity_name(r.name)) return at + "name is not a name";
        if (!is_epithet_text(r.epithet)) return at + "epithet is not an epithet";
        if (r.role < 1 || r.role > 9) return at + "role " + int_text(r.role) + " outside 1 to 9";  // P5-11 9: 8 smith; FA-03: 9 founder
        const db::RaceRow* race = nullptr;
        for (const db::RaceRow& x : t.races) {
            race = x.id == r.race ? &x : race;
        }
        if (race == nullptr) return at + "unknown race " + int_text(r.race);
        if (!sorted_has(t.culture_ids, r.culture)) return at + "unknown culture " + int_text(r.culture);
        if (!sorted_has(t.civ_ids, r.civ)) return at + "unknown civilization " + int_text(r.civ);
        const std::optional<std::int64_t> start_year = year_of(r.start_event);
        if (!start_year) return at + "start_event " + int_text(r.start_event) + " is not an event";
        if (r.born > r.office_from) {
            return at + "born " + int_text(r.born) + " after office_from " + int_text(r.office_from);
        }
        if (!race->awakening_year || r.born < *race->awakening_year) {
            return at + "born " + int_text(r.born) + " before the race's awakening";
        }
        if (r.office_from > *start_year) {
            return at + "office_from " + int_text(r.office_from) + " after the year of start_event";
        }
        if (r.status < 1 || r.status > 6) return at + "status " + int_text(r.status) + " outside 1 to 6";
        const bool alive = r.status == 1 || r.status == 2;
        if (r.died.has_value() == alive || (r.death_event == 0) != alive ||
            (alive && (r.death_region != 0 || r.death_settlement != 0))) {
            return at + "end columns disagree";
        }
        if (!alive) {
            if (*r.died < r.office_from) return at + "died " + int_text(*r.died) + " before office_from";
            const std::string_view dk = kind_key(r.death_event);
            const std::optional<std::int64_t> dy = year_of(r.death_event);
            const bool own = dy && *dy == *r.died && participant(r.death_event, "figure") == r.id;
            bool ok = false;
            if (r.status == 3) ok = own && dk == "figure_died";
            if (r.status == 4) ok = own && dk == "fell_in_battle";
            if (r.status == 5) ok = own && dk == "hero_slain";
            if (r.status == 6) ok = r.death_event != 0 && r.death_event == ending_of(r.civ);
            if (!ok) return at + "death_event " + int_text(r.death_event) + " is not this figure's death";
            if (!sorted_has(t.region_ids, r.death_region)) {
                return at + "death_region " + int_text(r.death_region) + " is not a region";
            }
        }
        if (r.death_settlement != 0 &&
            (r.death_settlement < 1 || r.death_settlement > n_settlements ||
             t.settlements[static_cast<std::size_t>(r.death_settlement - 1)].id != r.death_settlement)) {
            return at + "death_settlement " + int_text(r.death_settlement) + " is not a settlement";
        }
        if ((r.reign_no >= 1) != (r.role == 1)) return at + "reign_no " + int_text(r.reign_no) + " of a " + word;
        if (r.role == 1) {
            const auto it = last_reign.find(r.civ);
            if (it != last_reign.end() && r.reign_no <= it->second.first) {
                return at + "reign_no " + int_text(r.reign_no) + " not above " + int_text(it->second.first) +
                       " of figure " + int_text(it->second.second);
            }
            last_reign[r.civ] = {r.reign_no, r.id};
        }
        if (r.regnal != 0 && (r.regnal < 2 || r.regnal > 39)) {
            return at + "regnal " + int_text(r.regnal) + " outside 0 or 2 to 39";
        }
        if (r.regnal != 0 && r.role != 1) return at + "regnal " + int_text(r.regnal) + " of a " + word;
        std::vector<std::int64_t>& earlier = by_name[r.name];
        for (const std::int64_t f : earlier) {
            const db::FigureRow& o = t.figures[static_cast<std::size_t>(f - 1)];
            if (o.role != 1 || o.civ != r.civ) {
                return at + "name repeats figure " + int_text(f);
            }
        }
        const auto k = static_cast<std::int64_t>(earlier.size());
        if ((r.regnal >= 2 && k != r.regnal - 1) || (r.regnal == 0 && k != 0)) {
            return at + "regnal " + int_text(r.regnal) + " but " + int_text(k) + " earlier bearers";
        }
        earlier.push_back(r.id);
        if (r.temper < 0 || r.temper > 4) return at + "temper " + int_text(r.temper) + " outside 0 to 4";
        if (r.temper != 0 && r.role != 1) return at + "temper " + int_text(r.temper) + " of a " + word;
        if ((r.role == 3 || r.role == 6) && (r.skill < 1 || r.skill > 1000)) {  // P5-08 7.5: a champion's skill
            return at + "skill " + int_text(r.skill) + " outside 1 to 1000";
        }
        if (r.skill != 0 && r.role != 3 && r.role != 6) return at + "skill " + int_text(r.skill) + " of a " + word;
        if (r.status == 2 && r.role != 2 && !(r.role == 4 && outlaws.count(r.id) != 0) &&
            !((r.role == 3 || r.role == 4) && driven_out.count(r.id) != 0)) {
            return at + "in exile but not a claimant";
        }
    }
    // book (K1 to K6).
    const auto n_sites = static_cast<std::int64_t>(t.sites.size());
    std::set<std::int64_t> book_events;
    // P5-08 12.6: a caster who took a tower up writes there too.
    std::set<std::pair<std::int64_t, std::int64_t>> taken_up;  // (figure, site)
    for (const db::EventRow& e : t.events) {
        if (kind_key(e.id) == "tower_taken_up") {
            taken_up.emplace(participant(e.id, "figure"), participant(e.id, "site"));
        }
    }
    for (std::size_t i = 0; i < t.books.size(); ++i) {
        const db::BookRow& r = t.books[i];
        const std::string at = "corrupt table 'book': row " + int_text(r.id) + ": ";
        if (r.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + int_text(r.id) + " is not " + int_text(static_cast<std::int64_t>(i) + 1);
        }
        if (!is_entity_name(r.title)) return at + "title is not a name";
        const db::FigureRow* author = figure_of(r.author);
        if (author == nullptr || author->role != 5) return at + "author " + int_text(r.author) + " is not a caster";
        const db::SiteRow* site =
            r.site >= 1 && r.site <= n_sites && t.sites[static_cast<std::size_t>(r.site - 1)].id == r.site
                ? &t.sites[static_cast<std::size_t>(r.site - 1)]
                : nullptr;
        if (site == nullptr || site->kind != 4 ||
            (participant(site->origin_event, "figure") != r.author && taken_up.count({r.author, r.site}) == 0)) {
            return at + "site " + int_text(r.site) + " is not the author's tower";
        }
        const std::optional<std::int64_t> ey = year_of(r.event);
        if (!(kind_key(r.event) == "book_written" && ey && *ey == r.year && participant(r.event, "figure") == r.author &&
              participant(r.event, "site") == r.site)) {
            return at + "event " + int_text(r.event) + " is not a book_written of year " + int_text(r.year) +
                   " naming the author and the site";
        }
        if (!book_events.insert(r.event).second) return at + "event " + int_text(r.event) + " has two book rows";
    }
    // relation rows of the four kinds (L1 to L9), key order.
    std::map<std::int64_t, std::vector<const db::RelationRow*>> ruled_of;  // civ -> its ruled rows
    for (const db::RelationRow& r : t.relations) {
        const bool fk = r.kind == "ruled" || r.kind == "served" || r.kind == "rival" || r.kind == "parent";
        if (!fk) {
            continue;
        }
        const std::string at = "corrupt table 'relation': row (" + int_text(r.a_type) + ", " + int_text(r.a_id) + ", " +
                               int_text(r.b_type) + ", " + int_text(r.b_id) + ", " + r.kind + ", " +
                               int_text(r.since) + "): ";
        const bool civ_b = r.kind == "ruled" || r.kind == "served";
        if (r.a_type != 6 || r.b_type != (civ_b ? 3 : 6)) {
            return at + r.kind + " with sides of types " + int_text(r.a_type) + " and " + int_text(r.b_type);
        }
        const db::FigureRow* a = figure_of(r.a_id);
        const std::string_view sk = kind_key(r.since_event);
        if (r.kind == "ruled") {
            if (a == nullptr || a->role != 1 || a->civ != r.b_id) {
                return at + "ruled a " + int_text(r.a_id) + " is not a ruler of civilization " + int_text(r.b_id);
            }
            if (r.since_event != a->start_event) {
                return at + "ruled since_event " + int_text(r.since_event) + " is not the ruler's record";
            }
            if (r.until) {
                const bool ends = (r.until_event == a->death_event && kind_key(r.until_event) == "figure_died") ||
                                  (r.until_event != 0 && r.until_event == ending_of(r.b_id));
                if (!ends) {
                    return at + "ruled until_event " + int_text(r.until_event) + " does not end the reign";
                }
            }
            ruled_of[r.b_id].push_back(&r);
        } else if (r.kind == "served") {
            const bool ok = a != nullptr && (a->role == 3 || a->role == 6) && a->civ == r.b_id &&
                            sk == "general_appointed" &&
                            participant(r.since_event, "figure") == r.a_id &&
                            participant(r.since_event, "civilization") == r.b_id;
            if (!ok) {
                return at + "served since_event " + int_text(r.since_event) + " is not a general_appointed of the pair";
            }
            if (r.until) {
                const std::string_view uk = kind_key(r.until_event);
                // Engineer's reading: search_abandoned ends a war too (P3-06 r10 20.17).
                const bool ends = uk == "peace" || uk == "war_won" || uk == "truce" || uk == "civ_conquered" ||
                                  uk == "civ_ended" || uk == "search_abandoned" ||
                                  ((uk == "fell_in_battle" || uk == "figure_died" || uk == "hero_slain" ||
                                    uk == "exiled") &&  // P5-11b 8.4: a general driven out by a deed
                                   participant(r.until_event, "figure") == r.a_id) ||
                                  (r.until_event != 0 && r.until_event == ending_of(r.b_id));
                if (!ends) {
                    return at + "served until_event " + int_text(r.until_event) + " does not end the command";
                }
            }
        } else if (r.kind == "rival") {
            const std::int64_t ru = participant(r.since_event, "ruler");
            const std::int64_t cl = participant(r.since_event, "claimant");
            const bool ok = r.a_id < r.b_id && sk == "succession_disputed" &&
                            ((ru == r.a_id && cl == r.b_id) || (ru == r.b_id && cl == r.a_id));
            if (!ok) {
                return at + "rival since_event " + int_text(r.since_event) + " is not a succession_disputed of the pair";
            }
            if (r.until) {
                const db::FigureRow* b = figure_of(r.b_id);
                const bool ends = r.until_event != 0 && ((a != nullptr && r.until_event == a->death_event) ||
                                                         (b != nullptr && r.until_event == b->death_event));
                if (!ends) {
                    return at + "rival until_event " + int_text(r.until_event) + " is not a death of the pair";
                }
            }
        } else {  // parent
            const bool ok = sk == "succession_disputed" && (participant(r.since_event, "ruler") == r.b_id ||
                                                             participant(r.since_event, "claimant") == r.b_id);
            if (!ok) {
                return at + "parent since_event " + int_text(r.since_event) + " is not a succession_disputed of the child";
            }
            if (r.until) {
                return at + "parent with an end";
            }
        }
    }
    for (auto& [civ, rows] : ruled_of) {
        std::stable_sort(rows.begin(), rows.end(),
                         [](const db::RelationRow* x, const db::RelationRow* y) { return x->since_event < y->since_event; });
        for (std::size_t i = 1; i < rows.size(); ++i) {
            const db::RelationRow& p = *rows[i - 1];
            const db::RelationRow& r = *rows[i];
            if (!p.until || r.since_event <= p.until_event) {
                const std::string at = "corrupt table 'relation': row (" + int_text(r.a_type) + ", " + int_text(r.a_id) +
                                       ", " + int_text(r.b_type) + ", " + int_text(r.b_id) + ", " + r.kind + ", " +
                                       int_text(r.since) + "): ";
                return at + "two rulers of civilization " + int_text(civ) + " at event " + int_text(r.since_event);
            }
        }
    }
    // Events (E1 to E5).
    for (const db::EventParticipantRow& p : t.participants) {
        if (p.entity_type == static_cast<std::int64_t>(EntityType::figure) && figure_of(p.entity_id) == nullptr) {
            return "corrupt table 'event': row " + int_text(p.event) + ": figure " + int_text(p.entity_id) +
                   " has no row";
        }
    }
    for (const db::EventRow& e : t.events) {
        if (kind_key(e.id) == "battle_led" && participant(e.id, "winner_general") == 0 &&
            participant(e.id, "loser_general") == 0) {
            return "corrupt table 'event': row " + int_text(e.id) + ": battle_led without a general";
        }
    }
    constexpr std::int64_t MAX = std::numeric_limits<std::int64_t>::max();
    for (const db::EventValueRow& v : t.values) {
        if (v.event < 1 || v.event > n_events) {
            continue;
        }
        const std::string_view k = kind_key(v.event);
        const KindDef* kind = cat.find(k);
        if (kind == nullptr) {
            continue;
        }
        std::string_view key;
        std::int64_t hi = 1;
        const auto is = [&](std::string_view kk, std::string_view vk) {
            if (k == kk && v.seq == kind->value_seq(vk)) {
                key = vk;
                return true;
            }
            return false;
        };
        if (is("figure_died", "how")) {
            hi = 2;
        } else if (is("hero_rose", "quiet")) {  // P5-04a 14.4: range only
            hi = t.end_year - 1;
        } else if (is("succession_disputed", "outcome") || is("exiled", "hosted") || is("general_appointed", "again") ||
                   is("tower_founded", "library")) {
            hi = 1;
        } else if (is("figure_died", "age") || is("blight", "dead") || is("monster_slain_by_hero", "hunters") ||
                   is("battle_led", "pass")) {
            hi = MAX;
        } else {
            continue;
        }
        if (v.value < 0 || v.value > hi) {
            return "corrupt table 'event': row " + int_text(v.event) + ": value " + std::string(key) + " " +
                   int_text(v.value) + " outside 0 to " + (hi == MAX ? std::string("its maximum") : int_text(hi));
        }
    }
    std::vector<std::pair<std::size_t, std::size_t>> vals(t.events.size(), {0, 0});
    for (std::size_t i = 0; i < t.values.size(); ++i) {
        const std::int64_t e = t.values[i].event;
        if (e >= 1 && e <= n_events) {
            auto& r = vals[static_cast<std::size_t>(e - 1)];
            if (r.first == r.second) {
                r = {i, i};
            }
            r.second = i + 1;
        }
    }
    const auto value_of = [&](std::int64_t event, std::string_view key) -> std::int64_t {
        const KindDef* kind = cat.find(kind_key(event));
        const std::int64_t seq = kind != nullptr ? kind->value_seq(key) : 0;
        const auto [a, b] = vals[static_cast<std::size_t>(event - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t.values[i].seq == seq) {
                return t.values[i].value;
            }
        }
        return -1;
    };
    for (const db::EventRow& e : t.events) {
        const std::string_view k = kind_key(e.id);
        if (k == "succession_disputed" && (value_of(e.id, "outcome") == 1) != (participant(e.id, "new_realm") != 0)) {
            return "corrupt table 'event': row " + int_text(e.id) + ": succession_disputed roles and values disagree";
        }
        if (k == "exiled" && (value_of(e.id, "hosted") == 1) != (participant(e.id, "host") != 0)) {
            return "corrupt table 'event': row " + int_text(e.id) + ": exiled roles and values disagree";
        }
        if (k == "book_written" && book_events.count(e.id) == 0) {
            return "corrupt table 'event': row " + int_text(e.id) + ": book_written without its book row";
        }
    }
    return std::nullopt;
}

// --- render_event (8.5) ------------------------------------------------------------------

namespace {

// P3-04 r19 22.1: the number of clause cuts ("; " or ", ") in a literal.
std::size_t clause_cuts(std::string_view literal) noexcept {
    std::size_t n = 0;
    for (std::size_t i = 0; i + 1 < literal.size(); ++i) {
        if ((literal[i] == ';' || literal[i] == ',') && literal[i + 1] == ' ') {
            ++n;
        }
    }
    return n;
}

}  // namespace

// --- P5-08 9: the pantheon's reader checks ------------------------------------------------------

std::optional<std::string> pantheon_tables_problem(const PantheonTables& t) {
    if (t.catalogue == nullptr) {
        return std::nullopt;
    }
    const EventCatalogue& cat = *t.catalogue;
    const auto n_events = static_cast<std::int64_t>(t.events.size());
    const auto kind_key = [&](std::int64_t event) -> std::string_view {
        if (event < 1 || event > n_events) {
            return {};
        }
        const KindDef* k = cat.find_id(t.events[static_cast<std::size_t>(event - 1)].kind);
        return k != nullptr ? std::string_view(k->key) : std::string_view();
    };
    const auto year_of = [&](std::int64_t event) -> std::optional<std::int64_t> {
        if (event < 1 || event > n_events) {
            return std::nullopt;
        }
        return t.events[static_cast<std::size_t>(event - 1)].year;
    };
    std::vector<std::pair<std::size_t, std::size_t>> parts(t.events.size(), {0, 0});
    for (std::size_t i = 0; i < t.participants.size(); ++i) {
        const std::int64_t e = t.participants[i].event;
        if (e >= 1 && e <= n_events) {
            auto& r = parts[static_cast<std::size_t>(e - 1)];
            if (r.first == r.second) {
                r = {i, i};
            }
            r.second = i + 1;
        }
    }
    const auto participant = [&](std::int64_t event, std::string_view role) -> std::int64_t {
        if (event < 1 || event > n_events) {
            return 0;
        }
        const KindDef* k = cat.find_id(t.events[static_cast<std::size_t>(event - 1)].kind);
        const RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
        if (r == nullptr) {
            return 0;
        }
        const auto [a, b] = parts[static_cast<std::size_t>(event - 1)];
        for (std::size_t i = a; i < b; ++i) {
            if (t.participants[i].role == r->seq) {
                return t.participants[i].entity_id;
            }
        }
        return 0;
    };
    const auto value = [&](std::int64_t event, std::string_view key) -> std::int64_t {
        if (event < 1 || event > n_events) {
            return 0;
        }
        const KindDef* k = cat.find_id(t.events[static_cast<std::size_t>(event - 1)].kind);
        const std::int64_t seq = k != nullptr ? k->value_seq(key) : 0;
        for (const db::EventValueRow& v : t.values) {  // a few rows per cult: linear is enough
            if (v.event == event && v.seq == seq) {
                return v.value;
            }
        }
        return 0;
    };
    // god.
    const auto n_races = static_cast<std::int64_t>(t.races.size());
    for (std::size_t i = 0; i < t.gods.size(); ++i) {
        const db::GodRow& g = t.gods[i];
        const std::string at = "corrupt table 'god': row " + int_text(g.id) + ": ";
        if (g.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + int_text(g.id) + " is not " + int_text(static_cast<std::int64_t>(i) + 1);
        }
        if (g.camp < 0 || g.camp > 2) return at + "camp " + int_text(g.camp) + " outside 0 to 2";
        if (g.id <= n_races) {
            const db::RaceRow& r = t.races[static_cast<std::size_t>(g.id - 1)];
            if (g.race != g.id || g.domain != 1 || g.camp != r.camp) {
                return at + "a creator with race " + int_text(g.race) + ", domain " + int_text(g.domain) +
                       " and camp " + int_text(g.camp);
            }
        } else {
            if (g.race != 0) return at + "race " + int_text(g.race) + " for a pantheon god";
            if (g.domain < 2 || g.domain > 9) return at + "domain " + int_text(g.domain) + " not 2 to 9 for a pantheon god";
        }
    }
    const auto n_gods = static_cast<std::int64_t>(t.gods.size());
    const auto n_sites = static_cast<std::int64_t>(t.sites.size());
    const auto n_figures = static_cast<std::int64_t>(t.figures.size());
    const auto site_of = [&](std::int64_t id) -> const db::SiteRow* {
        return id >= 1 && id <= n_sites ? &t.sites[static_cast<std::size_t>(id - 1)] : nullptr;
    };
    // faction.
    const auto n_factions = static_cast<std::int64_t>(t.factions.size());
    std::vector<std::int64_t> hidden_by(t.factions.size(), 0);  // cult_suppressed with hidden 1, per faction
    for (const db::EventRow& e : t.events) {
        if (kind_key(e.id) == "cult_suppressed" && value(e.id, "hidden") == 1) {
            const std::int64_t k = participant(e.id, "faction");
            if (k >= 1 && k <= n_factions) {
                hidden_by[static_cast<std::size_t>(k - 1)] += 1;
            }
        }
    }
    for (std::size_t i = 0; i < t.factions.size(); ++i) {
        const db::FactionRow& r = t.factions[i];
        const std::string at = "corrupt table 'faction': row " + int_text(r.id) + ": ";
        if (r.id != static_cast<std::int64_t>(i) + 1) {
            return at + "id " + int_text(r.id) + " is not " + int_text(static_cast<std::int64_t>(i) + 1);
        }
        if (!is_entity_name(r.name)) return at + "name is not a name";
        if (r.kind != 1) continue;  // FA-03 12.2: the cult checks apply to kind 1; G3 checks the kind
        if (r.god < 1 || r.god > n_gods) return at + "god " + int_text(r.god) + " is not a god";
        if (!sorted_has(t.civ_ids, r.civ)) return at + "unknown civilization " + int_text(r.civ);
        if (r.founder < 1 || r.founder > n_figures) return at + "founder " + int_text(r.founder) + " is not a figure";
        const db::SiteRow* seat = site_of(r.seat);
        if (seat == nullptr || seat->kind != 6 || seat->origin_event != r.founding_event) {
            return at + "seat " + int_text(r.seat) + " is not the temple of its founding";
        }
        if (kind_key(r.founding_event) != "cult_founded" || participant(r.founding_event, "faction") != r.id ||
            year_of(r.founding_event) != r.founded_year) {
            return at + "founding_event " + int_text(r.founding_event) + " is not its cult_founded";
        }
        if (r.status < 1 || r.status > 3) return at + "status " + int_text(r.status) + " outside 1 to 3";
        const bool ended = r.status == 3;
        if (ended != r.ended_year.has_value() || ended != (r.ending != 0) || ended != (r.ending_event != 0)) {
            return at + "end columns disagree";
        }
        if (ended && (r.ending < 1 || r.ending > 2)) return at + "ending " + int_text(r.ending) + " outside 1 to 2";
        if (ended && year_of(r.ending_event) != r.ended_year) {
            return at + "ending_event " + int_text(r.ending_event) + " is not of year " + int_text(*r.ended_year);
        }
        if ((r.status == 2) != (hidden_by[i] > 0)) return at + "faction " + int_text(r.id) + " hidden without a sanctum";
    }
    // site: kinds 5 to 7 (the origin kinds are checked by monster_tables_problem).
    for (const db::SiteRow& r : t.sites) {
        const std::string at = "corrupt table 'site': row " + int_text(r.id) + ": ";
        if (r.kind == 5 && participant(r.origin_event, "site") != r.id) {
            return at + "origin_event " + int_text(r.origin_event) + " is not a divine_mark naming it";
        }
        if (r.kind == 6 && participant(r.origin_event, "site") != r.id) {
            return at + "origin_event " + int_text(r.origin_event) + " is not a founding or faith naming it";
        }
        // FA-02 r2 12.2: or a cult_uncovered naming it as site with refuge 1.
        if (r.kind == 7 && participant(r.origin_event, "sanctum") != r.id &&
            !(kind_key(r.origin_event) == "cult_uncovered" && participant(r.origin_event, "site") == r.id &&
              value(r.origin_event, "refuge") == 1)) {
            return at + "origin_event " + int_text(r.origin_event) + " is not a cult_suppressed naming it as sanctum";
        }
    }
    // figure: roles 6 and 7.
    for (const db::FigureRow& r : t.figures) {
        const std::string at = "corrupt table 'figure': row " + int_text(r.id) + ": ";
        if (r.role == 6 && !(kind_key(r.start_event) == "divine_champion" && participant(r.start_event, "figure") == r.id)) {
            return at + "start_event " + int_text(r.start_event) + " is not a divine_champion naming it";
        }
        if (r.role == 7 && !(kind_key(r.start_event) == "cult_founded" && participant(r.start_event, "founder") == r.id)) {
            return at + "start_event " + int_text(r.start_event) + " is not a cult_founded naming it as founder";
        }
    }
    // Events.
    for (const db::EventRow& e : t.events) {
        const std::string_view k = kind_key(e.id);
        const std::string at = "corrupt table 'event': row " + int_text(e.id) + ": ";
        if (k == "cult_spread" || k == "cult_adopted" || k == "cult_suppressed") {
            const std::int64_t f = participant(e.id, "faction");
            if (f < 1 || f > n_factions || t.factions[static_cast<std::size_t>(f - 1)].founding_event >= e.id) {
                return at + std::string(k) + " of faction " + int_text(f) + " before its founding";
            }
        }
        if (k == "tower_abandoned") {
            const db::SiteRow* s = site_of(participant(e.id, "site"));
            if (s == nullptr || s->kind != 4 || s->ending != 7 || s->ending_event != e.id) {
                return at + "tower_abandoned does not end its tower with 7";
            }
        }
    }
    for (const db::EventValueRow& v : t.values) {
        const std::string_view k = kind_key(v.event);
        const KindDef* kind = cat.find(k);
        if (kind == nullptr || kind->id < 100 || kind->id > 110 || v.seq < 1 ||
            v.seq > static_cast<std::int64_t>(kind->values.size())) {
            continue;
        }
        const std::string& key = kind->values[static_cast<std::size_t>(v.seq - 1)];
        std::int64_t lo = 0;
        std::int64_t hi = std::numeric_limits<std::int64_t>::max();
        if (key == "effect") {
            lo = 1;
            hi = k == "divine_bless" ? 2 : 3;
        } else if (key == "telling") {
            hi = 2;
        } else if (key == "divine_script") {
            hi = 0;  // a generated world has no divine script (6.11)
        } else if (key == "profane" || key == "hidden") {
            hi = 1;
        }
        if (v.value < lo || v.value > hi) {
            return "corrupt table 'event_value': row (" + int_text(v.event) + ", " + int_text(v.seq) + "): " + key + " " +
                   int_text(v.value) + " outside " + int_text(lo) + " to " + int_text(hi);
        }
    }
    // Integration E5: every god and faction participant names a row (both
    // readers defer these participants to this function).
    for (const db::EventParticipantRow& p : t.participants) {
        const std::optional<EntityType> type = entity_type_from_code(p.entity_type);
        if (!type || (*type != EntityType::god && *type != EntityType::faction)) {
            continue;
        }
        const std::int64_t n = *type == EntityType::god ? n_gods : n_factions;
        if (p.entity_id < 1 || p.entity_id > n) {
            return "corrupt table 'event_participant': row (" + int_text(p.event) + ", " + int_text(p.seq) + "): " +
                   std::string(entity_type_key(*type)) + " " + int_text(p.entity_id) + " does not exist";
        }
    }
    return std::nullopt;
}

std::string render_event(const HistoryView& view, std::int64_t event_id) {
    return render_event_linked(view, event_id).text;
}

LinkedText render_event_linked(const HistoryView& view, std::int64_t event_id) {
    const std::string at = "render_event: event " + int_text(event_id) + ": ";
    const HistoryView::Event* e = view.event(event_id);
    if (e == nullptr) {
        fail(at + "not in the log");
    }
    const KindDef* kind = view.catalogue().find_id(e->row.kind);
    if (kind == nullptr) {
        fail(at + "kind " + int_text(e->row.kind) + " is not an event kind");
    }
    Parsed parsed = parse_template(*kind, kind->templ);
    if (parsed.problem) {
        fail(at + *parsed.problem);
    }
    const auto name_of = [&](const db::EventParticipantRow& p, Form form) -> const std::string& {
        const auto type = static_cast<EntityType>(p.entity_type);  // checked by HistoryView::load
        const std::string* s = nullptr;
        if (form == Form::plural) {
            s = view.race_plural(p.entity_id);
        } else if (form == Form::kind) {
            // P5-02 10.3; P5-11 7.6: an artifact's "a|an <noun>[ of deep iron]".
            s = type == EntityType::artifact ? view.artifact_kind_text(p.entity_id) : view.monster_noun(p.entity_id);
        } else if (form == Form::raid) {
            s = view.monster_raid_phrase(p.entity_id, event_id);  // P5-03 9.5
        } else if (form == Form::adjective) {
            s = view.race_adjective(p.entity_id);
        } else {
            s = type == EntityType::region   ? view.region_name_at_event(p.entity_id, event_id)  // r21 23.1
                : type == EntityType::figure ? view.figure_name_at_event(p.entity_id, event_id)  // P5-11a 6.2
                                             : view.name(type, p.entity_id);
        }
        if (s == nullptr) {
            fail(at + "no name for " + std::string(entity_type_key(type)) + " " + int_text(p.entity_id));
        }
        return *s;
    };
    const auto value_of = [&](const std::string& key) {
        const std::int64_t seq = kind->value_seq(key);
        return e->values[static_cast<std::size_t>(seq - 1)];  // every value present (HistoryView::load)
    };
    LinkedText linked;
    std::string& out = linked.text;
    // P4-05 4.1: a link over the bytes appended since `start`.
    const auto link_from = [&linked](std::size_t start, EntityType type, std::int64_t id) {
        const std::size_t end = linked.text.size();
        if (end > start) {
            linked.links.push_back(TextLink{static_cast<std::uint32_t>(start), static_cast<std::uint32_t>(end - start),
                                            static_cast<std::int64_t>(type), id, false});
        }
    };
    // r10 (P1-06 r3 14.7): a name's leading "The " is written "the " unless
    // the name is appended at a sentence start (offset 0 or after ". ").
    const auto append_name = [&out, &link_from](const std::string& name, EntityType type, std::int64_t id) {
        constexpr std::string_view THE = "The ";
        const std::size_t start = out.size();
        const bool sentence_start = out.empty() || (out.size() >= 2U && out.compare(out.size() - 2U, 2U, ". ") == 0);
        if (!sentence_start && name.size() >= THE.size() && name.compare(0, THE.size(), THE) == 0) {
            out += "the ";
            out.append(name, THE.size(), std::string::npos);
        } else {
            out += name;
        }
        link_from(start, type, id);
    };
    // P5-03a 7.1: {m:its}, {m:aside} and {m:where} of monster `m`.
    const auto monster_form = [&](std::int64_t m, Form form) {
        const db::MonsterKindRow* k = view.monster_kind_row(m);
        const std::string* name = view.name(EntityType::monster, m);
        if (k == nullptr || name == nullptr) {
            fail(at + "no name for monster " + int_text(m));
        }
        if (form == Form::its) {
            out += k->grouped == 1 ? "their" : "its";
            return;
        }
        if (form == Form::died) {  // P5-04a 10 item 5: wake 1 wild, 2 dead
            out += k->wake == 2 ? "crumbled to dust at last" : "died of great age";
            return;
        }
        if (form == Form::aside) {
            if (k->wake != 2) {
                out += ", ";
                out += k->noun;
                out += ",";
            }
            return;
        }
        const std::string* region = view.region_name_at_event(e->row.region, event_id);
        if (region == nullptr) {
            fail(at + "no region " + int_text(e->row.region));
        }
        if (k->wake == 2) {
            // Empty when the host is named for this place: its name ends with
            // " of " and the region's name at the event's year ("The " as
            // "the ").
            const std::string* at_year = view.region_name_at_year(e->row.region, e->row.year);
            std::string r = " of ";
            if (at_year != nullptr && at_year->compare(0, 4, "The ") == 0) {
                r += "the ";
                r.append(*at_year, 4, std::string::npos);
            } else if (at_year != nullptr) {
                r += *at_year;
            }
            if (at_year != nullptr && name->size() >= r.size() &&
                name->compare(name->size() - r.size(), r.size(), r) == 0) {
                return;
            }
        }
        out += " in ";
        append_name(*region, EntityType::region, e->row.region);
    };
    // r19 22.1: the clause of each token (a placeholder belongs to the
    // clause in which it starts), and per clause whether every number of it
    // (each {value} and each '#' of a chosen three-word form) is 1 to 9.
    std::vector<std::size_t> clause_of(parsed.tokens.size(), 0);
    std::vector<std::uint8_t> clause_words(1, 1);
    for (std::size_t i = 0; i < parsed.tokens.size(); ++i) {
        const Token& t = parsed.tokens[i];
        clause_of[i] = clause_words.size() - 1;
        if (t.type == TokenType::literal) {
            clause_words.resize(clause_words.size() + clause_cuts(t.text), 1);
            continue;
        }
        bool is_number = t.type == TokenType::value;
        std::int64_t v = 0;
        if (t.type == TokenType::value) {
            v = value_of(t.text);
        } else if (t.type == TokenType::choice && t.three) {
            v = value_of(t.text);
            const std::string& word = choice_word(t, v);
            is_number = word.find('#') != std::string::npos;
        }
        if (is_number && (v < 1 || v > 9)) {
            clause_words[clause_of[i]] = 0;
        }
    }
    const auto number_text = [&](std::size_t token, std::int64_t v) {
        return clause_words[clause_of[token]] != 0 ? sentence_value_text(v) : grouped_text(v);
    };
    for (std::size_t ti = 0; ti < parsed.tokens.size(); ++ti) {
        const Token& t = parsed.tokens[ti];
        switch (t.type) {
            case TokenType::literal: out += t.text; break;
            case TokenType::role: {
                const std::int64_t seq = kind->find_role(t.text)->seq;
                std::vector<const db::EventParticipantRow*> ps;
                for (const db::EventParticipantRow& p : e->participants) {
                    if (p.role == seq) {
                        ps.push_back(&p);
                    }
                }
                if (t.form == Form::under && (ps.empty() || ps.front()->entity_type ==
                                                               static_cast<std::int64_t>(EntityType::civilization))) {
                    // P5-06 7.9: a civilization role names the ruler recorded
                    // at the event of its first participant, else nothing.
                    const std::int64_t f =
                        ps.empty() ? 0 : view.ruler_at_event(ps.front()->entity_id, event_id);
                    if (f != 0) {
                        const std::string* n = view.figure_name_at_event(f, event_id);  // P5-11a 6.2
                        if (n == nullptr) {
                            fail(at + "no name for figure " + int_text(f));
                        }
                        out += " under ";
                        append_name(*n, EntityType::figure, f);
                    }
                    break;
                }
                if ((t.form == Form::with || t.form == Form::against || t.form == Form::under) && !ps.empty()) {
                    out += t.form == Form::with ? ", with " : (t.form == Form::under ? " under " : " against ");
                }
                if (t.form == Form::all || t.form == Form::with || t.form == Form::against || t.form == Form::under) {
                    for (std::size_t i = 0; i < ps.size(); ++i) {
                        if (i > 0) {
                            out += i + 1 == ps.size() ? " and " : ", ";
                        }
                        append_name(name_of(*ps[i], Form::name), static_cast<EntityType>(ps[i]->entity_type),
                                    ps[i]->entity_id);
                    }
                    if (t.form == Form::with && !ps.empty()) {
                        out += ",";
                    }
                } else {
                    if (ps.empty() && t.form == Form::titled) {
                        break;  // P5-11 7.6: an empty titled role renders nothing
                    }
                    if (ps.empty()) {
                        fail(at + "no participant with role '" + t.text + "'");
                    }
                    const db::EventParticipantRow& p = *ps.front();
                    if (t.form == Form::its || t.form == Form::aside || t.form == Form::where ||
                        t.form == Form::died) {
                        monster_form(p.entity_id, t.form);  // P5-03a 7.1, P5-04a 10 item 5
                    } else if (t.form == Form::name) {
                        append_name(name_of(p, t.form), static_cast<EntityType>(p.entity_type), p.entity_id);
                    } else if (t.form == Form::bare) {
                        // P5-11b 5.4: the name and regnal number, never the epithet.
                        const std::string* n = view.figure_plain_name(p.entity_id);
                        if (n == nullptr) {
                            fail(at + "no name for figure " + int_text(p.entity_id));
                        }
                        append_name(*n, EntityType::figure, p.entity_id);
                    } else if (t.form == Form::titled) {
                        // P5-08 8.2: the god's name, a space and its title.
                        append_name(name_of(p, Form::name), EntityType::god, p.entity_id);
                        const std::string* title = view.god_title(p.entity_id);
                        if (title == nullptr) {
                            fail(at + "no title for god " + int_text(p.entity_id));
                        }
                        out += " ";
                        out += *title;
                    } else if (t.form == Form::raid) {
                        out += name_of(p, t.form);  // P5-03 9.5: a phrase, no link
                    } else {
                        // Race words and monster nouns are copied as they are;
                        // the link names the race (type 1) or the monster (8).
                        const std::size_t start = out.size();
                        out += name_of(p, t.form);
                        link_from(start, static_cast<EntityType>(p.entity_type), p.entity_id);
                    }
                }
                break;
            }
            case TokenType::value: out += number_text(ti, value_of(t.text)); break;
            case TokenType::choice: {
                const std::int64_t v = value_of(t.text);
                if (!t.three) {
                    out += v == 1 ? t.word_one : t.word_other;
                    break;
                }
                // r10: w0 for 0, w1 for 1, w2 otherwise; '#' is the value.
                // P5-03 8.2: with four words, w2 for 2 and w3 otherwise.
                const std::string& word = choice_word(t, v);
                for (const char c : word) {
                    if (c == '#') {
                        out += number_text(ti, v);  // r17 21.1, r19 22.1
                    } else {
                        out += c;
                    }
                }
                break;
            }
            case TokenType::year: out += int_text(e->row.year); break;
            case TokenType::end_year: out += int_text(e->row.end_year); break;
            case TokenType::region:
            case TokenType::region_former: {
                // r21 23.1: the name in force at the event, or just before it.
                const std::int64_t at_event = t.type == TokenType::region ? event_id : event_id - 1;
                const std::string* s = view.region_name_at_event(e->row.region, at_event);
                if (s == nullptr) {
                    fail(at + "no region " + int_text(e->row.region));
                }
                append_name(*s, EntityType::region, e->row.region);
                break;
            }
            case TokenType::settlement: {
                const std::string* s = view.name(EntityType::settlement, e->row.settlement);
                if (s == nullptr) {
                    fail(at + "no settlement " + int_text(e->row.settlement));
                }
                append_name(*s, EntityType::settlement, e->row.settlement);
                break;
            }
            case TokenType::beast: {  // P5-02 10.3: copied as stored
                const std::int64_t b = value_of("beast");
                const std::string* s = view.beast_plural(b);
                if (s == nullptr) {
                    fail(at + "no beast " + int_text(b));
                }
                out += *s;
                break;
            }
            case TokenType::beast_bold: {  // P5-03 13: the phrase ((id - 1) mod n)
                const std::int64_t b = value_of("beast");
                const std::string* s = view.beast_bold_phrase(b, event_id);
                if (s == nullptr) {
                    fail(at + "no beast " + int_text(b));
                }
                out += *s;
                break;
            }
            case TokenType::book: {  // P5-06 7.9: the book row of this event
                const std::string* s = view.book_title_of_event(event_id);
                if (s == nullptr) {
                    fail(at + "no book for event " + int_text(event_id));
                }
                // A title has no link; its leading "The " is lowered as a name's.
                const bool sentence_start =
                    out.empty() || (out.size() >= 2U && out.compare(out.size() - 2U, 2U, ". ") == 0);
                if (!sentence_start && s->compare(0, 4, "The ") == 0) {
                    out += "the ";
                    out.append(*s, 4, std::string::npos);
                } else {
                    out += *s;
                }
                break;
            }
            case TokenType::causes: {
                // r12 20.2: the cwords of the causes' kinds, in ascending
                // cause id, each once; joined as {role:all} joins names.
                std::vector<const std::string*> words;
                std::vector<std::int64_t> causes = e->causes;
                std::stable_sort(causes.begin(), causes.end());
                for (const std::int64_t c : causes) {
                    const HistoryView::Event* ce = view.event(c);
                    const KindDef* ck = ce != nullptr ? view.catalogue().find_id(ce->row.kind) : nullptr;
                    if (ck == nullptr) {
                        fail(at + "cause " + int_text(c) + " is not in the log");
                    }
                    for (const auto& [key, word] : t.cause_words) {
                        if (key == ck->key) {
                            const bool listed = std::any_of(words.begin(), words.end(),
                                                            [&word](const std::string* w) { return *w == word; });
                            if (!listed) {
                                words.push_back(&word);
                            }
                            break;
                        }
                    }
                }
                if (words.empty()) {
                    break;
                }
                out += t.word_one;
                for (std::size_t i = 0; i < words.size(); ++i) {
                    if (i > 0) {
                        out += i + 1 == words.size() ? " and " : ", ";
                    }
                    out += *words[i];
                }
                out += t.word_other;
                break;
            }
        }
    }
    // P5-03 (reading): a sentence whose first byte is a lower-case letter
    // (a template that opens with a cause clause and a literal "the ", when
    // no cause has a word) starts with its capital.
    if (!out.empty() && out.front() >= 'a' && out.front() <= 'z') {
        out.front() = static_cast<char>(out.front() - 'a' + 'A');
    }
    return linked;
}

}  // namespace worldgen::history
