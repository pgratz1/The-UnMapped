// P6-07a rock character (docs/specs/p6-07a-rock-character.md r1), 18.1 `worldgen-tests-rock`: the data of 8 and the
// data check `rock_shares`, the schema-29 refusal of 28 (9.1), the meta keys (9.3), the reader checks RK0 to RK6 on
// corrupt copies of a rock-small world through RockIndex::load with the exact first error (11), RockIndex's queries
// (10), the world report v12 (13) and both composites (14.2).
//
// Every case here but the fixture files' needs the 0.53.0 stage; the expected values come from the port
// (p6_07a_checks.hpp), which the golden test ties to the reference.

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_07a_api.hpp"
#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/inspect/render.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

namespace fs = std::filesystem;
using namespace p607a_f;

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {   // a scratch copy of game/data (with the shipped derive/rock.toml at integration)
    static dbtest::TempDir dir("p607a-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
fs::path rock_file() { return scratch_root() / "derive" / "rock.toml"; }
std::string replace_line(const std::string& text, const std::string& key, const std::string& line) {
    std::istringstream in(text);
    std::string o, l;
    for (; std::getline(in, l);) {
        if (l.rfind(key + " =", 0) == 0) {
            if (!line.empty()) o += line + "\n";
        } else {
            o += l + "\n";
        }
    }
    return o;
}
std::vector<std::string> messages_with(const std::string& text) {
    const std::string saved = file_text(rock_file());
    { std::ofstream(rock_file(), std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p607aapi::data_messages(scratch_root().string());
    { std::ofstream(rock_file(), std::ios::binary | std::ios::trunc) << saved; }
    return ms;
}
std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
bool any_has(const std::vector<std::string>& ms, const std::string& w) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(w) != std::string::npos; });
}

// --- the base world (rock-small seed 0 at 512) and its corrupt copies -----------------------------------------------------
const std::string& base_path() {
    static const std::string p = p607aapi::generated(0, 512, p607aapi::rock_content("small"), "small-0");
    return p;
}
const World& base() {
    static const World w = load_world(base_path());
    return w;
}
std::string hex(const std::vector<std::uint8_t>& b) {
    static const char* digits = "0123456789ABCDEF";
    std::string s;
    for (const std::uint8_t c : b) {
        s += digits[c >> 4U];
        s += digits[c & 15U];
    }
    return s;
}
std::string copy_of(const std::string& name, const std::string& sql, const std::optional<std::vector<I64>>& layer = std::nullopt) {
    static dbtest::TempDir dir("p607a-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    std::string all_sql = sql;
    if (layer) {
        worldgen::db::LayerGrid g = worldgen::db::make_layer_grid(worldgen::db::ElementType::u16, static_cast<std::uint32_t>(base().n),
                                                                  static_cast<std::uint32_t>(base().n));
        auto& cells = std::get<std::vector<std::uint16_t>>(g.values);
        for (std::size_t c = 0; c < cells.size(); ++c) cells[c] = static_cast<std::uint16_t>((*layer)[c]);
        all_sql += (all_sql.empty() ? "" : "; ") + std::string("UPDATE layer SET data = X'") + hex(worldgen::db::encode_layer_blob(g)) +
                   "' WHERE name = 'rock_district'";
    }
    if (!all_sql.empty()) REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, all_sql).ok(), "SQL rejected: " << sql);
    return path;
}

}  // namespace

TEST_SUITE("derive") {

// --- 8: data -------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-07a 8, 18.4: the fixture files hold rock-small, rock-plain and rock-forced, which pass 8") {
    CHECK(fields().size() == 59U);
    CHECK(meta_keys().size() == 62U);
    CHECK(std::is_sorted(meta_keys().begin(), meta_keys().end()));
    for (const std::string name : {"small", "plain", "forced"}) {
        CAPTURE(name);
        const Tuning t = read_tuning_file(fixture_path(name));
        CHECK(t == fixture_tuning(name));
        CHECK(rock_shares(t).empty());
        for (const Field& f : fields()) {
            CHECK(t.at(f.name) >= f.lo);
            CHECK(t.at(f.name) <= f.hi);
        }
        // every field written, in the order of 8
        std::vector<std::string> order;
        for (const auto& [k, v] : read_fields(fixture_path(name))) order.push_back(k);
        std::vector<std::string> want;
        for (const Field& f : fields()) want.push_back(f.name);
        CHECK(order == want);
    }
    CHECK(fixture_tuning("small") == shipped_tuning());
    CHECK(rock_shares(shipped_tuning()).empty());
}

TEST_CASE("P6-07a 8: derive.rock is required, its bounds, rock_shares and RockTuning{} (after integration)") {
    P607A_REQUIRE_INTEGRATED();
    REQUIRE(fs::exists(rock_file()));
    const std::string text = file_text(rock_file());
    CHECK_MESSAGE(p607aapi::data_messages(scratch_root().string()).empty(), all(p607aapi::data_messages(scratch_root().string())));
    CHECK(read_tuning_file(rock_file().string()) == shipped_tuning());
    CHECK(p607aapi::rock_tuning(p607aapi::shipped()) == shipped_tuning());
    CHECK(p607aapi::engine_default_tuning() == shipped_tuning());
    for (const Field& f : fields()) {   // each bound, one past it; each field missing
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) {
            const auto ms = messages_with(replace_line(text, f.name, f.name + " = " + d(v)));
            CHECK_MESSAGE(any_has(ms, f.name), all(ms));
        }
        const auto ms = messages_with(replace_line(text, f.name, ""));
        CHECK_MESSAGE(any_has(ms, f.name), all(ms));
    }
    // rock_shares: every failing message, joined by "; " (one data-check error, R-9)
    const auto check = [&](const std::vector<std::pair<std::string, I64>>& edits) {
        std::string t = text;
        Tuning tt = shipped_tuning();
        for (const auto& [k, v] : edits) {
            t = replace_line(t, k, k + " = " + d(v));
            tt[k] = v;
        }
        const auto ms = messages_with(t);
        const std::string want = rock_shares(tt);
        REQUIRE_FALSE(want.empty());
        CHECK_MESSAGE(any_has(ms, want), "want " << want << all(ms));
    };
    check({{"bare_share", 181}});
    check({{"scree_limestone", 151}});
    check({{"bare_granite", 0}, {"pavement_banded", 299}});
    check({{"dens_low_min", 350}});
    check({{"dens_high_min", 1600}});
    check({{"boulder_share", 0}, {"jointed_basalt", 0}, {"dens_high_max", 100}});
    CHECK(messages_with(replace_line(text, "dens_low_max", "dens_low_max = 700")).empty());   // low_max may equal high_min
}

// --- 9: schema 29 and the meta keys -----------------------------------------------------------------------------------------

TEST_CASE("P6-07a 9.1: the table exists, and a schema-28 copy is refused") {
    P607A_REQUIRE_INTEGRATED();
    CHECK(base().stored.has_value());
    CHECK(base().layer.has_value());
    const std::string path = copy_of("schema28", "UPDATE meta SET value = '28' WHERE key = 'schema_version'; PRAGMA user_version = 28");
    auto r = worldgen::db::WorldReader::open(path);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().message.find("world schema version 28, this build reads 35") != std::string::npos);
}

TEST_CASE("P6-07a 9.3: the 62 meta keys echo the run's tuning and counts; a missing or non-canonical key is refused") {
    P607A_REQUIRE_INTEGRATED();
    const World& w = base();
    const Tuning t = fixture_tuning("small");
    const Result res = derive(w.seed, w.n, w.elev, w.water, w.ore, t);
    std::size_t keys = 0;
    for (const auto& [k, v] : w.meta) keys += k.rfind("rock.", 0) == 0 ? 1U : 0U;
    CHECK(keys == 62U);
    for (const auto& [k, v] : meta_values(t, res)) {
        CAPTURE(k);
        REQUIRE(w.meta.count(k) == 1U);
        CHECK(w.meta.at(k) == v);
    }
    CHECK(tuning_from_meta(w.meta) == t);
    CHECK(p607aapi::engine_meta_tuning(base_path()) == t);
    CHECK(std::find(w.stages.begin(), w.stages.end(), "rock") == w.stages.end() - 7);   // P6-09: and structures   // 3: rock is the last stage but the P6-08 plans, the P6-08a moods and creatures, the P6-08d sky and (r2 12a.1) hooks
    for (const char* sql : {"DELETE FROM meta WHERE key = 'rock.floor_types'", "UPDATE meta SET value = '04' WHERE key = 'rock.floor_types'",
                            "UPDATE meta SET value = '+4' WHERE key = 'rock.floor_types'", "DELETE FROM meta WHERE key = 'rock.lattice'",
                            "UPDATE meta SET value = ' 13' WHERE key = 'rock.lattice'"}) {
        CAPTURE(sql);
        const std::string path = copy_of("meta", sql);
        CHECK_FALSE(p607aapi::index_problem(path).empty());
    }
}

// --- 11: reader checks on corrupt copies ------------------------------------------------------------------------------------

TEST_CASE("P6-07a 11, 18.1: RockIndex::load gives each check's exact first error on the corrupt copies") {
    P607A_REQUIRE_INTEGRATED();
    const World& w = base();
    const Tuning t = fixture_tuning("small");
    const Result res = derive(w.seed, w.n, w.elev, w.water, w.ore, t);
    REQUIRE(w.stored.has_value());
    REQUIRE(*w.stored == res.rows);
    REQUIRE(*w.layer == res.F);
    CHECK(tables_problem(w.model(), w.elev, w.water, w.ore).empty());
    CHECK(p607aapi::index_problem(base_path()).empty());
    const std::vector<std::string> gold = golden_with("reader ");
    REQUIRE_FALSE(gold.empty());
    std::size_t k = 0;
    for (const Corruption& c : corruptions(w, res, t)) {
        CAPTURE(c.name);
        REQUIRE(k < gold.size());
        const std::string& g = gold[k++];
        const std::string want = g.substr(g.find(" : ") + 3) == "ok" ? "" : g.substr(g.find(" : ") + 3);
        const std::string path = copy_of(c.name, c.sql, c.new_layer);
        const World cw = load_world(path);
        CHECK(tables_problem(cw.model(), cw.elev, cw.water, cw.ore) == want);   // the copy is the model the golden read
        if (want == "meta_value_invalid") {
            CHECK_FALSE(p607aapi::index_problem(path).empty());
        } else {
            CHECK(p607aapi::index_problem(path) == want);
        }
    }
    CHECK(k == gold.size());
}

// --- 10: RockIndex ------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-07a 10: RockIndex rows, row, at_cell, layer and lattice are the stored table's") {
    P607A_REQUIRE_INTEGRATED();
    const World& w = base();
    CHECK(p607aapi::index_has_rock(base_path()));
    CHECK(p607aapi::index_lattice(base_path()) == lattice(w.n));
    CHECK(p607aapi::index_rows(base_path()) == *w.stored);
    CHECK(p607aapi::index_layer(base_path()) == *w.layer);
    for (I64 y = 0; y < w.n; y += 37) {
        for (I64 x = 0; x < w.n; x += 29) CHECK(p607aapi::index_at_cell(base_path(), x, y) == (*w.layer)[sz(y * w.n + x)]);
    }
    CHECK(p607aapi::index_at_cell(base_path(), w.n - 1, w.n - 1) == w.layer->back());
    CHECK(p607aapi::index_at_cell(base_path(), w.n, 0) == -1);
    CHECK(p607aapi::index_at_cell(base_path(), 0, -1) == -1);
    const I64 L = lattice(w.n);
    CHECK(p607aapi::index_row_id(base_path(), 1) == 1);
    CHECK(p607aapi::index_row_id(base_path(), L * L) == L * L);
    CHECK(p607aapi::index_row_id(base_path(), 0) == -1);
    CHECK(p607aapi::index_row_id(base_path(), L * L + 1) == -1);
    // a world without the stage: has_rock false, no rows
    const std::string hooks = p607aapi::generated_until(0, 512, p607aapi::rock_content("small"), "small-0-spellbooks", "spellbooks");
    CHECK(p607aapi::index_problem(hooks).empty());
    CHECK_FALSE(p607aapi::index_has_rock(hooks));
    CHECK(p607aapi::index_rows(hooks).empty());
}

// --- 13: the world report v12 ---------------------------------------------------------------------------------------------

TEST_CASE("P6-07a 13: report v12's [rock] block is the port's and comes last; absent under --until spellbooks (P6-08a 3 [r2]: hooks now runs last)") {
    P607A_REQUIRE_INTEGRATED();
    const auto report_of = [](const std::string& path) {
        auto r = worldgen::db::WorldReader::open(path);
        REQUIRE(r.ok());
        auto t = worldgen::inspect::build_report(r.value());
        REQUIRE(t.ok());
        return t.value();
    };
    const std::string full = report_of(base_path());
    CHECK(full.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    const std::size_t at = full.find("\n[rock]\n");
    REQUIRE(at != std::string::npos);
    const World& w = base();
    const Result res = derive(w.seed, w.n, w.elev, w.water, w.ore, fixture_tuning("small"));
    std::string want;
    for (const std::string& l : rock_lines(res.rows, res.L, res.speckle, res.applied, res.F, w.n)) want += l + "\n";
    const std::size_t plans_at = full.find("\n[plans]\n", at + 1);   // P6-08: [plans] follows [rock]
    REQUIRE(plans_at != std::string::npos);
    CHECK(full.substr(at + 1, plans_at - at) == want);
    const std::string r = report_of(p607aapi::generated_until(0, 512, p607aapi::rock_content("small"), "small-0-spellbooks", "spellbooks"));
    CHECK(r.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    CHECK(r.find("[rock]") == std::string::npos);
    // every line of the hooks report is in the full one but for the changed meta lines (stages, the rock.* keys)
    CHECK(full.substr(0, at + 1).size() > r.size() / 2U);
}

// --- 14.2: composites --------------------------------------------------------------------------------------------------------

TEST_CASE("P6-07a 14.2: Composite rock and rock_type are the port's tint of the map composite, at scale 1 and 2") {
    P607A_REQUIRE_INTEGRATED();
    const auto names = p607aapi::composite_names();
    REQUIRE(names.size() == static_cast<std::size_t>(ALL_COMPOSITES));
    CHECK(names[3] == "rock");
    CHECK(names[4] == "rock_type");
    const World& w = base();
    auto opened = worldgen::db::WorldReader::open(base_path());
    REQUIRE(opened.ok());
    const auto& r = opened.value();
    auto el = r.read_layer("elevation"), wa = r.read_layer("water"), ri = r.read_layer("river"), fd = r.read_layer("flow_dir");
    REQUIRE(el.ok());
    REQUIRE(wa.ok());
    REQUIRE(ri.ok());
    REQUIRE(fd.ok());
    const std::vector<std::uint8_t> map1 = worldgen::inspect::render_composite_map(el.value().grid, &wa.value().grid, &ri.value().grid, &fd.value().grid, 1);
    const Mask m = rock_mask(w.elev, w.water, w.n, fixture_tuning("small"));
    for (const bool by_type : {false, true}) {
        for (const std::uint32_t scale : {1U, 2U}) {
            CAPTURE(by_type);
            CAPTURE(scale);
            const auto got = p607aapi::engine_composite(base_path(), by_type, scale);
            REQUIRE(got.has_value());
            const auto want = composite(map1, *w.layer, *w.stored, w.water, m, w.n, by_type, scale);
            REQUIRE(got->size() == want.size());
            std::size_t bad = 0;
            for (std::size_t i = 0; i < want.size(); ++i) bad += (*got)[i] != want[i] ? 1U : 0U;
            CHECK(bad == 0U);
        }
    }
    // without the stage the composites are unavailable
    const std::string hooks = p607aapi::generated_until(0, 512, p607aapi::rock_content("small"), "small-0-spellbooks", "spellbooks");
    CHECK_FALSE(p607aapi::engine_composite(hooks, false, 1).has_value());
}

}  // TEST_SUITE
