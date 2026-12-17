// The data of P6-02 (spec docs/specs/p6-02-roads-passes-sea.md 10.3):
// definition history.roads with the checks roads_dispositions, roads_forms,
// roads_costs and roads_rich.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "data/text.hpp"
#include "worldgen/data/content.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/derive/sites.hpp"

namespace worldgen::data {

namespace {

using detail::int_text;

// The number of times `slot` occurs in `text`.
std::size_t count_of(std::string_view text, std::string_view slot) noexcept {
    std::size_t n = 0;
    for (std::size_t at = text.find(slot); at != std::string_view::npos; at = text.find(slot, at + slot.size())) {
        ++n;
    }
    return n;
}

}  // namespace

Schema history_roads_schema() {
    // 10.3, in the table's order.
    const auto i = [](std::string_view name, std::int64_t min, std::int64_t max) {
        return Field::required(std::string(name), Type::integer(min, max));
    };
    std::vector<Field> fields{
        i("enabled", 0, 1),
        i("road_cost", 1, 10),
        i("bridge_build", 1, 100),
        i("pass_build", 1, 100),
        i("cut_build", 1, 100),
        i("cut_max_height", 0, 1000000),
        i("cuts_max", 0, 15),
        i("road_max_borders", 1, 15),
        i("road_max_cost", 1, 1000),
        i("road_min_disposition", -2000, 2000),
        i("road_full_disposition", -2000, 2000),
        i("road_after_war_years", 0, 100000),
        i("trade_road_permille", 0, 1000),
        i("opening_permille", 0, 1000),
        i("realm_road_permille", 0, 1000),
        i("pass_road_permille", 0, 1000),
        i("realm_road_hops", 1, 16),
        i("realm_roads_max", 0, 16),
        i("roads_max", 0, 16),
        i("idle_years", 1, 100000),
        i("road_memory", 0, 1000),
        i("rich_permille", 0, 1000),
        i("rich_max_permille", 0, 1000),
        i("coast_min_cells", 1, 100000000),
        i("sail_cells", 1, 4096),
        i("sea_cost", 1, 100),
        i("harbour_permille", 0, 1000),
        i("harbour_alone_permille", 0, 10000),
        i("harbour_trade_permille", 0, 10000),
        i("harbour_kind_min", 1, 5),
        i("harbour_min_years", 0, 100000),  // L-R14: a negative value is refused
        i("harbours_max", 0, 8),
        i("voyages_first", 0, 8),
        i("voyage_permille", 0, 1000),
        i("landing_defense", 0, 10000),
        i("gate_floor_permille", 0, 500),
        Field::required("harbour_forms", Type::array(Type::string(64), 1, 4)),
    };
    std::vector<Check> checks{
        Check{"roads_dispositions",
              [](const Record& r) -> std::optional<std::string> {
                  const std::int64_t a = r.get_int("road_min_disposition");
                  const std::int64_t b = r.get_int("road_full_disposition");
                  if (a < b) {
                      return std::nullopt;
                  }
                  return "road_min_disposition " + int_text(a) + " is not below road_full_disposition " + int_text(b);
              }},
        Check{"roads_forms",
              [](const Record& r) -> std::optional<std::string> {
                  const std::vector<Value>& forms = r.get_array("harbour_forms");
                  for (std::size_t k = 0; k < forms.size(); ++k) {
                      const std::string& f = forms[k].as_string();
                      if (count_of(f, "{settlement}") != 1) {
                          return "harbour_forms[" + int_text(static_cast<std::int64_t>(k)) + "] '" + f +
                                 "' must contain {settlement} once";
                      }
                  }
                  return std::nullopt;
              }},
        Check{"roads_costs",
              [](const Record& r) -> std::optional<std::string> {
                  const std::int64_t a = r.get_int("pass_build");
                  const std::int64_t b = r.get_int("road_max_cost");
                  if (a <= b) {
                      return std::nullopt;
                  }
                  return "pass_build " + int_text(a) + " is above road_max_cost " + int_text(b);
              }},
        Check{"roads_rich",
              [](const Record& r) -> std::optional<std::string> {
                  const std::int64_t a = r.get_int("rich_permille");
                  const std::int64_t b = r.get_int("rich_max_permille");
                  if (a <= b) {
                      return std::nullopt;
                  }
                  return "rich_permille " + int_text(a) + " is above rich_max_permille " + int_text(b);
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data

namespace worldgen::data {

// P6-03 11: definition derive.routes, every field required, in the table's
// order, with the check routes_costs.
Schema derive_routes_schema() {
    const auto i = [](std::string_view name, std::int64_t min, std::int64_t max) {
        return Field::required(std::string(name), Type::integer(min, max));
    };
    std::vector<Field> fields{
        i("grade_ref_permille", 10, 1000),
        i("grade_cap_permille", 100, 5000),
        i("grade_max_permille", 10, 2000),
        i("shore_permille", 0, 10000),
        i("ford_cost", 0, 1000000),
        i("bridge_cost", 0, 1000000),
        i("wander_cells", 2, 64),
        i("wander_permille", 0, 1000),
        i("shared_permille", 100, 1000),
        i("steep_factor", 1, 100),
        i("cut_radius", 0, 32),
        i("end_radius", 0, 8),
        i("tier3_margin", 0, 1024),
        i("sea_shore_permille", 0, 10000),
        i("trail_max_cells", 1, 4096),
        i("trails_max", 0, 8),
        i("trail_margin", 0, 1024),
        i("max_settled", 1024, 67108864),
        i("bridge_cells", 0, 160),
        i("smooth_cells", 0, 64),
        i("smooth_pull_cells", 0, 1024),
        i("smooth_pull_permille", 0, 1000),
        i("smooth_offset_permille", 0, 500),
        i("smooth_trail_permille", 0, 1000),
        i("smooth_cost_permille", 0, 1000),
        i("near_cells", 0, 16),
        // Look round three (impl notes, "Joining roads"): optional, absent =
        // the earlier rule.
        Field::optional("shared_wander_permille", Type::integer(0, 1000), Value::integer(1000)),
        Field::optional("shared_walk", Type::integer(0, 1), Value::integer(0)),
        // Lead ruling L-N9 (impl notes, "Look round four"): optional, absent =
        // 0, the earlier rule; the range 0 to 1 is its data check.
        Field::optional("shared_ground", Type::integer(0, 1), Value::integer(0)),
        // P6-06a 2.6: the ferry of a road between two land bodies that no
        // bridge reaches; optional, absent = 0 (off, the earlier rule), a
        // present value in 1000 to 100000. No data check.
        Field::optional_off("ferry_permille", Type::integer(1000, 100000), Value::integer(0)),
    };
    std::vector<Check> checks{
        Check{"routes_costs",
              [](const Record& r) -> std::optional<std::string> {
                  const std::int64_t a = r.get_int("ford_cost");
                  const std::int64_t b = r.get_int("bridge_cost");
                  if (a <= b) {
                      return std::nullopt;
                  }
                  return "ford_cost " + detail::int_text(a) + " is above bridge_cost " + detail::int_text(b);
              }},
        // Audit A3: bounds the smoothing work (at most 16 straight lines of
        // at most smooth_pull_cells cells tried per smooth_cells positions).
        Check{"routes_smoothing",
              [](const Record& r) -> std::optional<std::string> {
                  const std::int64_t n = r.get_int("smooth_cells");
                  const std::int64_t p = r.get_int("smooth_pull_cells");
                  if (n == 0 || p <= 16 * n) {
                      return std::nullopt;
                  }
                  return "smooth_pull_cells " + detail::int_text(p) + " is above 16 times smooth_cells " +
                         detail::int_text(n);
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data

namespace worldgen::data {

// P6-04 10: definition derive.sites, every field required, in the table's
// order, with the check sites_rings (field rings, then tomb rings).
Schema derive_sites_schema() {
    const auto i = [](std::string_view name, std::int64_t min, std::int64_t max) {
        return Field::required(std::string(name), Type::integer(min, max));
    };
    std::vector<Field> fields{
        i("field_min_cells", 0, 64),
        i("field_max_cells", 1, 128),
        i("pass_field_cells", 1, 64),
        i("road_permille", 1000, 20000),
        i("barrow_min_dead", 1, 1000000),
        i("barrow_max_cells", 1, 32),
        i("tomb_min_cells", 0, 64),
        i("tomb_max_cells", 1, 128),
        i("caster_tomb_max_cells", 1, 64),
        i("grave_max_cells", 1, 64),
        i("settlement_gap_cells", 0, 16),
        i("fallback_factor", 1, 4),
    };
    std::vector<Check> checks{
        Check{"sites_rings",
              [](const Record& r) -> std::optional<std::string> {
                  // Spec 10: both messages, field rings first, when both fail
                  // (integration ruling L-S4: one check, the two joined by "; ").
                  std::string out;
                  const std::int64_t a = r.get_int("field_min_cells");
                  const std::int64_t b = r.get_int("field_max_cells");
                  if (a > b) {
                      out = "field_min_cells " + detail::int_text(a) + " is above field_max_cells " +
                            detail::int_text(b);
                  }
                  const std::int64_t c = r.get_int("tomb_min_cells");
                  const std::int64_t d = r.get_int("tomb_max_cells");
                  if (c > d) {
                      out += (out.empty() ? "" : "; ") + std::string("tomb_min_cells ") + detail::int_text(c) +
                             " is above tomb_max_cells " + detail::int_text(d);
                  }
                  if (out.empty()) {
                      return std::nullopt;
                  }
                  return out;
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data

namespace worldgen::data {

// P6-05 8: definition derive.marks, every field required, in the table's
// order, with the check marks_radii (each group's base against its max, in
// field order, then the blight radii; every failing message joined by "; ").
Schema derive_marks_schema() {
    const auto i = [](std::string_view name, std::int64_t min, std::int64_t max) {
        return Field::required(std::string(name), Type::integer(min, max));
    };
    std::vector<Field> fields;
    const auto group = [&](std::string_view g) {
        fields.push_back(i(std::string(g) + "_base", 1, 64));
        fields.push_back(i(std::string(g) + "_unit", 1, 100000));
        fields.push_back(i(std::string(g) + "_max", 1, 128));
    };
    group("battle");
    group("plague");
    group("famine");
    group("sack");
    group("ruin");
    fields.push_back(i("raid_min_dead", 0, 1000000));
    group("raid");  // P6-06a 3.2: a raid's mark by its dead
    group("ravage");
    group("refuge");
    fields.push_back(i("blight_radius_1", 1, 128));
    fields.push_back(i("blight_radius_2", 1, 128));
    fields.push_back(i("blight_radius_3", 1, 128));
    group("dark");
    group("horror");
    fields.push_back(i("relic_radius", 1, 64));
    std::vector<Check> checks{
        Check{"marks_radii",
              [](const Record& r) -> std::optional<std::string> {
                  std::string out;
                  const auto add = [&out](const std::string& m) { out += (out.empty() ? "" : "; ") + m; };
                  for (const char* g : {"battle", "plague", "famine", "sack", "ruin", "raid", "ravage", "refuge",
                                        "dark", "horror"}) {
                      const std::string b = std::string(g) + "_base", m = std::string(g) + "_max";
                      const std::int64_t a = r.get_int(b), c = r.get_int(m);
                      if (a > c) {
                          add(b + " " + detail::int_text(a) + " is above " + m + " " + detail::int_text(c));
                      }
                  }
                  for (int k = 1; k <= 2; ++k) {
                      const std::string lo = "blight_radius_" + detail::int_text(k);
                      const std::string hi = "blight_radius_" + detail::int_text(k + 1);
                      const std::int64_t a = r.get_int(lo), c = r.get_int(hi);
                      if (a > c) {
                          add(lo + " " + detail::int_text(a) + " is above " + hi + " " + detail::int_text(c));
                      }
                  }
                  if (out.empty()) {
                      return std::nullopt;
                  }
                  return out;
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data

namespace worldgen::data {

// P6-04a 10: definition derive.prizes, every field required, in the table's
// order; no cross-field check.
Schema derive_prizes_schema() {
    const auto i = [](std::string_view name, std::int64_t min, std::int64_t max) {
        return Field::required(std::string(name), Type::integer(min, max));
    };
    std::vector<Field> fields;
    fields.push_back(i("lure_cells", 0, 256));
    // Lead ruling L-P11: optional, absent = 0 = the earlier rule (own region only).
    fields.push_back(Field::optional("lure_neighbours", Type::integer(0, 1), Value::integer(0)));
    fields.push_back(i("den_max_cells", 1, 64));
    fields.push_back(i("den_menace_min", 0, 1000));
    fields.push_back(i("ended_temple_relics", 0, 1));
    fields.push_back(i("lesser_max", 0, 4));
    for (const char* f : {"cache_sacked", "cache_overrun", "cache_plague", "cache_famine", "cache_left", "cache_fled",
                          "order_arms", "tower_staff", "temple_relic", "smithwork", "leavings", "spoils", "ore",
                          "ore_lost", "mine_smith", "offerings", "sanctum_relic", "grave_goods", "regalia",
                          "caster_staff", "barrow_arms", "town_worth_permille", "leavings_worth_permille"}) {
        fields.push_back(i(f, 0, 1000));
    }
    fields.push_back(i("ore_worth_per_level", 1, 100000));
    fields.push_back(i("offerings_worth", 1, 100000));
    fields.push_back(i("grave_worth_permille", 0, 1000));
    fields.push_back(i("worth_max", 1, 1000000000));
    fields.push_back(i("long_reign_years", 1, 1000));
    // Lead ruling L-P10: optional, absent = 0 = no floor item.
    fields.push_back(Field::optional("floor_item", Type::integer(0, 1), Value::integer(0)));
    // P6-07b 7.1: the ten fields of the floor of findables, each optional, absent = 0 = off.
    for (const derive::PrizesField& f : derive::prizes_fields()) {
        if (f.late) {
            fields.push_back(Field::optional(std::string(f.name), Type::integer(f.min, f.max), Value::integer(0)));
        }
    }
    return Schema(std::move(fields), {});
}

// P6-06 7: definition derive.spellbooks, six switches int(0, 1), every field
// required, in the table's order; no cross-field check.
Schema derive_spellbooks_schema() {
    std::vector<Field> fields;
    for (const char* name : {"tomb_copy", "guild_copy", "lore_temple_copy", "sanctum_copy", "plunder", "remnant"}) {
        fields.push_back(Field::required(std::string(name), Type::integer(0, 1)));
    }
    return Schema(std::move(fields), {});
}

}  // namespace worldgen::data
