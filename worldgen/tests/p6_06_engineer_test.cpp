// The generator engineer's smoke checks of P6-06 (the independent tests are
// the test writer's): the shipped tuning, the meta keys, the words, and
// invariants 2 to 6 of spec 13 on one 512 world (seed 0), counted here from
// the history rows and the stored tables; SP0 and SP2 on hand rows.

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/derive/spellbooks.hpp"
#include "worldgen/inspect/report.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace wdr = worldgen::derive;
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;

TEST_CASE("p6-06 engineer: the shipped tuning, the meta keys and the words") {
    CHECK(wdr::spellbooks_tuning_from(tltest::shipped()) == wdr::SpellbooksTuning{});
    REQUIRE(wdr::spellbooks_fields().size() == 6U);
    CHECK(wdr::spellbooks_fields().front().name == "tomb_copy");
    CHECK(wdr::spellbooks_fields().back().name == "remnant");
    const std::vector<std::string> keys = wdr::spellbooks_meta_keys();
    REQUIRE(keys.size() == 8U);
    CHECK(keys.front() == "spellbooks.guild_copy");
    CHECK(keys.back() == "spellbooks.tomb_copy");
    CHECK(wi::copy_place_word(4) == "lore temple");
    CHECK(wi::copy_place_word(7).empty());
    CHECK(wi::copy_state_word(3) == "plundered");
    CHECK(wi::copy_state_word(0).empty());
}

TEST_CASE("p6-06 engineer: SP0 and SP2 on hand rows") {
    std::vector<wdb::SpellbookTableRow> rows{{1, 1, 1, 1, 5, 0, 0, 9}, {2, 1, 1, 1, 5, 0, 0, 9}};
    wdr::SpellbookCheckWorld w;
    CHECK(wdr::spellbook_tables_problem(rows, w, nullptr, {}) == "spellbook: rows in a world without spellbooks");
    w.ran = true;
    CHECK(wdr::spellbook_tables_problem(rows, w, nullptr, {}) == "spellbook: c2 is out of place");
}

TEST_CASE("p6-06 engineer: invariants on seed 0 at 512") {
    tltest::WorldSpec full = tltest::property_world(0, 512);
    full.name = "p606-seed-0-512";
    const wdb::WorldReader r = tltest::open_reader(tltest::world(full));
    const worldgen::history::LoadedHistory h = tltest::load(r);
    auto si = wi::SiteIndex::load(r, &h);
    REQUIRE_MESSAGE(si.ok(), (si.ok() ? "" : si.error().message));
    auto bi = wi::SpellbookIndex::load(r, &h, &si.value());
    REQUIRE_MESSAGE(bi.ok(), (bi.ok() ? "" : bi.error().message));
    const wi::SpellbookIndex& ix = bi.value();
    CHECK(ix.ran());
    // Invariant 2: every book has a copy.
    for (const wdb::BookRow& b : h.tables.books) {
        CHECK_MESSAGE(!ix.of_book(b.id).empty(), "book b" << b.id);
    }
    // Invariant 3: every book goal of a tomb has its place-2 copy.
    for (const wi::DungeonRow& d : si.value().dungeons()) {
        if (d.goal_type != 3) {
            continue;
        }
        bool found = false;
        for (const wi::SpellbookRow* c : ix.at_site(d.site)) {
            found = found || (c->place == 2 && c->book == d.goal);
        }
        CHECK_MESSAGE(found, "tomb s" << d.site);
    }
    // Invariants 4 to 6.
    std::map<std::int64_t, const wdb::EventRow*> events;
    for (const auto& e : h.view.events()) {
        events[e.row.id] = &e.row;
    }
    std::set<std::int64_t> standing;
    for (const wdb::SettlementRow& s : h.tables.settlements) {
        if (!s.ruined_year) {
            standing.insert(s.id);
        }
    }
    std::int64_t prev_id = 0;
    for (const wi::SpellbookRow& c : ix.rows()) {
        CHECK(c.id == prev_id + 1);
        prev_id = c.id;
        REQUIRE(events.count(c.event) == 1U);
        const std::int64_t kind = events[c.event]->kind;
        if (c.state == 3) {
            CHECK(kind == 25);
            CHECK(standing.count(c.settlement) == 1U);
        } else if (c.place == 1 || c.place == 6) {
            CHECK(kind == 91);
        } else if (c.place == 3) {
            CHECK((kind == 132 || kind == 133));
        } else if (c.place == 4) {
            CHECK((kind == 107 || kind == 130 || kind == 105));
        } else if (c.place == 5) {
            CHECK((kind == 108 || kind == 131));
        }
        CHECK((c.place == 2) == (c.state == 4));
        if (c.state == 1) {
            const wi::SiteRow* s = si.value().row(c.site);
            REQUIRE(s != nullptr);
            CHECK(!s->ended_year);
            CHECK((c.settlement == 0 || standing.count(c.settlement) == 1U));
        }
    }
    MESSAGE("books " << h.tables.books.size() << ", copies " << ix.rows().size());
    auto report = wi::build_report(r);
    REQUIRE(report.ok());
    CHECK(report.value().rfind("# worldgen report v14", 0) == 0);
    CHECK(report.value().find("[spellbooks]\nbooks = ") != std::string::npos);
}
