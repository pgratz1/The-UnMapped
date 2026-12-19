// P6-08 14 and 15 (generator 0.54.0; P6-08b 12, 13 at 0.55.0: nine and 26
// optional fields): the data kind plan_kit (33 required
// integer fields, with the check plan_kit_values) and the tuning definition
// derive.plans (74 required integer fields, with the checks plans_order and
// plans_values; every failing message joined by "; ").

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/schema.hpp"
#include "worldgen/derive/plans.hpp"

namespace worldgen::data {

namespace {

// P6-08b 12, 13: an optional field takes its absent value (the 0.54.0 rule);
// an "off" field's absent value is a sentinel outside its range.
Field field_of(const derive::PlanFieldSpec& f) {
    if (!f.optional) {
        return Field::required(f.name, Type::integer(f.min, f.max));
    }
    if (f.off) {
        return Field::optional_off(f.name, Type::integer(f.min, f.max), Value::integer(f.absent));
    }
    return Field::optional(f.name, Type::integer(f.min, f.max), Value::integer(f.absent));
}

}  // namespace

Schema derive_plans_schema() {
    std::vector<Field> fields;
    for (const derive::PlanFieldSpec& f : derive::plans_fields()) {
        fields.push_back(field_of(f));
    }
    const auto tuning = [](const Record& r) {
        derive::PlansTuning t;
        for (std::size_t k = 0; k < derive::PLANS_FIELD_COUNT; ++k) {
            derive::set_plans_field(t, k, r.get_int(derive::plans_fields()[k].name));
        }
        return t;
    };
    std::vector<Check> checks{
        Check{"plans_order", [tuning](const Record& r) { return derive::plans_order_problem(tuning(r)); }},
        Check{"plans_values", [tuning](const Record& r) { return derive::plans_values_problem(tuning(r)); }},
    };
    return Schema(std::move(fields), std::move(checks));
}

Schema plan_kit_schema() {
    std::vector<Field> fields;
    for (const derive::PlanFieldSpec& f : derive::plan_kit_fields()) {
        fields.push_back(field_of(f));
    }
    std::vector<Check> checks{
        Check{"plan_kit_values",
              [](const Record& r) -> std::optional<std::string> {
                  derive::PlanKit k;
                  for (std::size_t i = 0; i < derive::PLAN_KIT_FIELD_COUNT; ++i) {
                      derive::set_plan_kit_field(k, i, r.get_int(derive::plan_kit_fields()[i].name));
                  }
                  return derive::plan_kit_values_problem(k);
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data
