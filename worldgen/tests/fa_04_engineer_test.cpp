// The generator engineer's checks of FA-04 (the independent tests are the
// test writer's): the shipped tuning and culture forms load, the catalogue
// rows of kinds 136 to 141, a generated 512 world with orders read by both
// history readers and the timeline, a hunt founding (r2), and the zero
// tuning writing no order.

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>
#include <string_view>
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
    CHECK(t.founders[5] == std::vector<std::int64_t>{1, 2});  // hunt: hero, champion (r2)
    CHECK(t.emblems[5].size() == 12U);
    CHECK(t.found_permille[5] >= 1);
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
    REQUIRE(c.find("order_founded")->find_role("monster") != nullptr);  // r2
    CHECK(c.find("order_founded")->find_role("monster")->seq == 9);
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

namespace {

std::int64_t role_of(const wh::HistoryView::Event& e, const wh::KindDef& k, std::string_view name) {
    const wh::RoleDef* r = k.find_role(name);
    for (const db::EventParticipantRow& p : e.participants) {
        if (r != nullptr && p.role == r->seq) {
            return p.entity_id;
        }
    }
    return 0;
}

std::int64_t value_of(const wh::HistoryView::Event& e, const wh::KindDef& k, std::string_view name) {
    const std::int64_t seq = k.value_seq(name);
    return seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)]
                                                                         : -1;
}

}  // namespace

// r2: a hunt order (charge 6) is founded by the slayer of a 88 for the slayer's realm, names the monster, is sworn
// to the realm, and its founder was the realm's hero (fit 1) or champion (fit 2).
TEST_CASE("fa-04 engineer: a hunt founding") {
    std::int64_t hunts = 0;
    // Integration part 2 (calibration round 2: hunt 1000, border 250): seeds 1 to 3 hold no hunt order any more; the
    // default 512 seeds with one are 0 and 4 (fa_04_orders_reference.py check-world on seeds 0 to 9).
    for (const std::uint64_t seed : {0U, 4U}) {
        WorldSpec spec;
        spec.name = "fa04-engineer-hunt-s" + std::to_string(seed) + "-512";
        spec.seed = seed;
        const std::string path = world(spec);
        const db::WorldReader r = open_reader(path);
        const wh::LoadedHistory h = load(r);  // both readers (O7 with its charge 6 rules)
        const wh::KindDef& founded = *h.view.catalogue().find("order_founded");
        const wh::KindDef& slain = *h.view.catalogue().find("monster_slain_by_hero");
        for (const wh::HistoryView::Event& e : h.view.events()) {
            if (e.row.kind != founded.id || value_of(e, founded, "charge") != 6) {
                continue;
            }
            ++hunts;
            const std::int64_t o = role_of(e, founded, "order");
            const std::int64_t c = role_of(e, founded, "civilization");
            const std::int64_t f = role_of(e, founded, "founder");
            const std::int64_t m = role_of(e, founded, "monster");
            const std::int64_t fit = value_of(e, founded, "fit");
            CHECK((fit == 1 || fit == 2));
            CHECK(m != 0);
            CHECK(role_of(e, founded, "foe") == 0);
            CHECK(role_of(e, founded, "artifact") == 0);
            REQUIRE(e.causes.size() == 1U);
            const wh::HistoryView::Event* x = h.view.event(e.causes.front());
            REQUIRE(x != nullptr);
            CHECK(x->row.kind == slain.id);
            CHECK(role_of(*x, slain, "hero") == f);
            CHECK(role_of(*x, slain, "slayer") == c);
            CHECK(role_of(*x, slain, "monster") == m);
            for (const db::FigureRow& g : h.tables.figures) {
                if (g.id == f) {
                    CHECK(g.role == (fit == 1 ? 4 : 6));
                    CHECK(g.civ == c);
                }
            }
            std::int64_t sworn = 0;
            for (const db::RelationRow& rel : h.tables.relations) {
                if (rel.kind == "sworn" && rel.a_id == o) {
                    ++sworn;
                    CHECK(rel.b_type == 3);
                    CHECK(rel.b_id == c);
                }
            }
            CHECK(sworn == 1);
            CHECK(h.timeline.order_charge_of(o) == 6);
            CHECK(wh::order_charge_word(6) == "hunt");
            const std::string text = wh::render_event(h.view, e.row.id);
            CHECK_MESSAGE(text.find("sworn to hunt what preys on the realm, having slain ") != std::string::npos, text);
            const std::string* mn = h.view.name(wh::EntityType::monster, m);
            REQUIRE(mn != nullptr);
            CHECK_MESSAGE(text.find(mn->substr(1)) != std::string::npos, text);  // a leading "The" is lower-cased
        }
    }
    CHECK(hunts >= 1);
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
