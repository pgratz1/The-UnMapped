# Hand-off brief: asset tests 2, buildings and characters (laptop session)

Written from the design conversation on 2026-12-16 for the Claude Code session on Paul's laptop, to start when Paul hands it over. Read `CLAUDE.md` and `docs/handoff-3d-terrain-viewer.md` first; they apply in full. It follows `docs/handoff-asset-generation-test.md` and its report, `docs/reviews/asset-generation-test.md`. These are two tests with a report each. They change no world byte and nothing under `worldgen/`.

## Where things stand

- The first test accepted 18 of 30 generated props. Paul has since checked the held props in the headset and found that they worked well.
- Simple wooden and metal furnishings can be generated. Glass, ceramics, thin round vessels and complex mechanisms cannot yet.
- The CC0 building kit is raw material only: a house from it is far too heavy and has no interior.
- Paul's licence rulings of 2026-12-02 stand: the research-only baker may stay in the export path while the project is non-commercial, and each generated prop is recorded as such.
- Paul chose these two tests as the next ones (2026-12-15).

## Test A: a building generator

**The question:** can a generator in code turn the kit's parts, or parts of its own, into houses light enough for a town of several dozen buildings in VR, with an interior, in the grounded style of design section 1?

**What to build.** A small generator, run as a tool outside the game, that takes a few parameters and writes one building as glTF with levels of detail and collision:

- Parameters: footprint, storeys, roof form, timber pattern, wall material, openings, wear, and a seed.
- Materials: the scanned CC0 materials already in the project, with wear varied by the seed. Paul suggested varying textures and assembly by algorithm; the house and cottage of the first test already come from one set of functions.
- An interior shell for each building: floors, inner walls, stairs and door openings that match the outside, sized for the accepted props. The design loads interiors as separate scenes behind a door (section 7), so the interior may be its own file.
- One building style only, the plain human one. Styles per race are a later test.

**Targets to measure against.** These are working figures for the test; report where they prove wrong.

- A house within about 15,000 triangles at its nearest level of detail, with at least three levels and a far level under 500.
- A village of 30 houses and a town of 70 placed on flat ground in the prop room or the terrain preview, at 90 Hz in the headset on this laptop with the `vr` quality level.
- Footprints that fit the design's limits: a village at most about 100 m across, a town about 200 m, a city about 300 m (design section 7).
- No two of ten generated houses that read as copies at a glance.

**Report:** `docs/reviews/asset-test-buildings.md`, with triangle and draw-call counts per level, frame times for the village and the town, pictures, what the kit contributed and what had to be made in code, and an honest list of what looks wrong.

## Test B: characters

**The question:** what is the cheapest route to a clothed, rigged, animated person of each of the six races that holds up at arm's length in VR?

This is a survey with small trials, since the design leaves characters open (section 12, "Art direction and asset sources").

**Routes to try**, one trial each where the licence allows:

1. A parametric human generator with CC0 output (MakeHuman or its successor), exported with its rig, with body proportions pushed toward a dwarf, an elf, a goblin and an orc.
2. AI generation of a full figure, by the same pipeline as the props, then automatic rigging.
3. AI generation of clothing and gear only, fitted to a base body from route 1.

**For each route, measure:** time per accepted character, triangle and bone counts, whether the result takes a standard walk and idle animation without visible breakage, how it looks beside the accepted props in the headset, and the licence of every tool, model and animation used, quoted from its primary page.

**Animation.** Find what open-licence walk, idle, work and combat animation exists for the chosen rig, and say what is missing. Do not build an animation system.

**Limits.** No likeness of a real person and no character from a commercial game. Faeries are small pixie-like humanoids; note whether any route can make them, and do not spend long on it. Clothed adult figures only.

**Report:** `docs/reviews/asset-test-characters.md`, ending with a recommended route and what it would cost to make the townspeople of one town (about 200 residents drawn from a smaller set of bodies, faces and outfits).

## Rules for both tests

- Branches `assets/02-buildings` and `assets/03-characters`. Do not push to `main`; the lead merges.
- Nothing generated is written into the checkout. Work under the build root.
- No generated or downloaded asset is committed. Large art is moving out of the repository (`docs/handoff-art-archives.md`); commit reports, small pictures for the reports, and tool code only.
- Check every licence on its primary page and quote the sentence. The art policy is design section 1: CC0, CC BY or CC BY-SA for sourced art; nothing non-commercial, no-derivatives or derived from a commercial game's assets; AI-generated art is allowed. Prompts name no commercial game, studio or living artist.
- The laptop has an RTX 4090 with 16 GB and 96 GB of system memory. Record the configuration that actually ran and its peak memory.
- Test A first. Stop after each report and wait for Paul's review in the headset before going further.
- Questions for Paul go to the lead for `docs/questions-for-paul.md`.

## Out of scope

Building styles per race, town layout (phase P6's settlement plans own it), dungeon pieces, creatures and monsters, facial animation and speech, and any change to the game's runtime.
