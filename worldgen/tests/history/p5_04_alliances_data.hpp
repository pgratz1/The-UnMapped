#pragma once

// The data of spec P5-04 (docs/specs/p5-04-alliances-trade.md r2: 4.1, 4.2, 4.3, 8.3, 11.1) applied to the 0.25.0
// shipped listing (p3_01_history_data.hpp): three race fields after stances, the new history.alliances file, seven
// history.conflict fields after capital_captured_salience, the report entries of kinds 63 to 78, allied_battle in the
// cause words of kinds 13, 16, 31, 43 and 45 and in the renaming rule slaughter. Generated from the reference's
// listings (p3_data_reference.py ALLIANCES_RANGES_026, RACE_FIELDS_026, CONFLICT_NEW_RANGES_026, REPORT_ENTRIES_026),
// so that the C++ and the reference read the same files. Each edit is applied only when the listing does not hold
// it already (at integration the shipped listing holds them).
//
// Reading D1 (reported): 11.1's allied_battle= is placed right after the battle_at_pass= entry of each list.

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "p5_03_relations_data.hpp"

namespace p504data {

using history_data::Files;

struct Field {
    std::string_view name;
    std::int64_t lo, hi, shipped;
};
// 4.2: history.alliances, every field required, in this order; mine_forms last.
inline const std::vector<Field>& alliances_fields() {
    static const std::vector<Field> v = {
        {"ally_hops", -1, 8, 3},
        {"ally_min_disposition", -2000, 2000, -300},
        {"ally_full_disposition", -2000, 2000, 150},
        {"ally_friend_disposition", -2000, 2000, 150},
        {"ally_break_disposition", -2000, 2000, -350},
        {"allies_max", 0, 16, 3},
        {"ally_after_war_years", 0, 100000, 100},
        {"foe_years", 1, 100000, 100},
        {"fear_share", 0, 1000, 300},
        {"form_foe_permille", 0, 1000, 40},
        {"form_fear_permille", 0, 1000, 30},
        {"form_trade_permille", 0, 1000, 20},
        {"form_friend_permille", 0, 1000, 10},
        {"form_max_permille", 0, 1000, 60},
        {"bloc_share_max", 0, 1000, 500},
        {"bloc_lapse_share", 0, 1001, 700},
        {"term_years", 1, 100000, 150},
        {"refusals_to_break", 1, 100, 2},
        {"defend_permille", 0, 1000, 1000},
        {"attack_permille", 0, 1000, 500},
        {"hostility_full", 1, 2000, 500},
        {"ally_wars_max", 1, 16, 3},
        {"ally_memory", 0, 1000, 30},
        {"renew_memory", 0, 1000, 15},
        {"join_memory", 0, 1000, 30},
        {"refuse_memory", 0, 1000, 40},
        {"betray_memory", 0, 1000, 150},
        {"ally_war_memory", 0, 1000, 75},
        {"trade_hops", -1, 8, 3},
        {"trade_min_disposition", -2000, 2000, -250},
        {"trade_break_margin", 0, 2000, 100},
        {"trade_after_war_years", 0, 100000, 50},
        {"trade_permille", 0, 1000, 15},
        {"trade_max", 0, 16, 4},
        {"trade_credit_years", 1, 100000, 50},
        {"trade_memory", 0, 1000, 20},
        {"trade_ally_years", 0, 100000, 100},
        {"spoils_plunder_permille", 0, 1000, 250},
        {"spoils_floor_permille", 0, 1000, 100},
        {"spoils_cap_permille", 0, 1000, 400},
        {"spoils_grant_permille", 0, 1000, 350},
        {"spoils_warmth_permille", 0, 1000, 300},
        {"spoils_part_permille", 0, 1000, 500},
        {"spoils_need_permille", 0, 1000, 400},
        {"spoils_grant_min", 0, 1000, 100},
        {"spoils_grant_max", 0, 1000, 950},
        {"share_memory", 0, 1000, 25},
        {"withheld_memory", 0, 1000, 100},
        {"withheld_grudge", 0, 2000, 150},
        {"withheld_to_break", 1, 100, 2},
        {"mine_permille", 0, 1000, 40},
        {"mine_ore_min", 1, 100000, 1},
        {"mine_settlement_min", 0, 1000000, 200},
        {"arms_trade_permille", 0, 4000, 2000},
    };
    return v;
}
// 4.3: appended to history.conflict after capital_captured_salience.
inline const std::vector<Field>& conflict_fields() {
    static const std::vector<Field> v = {
        {"allied_strain_permille", 0, 1000, 160},
        {"ally_deterrence_permille", 0, 1000, 50},
        {"ally_effort_permille", 0, 1000, 1000},
        {"trade_strength_permille", 0, 1000, 50},
        {"trade_strength_max", 0, 16, 3},
        {"forge_strength_permille", 0, 1000, 50},
        {"arms_strength_permille", 0, 1000, 100},
    };
    return v;
}
struct RaceFields {
    std::string_view race, origin_allies;   // origin_allies as its TOML line value
    std::int64_t join, mining;
};
// 4.1
inline const std::vector<RaceFields>& race_fields() {
    static const std::vector<RaceFields> v = {
        {"elf", R"(["faerie"])", 700, 0},
        {"faerie", R"(["elf"])", 150, 0},
        {"dwarf", R"([])", 800, 1000},
        {"goblin", R"([])", 400, 0},
        {"human", R"([])", 600, 0},
        {"orc", R"([])", 600, 0},
    };
    return v;
}
inline constexpr std::string_view ALLIANCES_TOML = R"(# Alliances, trade, the dwarves' mines and arms (spec P5-04 4.2). Generator 0.26.0.
[history.alliances]
ally_hops = 3
ally_min_disposition = -300
ally_full_disposition = 150
ally_friend_disposition = 150
ally_break_disposition = -350
allies_max = 3
ally_after_war_years = 100
foe_years = 100
fear_share = 300
form_foe_permille = 40
form_fear_permille = 30
form_trade_permille = 20
form_friend_permille = 10
form_max_permille = 60
bloc_share_max = 500
bloc_lapse_share = 700
term_years = 150
refusals_to_break = 2
defend_permille = 1000
attack_permille = 500
hostility_full = 500
ally_wars_max = 3
ally_memory = 30
renew_memory = 15
join_memory = 30
refuse_memory = 40
betray_memory = 150
ally_war_memory = 75
trade_hops = 3
trade_min_disposition = -250
trade_break_margin = 100
trade_after_war_years = 50
trade_permille = 15
trade_max = 4
trade_credit_years = 50
trade_memory = 20
trade_ally_years = 100
spoils_plunder_permille = 250
spoils_floor_permille = 100
spoils_cap_permille = 400
spoils_grant_permille = 350
spoils_warmth_permille = 300
spoils_part_permille = 500
spoils_need_permille = 400
spoils_grant_min = 100
spoils_grant_max = 950
share_memory = 25
withheld_memory = 100
withheld_grudge = 150
withheld_to_break = 2
mine_permille = 40
mine_ore_min = 1
mine_settlement_min = 200
arms_trade_permille = 2000
mine_forms = ["The Mines of {settlement}", "The Delvings of {settlement}"]
# P5-04a 3.7, 4.4, 5 (generator 0.28.0), in this order.
spoils_large_share = 475
spoils_large_part_permille = 401
soured_renew_permille = 250
soured_join_permille = 500
weary_years = 50
join_weary_permille = 750
join_busy_permille = 150
join_fear_floor = 600
join_warmth_floor = 700
grasping_join_permille = 600
join_claim_permille = 500
excused_memory = 15
refuse_grudge = 80
betray_cooled_disposition = 0
betray_weak_permille = 500
)";
// 8.3: (key, salience, template) of kinds 63 to 78
inline const std::vector<std::pair<std::string, std::pair<std::int64_t, std::string>>>& report_entries() {
    static const std::vector<std::pair<std::string, std::pair<std::int64_t, std::string>>> v = {
        {"alliance_formed", {50, R"({@causes:trade_opened=long years of trade,war_declared=the outbreak of war,disposition_turned=the friendship of their peoples,civ_conquered=the fall of a realm,settlement_captured=the conquests of their foe,sacked=the sacks of their foe,region_ceded=the conquests of their foe,settlements_ceded=the conquests of their foe|After |, }{ally_a} and {ally_b} {basis?swore the alliance their peoples had kept since the gods made them|swore to stand together|made common cause|swore friendship and alliance}{foe:against}{band?, though their peoples hated one another||}.)"}},
        {"alliance_renewed", {10, R"({@causes:ally_joined_war=the war they fought together,spoils_shared=the spoils they shared,war_declared=the outbreak of a new war,trade_opened=long years of trade,disposition_turned=the friendship of their peoples,civ_conquered=the fall of a realm,settlement_captured=the conquests of their foe,sacked=the sacks of their foe,region_ceded=the conquests of their foe,settlements_ceded=the conquests of their foe|After |, }{ally_a} and {ally_b} renewed their alliance{foe:against}.)"}},
        {"alliance_lapsed", {25, R"(The alliance of {ally_a} and {ally_b} lapsed{reason?, for together they had grown too great|, its cause long past}.)"}},
        {"alliance_broken", {40, R"({@causes:ally_refused=a call to arms refused|After |, }the alliance of {ally_a} and {ally_b} was broken{reason?, their friendship having cooled|}.)"}},
        {"alliance_betrayed", {65, R"({motive?Grasping for more|Its friendship long cooled|Seeing its ally weak|Coveting its ally's land}, {betrayer}{betrayer:under} broke an alliance of {years} {years?year|years} with {betrayed}.)"}},
        {"ally_joined_war", {40, R"({ally} {side?joined the war of|came to the defence of} {partner} against {enemy}.)"}},
        {"ally_refused", {30, R"({motive?Loath to send its people to war|Weary of war|With a war of its own to fight|Fearing the strength of the foe|Grown cold toward its ally|Grasping for its own gain|Nursing a claim on its ally's land|Remembering the spoils kept from it}, {ally}{ally:under} would not take up arms for {partner} against {enemy}{count?|, and its ally did not forget it|}.)"}},
        {"ally_withdrew", {25, R"(Bled white, {ally} left the war of {partner} against {enemy}.)"}},
        {"allied_battle", {35, R"({@causes:arms_sold=new-bought arms|With |, }{winner}{winner_ally:with} defeated {loser}{loser_ally:with} {pass?in|at the pass into|at the pass into} {@region}; {loser_dead?none|one|#} of the defeated{winner_dead? fell, and none of the victors| and one of the victors fell| and # of the victors fell}.)"}},
        {"trade_opened", {20, R"({@causes:peace=the peace,war_won=the war,truce=the truce,peoples_met=the first meeting of their peoples|After |, }{partner_a} and {partner_b} opened trade.)"}},
        {"trade_broken", {15, R"({@causes:war_declared=war came,alliance_betrayed=war came|When |, }the trade between {partner_a} and {partner_b} {reason?ended|dwindled as their friendship cooled|was lost with the roads between them}.)"}},
        {"spoils_shared", {20, R"({principal}{principal:under} gave {ally} its share of the spoils of {@region}, {share?no captives|one captive|# captives}.)"}},
        {"spoils_withheld", {35, R"({principal}{principal:under} kept the spoils of {@region}, {share?no captives|one captive|# captives}, from {ally}, its ally{grievance?|, which did not forget it|, which would not forgive it}.)"}},
        {"alliance_spurned", {50, R"({reason?Still bitter|Long resentful|Outraged} that the spoils of {@region} had been kept from it{years?| the year before| # years before}, {ally} broke its alliance with {principal}.)"}},
        {"mine_opened", {20, R"({civilization} opened {site} in {@region}.)"}},
        {"arms_sold", {30, R"({seller} sold arms forged in {site} to {buyer}.)"}},
    };
    return v;
}
// 11.1: the five kinds whose cause words gain allied_battle=
inline const std::vector<std::string>& cause_kinds() {
    static const std::vector<std::string> v = {"settlement_dwindled", "settlement_abandoned", "settlement_abandoned_to", "region_renamed", "undead_rose"};
    return v;
}

// 11.1: "battle=<w>,battle_at_pass=<w>" -> "battle=<w>,battle_at_pass=<w>,allied_battle=<w>" in a template.
inline std::string with_allied_cause(std::string t) {
    const std::size_t a = t.find("battle=");
    if (a == std::string::npos || t.find("allied_battle=") != std::string::npos) return t;
    const std::size_t e1 = t.find_first_of(",|", a);
    const std::string word = t.substr(a + 7, e1 - a - 7);
    const std::string pass = "battle_at_pass=" + word;
    const std::size_t b = t.find(pass, e1);
    if (b == std::string::npos) return t;
    t.insert(b + pass.size(), ",allied_battle=" + word);
    return t;
}

// P5-06 8.2, 11.1 (0.27.0): the expectation of a shipped template over its 0.26.0 text: battle_led= after
// allied_battle=, blight= before tribute=, and {r:under} after the acting role of the six changed templates.
inline std::string with_p506_templates(std::string t) {
    t = with_allied_cause(std::move(t));
    const std::size_t a = t.find("allied_battle=");
    if (a != std::string::npos && t.find("battle_led=") == std::string::npos) {
        const std::size_t e1 = t.find_first_of(",|", a);
        const std::string word = t.substr(a + 14, e1 - a - 14);
        t.insert(e1, ",battle_led=" + word);
    }
    auto rep = [&t](const std::string& from, const std::string& to) {
        const std::size_t b = t.find(from);
        if (b != std::string::npos) t.replace(b, from.size(), to);
    };
    rep(",tribute=tribute", ",blight=blight,tribute=tribute");
    rep("{attacker} declared war on", "{attacker}{attacker:under} declared war on");
    rep("{betrayer} broke faith", "{betrayer}{betrayer:under} broke faith");
    rep("{principal} gave", "{principal}{principal:under} gave");
    rep("{principal} kept", "{principal}{principal:under} kept");
    rep("{civilization} fell to", "{civilization}{civilization:under} fell to");
    rep("{civilization} came to an end.", "{civilization}{civilization:under} came to an end.");
    // P5-04a 9.2 / 14.4 (0.28.0): a battle sentence (kinds 21 and 22) starts with the arms_sold clause
    if (t.rfind("{winner} defeated {loser} ", 0) == 0) t.insert(0, "{@causes:arms_sold=new-bought arms|With |, }");
    // P5-07 8.2 (0.29.0): hold_lost causes on three templates, the end of a realm and the refused call's wording
    if (t == "{civilization}{civilization:under} came to an end.")
        t.insert(0, "{@causes:hold_lost=the loss of its last hold to the deep|After |, }");
    if (t.find("{@region_former} became known as") != std::string::npos)
        rep(",settlement_overrun=the ravage|", ",settlement_overrun=the ravage,hold_lost=the fall of a hold to the deep|");
    if (t.find("found shelter in {settlement}") != std::string::npos)
        rep(",settlements_ceded=the cession|", ",settlements_ceded=the cession,hold_lost=the fall of their hold|");
    rep("Grasping for its own gain", "Hoping to profit by its ally's losses");
    // P5-11b 5.1, 5.2, 6.2 (0.33.0): the dark deed's wording on ten kinds
    if (t.rfind("{claimant} laid claim to ", 0) == 0) t.insert(0, "{@causes:artifact_corrupted=a dark gift|Goaded by |, }");
    rep("declared war on {defender} over {@region}.",
        "declared war on {defender} over {@region}{@causes:artifact_corrupted=goaded by a dark gift|, |}.");
    rep("{attacker} sacked {@settlement} of {defender};",
        "{attacker} sacked {@settlement} of {defender}{@causes:bearer_corrupted=and took no prisoners| |};");
    rep("Hating the {race:plural}, {civilization} drove them out",
        "{turned?Turned against|Hating} the {race:plural}, {civilization}{civilization:under} drove them out");
    // FA-01 10 F1 (0.34.0): the expulsion deed's dark clause
    rep("{turned?Turned against|Hating} the {race:plural}", "{turned?Its heart turned by a dark gift against|Hating} the {race:plural}");
    rep("Coveting its ally's land}", "Coveting its ally's land|Its heart turned by a dark gift}");
    rep("{figure}, who had claimed the throne of {civilization}, {hosted?went into exile with |fled into the wilds}",
        "{figure}, {driven?who had claimed the throne of|||the general of|the hero of} {civilization}, "
        "{driven?|||was driven out by its ruler and |was driven out by its ruler and }{hosted?went into exile with |fled into the wilds}");
    if (t.find("{winner_general:under}") != std::string::npos)
        rep("{@region}; {loser_dead?", "{@region}{@causes:bearer_corrupted=gave no quarter| and |}; {loser_dead?");
    if (t.rfind("{civilization}{civilization:under} put down {faction}", 0) == 0)
        t.insert(0, "{@causes:artifact_corrupted=a dark gift|Its heart turned by |, }");
    // FA-05 2.2 (0.42.0, integration): a battle names its orders before the casualty clause (kinds 22, 23, 71, 85);
    // P6-01 1 (0.43.0): kinds 71 and 85 (the templates with {loser_ally:with}) take ", and ... fought on the winning side"
    if (t.find(" defeated {loser}") != std::string::npos && t.find("{ordered?") == std::string::npos) {
        const std::size_t c = t.find("; {loser_dead?");
        // P6-01 1 (0.43.0): kinds 71 and 85 (the ones that name allies) take the clause without "with"
        const bool allied = t.find("{winner_ally:with}") != std::string::npos;
        if (c != std::string::npos) {
            t.insert(c, allied ? "{ordered?, and |}{order:all}{ordered? fought on the winning side|}"
                               : "{ordered?, with |}{order:all}{ordered? at its side|}");
        }
    }
    // P6-02 11.2 (0.44.0, integration): a promotion opens with the road or sea route that enriched it (kinds 7 to 9)
    if (t.rfind("{settlement}", 0) == 0 && t.find(" grew into a ") != std::string::npos)
        t.insert(0, "{@causes:road_built=trade on its road,sea_route_opened=trade by sea|With |, }");
    // P6-02 11.2: the landing and gate clauses after the victors' dead (kinds 22, 71 and 85; not 23)
    {
        const std::string fell = " and # of the victors fell}";
        const std::size_t f = t.find(fell);
        if (f != std::string::npos && t.find("{landing?") == std::string::npos &&
            t.find(" defeated {loser} at the pass into ") == std::string::npos) {
            t.insert(f + fell.size(),
                     "{landing?, having crossed the sea|}{gate?|, holding the gates of the hold|, and the delved gates "
                     "stood|, forcing the gates of the hold|, and the delved gates were broken||}");
        }
    }
    return t;
}

inline std::string entry_line(const std::string& key, std::int64_t sal, const std::string& templ) {
    return "  { kind = \"" + key + "\", salience = " + std::to_string(sal) + ", template = \"" + templ + "\" },";
}

// The 0.26.0 data of the spec over the 0.25.0 shipped listing.
inline Files files_026() {
    Files f = history_data::shipped_files();
    for (const RaceFields& r : race_fields()) {
        std::string& t = f["races/" + std::string(r.race) + ".toml"];
        if (t.find("\norigin_allies = ") != std::string::npos) continue;
        const std::size_t a = t.find("\nstances = ");
        const std::size_t b = t.find('\n', a + 1);
        t.insert(b + 1, "origin_allies = " + std::string(r.origin_allies) + "\nally_join_permille = " +
                            std::to_string(r.join) + "\nmining_permille = " + std::to_string(r.mining) + "\n");
    }
    if (f.count("history/alliances.toml") == 0U) f["history/alliances.toml"] = std::string(ALLIANCES_TOML);
    std::string& co = f["history/conflict.toml"];
    if (co.find("\nallied_strain_permille = ") == std::string::npos) {
        const std::size_t a = co.find("\ncapital_captured_salience = ");
        const std::size_t b = co.find('\n', a + 1);
        std::string add;
        for (const Field& x : conflict_fields()) add += std::string(x.name) + " = " + std::to_string(x.shipped) + "\n";
        co.insert(b + 1, add);
    }
    std::string& rep = f["history/report.toml"];
    for (const std::string& k : cause_kinds()) {
        const std::string head = "{ kind = \"" + k + "\", salience = ";
        const std::size_t a = rep.find(head);
        if (a == std::string::npos) continue;
        const std::size_t t0 = rep.find("template = \"", a) + 12;
        const std::size_t t1 = rep.find("\" }", t0);
        rep.replace(t0, t1 - t0, with_allied_cause(rep.substr(t0, t1 - t0)));
    }
    if (rep.find("\"alliance_formed\"") == std::string::npos) {
        const std::size_t end = rep.rfind("]\n");
        std::string add;
        for (const auto& [k, st] : report_entries()) add += entry_line(k, st.first, st.second) + "\n";
        rep.insert(end, add);
    }
    std::string& ren = f["history/renaming.toml"];
    const std::string old = "kinds = [\"battle\", \"battle_at_pass\"]\n";
    if (const std::size_t a = ren.find(old); a != std::string::npos) {
        ren.replace(a, old.size(), "kinds = [\"battle\", \"battle_at_pass\", \"allied_battle\"]\n");
    }
    return f;
}

}  // namespace p504data
