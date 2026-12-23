# P6-09 site plans: delta determinism audit, rounds 3 and 4

Branch `p6/09-site-plans` at da976389, against the audited commit 72487a6f (`p6-09-site-plans-audit.md`). Engine
commits in between: b84a6bd4 (round 3: worthy candidates, `great_rank`), fa6c2fe1 (round 4: `great_count`, shipped
values) and da976389 (ST3 message, L-27). Rulings `p6-09-round3-rulings.md` and `p6-09-round4-rulings.md`.

## Verdict: pass

No blocking finding. Nothing in the delta can make `world.db`, the world report or a reader error differ between
GCC, Clang and MSVC. Six advisories follow; none changes output as built.

Limits, by the brief: nothing was built or run except the lint. MSVC is proven only by CI, and no CI run on a commit
with these changes was seen by this audit (D-A2 is the one line worth watching there).

## Blocking findings

None.

## Advisories

**D-A1. A discarded trial is still undone by restoring the counters only (A1 of the first audit, now more exposed).**
`worldgen/src/derive/structures.cpp:1393` to `:1433` (`choose_great`). Checked again for the delta: the only member
of `World` that a `Maker` writes is `World::counters` (the thirteen increments listed in A1; a search for any other
write through `w_` finds none), `Maker` reads `done_` only for its parent hold (`structures_grow.cpp:715`), and no
`Maker` reads a counter. So a trial is a pure function of its `Pre` and of its parent hold, and the save at `:1394`
and the restore at `:1433` are enough. As built it is not a real risk. What changed is the exposure: round 2 stopped
at the first fit candidate, round 4 goes on until `great_count` are found or the list ends, so in a world with few
fit candidates every worthy candidate is trial-built. One later write to `World` from a `Maker` (a cache, a
statistic outside `counters`) would now leak from many trials, and it would leak the same way in the reader's ST14,
so no check would see it. Fix, unchanged and now worth doing in P6-10: `Maker` takes `const World&` and a separate
`StructuresCounters&`; the trials get a scratch counter object, and the save and restore go.

**D-A2. One implicit `int` to `char` argument, unproven on MSVC.**
`structures.cpp:1365`: `great_worthy.push_back(c.worthy ? 1 : 0)` into `std::vector<char>`. GCC and Clang accept it
under `-Wconversion` (both arms are constants). MSVC `/W4` with warnings as errors normally folds such a conditional
too, but there is no earlier use of this exact form in the tree to lean on (`conflict_war.cpp:309` pushes into an
`int64` vector). A compile failure, not an output difference. Fix: `c.worthy ? char{1} : char{0}`, or a
`std::vector<std::uint8_t>` with a cast. Everything else new is clean for MSVC: no `std::clamp`, no floating point,
the casts at `:1392`, `:1439` and `:1441` are explicit, the comparisons are `size_t` with `size_t`
(`further.size() >= extra`) and `int64` with `int64` (`structure_checks.cpp:598`), `<iterator>` is now included
(`structures.cpp:10`, A8 closed) and the two dead stores are gone.

**D-A3. `great_count` 0 wraps to "no limit" when `derive_structures` is called with a hand-made tuning.**
`structures.cpp:1392`: `static_cast<std::size_t>(great_count) - 1U`. The data loader and the reader's meta range
check keep the field in 1 to 8, so no generated or read world reaches it. A test that fills `StructuresTuning` by
hand with 0 gets every fit worthy candidate (the same on every platform). Fix: `std::max<std::int64_t>(great_count, 1)`
before the cast, or a `fail`.

**D-A4. The cheap ST3 does not see a wrong further great dungeon.**
`structure_checks.cpp:593` to `:626`: without `recompute` the reader checks the count and the first row only; a
world whose second or third `great` flag sits on the wrong row is refused only by ST14 (`x<id> differs from the
rules`, the smallest id, since the build is in id order). `report` always runs `verify`, so the shipped path is
covered; a `load` without recomputation is not. Same result on every platform. For the as-built spec: say that the
set is ST14's.

**D-A5. ST3 sums `great` before the range check (older than this delta).**
`structure_checks.cpp:597`: `great += x.great` and `catacombs += x.catacomb` run over all rows before `check_one`
tests `in_range(x.great, 0, 1)` (`:138`). Two rows of a damaged file with values near 2^62 overflow a signed sum,
which is undefined. Generated worlds cannot reach it. Fix: add `x.great == 1 ? 1 : 0`, as the two new tests on the
same lines already read it.

**D-A6. Cost (A9), somewhat worse.**
`choose_great` now trial-builds up to every worthy candidate, where round 2 built up to the first fit one; it runs
once in the stage, once in ST14 and once in every call of `structure_for` (`structures.cpp:1553`), which also reruns
the pre-pass. The engineer measured seed 42 at 27.77 s against 27.4 s. `structure_for` has no caller in `worldgen/`,
the CLI or `gdext/` today, so its cost is latent; a future caller that asks for many structures should get a form
that takes a prepared `World`. A world with many unfit worthy candidates (a hand-made `great_min` near 64) is the
worst case and was not measured. Cost only.

## What was checked

Read: the rulings of rounds 3 and 4, the round 3 and round 4 sections of `p6-09-impl-notes.md`, the whole of
`git diff 72487a6f..da976389 -- worldgen/src worldgen/include tools/worldgen-cli/src
game/data/derive/structures.toml` (seven files, 99 lines added), and around it `structures.cpp:1318` to `:1568`
(pre-pass tail, `choose_great`, `derive_structures`, `structure_for`), `structure_checks.cpp:126` to `:142` and
`:560` to `:665`, `structures_internal.hpp:95` to `:160` and `:222` to `:250`. Searched: every read of `Pre::great`
and of `great_*`, every write through `w_`, every use of `done_`, callers of `structure_for`.

1. **Candidate order (`structures.cpp:1349` to `:1361`).** `std::stable_sort` with an integer comparison on
   (prizes, T) or (T, prizes) by `great_rank`, then the owner id ascending. A candidate is never a hold, so its owner
   is a site and each site owns at most one structure: the owners are distinct and the order is total for both
   values, whatever the sort's stability. The input is in id order. `worthy` is carried in the same record, so the
   parallel vector `great_worthy` cannot fall out of step. Worthiness reads the owner's dungeon row and the pre-pass
   state only.
2. **The trials (`:1371` to `:1444`).** The list is the worthy candidates in their order, or all when none is
   worthy. Each trial copies one `Pre`, sets `great` on the copy, and builds into a local result; the parent hold of
   a child mine is built once into the local vector `made` with its true flags (a hold is never a candidate, so its
   `great` is always 0, as in the real pass). No trial result is kept. A trial's outcome does not depend on which
   others ran, so the set is a function of the list: the first fit, or the fallback with the most sound rooms (the
   earlier of equals, `sound > best`), then the later fit ones up to `great_count` in all, and none when the first
   is a fallback or no candidate is worthy (`extra` 0). The early exit at `:1399` only saves work. Flags are set on
   `World::pre` after the loop and after the counters are restored; `counters.great` is the first. See D-A1.
3. **Ids, order and keys.** `Pre::great` is read in three places, all in `Maker` (`structures_built.cpp:31`,
   `structures_grow.cpp:395` and `:829`). The pre-pass assigns ids, levels, states and kits before `choose_great`
   and reads no flag. `derive_structures` (`:1531`) builds each structure once, in ascending id, with its final flag,
   and writes rows in that order. No draw key holds a trial number or a count of great dungeons; no stream was added
   (184). The claim of the notes holds.
4. **Reader.** ST3's scan is over the stored rows in id order with integer tests; its two messages name a fixed row
   (the row that passes `great_count`, L-27, else `structures.great`), and they are returned after the per-structure
   checks, as before. ST14 calls the same `derive_structures` and compares in id order, so writer and reader share
   one implementation of the choice. No map, no pointer order. See D-A4 and D-A5.
5. **Report (`structures_report.cpp:222` to `:231`).** `great = <structures.great>` then `/<id>` for the other rows
   with `great` 1 in the index's row order, which is the table's id order. Integer text through `num`, LF only.
6. **Data.** `great_rank` and `great_count` are appended last in the field list (`structures.hpp:165`), so the
   meta-key order and the content hash follow the same rule as the 40 earlier fields; `STRUCTURES_FIELD_COUNT` 42.
   R4-3 changes two defaults and two data values only.
7. **Lint.** `determinism_lint.py`: 354 C++ files, 18 CMake files, 0 findings. No rule added: the delta shows no
   new pattern.

Not checked here: agreement with the Python reference (validation's `check-world`), the test files, and any compile.
