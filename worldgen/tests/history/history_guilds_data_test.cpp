// Spec FA-03 (docs/specs/fa-03-guilds.md r1) test 18.2 item 1 on the data root: every field of 10.4 (both edges and
// one past them, absence, the motive record's shape), the check guilds_spread with its message; the data kind `guild`
// of 10.2 (the six shipped definitions, each data check with its exact message: guilds_six, guilds_sides,
// guild_window, guild_founder, a form's unknown slot), the culture field `naming.guild_forms` of 10.3 and its
// fallback; the catalogue rows and templates of 11.2 in history.report; the fixtures of 10.4. game/data is copied once
// to a scratch root and each case edits one file there. Every case starts with FA03_REQUIRE_INTEGRATED().
//
// Integration: the files are assumed at game/data/history/guilds.toml (`[history.guilds]`, a field per line) and
// game/data/guilds/<key>.toml (`[guild.<key>]`, a field per line); fix guild_file() below if the engineer names them
// otherwise.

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
#include "fa_03_checks.hpp"
#include "fa_03a_api.hpp"
#include "worldgen/history/data_checks.hpp"

namespace {

namespace fs = std::filesystem;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
using history_test::Load;

fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {
    static dbtest::TempDir dir("fa03-data");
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
fs::path tuning_file() { return fs::path("history") / "guilds.toml"; }
fs::path guild_file(const std::string& key) { return fs::path("guilds") / (key + ".toml"); }
// `rel`'s text with the line of `key` replaced by `line` (removed when empty); appended at the end when absent.
std::string with_line(const fs::path& rel, const std::string& key, const std::string& line) {
    std::istringstream in(file_text(data_root() / rel));
    std::string out, l;
    bool done = false;
    while (std::getline(in, l)) {
        if (l.rfind(key + " =", 0) == 0) {
            if (!line.empty()) out += line + "\n";
            done = true;
            continue;
        }
        out += l + "\n";
    }
    if (!done && !line.empty()) out += line + "\n";
    return out;
}
struct Loaded {
    std::vector<std::string> messages;
    std::optional<wd::ContentSet> content;
};
Loaded load_with(const std::map<fs::path, std::string>& files) {
    const fs::path root = scratch_root();
    for (const auto& [rel, text] : files) write(root / rel, text);
    const Load l = history_test::load_disk(root);
    Loaded out;
    const std::vector<wd::LoadError> errs = l.ok() ? wh::check_history_data(*l.content) : l.errors;
    for (const auto& e : errs) out.messages.push_back(e.message);
    if (l.ok()) out.content = *l.content;
    for (const auto& [rel, text] : files) write(root / rel, file_text(data_root() / rel));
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
    for (std::size_t j = 0; j < 3U; ++j) {
        if (j == drop) continue;
        s += (first ? "" : ", ") + fa03api::motive_keys()[j] + " = " + std::to_string(v[j]);
        first = false;
    }
    return s + extra + " }";
}
std::string all_messages(const std::vector<std::string>& ms) {
    std::string s;
    for (const std::string& m : ms) s += "\n  " + m;
    return s;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-03 10.4: the shipped root loads; every field holds a value in its bounds") {
    FA03_REQUIRE_INTEGRATED();
    const Loaded l = load_with({});
    REQUIRE_MESSAGE(l.messages.empty(), all_messages(l.messages));
    REQUIRE(l.content.has_value());
    const fa03api::Tuning t = fa03api::tuning_of(*l.content);
    for (const fa03api::Field& f : fa03api::fields()) {
        if (f.name == "drive_permille" && fa03aapi::engine_is_038()) continue;   // FA-03a 3.1: replaced by drive_ppm
        CAPTURE(f.name);
        if (f.record) {
            const auto& xs = t.r.at(f.name);
            for (std::size_t i = 0; i < 3U; ++i) {
                CHECK(xs[i] >= f.lo);
                CHECK(xs[i] <= f.hi);
            }
            if (xs != f.shipped) MESSAGE("calibrated: " << f.name);
            continue;
        }
        CHECK(t.at(f.name) >= f.lo);
        CHECK(t.at(f.name) <= f.hi);
        if (t.at(f.name) != f.shipped[0]) MESSAGE("calibrated: " << f.name << " = " << t.at(f.name));
    }
    CHECK(t.at("enabled") == 1);
    CHECK(t.at("spread_permille") >= t.at("word_permille"));
}

TEST_CASE("FA-03 10.4: each int field at its bounds, one past them, and absent") {
    FA03_REQUIRE_INTEGRATED();
    for (const fa03api::Field& f : fa03api::fields()) {
        if (f.name == "drive_permille" && fa03aapi::engine_is_038()) continue;   // FA-03a 3.1: replaced by drive_ppm
        if (f.record) continue;
        CAPTURE(f.name);
        // keep guilds_spread quiet: word_permille follows spread_permille's low edge
        const auto edit = [&](std::int64_t v) {
            std::string text = with_line(tuning_file(), f.name, f.name + " = " + std::to_string(v));
            if (f.name == "spread_permille") {
                std::istringstream in(text);
                std::string o, l;
                while (std::getline(in, l)) o += (l.rfind("word_permille =", 0) == 0 ? "word_permille = 0" : l) + "\n";
                text = o;
            }
            if (f.name == "word_permille") {
                std::istringstream in(text);
                std::string o, l;
                while (std::getline(in, l)) o += (l.rfind("spread_permille =", 0) == 0 ? "spread_permille = 1000" : l) + "\n";
                text = o;
            }
            return load_with({{tuning_file(), text}});
        };
        CHECK(edit(f.lo).messages == std::vector<std::string>{});
        CHECK(edit(f.hi).messages == std::vector<std::string>{});
        CHECK(any_has(edit(f.lo - 1).messages, f.name));
        CHECK(any_has(edit(f.hi + 1).messages, f.name));
        // 10.4: "Every field required"
        CHECK_FALSE(load_with({{tuning_file(), with_line(tuning_file(), f.name, "")}}).messages.empty());
    }
}

TEST_CASE("FA-03 10.4: drive_motive_permille is a record {just, dark, war}") {
    FA03_REQUIRE_INTEGRATED();
    const std::string k = "drive_motive_permille";
    const auto load = [&](const std::string& line) { return load_with({{tuning_file(), with_line(tuning_file(), k, line)}}); };
    CHECK(load(rec_line(k, {0, 4000, 0})).messages == std::vector<std::string>{});
    CHECK(any_has(load(rec_line(k, {0, 4001, 0})).messages, k));
    CHECK(any_has(load(rec_line(k, {-1, 0, 0})).messages, k));
    CHECK_FALSE(load(rec_line(k, {1000, 1000, 1000}, "", 2)).messages.empty());
    CHECK_FALSE(load(rec_line(k, {1000, 1000, 1000}, ", brave = 1000")).messages.empty());
}

TEST_CASE("FA-03 10.4: the check guilds_spread") {
    FA03_REQUIRE_INTEGRATED();
    std::string text = with_line(tuning_file(), "spread_permille", "spread_permille = 1");
    std::istringstream in(text);
    std::string o, l;
    while (std::getline(in, l)) o += (l.rfind("word_permille =", 0) == 0 ? "word_permille = 2" : l) + "\n";
    const Loaded x = load_with({{tuning_file(), o}});
    CHECK(any_has(x.messages, "spread_permille 1 is below word_permille 2"));
    MESSAGE("guilds_spread: " << all_messages(x.messages));
}

TEST_CASE("FA-03 10.2: the data checks of the guild kind, with their messages") {
    FA03_REQUIRE_INTEGRATED();
    const auto one = [&](const std::string& key, const std::string& field, const std::string& line) {
        return load_with({{guild_file(key), with_line(guild_file(key), field, line)}}).messages;
    };
    // guilds_six: two definitions of order 5 (the assassins' order 6 becomes 5)
    CHECK(any_has(one("assassins", "order", "order = 5"), "guild definitions are not six with order 1 to 6"));
    // guilds_sides: three dark
    CHECK(any_has(one("company", "side", "side = \"dark\""), "guild sides are not two bright, two dark and two both"));
    // guild_window
    CHECK(any_has(one("coven", "open_permille", "open_permille = 775"),   // the calibrated late_permille (16.3)
                  "guild coven open_permille 775 is not below late_permille 775"));
    // guild_founder (an unknown word, and `recorded`, which no definition may list)
    CHECK(any_has(one("thieves", "founders", "founders = [\"exile\", \"spy\"]"), "guild thieves founder spy is unknown"));
    CHECK(any_has(one("assassins", "founders", "founders = [\"recorded\"]"), "guild assassins founder recorded is unknown"));
    // a form's unknown slot (P3-02's message through check_names_form_text)
    const auto slot = one("company", "forms", "forms = [\"The {banner} Company\"]");
    CHECK_FALSE(slot.empty());
    MESSAGE("unknown slot: " << all_messages(slot));
    // bounds of 10.2's fields
    CHECK_FALSE(one("company", "order", "order = 7").empty());
    CHECK_FALSE(one("company", "min_kind", "min_kind = 6").empty());
    CHECK_FALSE(one("company", "hidden", "hidden = 2").empty());
    CHECK_FALSE(one("company", "founders", "founders = []").empty());
    CHECK_FALSE(one("company", "founders", "founders = [\"general\", \"general\"]").empty());
    CHECK_FALSE(one("company", "emblems", "emblems = [\"A\", \"B\", \"C\"]").empty());
    CHECK_FALSE(one("company", "founder_ages", "founder_ages = \"smith\"").empty());
}

TEST_CASE("FA-03 10.2, 10.3: the shipped definitions and the culture forms") {
    FA03_REQUIRE_INTEGRATED();
    for (const auto& g : fa03api::guild_defs()) {
        CAPTURE(g.key);
        const std::string text = file_text(data_root() / guild_file(g.key));
        REQUIRE_FALSE(text.empty());
        CHECK(text.find("[guild." + g.key + "]") != std::string::npos);
        CHECK(text.find("side = \"" + g.side + "\"") != std::string::npos);
        CHECK(text.find("hidden = " + std::to_string(g.hidden)) != std::string::npos);
        CHECK(text.find("min_kind = " + std::to_string(g.min_kind)) != std::string::npos);
        CHECK(text.find("founder_ages = \"" + g.founder_ages + "\"") != std::string::npos);
        for (const std::string& e : g.emblems) {
            if (text.find("\"" + e + "\"") == std::string::npos) MESSAGE("emblem not shipped (taste): " << e);
        }
    }
    // 10.3: dwarven company and elven college; no other culture defines guild_forms (interim)
    for (const auto& [cul, forms] : fa03api::culture_forms()) {
        CAPTURE(cul);
        const std::string text = file_text(data_root() / "cultures" / (cul + ".toml"));
        CHECK(text.find("guild_forms") != std::string::npos);
        for (const auto& [key, fs_] : forms) {
            for (const std::string& f : fs_) CHECK(text.find("\"" + f + "\"") != std::string::npos);
        }
    }
    for (const char* cul : {"human", "goblin", "orcish", "faerie"}) {
        CAPTURE(cul);
        CHECK(file_text(data_root() / "cultures" / (std::string(cul) + ".toml")).find("guild_forms") == std::string::npos);
    }
}

TEST_CASE("FA-03 10.3: guild_forms with an unknown guild key or slot is refused; absent is the fallback") {
    FA03_REQUIRE_INTEGRATED();
    const fs::path cul = fs::path("cultures") / "human.toml";
    std::string text = file_text(data_root() / cul);
    const std::size_t at = text.find("cult_forms");
    REQUIRE(at != std::string::npos);
    const auto with = [&](const std::string& line) {
        std::string t = text;
        t.insert(at, line + "\n");
        return load_with({{cul, t}}).messages;
    };
    CHECK(with("guild_forms = { thieves = [\"The {emblem} Ring\"] }") == std::vector<std::string>{});
    CHECK_FALSE(with("guild_forms = { thieves = [\"The {banner} Ring\"] }").empty());
    // 10.3 says 1 to 9 forms; the loader needs a valid default for an absent key, so an empty list is accepted and
    // means the definition's forms (impl notes F-I9; integration L-G5).
    CHECK(with("guild_forms = { thieves = [] }") == std::vector<std::string>{});
    MESSAGE("guild_forms with an unknown guild key: " << all_messages(with("guild_forms = { spies = [\"The {emblem}\"] }")));
}

TEST_CASE("FA-03 11.2: the catalogue rows of kinds 132 to 135 in history.report") {
    FA03_REQUIRE_INTEGRATED();
    const std::string report = file_text(data_root() / "history" / "report.toml");
    for (const auto& [kid, key] : fa03api::new_kinds()) {
        CAPTURE(key);
        const std::size_t a = report.find("kind = \"" + key + "\"");
        REQUIRE(a != std::string::npos);
        const std::string line = report.substr(a, report.find('\n', a) - a);
        CHECK(line.find("salience = " + std::to_string((fa03aapi::engine_is_038() ? fa03aapi::salience() : fa03api::salience()).at(kid))) != std::string::npos);
        // the structure is normative (placeholders and choices), the words are taste: report a difference in words
        CHECK(line.find("{guild}") != std::string::npos);
        if (kid == 132) {
            for (const char* ph : {"{settlement}", "{civilization}", "{founder}", "{fit?", "{renegade?", "{telling?"}) {
                CHECK(line.find(ph) != std::string::npos);
            }
        }
        if (kid == 133) {
            for (const char* ph : {"{how?", "{settlement}", "{civilization}", "@causes:", "vassal_submitted="}) {
                CHECK(line.find(ph) != std::string::npos);
            }
        }
        if (kid == 134) {
            for (const char* ph : {"{motive?", "{civilization}", "{telling?"}) CHECK(line.find(ph) != std::string::npos);
        }
        if (kid == 135) {
            for (const char* ph : {"{how?", "{from_settlement}", "{settlement}", "{telling?"}) {
                CHECK(line.find(ph) != std::string::npos);
            }
        }
        if (line.find(fa03api::templates().at(kid)) == std::string::npos) MESSAGE("template words differ from 11.2: " << line);
    }
}

TEST_CASE("FA-03 10.4: the fixtures load over the shipped root and pass the data checks") {
    FA03_REQUIRE_INTEGRATED();
    for (const auto* c : {&fa03api::small_content(), &fa03api::forced_content(), &fa03api::zero_content()}) {
        CHECK(wh::check_history_data(*c).empty());
    }
    CHECK(fa03api::tuning_of(fa03api::zero_content()).at("enabled") == 0);
    CHECK(fa03api::tuning_of(fa03api::small_content()).at("found_permille") == 200);
    for (const auto& [s, w] : fa03api::windows_of(fa03api::small_content())) {
        CAPTURE(s);
        CHECK(w == std::make_pair(std::int64_t{50}, std::int64_t{300}));
    }
}

}  // TEST_SUITE
