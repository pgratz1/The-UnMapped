// Typed rows of the region, chronology and history tables (spec P3-04 3.2):
// the inverse of the StageWriter row writers, for history_inputs_from_world,
// read_event_catalogue and HistoryView.
//
// Nothing here throws to the caller: a malformed row is reported as an
// Error, and std::bad_alloc is caught.

#include <cstddef>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/schema.hpp"

namespace worldgen::db {

namespace {

// Thrown inside a row decoder and turned into an Error by read_rows.
struct RowProblem {
    std::string reason;
};

// Cursor over the columns of one row, in declared order.
class Columns {
public:
    explicit Columns(std::span<const ColumnValue> row) : row_(row) {}

    std::int64_t integer() {
        const ColumnValue& v = next();
        if (v.type != ValueType::integer) {
            throw RowProblem{"column " + format_u64(index_) + " is not an integer"};
        }
        return v.integer;
    }

    std::optional<std::int64_t> nullable_integer() {
        const ColumnValue& v = next();
        if (v.type == ValueType::null) {
            return std::nullopt;
        }
        if (v.type != ValueType::integer) {
            throw RowProblem{"column " + format_u64(index_) + " is not an integer or NULL"};
        }
        return v.integer;
    }

    std::string text() {
        const ColumnValue& v = next();
        if (v.type != ValueType::text) {
            throw RowProblem{"column " + format_u64(index_) + " is not text"};
        }
        return v.bytes;
    }

    std::vector<std::uint8_t> blob() {
        const ColumnValue& v = next();
        if (v.type != ValueType::blob) {
            throw RowProblem{"column " + format_u64(index_) + " is not a blob"};
        }
        std::vector<std::uint8_t> out(v.bytes.size());
        for (std::size_t i = 0; i < v.bytes.size(); ++i) {
            out[i] = static_cast<std::uint8_t>(v.bytes[i]);
        }
        return out;
    }

    // Call after the last column: the row must have no more.
    void end() const {
        if (index_ != row_.size()) {
            throw RowProblem{"has " + format_u64(row_.size()) + " columns, expected " + format_u64(index_)};
        }
    }

private:
    const ColumnValue& next() {
        if (index_ >= row_.size()) {
            throw RowProblem{"has " + format_u64(row_.size()) + " columns, expected more"};
        }
        return row_[index_++];
    }

    std::span<const ColumnValue> row_;
    std::size_t index_ = 0;
};

template <class Row, class Decode>
Result<std::vector<Row>> read_rows(const WorldReader& world, std::string_view table, const Decode& decode) {
    try {
        std::vector<Row> rows;
        std::optional<std::string> problem;
        const Status status = world.visit_table_rows(table, [&](std::span<const ColumnValue> row) {
            if (problem) {
                return;
            }
            try {
                Columns c(row);
                Row r = decode(c);
                c.end();
                rows.push_back(std::move(r));
            } catch (const RowProblem& p) {
                problem = "table '" + std::string(table) + "': row " + format_u64(rows.size() + 1U) + ": " + p.reason;
            }
        });
        if (!status.ok()) {
            return status.error();
        }
        if (problem) {
            return Error{ErrorCode::corrupt_layer, std::move(*problem)};
        }
        return rows;
    } catch (const std::bad_alloc&) {
        return Error{ErrorCode::out_of_memory, "out of memory while reading table '" + std::string(table) + "'"};
    }
}

}  // namespace

Result<std::vector<BiomeRow>> read_biome_rows(const WorldReader& world) {
    return read_rows<BiomeRow>(world, BIOME_TABLE, [](Columns& c) {
        BiomeRow r;
        r.id = c.integer();
        r.key = c.text();
        r.name = c.text();
        r.colour = c.integer();
        r.water = c.integer();
        return r;
    });
}

Result<std::vector<RegionRow>> read_region_rows(const WorldReader& world) {
    return read_rows<RegionRow>(world, REGION_TABLE, [](Columns& c) {
        RegionRow r;
        r.id = c.integer();
        r.name = c.text();
        r.biome = c.integer();
        r.x_min = c.integer();
        r.y_min = c.integer();
        r.x_max = c.integer();
        r.y_max = c.integer();
        r.seed_x = c.integer();
        r.seed_y = c.integer();
        r.landmass = c.integer();
        r.cells = c.integer();
        r.lake_cells = c.integer();
        r.river_cells = c.integer();
        r.river_class_max = c.integer();
        r.coast_cells = c.integer();
        r.walk_cells = c.integer();
        r.walk_area = c.integer();
        r.elev_mean_dm = c.integer();
        r.elev_max_dm = c.integer();
        r.fertility_mean = c.integer();
        r.forage_mean = c.integer();
        r.timber_mean = c.integer();
        r.ore_mean = c.integer();
        r.fresh_water_mean = c.integer();
        r.habitability_mean = c.integer();
        r.habitability_p90 = c.integer();
        r.ore_rich_cells = c.integer();
        r.ore_reach_cells = c.integer();
        return r;
    });
}

Result<std::vector<RegionBorderRow>> read_region_border_rows(const WorldReader& world) {
    return read_rows<RegionBorderRow>(world, REGION_BORDER_TABLE, [](Columns& c) {
        RegionBorderRow r;
        r.a = c.integer();
        r.b = c.integer();
        r.length_m = c.integer();
        r.low_dm = c.integer();
        r.low_x = c.integer();
        r.low_y = c.integer();
        r.walk_pairs = c.integer();
        r.river_pairs = c.integer();
        r.river_class_max = c.integer();
        r.pass_id = c.integer();
        r.passes = c.integer();
        return r;
    });
}

Result<std::vector<RegionBiomeRow>> read_region_biome_rows(const WorldReader& world) {
    return read_rows<RegionBiomeRow>(world, REGION_BIOME_TABLE, [](Columns& c) {
        RegionBiomeRow r;
        r.region = c.integer();
        r.biome = c.integer();
        r.cells = c.integer();
        return r;
    });
}

Result<std::vector<RaceRow>> read_race_rows(const WorldReader& world) {
    return read_rows<RaceRow>(world, RACE_TABLE, [](Columns& c) {
        RaceRow r;
        r.id = c.integer();
        r.key = c.text();
        r.name = c.text();
        r.plural = c.text();
        r.adjective = c.text();
        r.camp = c.integer();
        r.lifespan_years = c.integer();
        r.generation_years = c.integer();
        r.culture = c.integer();
        r.present = c.integer();
        r.awakening_year = c.nullable_integer();
        r.creator_god = c.integer();
        return r;
    });
}

Result<std::vector<RaceBiomeRow>> read_race_biome_rows(const WorldReader& world) {
    return read_rows<RaceBiomeRow>(world, RACE_BIOME_TABLE, [](Columns& c) {
        RaceBiomeRow r;
        r.race = c.integer();
        r.biome = c.integer();
        r.weight = c.integer();
        return r;
    });
}

Result<std::vector<CultureRow>> read_culture_rows(const WorldReader& world) {
    return read_rows<CultureRow>(world, CULTURE_TABLE, [](Columns& c) {
        CultureRow r;
        r.id = c.integer();
        r.key = c.text();
        r.name = c.text();
        r.race = c.integer();
        return r;
    });
}

Result<std::vector<GodRow>> read_god_rows(const WorldReader& world) {
    return read_rows<GodRow>(world, GOD_TABLE, [](Columns& c) {
        GodRow r;
        r.id = c.integer();
        r.name = c.text();
        r.camp = c.integer();
        r.domain = c.integer();  // schema 14
        r.title = c.text();
        r.race = c.integer();
        return r;
    });
}

Result<std::vector<AgeRow>> read_age_rows(const WorldReader& world) {
    return read_rows<AgeRow>(world, AGE_TABLE, [](Columns& c) {
        AgeRow r;
        r.id = c.integer();
        r.race = c.integer();
        r.start_year = c.integer();
        r.end_year = c.integer();
        r.name = c.text();
        return r;
    });
}

Result<std::vector<EventKindRow>> read_event_kind_rows(const WorldReader& world) {
    return read_rows<EventKindRow>(world, EVENT_KIND_TABLE, [](Columns& c) {
        EventKindRow r;
        r.id = c.integer();
        r.key = c.text();
        r.caused = c.integer();
        r.region_use = c.integer();
        r.settlement_use = c.integer();
        r.salience = c.integer();
        r.template_text = c.text();
        return r;
    });
}

Result<std::vector<EventKindRoleRow>> read_event_kind_role_rows(const WorldReader& world) {
    return read_rows<EventKindRoleRow>(world, EVENT_KIND_ROLE_TABLE, [](Columns& c) {
        EventKindRoleRow r;
        r.kind = c.integer();
        r.seq = c.integer();
        r.role = c.text();
        r.entity_type = c.integer();
        r.min_count = c.integer();
        r.max_count = c.integer();
        return r;
    });
}

Result<std::vector<EventKindValueRow>> read_event_kind_value_rows(const WorldReader& world) {
    return read_rows<EventKindValueRow>(world, EVENT_KIND_VALUE_TABLE, [](Columns& c) {
        EventKindValueRow r;
        r.kind = c.integer();
        r.seq = c.integer();
        r.key = c.text();
        return r;
    });
}

Result<std::vector<PhaseRow>> read_phase_rows(const WorldReader& world) {
    return read_rows<PhaseRow>(world, PHASE_TABLE, [](Columns& c) {
        PhaseRow r;
        r.id = c.integer();
        r.age = c.integer();
        r.kind = c.integer();
        r.start_year = c.integer();
        r.end_year = c.integer();
        r.trigger_event = c.integer();
        return r;
    });
}

Result<std::vector<EventRow>> read_event_rows(const WorldReader& world) {
    return read_rows<EventRow>(world, EVENT_TABLE, [](Columns& c) {
        EventRow r;
        r.id = c.integer();
        r.year = c.integer();
        r.end_year = c.integer();
        r.kind = c.integer();
        r.phase = c.integer();
        r.region = c.integer();
        r.settlement = c.integer();
        r.salience = c.integer();
        return r;
    });
}

Result<std::vector<EventParticipantRow>> read_event_participant_rows(const WorldReader& world) {
    return read_rows<EventParticipantRow>(world, EVENT_PARTICIPANT_TABLE, [](Columns& c) {
        EventParticipantRow r;
        r.event = c.integer();
        r.seq = c.integer();
        r.role = c.integer();
        r.entity_type = c.integer();
        r.entity_id = c.integer();
        return r;
    });
}

Result<std::vector<EventCauseRow>> read_event_cause_rows(const WorldReader& world) {
    return read_rows<EventCauseRow>(world, EVENT_CAUSE_TABLE, [](Columns& c) {
        EventCauseRow r;
        r.event = c.integer();
        r.cause = c.integer();
        return r;
    });
}

Result<std::vector<EventValueRow>> read_event_value_rows(const WorldReader& world) {
    return read_rows<EventValueRow>(world, EVENT_VALUE_TABLE, [](Columns& c) {
        EventValueRow r;
        r.event = c.integer();
        r.seq = c.integer();
        r.value = c.integer();
        return r;
    });
}

Result<std::vector<CivilizationRow>> read_civilization_rows(const WorldReader& world) {
    return read_rows<CivilizationRow>(world, CIVILIZATION_TABLE, [](Columns& c) {
        CivilizationRow r;
        r.id = c.integer();
        r.name = c.text();
        r.race = c.integer();
        r.culture = c.integer();
        r.home_region = c.integer();
        r.capital = c.integer();
        r.founded_year = c.integer();
        r.founding_event = c.integer();
        r.ended_year = c.nullable_integer();
        r.ending_event = c.integer();
        return r;
    });
}

Result<std::vector<SettlementRow>> read_settlement_rows(const WorldReader& world) {
    return read_rows<SettlementRow>(world, SETTLEMENT_TABLE, [](Columns& c) {
        SettlementRow r;
        r.id = c.integer();
        r.name = c.text();
        r.x = c.integer();
        r.y = c.integer();
        r.region = c.integer();
        r.founder_civ = c.integer();
        r.founded_year = c.integer();
        r.founding_event = c.integer();
        r.owner_civ = c.integer();
        r.kind = c.integer();
        r.status = c.integer();
        r.population = c.integer();
        r.ruined_year = c.nullable_integer();
        r.ruin_event = c.integer();
        r.ending = c.integer();  // schema 9
        return r;
    });
}

Result<std::vector<SettlementCensusRow>> read_settlement_census_rows(const WorldReader& world) {
    return read_rows<SettlementCensusRow>(world, SETTLEMENT_CENSUS_TABLE, [](Columns& c) {
        SettlementCensusRow r;
        r.settlement = c.integer();
        r.year = c.integer();
        r.owner_civ = c.integer();
        r.kind = c.integer();
        r.status = c.integer();
        r.population = c.integer();
        return r;
    });
}

Result<std::vector<RegionControlRow>> read_region_control_rows(const WorldReader& world) {
    return read_rows<RegionControlRow>(world, REGION_CONTROL_TABLE, [](Columns& c) {
        RegionControlRow r;
        r.region = c.integer();
        r.from_year = c.integer();
        r.to_year = c.nullable_integer();
        r.civ = c.integer();
        r.event = c.integer();
        return r;
    });
}

Result<std::vector<RelationRow>> read_relation_rows(const WorldReader& world) {
    return read_rows<RelationRow>(world, RELATION_TABLE, [](Columns& c) {
        RelationRow r;
        r.a_type = c.integer();
        r.a_id = c.integer();
        r.b_type = c.integer();
        r.b_id = c.integer();
        r.kind = c.text();
        r.since = c.integer();
        r.until = c.nullable_integer();
        r.since_event = c.integer();
        r.until_event = c.integer();
        return r;
    });
}

Result<std::vector<RegionNameRow>> read_region_name_rows(const WorldReader& world) {
    return read_rows<RegionNameRow>(world, REGION_NAME_TABLE, [](Columns& c) {
        RegionNameRow r;
        r.region = c.integer();
        r.from_year = c.integer();
        r.name = c.text();
        r.culture = c.integer();
        r.event = c.integer();
        return r;
    });
}

// Schema 9 (P5-02 11.1).
Result<std::vector<BeastRow>> read_beast_rows(const WorldReader& world) {
    return read_rows<BeastRow>(world, BEAST_TABLE, [](Columns& c) {
        BeastRow r;
        r.id = c.integer();
        r.key = c.text();
        r.name = c.text();
        r.plural = c.text();
        r.menace = c.integer();
        r.food = c.integer();
        r.bold_phrases = c.text();
        return r;
    });
}

Result<std::vector<MonsterKindRow>> read_monster_kind_rows(const WorldReader& world) {
    return read_rows<MonsterKindRow>(world, MONSTER_KIND_TABLE, [](Columns& c) {
        MonsterKindRow r;
        r.id = c.integer();
        r.key = c.text();
        r.name = c.text();
        r.noun = c.text();
        r.grouped = c.integer();
        r.wake = c.integer();
        r.might = c.integer();
        r.raid_phrases = c.text();
        return r;
    });
}

Result<std::vector<BeastPopulationRow>> read_beast_population_rows(const WorldReader& world) {
    return read_rows<BeastPopulationRow>(world, BEAST_POPULATION_TABLE, [](Columns& c) {
        BeastPopulationRow r;
        r.region = c.integer();
        r.beast = c.integer();
        r.year = c.integer();
        r.count = c.integer();
        return r;
    });
}

Result<std::vector<MonsterRow>> read_monster_rows(const WorldReader& world) {
    return read_rows<MonsterRow>(world, MONSTER_TABLE, [](Columns& c) {
        MonsterRow r;
        r.id = c.integer();
        r.name = c.text();
        r.kind = c.integer();
        r.lair_site = c.integer();
        r.born = c.integer();
        r.born_event = c.integer();
        r.died = c.nullable_integer();
        r.death_event = c.integer();
        r.slain_by = c.integer();
        r.status = c.integer();
        r.hoard = c.integer();
        return r;
    });
}

Result<std::vector<SiteRow>> read_site_rows(const WorldReader& world) {
    return read_rows<SiteRow>(world, SITE_TABLE, [](Columns& c) {
        SiteRow r;
        r.id = c.integer();
        r.name = c.text();
        r.kind = c.integer();
        r.region = c.integer();
        r.x = c.integer();
        r.y = c.integer();
        r.settlement = c.integer();
        r.founder_civ = c.integer();
        r.monster = c.integer();
        r.origin_year = c.integer();
        r.origin_event = c.integer();
        r.ended_year = c.nullable_integer();
        r.ending_event = c.integer();
        r.ending = c.integer();
        return r;
    });
}

// Schema 10 (P5-03 16.1).
Result<std::vector<RaceRelationRow>> read_race_relation_rows(const WorldReader& world) {
    return read_rows<RaceRelationRow>(world, RACE_RELATION_TABLE, [](Columns& c) {
        RaceRelationRow r;
        r.race_a = c.integer();
        r.race_b = c.integer();
        r.year = c.integer();
        r.disposition = c.integer();
        r.band = c.integer();
        return r;
    });
}

Result<std::vector<SettlementRaceRow>> read_settlement_race_rows(const WorldReader& world) {
    return read_rows<SettlementRaceRow>(world, SETTLEMENT_RACE_TABLE, [](Columns& c) {
        SettlementRaceRow r;
        r.settlement = c.integer();
        r.race = c.integer();
        r.year = c.integer();
        r.share = c.integer();
        r.standing = c.integer();
        return r;
    });
}

// Schema 12 (P5-06 9.1, 9.3).
Result<std::vector<FigureRow>> read_figure_rows(const WorldReader& world) {
    return read_rows<FigureRow>(world, FIGURE_TABLE, [](Columns& c) {
        FigureRow r;
        r.id = c.integer();
        r.name = c.text();
        r.epithet = c.text();
        r.role = c.integer();
        r.race = c.integer();
        r.culture = c.integer();
        r.civ = c.integer();
        r.born = c.integer();
        r.office_from = c.integer();
        r.start_event = c.integer();
        r.died = c.nullable_integer();
        r.death_event = c.integer();
        r.death_region = c.integer();
        r.death_settlement = c.integer();
        r.status = c.integer();
        r.reign_no = c.integer();
        r.regnal = c.integer();
        r.temper = c.integer();
        r.skill = c.integer();
        return r;
    });
}

Result<std::vector<BookRow>> read_book_rows(const WorldReader& world) {
    return read_rows<BookRow>(world, BOOK_TABLE, [](Columns& c) {
        BookRow r;
        r.id = c.integer();
        r.title = c.text();
        r.author = c.integer();
        r.site = c.integer();
        r.year = c.integer();
        r.event = c.integer();
        return r;
    });
}

// Schema 14 (P5-08 9).
Result<std::vector<FactionRow>> read_faction_rows(const WorldReader& world) {
    return read_rows<FactionRow>(world, FACTION_TABLE, [](Columns& c) {
        FactionRow r;
        r.id = c.integer();
        r.name = c.text();
        r.kind = c.integer();
        r.civ = c.integer();
        r.god = c.integer();
        r.founder = c.integer();
        r.seat = c.integer();
        r.founded_year = c.integer();
        r.founding_event = c.integer();
        r.ended_year = c.nullable_integer();
        r.ending_event = c.integer();
        r.ending = c.integer();
        r.status = c.integer();
        r.subkind = c.integer();  // schema 18 (FA-03 12.1)
        return r;
    });
}

// Schema 22 (P6-03 13.1).
Result<std::vector<RoadTableRow>> read_road_rows(const WorldReader& world) {
    return read_rows<RoadTableRow>(world, ROAD_TABLE, [](Columns& c) {
        RoadTableRow r;
        r.id = c.integer();
        r.kind = c.integer();
        r.width = c.integer();
        r.from_settlement = c.integer();
        r.to_settlement = c.integer();
        r.from_site = c.integer();
        r.to_site = c.integer();
        r.builder = c.integer();
        r.partner = c.integer();
        r.built_year = c.integer();
        r.built_event = c.integer();
        r.ended_year = c.nullable_integer();
        r.ending_event = c.integer();
        r.trace = c.integer();
        r.cells = c.integer();
        r.points = c.blob();
        return r;
    });
}

// Schema 23 (P6-04 12.1).
Result<std::vector<DerivedSiteRow>> read_derived_site_rows(const WorldReader& world) {
    return read_rows<DerivedSiteRow>(world, DERIVED_SITE_TABLE, [](Columns& c) {
        DerivedSiteRow r;
        r.id = c.integer();
        r.kind = c.integer();
        r.region = c.integer();
        r.x = c.integer();
        r.y = c.integer();
        r.settlement = c.integer();
        r.founder_civ = c.integer();
        r.origin_year = c.integer();
        r.origin_event = c.integer();
        return r;
    });
}

Result<std::vector<SiteLayoutRow>> read_site_layout_rows(const WorldReader& world) {
    return read_rows<SiteLayoutRow>(world, SITE_LAYOUT_TABLE, [](Columns& c) {
        SiteLayoutRow r;
        r.site = c.integer();
        r.layout_seed = c.integer();
        return r;
    });
}

Result<std::vector<DungeonTableRow>> read_dungeon_rows(const WorldReader& world) {
    return read_rows<DungeonTableRow>(world, DUNGEON_TABLE, [](Columns& c) {
        DungeonTableRow r;
        r.site = c.integer();
        r.origin = c.integer();
        r.inhabitant_type = c.integer();
        r.inhabitant = c.integer();
        r.goal_type = c.integer();
        r.goal = c.integer();
        r.levels = c.integer();
        return r;
    });
}

Result<std::vector<EventSiteTableRow>> read_event_site_rows(const WorldReader& world) {
    return read_rows<EventSiteTableRow>(world, EVENT_SITE_TABLE, [](Columns& c) {
        EventSiteTableRow r;
        r.event = c.integer();
        r.site = c.integer();
        r.link = c.integer();
        return r;
    });
}

// Schema 24 (P6-05 9.1).
Result<std::vector<LandMarkTableRow>> read_land_mark_rows(const WorldReader& world) {
    return read_rows<LandMarkTableRow>(world, LAND_MARK_TABLE, [](Columns& c) {
        LandMarkTableRow r;
        r.id = c.integer();
        r.kind = c.integer();
        r.region = c.integer();
        r.x = c.integer();
        r.y = c.integer();
        r.radius = c.integer();
        r.year = c.integer();
        r.event = c.integer();
        r.strength = c.integer();
        return r;
    });
}

// Schema 25 (P6-04a 12.1).
Result<std::vector<DungeonPrizeRow>> read_dungeon_prize_rows(const WorldReader& world) {
    return read_rows<DungeonPrizeRow>(world, DUNGEON_PRIZE_TABLE, [](Columns& c) {
        DungeonPrizeRow r;
        r.id = c.integer();
        r.site = c.integer();
        r.kind = c.integer();
        r.subkind = c.integer();
        r.ref = c.integer();
        r.quality = c.integer();
        r.worth = c.integer();
        r.civ = c.integer();
        r.figure = c.integer();
        r.source_event = c.integer();
        return r;
    });
}
// Schema 28 (P6-07 9.1).
Result<std::vector<QuestTemplateRow>> read_quest_template_rows(const WorldReader& world) {
    return read_rows<QuestTemplateRow>(world, QUEST_TEMPLATE_TABLE, [](Columns& c) {
        QuestTemplateRow r;
        r.id = c.integer();
        r.key = c.text();
        r.title = c.text();
        r.form = c.text();
        r.cls = c.integer();
        r.target_type = c.integer();
        r.cap = c.integer();
        return r;
    });
}
Result<std::vector<QuestTemplateParamRow>> read_quest_template_param_rows(const WorldReader& world) {
    return read_rows<QuestTemplateParamRow>(world, QUEST_TEMPLATE_PARAM_TABLE, [](Columns& c) {
        QuestTemplateParamRow r;
        r.templ = c.integer();
        r.seq = c.integer();
        r.key = c.text();
        r.type = c.integer();
        return r;
    });
}
Result<std::vector<ChronicleRow>> read_chronicle_rows(const WorldReader& world) {
    return read_rows<ChronicleRow>(world, CHRONICLE_TABLE, [](Columns& c) {
        ChronicleRow r;
        r.id = c.integer();
        r.kind = c.integer();
        r.subject_type = c.integer();
        r.subject = c.integer();
        r.from_year = c.integer();
        r.to_year = c.integer();
        r.events = c.integer();
        r.state = c.integer();
        r.site = c.integer();
        r.settlement = c.integer();
        r.from_site = c.integer();
        r.event = c.integer();
        return r;
    });
}
Result<std::vector<QuestHookRow>> read_quest_hook_rows(const WorldReader& world) {
    return read_rows<QuestHookRow>(world, QUEST_HOOK_TABLE, [](Columns& c) {
        QuestHookRow r;
        r.id = c.integer();
        r.templ = c.integer();
        r.giver_type = c.integer();
        r.giver_id = c.integer();
        r.target_type = c.integer();
        r.target_id = c.integer();
        r.site = c.integer();
        r.settlement = c.integer();
        r.region = c.integer();
        r.x = c.integer();
        r.y = c.integer();
        r.year = c.integer();
        r.event = c.integer();
        r.fallback = c.integer();
        r.floor = c.integer();
        return r;
    });
}
Result<std::vector<QuestHookParamRow>> read_quest_hook_param_rows(const WorldReader& world) {
    return read_rows<QuestHookParamRow>(world, QUEST_HOOK_PARAM_TABLE, [](Columns& c) {
        QuestHookParamRow r;
        r.hook = c.integer();
        r.seq = c.integer();
        r.value = c.integer();
        return r;
    });
}

// Schema 29 (P6-07a 9.1).
Result<std::vector<RockDistrictTableRow>> read_rock_district_rows(const WorldReader& world) {
    return read_rows<RockDistrictTableRow>(world, ROCK_DISTRICT_TABLE, [](Columns& c) {
        RockDistrictTableRow r;
        r.id = c.integer();
        r.site_x = c.integer();
        r.site_y = c.integer();
        r.cells = c.integer();
        r.land_cells = c.integer();
        r.rock_cells = c.integer();
        r.character = c.integer();
        r.rock_type = c.integer();
        r.density = c.integer();
        r.joint = c.integer();
        return r;
    });
}

// Schema 30 (P6-08 16).
Result<std::vector<PlanKitRow>> read_plan_kit_rows(const WorldReader& world) {
    return read_rows<PlanKitRow>(world, PLAN_KIT_TABLE, [](Columns& c) {
        PlanKitRow r;
        r.race = c.integer();
        r.key = c.text();
        r.size = c.integer();
        r.rays = c.blob();
        std::int64_t* const rest[16] = {&r.jitter, &r.max_grade, &r.above,     &r.weave,  &r.ring,
                                        &r.grid,   &r.street,    &r.wall_kind, &r.walled, &r.wall_inset,
                                        &r.core,   &r.home_use,  &r.clear,     &r.thin,   &r.square,
                                        &r.lanes};
        for (std::int64_t* v : rest) {
            *v = c.integer();
        }
        r.lot_w = c.integer();  // schema 31 (P6-08b 15.1)
        r.lot_d = c.integer();
        r.civic = c.blob();
        r.tunnel = c.integer();
        std::int64_t* const more[22] = {&r.terrace_mm, &r.gate_only_mm, &r.gate_only_m, &r.court_m2k, &r.court_max, &r.galleries, &r.arc, &r.arc_2, &r.tunnel_loops, &r.trunk_gap_m, &r.trunk_m, &r.tower_every, &r.tower_m, &r.grid_main, &r.veil_m, &r.veil_welcome_m, &r.lot_vary, &r.great, &r.great_m, &r.gov_m, &r.guild_halls, &r.shops};  // schema 32 (P6-08c 15.2)
        for (std::int64_t* v : more) {
            *v = c.integer();
        }
        return r;
    });
}

Result<std::vector<SitePlanRow>> read_site_plan_rows(const WorldReader& world) {
    return read_rows<SitePlanRow>(world, SITE_PLAN_TABLE, [](Columns& c) {
        SitePlanRow r;
        std::int64_t* const all[20] = {&r.id,         &r.owner_type, &r.owner_id, &r.kit,         &r.owner_kit,
                                       &r.year,       &r.anchor_x,   &r.anchor_y, &r.unit,        &r.cx,
                                       &r.cy,         &r.radius,     &r.axis,     &r.walled,      &r.decay,
                                       &r.ruin,       &r.stone,      &r.clear_inner, &r.clear_outer, &r.layout_seed};
        for (std::int64_t* v : all) {
            *v = c.integer();
        }
        r.veil = c.integer();  // schema 32 (P6-08c 15.2)
        r.veil_welcome = c.integer();
        r.form = c.integer();  // schema 32 as amended by P6-08c r4
        r.sliver = c.integer();  // r5
        return r;
    });
}

Result<std::vector<PlanPartRow>> read_plan_part_rows(const WorldReader& world) {
    return read_rows<PlanPartRow>(world, PLAN_PART_TABLE, [](Columns& c) {
        PlanPartRow r;
        r.plan = c.integer();
        r.seq = c.integer();
        r.kind = c.integer();
        r.use = c.integer();
        r.race = c.integer();
        r.width = c.integer();
        r.ref = c.integer();
        r.points = c.blob();
        return r;
    });
}

// Schema 33 (P6-08a 13.1).
Result<std::vector<LandMoodTableRow>> read_land_mood_rows(const WorldReader& world) {
    return read_rows<LandMoodTableRow>(world, LAND_MOOD_TABLE, [](Columns& c) {
        LandMoodTableRow r;
        r.id = c.integer();
        r.mood = c.integer();
        r.source = c.integer();
        r.parent = c.integer();
        r.region = c.integer();
        r.x = c.integer();
        r.y = c.integer();
        r.radius = c.integer();
        r.core = c.integer();
        r.ground = c.integer();
        r.from_year = c.integer();
        r.to_year = c.nullable_integer();
        r.event = c.integer();
        r.cause = c.integer();
        r.strength = c.integer();
        return r;
    });
}

Result<std::vector<CreatureKindTableRow>> read_creature_kind_rows(const WorldReader& world) {
    return read_rows<CreatureKindTableRow>(world, CREATURE_KIND_TABLE, [](Columns& c) {
        CreatureKindTableRow r;
        r.id = c.integer();
        r.key = c.text();
        r.name = c.text();
        r.plural = c.text();
        r.noun = c.text();
        r.nature = c.integer();
        r.temper = c.integer();
        r.might = c.integer();
        r.group_min = c.integer();
        r.group_max = c.integer();
        r.world_max = c.integer();
        r.quest = c.integer();
        return r;
    });
}

Result<std::vector<CreatureRuleTableRow>> read_creature_rule_rows(const WorldReader& world) {
    return read_rows<CreatureRuleTableRow>(world, CREATURE_RULE_TABLE, [](Columns& c) {
        CreatureRuleTableRow r;
        std::int64_t* const f[18] = {&r.kind,       &r.seq,        &r.anchor,     &r.weight,     &r.biomes,
                                     &r.height_min, &r.height_max, &r.rock,       &r.timber_min, &r.water,
                                     &r.mood,       &r.focus,      &r.camp,       &r.profane,    &r.prize,
                                     &r.strength_min, &r.min_cells, &r.sources};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<CreaturePlaceTableRow>> read_creature_place_rows(const WorldReader& world) {
    return read_rows<CreaturePlaceTableRow>(world, CREATURE_PLACE_TABLE, [](Columns& c) {
        CreaturePlaceTableRow r;
        std::int64_t* const f[14] = {&r.id,     &r.kind, &r.role, &r.anchor, &r.rule,  &r.site,  &r.ref,
                                     &r.region, &r.x,    &r.y,    &r.count,  &r.event, &r.mood, &r.floor};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

// Schema 34 (P6-08d 11.1).
Result<std::vector<SkyDayRow>> read_sky_day_rows(const WorldReader& world) {
    return read_rows<SkyDayRow>(world, SKY_DAY_TABLE, [](Columns& c) {
        SkyDayRow r;
        std::int64_t* const f[12] = {&r.day,     &r.tide,    &r.tide_day,    &r.season,
                                     &r.sun,     &r.sun_dec, &r.noon_alt,    &r.day_minutes,
                                     &r.warmth,  &r.midnight_ra, &r.moon_age, &r.moon_lit};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<SkyTideRow>> read_sky_tide_rows(const WorldReader& world) {
    return read_rows<SkyTideRow>(world, SKY_TIDE_TABLE, [](Columns& c) {
        SkyTideRow r;
        std::int64_t* const f[5] = {&r.tide, &r.god, &r.first_day, &r.camp, &r.kind};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<SkyConstellationRow>> read_sky_constellation_rows(const WorldReader& world) {
    return read_rows<SkyConstellationRow>(world, SKY_CONSTELLATION_TABLE, [](Columns& c) {
        SkyConstellationRow r;
        r.god = c.integer();
        r.tide = c.integer();
        r.asterism = c.text();
        r.name = c.text();
        std::int64_t* const f[6] = {&r.ra, &r.dec, &r.rotation, &r.scale, &r.stars, &r.lines};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<SkyStarRow>> read_sky_star_rows(const WorldReader& world) {
    return read_rows<SkyStarRow>(world, SKY_STAR_TABLE, [](Columns& c) {
        SkyStarRow r;
        std::int64_t* const f[10] = {&r.id, &r.god, &r.role, &r.seq, &r.gx, &r.gy, &r.ra, &r.dec, &r.mag, &r.colour};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<SkyLineRow>> read_sky_line_rows(const WorldReader& world) {
    return read_rows<SkyLineRow>(world, SKY_LINE_TABLE, [](Columns& c) {
        SkyLineRow r;
        r.a = c.integer();
        r.b = c.integer();
        r.god = c.integer();
        return r;
    });
}

// Schema 35 (P6-09 17.1).
Result<std::vector<StructureKitRow>> read_structure_kit_rows(const WorldReader& world) {
    return read_rows<StructureKitRow>(world, STRUCTURE_KIT_TABLE, [](Columns& c) {
        StructureKitRow r;
        r.type = c.integer();
        r.key = c.text();
        for (std::int64_t& f : r.fields) {
            f = c.integer();
        }
        return r;
    });
}

Result<std::vector<StructureStyleRow>> read_structure_style_rows(const WorldReader& world) {
    return read_rows<StructureStyleRow>(world, STRUCTURE_STYLE_TABLE, [](Columns& c) {
        StructureStyleRow r;
        r.race = c.integer();
        r.key = c.text();
        r.scale = c.integer();
        r.built = c.integer();
        r.descent = c.integer();
        r.storeys_add = c.integer();
        r.storey_dm = c.integer();
        r.hall_m = c.integer();
        return r;
    });
}

Result<std::vector<StructureDiggerRow>> read_structure_digger_rows(const WorldReader& world) {
    return read_rows<StructureDiggerRow>(world, STRUCTURE_DIGGER_TABLE, [](Columns& c) {
        StructureDiggerRow r;
        r.cls = c.integer();
        r.ref = c.integer();
        return r;
    });
}

Result<std::vector<StructureTableRow>> read_structure_rows(const WorldReader& world) {
    return read_rows<StructureTableRow>(world, STRUCTURE_TABLE, [](Columns& c) {
        StructureTableRow r;
        r.id = c.integer();
        r.type = c.integer();
        r.family = c.integer();
        r.owner_type = c.integer();
        r.owner_id = c.integer();
        r.parent = c.integer();
        r.parent_room = c.integer();
        r.plan = c.integer();
        r.part = c.integer();
        r.race = c.integer();
        r.anchor_x = c.integer();
        r.anchor_y = c.integer();
        r.unit = c.integer();
        r.eu = c.integer();
        r.ev = c.integer();
        r.facing = c.integer();
        r.entry = c.integer();
        r.hidden = c.integer();
        r.road = c.integer();
        r.state = c.integer();
        r.decay = c.integer();
        r.storeys_lost = c.integer();
        r.shape = c.integer();
        r.descent = c.integer();
        r.storey_dm = c.integer();
        r.scale = c.integer();
        r.stone = c.integer();
        r.veil = c.integer();
        r.veil_welcome = c.integer();
        r.great = c.integer();
        r.catacomb = c.integer();
        r.layout_seed = c.integer();
        return r;
    });
}

Result<std::vector<StructureSiteTableRow>> read_structure_site_rows(const WorldReader& world) {
    return read_rows<StructureSiteTableRow>(world, STRUCTURE_SITE_TABLE, [](Columns& c) {
        StructureSiteTableRow r;
        r.site = c.integer();
        r.structure = c.integer();
        r.role = c.integer();
        r.plan = c.integer();
        r.part = c.integer();
        return r;
    });
}

Result<std::vector<StructureLevelTableRow>> read_structure_level_rows(const WorldReader& world) {
    return read_rows<StructureLevelTableRow>(world, STRUCTURE_LEVEL_TABLE, [](Columns& c) {
        StructureLevelTableRow r;
        r.structure = c.integer();
        r.level = c.integer();
        r.kind = c.integer();
        r.ordinal = c.integer();
        r.floor_dm = c.integer();
        r.event = c.integer();
        return r;
    });
}

Result<std::vector<StructureRoomTableRow>> read_structure_room_rows(const WorldReader& world) {
    return read_rows<StructureRoomTableRow>(world, STRUCTURE_ROOM_TABLE, [](Columns& c) {
        StructureRoomTableRow r;
        r.structure = c.integer();
        r.seq = c.integer();
        r.level = c.integer();
        r.role = c.integer();
        r.state = c.integer();
        r.u0 = c.integer();
        r.v0 = c.integer();
        r.u1 = c.integer();
        r.v1 = c.integer();
        r.site = c.integer();
        r.part = c.integer();
        r.lots = c.integer();
        r.outline = c.blob();
        return r;
    });
}

Result<std::vector<StructureLinkTableRow>> read_structure_link_rows(const WorldReader& world) {
    return read_rows<StructureLinkTableRow>(world, STRUCTURE_LINK_TABLE, [](Columns& c) {
        StructureLinkTableRow r;
        r.structure = c.integer();
        r.seq = c.integer();
        r.kind = c.integer();
        r.state = c.integer();
        r.level = c.integer();
        r.to_level = c.integer();
        r.a = c.integer();
        r.b = c.integer();
        r.to_structure = c.integer();
        r.to_room = c.integer();
        r.width = c.integer();
        r.part = c.integer();
        r.points = c.blob();
        return r;
    });
}

Result<std::vector<StructureItemTableRow>> read_structure_item_rows(const WorldReader& world) {
    return read_rows<StructureItemTableRow>(world, STRUCTURE_ITEM_TABLE, [](Columns& c) {
        StructureItemTableRow r;
        r.structure = c.integer();
        r.seq = c.integer();
        r.room = c.integer();
        r.kind = c.integer();
        r.ref = c.integer();
        return r;
    });
}

// Schema 37 (P6-09b 14.1).
Result<std::vector<MatterKindRow>> read_matter_kind_rows(const WorldReader& world) {
    return read_rows<MatterKindRow>(world, MATTER_KIND_TABLE, [](Columns& c) {
        MatterKindRow r;
        r.id = c.integer();
        r.key = c.text();
        r.label = c.text();
        r.base = c.integer();
        r.enabled = c.integer();
        r.floor_only = c.integer();
        r.forms = c.text();
        return r;
    });
}

Result<std::vector<MatterRow>> read_matter_rows(const WorldReader& world) {
    return read_rows<MatterRow>(world, MATTER_TABLE, [](Columns& c) {
        MatterRow r;
        std::int64_t* const a[7] = {&r.id, &r.kind, &r.state, &r.floor, &r.score, &r.subject_type, &r.subject};
        for (std::int64_t* p : a) {
            *p = c.integer();
        }
        r.title = c.text();
        std::int64_t* const b[4] = {&r.year, &r.event, &r.origin_event, &r.chronicle};
        for (std::int64_t* p : b) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterPlaceRow>> read_matter_place_rows(const WorldReader& world) {
    return read_rows<MatterPlaceRow>(world, MATTER_PLACE_TABLE, [](Columns& c) {
        MatterPlaceRow r;
        std::int64_t* const f[12] = {&r.matter, &r.seq, &r.role, &r.form, &r.site, &r.settlement, &r.region, &r.x, &r.y, &r.structure, &r.ref_type, &r.ref_id};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterActorRow>> read_matter_actor_rows(const WorldReader& world) {
    return read_rows<MatterActorRow>(world, MATTER_ACTOR_TABLE, [](Columns& c) {
        MatterActorRow r;
        std::int64_t* const f[14] = {&r.matter, &r.seq,    &r.role,        &r.type,   &r.ref,  &r.event,     &r.side,
                                     &r.stance, &r.toward_type, &r.toward, &r.want, &r.want_type, &r.want_ref,
                                     &r.ending};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterEventRow>> read_matter_event_rows(const WorldReader& world) {
    return read_rows<MatterEventRow>(world, MATTER_EVENT_TABLE, [](Columns& c) {
        MatterEventRow r;
        std::int64_t* const f[3] = {&r.matter, &r.event, &r.role};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterKeyRow>> read_matter_key_rows(const WorldReader& world) {
    return read_rows<MatterKeyRow>(world, MATTER_KEY_TABLE, [](Columns& c) {
        MatterKeyRow r;
        std::int64_t* const f[10] = {&r.matter,     &r.seq,    &r.type,        &r.ref,       &r.cls, &r.place,
                                     &r.holder_civ, &r.reason, &r.reason_type, &r.reason_ref};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterDungeonRow>> read_matter_dungeon_rows(const WorldReader& world) {
    return read_rows<MatterDungeonRow>(world, MATTER_DUNGEON_TABLE, [](Columns& c) {
        MatterDungeonRow r;
        std::int64_t* const f[3] = {&r.structure, &r.matter, &r.tie};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterHookRow>> read_matter_hook_rows(const WorldReader& world) {
    return read_rows<MatterHookRow>(world, MATTER_HOOK_TABLE, [](Columns& c) {
        MatterHookRow r;
        std::int64_t* const f[3] = {&r.matter, &r.hook, &r.tie};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

// Schema 38 (P6-09e 15.1).
Result<std::vector<MatterSideRow>> read_matter_side_rows(const WorldReader& world) {
    return read_rows<MatterSideRow>(world, MATTER_SIDE_TABLE, [](Columns& c) {
        MatterSideRow r;
        std::int64_t* const f[16] = {&r.matter,       &r.seq,         &r.rule,         &r.lead,
                                     &r.want,         &r.want_type,   &r.want_ref,     &r.ending,
                                     &r.voice,        &r.open_type,   &r.open_ref,     &r.service,
                                     &r.service_type, &r.service_ref, &r.service_hook, &r.place};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterEndingRow>> read_matter_ending_rows(const WorldReader& world) {
    return read_rows<MatterEndingRow>(world, MATTER_ENDING_TABLE, [](Columns& c) {
        MatterEndingRow r;
        std::int64_t* const f[11] = {&r.matter, &r.seq,        &r.outcome, &r.object_type, &r.object, &r.gainer_type,
                                     &r.gainer, &r.loser_type, &r.loser,   &r.seal,        &r.side};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterLinkRow>> read_matter_link_rows(const WorldReader& world) {
    return read_rows<MatterLinkRow>(world, MATTER_LINK_TABLE, [](Columns& c) {
        MatterLinkRow r;
        std::int64_t* const f[5] = {&r.a, &r.b, &r.tie, &r.type, &r.ref};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

Result<std::vector<MatterRumourRow>> read_matter_rumour_rows(const WorldReader& world) {
    return read_rows<MatterRumourRow>(world, MATTER_RUMOUR_TABLE, [](Columns& c) {
        MatterRumourRow r;
        std::int64_t* const f[8] = {&r.matter,     &r.seq,        &r.side,      &r.source,
                                    &r.settlement, &r.point_type, &r.point_ref, &r.place};
        for (std::int64_t* p : f) {
            *p = c.integer();
        }
        return r;
    });
}

// Schema 26 (P6-06 8.1).
Result<std::vector<SpellbookTableRow>> read_spellbook_rows(const WorldReader& world) {
    return read_rows<SpellbookTableRow>(world, SPELLBOOK_TABLE, [](Columns& c) {
        SpellbookTableRow r;
        r.id = c.integer();
        r.book = c.integer();
        r.place = c.integer();
        r.state = c.integer();
        r.site = c.integer();
        r.settlement = c.integer();
        r.from_site = c.integer();
        r.event = c.integer();
        return r;
    });
}


// Schema 18 (FA-03 12.1).
Result<std::vector<GuildKindRow>> read_guild_kind_rows(const WorldReader& world) {
    return read_rows<GuildKindRow>(world, GUILD_KIND_TABLE, [](Columns& c) {
        GuildKindRow r;
        r.id = c.integer();
        r.key = c.text();
        r.title = c.text();
        r.noun = c.text();
        r.side = c.integer();
        r.hidden = c.integer();
        r.min_kind = c.integer();
        r.work = c.text();
        return r;
    });
}

// Schema 15 (P5-11 9).
Result<std::vector<ArtifactKindRow>> read_artifact_kind_rows(const WorldReader& world) {
    return read_rows<ArtifactKindRow>(world, ARTIFACT_KIND_TABLE, [](Columns& c) {
        ArtifactKindRow r;
        r.id = c.integer();
        r.key = c.text();
        r.title = c.text();
        r.noun = c.text();
        r.artifact_class = c.integer();
        r.battle_permille = c.integer();
        r.hunt_permille = c.integer();
        r.claim_permille = c.integer();
        return r;
    });
}

Result<std::vector<ArtifactRow>> read_artifact_rows(const WorldReader& world) {
    return read_rows<ArtifactRow>(world, ARTIFACT_TABLE, [](Columns& c) {
        ArtifactRow r;
        r.id = c.integer();
        r.name = c.text();
        r.kind = c.integer();
        r.civ = c.integer();
        r.maker_kind = c.integer();
        r.maker = c.integer();
        r.god = c.integer();
        r.maker_civ = c.integer();
        r.maker_site = c.integer();
        r.made_year = c.integer();
        r.made_event = c.integer();
        r.occasion_event = c.integer();
        r.deep = c.integer();
        r.status = c.integer();
        return r;
    });
}

Result<std::vector<ArtifactHoldingRow>> read_artifact_holding_rows(const WorldReader& world) {
    return read_rows<ArtifactHoldingRow>(world, ARTIFACT_HOLDING_TABLE, [](Columns& c) {
        ArtifactHoldingRow r;
        r.artifact = c.integer();
        r.seq = c.integer();
        r.from_year = c.integer();
        r.to_year = c.nullable_integer();
        r.state = c.integer();
        r.holder_type = c.integer();
        r.holder = c.integer();
        r.region = c.integer();
        r.settlement = c.integer();
        r.site = c.integer();
        r.x = c.integer();
        r.y = c.integer();
        r.event = c.integer();
        r.until_event = c.integer();
        return r;
    });
}

}  // namespace worldgen::db
