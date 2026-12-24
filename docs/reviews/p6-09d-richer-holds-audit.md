# P6-09d Richer holds: determinism audit

Date 2026-12-23. Auditor: determinism-auditor. Change audited: `git diff 021331f0..f7573663 -- worldgen/src worldgen/include tools/worldgen-cli game/data` (engine commits 9cf153d5 and d2cc6705, and the integration fix of f7573663). Spec `docs/specs/p6-09d-richer-holds.md` r1; generator 0.60.0, schema 35 unchanged, world report v19. Tests and the later merge of `main` are out of scope.

**Verdict: pass.** No blocking finding. Five advisories.

This audit read the code only. Nothing was built, no test was run and no world was generated (another agent was building in the worktree). MSVC has not compiled this change; the claims about it below come from reading, and CI scope `stage` must confirm them.

## What was checked

Files read in full: `worldgen/src/derive/structures_hold_rich.cpp` (new, 613 lines). Read as diffs with their surroundings: `structure_checks.cpp`, `structures.cpp` (field tables, order message, pre-pass floor, trials, driver), `structures_hold.cpp`, `structures_wear.cpp`, `structures_ground.cpp`, `structures_internal.hpp`, `structures_grow.cpp` (`fits`, `loops`, `join`, `slide_range`, `add_room`), `structures_dug.cpp`, `include/worldgen/derive/structures.hpp`, `data/kinds_structures.cpp`, `inspect/structures_report.cpp`, `inspect/report.cpp`, `game/data/derive/structures.toml`. `tools/worldgen-cli` changes in this range are tests only.

Lint: `python3 -B tools/lint/determinism_lint.py`: 355 C++ files, 18 CMake files, 0 findings. No lint rule was added (see A1 for why the one new pattern is not a textual one).

| Topic | Result |
| --- | --- |
| Floating point, `<cmath>`, `<random>`, time, environment | None in the change. No `std::getenv` in `worldgen/src` or the CLI sources. |
| Integer ranges | Cover tests in doubled coordinates: points are bounded by the plan checks, cross products about 5.4e8, squared 2.9e17, inside int64. `structure_hold_hub_steps`, `structure_hold_rooms`, `structure_hold_galleries`, `hold_gate_half`: small non-negative operands. Reader side with a hand-edited width: A2. |
| `/` and `%` on negatives | Every C++ `/` and `%` in the change has non-negative operands (`first / 2`, `first / 4`, `(wf * wr) / HOLD_LOT_STEPS`, `(n_r + 2) / 3`, `(a * permille) / 2000`, `p / people` with `p` clamped at 0, `(j + turn) % 4`). The slides and the gallery margin, which can be negative, go through `plan_div`. |
| `std::clamp` | Not used. `n_r` is `min(max, min + x)`; `hold_rooms_min > hold_rooms_max` is refused by `structures_order_problem` (structures.cpp:460), which ST0 also runs. |
| Narrowing | Every 64-bit to `int` conversion in the new code is an explicit `static_cast`; `Part::seq`, `kind`, `use` and `Room::lots`, `part`, `level` are `int`, so `room(seq).lots = row->use`, `link.part = q.seq` and the brace lists passed to `add_link` do not narrow. No `size_t` to `int` without a cast. |
| Draws | Keyed only (`ds`, `dg`, `dw`, `dr` through the existing helpers); no new stream. New keys on quarter levels of a hold: K_S (4096 lambda + 4092, 0) the turn; K_S (b_i, 0..1) sizes and gallery lengths; K_G (b_i, 8t + 1, 2, 4); K_W loops (`4096 lambda + a.idx, b.idx`) and wear (`seq`); K_O outlines by b_i. Room indices of added rooms are 0 to n_g + n_r (at most 20) and a dropped room keeps its index, so no two draws share a key and no draw depends on how many earlier attempts ran. The turn key 4092 and the count key 4095 are on K_S and do not meet a room index (but see A3). |
| Orders and ties | Groups: halls by (class, part seq) through three passes over a seq-ordered vector, then galleries by seq. Levels k ascending. Great hall: strictly larger area, then the named hall, then the smaller seq (the scan starts at room 1 and replaces only on `>` or on the named tie): total. Floor hold: `stable_sort` of holds by settlement id, then a scan that replaces only on (stands first, strictly larger population): total, ties to the smaller id. Hub candidates (ring, j, i); gallery lengths three values in order; attempts t ascending; ST6 pairs (i, j) ascending. |
| Containers and pointers | `std::vector` only. `Group::head`, `rows` and the `order` list hold pointers into vectors that are complete before the pointers are taken; pointers are dereferenced, never compared or sorted. No unordered container. |
| Threads | `derive_structures` builds structures in one sequential loop. Counters are members of `World`; the great-dungeon trials save and restore them (structures.cpp:1431, 1470), so `hold_sunk`, `hold_unroomed`, `hold_bare` and `rooms_dropped` are not counted twice by a trial build of a parent hold; `hold_floored` and `floor_hold` are set once in the pre-pass. |
| Wear (H6) | `fixed` still bars collapse for room 1 and plan rooms; damage is a keyed draw on the room seq. With `hold_wear` 0 `undamaged` equals `fixed`, the 0.59.0 rule. The collapse pass relies on a tree parent having the smaller seq: holds keep that (room 1; halls; a gallery before its rows; hubs downward, each hanging from the hub above or room 1; the delving entry from the deepest hub). |
| The 0.59.0 path | With `hold_rich` 0 `make_hold` is the 0.59.0 code; `hold_gate_half`, `hold_box` and `part_centroid` are the former local code moved without change. The data kind gives an absent line its `absent` value (0, 0, 1000, 4, 10, 600, 16, 0), which is the 0.59.0 rule. |
| Reader checks | ST0 and ST14 follow the field and counter tables (50 fields, 15 counters, 65 keys). ST5, ST6, ST7 and ST10 read stored rows, the plan parts and the meta tuning only. ST6 uses the same `part_cover` and `structure_cover_rect` as the generator; its group exemption is taken from kind-7 links whose `b` room carries the link's part, after ST5 has proved `seq == index + 1`, so the `group` index is in range. ST14 recomputes through `derive_structures` and compares all 15 counters. |
| L-35 | `structures_tuning_from` sets all 50 fields from the record and the reader sets all 50 from meta, so no world byte depends on the member initialisers of `StructuresTuning`. See A5. |
| Report v19 | Counts over rows in id order, a lower median over a copied vector, `structures.hold_rich` compared as the canonical text `1`. No platform dependence. |
| Build flags, SQLite | Untouched. |

### The L-30 fix

Complete in `make_hold_rich`: `fits_here` (structures_hold_rich.cpp:447 to 465) is the only fit test used for the hub, the added galleries and the added quarter rooms; it tests the local rectangle against unboxed rooms only and the stored rectangle against the level's plan covers. `loops` skips boxed rooms before any draw (structures_grow.cpp:697). `delve` lays its levels below Q, where no boxed room lies. The general `Maker::fits` is no longer called on a hall or quarter level of a hold.

One sibling remains, unreachable with the shipped data: A1.

## Blocking findings

None.

## Advisories

**A1. A sibling of L-30 in the burrow joins (`worldgen/src/derive/structures_dug.cpp:84` to 98).** The lambda `clear` tests a join band against `room(s).r` of every room of the digger's level. A boxed plan room has `Rect{}` at the origin, so a band that straddles the origin reads as blocked, and a band is never tested against a plan room's true cover. At 0.59.0 a hall or quarter level held only boxed rooms and the pair loop at line 108 found no candidate; with P6-09d a quarter level can hold a sunk plan room beside added rooms, and the great hall (where an inhabitant is placed) can be a sunk hall. It cannot happen with the shipped data: `game/data/structure_kits/hold.toml:33` has `burrows = 0`, so `Pre::dug` is false for every hold. The output would be deterministic either way (ST14 recomputes with the same code), so this is advisory. Fix: in `clear` skip boxed rooms and test the band's stored rectangle against the level's plan covers, or let the data check refuse `burrows = 1` for family 5. `Maker::fits` (structures_grow.cpp:233) has the same hazard for any future caller on a hold level; a comment there, or an assert that the level holds no boxed room, would stop the next one. This is a semantic pattern (a field read on rooms of one kind), not a textual one, so no lint rule was added.

**A2. The reader's cover test trusts a gallery's width (`worldgen/src/derive/structures_hold_rich.cpp:102` to 125, reached from `structure_checks.cpp:283`; `plan_checks.cpp:236` bounds a tunnel's width only from below).** `structure_cover_gallery` computes `wd * wd` and `w2 * d2` and allocates a box of side about `wd`. Spec 14 assumes wd at most 64. A hand-edited world with a huge `plan_part.width` gives signed overflow (undefined behaviour) or a failed allocation in ST6 instead of a clean refusal. No generated world is affected. Fix: refuse a width above a stated bound in ST5 (or in the plan check) before any cover is built.

**A3. Plan rooms take the room index `4000 + next_i` (`structures_hold_rich.cpp:321`, as `structures_hold.cpp` did).** A level with 93 plan rooms would reach index 4092, the key of the side turn, and one with 96 would pass 4096 into the next level's key space. Safe as built, because no draw uses a plan room's index (`rough` is switched off while it is added, `loops` skips boxed rooms, wear draws on the seq). A later rule that draws on `key(l, idx)` for every room of a level would collide silently. Fix: a comment at the lambda, or an index outside the key space.

**A4. ST7 does not look at the `part` of a descent link.** Spec 13 says a descent link from room 1 may carry `part` > 0 (a sunk hall's tunnel); the check accepts any `part` on any link that is not kind 7, as at 0.59.0. Only ST14 ties it to the rules, and `load` does not run ST14. Fix: for a rich hold, require `part` 0 or a hall tunnel of the plan whose `ref` is the part of room `b`, with `a` room 1.

**A5. `StructuresTuning{}` holds the shipped values while an absent line means the 0.59.0 rule (L-35; `worldgen/include/worldgen/derive/structures.hpp`, the `WORLDGEN_Y` member initialiser).** No byte depends on it today (see the table). A future caller that default-constructs the tuning for a data root without the eight lines would get `hold_rich` 1 where the loader gives 0. The lead's to rule; whichever is kept, the struct comment should name both sets of values.

## Not covered

- No compiler was run. GCC and Clang release builds are reported clean by the integration notes; the debug, sanitizer and MSVC builds are not. I found none of the constructs that have failed on MSVC before in this project (implicit narrowing, `std::getenv`, `std::clamp` with hi below lo).
- `world-hashes.sh` has not been run on this stage; the integration notes report identical `hash --detail` for GCC and Clang release on seven seeds at 1024.
- The Python reference and the tests were not audited.
