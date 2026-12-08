#pragma once

// FA-01a integration (part 1): the function fa_01a_api.hpp declares under "Integration".
//
// render_bond appends one event of the given kind (and, for a rebellion, the claim citing it and the rebel's
// war_declared citing the claim, V8) to a copy of a generated 0.35.0 vassalage-small world of seeds 0 to 9 at 512
// that has a vassal row (V, O) open at the end, at the year of the world's last event, and renders it with
// render_event. A world whose readers refuse the appended event (or that lacks a cause of the pair) is skipped.

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace fa01aapi {

inline std::string render_bond(const std::string& key, const std::vector<std::int64_t>& values,
                               const std::vector<std::string>& cause_keys) {
    namespace db = worldgen::db;
    for (std::uint64_t seed = 0; seed < 10U; ++seed) {
        const std::string base = generated(seed, 512, small_content(), "small");
        const db::WorldReader r = chrono_test::open_world(base);
        std::map<std::string, std::int64_t> kind_id;
        for (const auto& k : chrono_test::rows_of(r, "event_kind")) kind_id[k.at(1).bytes] = k.at(0).integer;
        // role ids and entity types of each kind; value seq of each kind
        std::map<std::int64_t, std::map<std::string, std::pair<std::int64_t, std::int64_t>>> roles;
        for (const auto& k : chrono_test::rows_of(r, "event_kind_role")) {
            roles[k.at(0).integer][k.at(2).bytes] = {k.at(1).integer, k.at(3).integer};
        }
        std::map<std::int64_t, std::map<std::string, std::int64_t>> value_seq;
        for (const auto& v : chrono_test::rows_of(r, "event_kind_value")) {
            value_seq[v.at(0).integer][v.at(2).bytes] = v.at(1).integer;
        }
        const auto ev = chrono_test::rows_of(r, "event");
        std::map<std::int64_t, std::int64_t> kind_of;
        for (const auto& e : ev) kind_of[e.at(0).integer] = e.at(3).integer;
        std::map<std::int64_t, std::map<std::int64_t, std::int64_t>> part;   // event -> role id -> entity
        for (const auto& p : chrono_test::rows_of(r, "event_participant")) {
            part[p.at(0).integer][p.at(2).integer] = p.at(4).integer;
        }
        std::map<std::int64_t, std::map<std::int64_t, std::int64_t>> val;    // event -> seq -> value
        for (const auto& v : chrono_test::rows_of(r, "event_value")) val[v.at(0).integer][v.at(1).integer] = v.at(2).integer;
        const auto role_of = [&](std::int64_t e, const std::string& role) -> std::int64_t {
            const auto& rk = roles[kind_of[e]];
            const auto it = rk.find(role);
            if (it == rk.end()) return 0;
            const auto& pe = part[e];
            const auto jt = pe.find(it->second.first);
            return jt == pe.end() ? 0 : jt->second;
        };
        const auto value_of = [&](std::int64_t e, const std::string& k) -> std::int64_t {
            const auto& vs = value_seq[kind_of[e]];
            const auto it = vs.find(k);
            if (it == vs.end()) return -1;
            const auto& ve = val[e];
            const auto jt = ve.find(it->second);
            return jt == ve.end() ? -1 : jt->second;
        };
        const auto names = [&](std::int64_t e, std::int64_t c) {
            for (const auto& [role, entity] : part[e]) {
                (void)role;
                if (entity == c) return true;
            }
            return false;
        };
        // The bonds open at the end, in key order.
        struct Bond {
            std::int64_t v, o, since_event;
        };
        std::vector<Bond> bonds;
        for (const auto& row : chrono_test::rows_of(r, "relation")) {
            if (row.at(4).bytes != "vassal" || row.at(6).type != db::ValueType::null) continue;
            bonds.push_back({row.at(1).integer, row.at(3).integer, row.at(7).integer});
        }
        const auto& lastev = ev.back();
        const std::int64_t year = lastev.at(1).integer;
        for (const Bond& b : bonds) {
            // causes: the latest event of each cause kind of the pair
            std::int64_t enemy = 0;
            std::vector<std::int64_t> causes;
            bool all = true;
            for (const std::string& ck : cause_keys) {
                const auto kit = kind_id.find(ck);
                REQUIRE_MESSAGE(kit != kind_id.end(), "no kind " << ck);
                std::int64_t last = 0, last_enemy = 0;
                for (const auto& e : ev) {
                    const std::int64_t id = e.at(0).integer;
                    if (e.at(3).integer != kit->second) continue;
                    if (ck == "war_declared") {
                        const std::int64_t a = role_of(id, "attacker"), d = role_of(id, "defender");
                        if (a != b.o && d != b.o) continue;
                        const std::int64_t other = a == b.o ? d : a;
                        if (other == b.v) continue;
                        last = id;
                        last_enemy = other;
                    } else if (ck == "vassal_refused") {
                        if (role_of(id, "vassal") != b.v || role_of(id, "overlord") != b.o) continue;
                        if (value_of(id, "counted") != 1) continue;
                        last = id;
                    } else if (ck == "vassal_joined_war" || ck == "vassal_submitted") {
                        if (role_of(id, "vassal") != b.v || role_of(id, "overlord") != b.o) continue;
                        last = id;
                    } else {
                        if (!names(id, b.v) || !names(id, b.o)) continue;
                        last = id;
                    }
                }
                if (last == 0) {
                    all = false;
                    break;
                }
                causes.push_back(last);
                if (last_enemy != 0) enemy = last_enemy;
            }
            if (!all) continue;
            if (key == "vassal_tribute" || key == "vassal_freed" || key == "vassal_rebelled") causes.push_back(b.since_event);
            std::sort(causes.begin(), causes.end());
            causes.erase(std::unique(causes.begin(), causes.end()), causes.end());
            if (enemy == 0) {   // a third realm: the first civilization other than V and O
                for (const auto& c : chrono_test::rows_of(r, "civilization")) {
                    if (c.at(0).integer != b.v && c.at(0).integer != b.o) {
                        enemy = c.at(0).integer;
                        break;
                    }
                }
            }
            std::int64_t settlement = 0, region = lastev.at(5).integer;
            for (const auto& st : chrono_test::rows_of(r, "settlement")) {
                if (st.at(8).integer == b.v && st.at(12).type == db::ValueType::null) {
                    settlement = st.at(0).integer;
                    region = st.at(4).integer;
                    break;
                }
            }
            const std::int64_t kind = kind_id.at(key);
            const auto entity_for = [&](const std::string& role) -> std::int64_t {
                if (role == "vassal" || role == "payer" || role == "rebel" || role == "from") return b.v;
                if (role == "overlord" || role == "payee" || role == "to") return b.o;
                if (role == "enemy") return enemy;
                if (role == "settlement") return settlement;
                return 0;
            };
            const std::int64_t id = lastev.at(0).integer + 1;
            const auto event_sql = [&](std::int64_t eid, std::int64_t k) {
                return "INSERT INTO event VALUES (" + std::to_string(eid) + ", " + std::to_string(year) + ", " +
                       std::to_string(lastev.at(2).integer) + ", " + std::to_string(k) + ", " +
                       std::to_string(lastev.at(4).integer) + ", " + std::to_string(region) + ", " +
                       std::to_string(k == kind ? settlement : 0) + ", 1);";
            };
            const auto parts_sql = [&](std::int64_t eid, std::int64_t k,
                                       const std::vector<std::pair<std::string, std::int64_t>>& ps) {
                std::string s;
                std::int64_t seq = 1;
                for (const auto& [role, entity] : ps) {
                    const auto it = roles[k].find(role);
                    REQUIRE_MESSAGE(it != roles[k].end(), "kind " << k << " has no role " << role);
                    s += "INSERT INTO event_participant VALUES (" + std::to_string(eid) + ", " + std::to_string(seq++) +
                         ", " + std::to_string(it->second.first) + ", " + std::to_string(it->second.second) + ", " +
                         std::to_string(entity) + ");";
                }
                return s;
            };
            // the kind's roles in role-id order
            std::vector<std::pair<std::int64_t, std::string>> order;
            for (const auto& [role, rt] : roles[kind]) order.emplace_back(rt.first, role);
            std::sort(order.begin(), order.end());
            std::vector<std::pair<std::string, std::int64_t>> ps;
            bool missing = false;
            for (const auto& [rid, role] : order) {
                (void)rid;
                const std::int64_t ent = entity_for(role);
                if (ent == 0) missing = true;
                ps.emplace_back(role, ent);
            }
            if (missing) continue;
            std::string sql = event_sql(id, kind) + parts_sql(id, kind, ps);
            for (std::size_t i = 0; i < values.size(); ++i) {
                sql += "INSERT INTO event_value VALUES (" + std::to_string(id) + ", " + std::to_string(i + 1) + ", " +
                       std::to_string(values[i]) + ");";
            }
            for (const std::int64_t c : causes) {
                sql += "INSERT INTO event_cause VALUES (" + std::to_string(id) + ", " + std::to_string(c) + ");";
            }
            if (key == "vassal_rebelled") {   // V8: the claim citing it and the rebel's war citing the claim
                const std::int64_t claim = kind_id.at("claim"), war = kind_id.at("war_declared");
                sql += event_sql(id + 1, claim) + parts_sql(id + 1, claim, {{"claimant", b.v}, {"holder", b.o}}) +
                       "INSERT INTO event_cause VALUES (" + std::to_string(id + 1) + ", " + std::to_string(id) + ");";
                sql += event_sql(id + 2, war) + parts_sql(id + 2, war, {{"attacker", b.v}, {"defender", b.o}}) +
                       "INSERT INTO event_cause VALUES (" + std::to_string(id + 2) + ", " + std::to_string(id + 1) +
                       ");";
            }
            static dbtest::TempDir dir("fa01a-render");
            static int n = 0;
            const std::string path = dir.file("render-" + std::to_string(n++) + ".db");
            dbtest::write_file(path, dbtest::read_file(base));
            REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
            const db::WorldReader w = chrono_test::open_world(path);
            const auto view = worldgen::history::HistoryView::load(w);
            if (!view.ok()) {   // this bond cannot hold the event (a reader check of its kind): try the next
                MESSAGE("render_bond " << key << " seed " << seed << ": " << view.error().message);
                continue;
            }
            return worldgen::history::render_event(view.value(), id);
        }
    }
    MESSAGE("render_bond " << key << ": no vassalage-small world of seeds 0 to 9 at 512 can hold it");
    return {};
}

}  // namespace fa01aapi
