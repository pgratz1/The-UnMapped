# P6-09a new named monsters: lead rulings

Rulings by the lead on the points of spec `docs/specs/p6-09a-named-monsters.md` r1, section 24 (2026-12-24). The stage branch is based on main at 50417856 (generator 0.60.0, P6-09d merged).

- **L-A1 (point 1, L-M1 extended).** Accepted as written in 20.1 item 2. A golden line may be re-recorded from its Python reference with only constants changed when its change is one of: generator version, schema version, report format numbers, the stream count, the event-kind count and the catalogue rows of 8.1, data content hashes, `table meta`. The gate is unchanged: no other line of that golden differs, and the test notes list each golden with the count of lines moved and the class of each. Never from the C++ engine.
- **L-A2 (point 2).** Schema 36 with no DDL: `site.ending` 10 is a new code in a stored column.
- **L-A3 (point 3).** The engineer states in the implementation notes whether the content hash of a data root includes the defaults of absent optional fields; either reading is accepted if the control (I-2, I-3) holds.
- **L-A4 (point 4).** Loops over monster kinds outside the monsters subsystem take the new kinds by data. The engineer lists each loop with the kinds it can choose; validation reports the counts; a bad reading is a data field in a follow-up.
- **L-A5 (point 5).** No code or reference may assume kind ids 1 to 6 wild and 7 to 9 deep; the audit checks it.
- **L-A6 (point 6).** Fixture roots keep nine kinds.
- **L-A7 (point 7).** Retiring a shipped-world golden line is accepted only where its reference cannot run at 0.61.0, under a named flag `RETIRED_AT_061`, with the test notes naming for each retired line the table hash of `p6-09a-history.txt` that covers the same table. Fixture lines are never retired this way.
- **L-A8 (point 8).** The lead tells the 3D track before the merge (the laptop is off until about 2027-01-04; the note goes into the status note and the merge record). `gdext-terrain-check` must be green on the stage branch; a moved pin of T143 is re-recorded by the viewer engineer and reported.
- **L-A9 (point 9).** The slow suites run once on `linux-gcc-release` before the merge.
- **L-A10 (point 10).** P6-09b (spec r2) and P6-09c are specified against 0.61.0 worlds.
- **L-A11 (caps).** Calibration at most three sweeps; step 11's triage at most two rounds; a miss is reported, not looped on. Paul's floor rule applies: the calibration names the poorest world by seed for each of the four kinds.

## Rulings on the test writer's ambiguities (2026-12-24; `p6-09a-tests-notes.md` section 4)

- **L-A12 (A-1).** Check 4 is read as written: `hero_only` is not one of its fields, so a kind of any `wake` may set it.
- **L-A13 (A-2).** A "new kind" for `monsters_new_kinds` is a monster kind that sets at least one of the fields this stage adds to a value other than its absent value; the stat prints one count per such kind in kind id order, joined by `/`, and `0` when the data has none. No kind key is hard-coded. The reference follows this at integration.
- **L-A14 (A-3).** Where the spec gives no message text (ranges, enums, N7), the engine words the message in the style of the neighbouring checks and names the field; integration brings the reference's wording into line with the engine's and lists each text in the integration notes. Message texts are not world bytes.
- **L-A15 (A-4).** Accepted: the N6 reader case uses a lair of ending 3; an older reader check may fire first on a corrupted case, and the test then compares the port only.
- **L-A16 (validation's note).** I-2 compares history reports as well as detail lines. The 0.60.0 reports of the five identity worlds are kept under `~/.cache/the-unmapped/out/p6-09a/base/`; validation adds their SHA-256 to `p6-09a-identity.txt` from those files before the control gate, so the gate does not rest on a cache folder.
