# Hand-off brief: asset tests 3, music, sound and voices (laptop session)

Written from the design conversation on 2026-12-21 for the Claude Code session on Paul's laptop, to start when Paul hands it over. Read `CLAUDE.md` and `docs/handoff-3d-terrain-viewer.md` first; they apply in full. It follows `docs/handoff-asset-tests-2.md` and may run before or after it, as Paul chooses. It is three tests with one report. It changes no world byte and nothing under `worldgen/`.

## Where things stand

- The design (section 7, "Sound and music", and section 9, "Voice, later") says: audio is made at development time and shipped as assets; music is generated and chosen by ear, the main theme included, with a theme written by a person as the fallback; natural sound is recorded sound under open licences; other effects are generated; NPCs speak from a fixed cast of about 30 to 40 voices.
- Paul has no budget for the game and it is open source, so every model and every source must be free to use and free to ship.
- Paul's licence policy stands: CC0, CC BY or CC BY-SA for sourced files; AI-generated assets are allowed and each is recorded as generated. For a model, read the licence of the weights as well as of the code, and record both. A model whose weights are non-commercial, or limited by revenue, is reported and not adopted without Paul's ruling.
- The style Paul wants for music is orchestral and ambient, in the manner of the Elder Scrolls scores from Morrowind on. Prompt by traits (slow strings, harp, woodwind, low choir, sparse percussion); do not prompt with a composer's name or a track's title, and keep nothing that is recognisably an existing piece.
- The candidates below come from a web search on 2026-12-21 and are a starting list. Check what is current before choosing; this field moves quickly.

## Test A: music

**The question:** can open models give a score good enough to keep, including a main theme?

**Candidates:** ACE-Step 1.5 and its XL variants (MIT; runs in a few GB of video memory), and Stable Audio 3.0's open weights (instrumental only; read its licence terms). Add any better current model that meets the licence rule.

**What to make**, from each candidate:

- Ten tracks of two to four minutes: a main theme; wilderness by day and by night; an elven town and a dwarven hold; a dungeon; combat; and one each for corrupted, enchanted and hallowed ground.
- Three attempts at carrying one melody across tracks: the main theme's motif returning in the town track and the combat track, by whatever the model offers (a reference clip, a cover or repaint mode, a continuation).
- One layered piece: a base track and a mood layer that can be faded in over it without a clash of key or tempo.

**What to report:** for each track, whether it is worth keeping, and what is wrong where it is not (artifacts on solo instruments, a wandering structure, a muddy mix); whether any attempt carried the motif; generation time and memory on this laptop; and whether loops can be cut cleanly.

## Test B: sound effects

**The question:** which sounds should be recorded files and which generated, and does the generated part hold up?

**What to make:**

- From open-licence recordings (CC0 preferred): a stream, a river, wind in trees, wind on open ground, rain, a fire, and birdsong for two biomes. Record each file's source and licence in a manifest, as the art manifests do.
- Generated: footsteps on six grounds (grass, soil, gravel, rock, snow, wooden floor) with at least eight variations each, a door, a chest, a sword drawn and a sword struck, two spell sounds, and voices for three creatures of place.
- A small demonstration in the terrain preview or the prop room: footsteps chosen by the ground under the walking rig, and a stream heard from its ribbon, louder where its stored flow is faster, both positional.

**What to report:** which generated sounds pass beside the recordings and which do not; file sizes; and what the demonstration cost in frame time in the headset.

## Test C: voices

**The question:** can a small local model speak NPC lines with little delay while the VR viewer runs, and give a cast of 30 to 40 distinct voices?

**Candidates:** Kokoro (Apache 2.0, small, runs on the CPU) as the baseline for live speech; a larger model with a licence that allows shipping, for barks made ahead of time; and whisper.cpp for the player's speech. Piper's newer code is GPL-3, as the design notes; XTTS weights are non-commercial. Do not adopt either without Paul's ruling.

**What to make:**

- A cast sheet of 30 to 40 voices by people, sex and age, built from the model's own stock voices, blends of them and pitch and pace offsets, with a processing chain for goblins, orcs and faeries. No voice is cloned from a real person.
- Twenty lines of NPC talk spoken by six of those voices, and twenty barks from the larger model.
- A measurement with the VR viewer running at the `vr` quality level: the delay from a finished sentence of text to the first sound, on the CPU and on the GPU, and what it does to frame time. Then the same with speech-to-text in front of it.

**What to report:** how many voices sound distinct; where the voices fail (emotion, shouting, names from the world's cultures); the delays; and a recommendation for the live model and the bark model.

## Ground rules

- Branch `assets/04-audio`. Generated audio and downloaded recordings go to an archive outside the repository, as the art does (`docs/handoff-art-archives.md`); the repository gets manifests, the report and small scripts.
- The report goes to `docs/reviews/asset-audio-test.md`, with questions for Paul listed at its end and rows for them in `docs/questions-for-paul.md` through the lead.
- Stop after the report for Paul to listen, in the headset where it matters. Adopt nothing into the game before his review.
