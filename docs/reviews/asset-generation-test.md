# Asset generation test (2026-12-02)

Brief: `docs/handoff-asset-generation-test.md`. Branch `assets/01-generation-test`. Scripts: `tools/asset-test/`. No game code, no world byte and no generated asset is in this change; images here are small copies for the record.

## Answers in short

1. **AI generation is good enough for part of the prop list.** 18 of 30 props were accepted within three attempts (60%), 11 at the first (37%), under strict judging by an agent that looked at every attempt. Simple wooden and metal objects with one clear silhouette work (tankard, bowl, plate, book, hammer, key, crate, bench, stool, barrel, sack, trough, stall, scales). Glass, thin-walled round vessels, objects with a distinct back, long flat furniture and anything the image model does not know (bellows, tongs) fail. The 18 accepted props look like one world. Paul's first look at the cleaned props: "these look great".
2. **16 GB is enough.** The lowest tier of TRELLIS.2 peaks at 4.2 to 7.5 GB on this laptop. The next tier fits for most props (up to 14.6 GB) and improves only textures. No larger GPU is needed for props.
3. **One accepted prop costs about five minutes of machine time**: 3.8 minutes of GPU time (all attempts of the set divided by the props accepted) and under a minute of clean-up. A thousand accepted props would be about 85 hours of this laptop. The machine is not the cost; judging each attempt and rewording prompts for the 40% that fail is.
4. **The sourced kit (MedievalKit, CC0) is usable as raw material, not as it is.** Paul: "a bit plain but fine as a starter ... as is it is too basic".
5. **Two licence points needed Paul's ruling; he accepted both on 2026-12-02 for a non-commercial project**: nvdiffrast (evaluation use only) is in TRELLIS.2's export path, and the image encoder is under Meta's DINOv3 License. See "Licences".

## Part 1: AI props

### What ran

| Step | Tool | Configuration |
| --- | --- | --- |
| Concept image | FLUX.2 klein 4B (Apache-2.0) | 1024 by 1024, one fixed prompt template, seed 1001 upward; 9 s and 8.0 GB peak per image |
| Background removal | BiRefNet (MIT) | run as its own step; the RGBA image makes TRELLIS.2 skip its own remover |
| Image to mesh | TRELLIS.2-4B, official code (commit 75fbf01) and weights | tier `512`, the pipeline's own low-memory mode (each model on the GPU only while it runs), seed 42 upward; export with the web demo's defaults (remesh, 500k faces, 2048 textures) |
| Clean-up | Blender 4.5 headless, `cleanup.py` | see "Clean-up pipeline" |
| Views | Godot 4.7.2, scenes only, the 3D preview's sun, sky and tonemap | one frame per camera on the virtual display |

Z-Image-Turbo (Apache-2.0) was tried beside FLUX.2 klein on two props: 18.5 s and 12.3 GB per image, and brighter, more modern-looking metal. Klein was chosen. Hunyuan3D was not installed (its licence is quoted below).

The environment builds without root (`setup_env.sh`: micromamba, CUDA toolkit 12.4 and GCC 13 from conda, torch 2.6); the first build took 1 h 22 min. Tools and weights take 94 GB, of which Z-Image-Turbo is 31 GB and can be deleted.

### Results

![All 30 props raw from the generator, with verdicts](../images/asset-test-raw-contact.jpg)

Raw output, best attempt of each prop. Red labels were not accepted within three attempts.

| Measure | Value |
| --- | --- |
| Accepted at the first attempt | 11 of 30 (37%) |
| Accepted within three attempts | 18 of 30 (60%) |
| Attempts in all | 63, in 68 minutes of GPU time |
| Median time per accepted prop, its failed attempts included | 73 s (concept, background removal, generation, export; model loading of about 50 s per process not included) |
| Generation at tier 512 | 10 to 60 s; export 13 to 130 s |
| Peak GPU memory at tier 512 | 4.2 to 7.5 GB (whole device) |

| Kind (a prop may be in several) | Props | First attempt | Within three |
| --- | --- | --- | --- |
| Small held objects | 10 | 5 | 6 |
| Furniture | 10 | 4 | 6 |
| Metal | 10 | 3 | 7 |
| Cloth or soft | 5 | 2 | 3 |
| Thin or complex | 12 | 2 | 7 |

Not accepted: clay jug, candlestick, trestle table, bed, chest, anvil, tongs, bellows, grindstone, hand cart, round shield, glass bottle.

The verdicts are an agent's, from the concept image and four views of the raw mesh. They are strict: several rejected props look fine from the front (chest, bottle, candlestick) and failed on the back. Paul may judge some more kindly. The per-attempt notes are in `gen/summary.txt` and `gen/results.json` under `~/.cache/the-unmapped/out/asset-test/`.

### Why attempts failed (45 rejections)

| Reason | Count | What happened |
| --- | --- | --- |
| Bad concept image | 18 | The image model draws the common or nearby object: bellows became a bell, the lantern a kerosene hurricane lamp, the three-legged stool got four legs, the hand cart became a four-wheeled wagon, the bed a square knee-high frame. A new seed rarely helped. Rewording the subject fixed the lantern, sword, grindstone and candle images; not the bellows, tongs or bed. |
| Broken geometry | 11 | TRELLIS.2 invents or mirrors what the image does not show: a second spout on the jug, the chest's hasp repeated on the back in all three seeds, a third wheel on the cart, the shield's boss mirrored to the back, holes through the barrel. |
| Bad texture | 9 | Lighting baked into the colour: a hard diagonal light and dark seam on smooth round bodies (jug, candlestick), glass reflections painted on as blotches. Glass is always opaque; the export has no transmission. |
| Wrong shape | 4 | The trestle table came out at coffee-table height in all three seeds. |
| Melted detail | 2 | Broom twigs fused, grindstone hub melted. |
| Off style | 1 | A bed that read as a modern platform bed. |

So the two models fail in different places. About 40% of rejections are the image model's; a better concept step (reference photographs, an image model that follows unusual subjects, or several views) is the cheapest improvement. The invented back sides are TRELLIS.2's and would need a second view as input.

### Tier 1024 on the ten held props

One attempt each with the same concept and seed. Four were better (book, plate, bowl, bottle; the bottle would pass), five the same, and the jug ran out of memory in mesh extraction every time. Shape never changed; only surface and texture did, and mostly by less baked-in lighting. Cost: generation 2 to 6 times longer and a peak of 4.2 to 14.6 GB. After clean-up to 2,000 triangles the shapes are identical and only the textures differ.

![Held props, tier 512 against 1024 after clean-up](../images/asset-test-held-512-vs-1024.jpg)

The 1024 export needed three changes to run in 16 GB: the models leave the GPU before export, the export retries with a smaller mesh on out-of-memory, and each prop runs in its own process (one out-of-memory error left the GPU context unusable for the next prop).

### Clean-up pipeline

`cleanup.py`, headless Blender, no hand editing. Raw meshes are 470k to 500k triangles with 2048 textures in a unit cube.

| Step | Method |
| --- | --- |
| Scale and origin | Scaled to the size in `props.toml`. Origin at the base centre for furniture, at the grip for the ten held props (a hint per prop: handle, rim, stem, neck, bow). |
| Orientation | Tools drawn lying or leaning (broom, axe, sword, key, hammer, tongs) are turned so the long axis is along +X and rolled to the pose they rest in on a table. |
| Decimation | A voxel remesh first, since Blender's decimation stalls at about 21k triangles on the raw non-manifold mesh; cavity shells are removed and the inner walls of vessels pushed inward so thin walls do not cross. Then collapse to the budget: 2,000 for held props, 1,800 for other small props, 4,500 for furniture. |
| Textures | New UVs and a bake from the raw mesh by nearest-surface transfer (a ray bake smeared the body's colour onto handles): base colour, normal in the OpenGL convention, roughness and metallic. 1K; the lowest level has its own quarter-size set. |
| Levels of detail | Three: the budget, 50% and 20%. One GLB per prop with nodes `<prop>_LOD0/1/2`; a small scene per prop sets Godot's visibility ranges, and Godot's own LOD generation is switched off. |
| Collision | One convex hull, or up to six for furniture by axis cuts (table six, stool five), named so Godot imports them as static shapes. |

| Median over the 30 props | Value |
| --- | --- |
| Triangles, levels 0 / 1 / 2 | 2,000 / 1,018 / 723 |
| Texture memory, uncompressed RGBA8 with mipmaps | 17.0 MiB |
| Texture memory, block-compressed (estimate, not measured in Godot) | 2.83 MiB |
| Collision hulls | 1 |
| Clean-up time | 52 s on the CPU |

All 30 props and the ten 1024 variants went through with no failure: 390 s for 42 outputs with eight jobs, and 205 s for 125 Godot captures.

![All 30 props after clean-up, in Godot at 1 m beside a Poly Haven scan](../images/asset-test-contact-all.jpg)

In every tile the generated prop is on the left. The references on the right are four Poly Haven scans (wine barrel, wooden crate, jug, wooden bowl), CC0. Small props use a 30 degree field of view at the true 1 m distance.

![The ten held props at 0.5 m](../images/asset-test-contact-held.jpg)

| Best (book) | Typical (barrel) | Fault (tongs) |
| --- | --- | --- |
| ![](../images/asset-test-shot-best.jpg) | ![](../images/asset-test-shot-typical.jpg) | ![](../images/asset-test-shot-fault.jpg) |

What clean-up loses: fine relief lives only in the normal map and textures are a little softer; silhouettes, hoops, rivets and handles survive. Round held props hold their silhouette at arm's length with 2,000 triangles; 3,500 was only slightly better.

Open faults of the clean-up:

- The lantern's pierced body does not decimate below about 5,300 triangles (budget 1,800). The scales and the broom stall slightly over budget at the lower levels.
- The jug's lower levels show one or two dark spots where the thin walls cross.
- Glass is opaque (from the generator).
- The compressed texture size is an estimate.

### For the headset

`~/.cache/the-unmapped/out/asset-test/godot/held_objects.tscn` holds the ten cleaned held props at their grip origins on a table-height surface, under the preview's lighting. It is a scene only. Viewing it in the headset needs OpenXR start-up code, which is C++ in this project and outside this test; the simplest route is to load it from the V3D-11 VR viewer once that is merged. Picking the props up needs a grab component.

### Paul's headset verdict (2026-12-02)

Paul looked at and handled all 30 props, their variants and the four references in the headset, in the prop room of V3D-11a (branch `v3d/11a-prop-room`; about seven minutes, 53 grabs, 87.5 frames per second on average).

- "Almost all of the props looked great."
- The exceptions he named: the broom, the hand cart (three wheels) and the bed. The broom was one this report accepted; the cart and the bed it rejected.
- Some props rejected here are usable in his view; he named the glass bottle in both versions.
- Texture faults such as the clay jug's are visible but "not really that distracting in practice".

So the acceptance rule used in this report, judged from close still images, was stricter than the headset needs, and the 60% acceptance rate understates what is usable. Faults of shape (a wrong wheel count, a wrong silhouette) still matter; faults of texture at the scale of a seam or a patch matter much less at arm's length. Paul then ruled on the rest of this report's rejects: he rejects the anvil and the bellows and accepts the clay jug, candlestick, trestle table, chest, tongs, grindstone, round shield and glass bottle.

**Paul's count: 25 of 30 usable (83%)**, against 18 of 30 (60%) by this report's rule. Rejected by Paul: broom, hand cart, bed, anvil, bellows. The attempts and times of "Results" are unchanged; the eight props he added are judged on the last attempt made for each, so with his rule fewer attempts would have been spent.

## Part 2: the sourced kit

MedievalKit 5.1.1 (Blender edition, downloaded by Paul from RenderHub). The listing's licence box names RenderHub's "Extended Use License" beside "CC0 1.0" in the title; the download settles it: `LICENSE.txt` is the CC0 1.0 text and the readme says "You may use, modify and redistribute the assets, including in commercial projects." Materials are traced to ambientCG (CC0) in `CREDITS.md`. The listing marks the kit "Made With AI: Yes".

The file was written by Blender 5.2 and opened in 4.5 with almost no loss: all 106 static modules match the kit's published triangle counts, and only about 300 long names in the animated assemblies were truncated.

A script (`tools/asset-test/kit/`) assembled a two-storey timber house (105 modules, 8 m by 6 m) and, from the same functions with other parameters, a stone cottage (44 modules). It took about 35 minutes to write.

| | House | Cottage | Kit's example townhouse |
| --- | --- | --- | --- |
| Triangles as shipped | 634k | 612k | 406k |
| Triangles without the bevel modifiers | 85k | 76k | 71k |
| Draw calls / materials | 370 / 20 | 166 / 20 | 336 / 27 |
| Textures (all 1K) | 32 | 32 | 42 |
| Texture memory, uncompressed / compressed estimate | 171 / 27 MiB | 171 / 27 MiB | 212 / 33 MiB |

| House from 12 m | Door from 1.5 m | Cottage |
| --- | --- | --- |
| ![](../images/asset-test-kit-house.jpg) | ![](../images/asset-test-kit-door.jpg) | ![](../images/asset-test-kit-cottage.jpg) |

- **Too heavy as shipped.** One 2 m roof section is 38,500 triangles, every tile a bevelled solid. Only the example townhouse has levels of detail (406k, 247k, 24k).
- **Shells only.** Plain inner wall faces and a floor module; no interior doors, wooden stair, hearth or furniture.
- **Little variety.** Every pitched roof spans 6 m, so every house is 6 m deep. No thatch, no variants for other races.
- **Scale is right.** Storeys 2.6 m, timber doors 2.1 m, normal maps in the OpenGL convention, collision boxes per module.
- **Look.** Timber is good but clean and new; the stone is procedural and uniform, below the scanned-material target.
- **Glass** uses a transmission feature Godot ignores; the export script makes it semi-transparent.

Verdict: raw material. It gives a correct modular grammar and collision for free; it needs lighter roofs, levels of detail, scanned materials with wear, more roof spans and interiors before it carries a village.

## Licences

Each was read on its primary page; the full table with versions is in `bringup/notes.md` under the output folder.

| Item | Licence | Deciding sentence |
| --- | --- | --- |
| TRELLIS.2 code | MIT | "Permission is hereby granted, free of charge, to any person obtaining a copy of this software ... to deal in the Software without restriction" (github.com/microsoft/TRELLIS.2, LICENSE) |
| TRELLIS.2-4B weights | MIT | "This model is released under the MIT License." (huggingface.co/microsoft/TRELLIS.2-4B) |
| BiRefNet | MIT | "MIT License Copyright (c) 2024 ZhengPeng" (github.com/ZhengPeng7/BiRefNet, LICENSE) |
| FLUX.2 klein 4B | Apache-2.0 | "Open weights available for commercial use under the Apache 2.0 license." (huggingface.co/black-forest-labs/FLUX.2-klein-4B) |
| DINOv3 ViT-L/16 (image encoder TRELLIS.2 needs) | DINOv3 License | "You are granted a non-exclusive, worldwide, non-transferable and royalty-free limited license ... to use, reproduce, distribute, copy, create derivative works of, and make modifications to the DINO Materials." It bars uses "subject to the International Traffic in Arms Regulations (ITAR) or end uses prohibited by Trade Controls, including those related to military or warfare purposes". |
| nvdiffrast (TRELLIS.2's texture bake at export) | NVIDIA Source Code License | "The Work and any derivative works thereof only may be used or intended for use non-commercially. ... 'non-commercially' means for research or evaluation purposes only." |
| RMBG-2.0 | non-commercial, gated | Named by the official `pipeline.json` (`"model_name": "briaai/RMBG-2.0"`), so the official build is affected too, not only unofficial ones. Not downloaded; BiRefNet replaces it. |
| Hunyuan3D 2.1 (not installed) | Tencent community licence | "THIS LICENSE AGREEMENT DOES NOT APPLY IN THE EUROPEAN UNION, UNITED KINGDOM AND SOUTH KOREA"; outputs may not be used or displayed outside the territory, nor used "to improve any other AI model". |
| Poly Haven references | CC0 | "Our assets are all licensed as CC0" (polyhaven.com/license) |

Open points for Paul:

1. **nvdiffrast.** This test is an evaluation, which its licence allows. Props for the game need either another baker in the export step (the voxel attributes can be baked in Blender, which the clean-up already does from the raw mesh) or Paul's reading of the licence. Until then nothing generated here is kept.
   **Paul's ruling, 2026-12-02: accepted.** The project is academic research and a learning exercise with no financial gain intended, which he reads as inside "research or evaluation purposes". The ruling rests on that: if the game were ever sold or otherwise used commercially, props exported through nvdiffrast would have to be re-exported with another baker first.
2. **DINOv3.** Meta's own download is gated behind a form. The test used the same weights from the ungated `timm` copy, redistributed under the DINOv3 License as that licence allows. Paul should confirm he accepts that licence and that copy.
   **Paul's ruling, 2026-12-02: accepted**, both the licence and the `timm` copy.
3. **Hunyuan3D** is excluded for a game sold in the EU and the UK, as its licence reads.

## What to test next

1. **The concept step.** It causes 40% of the failures. Try reference photographs of real objects (museum pieces, CC0) as the input image, and an image-edit pass to hold the style; try two views to stop invented back sides.
2. **A baker without nvdiffrast**, no longer needed after Paul's ruling unless the project turns commercial.
3. **Buildings from a generator over the kit's grammar** with scanned materials and wear, parameters for footprint, storeys, timber pattern and openings, lighter roofs and levels of detail. Paul suggested varying textures and assembly algorithmically; the house and cottage here already come from one set of functions.
4. **Interiors**: the kit has none, and the accepted props (table apart) are the start of a furniture set.
5. **Characters**: untested here.
6. **The headset check** of the ten held props.
