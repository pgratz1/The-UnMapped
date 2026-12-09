# FA-05 implementation notes (generator engineer)

Spec: `docs/specs/fa-05-stage-close.md` r1 with lead ruling L-C1 (section 20: C1 and C2 built behind their data
fields, both shipped 1). Generator 0.42.0, schema 20 unchanged, history report v22, 158 streams, 141 kinds. These are
the readings taken where the spec left a choice, numbered for the lead.

## Byte-identity witness (16.2 item 9, invariant 14.5)

Section 7's code-only fixes were committed first (`cbbeaca3`, still generator 0.41.0). On that commit, shipped
seed 0 at 512 (`generate --seed 0 --map-size 512 --data game/data`, `linux-gcc-release`) was compared with the
0.41.0 build of base `045d260a` (the `fa-05-tests` build tree, same `game/data`): the 62 lines of `hash --detail`
are identical, `meta` included (the version was not yet bumped), and the full history reports are byte-identical.
The lint finding of that commit (`std::to_string` in the deed assertion's message) was fixed in the next commit with
`int_text`; it is text of a fatal error only.

## Readings

- **I-1 (1, T6 of E - 1).** The T6 pass of E - 1 runs steps 1 to 4, then 5 (fought), then the record founding when
  the world has none, as before. The spec's table names "1, 2, 3, 4, then 5" and is silent on the record founding,
  which FA-04 4.4 runs "in T6 of E - 1 too"; it stays last, after the 137s of E - 1's battles.
- **I-2 (7 item 1, `temper_or`).** `temper_or(tau, table, fallback)` is a free inline function in `pantheon.hpp`
  returning the table entry for a temper 0 to 4 and `fallback` otherwise. P5-08's adoption and suppression pass 1000;
  FA-02's conversion and suppression pass the table's `steady` entry t[0]. The spec's `temper_or(c, fallback)` named
  the realm; the helper takes the temper and the table so that the fallback can be a table entry.
- **I-3 (7 item 5).** Already built: `GuildsSubsystem::prepare` fails with `history: guilds: more than six guild
  definitions` since FA-03a 1.8. No change.
- **I-4 (13, "G10 (amended)").** The 132's `opener` check is added to G13 (the founding's occasion and band check,
  FA-03a 5), with G13's message, since G10 is the 133's check. "The cited occasion" is the one qualifying cause of
  class `occasion` that G13 already finds; its year enters `guild_opener`.
- **I-5 (7 item 7).** The dense-id guard is one loop over the events at the construction of each object that indexes
  by `id - 1` (the digest's `Digester`, the order checks' `OLog`, the report's `Report`), failing with `history:
  digest: event ids are not dense`; the per-site lookups are unchanged.
- **I-6 (7 item 10).** The assertion is a `FatalError` (`history: artifacts: a deed suppression judged for the ended
  realm c<id>`) in `deed_possible`'s suppression case, since the history code has no `assert`.
- **I-7 (7 item 12).** The generic relation check is one function, `relation_rows_problem` (declared in
  `event_catalogue.hpp`, defined in `digest_tables.cpp`), called by the digest reader's `Checks::relations` and by
  `HistoryView::load` after the event checks and before the region_name checks (the digest reader's point). The view
  reads table `relation` once more for it.
- **I-8 (6 item 7, the master).** M(o, Y) in the report is the figure of o's latest 136 (`founder`) or 140 (`figure`)
  with year at most Y, shown when that figure's `died` is absent or after Y; Y is E for a living realm and
  max(0, ended_year - 1) for an ended one (the year the line already uses for "serving"). An exiled master is shown
  (the report reads rows, not `standing`). The figure is a tagged segment of type 6 with the figure row's `name`.
- **I-9 (6 item 3).** "The first 138 of each order" are taken in ascending event id; one already in P_O (a first 138
  with `outcome` 1) is not taken twice.
- **I-10 (5.3, seventeen words).** The renderer's limit on the words of a choice rises from nine to seventeen
  (`event_catalogue.cpp`), so the 132's `opener` choice parses. No other template changes.
- **I-11 (10, C1).** Y_open(c) uses the race's `awakening_year` from `HistoryInputs::races` (present races only). The
  scan keeps its world-window filter and, with `late_window` 1, drops the entries whose event year is below
  Y_open(c) of the entry's civilization; `foundings` skips an entry unless Y_open(c) <= Y < Y_close(c), and returns
  at once outside the world's window only when `late_window` is 0 (so with 0 nothing changes). An entry with
  civilization 0 keeps the world's window.
- **I-12 (3).** The betrayal field `allied_strain_permille` needs no code: it is read as built (range 0 to 1000) and
  stays 160 in the shipped data.

## What the auditor should look at

- H1 (`OrdersSubsystem::run`): step 5 in every tick year's T6 after conflict's T6; `parts_seen_` and the
  `upper_bound` tail (7 item 9) rely on `order_parts_` being appended in ascending battle id.
- The battle's `order` participants and `ordered` value come from `terms_w`, the same vector whose service events
  become causes (ascending faction id from `battle_terms`, an ordered map).
- C1's `window_of`: products bounded by E <= 12,000 and permilles <= 1000.
- `relation_rows_problem` now runs in `HistoryView::load`, so a file with a bad relation row fails the view at that
  point, before the later table checks.

## Runs

- `linux-gcc-release` and `linux-clang-debug` build warning-free; the determinism lint and its self-test pass.
- `linux-clang-debug`: shipped seed 0 at 512 and at 1024 generate and report (full) with no abort; the 1024 world is
  byte-identical to the `linux-gcc-release` one.
- `linux-gcc-release`, shipped data: default seeds 0 to 11 at 1024, `turbulent` 0 to 2, `meddling` 0, span 12000
  seed 0 at 512 all generate and report. Every 137 has its battle's year; battles name orders in every world;
  human orders in 4 and orc orders in 5 of 12 default worlds (C1); order events at most 45 (turbulent).
- `ctest -LE slow` on `linux-gcc-release`: 45 of 120 entries fail, all for causes the spec intends (the test
  writer's items): (a) the fixture data roots (`worldgen/tests/data/geo`, `geo-small`, `p3_01_history_data.hpp`'s
  orders text) lack the two required fields `late_window` and `hunt_seat_only`, so every test that loads them fails
  to load (677 load errors, the bulk of the geography entries); (b) goldens and world hashes of shipped and fixture
  worlds (content hash, moved history, catalogue rows); (c) the version 0.42.0 and the header v22; (d) the choice
  limit (tests expect "choice of 10 words" to be refused); (e) hand-written battle rows in test scenes without the
  new value `ordered` (`event ... lacks a value of its kind`); (f) the `[stats]` tail now ending in
  `faith_summary_pinned`. No failure showed one of the new fatal texts of section 7.
