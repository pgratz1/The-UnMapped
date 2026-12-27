#pragma once

// The text report of worldgen-cli report, format v3 (spec P0-04 section 7,
// amendment 16c; P1-00 section 10.3; P1-07 section 7).

#include <string>
#include <string_view>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::inspect {

// First line of format v1, without its line feed (P0-04 7). No longer
// emitted; kept for reference.
inline constexpr std::string_view REPORT_HEADER_V1 = "# worldgen report v1";

// First line of format v2, without its line feed (P1-00 10.3). This is the
// format before P1-07; no longer emitted.
inline constexpr std::string_view REPORT_HEADER_V2 = "# worldgen report v2";

// First line of format v3, without its line feed (P1-07 7): v2 with the
// heights of [geography] in true metres. No longer emitted.
inline constexpr std::string_view REPORT_HEADER_V3 = "# worldgen report v3";

// First line of format v4, without its line feed (P6-03 16): v3 with the
// section [routes] appended when meta.stages holds routes. No longer emitted.
inline constexpr std::string_view REPORT_HEADER_V4 = "# worldgen report v4";

// First line of format v5, without its line feed (P6-04 15): v4 with the
// section [derived_sites] appended after [routes] when meta.stages holds
// sites. No longer emitted.
inline constexpr std::string_view REPORT_HEADER_V5 = "# worldgen report v5";

// First line of format v6, without its line feed (P6-05 13): v5 with the
// section [land_marks] appended after [derived_sites] when meta.stages holds
// marks. No longer emitted.
inline constexpr std::string_view REPORT_HEADER_V6 = "# worldgen report v6";

// First line of format v7, without its line feed (P6-04a 15): v6 with the
// dungeon prizes in [derived_sites] (eight inhabitant and seven goal counts,
// and the lines dens to dungeons_with_prize after dungeon_levels_p50).
inline constexpr std::string_view REPORT_HEADER_V7 = "# worldgen report v7";
// First line of format v8, without its line feed (P6-06 11): v7 with the
// section [spellbooks] after [land_marks] when meta.stages holds spellbooks.
inline constexpr std::string_view REPORT_HEADER_V8 = "# worldgen report v8";
// First line of format v9, without its line feed (P6-06a 2.8): v8 with five
// counts in roads_by_trace and the lines ferries and ferry_cells after
// bridges in [routes].
inline constexpr std::string_view REPORT_HEADER_V9 = "# worldgen report v9";
// First line of format v10, without its line feed (P6-07 13): v9 with the
// sections [chronicles] and [quest_hooks] after [spellbooks].
inline constexpr std::string_view REPORT_HEADER_V10 = "# worldgen report v10";
// First line of format v11, without its line feed (P6-07b 10): v10 with the
// lines findable_prizes and floor_findables in [derived_sites] and
// findable_prizes_hooked in [quest_hooks].
inline constexpr std::string_view REPORT_HEADER_V11 = "# worldgen report v11";
// First line of format v12, without its line feed (P6-07a 13): v11 with the
// section [rock] appended last when meta.stages holds rock. This is the
// format build_report emits.
inline constexpr std::string_view REPORT_HEADER_V12 = "# worldgen report v12";
// First line of format v13, without its line feed (P6-08 20): v12 with the
// section [plans] appended last when meta.stages holds plans.
inline constexpr std::string_view REPORT_HEADER_V13 = "# worldgen report v13";
// First line of format v14, without its line feed (P6-08b 19): v13 with
// twelve lines appended at the end of [plans].
inline constexpr std::string_view REPORT_HEADER_V14 = "# worldgen report v14";
// First line of format v15, without its line feed (P6-08c 19): v14 with
// thirteen lines appended at the end of [plans].
inline constexpr std::string_view REPORT_HEADER_V15 = "# worldgen report v15";
// First line of format v16, without its line feed (P6-08a 17): v15 with the
// sections [moods] and [creatures] appended last, each when its stage ran.
inline constexpr std::string_view REPORT_HEADER_V16 = "# worldgen report v16";
// First line of format v17, without its line feed (P6-08d 15): v16 with the
// section [sky] appended last when meta.stages holds sky. This is the format
// The format of generators 0.58.x.
inline constexpr std::string_view REPORT_HEADER_V17 = "# worldgen report v17";
// First line of format v18, without its line feed (P6-09 21): v17 with the
// section [structures] after [creatures] and before [sky] when meta.stages
// holds structures. The format of generators 0.59.x.
inline constexpr std::string_view REPORT_HEADER_V18 = "# worldgen report v18";
// First line of format v19, without its line feed (P6-09d 15): v18 with five
// hold lines in [structures] after child_mines. The format of generator
// 0.60.0.
inline constexpr std::string_view REPORT_HEADER_V19 = "# worldgen report v19";
// First line of format v21, without its line feed (P6-09a 12): v19 with the
// line kin_removed in [creatures] after its floor lines. No build emitted a
// v20 (P6-09d shipped v19; the P6-09a spec counts from P6-09d r3's v20).
inline constexpr std::string_view REPORT_HEADER_V21 = "# worldgen report v21";
// First line of format v22, without its line feed (P6-09b 17): v21 with the
// block [great_matter] after [quest_hooks] in a world that ran stage matter.
// This is the format build_report emits.
inline constexpr std::string_view REPORT_HEADER_V22 = "# worldgen report v22";
// P6-09e 18: v23, the block [great_matter] with fourteen actor roles, eight place roles and the lines from sides on.
inline constexpr std::string_view REPORT_HEADER_V23 = "# worldgen report v23";

// Text escaped for a report line (P0-04 7): a backslash becomes "\\", each
// control byte (0x00-0x1F, 0x7F) becomes "\xHH" with upper-case hex, every
// other byte (UTF-8 sequences included) is copied unchanged.
[[nodiscard]] std::string escape_report_text(std::string_view text);

// The whole report of an open world, format v3: UTF-8, LF line endings, no
// trailing spaces, ending with a line feed. The header line
// REPORT_HEADER_V3, then the sections of v1 unchanged (P0-04 7): [meta]
// (every meta row in key order, "<key> = <value>", or "<key> =" for an
// empty value), [tables] (every non-sqlite_* table, ascending name,
// "<table> = <rows>") and [layers] (one line per layer in id order,
// "<name> <format> <w>x<h> codec=<c> bytes=<blob length> min=<min>
// max=<max>", or "(none)"). Keys, values, table and layer names all go
// through escape_report_text. Then, when the world has a layer named
// `elevation`, the section [geography] of P1-00 10.3 (geography_section in
// geography.hpp), reading the layers elevation, water, flow_dir,
// flow_accum, river and lake. Then, when table age has a row, the section
// [chronology] of P3-03 9.1 (chronology_section in chronology.hpp), after
// the checks of tables race and age (corrupt_layer, "corrupt table 'race':
// ..." or "corrupt table 'age': ...").
//
// Decodes every layer for min and max, so a corrupt layer is a
// corrupt_layer error; other reader errors are passed on. A geography layer
// that cannot be used (wrong element type or size, or a flow_dir that does
// not lead to the ocean; geography_layers_problem) is also reported as
// corrupt_layer, with a message naming the layer (reading chosen: an input
// error, exit 3 in the CLI).
//
// v4 (P6-03 16): the header REPORT_HEADER_V4, and after the last v3 section
// the section [routes] (routes_section) when meta.stages holds routes.
// v5 (P6-04 15): the header REPORT_HEADER_V5, and after [routes] the section
// [derived_sites] (derived_sites_section, site_index.hpp) when meta.stages
// holds sites.
// v6 (P6-05 13): the header REPORT_HEADER_V6, and after [derived_sites] the
// section [land_marks] (land_marks_section, land_mark_index.hpp) when
// meta.stages holds marks.
// v7 (P6-04a 15): the header REPORT_HEADER_V7, and the dungeon prizes in
// [derived_sites].
// v8 (P6-06 11): the header REPORT_HEADER_V8, and after [land_marks] the
// section [spellbooks] (spellbooks_section, spellbook_index.hpp) when
// meta.stages holds spellbooks.
// v9 (P6-06a 2.8): the header REPORT_HEADER_V9, and the ferry roads in
// [routes].
// v10 (P6-07 13): the header REPORT_HEADER_V10, and after [spellbooks] the
// sections [chronicles] and [quest_hooks] (quest_hooks_section,
// hook_index.hpp) when meta.stages holds hooks.
// v11 (P6-07b 10): the header REPORT_HEADER_V11, and the findables lines in
// [derived_sites] and [quest_hooks].
// v12 (P6-07a 13): the header REPORT_HEADER_V12, and the section [rock]
// (rock_section, rock_index.hpp) last when meta.stages holds rock.
// v13 (P6-08 20): the header REPORT_HEADER_V13, and the section [plans]
// (plans_section, plan_index.hpp) last when meta.stages holds plans.
// v16 (P6-08a 17): the header REPORT_HEADER_V16, and the sections [moods]
// (moods_section, land_mood_index.hpp) and [creatures] (creatures_section,
// creature_index.hpp) last, each when meta.stages holds its stage.
// v17 (P6-08d 15): the header REPORT_HEADER_V17, and the section [sky]
// (sky_section, sky_index.hpp) last when meta.stages holds sky.
[[nodiscard]] db::Result<std::string> build_report(const db::WorldReader& world);

// P6-03 16: the section [routes] of a world whose meta.stages holds routes,
// with its header line and a line feed after every line; the history is
// loaded (load_history) and the table read through RoadIndex::load, whose
// first error is returned.
[[nodiscard]] db::Result<std::string> routes_section(const db::WorldReader& world);

}  // namespace worldgen::inspect
