// Spec FA-01 (docs/specs/fa-01-vassalage.md r2) test 20.2 item 1 on the data root: every field of 13.2 (bounds at
// both edges and one past them, absence, the record shape: a missing and an extra temper key), the checks
// vassalage_disposition and vassalage_force with their exact messages, the two fields of 13.3 with figures_blight,
// and the stage check renaming_rules' new message (9.1). game/data is copied once to a scratch root; each case writes
// history/vassalage.toml whole (13.2's starting values, one field edited) or edits one line of figures.toml. The
// fixtures of 20.3 load too. Every case starts with FA01_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "fa_01_api.hpp"
#include "worldgen/history/data_checks.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/renaming.hpp"

namespace {

namespace fs = std::filesystem;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
using fa01api::Tuning;
using history_test::Load;

fs::path data_root() { return history_test::source_root() / "game" / "data"; }

const fs::path& scratch_root() {
    static dbtest::TempDir dir("fa01-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
void write(const fs::path& p, const std::string& text) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
}
// history/vassalage.toml for tuning t; `skip` drops a field; `raw` replaces a field's line.
std::string vassalage_text(const Tuning& t, const std::string& skip = "", const std::string& raw_key = "",
                           const std::string& raw = "") {
    std::string s = "[history.vassalage]\n";
    for (const std::string& k : fa01api::field_order()) {
        if (k == skip) continue;
        if (k == raw_key) {
            s += raw + "\n";
            continue;
        }
        if (t.i.count(k) != 0U) {
            s += k + " = " + std::to_string(t.i.at(k)) + "\n";
        } else {
            const fa01api::Temper& r = t.r.at(k);
            s += k + " = { ";
            for (std::size_t j = 0; j < 5U; ++j) s += (j != 0U ? ", " : "") + fa01api::tempers()[j] + " = " + std::to_string(r.v[j]);
            s += " }\n";
        }
    }
    return s;
}
// The messages of loading the scratch root with history/vassalage.toml = text (and figures.toml = figures when not
// empty), then check_history_data when the load succeeds.
std::vector<std::string> messages(const std::string& text, const std::string& figures = "") {
    const fs::path root = scratch_root();
    const std::string fig0 = file_text(data_root() / "history" / "figures.toml");
    write(root / "history" / "vassalage.toml", text);
    write(root / "history" / "figures.toml", figures.empty() ? fig0 : figures);
    const Load l = history_test::load_disk(root);
    std::vector<std::string> out;
    const std::vector<wd::LoadError> errs = l.ok() ? wh::check_history_data(*l.content) : l.errors;
    for (const auto& e : errs) out.push_back(e.message);
    return out;
}
bool any_has(const std::vector<std::string>& ms, const std::string& word) {
    for (const std::string& m : ms) {
        if (m.find(word) != std::string::npos) return true;
    }
    return false;
}
struct Bounds {
    std::int64_t lo, hi;
};
const std::map<std::string, Bounds>& int_bounds() {   // 13.2
    static const std::map<std::string, Bounds> b = {
        {"vassals_max", {0, 16}}, {"submit_permille", {0, 1000}}, {"submit_force_permille", {1, 1000}},
        {"submit_min_disposition", {-2000, 2000}}, {"submit_full_disposition", {-2000, 2000}},
        {"submit_disposition_floor", {0, 1000}}, {"submit_max_permille", {0, 1000}}, {"threat_permille", {0, 1000}},
        {"threat_force_permille", {1, 1000}}, {"tribute_years", {1, 1000}}, {"tribute_permille", {0, 1000}},
        {"call_defend_permille", {0, 1000}}, {"call_attack_permille", {0, 1000}}, {"call_weary_years", {0, 1000}},
        {"call_weary_permille", {0, 1000}}, {"call_busy_permille", {0, 1000}}, {"call_cold_floor", {0, 1000}},
        {"forfeit_permille", {0, 1000}}, {"refuse_grudge", {0, 2000}}, {"defiance_max", {0, 10}},
        {"protect_permille", {0, 1000}}, {"vassal_wars_max", {1, 16}}, {"abandoned_years", {0, 1000}},
        {"rebel_permille", {0, 1000}}, {"rebel_max_permille", {0, 1000}}, {"rebel_min_years", {0, 10000}},
        {"rebel_bar_years", {0, 10000}}, {"rebel_force_permille", {1, 4000}}, {"rebel_strength_cap", {1000, 4000}},
        {"rebel_busy_permille", {0, 4000}}, {"rebel_hate_permille", {0, 4000}}, {"rebel_abandoned_permille", {0, 4000}},
        {"weak_force_permille", {0, 4000}}, {"weak_years", {1, 10000}}, {"release_permille", {0, 1000}},
        {"release_min_years", {0, 10000}}, {"release_min_disposition", {-2000, 2000}}, {"absorb_permille", {0, 1000}},
        {"absorb_min_years", {0, 10000}}, {"absorb_force_permille", {0, 1000}}, {"absorb_min_disposition", {-2000, 2000}},
        {"submit_memory", {0, 1000}}, {"join_memory", {0, 1000}}, {"refuse_memory", {0, 1000}},
        {"rebel_memory", {0, 1000}}, {"release_memory", {0, 1000}}};
    return b;
}
// A value at the edge that keeps the two data checks quiet (the disposition pair and the force pair move together).
Tuning with_value(const std::string& k, std::int64_t v) {
    Tuning t = fa01api::starts();
    t.set(k, v);
    if (k == "submit_min_disposition") t.set("submit_full_disposition", 2000);
    if (k == "submit_full_disposition") t.set("submit_min_disposition", -2000);
    if (k == "submit_force_permille") t.set("threat_force_permille", 1);
    if (k == "threat_force_permille") t.set("submit_force_permille", 1000);
    return t;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-01 13.2: the starting values and the fixtures of 20.3 load and pass the data checks") {
    FA01_REQUIRE_INTEGRATED();
    CHECK(messages(vassalage_text(fa01api::starts())) == std::vector<std::string>{});
    for (const char* name : {"vassalage-small", "vassalage-forced", "zero"}) {
        CAPTURE(name);
        CHECK(messages(vassalage_text(fa01api::fixture(name))) == std::vector<std::string>{});
    }
    CHECK(fa01api::field_order().size() == 55U);
}

TEST_CASE("FA-01 13.2: each integer field at its bounds, one past them, and absent") {
    FA01_REQUIRE_INTEGRATED();
    for (const auto& [k, b] : int_bounds()) {
        CAPTURE(k);
        if (k == "submit_min_disposition") {
            // its upper edge needs full above it, which 2000 cannot be: lo only, and one past each end
            CHECK(messages(vassalage_text(with_value(k, b.lo))) == std::vector<std::string>{});
        } else if (k == "submit_full_disposition") {
            CHECK(messages(vassalage_text(with_value(k, b.hi))) == std::vector<std::string>{});
        } else {
            CHECK(messages(vassalage_text(with_value(k, b.lo))) == std::vector<std::string>{});
            CHECK(messages(vassalage_text(with_value(k, b.hi))) == std::vector<std::string>{});
        }
        CHECK(any_has(messages(vassalage_text(with_value(k, b.lo - 1))), k));
        CHECK(any_has(messages(vassalage_text(with_value(k, b.hi + 1))), k));
        CHECK(any_has(messages(vassalage_text(fa01api::starts(), k)), k));
    }
}

TEST_CASE("FA-01 13.2: each temper record: bounds, a missing key, an extra key, absent") {
    FA01_REQUIRE_INTEGRATED();
    for (const std::string& k : fa01api::record_fields()) {
        CAPTURE(k);
        const Tuning t = fa01api::starts();
        CHECK(messages(vassalage_text(t, "", k, k + " = { steady = 0, warlike = 4000, peaceable = 0, grasping = 4000, just = 0 }")) ==
              std::vector<std::string>{});
        CHECK(any_has(messages(vassalage_text(t, "", k, k + " = { steady = 0, warlike = 4001, peaceable = 0, grasping = 0, just = 0 }")), k));
        CHECK(any_has(messages(vassalage_text(t, "", k, k + " = { steady = -1, warlike = 0, peaceable = 0, grasping = 0, just = 0 }")), k));
        CHECK(any_has(messages(vassalage_text(t, "", k, k + " = { steady = 1000, warlike = 1000, peaceable = 1000, grasping = 1000 }")), k));
        CHECK(any_has(messages(vassalage_text(t, "", k, k + " = { steady = 1000, warlike = 1000, peaceable = 1000, grasping = 1000, just = 1000, wise = 1000 }")), k));
        CHECK(any_has(messages(vassalage_text(t, k)), k));
    }
}

TEST_CASE("FA-01 13.2: the data checks vassalage_disposition and vassalage_force (exact messages)") {
    FA01_REQUIRE_INTEGRATED();
    Tuning t = fa01api::starts();
    t.set("submit_full_disposition", -700);
    CHECK(any_has(messages(vassalage_text(t)), "submit_full_disposition -700 is not above submit_min_disposition -700"));
    t.set("submit_full_disposition", -701);
    CHECK(any_has(messages(vassalage_text(t)), "submit_full_disposition -701 is not above submit_min_disposition -700"));
    t = fa01api::starts();
    t.set("threat_force_permille", 701);
    CHECK(any_has(messages(vassalage_text(t)), "threat_force_permille 701 is above submit_force_permille 700"));
    t.set("threat_force_permille", 700);
    CHECK(messages(vassalage_text(t)) == std::vector<std::string>{});
}

TEST_CASE("FA-01 13.3: history.figures' blight fields and figures_blight") {
    FA01_REQUIRE_INTEGRATED();
    const std::string fig = file_text(data_root() / "history" / "figures.toml");
    const auto set_line = [&](const std::string& text, const std::string& key, const std::string& line) {
        std::istringstream in(text);
        std::string out, l;
        bool found = false;
        while (std::getline(in, l)) {
            if (l.rfind(key + " = ", 0) == 0 && !found) {
                found = true;
                if (!line.empty()) out += line + "\n";
                continue;
            }
            out += l + "\n";
        }
        REQUIRE_MESSAGE(found, "figures.toml has no " << key);
        return out;
    };
    const std::string v = vassalage_text(fa01api::starts());
    CHECK(messages(v, set_line(set_line(fig, "blight_strong_dead", "blight_strong_dead = 0"), "blight_great_dead",
                               "blight_great_dead = 1000000000")) == std::vector<std::string>{});
    CHECK(any_has(messages(v, set_line(fig, "blight_great_dead", "blight_great_dead = 1000000001")), "blight_great_dead"));
    CHECK(any_has(messages(v, set_line(fig, "blight_strong_dead", "blight_strong_dead = -1")), "blight_strong_dead"));
    CHECK(any_has(messages(v, set_line(fig, "blight_strong_dead", "")), "blight_strong_dead"));
    CHECK(any_has(messages(v, set_line(set_line(fig, "blight_strong_dead", "blight_strong_dead = 1001"),
                                       "blight_great_dead", "blight_great_dead = 1000")),
                  "blight_strong_dead 1001 is above blight_great_dead 1000"));
    CHECK(messages(v, set_line(set_line(fig, "blight_strong_dead", "blight_strong_dead = 1000"), "blight_great_dead",
                               "blight_great_dead = 1000")) == std::vector<std::string>{});
}

TEST_CASE("FA-01 9.1: renaming_rules refuses a rule key without a rule code") {
    FA01_REQUIRE_INTEGRATED();
    const wd::ContentSet& c = fa01api::shipped();
    const wh::EventCatalogue cat = wh::event_catalogue(c);
    wh::RenamingTuning t = wh::renaming_tuning_from(c);
    CHECK_FALSE(wh::renaming_rules_problem(t, cat).has_value());
    std::vector<std::string> keys;
    for (const auto& r : t.rules) keys.push_back(r.key);
    for (const std::string& k : keys) CHECK(std::find(fa01api::rule_keys().begin(), fa01api::rule_keys().end(), k) != fa01api::rule_keys().end());
    REQUIRE_FALSE(t.rules.empty());
    t.rules.front().key = "flood";
    const auto p = wh::renaming_rules_problem(t, cat);
    REQUIRE(p.has_value());
    CHECK(p->find("renaming rule 'flood' has no rule code") != std::string::npos);
}

}  // TEST_SUITE
