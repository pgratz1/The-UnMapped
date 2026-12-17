// P6-07a 8 (generator 0.53.0): the tuning definition derive.rock, 59 required
// integer fields in the table's order, with the check rock_shares (every
// failing message joined by "; ").

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/schema.hpp"
#include "worldgen/derive/rock.hpp"

namespace worldgen::data {

Schema derive_rock_schema() {
    std::vector<Field> fields;
    for (const derive::RockFieldSpec& f : derive::rock_fields()) {
        fields.push_back(Field::required(f.name, Type::integer(f.min, f.max)));
    }
    std::vector<Check> checks{
        Check{"rock_shares",
              [](const Record& r) -> std::optional<std::string> {
                  derive::RockTuning t;
                  for (std::size_t k = 0; k < derive::ROCK_FIELD_COUNT; ++k) {
                      derive::set_rock_field(t, k, r.get_int(derive::rock_fields()[k].name));
                  }
                  return derive::rock_shares_problem(t);
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data
