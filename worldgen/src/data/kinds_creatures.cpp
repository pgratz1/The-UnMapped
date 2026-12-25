// P6-08a 9 to 11 (generator 0.57.0): the data kind creature and the tuning
// definitions derive.moods and derive.creatures.

#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/creatures.hpp"
#include "worldgen/derive/moods.hpp"

namespace worldgen::data {

namespace {

template <std::size_t N>
std::vector<std::string> words(const std::array<std::string_view, N>& w) {
    std::vector<std::string> out;
    for (const std::string_view s : w) {
        out.emplace_back(s);
    }
    return out;
}

Schema rule_schema() {
    std::vector<Field> f;
    f.push_back(Field::required("anchor", Type::enumeration(words(derive::creature_anchor_words()))));
    f.push_back(Field::required("weight", Type::integer(1, 1000)));
    f.push_back(Field::optional("biomes", Type::array(Type::string(32), 0, 12), Value::array({})));
    f.push_back(Field::optional("height_min", Type::integer(-1000, 5000), Value::integer(-1000)));
    f.push_back(Field::optional("height_max", Type::integer(-1000, 5000), Value::integer(5000)));
    f.push_back(Field::optional("rock", Type::array(Type::enumeration(words(derive::creature_rock_words())), 0, 6),
                                Value::array({})));
    f.push_back(Field::optional("timber_min", Type::integer(0, 255), Value::integer(0)));
    // Absent: dry for the wild anchor, else any (10.2); the off value "" marks it.
    f.push_back(Field::optional_off("water", Type::enumeration(words(derive::creature_water_words())),
                                    Value::string("")));
    f.push_back(Field::optional("mood", Type::enumeration(words(derive::creature_mood_words())), Value::string("any")));
    f.push_back(
        Field::optional("focus", Type::enumeration(words(derive::creature_focus_words())), Value::string("any")));
    f.push_back(Field::optional("camp", Type::enumeration(words(derive::creature_camp_words())), Value::string("any")));
    f.push_back(
        Field::optional("profane", Type::enumeration(words(derive::creature_profane_words())), Value::string("any")));
    f.push_back(Field::optional("prize", Type::array(Type::enumeration(words(derive::creature_prize_words())), 0, 11),
                                Value::array({})));
    f.push_back(Field::optional("strength_min", Type::integer(0, 1000000000), Value::integer(0)));
    // Absent: 64; the off value 0 marks it, for the check "min_cells needs the wild anchor".
    f.push_back(Field::optional_off("min_cells", Type::integer(1, 16384), Value::integer(0)));
    // [r2] heart only: the heart's mood source is listed (keys checked by creature_values).
    f.push_back(Field::optional("sources", Type::array(Type::string(32), 0, 26), Value::array({})));
    return Schema(std::move(f));
}

std::vector<Field> tuning_fields(std::span<const derive::DeriveField> fields) {
    std::vector<Field> out;
    for (const derive::DeriveField& d : fields) {
        out.push_back(Field::required(std::string(d.name), Type::integer(d.min, d.max)));
    }
    return out;
}

}  // namespace

Schema creature_schema() {
    std::vector<Field> f;
    f.push_back(Field::required("name", Type::string(32, creature_display_name_grammar())));
    f.push_back(Field::required("plural", Type::string(32, creature_plural_grammar())));
    f.push_back(Field::required("noun", Type::string(48, creature_noun_grammar())));
    f.push_back(Field::required("nature", Type::enumeration(words(derive::creature_nature_words()))));
    f.push_back(Field::required("temper", Type::enumeration(words(derive::creature_temper_words()))));
    f.push_back(Field::required("might", Type::integer(1, 10000000)));
    f.push_back(Field::required("group_min", Type::integer(1, 64)));
    f.push_back(Field::required("group_max", Type::integer(1, 64)));
    f.push_back(Field::optional("world_max", Type::integer(0, 64), Value::integer(0)));
    f.push_back(Field::optional("quest", Type::enumeration(words(derive::creature_quest_words())),
                                Value::string("none")));  // [r2] 9
    f.push_back(Field::required("places", Type::array(Type::record(rule_schema()), 1, 8)));
    f.push_back(Field::optional("digs", Type::integer(0, 1), Value::integer(0)));  // P6-09 13
    std::vector<Check> checks;
    checks.push_back(Check{"creature_values", [](const Record& r) { return derive::creature_values_problem(r); }});
    return Schema(std::move(f), std::move(checks));
}

Schema derive_moods_schema() {
    std::vector<Check> checks;
    checks.push_back(Check{"moods_radii", [](const Record& r) {
                               derive::MoodsTuning t;
                               for (std::size_t k = 0; k < derive::MOODS_FIELD_COUNT; ++k) {
                                   derive::set_moods_field(t, k, r.get_int(derive::moods_fields()[k].name));
                               }
                               return derive::moods_radii_problem(t);
                           }});
    return Schema(tuning_fields(derive::moods_fields()), std::move(checks));
}

Schema derive_creatures_schema() {
    std::vector<Check> checks;
    checks.push_back(Check{"creatures_friendly", [](const Record& r) {
                               derive::CreaturesTuning t;
                               for (std::size_t k = 0; k < derive::CREATURES_FIELD_COUNT; ++k) {
                                   derive::set_creatures_field(t, k, r.get_int(derive::creatures_fields()[k].name));
                               }
                               return derive::creatures_friendly_problem(t);
                           }});
    // P6-09a 4.3 (generator 0.61.0): the optional list kin, last. That each
    // key names a definition is checked by history::check_history_data.
    checks.push_back(Check{"creatures_kin", [](const Record& r) -> std::optional<std::string> {
                               const std::vector<Value>& list = r.get_array("kin");
                               for (std::size_t i = 0; i < list.size(); ++i) {
                                   const std::string& c = list[i].as_record().get_string("creature");
                                   for (std::size_t j = 0; j < i; ++j) {
                                       if (list[j].as_record().get_string("creature") == c) {
                                           return "kin[" + db::format_u64(i) + "]: '" + c + "' repeats kin[" +
                                                  db::format_u64(j) + "]";
                                       }
                                   }
                               }
                               return std::nullopt;
                           }});
    std::vector<Field> fields = tuning_fields(derive::creatures_fields());
    const Schema pair(std::vector<Field>{
        Field::required("creature", Type::string(32)),
        Field::required("monster", Type::string(32)),
    });
    fields.push_back(Field::optional("kin", Type::array(Type::record(pair), 0, 16), Value::array({})));
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data
