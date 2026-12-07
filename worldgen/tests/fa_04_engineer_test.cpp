// The generator engineer's checks of FA-04 (the independent tests are the
// test writer's): the shipped tuning and culture forms load, the catalogue
// rows of kinds 136 to 141, a generated 512 world with orders read by both
// history readers and the timeline, and the zero tuning writing no order.

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/history/orders.hpp"

namespace {

using namespace tltest;

// Kinds 136 to 141 by key, in id order.
const std::vector<std::string>& order_keys() {
    static const std::vector<std::string> v = {"order_founded", "order_fought", "order_seat_lost",
                                               "order_bereft",  "order_master", "order_chapter"};
    return v;
}

std::string world_of(std::uint64_t seed, const wd::ContentSet& content, const std::string& name) {
    worldgen::WorldParams p;
    p.seed = seed;
    p.map_size = 512;
    p.content_hash = wd::content_hash(content);
    p.history.span = 6000;
    p.history.races = six_races();
    p.threads = 1;
    const std::string path = detail::scratch().file(name + ".db");
    const db::Status s = worldgen::generate_world(p, content, path, db::Overwrite::replace);
    REQUIRE_MESSAGE(s.ok(), "generate_world " << name << ": " << (s.ok() ? "" : s.error().message));
    return path;
}

}  // namespace

TEST_CASE("fa-04 engineer: the shipped tuning and culture forms") {
    const wh::OrdersTuning t = wh::orders_tuning_from(shipped());
    CHECK(t.enabled == 1);
    CHECK(t.open_permille == 200);
    CHECK(t.close_permille == 800);
    CHECK(t.realm_orders_max == 2);
    CHECK(t.world_orders_max == 12);
    CHECK(t.founders[1] == std::vector<std::int64_t>{1, 0});     // pass: hero, ruler
    CHECK(t.founders[2] == std::vector<std::int64_t>{2, 1, 0});  // holy: champion, hero, ruler
    CHECK(t.emblems[3].size() == 12U);
    CHECK(t.fate_end >= 1);
    bool human = false;
    for (const wh::OrderCultureForms& f : wh::order_culture_forms_from(shipped())) {
        if (f.culture == "human") {
            human = true;
            CHECK(f.forms.size() == 3U);
            CHECK(f.holy_forms.size() == 2U);
            CHECK(f.seat_forms.size() == 2U);
        }
    }
    CHECK(human);
}

TEST_CASE("fa-04 engineer: the catalogue rows of kinds 136 to 141") {
    const wh::EventCatalogue c = wh::event_catalogue(shipped());
    std::int64_t id = 136;
    for (const std::string& k : order_keys()) {
        const wh::KindDef* d = c.find(k);
        REQUIRE_MESSAGE(d != nullptr, k);
        CHECK(d->id == id);
        CHECK(d->caused);
        CHECK(d->find_role("order") != nullptr);
        CHECK(d->find_role("order")->seq == 1);
        ++id;
    }
    CHECK(c.find("order_founded")->value_seq("charge") == 1);
    CHECK(c.find("order_founded")->find_role("guarded") != nullptr);
    CHECK(c.find("order_bereft")->value_seq("outcome") == 1);
}

TEST_CASE("fa-04 engineer: a 512 world with orders, both readers and the timeline") {
    WorldSpec spec;
    spec.name = "fa04-engineer-s1-512";
    spec.seed = 1;
    const std::string path = world(spec);
    const db::WorldReader r = open_reader(path);
    const wh::LoadedHistory h = load(r);  // read_history_tables, HistoryView::load (O1 to O13) and the timeline
    const std::int64_t last = h.timeline.end_year() - 1;
    std::int64_t orders = 0;
    for (const db::FactionRow& f : h.tables.factions) {
        if (f.kind != 3) {
            continue;
        }
        ++orders;
        CHECK(h.timeline.order_charge_of(f.id) == f.subkind);
        CHECK(h.timeline.order_master_at(f.id, f.founded_year) == f.founder);
        const std::int64_t seat = h.timeline.order_seat_at(f.id, last);
        const std::int64_t serves = h.timeline.order_serves_at(f.id, last);
        if (f.status == 1) {
            CHECK(serves == f.civ);
            CHECK(seat != 0);
        } else if (f.status == 4) {
            CHECK(serves != 0);
            CHECK(serves != f.civ);
        } else if (f.status == 5) {
            CHECK(serves == 0);
            CHECK(seat != 0);
        } else {
            CHECK(f.status == 3);
            CHECK(seat == 0);
        }
    }
    CHECK(orders >= 1);  // invariant 1: the record founding at the latest
}

TEST_CASE("fa-04 engineer: the zero tuning writes no order") {
    wd::ContentSet zero = shipped();
    for (wd::KindContent& k : zero.kinds) {
        for (wd::Definition& d : k.definitions) {
            if (k.kind != wd::HISTORY_KIND || d.id != wd::HISTORY_ORDERS_ID) {
                continue;
            }
            wd::Record rec;
            for (std::size_t i = 0; i < d.record.size(); ++i) {
                rec.add(d.record.name_at(i),
                        d.record.name_at(i) == "enabled" ? wd::Value::integer(0) : d.record.value_at(i));
            }
            d.record = std::move(rec);
        }
    }
    CHECK(wh::orders_tuning_from(zero).enabled == 0);
    const std::string path = world_of(1, zero, "fa04-engineer-zero-s1-512");
    const db::WorldReader r = open_reader(path);
    const wh::LoadedHistory h = load(r);
    for (const db::FactionRow& f : h.tables.factions) {
        CHECK(f.kind != 3);
    }
    std::set<std::int64_t> kinds;
    for (const std::string& k : order_keys()) {
        kinds.insert(h.view.catalogue().find(k)->id);
    }
    for (const wh::HistoryView::Event& e : h.view.events()) {
        CHECK(kinds.count(e.row.kind) == 0);
    }
    for (const db::SiteRow& s : h.tables.sites) {
        CHECK(s.kind != 9);
    }
}
