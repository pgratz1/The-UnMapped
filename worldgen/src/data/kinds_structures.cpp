// P6-09 13 to 15 (generator 0.59.0): the data kinds structure_kit and
// structure_style and the tuning definition derive.structures.

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/schema.hpp"
#include "worldgen/derive/structures.hpp"

namespace worldgen::data {

namespace {

template <class Specs>
std::vector<Field> fields_of(const Specs& specs) {
    std::vector<Field> out;
    for (const derive::StructureFieldSpec& f : specs) {
        if (f.optional) {  // P6-09d 10: an absent line gives the earlier rule
            out.push_back(Field::optional(std::string(f.name), Type::integer(f.min, f.max), Value::integer(f.absent)));
        } else {
            out.push_back(Field::required(std::string(f.name), Type::integer(f.min, f.max)));
        }
    }
    return out;
}

}  // namespace

Schema structure_kit_schema() {
    std::vector<Check> checks{
        Check{"structure_kit_values",
              [](const Record& r) -> std::optional<std::string> {
                  derive::StructureKit k;
                  for (std::size_t i = 0; i < derive::STRUCTURE_KIT_FIELD_COUNT; ++i) {
                      derive::set_structure_kit_field(k, i, r.get_int(derive::structure_kit_fields()[i].name));
                  }
                  return derive::structure_kit_values_problem(k);
              }},
    };
    return Schema(fields_of(derive::structure_kit_fields()), std::move(checks));
}

Schema structure_style_schema() {
    std::vector<Check> checks{
        Check{"structure_style_values",
              [](const Record& r) -> std::optional<std::string> {
                  derive::StructureStyle s;
                  for (std::size_t i = 0; i < derive::STRUCTURE_STYLE_FIELD_COUNT; ++i) {
                      derive::set_structure_style_field(s, i, r.get_int(derive::structure_style_fields()[i].name));
                  }
                  return derive::structure_style_values_problem(s);
              }},
    };
    return Schema(fields_of(derive::structure_style_fields()), std::move(checks));
}

Schema derive_structures_schema() {
    std::vector<Check> checks{
        Check{"structures_order",
              [](const Record& r) -> std::optional<std::string> {
                  derive::StructuresTuning t;
                  for (std::size_t k = 0; k < derive::STRUCTURES_FIELD_COUNT; ++k) {
                      derive::set_structures_field(t, k, r.get_int(derive::structures_fields()[k].name));
                  }
                  return derive::structures_order_problem(t);
              }},
    };
    return Schema(fields_of(derive::structures_fields()), std::move(checks));
}

}  // namespace worldgen::data
