#pragma once

#include <string_view>

namespace worldgen {

// The generator version (spec P0-02 section 5.5), recorded as
// meta.generator_version in every world.db. Format MAJOR.MINOR.PATCH,
// decimal, no leading zeros. Changed by hand: any merged change that alters
// output bytes for any input bumps it, and the golden hashes are updated in
// the same branch. Never derived from git, the build date or the compiler.
// 0.1.0 until seed phrases were scrubbed (P0-02 amendment 12); 0.2.0 until
// the first geography stage (elevation, P1-01) and the `worldgen` data kind
// (P1-00 6.4 rule 4); 0.3.0 until the hydrology stage (P1-02) joined the
// default pipeline; 0.4.0 until the hydrology tie-break on flats (P1-02 H2,
// stream geo.hydrology.flat); 0.5.0 until the elevation passes and final
// talus (P1-01 fourth version, schema 2); 0.6.0 until the climate stage
// (P1-03) joined the default pipeline; 0.7.0 until the biome stage (P1-04)
// joined it with schema 3 (tables biome and climate); 0.8.0 until the biome
// variety revision (P1-04 third version, P1-03 C2b, schema 4); 0.9.0 until
// the resources stage (P1-05) joined it; 0.10.0 until the regions stage
// (P1-06) joined it with schema 5 (tables region, region_border and
// region_biome); 0.11.0 until the history data kinds race, culture and
// history (P3-01) entered every world's content hash; 0.12.0 until the
// chronology stage (P3-03) joined it with schema 6 (tables race,
// race_biome, culture, god and age, eight history meta keys); 0.13.0 until
// the history stage (P3-04, the engine with stub subsystems) joined it with
// schema 7 (thirteen history tables, meta key history_end_year); 0.14.0
// until the peoples subsystem (P3-05: awakenings, growth, foundings,
// pressures, secession; event kinds 6 to 19, tuning history.peoples, race
// field density_permille) replaced the stubs; 0.15.0 until the conflict
// subsystem (P3-06: strain, claims, wars, battles, sieges, conquest; event
// kinds 20 to 30, tuning history.conflict, race field prowess_permille,
// goblin aggression 600) joined it; 0.16.0 until the P3-08 follow-ups
// (names, peoples: kind 31); 0.17.0 until the P3-09 conflict balance
// (flight of a last refuge, costs of a lost war, weariness, revenge,
// muster, local levies, concealment, home defence: kinds 32 and 33, eleven
// history.conflict fields, three race fields); 0.18.0 until the P3-10
// wording, site and conflict follow-ups (kinds 37 and 38, the cause list
// placeholder, thousands separators, site weights, name cores, region
// keepers per land noun, five conflict rules); 0.19.0 until the P3-11
// follow-ups (orc awakening_population, kinds 39 and 40, faerie syllables,
// no repeated syllable, tard, small numbers as words); 0.20.0 until the
// P5-01 follow-ups (fresh claims, the quarrel's strength test, kinds 41 and
// 42, battle toll factors, flare_min_years, fewer grim region names, name
// filter entries, one number form per clause); 0.21.0 until P5-12 (regions
// renamed by history, kind 43, schema 8, the fused-suffix rule, the name
// filter on region names); 0.22.0 until P5-02 (beasts, monsters and sites,
// kinds 44 to 55, schema 9, the ghost rule, settlement endings); 0.23.0
// until P5-03 (race relations, mixed settlements and migrations, kinds 56 to
// 62, schema 10, the P5-02 follow-ups); 0.24.0 until P5-03a (relations
// follow-ups: peace, common enemies, meetings by word, graded settlers, the
// expulsion gap, the undead threshold by world population, new event values
// of kinds 57, 60 and 62); 0.25.0 until P5-04 (alliances, trade, mines and
// arms, kinds 63 to 78, schema 11); 0.26.0 until P5-06 (figures: rulers,
// generals, heroes and casters, kinds 79 to 92, schema 12 with tables figure
// and book; every ruin stays); 0.27.0 until P5-04a (relations and alliances
// follow-ups: spoils that sour, refusals and betrayals with a motive, notable
// renewals, the turn cool-down, towers apart and ended); 0.28.0 until P5-07
// (mountain depths: deepening mines, deep horrors, sealed and lost holds,
// kinds 93 to 96, schema 13 with monster_kind.wake 3); 0.29.0 until P5-08
// (the pantheon, divine interventions and cults, kinds 100 to 110, schema 14
// with the god columns and table faction); 0.30.0 until P5-11 (artifacts,
// smiths, kinds 111 to 116, schema 15 with tables artifact_kind, artifact and
// artifact_holding); 0.31.0 until P5-11a (artifact follow-ups: casting
// out, kind 119, corruption citations, epithets shown from their deed,
// the dark gift's wording); 0.32.0 until P5-11b (the corrupted ruler's
// dark deed, kind 120, streams 131 and 132); 0.33.0 until FA-01
// (vassalage, kinds 121 to 128, streams 133 to 139, schema 16 with the
// relation kind vassal); 0.34.0 until FA-01a (vassalage follow-ups:
// abandonment, release reasons, refusal and rebellion motives, tribute
// period); 0.35.0 until FA-02 (faiths: spread links, the change of faith,
// hidden worship in towns, kinds 129 to 131, streams 140 to 142, schema 17
// with the relation kind hidden_in); 0.36.0 until FA-03 (the six guilds,
// kinds 132 to 135, streams 143 to 150, schema 18 with table guild_kind,
// column faction.subkind and the relation kind chapter); 0.37.0 until
// FA-03a (guild follow-ups: occasions, the record year, towns and returns on
// a driving-out, the drive rate per million, streams 151 and 152, schema 18
// unchanged); 0.38.0 until FA-04 (knightly orders, kinds 136 to 141,
// streams 153 to 158, schema 19 with the codes of an order, its seats and
// the relation kinds sworn and serves); 0.39.0 until P1-07 (mountain
// height: one stored height unit above sea level is 4 cm, schema 20 with no
// DDL change, no layer or table byte changed); 0.40.0 until FA-04a (orders
// in battle: an order's term in the win chance, 137 only when it mattered,
// values and a role on kinds 136 to 140, the pantheon's realm ends before a
// deed's suppression, schema 20 unchanged); 0.41.0 until FA-05 (stage
// close: a 137 in its battle's year, battles naming their orders, values on
// kinds 132 and 137, late order windows and hunt orders at their seat,
// schema 20 unchanged); 0.42.0 until P6-01 (carried follow-ups: the order
// clause of kinds 71 and 85, schema 20 unchanged, history rows unchanged);
// 0.43.0 until P6-02 (roads, passes and the sea, schema 21); 0.44.0 until
// P6-03 (the road network, schema 22); 0.45.0 until P6-04 (sites and
// dungeon records, schema 23, history rows unchanged); 0.46.0 until P6-05
// (land marks, schema 24, history rows unchanged); 0.47.0 until P6-04a
// (dungeon prizes, schema 25, history rows unchanged); 0.48.0 until P6-06
// (spellbooks, schema 26, history rows unchanged); 0.49.0 until P6-06a
// (ferry crossings and mark sizes, schema 27, history rows unchanged); 0.50.0
// until P6-07 (quest hooks and placed chronicles, schema 28, history rows
// unchanged); 0.51.0 until P6-07b (the floor of findables and hook polish,
// schema 28 unchanged, history rows unchanged); 0.52.0 until P6-07a (rock
// character, schema 29, history rows unchanged); 0.53.0 until P6-08
// (settlement plans, schema 30, history rows unchanged); 0.54.0 until P6-08b
// (frame rules of the richer race kits, schema 31, history rows unchanged);
// 0.55.0 until P6-08c (kit character and the faerie veil, schema 32, history
// rows unchanged); 0.56.0 until P6-08a (creatures of place and land moods,
// schema 33, history rows unchanged); 0.57.0 until P6-08d (the sky table,
// schema 34, history rows unchanged); 0.58.0 until P6-09 (site plans, schema
// 35, history rows unchanged); 0.59.0 until P6-09d (richer holds, schema 35
// unchanged, history rows unchanged); 0.60.0 until P6-09a (named monsters:
// the hydra, griffin, hag and lake serpent act in history, schema 36 with no
// DDL change, every history table moves); 0.61.0 until P6-09b (the great
// matter: stage matter, schema 37, eight new tables, no earlier byte moves);
// 0.62.0 until P6-09e (matter: sides and choice: schema 38, matter_actor and
// matter_key gain columns, four new tables, no earlier byte moves); now 0.63.0.
inline constexpr std::string_view GENERATOR_VERSION = "0.63.0";

// Returns GENERATOR_VERSION (P0-02 5.5). A world is only guaranteed
// reproducible under the same generator version (design doc section 4).
[[nodiscard]] std::string_view generator_version() noexcept;

}  // namespace worldgen
