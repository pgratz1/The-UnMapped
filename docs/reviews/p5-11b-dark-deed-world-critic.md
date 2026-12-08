# World critic review: P5-11b the dark deed (generator 0.33.0)

Material: `critic/deeds.txt` (16 worlds, seeds 0-7 and 100-107), the summaries of the six worlds with ruler corruptions (s4, s6, s103-s106) and grep of their full reports. Twelve ruler corruptions in total: claim 4, betrayal 3 (one more in s103 counted in both), expulsion 3, suppression 1, tyranny 1. No war deed and no exile appear in this sample.

## Verdict

Merge. Every ruler corruption now has a deed that cites it, and the chains read well (corruption, then deed, then often a war or a casting out). What remains is polish: several deeds read as ordinary events with a tag, the summary hides most deeds, and the deaths of corrupted rulers all cite the corruption.

## What works

- Best chain, s103: e903 (4771) "turned the heart of the Drigg-Drirk Mob under Zik to greed" -> e904 "Goaded by a dark gift, the Drigg-Drirk Mob laid claim to Southwest Fells, held by Clan Dindrund" -> e1039 (4960) "declared war on Clan Dindrund over Southwest Fells. (Claimed since 4771.)" [causes e904]. A reader can walk from the gift to a war 189 years later. Same shape at e1370 -> e1371 -> e1402.
- s105 e2278 -> e2279 claim -> e2504 "Mindful of a ruler turned by it, Namdrork the Wise ... cast it out into the wilds of Adder's Step" (cites e2278): corruption, deed and cure in one trail.
- s6 e1254 -> e1255 "Its heart turned by a dark gift, the Warband of Shu'thoz under Uz'kork the Dark broke an alliance of 413 years": the betrayal is the strongest line, and it has a visible cost (the alliance row closes, e1255 shown in the summary).
- s105 e1295 suppression and s106 e245 tyranny ("With its heart turned dark, the Zot Mob ... put the elders of its seat to the sword") both carry the dark-gift clause.
- F6 fixed: the casters/generals who cast out keep a bare epithet (s105 f80 Drizz-Zig the Wise, f157 Sleezz the Wise, f158 Krazz-Nub the Unbowed), and the realm line lists "cast out arN eNNN".
- The summary's figure lines name the deed ("corrupted by ar4 ..., then tyranny e245").

## Findings

**F1 (should fix in a follow-up): the expulsion deed reads as an ordinary event.**
s4 e601: "Turned against the Elves, the Grusnox Horde under Boburk the Dark drove them out of Elielno, where it had held them as subjects for 559 years; 468 left." s104 e306 and s105 e2038 read the same. Only the epithet and the cause list say the artifact is the reason, and "Turned against" is also the relations phrase for a disposition turn. The other deeds (claim, betrayal, suppression, tyranny) open with "Goaded by / Its heart turned by a dark gift". Suggestion: give expulsion the same opening clause when it cites a corruption ("Its heart turned by a dark gift, ... drove out the Elves ...").

**F2 (should fix in a follow-up): most deeds are not in the summary.**
In s4, s103, s104 and s105 the summary shows the `artifact_corrupted` line (s4 e600, s104 e305 and e579) but not the deed event (e601, e904, e306, e580, e2038 do not appear; only `grep` of the summary for "Goaded" or "drove them" finds nothing). Only s6 e1255 (a betrayal, high importance) reaches it. The summary's realm artifact line shows "dark deeds 4" as a count, and a figure line may say "then claim e904", but the sentence is only in the full chronicle. A player of the summary level sees a corrupted ruler and no act. Suggestion: raise the importance of a deed that cites a corruption to that of the corruption, or print the deed beneath it in the summary.

**F3 (should fix in a follow-up): every corrupted ruler's death cites the corruption.**
s6 e1266, s103 e923, e1322, e1376, e2141, s104 e309, e587, s105 e1305, e2049, e2308, s106 e249: "died at the age of 35 [causes e1254]". Each death is natural (age field, how=0), and Thund of s104 e309 died at 230, 30 years later. The cause list says the corruption killed him. This is the P5-11a F7 problem moved from casting out to corruption (casting out is fixed: 0 deaths cite it in 5 worlds). Suggestion: a death by age or by how=0 must not cite the corruption; cite it only for a death in battle, exile or revolt.

**F4 (minor): tyranny is thin but not empty.**
One tyranny in the sample (s106 e245). The line is short and strong and is cited by the casting out e276, but nothing follows it in the realm (no revolt, no refugees, no fall in settlement). It reads as colour. It is rare (1 of 12), so acceptable; a revolt or a flight of the seat's people after a tyranny would make it a deed.

**F5 (minor): temper and deed do not agree.**
s6 e1254 says "turned ... to war" (temper 1) and the deed is a betrayal; s106 e244 says "to war" and the deed is tyranny. A war-tempered ruler's deed never was a war in this sample (seeds 4, 6, 103-106), and the reign tag in s6 prints "warlike, warlike from 5980" and in s106 "warlike, warlike from 4259", a doubled word because the ruler was already warlike. Suggestion: print "from <year>" only when the temper changed, else "(warlike)".

**F6 (minor): the same artifact corrupts the same realm again and again.**
s104 ar1 corrupts Clan Bork three times (e305, e579, e843); s105 ar10 twice (e1294, e2037) with two deeds, a suppression then an expulsion; s103 ar16 corrupts the Greexskrak Horde at e2068 after a bearer at e1750, and ar7 a ruler (e903) then a bearer (e1058). The rising chance of seeing through has not stopped a five-century hold on a kept relic. Two betrayals by the Greexskrak Horde (e1315, e2069) read near-identical: "broke an alliance of 562 years" and "of 472 years". It is not runaway, but in s103 the realm holds relics that cause four rulers to commit deeds. Suggestion: a realm that has cast out once should send the next evil relic to the wilds sooner, or the chance of seeing should reach 1000 after the third corruption by one artifact.

**F7 (should fix in a follow-up): the Butcher's battle sentence is still rare.**
"gave no quarter" appears once in 16 worlds (s100 e1453). The other Butcher battle (s103 e1060) is a defeat of the Butcher, which is right. P5-11a's F1 is therefore fixed in form, but the clause is drawn from the cause and seems to need an artifact cause; the loser/winner dead (155 to 29) is lopsided and reads right. Not enough data to judge more: add worlds with Butcher generals (s103 f65 had 6 battles and 1 won).

**F8 (minor): claim deeds are small.**
Four of twelve deeds are claims, which do nothing until a war follows, sometimes 189 years later under a different ruler (s103 e1039). The claim line is correct and cited by the war, so the chain holds, but a claim by a "corrupted" ruler is the weakest dark act. Suggestion: weigh claim lower than expulsion, betrayal and suppression in the deed draw.

## Previous findings

| Old | Status |
| --- | --- |
| F1 Butcher battle prose | Fixed in form (clause "and gave no quarter", s100 e1453), see F7 |
| F5 chains of identical corruption lines | Partly: deeds now differ in each line, but see F6 |
| F6 epithet for an earlier casting out | Fixed (s105 f80, f157, f158) |
| F7 deaths citing a casting out | Fixed (0 of 534 deaths in five worlds), but see F3 for corruption |

Nothing contradictory found: no deed before its corruption, none by a dead ruler, and every claimant, betrayed ally, expelled people and suppressed cult exists at the time.
