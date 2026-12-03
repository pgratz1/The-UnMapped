# FA-02 faiths: implementation notes (generator engineer)

Readings taken where the spec (`docs/specs/fa-02-faiths.md` r1) was ambiguous or could not be built as written. The lead rules on each.

| Id | Spec section | Reading |
| --- | --- | --- |
| F-I1 | 5.2 item 3 | After a change of faith, the subsystem's "latest cult event" of the former faith in c (`latest_`, the cause a later suppression of it cites) is set to the 130, as it is for the new faith. The spec names only the new faith's rows. |
| F-I2 | 5.2 item 5 | `forsake_points` is applied with `add` even when it is 0 (a contribution of 0 points), as the spec's order lists it unconditionally. With the code default `convert_permille` 0 no change happens, so I0 is untouched. |
| F-I3 | 13.1 item 4 | The `[sites]` line had `, of fa<k> <name>: temple in ...` at v16, not the spec's "Before" text. v17 drops the `, of ...` part and makes the kind word `temple of <following ref>` / `sanctum of the hidden cult <following ref>`: `si3 X: temple of The Y (fa1) in rg...`. |
| F-I4 | 8, 10.3 | `faith_changed=a faith embraced` is added to the first `{@causes:...}` list of `artifact_made` ("In answer to a faith embraced, ..."); the trailing list (`cult_adopted=to bind it to the new faith`) is unchanged. |
| F-I5 | 5.2, 6, 7.2 | A probability of 0 (`convert_permille`, `uncover_permille`) skips without a draw (I0: "draws none of streams 140 to 142"); `hidden_permille` 0 with `hidden_towns_max` above 0 still draws (keyed draws are stateless, so no other draw moves). |
| F-I6 | 12.2 F4, F8 | F4's row part ("a closed row whose until_event is a 131 is named by it") reports with the relation row's prefix, its event part with the event's; same reason text. F8 identifies a 117 by faith exposure as one that cites a 107 or 130, and requires the `faith_of` row opened by that event to be in force at the 117's year (since <= Y < until); its text is P5-11's `artifact_corrupted: ar<a> not kept by c<c> in <year>`. |
| F-I7 | 12.2 | The value ranges of kinds 129 to 131 are checked at the head of `faith_tables_problem` (as `vassal_tables_problem` does for its kinds), before F1. |
| F-I8 | 13.1 item 2 | "cult in" lists the `cult_in` rows (open at E, or closed by the following's ending event) of realms not in the "religion of" list, in (since, civilization) order; "hidden in" the `hidden_in` rows by the same rule, ascending settlement. `realms with a faith at E` and `hidden in <t> settlements at E` count rows with no `until`. |
| F-I9 | 13.3 | `cult_block` (the browser's following block) keeps its name and signature and returns the `[faiths]` line at the full level (every spread listed). |
| F-I10 | 10.2 | The test data roots `worldgen/tests/data/geo/` and `geo-small/` mirror the shipped `pantheon.toml`, `artifacts.toml` and `report.toml` changes, as FA-01a's data commit did. |

| F-I11 | 7.2 (r2) | The following's sanctum counts as a site to join only while the following has status 2 (`Cult::sanctum` set) and the site is open in the town's region; refuges are looked up in `refuges_` by ascending site id. Region and openness are read through `MonstersSubsystem::site_brief`. |
| F-I12 | 7.2 (r2) | `MonstersSubsystem::end_site_seam` now also accepts an open kind 7 site (a refuge); only `end_cult` calls it so. |
| F-I13 | 12.2 F9, F10 (r2) | F10 runs over the site rows in id order before the event loop (F3, F4, F7, F8, F9), so a refuge that does not end with its faction is reported before an event problem. F9 with `refuge` 2 requires the joined site to be open at the 131's year (origin_year <= Y, and no ended_year or ended_year > Y). Its message is `cult_uncovered e<id> and its refuge disagree` with the event prefix. |
| F-I14 | 13.1 item 2 (r2) | "refuge at" lists `si<id> <name> since <origin year>` (the site's tagged name, as the temple and sanctum parts do). |

## For the auditor

- Streams 140 to 142 are keyed (k, c, 0), (k, c, 0), (k, u, 0) at the step's year; each is drawn at most once per key and year (10.1).
- `hidden_` is an ordered map; every loop that may close a row runs over a copy of its entries (`hidden_endings`, `uncoverings`, `end_cult`). `hidden_by_settlement_` is rebuilt from `hidden_` after every change.
- The spread snapshot S_k is a `std::set` built from `cult_in_` before the realm loop; `links()` sorts with `std::stable_sort` by civilization id after appending vassal links (partners first, so a partner keeps its event).
- Uncovering in a quiet step uses `min(1000, p x L)`; with the shipped `uncover_permille` 3, a long quiet step makes an uncovering nearly certain (seeds 0 to 9 at 512: 131 in 3 of 10 worlds, 13 events). For calibration.
