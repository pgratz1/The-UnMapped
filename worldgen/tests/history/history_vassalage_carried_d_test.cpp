// Part of history_vassalage_carried_test.cpp, split so that no CTest entry nears its timeout on windows-msvc-debug
// (each rendered template searches generated worlds for a valid event).

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "fa_01_checks.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-01 10 F1: template 62") {
    FA01_REQUIRE_INTEGRATED();
    const std::vector<std::pair<std::string, std::int64_t>> px = {{"settlement", 1}, {"civilization", 1}, {"race", 1}};
    const std::string t1 = fa01api::render("people_expelled", px, {40, 1, 120, 1}, {"artifact_corrupted"});
    const std::string t0 = fa01api::render("people_expelled", px, {40, 0, 1, 0}, {"peoples_met"});
    CHECK(t1.rfind("Its heart turned by a dark gift against the ", 0) == 0);
    CHECK(t0.rfind("Hating the ", 0) == 0);
}

}  // TEST_SUITE
