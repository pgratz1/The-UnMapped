# Hand-off brief: the asset generation test (laptop session)

Written from the design conversation on 2026-12-02 for the Claude Code session on Paul's laptop, to run while the laptop is otherwise idle. Read `CLAUDE.md` first; it applies in full. This is a test with a report at the end. It adds no game code and changes no world byte.

## The question

The design needs towns, small cities, dungeons and interiors dense with physical objects, in a grounded, semi-realistic style (design sections 1, 7 and 9). A survey of open-licence art found plenty of ground, vegetation and building materials, and too little else in that style: free building, dungeon and prop kits are mostly stylized or low-poly, realistic props number in the dozens, and nothing covers the non-human races. Paul has decided that sourced open-licence art and AI-generated art are a lasting base beside the code generators.

This test answers one question: **can AI 3D generation on the laptop produce props good enough for the game, at an acceptable cost per accepted asset?** A second, smaller part looks at how far an existing CC0 building kit goes.

## Scope

**Part 1, AI props (the main part).** Generate the 30 props listed below, clean each up to a game-ready model, and measure the result.

**Part 2, a sourced kit (small).** Download "MedievalKit" (CC0, 101 modules, found on RenderHub) or, if its licence text does not check out, another CC0 modular building kit with PBR materials. Assemble one village house from it and judge it by the same measures. Do not build a tool for this; assemble by hand in a scene or a script.

Out of scope: characters, creatures, animation, procedural building generators, any change to `worldgen/`, `gdext/`, `game/` or the build. A procedural building against scanned materials is a later stage of its own.

## Hardware

The laptop's RTX 4090 has 16 GB of GPU memory and the machine has 96 GB of system memory. The official requirement of the main candidate is 24 GB, so expect to use its lowest resolution tier or a low-memory mode that offloads to system memory. Record what configuration actually ran, the peak GPU memory and the time per prop. If nothing runs acceptably in 16 GB, say so plainly in the report; renting a larger GPU for a comparison run is Paul's decision.

## Models and licences

Check every licence on its primary page before use and quote the sentence in the report. Search-result summaries are not evidence.

- **Main candidate: TRELLIS.2** (Microsoft, reported as MIT), image to PBR mesh. Use the official weights. Some unofficial builds bundle the RMBG-2.0 background remover, which is non-commercial: do not use those, and use a background-removal step whose licence allows commercial use.
- **Second candidate: Hunyuan3D 2.0 or 2.1** (Tencent community licence, with territory and other conditions). It may be run for comparison only. Nothing it produces is kept for the game until Paul has read the licence.
- **Concept images.** Both models take an image, so each prop first needs a concept image. Use an image model whose weights allow commercial use of outputs, and record which one. Fix one prompt style for all 30 props (plain neutral background, three-quarter view, even light, worn medieval materials, no text) and keep it constant: holding one style across many props is half of what is being tested.

The project's art policy (design section 1): CC0, CC BY or CC BY-SA for sourced art; nothing non-commercial, no-derivatives or derived from a commercial game's assets; AI-generated art is allowed. Prompts must not name a commercial game, a studio or a living artist.

## The 30 props

Tavern and home: wooden tankard, clay jug, wooden bowl, pewter plate, candlestick with candle, oil lantern, three-legged stool, bench, trestle table, bed with straw mattress, wooden chest with iron bands, barrel, crate, sack of grain, broom.

Smithy and trade: anvil, blacksmith's hammer, tongs, bellows, quenching trough, grindstone, market stall, hand cart, weighing scales.

Arms and oddments: iron sword, round wooden shield, wood axe, bound book, glass bottle, iron key.

Ten of these (tankard, jug, bowl, plate, candlestick, bottle, key, book, hammer, tongs) are small objects the player will pick up and hold in VR, so they are judged at arm's length.

## Clean-up pipeline

Script it; no hand editing of meshes, since the point is the cost at scale. Blender run headless is fine as a tool.

1. Decimate to a triangle budget: about 500 to 2,000 for small props, up to 6,000 for furniture and the stall.
2. Three levels of detail.
3. One convex collision shape, or a few for furniture.
4. Textures at 1K (2K for the largest pieces): base colour, normal in the OpenGL convention, roughness and metallic.
5. Real-world scale and a sensible origin (base centre for furniture, grip for held objects).
6. Export as glTF binary.

## Measures

For every prop, record:

- attempts made and whether one was accepted, with the reason for each rejection (wrong shape, melted detail, bad texture, broken geometry, off style);
- time: concept image, generation, clean-up;
- triangles and texture memory after clean-up;
- a screenshot in Godot at about one metre under the 3D preview's lighting, beside a Poly Haven scanned prop for reference.

For the set: the share accepted at the first attempt and within three attempts, the median time per accepted prop, and a contact sheet of all 30 for judging whether they look like one world. Paul judges the ten held objects in the headset when he is home; leave a scene ready for that.

## Where things go

- Model weights and tools: under `~/.cache/the-unmapped/tools/`. Generated images, meshes and scratch files: under `~/.cache/the-unmapped/out/asset-test/`. **Nothing generated goes into the checkout**, which is in a synced folder.
- No generated asset is committed to the repository in this test.
- Scripts: `tools/asset-test/` on the branch.
- The report: `docs/reviews/asset-generation-test.md`, with the contact sheet and a few screenshots kept small under `docs/images/`.

## Rules of the session

- Branch `assets/01-generation-test`. Do not push to `main`; tell Paul when the report is ready and the lead merges it.
- Do not edit `README.md`, `CLAUDE.md`, `docs/questions-for-paul.md`, `docs/design/design.md` or existing entries of `proposals.md`. Append one new `proposals.md` entry that summarizes the findings for the design conversation.
- Leave branch `v3d/11-terrain` and its build tree alone, and stop any batch when Paul needs the GPU for the headset test.
- The build stays offline. Downloads of weights and tools are done by hand or by a script under `tools/asset-test/`, never by CMake.

## What the report should let Paul decide

1. Whether AI generation is good enough for props, and for which kinds (small held objects, furniture, metal, cloth).
2. Whether 16 GB is enough or a larger GPU is needed.
3. What one accepted prop costs in machine time, so the cost of the thousand or so the game needs can be estimated.
4. Whether the sourced kit is usable as it is, as raw material, or not at all.
5. What to test next: buildings from a procedural generator with scanned materials, and characters.
