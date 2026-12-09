#pragma once

// The knightly orders (spec docs/specs/fa-04-knightly-orders.md): an order
// is founded by a ruler, a hero or a god's champion on an occasion of the
// chronicle (the end of a great war, a battle won at a pass, a champion,
// mark or faith of its god, a horror sealed, a relic made, a monster slain
// by the realm's hero or champion), is sworn to a realm, a fortress, a god,
// a sealed lair or an artifact by its charge,
// keeps a seat (a site of kind 9), serves its founding realm, fights beside
// it (a record only), takes masters, opens chapters in realms of its god's
// faith, and when its realm falls keeps watch, goes into exile or is
// disbanded.
//
// OrdersSubsystem runs in steps T4, T6 (the last year only) and Q4 after
// GuildsSubsystem (3.1). Keyed draws only (streams hist.orders.*); integer
// arithmetic only; members hold ids. It changes State only through
// open_relation and close_relation (kinds sworn, serves and chapter); order
// factions are appended through the pantheon's add_faction_seam and kept
// current through order_state_seam, seats through the monsters' site seams,
// a ruler named by the founding deed through the figures' found_order.

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/engine.hpp"
#include "worldgen/history/names.hpp"
#include "worldgen/history/renaming.hpp"

namespace worldgen::history {

class ArtifactsSubsystem;
class ConflictSubsystem;
class DispositionView;
class FiguresSubsystem;
class MonstersSubsystem;
class PantheonSubsystem;
class PeoplesSubsystem;
class RenamingSubsystem;

// Charges (2.1), codes 1 to 6 (faction.subkind of an order; 6 hunt from r2).
inline constexpr std::int64_t ORDER_CHARGES = 6;
enum OrderCharge : std::int64_t {
    BORDER_ORDER = 1,
    PASS_ORDER = 2,
    HOLY_ORDER = 3,
    HORROR_ORDER = 4,
    RELIC_ORDER = 5,
    HUNT_ORDER = 6
};

// Definition history.orders (11.3), field for field; arrays by charge - 1.
// The defaults are the code default of a hand-made tuning: nothing happens
// (I0).
struct OrdersTuning {
    std::int64_t enabled = 0;
    std::int64_t open_permille = 0, close_permille = 1000;
    std::int64_t great_war_battles = 1, great_war_years = 1;
    std::array<std::int64_t, 6> found_permille{};
    std::array<std::vector<std::int64_t>, 6> founders{std::vector<std::int64_t>{0}, std::vector<std::int64_t>{0},
                                                      std::vector<std::int64_t>{0}, std::vector<std::int64_t>{0},
                                                      std::vector<std::int64_t>{0},
                                                      std::vector<std::int64_t>{1}};  // fit codes 0 to 2; hunt [hero]
    std::int64_t realm_orders_max = 1, world_orders_max = 1, seat_spacing = 0;
    std::int64_t fate_watch = 0, fate_exile = 0, fate_end = 1000;
    std::int64_t master_permille = 0, chapter_permille = 0, chapter_max = 0;
    // FA-04a 7.1: an order's term in battle (1.2); 0 with a hand-made tuning.
    std::int64_t battle_permille = 0, seat_battle_permille = 0, master_battle_permille = 0, side_battle_max = 0;
    // FA-05 10 (C1) and 11 (C2): 0 with a hand-made tuning.
    std::int64_t late_window = 0, hunt_seat_only = 0;
    std::array<std::vector<std::string>, 6> emblems;
    std::vector<std::string> default_forms, default_holy_forms, default_seat_forms;

    friend bool operator==(const OrdersTuning&, const OrdersTuning&) = default;
};

// A culture's order forms (11.4), by culture key; empty lists fall back to
// the tuning's defaults.
struct OrderCultureForms {
    std::string culture;
    std::vector<std::string> forms, holy_forms, seat_forms;

    friend bool operator==(const OrderCultureForms&, const OrderCultureForms&) = default;
};

// The loaded tuning and culture forms (culture key order). FatalError
// "history: tuning: the content has no definition history.orders" when the
// tuning is absent.
[[nodiscard]] OrdersTuning orders_tuning_from(const data::ContentSet& content);
[[nodiscard]] std::vector<OrderCultureForms> order_culture_forms_from(const data::ContentSet& content);
// FA-04a 3.7 (FA-05 7 item 8, FA-04a audit A1): the 140's `vacancy` from the
// kind key of its cause: 0 a death, 2 an exile, 3 the founding, 1 anything
// else. Used by the subsystem and by reader check O11.
[[nodiscard]] constexpr std::int64_t vacancy_of(std::string_view cause_kind) noexcept {
    return cause_kind == "figure_died" ? 0 : cause_kind == "exiled" ? 2 : cause_kind == "order_founded" ? 3 : 1;
}

// Counts for the calibration sweep: not stored in the world.
struct OrdersStats {
    std::int64_t founded = 0, record = 0;
    std::array<std::int64_t, 6> by_charge{};  // index charge - 1 (charges 1 to 6)
    std::array<std::int64_t, 3> by_fit{};
    std::array<std::int64_t, 3> fates{};      // 139 outcomes watch, exile, disbanded
    std::array<std::int64_t, 2> seats_lost{};  // 138 outcomes rebuilt, disbanded
    std::int64_t fought = 0, masters = 0, chapters_opened = 0, chapters_closed = 0;
    std::int64_t fought_decisive = 0, fought_at_seat = 0;  // FA-04a 2
    std::int64_t occasions = 0, draws = 0;
};

class OrdersSubsystem final : public Subsystem, public OrderBattleView {
public:
    OrdersSubsystem(PeoplesSubsystem& peoples, const data::ContentSet& content);
    // Test seam: a hand-made tuning and culture forms.
    OrdersSubsystem(PeoplesSubsystem& peoples, OrdersTuning tuning, std::vector<OrderCultureForms> forms);
    OrdersSubsystem(const OrdersSubsystem&) = delete;
    OrdersSubsystem& operator=(const OrdersSubsystem&) = delete;

    // 3.4: set once by the stage. Figures, pantheon and sites are required
    // when the orders are enabled (fatal at the first pass without them).
    void set_figures(FiguresSubsystem* figures) noexcept { figures_ = figures; }
    void set_pantheon(PantheonSubsystem* pantheon) noexcept { pantheon_ = pantheon; }
    void set_sites(MonstersSubsystem* monsters) noexcept { sites_ = monsters; }
    void set_conflict(const ConflictSubsystem* conflict) noexcept { conflict_ = conflict; }      // nullptr: no border occasion
    void set_artifacts(const ArtifactsSubsystem* artifacts) noexcept { artifacts_ = artifacts; }  // nullptr: no relic occasion
    void set_relations(const DispositionView* relations) noexcept { relations_ = relations; }     // nullptr: host class 3 empty
    void set_renaming(const RenamingSubsystem* renaming) noexcept { renaming_ = renaming; }       // nullptr: the region's name

    [[nodiscard]] std::span<const Step> steps() const override;  // T4, T6, Q4
    void run(StepContext& context) override;

    [[nodiscard]] const OrdersTuning& tuning() const noexcept { return tuning_; }
    [[nodiscard]] const OrdersStats& stats() const noexcept { return stats_; }

    // FA-04a 1.2: the orders fighting beside principal civ in a battle in
    // region (ascending faction id; no draw) and the cap of a side's term.
    // Empty when the orders are off or side_battle_max is 0.
    [[nodiscard]] std::vector<OrderTerm> battle_terms(const StepContext& context, std::int64_t civ,
                                                      std::int64_t region) const override;
    [[nodiscard]] std::int64_t side_battle_max() const override { return tuning_.side_battle_max; }

private:
    // Order states (faction.status of kind 3, 6.4).
    enum OrderState : std::int64_t { SERVING = 1, DISBANDED = 3, IN_EXILE = 4, WATCH = 5 };
    struct Order {
        std::int64_t id = 0, charge = 0, civ = 0, god = 0, culture = 0;
        std::int64_t oath_type = 0, oath = 0;          // the sworn row's b
        std::int64_t seat = 0;                         // H(o), the open kind 9 site (0 none once disbanded)
        std::int64_t seat_event = 0;                   // the event that opened H(o)
        std::int64_t serves = 0, serves_event = 0;     // S(o) and the event that opened the serves row
        std::int64_t founding_event = 0, last_event = 0;
        std::int64_t state = SERVING;
        std::uint64_t created_serial = 0;
        std::string name, emblem;
    };
    // An occasion entry of 3.3 (e, c, ch) with its extra.
    struct Entry {
        std::int64_t event = 0, civ = 0, charge = 0;
        std::int64_t war = 0, foe = 0;         // ch 1: the index + 1 of the war in wars(), the other principal
        std::int64_t region = 0;               // ch 2: the battle's region
        std::int64_t god = 0, site = 0;        // ch 3: the god and the shrine or temple (0 none)
        std::int64_t lair = 0, settlement = 0; // ch 4
        std::int64_t artifact = 0;             // ch 5
        std::int64_t slayer = 0, monster = 0;  // ch 6: the 88's hero and monster (r2)
    };
    // A seat place (5): a town (settlement != 0) or a wild cell.
    struct Place {
        std::int64_t settlement = 0, region = 0, x = 0, y = 0;
    };
    struct Founder {
        std::int64_t figure = 0, fit = 0;
        bool record_reign = false;  // fit 0 with no recorded reign: the deed records it
    };

    void prepare(const StepContext& context);
    void require_seams() const;
    [[nodiscard]] bool live(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] bool budget(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t over_step(const StepContext& context, std::int64_t p) const;
    [[nodiscard]] bool free_town(const StepContext& context, std::int64_t settlement, std::int64_t civ) const;
    [[nodiscard]] std::int64_t cap_of(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t most_populous_free(const StepContext& context, std::int64_t civ,
                                                  std::int64_t region) const;
    [[nodiscard]] std::int64_t population(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t master_of(std::int64_t order) const;  // M(o) now, 0 none
    [[nodiscard]] bool is_master(std::int64_t figure) const;          // M(o') of an order not ended
    [[nodiscard]] std::int64_t serving_count(std::int64_t civ) const;
    [[nodiscard]] Place town_place(const StepContext& context, std::int64_t settlement) const;
    [[nodiscard]] std::optional<Place> new_seat_place(const StepContext& context, std::int64_t civ) const;  // 5.2
    // FA-05 10 (C1): Y_open(c) and Y_close(c) (the world's window unless late_window is 1 and c's race awakened
    // after Y_open).
    [[nodiscard]] std::pair<std::int64_t, std::int64_t> window_of(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::set<std::int64_t> foes_of(std::int64_t civ) const;  // FA-04a 3.4 (FA-05 7 item 11)
    [[nodiscard]] bool exposed(const StepContext& context, std::int64_t settlement,
                               const std::set<std::int64_t>& foes) const;  // FA-04a 3.4
    [[nodiscard]] bool near_region(const StepContext& context, std::int64_t battle_region, std::int64_t seat_region) const;
    void touch(std::int64_t order, std::int64_t event);

    // 3.3.
    void scan(const StepContext& context);
    // 4.
    void foundings(StepContext& context);
    void record_founding(StepContext& context);
    [[nodiscard]] std::optional<Founder> founder_for(const StepContext& context, std::int64_t charge,
                                                     std::int64_t civ) const;
    [[nodiscard]] std::optional<Founder> hunt_founder(const Entry& entry) const;  // 2.2 "Charge 6"
    [[nodiscard]] bool fit_ok(std::int64_t figure, std::int64_t fit) const;       // 2.2 rows 1 and 2
    [[nodiscard]] std::optional<Place> seat_place(const StepContext& context, const Entry& entry) const;  // 5.1
    void found(StepContext& context, const Entry& entry, const Founder& founder, const Place& place, bool record,
               std::int64_t cause);
    // 4.6 (orders_names.cpp).
    struct NameResult {
        std::string name, emblem;
    };
    [[nodiscard]] std::string place_name(const StepContext& context, const Place& place) const;
    [[nodiscard]] NameResult order_name(const StepContext& context, std::int64_t order, std::int64_t charge,
                                        std::int64_t culture, std::int64_t god, const std::string& place);
    [[nodiscard]] std::string seat_name(const StepContext& context, std::int64_t site, std::int64_t culture,
                                        const std::string& emblem, const std::string& place);
    // 5, 6.
    void open_seat(StepContext& context, std::int64_t site, std::int64_t order, const Place& place,
                   std::int64_t civ, std::int64_t event);
    void end_seat(StepContext& context, std::int64_t order, std::int64_t event, std::int64_t ending);
    void disband(StepContext& context, std::int64_t order, std::int64_t event);
    [[nodiscard]] std::int64_t host_for(const StepContext& context, const Order& order, std::int64_t fallen,
                                        std::int64_t ending) const;
    void fallen(StepContext& context, bool last_year);
    void seats_lost(StepContext& context);
    // 7, 8, 9.
    void fought(StepContext& context);
    void masters(StepContext& context);
    void chapters(StepContext& context);
    void chapter_closings(StepContext& context);
    void close_chapter(StepContext& context, std::int64_t order, std::int64_t settlement, std::int64_t event);

    PeoplesSubsystem& peoples_;
    OrdersTuning tuning_;
    std::vector<OrderCultureForms> forms_;
    FiguresSubsystem* figures_ = nullptr;
    PantheonSubsystem* pantheon_ = nullptr;
    MonstersSubsystem* sites_ = nullptr;
    const ConflictSubsystem* conflict_ = nullptr;
    const ArtifactsSubsystem* artifacts_ = nullptr;
    const DispositionView* relations_ = nullptr;
    const RenamingSubsystem* renaming_ = nullptr;

    bool prepared_ = false;
    std::array<std::uint64_t, 6> keys_{};
    std::int64_t end_year_ = 0, y_open_ = 0, y_close_ = 0;
    std::map<std::int64_t, std::int64_t> awakening_;  // FA-05 10: race id -> awakening year (present races)
    std::map<std::int64_t, std::size_t> culture_forms_;  // culture id -> index into forms_

    std::map<std::int64_t, Order> orders_;                                    // by faction id
    std::map<std::int64_t, std::int64_t> seats_;                              // open seat site -> faction
    std::set<std::int64_t> seat_towns_;                                       // towns with an open seat
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> chapters_;  // (order, settlement) -> opening event
    std::set<std::pair<std::int64_t, std::int64_t>> fought_;                  // (order, war declaration)
    std::map<std::int64_t, std::int64_t> masters_;                            // the last named master
    std::set<std::int64_t> sworn_lairs_, sworn_artifacts_;
    std::int64_t scanned_ = 0;
    std::vector<Entry> entries_;                 // the scan's occasions, this pass
    std::int64_t parts_seen_ = 0;                // FA-04a 2: the last battle of conflict's order parts read
    bool swept_ = false;
    std::string fallback_text_;
    OrdersStats stats_;
};

}  // namespace worldgen::history
