// P6-08d 8 and 9 (generator 0.58.0): the tuning definition derive.sky, 36
// required integer fields in the table's order, with the check sky_ranges;
// the data kind asterism with the kind checks asterism_shape and
// asterism_fit_unique.

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/derive/sky.hpp"

namespace worldgen::data {

namespace {

std::vector<std::string> words(std::span<const std::string_view> w) {
    std::vector<std::string> out;
    for (const std::string_view s : w) {
        out.emplace_back(s);
    }
    return out;
}

Schema point_schema() {
    std::vector<Field> f;
    f.push_back(Field::required("x", Type::integer(-9, 9)));
    f.push_back(Field::required("y", Type::integer(-9, 9)));
    return Schema(std::move(f));
}

Schema line_schema() {
    std::vector<Field> f;
    f.push_back(Field::required("a", Type::integer(1, 16)));
    f.push_back(Field::required("b", Type::integer(1, 16)));
    return Schema(std::move(f));
}

// One validated definition as the derive rules read it.
derive::SkyAsterism asterism_of(const Definition& d) {
    ContentSet one;
    KindContent kind;
    kind.kind = std::string(derive::SKY_ASTERISM_KIND);
    kind.definitions.push_back(d);
    one.kinds.push_back(std::move(kind));
    std::vector<derive::SkyAsterism> all = derive::sky_asterisms_from(one);
    return std::move(all.front());
}

}  // namespace

Schema derive_sky_schema() {
    std::vector<Field> fields;
    for (const derive::SkyFieldSpec& f : derive::sky_fields()) {
        fields.push_back(Field::required(std::string(f.name), Type::integer(f.min, f.max)));
    }
    std::vector<Check> checks{
        Check{"sky_ranges",
              [](const Record& r) -> std::optional<std::string> {
                  derive::SkyTuning t;
                  for (std::size_t k = 0; k < derive::SKY_FIELD_COUNT; ++k) {
                      derive::set_sky_field(t, k, r.get_int(derive::sky_fields()[k].name));
                  }
                  return derive::sky_ranges_problem(t);
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

Schema asterism_schema() {
    const std::array<std::string_view, 4> camps = {"any", "good", "neutral", "evil"};
    std::vector<Field> f;
    f.push_back(Field::required("name", Type::string(32)));
    f.push_back(Field::required("domain", Type::enumeration(words(derive::sky_domain_words()))));
    f.push_back(Field::required("camp", Type::enumeration(words(camps))));
    f.push_back(Field::required("race", Type::string(32, id_grammar())));
    f.push_back(Field::required("heart", Type::integer(1, 16)));
    f.push_back(Field::required("stars", Type::array(Type::record(point_schema()), 3, 16)));
    f.push_back(Field::required("lines", Type::array(Type::record(line_schema()), 2, 24)));
    return Schema(std::move(f));
}

std::vector<KindCheck> asterism_kind_checks() {
    std::vector<KindCheck> checks;
    checks.push_back(KindCheck{"asterism_shape", [](std::span<const Definition> defs) {
                                   std::vector<KindCheckFailure> out;
                                   for (std::size_t i = 0; i < defs.size(); ++i) {
                                       if (std::optional<std::string> p =
                                               derive::sky_asterism_shape_problem(asterism_of(defs[i]))) {
                                           out.push_back(KindCheckFailure{i, std::move(*p)});
                                       }
                                   }
                                   return out;
                               }});
    checks.push_back(KindCheck{"asterism_fit_unique", [](std::span<const Definition> defs) {
                                   std::vector<KindCheckFailure> out;
                                   for (std::size_t j = 0; j < defs.size(); ++j) {
                                       for (std::size_t i = 0; i < j; ++i) {
                                           const Record& a = defs[i].record;
                                           const Record& b = defs[j].record;
                                           if (a.get_string("domain") == b.get_string("domain") &&
                                               a.get_string("camp") == b.get_string("camp") &&
                                               a.get_string("race") == b.get_string("race")) {
                                               out.push_back(KindCheckFailure{
                                                   j, "asterisms " + defs[i].id + " and " + defs[j].id +
                                                          " fit the same gods"});
                                               break;
                                           }
                                       }
                                   }
                                   return out;
                               }});
    return checks;
}

}  // namespace worldgen::data
