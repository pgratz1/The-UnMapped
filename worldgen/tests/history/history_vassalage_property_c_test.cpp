// Spec FA-01 (docs/specs/fa-01-vassalage.md r2) test 20.2 item 14, part c: the shipped tuning on seeds 0 to 9 at 512
// (split from history_vassalage_property_b_test.cpp so that no CTest entry nears its timeout on windows-msvc-debug).
// Every case starts with FA01_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "fa_01_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "p5_11b_property_common.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;

void check_world(const std::string& path, const worldgen::data::ContentSet& content, const std::string& label) {
    CAPTURE(label);
    const db::WorldReader r = chrono_test::open_world(path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    const fa01_check::World w = fa01_check::rows_of(path);
    CHECK(fa01_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa01_check::violations(w, fa01_check::tuning_of(content)) == std::vector<std::string>{});
    p511b_prop::check_world(path, content, label);
    std::string s;
    for (const auto& [k, v] : fa01_check::stats(w)) s += " " + k + "=" + v;
    MESSAGE(label << ":" << s);
}
}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-01 18, 20.2 item 14: the shipped tuning on seeds 0 to 9 at 512") {
    FA01_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        check_world(fa01api::generated(seed, 512, fa01api::shipped(), "shipped"), fa01api::shipped(),
                    "shipped seed " + std::to_string(seed));
    }
}

}  // TEST_SUITE
