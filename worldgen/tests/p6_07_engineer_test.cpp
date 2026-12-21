// The generator engineer's smoke checks of P6-07 (the independent tests are
// the test writer's): the compiled catalogue against the shipped data, the
// tuning and meta keys, the words, "points at", the key-order check of
// places.hpp, C0/H0/C2 on hand rows, and on one 512 world (seed 0) the index
// loading with every check and a few invariants of spec 15.

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/places.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace wdr = worldgen::derive;
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;

TEST_CASE("p6-07 engineer: catalogue, data, tuning, meta keys and words") {
    REQUIRE(wdr::hook_templates().size() == 26U);   // P6-08a r2 12a: T26
    for (std::size_t i = 0; i < wdr::hook_templates().size(); ++i) {
        const wdr::HookTemplate& t = wdr::hook_templates()[i];
        CHECK(t.number == static_cast<int>(i) + 1);
        CHECK(wdr::hook_template(t.key) == &t);
        CHECK(wdr::hook_template(t.number) == &t);
    }
    CHECK(wdr::hook_template(0) == nullptr);
    CHECK(wdr::hook_template("no_such") == nullptr);
    CHECK(wdr::quest_template_param_rows().size() == 64U);   // P6-08a r2: T26 adds four
    const std::vector<wdr::HookTemplateData> data = wdr::hook_template_data_from(tltest::shipped());
    REQUIRE(data.size() == 26U);
    CHECK(data[0].cap == 64);
    CHECK(data[17].cap == 4);   // claim_unpressed, L-H1
    CHECK(data[20].cap == 3);   // road_given_up, L-H1
    CHECK(data[24].cap == 6);   // prize_talk, L-H2
    for (const wdr::HookTemplateData& d : data) {
        CHECK(wdr::hook_form_valid(d.form));
        CHECK(wdr::hook_title_valid(d.title));
    }
    CHECK(wdr::hooks_tuning_from(tltest::shipped()) == wdr::HooksTuning{});
    REQUIRE(wdr::hooks_fields().size() == 15U);  // P6-07b 7.2
    CHECK(wdr::hooks_fields().front().name == "annals");
    CHECK(wdr::hooks_fields()[9].name == "floor_templates");
    const std::vector<std::string> keys = wdr::hooks_meta_keys();
    REQUIRE(keys.size() == 23U);  // P6-07b 8
    CHECK(keys.front() == "chronicles.no_place");
    CHECK(keys.back() == "hooks.variety_short");
    for (std::size_t i = 1; i < keys.size(); ++i) {
        CHECK(keys[i - 1] < keys[i]);
    }
    CHECK(wi::chronicle_kind_word(2) == "roll of battles");
    CHECK(wi::chronicle_state_word(4) == "carried");
    CHECK(wi::hook_class_word(3) == "prize talk");
    CHECK(wi::hook_class_word(4).empty());
}

TEST_CASE("p6-07 engineer: points at") {
    std::vector<wdb::ChronicleRow> ch{{1, 1, 3, 1, 0, 100, 5, 2, 77, 3, 0, 9}};
    wdb::QuestHookRow h;
    h.templ = 1;  // relic_lost: param 1 site (9), param 4 monster (8)
    h.target_type = 10;
    h.target_id = 4;
    h.site = 12;
    const std::vector<std::int64_t> p1{30, 1, 0, 30};
    CHECK(wdr::hook_points_at(h, p1, ch) == std::vector<std::int64_t>{12, 30});
    h.templ = 22;
    h.target_type = 12;
    h.target_id = 1;
    h.site = 0;
    CHECK(wdr::hook_points_at(h, std::vector<std::int64_t>{2}, ch) == std::vector<std::int64_t>{77});
}

TEST_CASE("p6-07 engineer: the key-order check of places.hpp") {
    std::vector<wdb::SettlementRow> u(2);
    u[0].id = 2;
    u[1].id = 1;
    const wdr::PlaceWorld w{u, {}, {}, {}, {}, {}};
    CHECK_THROWS_WITH_AS(wdr::check_place_world(w), "places: settlement rows are not in key order",
                         worldgen::FatalError);
}

TEST_CASE("p6-07 engineer: C0, H0 and C2 on hand rows") {
    std::vector<wdb::ChronicleRow> rows{{1, 1, 3, 2, 0, 100, 5, 1, 0, 3, 0, 9}, {2, 1, 3, 1, 0, 100, 5, 1, 0, 3, 0, 9}};
    wdr::HookCheckWorld w;
    CHECK(wdr::chronicle_tables_problem(rows, w, nullptr) == "chronicle: rows in a world without hooks");
    w.ran = true;
    CHECK(wdr::chronicle_tables_problem(rows, w, nullptr) == "chronicle: k2 is out of place");
    std::vector<wdb::QuestHookRow> hooks(1);
    const wdr::HookTables t{{}, {}, hooks, {}};
    w.ran = false;
    CHECK(wdr::hook_tables_problem(t, w, nullptr, {}) == "quest_hook: rows in a world without hooks");
}

TEST_CASE("p6-07 engineer: indexes and invariants on seed 0 at 512") {
    tltest::WorldSpec full = tltest::property_world(0, 512);
    full.name = "p607-seed-0-512";
    const wdb::WorldReader r = tltest::open_reader(tltest::world(full));
    const worldgen::history::LoadedHistory h = tltest::load(r);
    auto si = wi::SiteIndex::load(r, &h);
    REQUIRE_MESSAGE(si.ok(), (si.ok() ? "" : si.error().message));
    auto ri = wi::RoadIndex::load(r, &h);
    REQUIRE_MESSAGE(ri.ok(), (ri.ok() ? "" : ri.error().message));
    auto bi = wi::SpellbookIndex::load(r, &h, &si.value());
    REQUIRE_MESSAGE(bi.ok(), (bi.ok() ? "" : bi.error().message));
    auto hi = wi::HookIndex::load(r, &h, &si.value(), &ri.value(), &bi.value());
    REQUIRE_MESSAGE(hi.ok(), (hi.ok() ? "" : hi.error().message));
    const wi::HookIndex& ix = hi.value();
    CHECK(ix.ran());
    CHECK(ix.templates().size() == 26U);
    // Invariant 3 with shipped tuning: at least 10 hooks and 4 templates, or a short count.
    std::set<int> present;
    for (const wi::HookEntry& e : ix.rows()) {
        present.insert(e.templ);
        CHECK(e.params.size() == wdr::hook_template(e.templ)->params.size());
    }
    const wdr::HooksMeta m = wdr::hooks_meta_from([&r](const std::string& k) { return r.meta(k); });
    CHECK((ix.rows().size() >= 10U || m.floor_short > 0));
    CHECK((present.size() >= 4U || m.variety_short > 0));
    // Invariant 4: one annals per realm with a capital and 100 years.
    for (const worldgen::db::CivilizationRow& c : h.tables.civilizations) {
        const std::int64_t to = c.ended_year ? *c.ended_year : h.tables.end_year;
        const bool due = c.capital != 0 && to - c.founded_year >= 100;
        CHECK_MESSAGE((ix.chronicles().of_subject(1, c.id) != nullptr) == due, "c" << c.id);
    }
    // of_entity and at_site agree with the rows.
    for (const wi::HookEntry& e : ix.rows()) {
        bool found = false;
        for (const wi::HookEntry* x : ix.of_entity(e.giver_type, e.giver_id)) {
            found = found || x->id == e.id;
        }
        CHECK(found);
        if (e.site != 0) {
            found = false;
            for (const wi::HookEntry* x : ix.at_site(e.site)) {
                found = found || x->id == e.id;
            }
            CHECK(found);
        }
    }
}
