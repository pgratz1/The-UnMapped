# FA-03 tests: notes of the test writer

Spec: `docs/specs/fa-03-guilds.md` r1 (approved 2026-12-04). The tests were written from the spec alone, before the
implementation, on branch `fa/03-tests` (generator 0.36.0 in the tree). Everything that needs 0.37.0 waits behind the
switch `UNMAPPED_FA03_API` in `worldgen/tests/history/fa_03_api.hpp`; the formula vectors run now.

## Files

| File | What it covers |
| --- | --- |
| `worldgen/tests/reference/fa_03_guilds_reference.py` | The independent reference: sides and K' (1), windows and the founding decision (4.1), the founder predicates, their order and places (2, 4.2), the weighted realm (4.3), the names (4.6), closings (5.1), growth (5.3), the link list and codes (5.4), the house move's `how` (6), motives and the drive chance (7), tellings (11.1); the data checks of 10.2 and the tuning of 10.4; G1 to G12 on rows with their messages; the invariants of 15 that rows show; the draw-level replay (F-T1); stats (13.1 item 7), the `[guilds]` block, the realm `guilds:` line, the house's `[sites]` head and the timeline reads (13.2). Commands `self-test` (118 hand-checked values, a hand-made world for G1 to G12), `fixtures`, `check-world DB --tuning NAME [--replay]`, `golden`, `vectors NAME`. |
| `worldgen/tests/reference/fa_03_h27_fixture.py` | Writes H27 (`h27-v18.toml`, `.expected.txt`) from H26: schema 18 columns, the catalogue rows 132 to 135, and a guild era from 9850 to 9999 (six guilds, fits 1, 3 and 8, spreads by alliance, a grouped growth line, a driving-out of the thieves under a just ruler, the house moved by it, the end sweep). |
| `worldgen/tests/golden/fa-03-guilds.txt` | 26 formula vectors (count and SHA-256), the streams and kinds lines, the fixture files' hashes, the six definitions; the 14 world cases of 18.3 are `PENDING` (F-T1). |
| `worldgen/tests/data/guilds/{guilds-small,guilds-forced,zero}.toml` | The fixture tunings of 10.4 (`guild_open_permille` and `guild_late_permille` are the windows of every definition, F-T21). |
| `worldgen/tests/history/fa_03_api.hpp`, `fa_03_api_impl.hpp` | The adapter: constants, the six definitions, the tuning fields, fixture contents (`guild_content` edits `history.guilds` and the `guild` definitions), generated worlds (`generated`, `generated_civs4`, `generated_races`, `resumed`; `UNMAPPED_FA03_KEEP_WORLDS` keeps them for the reference), and the integration seams `timeline_guilds_at`, `timeline_guild_kind_of`, `timeline_chapters_at`, `timeline_chapter_places_at`, `timeline_guild_house_at`, `side_word`, `guild_block`, `world_without_guilds`, `seam_problems`. |
| `worldgen/tests/history/fa_03_checks.hpp` | The C++ port of the reference: `fa03_f` (the vectors) and `fa03_check` (rows, G1 to G12, `violations`, `draw_problems`, `stats`, the timeline reads). |
| `history_guilds_golden_test.cpp` | Vectors against the golden file (runs now), streams, kinds, fixtures, definitions; the shipped windows after integration. |
| `history_guilds_data_test.cpp` | 18.2 item 1: every field of 10.4 at its edges and absent, the motive record, `guilds_spread`, the four data checks of 10.2 with their messages and a form's unknown slot, the shipped definitions and culture forms, `guild_forms` refused and accepted, the catalogue rows of 11.2. |
| `history_guilds_unit_test.cpp` | 18.2 items 2 to 11 on guilds-small seeds 0 to 2 and guilds-forced seed 0: the `guild_kind` echo, the writes of 4.5 (faction row, house cell, causes, the founder's deed event, the shared faction ids), names from their forms, growth's `min_kind` and `reopen_years`, closings kept across a same-side change, house moves' `opened`, the paths each item shows (reported when absent). |
| `history_guilds_reader_test.cpp` | 18.2 item 13: G1 to G12 on corrupt copies of a guilds-forced world in both readers, exact messages; schema 17 refused; schema 18's columns. |
| `history_guilds_report_test.cpp` | 18.2 items 12, 14 to 16: H27's lines at both levels, `[guilds]` after `[faiths]`, the founders' word, 133 never in the summary, G1 to G12 on H27, the timeline reads at row edges, `guild_side_word`, the browser block, the renegade mark on a generated world, glyph 25 and the draw order by pixels. |
| `history_guilds_property_{a,b,c,d}_test.cpp`, `fa_03_property_common.hpp` | 18.2 item 17: guilds-small seeds 0 to 9 (a, b), shipped seeds 0 to 9 (c, d) at 512, threads, guilds-forced, the renegade case, the resume, I0; the slow suite `guilds-slow` (shipped 1024 seeds 0 to 19, civs4, `--races human,elf,dwarf,faerie` and `goblin,orc`, seeds 0 to 4). Each world: both readers, G1 to G12, the invariants, the draw replay and FA-02's property checks (15 item 11). |

CTest entries: `worldgen-tests-guilds` (data, reader, report), `-guilds-unit`, `-guilds-golden`, `-guilds-property-a`
to `-d`, `-slow-guilds`. 18.1 names three property parts; four are planned so that no entry nears 60 s on
`linux-gcc-release` (F-T24).

## Readings (where the spec was unclear or wrong)

- **F-T1 No whole-chain replay.** The spec's 18.3 asks for `--replay` of items 3 to 7. The guild rules read the state in
  the middle of a step (after the pantheon's T4, before T5 and T6): populations, owners, capitals, visibility,
  `quiet_events_left`, and each figure's standing (battles won, monsters slain, open tower, host). The world file
  records these only at each year's bookkeeping, so the guild rows cannot be recomputed from the other tables. A
  whole-chain replay is feasible by adding a guilds class to the Python chain that `fa_02_faiths_reference.py`
  serves at 0.36.0 (`use_036`), with the figures' standing fields, `raise_founder`'s name and life draws, the shared
  faction, site and figure id sequences and the name registry and filter; it is about the size of FA-02's
  `FaithPantheon` and is worth doing once the engine exists to compare against. Here `--replay` is draw-level: each
  written event whose rule draws (4.1 before the late year, 5.3, 5.4 spread and word, 7) must pass its keyed draw at
  its year with the world's seed and the spec's chance; the rules that do not draw are checked for their
  preconditions on the rows (`violations`). The golden world cases stay `PENDING`.
- **F-T2 Message prefixes.** 12.2 gives the reasons only. Read as FA-01 15.2 and FA-02: `corrupt table '<table>': row
  <id>: ` for `guild_kind`, `faction`, `site` and `figure`; `corrupt table 'relation': row (<a_type>, <a_id>,
  <b_type>, <b_id>, chapter, <since>): ` for chapter rows; `corrupt table 'event': row <id>: ` for G9 to G12.
- **F-T3 G2 and G3 order.** Both run per faction row in id order, G2 first; a duplicate subkind is reported at the
  later row.
- **F-T4 "A figure is a candidate for at most one guild, the first kind tried."** Read per step: a figure chosen as F
  for an earlier kind in the step (whether or not its draw passed) is not a candidate for later kinds that step.
- **F-T5 Quiet steps.** A quiet step's length L is not stored; a quiet event's draw is accepted when it passes at some
  L up to its phase's end.
- **F-T6 Repeated words (4.6).** A word is a maximal run of ASCII letters; four letters or more; compared lower-cased.
- **F-T8 Barred "at E" (15 item 2)** is read as barred at the sweep's year E - 1. **F-T9** "created in the last step":
  `founded_year >= E - 1`.
- **F-T10 Stats.** `guild_chapters_opened` counts 133 events (the sum of `chapters_by_how`), not 132 and 135 openings.
  `guild_capitals_held` uses "of the side" as 1 defines it, so a renegade guild (K' = 0) counts for every realm.
  **F-T11** `guild_realms_at_end`: distinct owners of the settlements holding an open chapter at E.
- **F-T12 Realm `guilds:` line of an ended realm** ("or at its end"): the rows in force at its ending year in
  settlements it held then.
- **F-T13 The spec contradicts itself on grouped growth.** 11.2's sample groups two "opened a further house" lines of
  one realm in one year, which 5.3's "at most one growth per guild and realm per step" forbids. H27 holds such a
  pair to test the grouping; the invariants do not count growths per step.
- **F-T14 H27's coverage.** After H26's last event (9800) only a hero (f247) and a claimant in exile (f250) live, so
  H27 holds fits 1, 3 and 8, not 0, 2 and 5 (adding a general, a caster with a tower or a forsworn hero needs their
  own start events and rows). H26 holds both sides, so no renegade guild: the renegade mark is checked on the
  generated `renegade` world. The other fit words are checked through the generated worlds' paths only.
- **F-T15** The report's `, renegade` is read from the 132's `renegade` value (equal to K' in a consistent world).
- **F-T16** "chapters at E 1 in 1 realms" is kept literally (the spec's form has no singular).
- **F-T17 4.2.** Fit 7 "host, else wild": the host's place when the host is not 0 and has one, else the wild rule.
  4.3's "population of c" is read as the sum of its settlements' populations (no column holds a realm's).
- **F-T18** 5.1 rule 2's owner event is not stored; G6 accepts any event naming the settlement, as written.
- **F-T19 Invariant 5** is checked at E (no open sided chapter in a settlement of the other side) and on closing
  events; "past the step's bookkeeping" between years needs per-step state.
- **F-T20 Templates (18.2 item 12).** A guild event cannot be inserted into a generated world to render it
  (`fa01api::render`'s method), since G9 to G12 refuse it without its rows. The words are checked through H27's
  sentences (fits 1, 3, 8; 133 how 0 grouped, 1 and 4; 134 motive 0; 135 how 2) and the template structure of every
  value in the data test.
- **F-T21** The fixture windows "at 50, 300" are written as two lines applied to every definition.
- **F-T22** The Q4 budget skips (`quiet_events_left` 0) are not visible in rows.
- **F-T23** Ownership in a year uses FA-02's F-T16 tolerance (the owner at the year or the year before).
- **F-T24** Four property parts instead of 18.1's three, for time.
- **F-T25** The 132's cause for fits 0 to 7 is checked as the latest of the founder's events of 3.2's kinds before the
  founding (or its start event).
- **F-T26** I0 expects the six `guild_kind` rows in a `zero` world ("written whenever it runs", 12.1).
- **F-T27 Spec 9 item 4 not done.** It asks the FA-03 test writer to fix `fa_02_faiths_reference.py`'s usage line and
  read `param.divine_activity`; the brief forbids editing other stages' tests (and the edit was refused). For the lead:
  `run_world` should set `inp.params["activity"]` from the file's `meta` and the usage line should say a shipped world
  needs `--tuning shipped`.

## What the spec asks that is not tested here, and why

- The targets GU0 to GU11, the census of 16.2, the variants of 16.4 at 20 worlds, the summary length, timing and
  AR8: validation's sweeps (the slow suite runs GU0 on 35 worlds).
- The viewer's K0, M22 and B20 (13.4): the viewer engineer's headless checks. The library's draw order is tested here.
- 18.2 item 11's seams (`raise_founder` and `add_faction_seam` fatal on a wrong id or kind, the pantheon's loops
  ignoring guild rows by placeholder comparison, `open_site` and `end_site_seam` for kind 8): no test entry in the
  spec; `seam_problems` reports "not testable" until the engineer gives one. G2, G7, G8 and G12 on every world check
  the rows those seams write.
- 4.4's founding with no live realm of the side, Q4's budget and `quiet_events_left`: not reachable from rows.
- 13.2's dumps (`chapter <g> <u> <since>`), the browser's group 11 and `search` for a guild: the reference computes the
  dump lines (`dump_lines`) but the adapter has no seam for the timeline dump or the group table yet; for integration.
- P5-06 6.4 rule 3 with kind 134 (a ruler named by a driving-out): not checkable without the epithet rule's port.
- The resume "with a guild founded, a pending house move and a bar across the resume point": the helper resumes from
  chronology only, as FA-02's did; the world is chosen to hold a founding, a move and a bar.

## Item 6 of the brief: `worldgen-tests-vassalage-carried-b`

The case loops over deeds 0 to 3 and, for each, `fa01api::render` searched up to twenty generated worlds from the
first (shipped seeds 0 to 9, then artifacts-small seeds 0 to 9), generating and loading each. At 0.36.0 deed 1 is held
by shipped seed 1, deeds 2 and 3 by artifacts-small seed 0, and deed 0 by none (every one of the twenty inserted
events is refused by the reader, and no world holds a native 117 with deed 0, which P5-11b's deeds 1 to 7 rule out),
so the full search generated all twenty worlds. Found once by running the case and by an SQL query of the twenty kept
worlds; recorded in the file's header comment.

Change: `render` gained `first_try` (where the search starts; it wraps around all twenty worlds, so a stale hint is only
slower, never weaker) and `tries` (default 20) in `fa_01_api.hpp` and `fa_01_api_impl.hpp`; the case passes hints 1, 10
and 10 for deeds 1 to 3 and one try for deed 0, which is reported "not rendered" exactly as before.

Time on `linux-gcc-release` (the machine shared with another build): before 143 s (the lead's figure; 229 s measured
here under load), after 29.2 s, 43 assertions passing. Note: running this case with doctest's `-s` aborts
(`REQUIRE_MESSAGE(view.ok(), view.error().message)` in `fa_01_api_impl.hpp` evaluates `error()` on success); without
`-s` it is fine.

## Integration part 3: the whole-world replay (2026-12-05)

`fa_03_guilds_reference.py` gains `Guilds`, the guild rules of 3 to 8 as a subsystem of
`p3_conflict_reference.World` (installed after the pantheon when the run's data carry guild data, which
`fa_03_serve.attach_guilds` gives every 0.37.0 history run), `guild_data_of_root` (10.2 to 10.4 read from a data
root, with a fixture's tuning and windows over it), `run_named`, `replay_differences` and the golden world cases.
`check-world --replay` now replays the whole world through the 0.37.0 chain and compares every history table with
the file (the draw-level checks of F-T1 still run). It was written from r2 of the spec and the rulings of the
integration notes; the C++ was not read. Where the spec left a choice the reading below was taken; every one is
consistent with the engine on the worlds of part 3 (0 differences), but those marked *not exercised* never occurred
in them.

- **F-T28 Rule order.** "Every rule runs over the guilds in ascending faction id" is read rule by rule: each rule of
  3.1's order runs over every guild before the next rule starts.
- **F-T29 Shared faction list.** A guild takes `next_faction_id()` from the pantheon's list; in the Python chain the
  guild is appended to that list with status 0, so the cult loops (status 1) skip it, and `faction_rows` writes its
  14 columns (P5-08's reference learned the entry).
- **F-T30 A guild founded in E - 1.** 3.1's "a guild founded in a step takes part in no rule until the next step"
  is read as covering the T6 pass of the same year: a guild founded in the T4 of E - 1 takes no part in its T6
  (closings, house move, sweep). *Not exercised*: every shipped and fixture window closes before E - 1.
- **F-T31 Motive 2 and allies.** "c joined on the other side" reads the joined record as open; a withdrawn ally
  does not qualify.
- **F-T32 Motive 0's cause** is the reigning ruler's `start_event` when it is a `came_to_rule`, else none.
  *Not exercised* at the calibrated tuning (factor `just` 0).
- **F-T33 Standing.** `deed_event` reads the roles `figure`, `winner_general`, `loser_general` and `hero` of 3.2's
  kinds; `exile_event` is the latest `exiled` naming the figure as `figure`; `place_region` is the figure's place of
  exile (P5-06's `place`) for status 2, else 0; `tower` is P5-11's `caster_site` for a living caster; fit 7's "cites
  a kind 117" reads the exile event's causes.
- **F-T34 `{founder}`** is the person name with its regnal number (P5-11b's `bare`); no shipped form uses it.
- **F-T35 Name joins.** A filled form's joins are the slot boundaries (P1-06 V8); the " of <place>" fallback adds the
  joins of " of " and the place. *Not exercised* (no fallback name in the worlds of part 3).
- **F-T36 4.4's renegade fallback** is taken in E - 1 when no founder fits and no live realm of the side exists.
  *Not exercised.*
- **F-T37 A founder of record** dies of age by P5-06 6.9's place rule for a non-ruler (its realm's capital region,
  else its start event's region) and takes no epithet in 6.10 (as a smith).
- **F-T38 Kind 134 in P5-06 6.4 rule 3** is read as the cult events are (reading P-R22: the guilds run after the
  figures, so a 134 of a quiet step is read in the next step, and a reign begun after its year is not its ruler).
- **F-T39 Fixture tunings** are built over the root's calibrated `history.guilds` values (game/data), not 10.4's
  interim transcription, so the fixture files follow a recalibration.
