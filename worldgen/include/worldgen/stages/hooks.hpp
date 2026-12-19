#pragma once

// Stage P6-07 hooks (spec docs/specs/p6-07-quest-hooks.md 3): the placed
// chronicles and the quest hooks, derived after spellbooks. It reads the
// history rows of 3, the derived sites, dungeon records, prizes and copies of
// books of the same run exactly as written, the data kind quest_hook and the
// tuning derive.hooks, and writes only the tables quest_template,
// quest_template_param, chronicle, quest_hook and quest_hook_param, its
// meta.stages entry and the meta keys of 9.3. One thread; no random draw.

#include <string_view>

#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

// The stage name recorded in meta.stages (P6-07 3).
inline constexpr std::string_view HOOKS_STAGE = "hooks";

// The stage entry point (P1-00 3). FatalError "hooks: input precondition:
// no region rows" when the earlier stages of the same run are absent.
void run_hooks(StageContext& context);

}  // namespace worldgen::stages
