// worldgen-cli and P6-09d richer holds (docs/specs/p6-09d-richer-holds.md r1), 19 `worldgen-cli-tests-structures-p609d`:
// report v19 with the nine hold lines (15 r3; the header stays v19, lead ruling L-38), the 82 meta keys with the 21
// fields echoed (12), a tuning file without the 21 optional lines (10: the rows of 0.59.0, the golden's holds-off
// case), and the data checks that stop `generate` (10: the three order messages and the ranges).
//
// Every case needs generator 0.60.0 and the switch UNMAPPED_P609_API; before integration each returns with a MESSAGE.
// Written without a compiler at hand (tests notes, section "P6-09d").

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_09d_checks.hpp"
#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609_API 1   // the same switch as worldgen/tests/derive/p6_09_api.hpp

namespace {

using namespace clitest;
namespace hs = p609d_f;

bool integrated() {
#if defined(UNMAPPED_P609_API)
    return (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))));
#else
    return false;
#endif
}
#define P609D_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                            \
        if (!integrated()) {                                                                        \
            MESSAGE("P6-09d not integrated (UNMAPPED_P609_API, generator 0.60.0): case not run");   \
            return;                                                                                 \
        }                                                                                           \
    } while (false)

fs::path game_data() { return clitest::control_data(); }   // P6-09a L-A42: the control root
const std::vector<std::string>& hold_fields() {
    // (r3) the eight fields of r2 and the thirteen of r3, in the file's order
    static const std::vector<std::string> f = {"hold_rich", "hold_floor", "hold_room_people", "hold_rooms_min", "hold_rooms_max", "hold_hub_permille", "hold_hub_search", "hold_wear",
                                               "hold_forms", "hold_reach_permille", "hold_leg_max", "hold_hub_shift_min", "hold_hub_shift_max", "hold_rough_loops",
                                               "hold_rough_loop_permille", "hold_row_long_max", "hold_row_deep_max", "hold_cellars", "hold_cellar_rooms",
                                               "hold_sink_levels", "hold_items", "hold_join_chain", "hold_den_deep_min"};
    return f;
}
// A copy of the shipped data root whose derive/structures.toml has the lines of `set` replaced or appended (a later
// duplicate key is a TOML error) and the lines of `drop` removed.
fs::path root_with(const Sandbox& sb, const std::string& name, const std::vector<std::pair<std::string, std::string>>& set,
                   const std::vector<std::string>& drop = {}) {
    const fs::path root = sb.file("root-" + name);
    fs::copy(game_data(), root, fs::copy_options::recursive);
    const fs::path file = root / "derive" / "structures.toml";
    const auto key_of = [](const std::string& l) {
        const auto end = l.find_first_of(" =");
        return end == std::string::npos ? l : l.substr(0, end);
    };
    std::string out;
    std::vector<bool> done(set.size(), false);
    for (const std::string& l : hs::file_lines(u8(file), true)) {
        const std::string key = key_of(l);
        bool dropped = false, replaced = false;
        for (const std::string& d : drop) dropped = dropped || key == d;
        if (dropped) continue;
        for (std::size_t i = 0; i < set.size(); ++i) {
            if (key != set[i].first) continue;
            out += set[i].first + " = " + set[i].second + "\n";
            done[i] = true;
            replaced = true;
        }
        if (!replaced) out += l + "\n";
    }
    for (std::size_t i = 0; i < set.size(); ++i) {
        if (!done[i]) out += set[i].first + " = " + set[i].second + "\n";
    }
    std::ofstream(file, std::ios::binary | std::ios::trunc) << out;
    return root;
}
std::vector<std::string> gen_args(const Sandbox& sb, const std::string& name, const fs::path& data) {
    return {"--out", u8(sb.file(name + ".db")), "--data", u8(data), "--seed", "0", "--map-size", "512"};
}
ProcessResult generate_fails(const Sandbox& sb, const std::string& name, const fs::path& data) {
    auto args = gen_args(sb, name, data);
    args.insert(args.begin(), "generate");
    return sb.cli(args);
}
std::vector<std::string> kept(const std::vector<std::string>& block) {   // the report lines the golden keeps for a case
    std::vector<std::string> out;
    for (const std::string& l : block) {
        for (const char* p : {"holds = ", "child_mines = ", "hold_", "rooms = ", "room_states = ", "rooms_dropped = "}) {
            if (l.rfind(p, 0) == 0) {
                out.push_back(l);
                break;
            }
        }
    }
    return out;
}
std::vector<std::pair<std::string, std::string>> shipped_eight() {
    std::vector<std::pair<std::string, std::string>> out;
    const hs::Map t = hs::shipped_tuning();
    for (const std::string& f : hold_fields()) out.emplace_back(f, std::to_string(t.at(f)));
    return out;
}

}  // namespace

TEST_SUITE("cli") {

TEST_CASE("cli P6-09d 12, 15: a shipped world has report v19 with the nine hold lines and the 82 meta keys, as the golden has them (r3)") {
    P609D_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    // the shipped file carries the 21 lines (10); they are set here too, so that the case states its tuning
    const fs::path db = sb.generate(gen_args(sb, "shipped", root_with(sb, "shipped", shipped_eight())));
    // 10: and the checkout's own file gives the same six tables
    const fs::path own = sb.generate(gen_args(sb, "own", game_data()));
    const hs::World w = hs::load_world(u8(db)), wo = hs::load_world(u8(own));
    CHECK(w.rooms == wo.rooms);
    CHECK(w.links == wo.links);
    CHECK(w.levels == wo.levels);
    CHECK(w.meta.at("generator_version") == "0.63.0");
    CHECK(w.meta.at("schema_version") == "38"); /* P6-09a (L-A2): schema 36 */
    std::size_t keys = 0;
    for (const auto& [k, v] : w.meta) keys += k.rfind("structures.", 0) == 0 ? 1U : 0U;
    CHECK(keys == 84U);
    for (const std::string& l : hs::hcase_lines("shipped-0-512", "meta")) {
        const auto kv = hs::words(l);
        CAPTURE(l);
        CHECK(w.meta_int(kv.at(0)) == std::stoll(kv.at(1)));
    }
    const ProcessResult r = sb.cli({"report", "--db", u8(db)});
    REQUIRE(r.exit_code == EXIT_OK);
    CHECK(r.out.rfind("# worldgen report v23\n", 0) == 0);
    const auto block = hs::structures_block(r.out);
    REQUIRE(block.size() == 41U);
    CHECK(kept(block) == hs::hcase_lines("shipped-0-512", "report"));
    std::size_t at = 0;
    while (at < block.size() && block[at].rfind("child_mines = ", 0) != 0) ++at;
    REQUIRE(at + 9 < block.size());
    const std::vector<std::string> heads = {"hold_rooms = ", "hold_levels = ", "hold_fit = ",   "hold_rooms_p50 = ", "hold_wear = ",
                                            "hold_shape = ", "hold_joins = ",  "hold_breaks = ", "hold_items = "};
    for (std::size_t i = 0; i < heads.size(); ++i) CHECK(block[at + 1 + i].rfind(heads[i], 0) == 0);
    // the six tables' row counts are the golden's
    const std::vector<std::size_t> n = {w.st.size(), w.sites.size(), w.levels.size(), w.rooms.size(), w.links.size(), w.items.size()};
    const auto tables = hs::hcase_lines("shipped-0-512", "table");
    REQUIRE(tables.size() == 6U);
    for (std::size_t i = 0; i < 6; ++i) CHECK(std::to_string(n[i]) == hs::words(tables[i]).at(1));
}

TEST_CASE("cli P6-09d 10: a tuning file without the 21 optional lines gives the earlier rule: the golden's holds-off world (r3)") {
    P609D_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = sb.generate(gen_args(sb, "absent", root_with(sb, "absent", {}, hold_fields())));
    const hs::World w = hs::load_world(u8(db));
    // 12: the keys are written in every world that ran the stage, with the absent values
    for (const auto& [name, value] : hs::absent_060()) CHECK_MESSAGE(w.meta_int("structures." + name) == value, name);
    for (const char* c : {"hold_sunk", "hold_unroomed", "hold_bare", "hold_floored", "hold_joined", "hold_cellar_levels", "hold_wear_floor", "hold_strongrooms"})
        CHECK(w.meta_int(std::string("structures.") + c) == 0);
    // holds-off is the shipped tuning with the three switches 0, which is what the absent values are
    const std::vector<std::size_t> n = {w.st.size(), w.sites.size(), w.levels.size(), w.rooms.size(), w.links.size(), w.items.size()};
    const auto tables = hs::hcase_lines("holds-off-0-512", "table");
    REQUIRE(tables.size() == 6U);
    for (std::size_t i = 0; i < 6; ++i) CHECK(std::to_string(n[i]) == hs::words(tables[i]).at(1));
    const ProcessResult r = sb.cli({"report", "--db", u8(db)});
    REQUIRE(r.exit_code == EXIT_OK);
    CHECK(kept(hs::structures_block(r.out)) == hs::hcase_lines("holds-off-0-512", "report"));   // 15: printed with hold_rich 0 too
    // the same rows as the three switches written as 0
    const fs::path off = sb.generate(gen_args(sb, "off", root_with(sb, "off", {{"hold_rich", "0"}, {"hold_floor", "0"}, {"hold_wear", "0"}, {"hold_forms", "0"},
                                                                               {"hold_cellars", "0"}, {"hold_sink_levels", "0"}, {"hold_items", "0"}})));
    const hs::World wo = hs::load_world(u8(off));
    CHECK(w.st == wo.st);
    CHECK(w.levels == wo.levels);
    CHECK(w.rooms == wo.rooms);
    CHECK(w.links == wo.links);
    CHECK(w.items == wo.items);
    CHECK(w.outlines == wo.outlines);
    CHECK(w.points == wo.points);
}

TEST_CASE("cli P6-09d 10: hold_rooms_min above hold_rooms_max and a value out of range stop generate, naming the fault") {
    P609D_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    {
        const ProcessResult r = generate_fails(sb, "order", root_with(sb, "order", {{"hold_rooms_min", "11"}, {"hold_rooms_max", "10"}}));
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("structures: hold_rooms_min is above hold_rooms_max") != std::string::npos, r.err);
    }
    {
        // checked whatever hold_rich is
        const ProcessResult r = generate_fails(sb, "order-off", root_with(sb, "order-off", {{"hold_rich", "0"}, {"hold_rooms_min", "5"}, {"hold_rooms_max", "4"}}));
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("structures: hold_rooms_min is above hold_rooms_max") != std::string::npos, r.err);
    }
    {
        // (r3) the two new order checks, in the spec's order after hold_rooms_min
        const ProcessResult r = generate_fails(sb, "order-shift", root_with(sb, "order-shift", {{"hold_hub_shift_min", "11"}, {"hold_hub_shift_max", "10"}}));
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("structures: hold_hub_shift_min is above hold_hub_shift_max") != std::string::npos, r.err);
    }
    {
        const ProcessResult r = generate_fails(sb, "order-sink", root_with(sb, "order-sink", {{"hold_sink_levels", "2"}}));   // quarter_levels_max ships 3
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("structures: hold_sink_levels is below quarter_levels_max") != std::string::npos, r.err);
    }
    {
        // 0 means quarter_levels_max and is never below it
        const fs::path db = sb.generate(gen_args(sb, "sink-0", root_with(sb, "sink-0", {{"hold_sink_levels", "0"}})));
        CHECK(hs::load_world(u8(db)).meta_int("structures.hold_sink_levels") == 0);
    }
    // the ranges of 10; the loader's range message is P6-05 8's, whose words this test does not fix: it names the field
    const std::vector<std::pair<std::string, std::string>> bad = {{"hold_wear", "3"},            {"hold_forms", "2"},        {"hold_reach_permille", "499"},
                                                                  {"hold_reach_permille", "1501"}, {"hold_leg_max", "7"},     {"hold_leg_max", "65"},
                                                                  {"hold_hub_shift_max", "17"},  {"hold_rough_loops", "5"},  {"hold_rough_loop_permille", "1001"},
                                                                  {"hold_row_long_max", "1"},    {"hold_row_deep_max", "0"}, {"hold_cellars", "2"},
                                                                  {"hold_cellar_rooms", "17"},   {"hold_sink_levels", "7"},  {"hold_items", "2"},
                                                                  {"hold_rich", "2"},         {"hold_floor", "2"},       {"hold_wear", "-1"},
                                                                  {"hold_room_people", "0"},  {"hold_rooms_min", "17"},  {"hold_rooms_max", "17"},
                                                                  {"hold_hub_permille", "249"}, {"hold_hub_permille", "1001"}, {"hold_hub_search", "33"}};
    for (std::size_t i = 0; i < bad.size(); ++i) {
        CAPTURE(bad[i].first);
        CAPTURE(bad[i].second);
        const std::string name = "range-" + std::to_string(i);
        const ProcessResult r = generate_fails(sb, name, root_with(sb, name, {bad[i]}));
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find(bad[i].first) != std::string::npos, r.err);
    }
    // the edges are accepted: equal room counts, no search, the smallest hub
    const fs::path db = sb.generate(gen_args(sb, "edges", root_with(sb, "edges", {{"hold_rich", "1"}, {"hold_rooms_min", "10"}, {"hold_rooms_max", "10"},
                                                                                 {"hold_hub_permille", "250"}, {"hold_hub_search", "0"}})));
    const hs::World w = hs::load_world(u8(db));
    CHECK(w.meta_int("structures.hold_hub_permille") == 250);
    CHECK(w.meta_int("structures.hold_hub_search") == 0);
    CHECK(sb.cli({"report", "--db", u8(db)}).exit_code == EXIT_OK);   // report runs verify (ST14) on it
}

}  // TEST_SUITE
