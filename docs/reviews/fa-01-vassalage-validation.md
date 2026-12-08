# FA-01 Vassalage: validation (generator 0.34.0, schema 16, history report v15)

Branch `fa/01-vassalage`, HEAD ba5fff3 at the start. Validator: the validation specialist (Sonnet). No source, test, golden or tuning file changed; this is the only file written. Method and scripts are described at the end. All sweeps ran with the `linux-gcc-release` binary on the worktree's `game/data`; generated worlds and reports were deleted after each world was read.

**Verdict: pass.** Every preset builds and passes `ctest`, the 16 world hashes agree across five Linux presets, every hard bound holds in all 450 worlds swept, the wider replay found no difference between C++ and the replay, and every target of spec 17 is met as restated by L-V7 to L-V10, except the items already named as accepted misses (F1 to F3). Three defects of test infrastructure are filed (F4 to F6); none is a defect of stage logic.

## 1. Presets (task 1)

| Preset | Build | `ctest -j 6` | Wall time | Longest entries (s) |
| --- | --- | --- | --- | --- |
| `linux-gcc-release` | pass (known) | 86/86 (known), slow suite 25/25 | not re-run | not re-run |
| `linux-clang-debug` | pass (known) | 86/86 (known) | not re-run | not re-run |
| `linux-gcc-debug` | pass | **86/86** | 3,761 s | `-vassalage` 1,150; `-vassalage-property-b` 851; `-artifacts-p511a-property-c` 727; `-artifacts-property-b` 655 |
| `linux-clang-release` | pass | **86/86** | 1,386 s | `-vassalage` 420; `-alliances-property` 304; `-vassalage-property-b` 283; `-relations-golden` 283 |
| `linux-clang-asan` | pass | **86/86** | 1,960 s | `-vassalage` 540; `-artifacts-property-b` 398; `-artifacts-p511a-property-c` 365; `-depths-property-b` 359 |

The wall times are not clean: the machine's load average was 9 to 16 throughout (the sweeps, the replay, the world-hash run and the auditor ran at the same time), against a normal figure of about 55 s for a release preset. Read the longest entries as an upper bound. Nothing came near the 3,600 s CTest timeout; the longest, `-vassalage` at 1,150 s on `linux-gcc-debug` under that load, is the new entry of this stage and the longest of any entry on that preset. It is the entry to split first if a later stage adds tests to it (spec 20.1 puts five files in the `vassalage` shard).

Cross-compiler hashes: `tools/ci/world-hashes.sh local linux-gcc-release linux-clang-debug linux-clang-release linux-gcc-debug linux-clang-asan` (21 min wall): **all 16 cases identical across 5 presets**, six files compared per case (detail, world report, both history reports, territory hashes). `expect linux-gcc-release`: all 16 `ok` against `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`. Windows not available here; the MSVC comparison is CI's. Four of the 16 hashes, for reference: `hist-dense-1024 d1265c33...`, `hist-races-elf-orc-1024 4bf09ecf...`, `hist-span-2000-512 de03f193...`, `p5-monsters-high-1024 7e44837a...`. No golden was recorded or changed by validation.

## 2. Default sweep (task 2): 1024, seeds 0 to 99 (A) and 100 to 199 (B)

Source: the `[stats]` block and the chronicle of `report --history --level full`, one world each (generation 30 s wall median under the load above; CPU time is in 7). "Mark" is against the bound as restated (L-V7 to L-V10; the others as in spec 17.1). 0.33.0 is the p511b-val binary run on the same seeds with the main checkout's data.

| Target | Bound | 0.33.0 A | A | B | Pooled | Mark |
| --- | --- | --- | --- | --- | --- | --- |
| G-W wars median | 22 to 28 each | 25.5 | 25.0 | 24.5 | 25.0 | met |
| T16 per thousand (reported, never tuned) | at most 2 pooled | 2.28 | 1.53 | 1.09 | 1.32 | met |
| G-S standing settlements, median | at least 81 | 85 | 83 | 83 | 83 | met |
| G-C worlds with a `civ_conquered` | 45 to 75% pooled | 65 | 63 | 62 | 62.5% | met |
| G-X `region_ceded`, median | 60 to 110% of 0.33.0 | 8 | 8 | 7.5 | 8 | met (100%, 94%) |
| G-T `tribute`, median | 50 to 110% of 0.33.0 | 5 | 4 | 4 | 4 | met (80%) |
| G-B betrayals of ended alliances | at most 20% pooled (L-V8) | 17.9% | 19.1% | 19.0% | 19.0% | met (18% was missed) |
| G-L `bloc_share_max_permille`, max | at most 620 (L-V9) | 584 | 600 | 605 | 605 | met |
| `bloc_over_800_years`, max (hard) | 0 | 0 | 0 | 0 | 0 | **met in all 200** |
| G-A alliances formed, median | 10 to 18 | 14 | 14 | 14.5 | 14 | met |
| CI1 corruptions followed by a later event | at least 60% pooled | 76.9% | 78.6% | 72.8% | 75.4% | met (definition in 6a) |
| AR8 most figures in a world | at most 320 | 269 | 274 | 241 | 274 | met |
| T18 summary lines, median (max) | at most 800 | 681 (817) | 684.5 (849) | 692 (784) | 691 | met (a maximum of 849 is above 800, as at 0.33.0's 817) |
| M4 a living monster at the end | at least 85 of 100 | 96 | 97 | 97 | 194 of 200 | met |
| K40 worlds with kind 40 | at least 4 of 200 (2%) | 2 | 14 | 14 | 28 | met |
| VS1 worlds with a submission | 40 to 85% each | n/a | 70 | 68 | 69% | met |
| VS2 wars ended in submission, mean per mille | 50 to 200 pooled | n/a | 54.9 | 69.1 | 61.9 | met (A is close to the floor) |
| VS3 submissions under threat | 15 to 50% pooled | n/a | 27.0% | 14.3% | 20.6% (252 submissions) | met pooled; B alone is below 15 |
| VS4 worlds with a bond at E; median bonds | 25 to 70% | n/a | 52% (1) | 52% (1) | 52% | met |
| VS5 vassal calls joined of those made | at least 45% pooled (L-V7) | n/a | 52.9% | 46.9% | 49.8% (315 calls) | met |
| VS6 worlds with a rebellion | 20 to 60% | n/a | 40 | 39 | 39.5% | met |
| VS6 won or truce of ended rebellions | 30 to 60% | n/a | 55.7% | 41.5% | 48.4% | met |
| VS7 median length of ended bonds (n) | at least 100 | n/a | 551 (57) | 781 (55) | 624.5 (112) | met (see F7 on n) |
| VS8 one level, one overlord, no row past a side's end (hard) | every world | n/a | 100 | 100 | 200 | **met in all 200** (check-world invariants 1 and 2 never failed) |
| BL blight strengths 1/2/3, share of blights | each at least 15% pooled | n/a | 48.6/34.3/17.1 | 34.3/31.4/34.3 | 41.4/32.9/25.7 (70 blights) | met (the calibration's 0 for strength 3 is fixed) |

Rare happenings (spec 17.2; worlds of 100 in A, B; band is a share of worlds):

| Item | Band | A | B | Mark |
| --- | --- | --- | --- | --- |
| `rebellion_won` (a 126 with `how` 0 or 1, the spec's definition) | 5 to 40% | 27 | 24 | met |
| (the same with `how` 0 only, the calibration's reading) | | 13 | 10 | |
| `rebellion_lost` | 5 to 40% | 20 | 25 | met |
| `vassal_absorbed` | 2 to 15% | 8 | 8 | met |
| `freed_by_fall` | 5 to 40% | 0 | 2 | **below band, accepted as rare by L-V10** |
| `vassal_released` | 3 to 30% | 4 | 5 | met |
| `abandoned_rebellion` (a 125 with motive 6) | 2 to 20% | 4 | 6 | met |
| `defiant_town` (a 40 citing a 124) | 2 to 20% | 9 | 12 | met |
| `settlements_ceded` (kind 40) | at least 2% | 14 | 14 | met |

0.33.0 on seeds 0 to 99 reproduces the P5-11b record and the calibration's 0.33.0 column (wars 25.5, T16 2.28, standing 85, G-B 17.9%, bloc 584, summary 681 (817), M4 96, K40 2 worlds), so the measuring path agrees with the earlier reviews.

Statistical oddities (no test fails on them): `freed_by_fall` is 2 in 200 worlds, so the path (an overlord falls while a bond is open) is nearly dead in default worlds; a bond that outlives its overlord's conquest needs bonds of 600 to 900 years, which the median length (624.5) shows.  Worlds with a bond at E have a median of 1 bond. K40 rose from 2 worlds at 0.33.0 to 14 in each sample; 28 worlds of 200 hold a kind 40, 21 of them a defiant town.

## 3. Settings variants (task 3), 20 worlds each (2048: 10)

Seeds 0 to 19 (0 to 9 at 2048). Same measures as 2; bounds are only meaningful at the default, so this table reports the hard bounds and the headline numbers.

| Variant | Worlds ok | `bloc_over_800_years` max | bloc max | wars median | standing median | G-B | Summary median (max) | M4 worlds | VS1 worlds | rebellion worlds | K40 worlds | CPU/wall (generate, median s, under load) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `--event-intensity turbulent` | 20 | 0 | 547 | 38.5 | 80.5 | 19.2% | 737.5 (1079) | 20 | 18 | 17 | 6 | 43.7 |
| `--monster-pressure high` | 20 | 0 | 517 | 21.5 | 77 | 18.7% | 651.5 (773) | 20 | 14 | 7 | 2 | 25.5 |
| `--divine-activity meddling` | 20 | 0 | 529 | 22.0 | 84.5 | 15.7% | 662.5 (786) | 20 | 10 | 5 | 2 | 25.4 |
| `--civs-per-race 4` | 20 | 0 | 575 | 92.0 | 131 | 8.5% | 959 (1151) | 19 | 20 | 15 | 13 | 27.6 |
| map 512 | 20 | 0 | 635 | 13.0 | 35 | 31.0% | 566.5 (643) | 16 | 10 | 4 | 1 | 7.2 |
| map 2048 (10 worlds) | 10 | 0 | 266 | 97.0 | 300.5 | 16.9% | 1046 (1306) | 10 | 10 | 10 | 5 | 82.7 |

No generation error in any variant and `bloc_over_800_years` is 0 in every world (hard bound). VS8 (check-world rows 1 and 2) held in every world. Oddities: at 512 the bloc maximum is 635 and G-B 31% (a handful of alliances per world, so the shares are lumpy; not a default-size bound); `--civs-per-race 4` gives a 959 line summary median, as at earlier stages (P5-03a recorded 867 for `civs4`); T16 is 0.0 under `high` and `meddling` (no repeated battle among their battles) and 14 per thousand at 512 (few battles); the 512 maps have a living monster in 16 of 20 worlds (the default bound of 85% is for 1024).

## 4. Wider replay (task 4, lead ruling L-V6)

`fa_01_vassalage_reference.py check-world DB --replay` on seeds 0 to 99 at 512 and seeds 0 to 9 at 1024 (110 worlds, 3 jobs, 25 s and 170 s each): **the C++ file equals the replay in every table of every world; invariants 4, 6, 7 and 11 on the replay's decisions hold in all 110.** The one non-zero exit, 512 seed 53, is the row check 7 (F4), not a replay difference: `FAIL r512-53.db 7: kind 40 e1018 cites refusal e1016, count 3` and the same for e1108 (count 5). Seed 12 at 1024 and seed 178 at 1024 were also replayed (the two worlds named in F4 and F5): no replay difference.

## 5. The three questions (task 5)

**(a) "Corruptions cited by a later event".** The record's 71.5% is `corruptions_aftermath` over `events_artifact_corrupted + events_bearer_corrupted` (`p5-11b-dark-deed-validation.md` line 47, "CI1 corruptions followed by a later event"; 110 of 143 and 126 of 187, pooled 236 of 330). The calibration used the stat `corruptions_cited` over the same denominator. They are different stats: `corruptions_aftermath` is the P5-11b stat the validation names "followed by a later event"; `corruptions_cited` is a narrower stat (P5-11a's reading, a sack, spoils decision or betrayal citing the corruption; I did not read the C++ definitions, only the stat names and values). Measured at 0.34.0 the record's way: A 78.6%, B 72.8%, pooled 75.4% (at 0.33.0 on A: 76.9%, the record's own figure). Measured the calibrator's way: A 32.1%, B 26.6%, pooled 29.1% (0.33.0 on A: 32.2%, which is the calibration's own "0.33.0 32.2%"). So **the calibrator's reading was the wrong one** (the stat `corruptions_cited` was never the P5-11b target), the calibration's CI1 row (32.1% against 60%) reads as a miss that is not one, and FA-01 leaves CI1 where it was (75.4% against 71.5%). The calibration's own "for the lead" item 2 should be closed with this.

**(b) Seed 165.** It is a low-conflict world and not a collapse: six races with eight realms (none ended), 1,336 of 6,000 years simulated (one realm held the land alone from 150 to 2085), nine wars with only two battles, three truces, one war still open, no `peace` and no `war_won`. "No war ended" in the calibration is the empty denominator of `wars_ended_in_submission_permille` (it counts `peace` and `war_won` endings; three wars ended in truce), so the `-` is a reading of the stat and not a world fault. No vassalage event occurs. 0.33.0 (the p511b-val binary on the main checkout's data) gives the same numbers on this seed (9 wars, 2 battles, 3 truces, 0 peace, 0 war_won, 8 realms, 1,336 simulated years, share_max 160), so FA-01 changed nothing here.

**(c) `units` self-checks of three references at HEAD.** All three fail for stale reasons, none for a reference fault in FA-01:

| Reference | Result | Which checks | Cause |
| --- | --- | --- | --- |
| `p5_04_alliances_reference.py units` | 154 checks, 3 failures | `g sample of 6.11` (got 430, want 530), `g at max` (850, 950), `g base alone` (350, 450) | stale: the checks hold the spec's `spoils_grant_permille` 450 of P5-04, shipped data has 350 since P5-04a (`game/data/history/alliances.toml` is unchanged by FA-01 against `main`) |
| `p5_08_pantheon_reference.py units` | aborts before any check: `DataError: unknown key 'history.figures.blight_strong_dead'` | all | stale: `check_data` reads the shipped data with the 0.33.0 field set of `p3_data_reference`; the key is FA-01's (13.3). `p3_data_reference.FIGURES_FIELDS_034` has it |
| `p5_11_artifacts_reference.py units` | aborts: `DataError: unknown key 'history.artifacts.cast_out_permille'` | all | stale: the same reader with the 0.31.0 field set; the key is P5-11a's, so this failure is older than FA-01 (and the pantheon one is FA-01's blight keys on top of the same pattern) |

## 6. Findings

**F1 (accepted, already ruled) freed_by_fall is rare.** 0 and 2 worlds of 100 against a band of 5 to 40%. L-V10 accepts it; for FA-05's census.

**F2 (accepted, already ruled) bloc maximum above the original bound.** 605 against 570; L-V9 restates to 620; it was 584 at 0.33.0 on the same seeds. `bloc_over_800_years` is 0 in all 200 default worlds and in all 110 variant worlds.

**F3 (close to a bound) VS2 and VS3.** VS2 on A is 54.9 per mille (floor 50); VS3 on B is 14.3% (bound 15% on the pool, which holds at 20.6%); VS5 on B is 46.9% (floor 45%). Small samples; no action, but a data change in a later stage that touches submissions should re-measure these first.

**F4 (test infrastructure) check-world invariant 7 reports false failures.** Seed, parameters: any default world with a defiant town and two or more counted refusals, for example `--seed 12 --map-size 1024` (also seeds 57, 73, 87, 105, 111, 126, 155, 166, 182, 196 of A and B, 5 of 20 turbulent, 4 of 20 `--civs-per-race 4`, 4 of 10 at 2048; 24 worlds of 450 in all, 75 FAIL lines). Command: `worldgen-cli generate --seed 12 --data game/data --out S12.db && python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py check-world S12.db`. Expected (spec 4.4, 18.7): a kind 40 cites a counted refusal exactly when defiance reaches `defiance_max` (2). Actual: `FAIL ... 7: kind 40 e1710 cites refusal e1708, count 1: got False, want True`. In seed 12 the vassal c9 has five counted refusals (e1155, e1375, e1584, e1708, e2143); the two kind 40 (e1377, e1710) cite the second and the fourth, which is what a counter that resets after a cession gives; the check reports count 1 for e1708 and (in other worlds) odd counts 1, 3, 5, 7, so its own counter is off (`fa_01_vassalage_reference.py` lines 1032 to 1042: `n` counts refusals per bond row and tests `n % defiance_max`). The independent replay of the same reference agrees with C++ on all tables of seed 12 (1024) and of 512 seed 53, so the row check is the faulty part. The generator is not implicated. Not traced further. Engineer: the test writer's reference; it will fail any new default-world sweep that runs `check-world`.

**F5 (test infrastructure) check-world invariant 8 reports a false failure on a late weakness release.** `--seed 178 --map-size 1024`: `FAIL ... 8: e877 lost but e900 frees the rebel`. Rebellion e877 was lost in 4606 (`war_won` e887, the overlord won); the bond continued and e900 (4681, 75 years later) is `vassal_freed` `how` 4 (weakness, spec 6.2), whose causes are the bond event e263 and `last_war_end(O)` = e887, as 6.2 requires. The check (`fa_01_vassalage_reference.py` lines 1055 to 1067) takes any 126 citing the war's ending as freeing the rebel by that war. Replay and C++ agree on this world. Fix: restrict the `freed` list to `how` 0 and 1.

**F6 (test infrastructure) the `units` self-checks of three older references are stale** (5c). `p5_08` and `p5_11` fail on the data reader's field sets, `p5_04` on a spec value. Carried item; the test writer already noted it.

**F7 (note) VS7's n.** The bond lengths here are all ended rows of the `[vassalage]` block (a side's end included): 112 ended bonds in 200 worlds; the calibration reports n of 10 and 9, which must be a narrower set (it is not stated). The median and the bound (at least 100) hold either way (calibration 645 and 877; here 551 and 781).

**F8 (note) generation time.** `generate --seed 0` at 1024 with `linux-gcc-release`, three alternating pairs, load average about 9: CPU 25.57/25.53/25.71 s for 0.33.0 and 25.67/25.75/25.76 s for 0.34.0 (user time, mean +0.1 s), wall 16.2 to 17.5 s against 16.1 to 17.7 s. The bound of +3 s is met.

## 7. Timings

`generate` at 1024, user CPU, seed 0: 25.6 s (0.33.0) and 25.7 s (0.34.0). Wall in the sweeps (three jobs, loaded machine): median 30.5 s, maximum 34.7 s over 200 default worlds; 512: 7.2 s median; 2048: 82.7 s median, 94.6 s maximum. `ctest`: see 1.

## 8. Method and artifacts

All scripts live in the validation scratch directory (`/tmp/claude-1000/sc/`, not kept): `sweep.py` (generate, `report --history --level full` and `--level summary`, `check-world`; stats and chronicle read, then the world deleted), `summ.py` (the tables), `rep1.sh` (the replay), `refail.py` (the failing worlds again, to list every FAIL line). Result lines are in `~/.cache/the-unmapped/out/fa01val/*.jsonl`. Hard bounds: `bloc_over_800_years` read from the stats of every world; VS8 from check-world rows 1 and 2, which never failed. T16 is counted from the chronicle (a battle whose causes, winner dead and loser dead repeat an earlier battle); G-B is betrayals over (alliances formed minus standing at E); CI1 as in 5a; the rare happenings from the stats (`rebellions_lost`, `vassals_absorbed`, `vassals_freed_fall`, `vassals_released`, `settlements_ceded_defiance`, `events_settlements_ceded`) and, for `abandoned_rebellion` and `rebellion_won`, the chronicle values `motive` and `how`.

## 9. Not covered

Windows and the MSVC presets, the viewer, `linux-gcc-release`'s and `linux-clang-debug`'s own ctest re-runs (taken from the lead's note), the slow suite on the three new presets, and the 0.33.0 G-X and G-T baselines on seeds 100 to 199.
