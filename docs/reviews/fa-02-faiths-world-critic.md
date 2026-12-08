# FA-02 Faiths: world critic review (generator 0.36.0, report v17)

Sample: 16 worlds at 1024, seeds 0 to 11 and 105 (default), seeds 20 and 21 turbulent, seed 22 meddling. Reports in `~/.cache/the-unmapped/out/fa-02-critic/` (`<name>.sum.txt`, `<name>.full.txt`). One generation round.

## Verdict

**Pass with notes.** Nothing is incoherent or misleading. Where the new events fire (seeds 105 and t20) they make a followable story. They fire rarely, late and mostly out of sight of the summary, and a faith change names no reason.

## What works

- Seed 105 holds a full chain. Sloz Mob adopts Geeskrark (e936, 4000). Kogigg's cult is founded (e1287, 4593). At 5448 the realm drops Geeskrark (e1963 `faith_changed`). Kogigg gifts a chalice (e1964). Geeskrark curses the realm, "Angered by the sack of a city and a faith forsaken" (e1965, 616 died). Kogigg hallows a site (e2040). Geeskrark's name in the `faith:` line (`then fa5 ... since 5448 e1963`) matches the events.
- Uncovering leaves ground a player can visit. Seed 105 e2036 (5471, Arval) and e2213 (5631, Bazgnib) each leave "The Secret Pit of Thonngle/Fiafae", listed under `[sites]` as a refuge with the town it was driven from. Fiafae curses the realm 61 years later (e2327, 5692, "its faithful driven out"). The ruler is "Sneez the Faithless".
- The three wordings of `cult_hidden` ("went into hiding", "kept their rites in secret", "gathered in hidden rooms") keep two same-day lines from reading as copies. Two towns in one event are grouped ("Alon and Ceckstead", s3 e888/889).
- No contradictions found. A hidden cult never sits in a town where its realm worships it openly. Refuge sites match their uncovering events. Dates run in order. A former religion kept open in a realm shows as `cult in`, which is consistent.

## Findings

**F1. A faith change gives no reason.** The line is "put aside X and took Y as the faith of the realm" (s105 e1963, e2241; s10 e1030). The causes are the old adoption and the new cult's founding, centuries apart (e936 at 4000, e1287 at 4593, fall at 5448). The text keeps none of that. In s10 e1030 (5143) the causes are the adoption of 3309 and a founding of 4601. No god answers it, although s105 e1965 shows a response can happen. A reader cannot tell conviction, a conquest, a ruler's whim or the neighbours' fashion. Direction: add a short cause clause, as the divine acts do, from the strongest nearby cause (a spread into a neighbour or ally, a battle lost, a ruler of another temper, a god's blessing). Let the forsaken god react more often.

**F2. Faith events sit in the last third of every history.** Over the 16 worlds all 42 `cult_suppressed` and all 42 `cult_hidden` fall between 4000 and 5999. None come before 4000. Cult foundings are 3 (0 to 999), 0, 8, 8, 16, 20 per millennium. The ancient eras show no faith conflict, and hidden cults are never "old" in the sense of the oldest sites. Faith changes fall at 5143, 5448, 5645 and uncoverings at 5471, 5631, 5955. Direction: let the first cults appear earlier, or allow some suppressions in the early middle. Otherwise "centuries later" always means "in the last 500 years".

**F3. Uncovering is too rare to be the payoff of hiding.** There are 42 hidden-cult events and 3 uncoverings in 3 worlds (s105 twice, t20 once). In 13 of 16 worlds a hidden cult is never found. All three uncoverings chose the same outcome (`refuge=1`, a camp in the wild). The "join the following's sanctum" and "scatter" outcomes never appeared. Direction: raise the uncovering chance per century, or tie it to events (a new ruler, a war lost, an ally's fall). Check that all three outcomes are reachable in generated worlds.

**F4. Serial suppression of one cult, with no reason given.** In t20 the Grovellers of Mouwhy are put down by four realms in 100 years: e853 and e856 (both 4744), e863 (4819), e867 (4844). The result is six hidden towns and a sanctum. s3 shows Grudrurk put down four times in 93 years (e850 at 5903, e871 at 5934, e887 at 5945, e935 at 5996), and four of the five hidden lines in that world's summary are these. The "put down" lines carry no cause ("The Warrens of Snogurk put down the Grovellers of Mouwhy."). It reads like a pile-on, not persecution with a motive. Direction: cite the grievance in the line (the cult's god is a war god, the realm's faith differs, the ruler is corrupted). Add a cool-down so a cult is not suppressed again by a second realm within a few decades unless it spread there.

**F5. The summary drops the new events where they matter.** In s105 (summary 780 lines) e1963, e2036 and e2213 do not appear. The realm blocks do show `faith: ..., then ...` lines. Only the `[faiths]` block and those lines carry the story. s105 and t20 (the two worlds with the most such events) have 0 faith-change, hidden or uncovered lines in the summary. s3 has 5 hidden lines, all in one century, though salience is 20. Direction: raise salience of kinds 130 and 131 so the major ones reach the summary. Keep the grouped lines (hidden pairs) out unless a realm's story needs them.

**F6. Vocabulary: religion and cult are close.** `[faiths]` says "Geeskrark: religion ... cult in c3 The Sloz Mob" when c3 holds it as a former religion. The `faiths:` headline counts "religions 4, cults 2, hidden 1". A faith that is a religion of two realms and a cult in nine others is a "religion". Nothing says that the "cult" label means "followed openly in a realm that does not hold it as its faith". Direction: define the words once in the block heading, and word hidden followers as "hidden in" and open followers as "followed in".

**F7. The vassal-follows-overlord event is invisible, not noisy.** "bonds of fealty" cult_spread appears 17 times across 8 of 16 worlds (up to 5 in s105). Sample lines (s10 e480, e673) read as normal background and are fine as `cult_spread/25`. No `faith_changed` has `overlord=1` in the 16 worlds, so "as its overlord had" was never exercised here. A fealty spread can run both ways in the same pair (s10: 4253 Skrugreegg to Dilithromm, 4540 back). Direction: none needed for noise; confirm the overlord clause is reachable in a sample of 100.

## Patterns across seeds

- `cult_hidden`: 0 in 7 of 16 worlds (s4, s5, s6, s7, s8, s11, t21), 1 to 5 in eight, 9 in t20 and 10 in s105 (seeds 0, 1, 2, 3, 9, 10, m22).
- `faith_changed`: 3 events in 2 worlds (s10, s105 twice). `cult_uncovered`: 3 events in 2 worlds. 
- Divine reaction to a faith change: 1 of 3 (s105 e1965 and e2040 for e1963; none for s10 e1030; s105 e2241 none within 5 years).

## Suggestions (rule or parameter level)

1. Add cause text to `faith_changed` and to the second and later `cult_suppressed` of one cult.
2. Add a cool-down between suppressions of the same cult.
3. Raise the yearly uncovering chance, and add event triggers; check that every outcome occurs.
4. Raise salience of kinds 130 and 131 in `report.toml`.
5. Let a forsaken god's regard fall in all faith changes, so a visible response follows.
6. Define religion, cult and hidden cult in the `[faiths]` heading.
