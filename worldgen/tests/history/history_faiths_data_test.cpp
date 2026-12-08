// Spec FA-02 (docs/specs/fa-02-faiths.md r2) test 17.2 item 1 on the data root: every field of 10.2 (both edges and
// one past them, absence giving the code default, the temper record's shape), the check pantheon_hidden with its exact
// message, the changed cult_spread_permille, occasion row 15 and the cause words of 8 and 11.2 (r2: also
// cult_uncovered), the templates of 11.2 and the three fixtures. game/data is copied once to a scratch root; each case
// edits history/pantheon.toml (the field's line replaced, or inserted after cult_return_years). Every case starts with
// FA02_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "fa_02_api.hpp"
#include "worldgen/history/data_checks.hpp"

namespace {

namespace fs = std::filesystem;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
using history_test::Load;

fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {
    static dbtest::TempDir dir("fa02-data");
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
std::string pantheon0() { return file_text(data_root() / "history" / "pantheon.toml"); }
// pantheon.toml with `key`'s line removed (line empty) or replaced by `line` (inserted after cult_return_years when
// the shipped file has no line for key).
std::string with_line(const std::string& key, const std::string& line) {
    std::istringstream in(pantheon0());
    std::string out, l;
    bool done = false;
    while (std::getline(in, l)) {
        if (l.rfind(key + " =", 0) == 0) {
            if (!line.empty()) out += line + "\n";
            done = true;
            continue;
        }
        out += l + "\n";
        if (l.rfind("cult_return_years =", 0) == 0 && !line.empty() && pantheon0().find("\n" + key + " =") == std::string::npos) {
            out += line + "\n";
            done = true;
        }
    }
    REQUIRE_MESSAGE((done || line.empty()), "cannot place " << key);
    return out;
}
struct Loaded {
    std::vector<std::string> messages;
    std::optional<wd::ContentSet> content;
};
Loaded load_with(const std::string& pantheon_text) {
    const fs::path root = scratch_root();
    write(root / "history" / "pantheon.toml", pantheon_text);
    const Load l = history_test::load_disk(root);
    Loaded out;
    const std::vector<wd::LoadError> errs = l.ok() ? wh::check_history_data(*l.content) : l.errors;
    for (const auto& e : errs) out.messages.push_back(e.message);
    if (l.ok()) out.content = *l.content;
    write(root / "history" / "pantheon.toml", pantheon0());
    return out;
}
bool any_has(const std::vector<std::string>& ms, const std::string& word) {
    for (const std::string& m : ms) {
        if (m.find(word) != std::string::npos) return true;
    }
    return false;
}
std::string rec_line(const std::string& k, const std::vector<std::int64_t>& v, const std::string& extra = "",
                     std::size_t drop = 99) {
    std::string s = k + " = { ";
    bool first = true;
    for (std::size_t j = 0; j < 5U; ++j) {
        if (j == drop) continue;
        s += (first ? "" : ", ") + fa02api::tempers()[j] + " = " + std::to_string(v[j]);
        first = false;
    }
    return s + extra + " }";
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-02 10.2: the shipped root loads; the new fields hold values in their bounds") {
    FA02_REQUIRE_INTEGRATED();
    const Loaded l = load_with(pantheon0());
    REQUIRE(l.messages == std::vector<std::string>{});
    REQUIRE(l.content.has_value());
    const fa02api::Tuning t = fa02api::tuning_of(*l.content);
    for (const fa02api::Field& f : fa02api::fields()) {
        if (f.record) continue;
        CAPTURE(f.name);
        CHECK(t.at(f.name) >= f.lo);
        CHECK(t.at(f.name) <= f.hi);
        if (t.at(f.name) != f.shipped[0]) MESSAGE("calibrated: " << f.name << " = " << t.at(f.name));
    }
    // 4: cult_spread_permille changed from 6 (to calibrate within 14.3's range 12 to 30)
    CHECK(t.at("cult_spread_permille") != fa02api::CULT_SPREAD_035);
    CHECK(t.at("cult_spread_permille") >= 12);
    CHECK(t.at("cult_spread_permille") <= 30);
}

TEST_CASE("FA-02 10.2: each int field at its bounds, one past them, and absent (its code default)") {
    FA02_REQUIRE_INTEGRATED();
    for (const fa02api::Field& f : fa02api::fields()) {
        if (f.record) continue;
        CAPTURE(f.name);
        // keep pantheon_hidden quiet: a hidden_permille above 0 with hidden_towns_max at 0 is its own case
        const auto edit = [&](std::int64_t v) {
            std::string text = with_line(f.name, f.name + " = " + std::to_string(v));
            if (f.name == "hidden_towns_max" && v == 0) {
                std::istringstream in(text);
                std::string o, l;
                while (std::getline(in, l)) o += (l.rfind("hidden_permille =", 0) == 0 ? "hidden_permille = 0" : l) + "\n";
                text = o;
            }
            return load_with(text);
        };
        CHECK(edit(f.lo).messages == std::vector<std::string>{});
        CHECK(edit(f.hi).messages == std::vector<std::string>{});
        CHECK(any_has(edit(f.lo - 1).messages, f.name));
        CHECK(any_has(edit(f.hi + 1).messages, f.name));
        if (f.name == "hidden_towns_max") continue;   // its absence (0) with the shipped hidden_permille is pantheon_hidden
        const Loaded absent = load_with(with_line(f.name, ""));
        CHECK(absent.messages == std::vector<std::string>{});
        if (absent.content) CHECK(fa02api::tuning_of(*absent.content).at(f.name) == f.code_default[0]);
    }
}

TEST_CASE("FA-02 10.2: temper_convert_permille is a temper record") {
    FA02_REQUIRE_INTEGRATED();
    const std::string k = "temper_convert_permille";
    CHECK(load_with(with_line(k, rec_line(k, {0, 4000, 0, 4000, 0}))).messages == std::vector<std::string>{});
    CHECK(any_has(load_with(with_line(k, rec_line(k, {0, 4001, 0, 0, 0}))).messages, k));
    CHECK_FALSE(load_with(with_line(k, rec_line(k, {1000, 1000, 1000, 1000, 1000}, "", 2))).messages.empty());
    CHECK_FALSE(load_with(with_line(k, rec_line(k, {1000, 1000, 1000, 1000, 1000}, ", brave = 1000"))).messages.empty());
    CHECK(load_with(with_line(k, "")).messages == std::vector<std::string>{});   // absent: every key 1000
}

TEST_CASE("FA-02 10.2: the check pantheon_hidden") {
    FA02_REQUIRE_INTEGRATED();
    std::string text = with_line("hidden_permille", "hidden_permille = 5");
    std::istringstream in(text);
    std::string o, l;
    while (std::getline(in, l)) o += (l.rfind("hidden_towns_max =", 0) == 0 ? "hidden_towns_max = 0" : l) + "\n";
    const Loaded x = load_with(o);
    CHECK(any_has(x.messages, "hidden_permille 5 needs hidden_towns_max above 0"));
    MESSAGE("pantheon_hidden: " << (x.messages.empty() ? std::string("none") : x.messages[0]));
}

TEST_CASE("FA-02 8, 11.2: occasion row 15, the cause words and the templates in the shipped data") {
    FA02_REQUIRE_INTEGRATED();
    const std::string artifacts = file_text(data_root() / "history" / "artifacts.toml");
    const std::size_t at = artifacts.find("kind = \"faith_changed\"");
    REQUIRE(at != std::string::npos);
    const std::size_t eol = artifacts.find('\n', at);
    const std::string row = artifacts.substr(at, eol - at);
    CAPTURE(row);
    CHECK(row.find("role = \"civilization\"") != std::string::npos);
    CHECK(row.find("bearer = \"site\"") != std::string::npos);
    CHECK(row.find("god_camp = \"evil\"") != std::string::npos);
    CHECK(row.find("relic = 1000") != std::string::npos);
    for (const char* c : {"arms = 0", "armour = 0", "regalia = 0", "staff = 0"}) CHECK(row.find(c) != std::string::npos);
    const bool chance_ok = row.find("chance_permille = 500") != std::string::npos ||
                           row.find("chance_permille = 800") != std::string::npos ||
                           row.find("chance_permille = 1000") != std::string::npos;   // 14.3 item 5
    CHECK(chance_ok);
    // row 15 is appended after row 14 (P5-11's cult_adopted row), so earlier rows keep their order
    CHECK(artifacts.find("kind = \"cult_adopted\"") < at);
    const std::string report = file_text(data_root() / "history" / "report.toml");
    CHECK(report.find("faith_changed=a faith embraced") != std::string::npos);   // 8
    for (const char* act : {"divine_bless", "divine_curse", "divine_champion", "divine_monster", "divine_mark"}) {
        CAPTURE(act);
        const std::size_t a = report.find(std::string("kind = \"") + act + "\"");
        REQUIRE(a != std::string::npos);
        const std::string line = report.substr(a, report.find('\n', a) - a);
        CHECK(line.find("faith_changed=a faith forsaken") != std::string::npos);
        CHECK(line.find("cult_uncovered=its faithful driven out") != std::string::npos);   // r2
    }
    for (const auto& [kid, tp] : fa02api::templates()) {
        CAPTURE(kid);
        const std::string key = kid == 106 ? "cult_spread" : kid == 129 ? "cult_hidden" : kid == 130 ? "faith_changed"
                                                                                                    : "cult_uncovered";
        const std::size_t a = report.find("kind = \"" + key + "\"");
        REQUIRE(a != std::string::npos);
        const std::string line = report.substr(a, report.find('\n', a) - a);
        CHECK(line.find("salience = " + std::to_string(fa02api::salience().at(kid))) != std::string::npos);
        // the structure is normative (placeholders and choices), the words are taste: report a difference in words
        for (const char* ph : {"{faction}", "{civilization}"}) CHECK(line.find(ph) != std::string::npos);
        if (kid == 106) CHECK(line.find("vassal_submitted=") != std::string::npos);
        if (kid == 130) {
            CHECK(line.find("{former}") != std::string::npos);
            CHECK(line.find("{overlord?") != std::string::npos);
        }
        if (kid == 131) CHECK(line.find("{refuge?") != std::string::npos);
        if (line.find(tp) == std::string::npos) MESSAGE("template words differ from 11.2: " << line);
    }
}

TEST_CASE("FA-02 17.3: the fixtures load and pass the data checks") {
    FA02_REQUIRE_INTEGRATED();
    for (const auto* c : {&fa02api::small_content(), &fa02api::forced_content(), &fa02api::zero_content()}) {
        CHECK(wh::check_history_data(*c).empty());
    }
    CHECK(fa02api::tuning_of(fa02api::zero_content()).at("cult_spread_permille") == fa02api::CULT_SPREAD_035);
    CHECK(fa02api::tuning_of(fa02api::small_content()).at("spread_step_max") == 3);
}

}  // TEST_SUITE
