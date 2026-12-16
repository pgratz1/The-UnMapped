#pragma once

// Stage P6-06 spellbooks (spec docs/specs/p6-06-spellbooks.md 3): the copies
// of the books history wrote, derived after marks. It reads the history rows
// of 3 (book, figure, site, settlement, civilization, event,
// event_participant, relation, faction, god, guild_kind) and the derived
// sites of the same run exactly as written, and writes only the table
// spellbook, its meta.stages entry and the meta keys of 8.3. One thread; no
// random draw; rows in the order of 6.

#include <string_view>

#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

// The stage name recorded in meta.stages (P6-06 3).
inline constexpr std::string_view SPELLBOOKS_STAGE = "spellbooks";

// The stage entry point (P1-00 3). FatalError "spellbooks: input
// precondition: ..." when the earlier stages of the same run are absent.
void run_spellbooks(StageContext& context);

}  // namespace worldgen::stages
