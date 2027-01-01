# Code review — The Unmapped

Reviewed on 2027-01-01 at commit `17dc1d4b`, generator **0.63.0**, schema **38**.

This review covers the early-alpha world generator, inspection tools and visualization code. It draws on [README.md](README.md), [CLAUDE.md](CLAUDE.md), the relevant sections of the [design document](docs/design/design.md) and individual [stage specifications](docs/specs/). Playable RPG systems are outside the current prototype's scope.

**Overall assessment:** The project is unusually disciplined for an early-alpha game. The separation between world generation and Godot, the emphasis on reproducibility and the investment in automated validation are worth preserving. The main architectural concern is how the complexity of the generator and its tools will scale as gameplay development begins.

## 1. Findings

The command examples below describe tests performed on disposable worlds. **The file handling examples can delete or overwrite the input database.** Use disposable copies in an isolated directory if reproducing them.

### High — Potential out-of-bounds memory read in the 3D terrain viewer

[terrain_preview_crags.cpp:393](gdext/src/terrain/terrain_preview_crags.cpp#L393)

The rock material loader checks both dimensions of the diffuse and normal textures, but only checks the width of the roughness texture. It subsequently copies one roughness byte for each diffuse pixel.

```cpp
for (int64_t i = 0; i < d.size() / 4; ++i) {
    // Other channels omitted.
    dp[4 * i + 3] = rp[i];
}
```

A 1024 × 512 roughness texture would pass validation. With a 1024 × 1024 diffuse texture, the loop would read twice as many roughness pixels as are available. Introducing a new art asset could produce corrupted rendering or a crash. This finding comes from source inspection.

**Recommendation.** Check the roughness image height and validate the resulting buffer lengths before combining textures. Add a regression test that supplies a rectangular texture and checks for the flat-colour fallback.

### High — Reporting and rendering can destroy the source world

[cli.cpp:1623](tools/worldgen-cli/cli.cpp#L1623) · [output.cpp:178](tools/worldgen-cli/output.cpp#L178)

The following command succeeded and replaced a disposable SQLite world database with an ASCII report.

```bash
worldgen-cli report --db world.db --out world.db --force
```

Rendering commands share the same output mechanism. Although `--force` explicitly permits overwriting an existing destination, allowing an inspection command to destroy its input makes scripting mistakes unnecessarily costly.

**Recommendation.** Reject equivalent input and output paths for read-only inspection commands, including filesystem aliases. Test that the original database remains byte-identical after rejection.

### High — Temporary file handling can delete unrelated files

[output.cpp:183–198](tools/worldgen-cli/output.cpp#L183-L198) · [writer.cpp:2197–2221](worldgen/src/db/writer.cpp#L2197-L2221)

Both output implementations use a predictable `<output>.partial` path. The database writer also uses `<output>.partial-journal`. They treat existing files at these locations as leftovers from a failed operation and remove them.

The following command succeeded and the original database disappeared, even without `--force`.

```bash
worldgen-cli report --db export.partial --out export
```

The same design creates a race between concurrent processes writing to the same destination. One process can remove another process's active temporary file. The existing P0 specification calls for stale-file cleanup, so the fix should include revisiting that requirement.

**Recommendation.** Use uniquely named, exclusively created temporary files in the destination directory. Only clean up files owned by the current operation. Test both a pre-existing unrelated file and two simultaneous writers.

### Medium — Historical map exports disagree with the Godot viewer

[cli.cpp:1531–1538](tools/worldgen-cli/cli.cpp#L1531-L1538) · [viewer_model_matter.cpp:555](gdext/src/viewer/viewer_model_matter.cpp#L555) · [history_state_matter.cpp:76](gdext/src/viewer/history_state_matter.cpp#L76)

The Godot viewer restricts great-matter rings to the final year of history. The CLI draws them regardless of the selected year.

```bash
worldgen-cli render --db world.db \
    --composite map --markers --year 0 --matter
```

The resulting image differed from an otherwise identical year-zero export without `--matter`. Present-day narrative information can appear on a historical map thousands of years before the relevant events.

**Recommendation.** Establish a common temporal visibility rule for the CLI and viewer. Either reject the option for historical years or suppress the rings consistently. Test year zero and the final year.

### Medium — Replacement fallback can lose a previously valid output

[writer.cpp:353–386](worldgen/src/db/writer.cpp#L353-L386) · [output.cpp:209–221](tools/worldgen-cli/output.cpp#L209-L221)

When a replacement rename fails, the fallback can delete the original destination and then attempt another rename. If that second rename fails, the previous file is gone.

The database implementation explicitly acknowledges this risk in a comment. Its production fallback is Windows-specific. The CLI output implementation has similar behavior. This weakens the otherwise careful atomic-output design. This finding comes from source inspection.

**Recommendation.** Preserve the original file when replacement fails. Prefer a platform-specific atomic replacement operation where necessary. Use fault injection to verify that a failed replacement leaves the prior file intact.

### Low — Invalid rendering options are silently ignored

[cli.cpp:927](tools/worldgen-cli/cli.cpp#L927) · [cli.cpp:1201–1219](tools/worldgen-cli/cli.cpp#L1201-L1219)

The following commands produced byte-identical PNG files when given separate output paths.

```bash
worldgen-cli render --db world.db --plan 1 --out plain.png
worldgen-cli render --db world.db --plan 1 --matter --out matter.png
```

The second succeeds even though `--matter` requires `--markers`. Specialized rendering modes return before the general option validation runs, and their individual exclusion lists omit `matter`.

**Recommendation.** Centralize rendering-mode option validation. Maintaining separate exclusion lists makes this regression likely whenever a new option is introduced. Test incompatible flags across settlement plans, site plans, hold plans and sky renders.

## 2. Architectural assessment

### Strengths to preserve

| Area | Assessment |
|---|---|
| Engine-independent generator | Keeps generation independently testable and portable. |
| Deterministic generation | Supports bug reproduction, sharing seeds and regression testing. |
| SQLite world representation | A sensible choice for a persistent, inspectable, procedurally generated world. |
| Staged generation | Clear dependencies and useful intermediate inspection capabilities. |
| Data-driven tuning | Particularly valuable for balancing a procedural RPG. |
| Historical records and relationships | A promising foundation for emergent storytelling and consequential quests. |
| Separate inspection indexes | Good separation between generation algorithms and consumers of generated data. |
| Stage specifications and calibration | Unusually rigorous for an early game prototype. |

### A. The cost of adding a feature is growing

A new derived concept can require coordinated changes across generation algorithms, database schema and writer, reader and validation, inspection indexes, reports and hashes, CLI rendering, Godot viewer state, viewer controls and browser, golden files and historical compatibility tests.

The great-matter implementation illustrates this cost. Missing CLI validation and inconsistent historical display are two examples of what happens when a feature crosses so many independently maintained boundaries.

Begin consolidating common behavior into the inspection library. Temporal visibility, display eligibility and rendering options are good initial candidates.

### B. The viewer is accumulating too much responsibility

Several files are becoming central coordination points across the viewer, CLI and database layer.

- [history_state.cpp](gdext/src/viewer/history_state.cpp)
- [viewer_model.cpp](gdext/src/viewer/viewer_model.cpp)
- [viewer_screen.cpp](gdext/src/viewer/viewer_screen.cpp)
- [cli.cpp](tools/worldgen-cli/cli.cpp)
- [writer.cpp](worldgen/src/db/writer.cpp)

For example, `HistoryState::reset()` manually clears a substantial collection of caches and indexes. Each new feature introduces a risk of stale state when loading a second world, changing years or switching overlays.

Progressively group related state into objects with their own initialization and lifetime. Loading a new world could then replace the relevant objects wholesale.

### C. Generation-time validation needs a clear boundary with runtime loading

Extensive validation is a strength of the generator. As the project progresses, distinguish three use cases.

| Operation | Appropriate validation |
|---|---|
| Generating a world | Comprehensive invariants and structural checks |
| Inspecting or diagnosing a world | Full validation available on demand |
| Starting or loading a game | Fast compatibility checks and incremental loading of required data |

The current tooling can afford considerable work when opening a world. Loading screens, fast travel and VR responsiveness will impose different constraints. Establish and measure loading budgets before gameplay code starts depending heavily on the existing inspection interfaces.

### D. Plan for mutable game state alongside generated history

The generated world is a natural immutable baseline. Gameplay will introduce NPC deaths, ownership changes, loot removal, quest outcomes, destroyed or restored structures, faction relationships and changes to the great matter.

Preserve the generated database and store player-induced changes separately, with stable references back to generated entities. This will make save compatibility, debugging, restarting worlds and reproducing problems easier.

### E. Keep the testing strategy maintainable

The documentation indicates that older suites sometimes use historical control data, exclude newer tables from identity comparisons and maintain several generations of golden values. These decisions are individually understandable. Collectively, they can make it difficult to identify which tests exercise the current shipped configuration.

Distinguish four explicit test categories.

1. **Algorithm tests** use small, purpose-built fixtures.
2. **Historical regression tests** preserve previous behavior.
3. **Current-world integration tests** use actual shipped data.
4. **Statistical quality tests** cover representative seed populations.

The current-world integration category deserves particular protection as development progresses.

## 3. Verification performed

The review used the existing Linux GCC release build with GDExtension enabled. It reported generator 0.63.0 and schema 38.

| Check | Result |
|---|---|
| Determinism lint | Passed — 371 C++ files and 18 CMake files |
| Seed 42, 512 × 512 map, one thread versus eight threads | Byte-identical databases |
| Intermediate generation from history through hooks, 12 stopping points | Passed |
| Reports and marker rendering on those intermediate worlds | Passed |
| Single-race worlds with one civilization and 2,000 years of history | Passed for five tested races |
| Great-matter dossier generation | Passed |
| Source database overwrite | Confirmed |
| Temporary file deletion | Confirmed |
| Ignored render option | Confirmed |
| Historical great-matter rendering inconsistency | Confirmed |

The 12 stopping points were `history`, `routes`, `sites`, `marks`, `spellbooks`, `rock`, `plans`, `moods`, `creatures`, `structures`, `sky` and `hooks`.

All five single-race worlds fell back to the elder-seat great matter at floor 4. These runs used seed 1, a 512 × 512 map and the elf, dwarf, orc, goblin and human races individually. This may be appropriate given the constrained settings. It provides a useful case for evaluating narrative variety outside default configurations. A single seed cannot establish how often this happens across worlds.

**Review limitations.** This was a targeted code review and smoke-test pass. It did not include a clean rebuild, the entire automated test suite, independent cross-platform determinism checks, launching Godot or exercising VR hardware. The terrain memory issue and replacement fallback risk were identified by source inspection. No repository files were modified during the original review.

## 4. Recommended priorities

| Priority | Work |
|---|---|
| **P1** | Fix terrain texture bounds validation. |
| **P1** | Protect source databases and unrelated temporary files from deletion. |
| **P2** | Align historical overlay behavior between the CLI and viewer. |
| **P2** | Consolidate CLI option validation and safe file replacement. |
| **P2** | Run the deferred full debug, sanitizer and integration suites at P6 close. |
| **P3** | Reduce duplicated viewer and inspection responsibilities. |
| **P3** | Define the runtime loading and save-state architecture before expanding gameplay. |

## 5. Bottom line

Continue building on this codebase. The review found no compelling reason for a rewrite or a change of technology.

The strongest part of the project is its commitment to producing a coherent, reproducible world with an inspectable history. The biggest strategic risk is expanding the simulation faster than the team establishes how the player will experience it.

Once P6 closes, prioritize a small playable vertical slice that exercises one generated settlement, one dungeon, one quest and one persistent consequence. That will provide practical feedback about how well the existing generator interfaces serve the game.
