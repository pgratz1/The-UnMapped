// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r2) 19.2 items 1 and 11 on the data root: every field of 11.3 (both
// edges, one past them, absence: every field is required), the records found_permille, founders and fate, each data
// check of 11.3 with its exact message (orders_window, orders_founder, orders_form_emblem, orders_form_god,
// orders_fate), the culture fields of 11.4 with their messages and their fallback, the shipped lists of 11.5, the
// catalogue rows and templates of 12.1 and 12.2 in history.report (the structure is normative, the words are taste:
// a difference in words is reported, reading R-T4), and the fixtures of 11.3 (their contents run now). game/data is
// copied once to a scratch root and each case edits one file there.
//
// Integration: the tuning is assumed at game/data/history/orders.toml (`[history.orders]`, a field per line) and the
// culture fields as lines `order_forms = [...]` in `[culture.<key>.naming]`; fix tuning_file() below otherwise.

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
#include "fa_04_checks.hpp"
#include "fa_04a_api.hpp"
#include "worldgen/history/data_checks.hpp"

namespace {

namespace fs = std::filesystem;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
using history_test::Load;

fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {
    static dbtest::TempDir dir("fa04-data");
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
fs::path tuning_file() { return fs::path("history") / "orders.toml"; }
fs::path culture_file(const std::string& key) { return fs::path("cultures") / (key + ".toml"); }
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
std::string all_messages(const std::vector<std::string>& ms) {
    std::string s;
    for (const std::string& m : ms) s += "\n  " + m;
    return s;
}
std::string toml_list(const std::vector<std::string>& xs) {
    std::string s = "[";
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? ", \"" : "\"") + xs[i] + "\"";
    return s + "]";
}
std::string rec_line(const std::string& k, const std::vector<std::pair<std::string, std::int64_t>>& xs) {
    std::string s = k + " = { ";
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? ", " : "") + xs[i].first + " = " + std::to_string(xs[i].second);
    return s + " }";
}
// The words of the choice `{key?...}` in a template: the '|' at its own depth plus one; 0 when absent.
std::int64_t choice_words(const std::string& t, const std::string& key) {
    const std::size_t a = t.find("{" + key + "?");
    if (a == std::string::npos) return 0;
    std::int64_t depth = 0, n = 1;
    for (std::size_t i = a; i < t.size(); ++i) {
        if (t[i] == '{') ++depth;
        if (t[i] == '}' && --depth == 0) return n;
        if (t[i] == '|' && depth == 1) ++n;
    }
    return -1;
}
// A string list of the culture definition `key`'s naming record (empty when absent).
std::vector<std::string> culture_list(const wd::ContentSet& c, const std::string& key, const std::string& field) {
    std::vector<std::string> out;
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "culture") continue;
        for (const wd::Definition& d : k.definitions) {
            if (d.id != key) continue;
            const wd::Value* nm = d.record.find("naming");
            if (nm == nullptr) continue;
            const wd::Value* v = nm->as_record().find(field);
            if (v == nullptr) continue;
            for (const wd::Value& x : v->as_array()) out.push_back(x.as_string());
        }
    }
    return out;
}
const wd::Record* orders_record(const wd::ContentSet& c) {
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "history") continue;
        for (const wd::Definition& d : k.definitions) {
            if (d.id == "orders") return &d.record;
        }
    }
    return nullptr;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-04 11.3: the fixtures hold the spec's edits (run now)") {
    const fa04api::Tuning s = fa04api::fixture("orders-small");
    CHECK(s.at("open_permille") == 50);
    CHECK(s.at("close_permille") == 900);
    CHECK(s.at("great_war_battles") == 1);
    CHECK(s.at("great_war_years") == 1);
    CHECK(s.at("master_permille") == 500);
    CHECK(s.at("chapter_permille") == 300);
    CHECK(s.at("world_orders_max") == 12);   // P6-01 4.2: 24 -> 12 (the range is 1 to 12 at 0.43.0)
    for (const std::string& c : fa04api::charges()) CHECK(s.rec("found_permille", c) == 500);
    const fa04api::Tuning f = fa04api::fixture("orders-forced");
    for (const std::string& c : fa04api::charges()) CHECK(f.rec("found_permille", c) == 1000);
    CHECK(f.rec("fate", "watch") == 1000);
    CHECK(f.rec("fate", "exile") == 1000);
    CHECK(f.rec("fate", "end") == 1);
    CHECK(f.at("master_permille") == 500);
    const fa04api::Tuning z = fa04api::fixture("zero");
    CHECK(z.at("enabled") == 0);
    CHECK(z.i.size() == 1U);
    CHECK(z.r.empty());
    // each fixture over the shipped values passes 11.3's checks (the reference port)
    for (const char* name : {"orders-small", "orders-forced", "zero"}) {
        CAPTURE(name);
        fa04_f::OT t = fa04_f::shipped_ot();
        const fa04api::Tuning x = fa04api::full_tuning(name);
        for (const auto& [k, v] : x.i) t.i[k] = v;
        for (const auto& [k, xs] : x.r) {
            for (const auto& [a, b] : xs) t.rec[k][a] = b;
        }
        CHECK(fa04_f::tuning_messages(t) == std::vector<std::string>{});
    }
}

TEST_CASE("FA-04 11.3: the shipped root loads; history.orders holds every field in its bounds") {
    FA04_REQUIRE_INTEGRATED();
    const Loaded l = load_with({});
    REQUIRE_MESSAGE(l.messages.empty(), all_messages(l.messages));
    REQUIRE(l.content.has_value());
    const wd::Record* r = orders_record(*l.content);
    REQUIRE(r != nullptr);
    const fa04api::Tuning t = fa04api::tuning_of(*l.content);
    for (const fa04api::IntField& f : fa04api::int_fields()) {
        CAPTURE(f.name);
        CHECK(r->find(f.name) != nullptr);
        CHECK(t.at(f.name) >= f.lo);
        CHECK(t.at(f.name) <= f.hi);
    }
    CHECK(t.at("open_permille") == 200);   // Q-FA-04-5: the windows are not tuned
    CHECK(t.at("close_permille") == 800);
    for (const char* k : {"found_permille", "founders", "fate", "emblems", "default_forms", "default_holy_forms",
                          "default_seat_forms"}) {
        CAPTURE(k);
        CHECK(r->find(k) != nullptr);
    }
}

TEST_CASE("FA-04 11.3: each int field at its bounds, one past them, and absent (every field is required)") {
    FA04_REQUIRE_INTEGRATED();
    for (const fa04api::IntField& f : fa04api::int_fields()) {
        CAPTURE(f.name);
        const auto edit = [&](std::int64_t v) {
            return load_with({{tuning_file(), with_line(tuning_file(), f.name, f.name + " = " + std::to_string(v))}});
        };
        // the window's own edges would trip orders_window: checked by the window case
        if (f.name != "open_permille" && f.name != "close_permille") {
            CHECK_MESSAGE(edit(f.lo).messages.empty(), all_messages(edit(f.lo).messages));
            CHECK_MESSAGE(edit(f.hi).messages.empty(), all_messages(edit(f.hi).messages));
        }
        CHECK(any_has(edit(f.lo - 1).messages, f.name));
        CHECK(any_has(edit(f.hi + 1).messages, f.name));
        CHECK_FALSE(load_with({{tuning_file(), with_line(tuning_file(), f.name, "")}}).messages.empty());
    }
}

TEST_CASE("FA-04 11.3: the records found_permille, fate and founders, and the lists") {
    FA04_REQUIRE_INTEGRATED();
    std::vector<std::pair<std::string, std::int64_t>> fp;
    for (const std::string& c : fa04api::charges()) fp.emplace_back(c, 1000);
    CHECK(load_with({{tuning_file(), with_line(tuning_file(), "found_permille", rec_line("found_permille", fp))}}).messages.empty());
    fp.back().second = 1001;
    CHECK(any_has(load_with({{tuning_file(), with_line(tuning_file(), "found_permille", rec_line("found_permille", fp))}}).messages,
                  "found_permille"));
    fp.pop_back();
    CHECK(any_has(load_with({{tuning_file(), with_line(tuning_file(), "found_permille", rec_line("found_permille", fp))}}).messages,
                  "found_permille"));
    CHECK(any_has(load_with({{tuning_file(), with_line(tuning_file(), "fate", rec_line("fate", {{"watch", 1}, {"exile", 1}}))}}).messages,
                  "fate"));
    CHECK(any_has(load_with({{tuning_file(), with_line(tuning_file(), "fate", rec_line("fate", {{"watch", 1001}, {"exile", 1}, {"end", 1}}))}}).messages,
                  "fate"));
    CHECK(any_has(load_with({{tuning_file(), with_line(tuning_file(), "default_forms", "default_forms = []")}}).messages,
                  "default_forms"));
    std::vector<std::string> ten(10, "The Order of the {emblem}");
    CHECK(any_has(load_with({{tuning_file(), with_line(tuning_file(), "default_forms", "default_forms = " + toml_list(ten))}}).messages,
                  "default_forms"));
}

TEST_CASE("FA-04 11.3: the data checks with their exact messages") {
    FA04_REQUIRE_INTEGRATED();
    const auto has = [](const Loaded& l, const std::string& m) {
        CAPTURE(m);
        CHECK_MESSAGE(any_has(l.messages, m), all_messages(l.messages));
    };
    {
        std::string t = with_line(tuning_file(), "open_permille", "open_permille = 800");
        has(load_with({{tuning_file(), t}}), "orders open_permille 800 is not below close_permille 800");
    }
    has(load_with({{tuning_file(), with_line(tuning_file(), "default_forms", "default_forms = [\"The Order\"]")}}),
        "orders default form \"The Order\" has no {emblem}");
    has(load_with({{tuning_file(), with_line(tuning_file(), "default_seat_forms", "default_seat_forms = [\"Keep\"]")}}),
        "orders default form \"Keep\" has no {emblem}");
    has(load_with({{tuning_file(), with_line(tuning_file(), "default_holy_forms", "default_holy_forms = [\"The Order\"]")}}),
        "orders default holy form \"The Order\" has no {god}");
    has(load_with({{tuning_file(), with_line(tuning_file(), "fate", "fate = { watch = 1, exile = 1, end = 0 }")}}),
        "orders fate end is 0");
    // O-R6: with the orders off, fate end 0 is accepted
    {
        std::string t = with_line(tuning_file(), "fate", "fate = { watch = 1, exile = 1, end = 0 }");
        std::istringstream in(t);
        std::string o, l;
        while (std::getline(in, l)) o += (l.rfind("enabled =", 0) == 0 ? "enabled = 0" : l) + "\n";
        CHECK_FALSE(any_has(load_with({{tuning_file(), o}}).messages, "orders fate end is 0"));
    }
    // orders_founder: an unknown word and a repeated one (11.3: "also for a repeated word")
    const std::string fl = file_text(data_root() / tuning_file());
    for (const auto& [bad, msg] : std::vector<std::pair<std::string, std::string>>{
             {"\"king\"", "orders founders relic word king is unknown"},
             {"\"ruler\", \"ruler\"", "orders founders relic word ruler is unknown"}}) {
        const std::size_t a = fl.find("relic = [", fl.find("founders"));
        if (a == std::string::npos) {
            MESSAGE("founders is not written as an inline record with `relic = [...]`: orders_founder not edited");
            break;
        }
        std::string t = fl;
        t.replace(a, t.find(']', a) - a + 1, "relic = [" + bad + "]");
        has(load_with({{tuning_file(), t}}), msg);
    }
}

TEST_CASE("FA-04 11.3, 11.5 r2: the hunt fields (found_permille.hunt, founders.hunt, emblems.hunt) and their checks") {
    FA04_REQUIRE_INTEGRATED();
    const Loaded l = load_with({});
    REQUIRE_MESSAGE(l.messages.empty(), all_messages(l.messages));
    REQUIRE(l.content.has_value());
    const wd::Record* r = orders_record(*l.content);
    REQUIRE(r != nullptr);
    const wd::Value* fp = r->find("found_permille");
    REQUIRE(fp != nullptr);
    REQUIRE(fp->as_record().find("hunt") != nullptr);
    const std::int64_t hunt = fp->as_record().get_int("hunt");
    CHECK(hunt >= 0);
    CHECK(hunt <= 1000);
    if (hunt != fa04api::found_permille_shipped().at("hunt")) MESSAGE("found_permille.hunt " << hunt << " (interim 900, to calibrate)");
    const auto words = [&](const char* table, const char* charge) {
        std::vector<std::string> out;
        const wd::Value* t = r->find(table);
        if (t == nullptr) return out;
        const wd::Value* v = t->as_record().find(charge);
        if (v == nullptr) return out;
        for (const wd::Value& x : v->as_array()) out.push_back(x.as_string());
        return out;
    };
    const std::vector<std::string> fh = words("founders", "hunt");
    CHECK(!fh.empty());
    CHECK(fh.size() <= 2U);
    for (const std::string& w : fh) CHECK((w == "hero" || w == "champion"));
    CHECK(words("emblems", "hunt") == fa04api::emblems().at("hunt"));
    // the checks: `ruler` refused in founders.hunt (11.3 r2), a repeated word, no `hunt` in found_permille, founders or
    // emblems
    const auto has = [](const Loaded& x, const std::string& m) {
        CAPTURE(m);
        CHECK_MESSAGE(any_has(x.messages, m), all_messages(x.messages));
    };
    const std::string fl = file_text(data_root() / tuning_file());
    const std::size_t fo = fl.find("founders");
    const std::size_t a = fo == std::string::npos ? std::string::npos : fl.find("hunt = [", fo);
    if (a == std::string::npos) {
        MESSAGE("founders is not written with a line `hunt = [...]` after `founders`: founders.hunt not edited");
    } else {
        for (const auto& [bad, msg] : std::vector<std::pair<std::string, std::string>>{
                 {"\"ruler\"", "orders founders hunt word ruler is unknown"},
                 {"\"hero\", \"ruler\"", "orders founders hunt word ruler is unknown"},
                 {"\"hero\", \"hero\"", "orders founders hunt word hero is unknown"}}) {
            std::string t = fl;
            t.replace(a, t.find(']', a) - a + 1, "hunt = [" + bad + "]");
            has(load_with({{tuning_file(), t}}), msg);
        }
        std::string t = fl;
        t.erase(a, t.find('\n', a) - a + 1);
        CHECK_FALSE(load_with({{tuning_file(), t}}).messages.empty());   // founders without hunt
    }
    std::vector<std::pair<std::string, std::int64_t>> no_hunt;
    for (const std::string& c : fa04api::charges()) {
        if (c != "hunt") no_hunt.emplace_back(c, 500);
    }
    CHECK(any_has(load_with({{tuning_file(), with_line(tuning_file(), "found_permille", rec_line("found_permille", no_hunt))}}).messages,
                  "found_permille"));
    const std::size_t eo = fl.find("emblems");
    const std::size_t ea = eo == std::string::npos ? std::string::npos : fl.find("hunt = [", eo);
    if (ea != std::string::npos) {
        std::string t = fl;
        t.erase(ea, t.find('\n', ea) - ea + 1);
        CHECK_FALSE(load_with({{tuning_file(), t}}).messages.empty());   // emblems without hunt
    }
}

TEST_CASE("FA-04 11.4, 11.5: the culture fields, their checks and their fallback; the shipped lists") {
    FA04_REQUIRE_INTEGRATED();
    const Loaded l = load_with({});
    REQUIRE(l.content.has_value());
    for (const auto& [ck, f] : fa04api::culture_forms()) {
        CAPTURE(ck);
        CHECK(culture_list(*l.content, ck, "order_forms") == f.order_forms);
        CHECK(culture_list(*l.content, ck, "order_holy_forms") == f.order_holy_forms);
        CHECK(culture_list(*l.content, ck, "order_seat_forms") == f.order_seat_forms);
    }
    const fs::path hum = culture_file("human");
    const auto has = [](const Loaded& x, const std::string& m) {
        CAPTURE(m);
        CHECK_MESSAGE(any_has(x.messages, m), all_messages(x.messages));
    };
    has(load_with({{hum, with_line(hum, "order_forms", "order_forms = [\"The Knights\"]")}}),
        "culture human order form \"The Knights\" has no {emblem}");
    has(load_with({{hum, with_line(hum, "order_holy_forms", "order_holy_forms = [\"The Knights\"]")}}),
        "culture human order holy form \"The Knights\" has no {god}");
    has(load_with({{hum, with_line(hum, "order_seat_forms", "order_seat_forms = [\"Keep\"]")}}),
        "culture human order seat form \"Keep\" has no {emblem}");
    // absent or empty: the tuning's defaults (accepted)
    CHECK(load_with({{hum, with_line(hum, "order_forms", "")}}).messages.empty());
    CHECK(load_with({{hum, with_line(hum, "order_forms", "order_forms = []")}}).messages.empty());
}

TEST_CASE("FA-04 12.1, 12.2: the catalogue rows of kinds 136 to 141 in history.report") {
    FA04_REQUIRE_INTEGRATED();
    const std::string report = file_text(data_root() / "history" / "report.toml");
    for (const auto& [kid, key] : fa04api::new_kinds()) {
        CAPTURE(key);
        const std::size_t a = report.find("kind = \"" + key + "\"");
        REQUIRE(a != std::string::npos);
        const std::string line = report.substr(a, report.find('\n', a) - a);
        CHECK(line.find("salience = " + std::to_string(fa04api::salience().at(kid)) + ",") != std::string::npos);
        for (const auto& [vk, n] : fa04aapi::structure().at(kid)) {   // FA-04a integration: 0.41.0's rows
            CAPTURE(vk);
            if (kid == 137 && vk == "at_seat") {   // FA-05 5.1 (integration): the at_seat choice became clause's
                CHECK(choice_words(line, "clause") == 4);
                continue;
            }
            CHECK(choice_words(line, vk) == n);
        }
        for (const std::string& ph : fa04aapi::placeholders().at(kid)) {
            CAPTURE(ph);
            CHECK(line.find(ph) != std::string::npos);
        }
        if (line.find(fa04aapi::templates().at(kid)) == std::string::npos &&
            line.find(fa04api::templates_spec().at(kid)) == std::string::npos) {
            MESSAGE("template words differ from 12.2 and from reading R-T4: " << line);
        }
    }
}

TEST_CASE("FA-04 12.1, 11.1: a generated world's catalogue rows of 136 to 141 and the stream count") {
    FA04_REQUIRE_INTEGRATED();
    const std::string path = fa04api::generated(0, 512, fa04api::shipped(), "shipped");
    const fa04_check::World w = fa04_check::rows_of(path);
    for (const fa04api::KindDef& k : fa04aapi::kind_defs()) {   // FA-04a integration: 7.2's values and role
        CAPTURE(k.key);
        REQUIRE(w.x.w.kid.count(k.key) == 1U);
        CHECK(w.x.w.kid.at(k.key) == k.id);
        const auto& rs = w.x.w.role_seq.at(k.id);
        CHECK(rs.size() == k.roles.size());
        for (std::size_t i = 0; i < k.roles.size(); ++i) {
            CAPTURE(k.roles[i].role);
            REQUIRE(rs.count(k.roles[i].role) == 1U);
            CHECK(rs.at(k.roles[i].role) == static_cast<std::int64_t>(i) + 1);
        }
        const auto vs = w.x.w.value_seq.count(k.id) != 0U ? w.x.w.value_seq.at(k.id) : std::map<std::string, std::int64_t>{};
        // FA-05 12 (integration): 137 gains `clause`, appended after FA-04a's values
        CHECK(vs.size() == k.values.size() + (k.key == "order_fought" && vs.count("clause") != 0U ? 1U : 0U));
        for (std::size_t i = 0; i < k.values.size(); ++i) {
            CAPTURE(k.values[i].key);
            REQUIRE(vs.count(k.values[i].key) == 1U);
            CHECK(vs.at(k.values[i].key) == static_cast<std::int64_t>(i) + 1);
        }
    }
    CHECK(static_cast<std::int64_t>(w.x.w.kid.size()) == fa04api::KINDS_SPEC);
}

TEST_CASE("FA-04 11.3: the fixtures load over the shipped root and pass the data checks") {
    FA04_REQUIRE_INTEGRATED();
    for (const auto* c : {&fa04api::small_content(), &fa04api::forced_content(), &fa04api::zero_content()}) {
        CHECK(wh::check_history_data(*c).empty());
    }
    CHECK(fa04api::tuning_of(fa04api::zero_content()).at("enabled") == 0);
    CHECK(fa04api::tuning_of(fa04api::small_content()).rec("found_permille", "horror") == 500);
    CHECK(fa04api::tuning_of(fa04api::forced_content()).rec("fate", "end") == 1);
}

}  // TEST_SUITE
