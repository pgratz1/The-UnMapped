#pragma once

// FA-01 integration (part 1): the functions fa_01_api.hpp declares under "Integration".
//
// World-level functions (render, artifacts_fatal, world_without_vassalage, resumed, generated_civs4) run the 0.34.0
// library. The scene cases were retired (lead ruling L-V6).

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "p3_04_engine_api.hpp"
#include "p5_06_figures_runs.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/alliances.hpp"
#include "worldgen/history/artifacts.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/engine.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/figures.hpp"
#include "worldgen/history/guilds.hpp"
#include "worldgen/history/orders.hpp"
#include "worldgen/history/inputs.hpp"
#include "worldgen/history/monsters.hpp"
#include "worldgen/history/pantheon.hpp"
#include "worldgen/history/peoples.hpp"
#include "worldgen/history/relations.hpp"
#include "worldgen/history/renaming.hpp"
#include "worldgen/history/roads.hpp"
#include "worldgen/history/vassalage.hpp"
#include "worldgen/stages/history.hpp"
#include "worldgen/stages/stage.hpp"
#include "worldgen/stages/testing.hpp"

namespace fa01api {

namespace impl {

namespace wh = worldgen::history;
namespace ws = worldgen::stages;

// The history stage's configuration (stages/history.cpp) with the FA-01 seams switchable.
struct Config {
    bool vassalage = true;        // VassalageSubsystem installed, conflict's and the alliances' view, conflict's terms
    bool alliance_view = true;    // artifacts.set_alliances(view) (only when alliance_seams is false)
    bool alliance_seams = true;   // artifacts.set_alliance_seams
    bool vassal_view = true;      // conflict.set_vassals (with vassalage)
    bool vassalage_set = true;    // artifacts.set_vassalage
    bool stop_after_artifacts = false;
    bool guilds = true;           // FA-03: GuildsSubsystem installed (as stages/history.cpp); off for FA-03's I0
    bool orders = true;           // FA-04: OrdersSubsystem installed (as stages/history.cpp); off for FA-04's I0
    bool order_view = true;       // FA-04a 1.8: conflict.set_orders(&orders); off for 6 items 1 and 12
    bool roads = true;            // P6-02: RoadsSubsystem installed and set as the views (as stages/history.cpp); off for I0
};

struct Stop {};

class StopAfter final : public wh::Subsystem {
public:
    explicit StopAfter(std::span<const wh::Step> steps) : steps_(steps.begin(), steps.end()) {}
    [[nodiscard]] std::span<const wh::Step> steps() const override { return steps_; }
    void run(wh::StepContext&) override { throw Stop{}; }

private:
    std::vector<wh::Step> steps_;
};

inline wh::HistoryResult stage(const wd::ContentSet& content, const wh::HistoryInputs& inputs, const Config& cfg) {
    const wh::EventCatalogue catalogue = wh::event_catalogue(content);
    const wh::RenamingTuning renaming_tuning = wh::renaming_tuning_from(content);
    wh::PeoplesSubsystem peoples;
    wh::PeoplesAwakening awakening(peoples);
    wh::ConflictSubsystem conflict(peoples, content);
    wh::MonstersSubsystem monsters(peoples, content);
    wh::RenamingSubsystem renaming(peoples, renaming_tuning, catalogue);
    peoples.set_wild(&monsters);
    renaming.set_monsters(&monsters);
    monsters.set_region_names(&renaming);
    wh::RelationsSubsystem relations(peoples, conflict, content, inputs);
    peoples.set_ledger(&relations);
    conflict.set_dispositions(&relations);
    wh::AlliancesSubsystem alliances(peoples, conflict, relations, content);
    conflict.set_alliances(&alliances);
    alliances.set_sites(&monsters);
    std::optional<wh::VassalageSubsystem> vassalage;
    if (cfg.vassalage) {
        vassalage.emplace(peoples, conflict, alliances, relations, content);
        if (cfg.vassal_view) {
            conflict.set_vassals(&*vassalage);
            alliances.set_vassals(&*vassalage);
        }
        conflict.set_vassal_terms(&*vassalage);
    }
    wh::FiguresSubsystem figures(peoples, content);
    conflict.set_figures(&figures);
    peoples.set_figures(&figures);
    monsters.set_figures(&figures);
    monsters.set_conflict(&conflict);
    monsters.set_alliances(&alliances);
    monsters.set_relations(&relations);
    alliances.set_figures(&figures);
    if (vassalage) vassalage->set_figures(&figures);
    figures.set_sites(&monsters);
    figures.set_conflict(&conflict);
    wh::PantheonSubsystem pantheon(peoples, content);
    pantheon.set_sites(&monsters);
    pantheon.set_figures(&figures);
    pantheon.set_alliances(&alliances);
    pantheon.set_conflict(&conflict);
    if (vassalage) pantheon.set_vassals(&*vassalage);   // FA-02 2.2, as stages/history.cpp
    peoples.set_divine(&pantheon);
    conflict.set_divine(&pantheon);
    // FA-03 3.1, 3.2, as stages/history.cpp. With cfg.guilds false the subsystem is built (its guild_kind rows are
    // written, 12.1) but not installed, so it never runs (FA-03 15 item 12).
    wh::GuildsSubsystem guilds(peoples, content);
    guilds.set_figures(&figures);
    guilds.set_pantheon(&pantheon);
    guilds.set_sites(&monsters);
    guilds.set_alliances(&alliances);
    if (vassalage) guilds.set_vassals(&*vassalage);
    guilds.set_conflict(&conflict);
    // FA-04 3.1, 3.4, as stages/history.cpp; with cfg.orders false it is built but not installed (16 item 14).
    wh::OrdersSubsystem orders(peoples, content);
    orders.set_figures(&figures);
    orders.set_pantheon(&pantheon);
    orders.set_sites(&monsters);
    orders.set_conflict(&conflict);
    orders.set_relations(&relations);
    orders.set_renaming(&renaming);
    conflict.set_orders(cfg.order_view ? &orders : nullptr);  // FA-04a 1.8, as stages/history.cpp
    wh::ArtifactsSubsystem artifacts(peoples, content);
    conflict.set_artifacts(&artifacts);
    monsters.set_artifacts(&artifacts);
    artifacts.set_figures(&figures);
    if (cfg.alliance_seams) {
        artifacts.set_alliance_seams(&alliances);
    } else if (cfg.alliance_view) {
        artifacts.set_alliances(static_cast<const wh::AllianceView*>(&alliances));
    }
    if (vassalage && cfg.vassalage_set) artifacts.set_vassalage(&*vassalage);
    artifacts.set_sites(&monsters);
    artifacts.set_divine(&pantheon);
    artifacts.set_conflict(&conflict);
    artifacts.set_relations(&relations);
    artifacts.set_pantheon(&pantheon);
    orders.set_artifacts(&artifacts);
    // P6-02 3.1, 3.3, as stages/history.cpp; with cfg.roads false it is built but neither installed nor set as a
    // view (19.2 item 14).
    wh::RoadsSubsystem roads(peoples, content);
    roads.set_conflict(&conflict);
    roads.set_relations(&relations);
    roads.set_sites(&monsters);
    if (cfg.roads) {
        peoples.set_roads(&roads);
        conflict.set_roads(&roads);
        relations.set_roads(&roads);
    }
    StopAfter stop(artifacts.steps());
    wh::EngineConfig config;
    config.awakening = &awakening;
    config.subsystems = {&peoples};
    if (cfg.roads) config.subsystems.push_back(&roads);
    for (wh::Subsystem* s : std::initializer_list<wh::Subsystem*>{&conflict, &renaming, &monsters, &relations, &alliances}) {
        config.subsystems.push_back(s);
    }
    if (vassalage) config.subsystems.push_back(&*vassalage);
    config.subsystems.push_back(&figures);
    config.subsystems.push_back(&pantheon);
    if (cfg.guilds) config.subsystems.push_back(&guilds);
    if (cfg.orders) config.subsystems.push_back(&orders);
    config.subsystems.push_back(&artifacts);
    if (cfg.stop_after_artifacts) config.subsystems.push_back(&stop);
    config.tension = {&conflict, &monsters, &pantheon};
    config.interventions = &pantheon;
    config.applier = &pantheon;
    config.catalogue = &catalogue;
    wh::HistoryResult result = wh::run_engine(content, inputs, config);
    result.region_names = renaming.sorted_rows();
    monsters.finish(inputs.params.span);
    result.beasts = monsters.beast_rows();
    result.monster_kinds = monsters.monster_kind_rows();
    result.beast_populations = monsters.beast_population_rows();
    result.monsters = monsters.monster_rows();
    result.sites = monsters.site_rows();
    relations.finish(inputs.params.span);
    result.race_relations = relations.race_relation_rows();
    result.settlement_races = relations.settlement_race_rows();
    result.figures = figures.figure_rows();
    result.books = figures.book_rows();
    result.factions = pantheon.faction_rows();
    result.artifact_kinds = artifacts.artifact_kind_rows();
    result.artifacts = artifacts.artifact_rows();
    result.artifact_holdings = artifacts.artifact_holding_rows();
    result.guild_kinds = guilds.guild_kind_rows();
    return result;
}

// The history stage entry of generate_world_with_stages (a plain function: its inputs are set here first).
struct Current {
    const wd::ContentSet* content = nullptr;
    Config cfg;
    std::string resume_from;   // a world file up to chronology: the history is resumed from it (P3-04 3.2)
};
inline Current& current() {
    static Current c;
    return c;
}
inline void history_entry(ws::StageContext& context) {
    const Current& c = current();
    if (!c.resume_from.empty()) {
        const worldgen::db::WorldReader r = chrono_test::open_world(c.resume_from);
        ws::write_history_result(context, stage(*c.content, wh::history_inputs_from_world(r, *c.content), c.cfg));
        return;
    }
    ws::write_history_result(context, stage(*c.content, wh::history_inputs_from(context), c.cfg));
}
inline std::string generate_with(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                 const std::string& file, const Config& cfg, const std::string& resume_from) {
    std::vector<ws::StageInfo> stages;
    for (const ws::StageInfo& s : ws::implemented_stages()) {
        stages.push_back(s.name == "history" ? ws::StageInfo{s.name, &history_entry} : s);
    }
    current().content = &content;
    current().cfg = cfg;
    current().resume_from = resume_from;
    const chrono_api::Params p = chrono_test::params_with(6000, chrono_test::races_of_text("all"));
    const std::string path = chrono_test::world_dir().file(file);
    const worldgen::WorldParams wp = chrono_test::world_params(seed, size, p, content);
    const auto st = ws::testing::generate_world_with_stages(wp, content, stages, path);
    current() = Current{};
    REQUIRE_MESSAGE(st.ok(), "generate_world_with_stages failed for " << file);
    return path;
}

inline std::string q(const std::string& s) { return "'" + s + "'"; }

}  // namespace impl

// --- World-level functions ----------------------------------------------------------------------------------------

// 12: ArtifactsSubsystem's first step with the setters as given (the history stage's configuration otherwise), on
// seed 0 at 512 with the shipped data and the two deed weights set in both records.
inline std::string artifacts_fatal(bool alliance_view, bool alliance_seams, bool vassal_view, bool vassalage_set,
                                   std::int64_t war_weight, std::int64_t betray_weight) {
    const std::string chrono = p511api::generated(0, 512, shipped(), "fatal-chrono", 1, "chronology");
    const worldgen::db::WorldReader r = chrono_test::open_world(chrono);
    const worldgen::history::HistoryInputs in = worldgen::history::history_inputs_from_world(r, shipped());
    std::vector<std::int64_t> w = {war_weight, 0, betray_weight, 0, 0, 0, 0};
    const wd::ContentSet content = p503api::with_history(
        shipped(), "artifacts",
        {{"deed_weight_warlike", p511bapi::weight_record(w)}, {"deed_weight_grasping", p511bapi::weight_record(w)}});
    impl::Config cfg;
    cfg.alliance_view = alliance_view;
    cfg.alliance_seams = alliance_seams;
    cfg.vassal_view = vassal_view;
    cfg.vassalage_set = vassalage_set;
    cfg.stop_after_artifacts = true;
    try {
        (void)impl::stage(content, in, cfg);
    } catch (const impl::Stop&) {
        return {};
    } catch (const worldgen::FatalError& e) {
        return e.what();
    }
    return {};
}

// The chronicle text of one event appended to a copy of a generated 0.34.0 world (shipped, then P5-11b's
// artifacts-small, seeds 0 to 9 at 512: the first holding an event of every cause kind): the kind's roles by name with entity types from event_kind_role, the values
// in seq order, the latest event of each cause kind as a cause; year, phase and region those of the last event.
inline std::string render(const std::string& key, const std::vector<std::pair<std::string, std::int64_t>>& parts,
                          const std::vector<std::int64_t>& values, const std::vector<std::string>& cause_keys,
                          std::uint64_t first_try, std::uint64_t tries) {
    namespace db = worldgen::db;
    using impl::q;
    for (std::uint64_t k_try = 0; k_try < std::min<std::uint64_t>(tries, 20U); ++k_try) {
        const std::uint64_t n_try = (first_try + k_try) % 20U;   // the search starts at the hint and wraps around
        // shipped seeds 0 to 9, then P5-11b's artifacts-small (every deed weight 1000) seeds 0 to 9
        const std::uint64_t seed = n_try % 10U;
        const std::string base = n_try < 10U ? generated(seed, 512, shipped(), "shipped")
                                             : generated(seed, 512, p511bapi::artifacts_small(), "deeds");
        const db::WorldReader r = chrono_test::open_world(base);
        std::map<std::string, std::int64_t> kind_id;
        for (const auto& k : chrono_test::rows_of(r, "event_kind")) kind_id[k.at(1).bytes] = k.at(0).integer;
        const auto ev = chrono_test::rows_of(r, "event");
        // A turned expulsion (P5-11b 5.) cites a corruption of the expelling realm with deed 4: that cause is
        // chosen and the event's `civilization` becomes the corrupted realm (names only; the template's choice
        // reads the values and the causes' kinds).
        const bool want_deed4 = key == "people_expelled" && values.size() >= 4U && values[3] == 1;   // turned
        std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> deed_of;   // 117 -> (deed, civilization)
        if (want_deed4) {
            const std::int64_t k117 = kind_id.at("artifact_corrupted");
            std::map<std::int64_t, std::int64_t> deed_seq;
            for (const auto& v : chrono_test::rows_of(r, "event_kind_value")) {
                if (v.at(0).integer == k117 && v.at(2).bytes == "deed") deed_seq[k117] = v.at(1).integer;
            }
            std::int64_t civ_role = 0;
            for (const auto& k : chrono_test::rows_of(r, "event_kind_role")) {
                if (k.at(0).integer == k117 && k.at(2).bytes == "civilization") civ_role = k.at(1).integer;
            }
            std::set<std::int64_t> is117;
            for (const auto& e : ev) {
                if (e.at(3).integer == k117) is117.insert(e.at(0).integer);
            }
            for (const auto& v : chrono_test::rows_of(r, "event_value")) {
                if (is117.count(v.at(0).integer) != 0U && v.at(1).integer == deed_seq[k117]) {
                    deed_of[v.at(0).integer].first = v.at(2).integer;
                }
            }
            for (const auto& p : chrono_test::rows_of(r, "event_participant")) {
                if (is117.count(p.at(0).integer) != 0U && p.at(2).integer == civ_role) {
                    deed_of[p.at(0).integer].second = p.at(4).integer;
                }
            }
        }
        std::int64_t civ_override = 0;
        std::vector<std::int64_t> causes;
        for (const std::string& ck : cause_keys) {
            std::int64_t last = 0;
            for (const auto& e : ev) {
                if (e.at(3).integer != kind_id.at(ck)) continue;
                const std::int64_t id = e.at(0).integer;
                if (want_deed4 && ck == "artifact_corrupted") {
                    if (deed_of[id].first != 4) continue;
                    civ_override = deed_of[id].second;
                }
                last = id;
            }
            if (last != 0) causes.push_back(last);
        }
        if (causes.size() != cause_keys.size()) continue;
        std::sort(causes.begin(), causes.end());
        causes.erase(std::unique(causes.begin(), causes.end()), causes.end());
        // An event of the kind already in the world with exactly these values (and every cause kind among its
        // causes) is rendered as it stands: the reader checks of the newer kinds (117's deed, its evil artifact)
        // hold for it by construction.
        {
            const std::int64_t kind = kind_id.at(key);
            std::map<std::int64_t, std::vector<std::int64_t>> vals;
            for (const auto& v : chrono_test::rows_of(r, "event_value")) vals[v.at(0).integer].push_back(v.at(2).integer);
            std::map<std::int64_t, std::set<std::int64_t>> cause_kinds;
            std::map<std::int64_t, std::int64_t> kind_of;
            for (const auto& e : ev) kind_of[e.at(0).integer] = e.at(3).integer;
            for (const auto& c : chrono_test::rows_of(r, "event_cause")) {
                cause_kinds[c.at(0).integer].insert(kind_of[c.at(1).integer]);
            }
            for (const auto& e : ev) {
                const std::int64_t id = e.at(0).integer;
                if (e.at(3).integer != kind || vals[id] != values) continue;
                bool all = true;
                for (const std::string& ck : cause_keys) all = all && cause_kinds[id].count(kind_id.at(ck)) != 0U;
                if (!all) continue;
                const auto view = worldgen::history::HistoryView::load(r);
                REQUIRE_MESSAGE(view.ok(), view.error().message);
                return worldgen::history::render_event(view.value(), id);
            }
        }
        const auto& lastev = ev.back();
        const std::int64_t id = lastev.at(0).integer + 1;
        const std::int64_t kind = kind_id.at(key);
        std::int64_t settlement = 0, region = lastev.at(5).integer;
        for (const auto& [role, entity] : parts) {
            if (role != "settlement") continue;
            settlement = entity;
            for (const auto& st : chrono_test::rows_of(r, "settlement")) {
                if (st.at(0).integer == entity) region = st.at(4).integer;
            }
        }
        std::string sql = "INSERT INTO event VALUES (" + std::to_string(id) + ", " +
                          std::to_string(lastev.at(1).integer) + ", " + std::to_string(lastev.at(2).integer) + ", " +
                          std::to_string(kind) + ", " + std::to_string(lastev.at(4).integer) + ", " +
                          std::to_string(region) + ", " + std::to_string(settlement) + ", 1);";
        std::int64_t seq = 1;
        for (const auto& [role, given] : parts) {
            const std::int64_t entity = role == "civilization" && civ_override != 0 ? civ_override : given;
            std::int64_t rid = 0, etype = 0;
            for (const auto& k : chrono_test::rows_of(r, "event_kind_role")) {
                if (k.at(0).integer == kind && k.at(2).bytes == role) {
                    rid = k.at(1).integer;
                    etype = k.at(3).integer;
                }
            }
            REQUIRE_MESSAGE(rid != 0, key << " has no role " << role);
            sql += "INSERT INTO event_participant VALUES (" + std::to_string(id) + ", " + std::to_string(seq++) + ", " +
                   std::to_string(rid) + ", " + std::to_string(etype) + ", " + std::to_string(entity) + ");";
        }
        for (std::size_t i = 0; i < values.size(); ++i) {
            sql += "INSERT INTO event_value VALUES (" + std::to_string(id) + ", " + std::to_string(i + 1) + ", " +
                   std::to_string(values[i]) + ");";
        }
        for (const std::int64_t c : causes) {
            sql += "INSERT INTO event_cause VALUES (" + std::to_string(id) + ", " + std::to_string(c) + ");";
        }
        static dbtest::TempDir dir("fa01-render");
        static int n = 0;
        const std::string path = dir.file("render-" + std::to_string(n++) + ".db");
        dbtest::write_file(path, dbtest::read_file(base));
        REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
        const db::WorldReader w = chrono_test::open_world(path);
        const auto view = worldgen::history::HistoryView::load(w);
        if (!view.ok()) {   // this world cannot hold the event (a reader check of its kind): try the next
            MESSAGE("render " << key << ": " << view.error().message);
            continue;
        }
        return worldgen::history::render_event(view.value(), id);
    }
    MESSAGE("render " << key << ": none of the " << std::min<std::uint64_t>(tries, 20U)
                      << " shipped or artifacts-small worlds searched (seeds 0 to 9 at 512) can hold it");
    return {};
}

// I0: the history stage with VassalageSubsystem not installed and no vassal view or terms set.
inline std::string world_without_vassalage(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                           const std::string& tag) {
    static std::map<std::string, std::string> cache;
    const std::string key = tag + "-" + std::to_string(seed) + "-" + std::to_string(size);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    impl::Config cfg;
    cfg.vassalage = false;
    const std::string path = impl::generate_with(seed, size, content, "fa01-off-" + key + ".db", cfg, "");
    cache[key] = path;
    return path;
}

// P3-04 16.3: the history resumed from a world generated up to chronology (the library's one resume point; `at`
// cannot be honoured: no seam stops a history inside its span, integration notes).
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                           std::int64_t at) {
    (void)at;
    const std::string chrono = generated(seed, size, content, tag + "-chrono", 1, "chronology");
    return impl::generate_with(seed, size, content, "fa01-resumed-" + tag + "-" + std::to_string(seed) + ".db",
                               impl::Config{}, chrono);
}

inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag) {
    return p506run::generated(seed, size, content, "fa01-" + tag, 4, 1);
}

}  // namespace fa01api
