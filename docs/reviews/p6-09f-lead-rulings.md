# P6-09f audit fixes: lead rulings

## On the spec (2027-01-01)

- **L-F1. POSIX exclusive creation uses `open(2)`** with `O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC` and mode 0644, not `fopen("wbx")`, so the world file keeps the mode SQLite gave it (spec 3.3, 11).
- **L-F2. D-8 accepted:** an aside copy that cannot be removed after a successful replacement does not fail the command and is not reported. The writer has no warning channel; the CLI follows the same rule so both behave alike.
- **L-F3. Spec r2 is approved for build.** Paul accepted the plan of 2027-01-01 (the stage before P6-08e, the terrain fix taken here while the 3D session is idle, the architecture notes to proposals).

## On the build (2027-01-01)

Sources: the engineers' and the test writer's reports (`p6-09f-impl-notes.md`, `p6-09f-viewer-notes.md`, `p6-09f-tests-notes.md`).

- **L-F4. The gate runs on CI for this stage.** Paul asked on 2027-01-01 whether the testing could run in GitHub's CI instead of locally, his machine being short of memory. CI scope `full` (run 53226963867 on commit 4e661744) covers every preset, the slow suites and both gdext jobs, which is more than the local half of the gate asks for; the world-file pins were checked locally by the engineer (`world-hashes.sh generate` then `expect`, 27 of 27 on `linux-gcc-release`). The local debug and sanitizer runs are not repeated. This is a ruling for this stage; the gate text in `CLAUDE.md` stands until Paul changes it.
- **L-F5. `--map-size 256` does not exist** (512, 1024, 2048), so the engineer's before-and-after check was replaced by the pins, which include three 512 geography worlds and seed 1 at 1024.
- **L-F6. `OutputClaim::create` takes valid UTF-8 as a precondition** and does not check it; the writer checks before calling, and the CLI keeps accepting non-UTF-8 file names on POSIX for `report --out`, as it does today.
- **L-F7. Step 5 of 4.1 puts the old file back only when `<out>` is known to be missing.** If its status cannot be read, the aside copy is kept and named in the error. The spec's "if nothing exists" is read this way.
- **L-F8. `failing_renames` counts every rename call,** the move aside included: `failing_renames = 2` fails steps 1 and 3 and leaves the old output in place. The test writer and the engineer read 4.3 the same way.
- **L-F9. The same-file message prints `<out>` as typed.** Tests pin it exactly for the plain spelling and accept either form for `./` and `sub/..` spellings.
- **L-F10. T14's "missing directory" subcase** checks that the whole files directory, holding foreign `.partial` files under other names, is unchanged; no file can exist in a missing directory.
- **L-F11. `gdext-terrain-check` T264 and `gdext-headless-check` W2 are not defects of this stage.** W2 fails on the lead's machine because Paul's local `override.cfg` sits in the run copy; the same script passes without it. T264 fails intermittently with the reported jump varying between runs, which fits the race between the check's tight `wind_update(h, false)` loop and the mist window built on a worker thread (`terrain_check_wind.cpp` about line 277). T143's field hashes held (`2e5f49469241b5d0 0dec45899d6fae57 8adc8ca5fadcb727`). CI's `gdext-linux` job is the arbiter; the T264 fix (pass `wait = true` in the check) goes to the 3D track.
- **L-F12. For P6-10:** `worldgen-cli-tests-plans` passes in 0.00 s because its version guard names generator 0.55.0, so both default cases of `cli_plans_test.cpp`, including the `render --plan` / `--plans` drawing case, skip themselves. Found by the test writer and the engineer independently.

## On the audit (2027-01-01)

Source: `docs/reviews/p6-09f-audit.md` (pass, advisories A1 to A3).

- **L-F13. A1 is fixed:** `OutputClaim::release` removes the journal before the partial, so a claimant that takes the suffix between the two removals cannot lose its live journal.
- **L-F14. A2 is fixed by a mode argument:** `OutputClaim::create(out_utf8, mode)` takes the POSIX creation mode (ignored on Windows); the writer passes 0644 (L-F1) and the CLI passes 0666, so reports and images keep the mode `std::ofstream` gave them before the stage. The spec's 3.3 is amended by this ruling.
- **L-F15. A3 is accepted as an advisory.** On Windows a name whose deletion is pending may report access denied rather than "exists", so two concurrent writers could, rarely, see `output_write_failed`; T5 and T12 on the Windows presets are where it would show. Validation notes any such failure here before it is called a defect.

## On CI run 53226963867 (2027-01-02)

- **L-F16. `gdext-windows` fails before this stage and is not a defect of it.** The job's build step stops at `gdext/src/terrain/terrain_preview.cpp(1261): fatal error C1061: compiler limit: blocks nested too deeply`: the command-line parser's `else if` chain has grown past MSVC's nesting limit. P6-09f does not touch that file; it was last changed by V3D-16 part 10 (9f120fb8). No `gdext-windows` job had run since before V3D-16 (the job is in scope `full` only, last run before P6-04), so this is a fault of the kind `CLAUDE.md` expects to surface at the phase close and be traced through the phase's stages. It goes to the 3D track (the parser needs splitting into functions or flattening with early `continue`s); it is not in this stage's gate, whose gdext job is `gdext-linux`, which passed. Row Q-P6-09f-1 asks Paul whether the lead has it fixed now on a `v3d/` branch or leaves it to the 3D track.
