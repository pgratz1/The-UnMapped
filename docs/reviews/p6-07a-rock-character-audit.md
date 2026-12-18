# P6-07a Rock character: determinism audit

Branch `p6/07a-rock-layer`, head a8dc1b60, change `15ac8d5b..HEAD` limited to `worldgen/` (without tests), `tools/worldgen-cli/` (without tests), `tools/lint/` and `game/data/`. Generator 0.53.0, schema 29, stage `rock` after `hooks`, streams 166 to 168. Spec `docs/specs/p6-07a-rock-character.md` (sections 2 to 7, 9 to 12), integration notes `docs/reviews/p6-07a-integration-notes.md`.

**Verdict: pass.** No blocking findings. Five advisories.

## What was checked

- **Floor division and modulo** (spec 2, 12). `rock_div` / `rock_mod` (`worldgen/include/worldgen/derive/rock.hpp:114-120`) are correct floor division and a non-negative remainder for a positive divisor. They are used wherever a numerator can be negative: the warp cell and offset (`rock.cpp:252-254`, `337-344`), the blend's round-half-up `(W + 2^23) div 2^24` (`rock.cpp:232`; the worked example of 5.4 gives -45 for -44.5), the lattice square of the warped point (`rock.cpp:264`, `291`), and the steering factors `k × (f − 500) div 1000` (`rock_draw.cpp:41`, `52`). The plain `/` that remain have non-negative operands: `rock_smooth` (t in 0..399), the mid-rank, the per-district means, the density, the report's permille values and the counts.
- **Cell pass on threads, then the speckle pass.** `rock_layer` (`rock.cpp:389-401`) fills `raw` in row blocks through `geo::for_each_row_block`. Every cell is a pure function of the seed and its coordinates: `RockGeometry` is read-only after it is built, and the blocks write disjoint rows. `rock_speckle` then runs once on one thread over the whole field. It reads only `raw` and writes to a copy (`out.values`), so no cell sees a value the pass has already changed. This matches ruling L-R2 (reads R only, one pass, a tie in the majority goes to the smaller id, which `rock.cpp:377` does). Experiment: seed 3 at 512 with `--threads 1` and `--threads 6` gave byte-identical world files and identical `hash --detail`, and `report` (which runs RK0 to RK6 through `RockIndex::load`) passed on the six-thread world.
- **Ties go to the smaller id.** In the nearest site (`rock.cpp:266-281`, `293-303`) j is the outer loop and i the inner, so candidates come in ascending id and only a strictly smaller d² replaces the best. The weighted pick returns the first index. The floor donor (`rock_draw.cpp:238-258`) scans E in ascending id and replaces the best only when strictly better. Missing characters and types are taken in ascending code order.
- **Keyed draws only.** Every draw is `hash_at3` on `stream_key(seed, derive.rock.*)` with lattice or node coordinates and a constant k (0 to 6). There is no `Rng`, no sequential generator and no `<random>`. The three streams are appended at the end of `all_stream_names` (168), so the registration order of the existing streams is unchanged. Mid-ranks are computed from counts (`lower_bound` / `upper_bound` on values sorted with `stable_sort`), not from sort positions. The reroll compares against the final values of the west and north districts, which the ascending-id loop has already written.
- **Overflow at 2048 and beyond.** L = 52 at 2048 (2,704 ids, within u16; `RockGeometry` stops with a fatal error above 65,535). The largest intermediates are all int64 and far inside its range:
  - the blend's W: at most 120 × 4096² ≈ 2.0 × 10⁹;
  - the smoothstep numerator: at most about 7.9 × 10¹¹;
  - d²: under 2 × 10⁶;
  - a weight: at most 1000 × 10000;
  - a district's height sum: at most about 1.3 × 10⁶ mm × a few thousand cells;
  - a district's ore sum: at most 255,000 × its cells.
- **Implicit narrowing (MSVC C4244).** Every narrowing is an explicit `static_cast`:
  - the u16 layer value (`rock.cpp:396`);
  - the map height for `for_each_row_block` (`rock.cpp:392`);
  - the width and height of the layer grid;
  - the `RockDistrict` fields of `RockIndex::load` (`rock_index.cpp:96-99`).

  The brace initialisations (`std::int32_t{int16}`, `std::int64_t{uint32}`, `std::size_t{uint16}`) all widen. There is no copy of an iterator range from int64 into a narrower vector.
- **Reader check RK5** (`rock_checks.cpp:115`) recomputes the layer with `rock_layer(seed, n, 1)` on one thread. RK6 recomputes the rows and the floor under the meta tuning, after `RockIndex::load` has validated every meta key's range and run `rock_shares`.
- **Row and layer write order.** `run_rock` writes `rock_district` rows ascending id 1..L². `write_rock_district` enforces the next id (`require_next_id`). The layer goes through the codec like every other layer. Meta keys go through `set_meta_integer`. Nothing reads time, locale, the environment or the file system order, and no output depends on a pointer.
- **No unordered container, no floating point.** None in the changed library, report or drawing code. The composite's tint and border darkening are integer arithmetic (`rock_index.cpp:161-163`, `237`).
- **Data.** `game/data/derive/rock.toml` is loaded as `derive.rock` with 59 required integer fields. Its range check and `rock_shares` keep every divisor positive and every `clamp` range ordered (`steer_min` ≤ 1000 ≤ `steer_max`).
- **Build flags.** No CMake flag was changed. The lint's CMake scan finds no floating-point flag.
- **Lint.** `--self-test` passes (27 snippets) and the scan reports 0 findings over 289 C++ files. The rule `history-sequential-rng` already covered `worldgen/src/derive/rock*.cpp` and `worldgen/include/worldgen/derive/rock.hpp`. This audit extended `DERIVE_DIRS` to the stage headers of spellbooks, hooks and rock (A2).

## Blocking findings

None.

## Advisories

- **A1. The two field functions disagree outside the map** (`rock.cpp:250-257` and `286-305` against `336-346`).
  - What happens: for a point with X or Y outside 0..16N − 1, `RockGeometry::warp` returns 0 (no node there), while `rock_warp` and `rock_field_district` compute the real warp from hashed nodes. So `rock_field_district` and `RockGeometry::field` can name different districts for the same out-of-map point. Inside the map they agree: a + 1 ≤ (16N − 1) div 400 + 1 < `nodes_`.
  - Why it matters: the stage asks only at cell centres, so no world byte depends on it. A consumer that samples sub-cell borders at the edge (the 3D track) could see a seam between the two functions.
  - Suggestion: either clamp X and Y to the map in both functions, or document the domain in `rock.hpp`.
- **A2. Stage headers outside the lint's scope** (`tools/lint/determinism_lint.py`, `DERIVE_DIRS`). The stage headers of spellbooks, hooks and rock were not covered by `history-sequential-rng`. They hold no draw today. This audit added them, and updated `tools/lint/README.md` to match. Closed.
- **A3. Truncating division where the spec says floor** (`rock_draw.cpp:148`, `150`; `rock.cpp:204`).
  - What happens: `rock_density` and `rock_smooth` use C++ `/`. They are exact only while their numerators are non-negative, which the data ranges and `rock_shares` guarantee for the stage and for `RockIndex::load`.
  - Where it could go wrong: a caller of the public `rock_districts` / `rock_tables_problem` with an unchecked tuning (a test seam, a hand-made meta) and a reversed density range would truncate where the Python reference floors.
  - Suggestion: use `rock_div` there too, so the whole file has one division rule.
- **A4. A span that dangles after a move** (`rock.cpp:433` and `441`). `in.layer` is a span into `layer.values`, which is moved into the layer grid after `rock_districts` returns. It is not used after the move, so this is safe as built. A later edit that reads `in` after the write would read freed memory. Suggestion: scope `in` in a block, or move the values after the last use explicitly.
- **A5. Hash coverage.** The cross-platform proof of this stage so far is GCC against Clang release (integration notes) plus this audit's thread experiment. MSVC is covered only by CI scope `stage` (`windows-msvc-release` in `compare-hashes`), which must be green on the merge commit as the gate requires. No hash case runs at 2048, where the lattice is largest (52). The arithmetic has ample margin there, so this is a note for the phase-end run, not a gap in the code.
