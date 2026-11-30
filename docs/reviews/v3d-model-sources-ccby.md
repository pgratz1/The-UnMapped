# Vegetation sources under CC BY and CC BY-SA (researched 2026-11-29)

Extends `v3d-model-sources.md` (CC0 only); nothing from that file is repeated except where its status changes.
Nothing was downloaded. 50 requests were used: 39 to Sketchfab's public search and model API, 1 OpenGameArt page,
10 web searches. Style was judged from titles, descriptions and counts only: **no preview image was seen**, so
every "fit" entry needs a look at the page before anything is taken.

"Verified" column: **record** = the model's own API record was read, with licence name, terms and deed URL;
**label** = the licence label "CC Attribution" was read in the site's API listing for that model (the same
field, without the deed URL); **page** = the asset page was read; **no** = search-engine summary only.
The Sketchfab record wording for CC BY is, in full: "Creative Commons Attribution" / "Author must be credited.
Commercial use is allowed." / `http://creativecommons.org/licenses/by/4.0/`. Tables quote it as "CC BY 4.0 (std)".

Attribution: CC BY 4.0 asks for the creator's name, a licence notice with its link, a link to the source and a
note that the work was changed. The line used below as "std line" is:
`"<title>" (<URL>) by <author> is licensed under CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/). Modified.`
Formats: Sketchfab serves every downloadable model as glTF, GLB and USDZ conversions plus the author's upload;
the upload format is given only where the description states it.

## Summary and recommended set

**Core: LOLIPOP (`lolipop_1707`) on Sketchfab.** One author, one consistent realistic game style, all CC BY 4.0,
all with LODs and billboards, shared bark and branch atlases with normal, MRAO and subsurface maps, vertex-colour
AO and wind gradient, published 2024 to 2026. It gives:

- Trees, 5 genera: oak (17 variants, 5 season atlases), maple (12), silver birch (5), pine (15), fir.
- Shrubs: bush pack (15), lilac (12, of which 6 bushes and 3 saplings), ivy (12), shrub tiles.
- Ground plants: two grass packs, undergrowth (plantain, dandelion, prickly lettuce), clover, daisy, snowdrop,
  broadleaf plants.

That meets the ground-plant target (4) alone and gives 5 of 8 tree genera and 2 to 3 of 5 shrubs.

**To reach 8 tree species and 5 shrubs, two options, both with a caveat the owner must rule on:**

1. `deni_spa` "Gravel Rally tree pack" (CC BY 4.0, 27 trees and shrubs, 2k to 24k triangles, three seasons):
   adds beech, hornbeam, Scots pine, Lombardy poplar, weeping willow, juniper, walnut, plane, and the shrubs
   hazel, broom, bramble, thicket, scrub, plus bare oak and dead pine. **Caveat:** its description says "Grown by
   the game's procedural generator, AI-generated under direction of Deni". The terms are clear and explicit, and
   the bark is Poly Haven CC0, so it is not in the rejected class as written, but it is AI-assisted. A second
   style beside LOLIPOP's.
2. `evolveduk` (CC BY 4.0, single trees of 4k to 9k triangles: oak, beech, birch, willow, spruce, fir, pine,
   "old/dead tree", fern, daisy). **Caveat:** every one is "made in tree it", so leaf and bark textures are
   probably Tree It's bundled ones, whose terms the earlier search could not establish. No LODs stated.

Dead trees and stumps: Quadra3D "Dead Trees Demo" (40 dead trees), Yag1z "3 English Oak Set" (dead fantasy
oaks, 8k to 10k each), thats_cool_jack "Scanned Stump Collection" (about 1k each).

**Still missing, to be generated or built from cards:** alder, ash, lime (only a 35k-triangle linden pack found),
larch, yew, spruce in the core style; hawthorn (one unverified one-off), gorse, heather (nothing found); tall
grass and reeds (one small reed pack); ferns in the core style (one-offs only); realistic low-poly mushrooms
(only raw scans of 130k to 300k faces); wildflowers beyond daisy and snowdrop; cliffs beyond one scanned rock.
No OGA-BY asset, no realistic CC BY pack on itch.io, Blend Swap or GitHub, and no institutional collection of
usable plant meshes was found.

**Share-alike note.** Only two CC BY-SA items are worth having (OpenGameArt oak, cut-out plant textures). Under
BY-SA the adapted asset files must stay BY-SA; keep them in their own directory with a licence file so that the
MIT terms of the code and the terms of the assets are not mixed.

## 1. Trees

| Name | Author | URL | Species | Triangles, LODs | Formats, textures | Licence | Verified | Attribution | Fit |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Oak trees pack (17var, LODs, seasons, gameready) | LOLIPOP (lolipop_1707) | https://sketchfab.com/3d-models/oak-trees-pack-17var-lods-seasons-gameready-a5e4e64f9f1d4089bdcc6170a9333393 | Oak, 17 variants from sapling to large | LOD0: large 19k to 24k ("double 37k"), big about 10k, medium about 6k, small 1.2k, sapling 170; LODs and billboards; 409,422 in the whole file | Bark 1024x2048, branch atlas 4096 in 5 season sets, billboards 256 to 1024. "Sketchfab deletes unused textures from file": the season and MRAO sets are on the author's file-sharing folder, whose terms are not separately stated | CC BY 4.0 (std) | record | std line | Very good by description; large trees slightly over 20k |
| Maple trees pack (lowpoly, game ready, LODs) | LOLIPOP | https://sketchfab.com/3d-models/b5d2833c258f4054a01ee2b4ef85adf0 | Maple, 12 models: large 17 to 20 m, medium, small, sapling | LODs and billboards; 152,260 in the file | Shared 2048 bark and 2048 branch atlas; billboards 1024 | "CC Attribution" | label | std line | Very good by description |
| Five Birch trees pack (lowpoly, LODs) | LOLIPOP | https://sketchfab.com/3d-models/08fe5117138e4fdaa7ca440ef1201e07 | Silver birch, 5 trees | LOD1 about 9,500, 7,600, 14,600, 20,600, 14,100; LOD2 about 60%, LOD3 about 30% | Two shared 4k sets: bark; branch atlas with colour, normal, translucency | "CC Attribution" | label | std line | Very good by description |
| Pine trees pack (lowpoly, game ready, LODs) | LOLIPOP | https://sketchfab.com/3d-models/pine-trees-pack-lowpoly-game-ready-lods-e1e9c07b8e2e445c943fec660beefba2 | Pine, 15 models, large to sapling | LODs and billboards; 127,813 in the file; per-tree counts in the description, not read in full | Bark 1024x2048, needle clusters 2k with opacity and SSS, billboards 512 to 1k | "CC Attribution" | label | std line | Very good ("Realistic gameready pine") |
| Realistic fir trees pack (LODS, gameready) | LOLIPOP | https://sketchfab.com/3d-models/f58e8b6d733e4b0586e5b7db847b89e7 | Fir, large, medium, small; more variants added 2026-09 | LODs with billboard LOD3; 110,986 in the file | Bark 1024x2048, branch atlas 4k, with MRAO and subsurface | "CC Attribution" | label | std line | Very good by description |
| Gravel Rally tree pack (27 trees, 3 seasons) | deni_spa | https://sketchfab.com/3d-models/gravel-rally-tree-pack-27-trees-3-seasons-65da19fc1a4449a988f8dbaf2513ae59 | Scots pine, plantation pine, Austrian black pine, juniper, cypress; oak, beech, hornbeam, walnut, fruit tree, plane, birch, black locust, Lombardy poplar, weeping willow; young tree, hazel, shrub, thicket, scrub, broom, bramble; bare oak, bare locust, dead pine | "2k-24k triangles per tree"; no LODs stated; 412,254 in the file | "alpha-masked leaf and needle cards"; "Bark: Poly Haven scans (CC0)" | CC BY 4.0 (std); description: "CC BY 4.0: free for any project, including commercial, with credit to \"Deni S., Gravel Rally tree pack\" and a link to this model" | record | `Deni S., Gravel Rally tree pack (<URL>), CC BY 4.0. Modified.` | Widest species list found. **AI-assisted** ("AI-generated under direction of Deni"); made for a browser rally game, so close-up quality is unknown. Published 2026-11-21 |
| Oak, Beech, Birch, Willow, Spruce, Fir, Pine, Old tree, Maple | evolveduk | https://sketchfab.com/evolveduk (oak: https://sketchfab.com/3d-models/6468dd4d3eb240ef902b9057d9913606) | One tree each | Oak 8,364; beech 6,577; birch 7,413; willow 9,082; spruce 7,822; fir 4,455; pine 5,627; old/dead tree 8,107; maple 22,577; no LODs | "made in tree it"; texture source not stated | "CC Attribution" | label | std line, per model | Right budget and species, one style. **Texture provenance unclear** (Tree It library). Four other models by this author are "Free Standard": rejected |
| Coniferous Forest Assets Pack | Dari (dariiiii) | https://sketchfab.com/3d-models/coniferous-forest-assets-pack-240ce9cf0ad3474f809a59f9446e63cd | Conifers and forest "entities" | "Around 7k tris per tree. Fairly game ready"; 58,390 in the file | Not stated | CC BY 4.0 (std) | record | std line | Unknown style; look first |
| Various Forest Assets Pack | Dari (dariiiii) | https://sketchfab.com/3d-models/various-forest-assets-pack-cf138b8eb2d340cda643ed59f824989c | "birch, oak and maple, as well as fruit trees like apple, cherry and plum", shrubs, saplings | 130,495 in the file | Not stated | CC BY 4.0 (std) | record | std line | Unknown style; pairs with the pack above |
| Realistic Trees Collection | Jungle Jim (jungle_jim) | https://sketchfab.com/3d-models/realistic-trees-collection-fe67c886eebf4bcb988d7c45e69995ad | "7 different realistic trees from small to large"; species not named | 127,660 in the file, about 18k a tree; no LODs stated | Not stated | CC BY 4.0 (std) | record | std line | Promising by title; species unknown |
| 4 Linden Trees Pack (medium-Poly); Linden Tree (high-Poly) | Sereib | https://sketchfab.com/Sereib (ids b497c5f3..., 7c2db912...) | Linden (lime) | 139,971 for four (about 35k each); 132,305 for the single | Not read | "CC Attribution" | label | std line | The only lime found; needs reduction |
| Conifer (medium-Poly); Conifer Tree (high-Poly) | Sereib | https://sketchfab.com/3d-models/38fb9cc46832422fb9bded278134ad83 | Conifer (species not named) | 7,709; 42,831 | Not read | "CC Attribution" | label | std line | Medium one fits the budget |
| 4 / 16 / 64 Dead Fir Trees Pack | Sereib | https://sketchfab.com/3d-models/e844586b21d04da9a7bfded2e1b55a10 | Dead firs | 123,348 for 4; 495,008 for 16; 635,125 for 64 (about 10k each) | Not read | "CC Attribution" | label | std line | Good dead-conifer source; one author, many variants |
| Dead Trees Demo | Quadra3D | https://sketchfab.com/3d-models/dead-trees-demo-9bdd36641ef541adb51f0d01ddb07b2c | "40 game-ready detailed models of Dead Trees" | 232,924 in the file, about 5.8k each | BLEND, FBX, OBJ; 3 PBR materials, 2K textures | CC BY 4.0 (std) | record | std line | Good for standing dead trees. Named "Demo": may be a sample of a paid set, but the record is CC BY |
| 3 English Oak Set (Quercus Robur) | Yag1z | https://sketchfab.com/3d-models/3-english-oak-set-quercus-robur-updated-750fac732a8c453e9dd748f1396275fa | English oak, "dead fantasy style" | "Each tree has about 8-10k tris"; 28,379 in the file | DDS textures (BC3 branches, BC1 trunk), specular in normal alpha | CC BY 4.0 (std) | record | std line | Good for gnarled or dead oaks; dark look suits |
| Mid Poly Dead Pine Tree | sujirour | https://sketchfab.com/3d-models/84b73e8b6efb4ca7b47409c89689927a | Dead pine | 6,329 | Not read | "CC Attribution" | label | std line | One-off |
| Hawthorn Tree | rhcreations | https://sketchfab.com/3d-models/32f484d39fe849f9b29f381f257ae25d | Hawthorn | 10,142 | Not read | "CC Attribution" | label | std line | One-off, style unknown; the only hawthorn |
| Oak tree | lauris71 | https://opengameart.org/content/oak-tree | Oak ("quercus_A") | "LOD0: 4407 vertices, 2791 faces LOD1: 645 vertices, 442 faces LOD2: 21 vertices, 7 faces"; trunk collision mesh | Blender 2.60 source, `quercus_A_packed_v1_0.zip`; "LOD1 and LOD2 use separate texture (prerendered branches and foliage)" | Labels "CC-BY-SA 3.0", "GPL 3.0" | page | `"Oak tree" by lauris71 (https://opengameart.org/content/oak-tree), CC BY-SA 3.0. Modified; this version is also CC BY-SA 3.0.` | Dated (about 2011), thin; of interest for its LOD scheme only |
| Trees pack | Zsky | https://opengameart.org/content/trees-pack | "5 unique trees" | Not stated | Not stated | Summary: "CC-BY 4.0" | no | Not established | Probably stylised; check |

## 2. Shrubs and ground plants

| Name | Author | URL | Species | Triangles, LODs | Formats, textures | Licence | Verified | Attribution | Fit |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Bush models pack (gameready, LODs) | LOLIPOP | https://sketchfab.com/3d-models/bush-models-pack-gameready-lods-f2d9ffd3e6a94cf0b9464ccd66a4c2f8 | Generic broadleaf bush, 15 variants (5 large, 5 medium, 5 small) | "The average number of tris is 2k, 500, and 200 for LOD0"; LODs and billboards | 1k branch set, 1024x128 bark; colour with alpha, normal, MRAO, subsurface | "CC Attribution" | label | std line | Very good; stands in for hazel or hawthorn thicket |
| Lilac bush pack (12 vars, LODs, game ready) | LOLIPOP | https://sketchfab.com/3d-models/10312697ec994fc99355cb94f1963a2e | Lilac: 3 small trees, 3 big bushes, 3 small bushes, 3 saplings | LODs and billboards; 63,254 in the file | Bark 256x2048, branches 2048 with opacity and translucency | "CC Attribution" | label | std line | Good; a garden species, but passes for a flowering shrub |
| Ivy pack (12 variations, lowpoly, LODs) | LOLIPOP | https://sketchfab.com/3d-models/0c80d67aa8fb4688bd1187518e4cc686 | Ivy | LODs; 154,662 in the file | Leaf and stem sets at 2048, 1024 and 512 | "CC Attribution" | label | std line | Good for trunks, ruins and cliffs |
| Shrub tiles pack (3 vars, seamless) | LOLIPOP | https://sketchfab.com/3d-models/shrub-tiles-pack-3-vars-seamless-ce2fce219f634f328abc6280b2409613 | Shrub foliage | 28,083 in the file | 3 seamless 2K shrub textures plus "three separate sets of individual branch and leaf assets" | "CC Attribution" | label | std line | Also an atlas source (table 4) |
| Grass pack (lowpoly, game-ready) | LOLIPOP | https://sketchfab.com/3d-models/422f42f618d342c6958b02613dc57403 | Grass: 9 small (fresh, yellowed, dried), 6 tall | Small 21 to 34, tall 54 to 74 and 20 to 28 | Small 1024, tall 2048; colour with opacity, MRAO, normal | "CC Attribution" | label | std line | Very good; the tall set covers part of "tall grasses" |
| Grass (pack of 9 vars, lowpoly, game ready) | LOLIPOP | https://sketchfab.com/3d-models/0561204a1fa14c17939300ee1108948b | Grass, 9 variants, 19 to 35 cm | 6 to 18 | 1k set | "CC Attribution" | label | std line | Simpler, older set |
| Undergrowth pack (lowpoly, game-ready) | LOLIPOP | https://sketchfab.com/3d-models/c98b4c1a15aa447a97cb76df127c1c78 | Plantain, dandelion, prickly lettuce; 5 each | 36 to 82 | 256 to 512 per plant | "CC Attribution" | label | std line | Very good ground cover |
| Clover (game ready, lowpoly) | LOLIPOP | https://sketchfab.com/3d-models/4f637654bdea448caa3e9503caca338d | Clover, 3 flowering, 3 plain | 130 to 280, LOD1 10 to 30 | One 1K set with subsurface | "CC Attribution" | label | std line | Good |
| Daisy models pack (realistic, optimized) | LOLIPOP | https://sketchfab.com/3d-models/0748471f99f2416a8b66b522c293720f | Daisy, 9 models, 50 to 70 cm | 3 LODs; 17,814 in the file | 512x256 atlas, 512 billboards | "CC Attribution" | label | std line | Good |
| Snowdrop pack (lowpoly, gameready, LOD) | LOLIPOP | https://sketchfab.com/3d-models/14890248c9374b569a7bc0d497ccdbe0 | Galanthus nivalis, 6 single, 6 groups | LODs; 8,008 in the file | 256 to 2048 | "CC Attribution" | label | std line | Good; seasonal |
| Broadleaf plants pack (gameready, LODs) | LOLIPOP | https://sketchfab.com/3d-models/broadleaf-plants-pack-gameready-lods-67ec484b217647a8b7ba2994fbe2283c | Broadleaf herb, 5 variants | 200 to 300, LODs, billboards | 1k set | "CC Attribution" | label | std line | Good (dock or burdock stand-in) |
| Reed Plants Pack | Nicholas-3D (Nicholas01) | https://sketchfab.com/3d-models/reed-plants-pack-bc77ea5218e44f2dbc23b2a4aef0c898 | Reed, 4 plants | 1,619 in the file | "with Textures", opacity mask | CC BY 4.0 (std) | record | std line | The only reed pack; one-off |
| Realistic HD Common polypody fern, Male fern, Black spruce, Rosemary willow and others | PlantCatalog | https://sketchfab.com/PlantCatalog | Many named species, numbered variants | Varies widely: polypody 1,248 to 23,538; male fern 126,070; black spruce 119,915; rosemary willow 66,062 | Not read | "CC Attribution" | label | std line, per model | Named real species, but mostly render-weight and largely exotic (palms, cacti). The low polypody variants are usable; the account looks like samples of a commercial plant library, so check each page |
| Realistic Beech Fern Plant | 3d-artist-shop | https://sketchfab.com/3d-models/adf1e8832cf74a8a94c98792fa1d9088 | Beech fern | 718 | Not read | "CC Attribution" | label | std line | One-off; promising count |
| fern grass 02 | POLYSCAN3D | https://sketchfab.com/3d-models/93d1f6a261e24b8394d0ea41cf985ef9 | Fern | 2,128 | Not read | "CC Attribution" | label | std line | One-off |
| Fern; Daisy | evolveduk | https://sketchfab.com/3d-models/38531afd86434987b1a0bf5968fe001f | Fern; daisy | 560; 578 | "made in treeit" | "CC Attribution" | label | std line | Same texture caveat as the author's trees |
| Free Fern Plant | (see earlier file) | https://opengameart.org/content/free-fern-plant | Fern | Not stated | Not stated | Labels "CC-BY 4.0", "CC-BY 3.0" (earlier run) | page (earlier) | Author name not recorded: read the page | Now acceptable |
| Hazel, broom, bramble, thicket, scrub | deni_spa | (the Gravel Rally pack of table 1) | as named | within 2k to 24k | as table 1 | CC BY 4.0 | record | as table 1 | The only named hazel, broom and bramble; AI-assisted caveat |

## 3. Rocks, logs and stumps

| Name | Author | URL | Contents | Triangles, LODs | Formats, textures | Licence | Verified | Attribution | Fit |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Scanned Stump Collection | That's Cool Jack (thats_cool_jack) | https://sketchfab.com/3d-models/scanned-stump-collection-56d6e23ecef141ba9e48b0d4a8dd3eea | "some photoscanned stumps" | "about 1k poly each"; 3,802 in the file | "4k textures and normals" | CC BY 4.0 (std) | record | std line | Very good |
| beach rock collection 1 to 4 | thats_cool_jack | https://sketchfab.com/3d-models/4621f4cdb5504affb46140242ff2e6f5 (1; also 02e37b21..., 1aa27a7d..., 2c383087...) | Scanned rock sets | 8,429; 4,167; 3,650; 4,602 per file | Not read | "CC Attribution" | label | std line | Good; same author and method as the stumps. Beach-worn shapes |
| Rocks Set Stone Collection Scan; Rock Stone Scan Lowpoly Processed Mossy Forest | perz_scans | https://sketchfab.com/3d-models/b45a40fd145c4b9ba7bc5351d344db17 ; https://sketchfab.com/3d-models/6c9fef9d87ae448a9ed1a614a3691c6d | Scanned stones; a mossy forest rock | 5,974; 11,837 | Not read | "CC Attribution" | label | std line | Good; the mossy rock suits woodland |
| Alaskan CliffRock 6 PBR game ready LODs Free | Titaniumwhitefx | https://sketchfab.com/3d-models/alaskan-cliffrock-6-pbr-game-ready-lods-free-e52f9171a3c84559aa5ebb6b070e4523 | One scanned cliff rock | "6 LODs (6700 - 173 vertices)", each with baked textures | FBX LOD group, triangulated and quad OBJ | CC BY 4.0 (std) | record | std line | Very good. The title's "6" suggests a series; the rest was not listed |
| Medium sized Rock for Game Engines | ChrisRE | https://sketchfab.com/3d-models/54cef4772d2a442680d5f18dcb2f93e7 | One rock | 998 | Not read | "CC Attribution" | label | std line | One-off |
| Tree Stump (Gameready); Wood Log Photoscan (gameready / low poly) | rileylane | https://sketchfab.com/3d-models/e29bbc39a9cf437db184744fdd8efdad ; https://sketchfab.com/3d-models/0c8334d9a0fa4eed8a1c8f9891f132af | Stump; scanned log | 1,891; 3,952 | Not read | "CC Attribution" | label | std line | Good; a pair by one author |
| Fallen Spruce Tree | kj3987 | https://sketchfab.com/3d-models/8b1b542d948c418fa78b723040dc7b2d | Fallen spruce | 12,716 | Not read | "CC Attribution" | label | std line | One-off; fills "fallen logs" |
| Dead tree log stump | gamingassets | https://sketchfab.com/3d-models/7efdf3304fa64258a90be4f47b9aedb6 | Dead log and stump | 13,374 | Not read | "CC Attribution" | label | std line | One-off |
| Log Pile (Game Ready / 2K PBR) | meerschaumdigital | https://sketchfab.com/3d-models/3f4205a30a7d4adda50c775fb8cce06c | Cut log pile | 3,858 | 2K PBR | "CC Attribution" | label | std line | Settlement prop rather than wild |
| Beech forest roots - LP PBR Game ready | tomdee | https://sketchfab.com/3d-models/f0684dc0aec840c7b82669f207be45b0 | Beech roots | 3,346 | PBR | "CC Attribution" | label | std line | Good detail piece |
| Cut beech tree stump; Beech tree trunk with rough bark; Plane tree trunk; Polyporus mushroom; pile of leaves; needle soil | matousekfoto | https://sketchfab.com/matousekfoto | Raw photogrammetry of Central European woodland subjects | 185k to 711k each | Scan textures | "CC Attribution" | label | std line, per model | Sources to decimate and bake, not game meshes. Consistent, one author, the right flora |
| Orange Birch Bolete; Bunch of mushrooms; Ligneous mushroom | nikska; 3dhdscan; edemaistre | https://sketchfab.com/3d-models/65602efb8e14441f8c05e0b93767dee1 (bolete) | Mushroom scans | 133,722; 300,000; 189,362 | Scan textures | "CC Attribution" | label | std line | Sources to decimate; no game-ready realistic mushroom found |

## 4. Foliage atlases

| Name | Author | URL | Contents | Licence | Verified | Attribution | Fit |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Branch and needle atlases inside the LOLIPOP tree packs | LOLIPOP | (table 1) | Oak branch atlas 4096 in 5 seasons; birch atlas 4k with translucency; maple 2048; fir 4k; pine clusters 2k with opacity and SSS | CC BY 4.0, as the packs | record (oak), label (others) | std line of the pack | Best atlas source found: use them on our own generated trunks for species the packs lack, with the pack credited |
| Shrub tiles pack | LOLIPOP | (table 2) | 3 seamless shrub textures, 3 sets of single branch and leaf cards, 2K, RGBA, normal, MRAO, SS | "CC Attribution" | label | std line | Good for shrub and hedge cards |
| Cutout plant textures 1 | (see earlier file) | https://opengameart.org/content/cutout-plant-textures-1 | Quercus robur, Ulmus glabra, bracken and others, as cut-outs | "CC-BY-SA 3.0", "GPL 3.0" (earlier run) | page (earlier) | Author name not recorded: read the page. Adapted cards stay BY-SA 3.0 | Moves from rejected to accepted: exactly the wanted species |
| OpenGameArt collection "vegetation/foliage textures, cutouts, texture cards" | various | https://opengameart.org/content/vegetationfoliage-textures-cutoutstexture-cards | Mixed CC0, CC BY and CC BY-SA cards | per item | no | per item | Its BY and BY-SA entries are now open; each page still to be read |

No dedicated CC BY atlas of heather, gorse, hawthorn, alder, ash, larch or yew was found.

## 5. GPL, LGPL, OGA-BY: "possible"

| Name | Author | URL | Contents | Licence | Verified | Note |
| --- | --- | --- | --- | --- | --- | --- |
| Oak tree | lauris71 | https://opengameart.org/content/oak-tree | Table 1 | Dual: "CC-BY-SA 3.0", "GPL 3.0" | page | Take it under CC BY-SA; the GPL option is not needed |
| Old oak tree | Julius | https://opengameart.org/content/old-oak-tree | One old oak; no LODs mentioned | Summary: "GPL 2.0, GPL 3.0, and CC-BY-SA 3.0" | no | Would also be taken under CC BY-SA if the page confirms it |
| Cutout plant textures 1 | (table 4) | (table 4) | Table 4 | Dual CC BY-SA 3.0 / GPL 3.0 | page (earlier) | As above |

No asset under OGA-BY or LGPL alone was found. No GPL-only vegetation asset worth listing was found.

## 6. Rejected

| Name | Author | URL | Reason |
| --- | --- | --- | --- |
| Stylized Tropical Pack, Desert Shrubs, Cacti, Joshua Trees | evolveduk | https://sketchfab.com/evolveduk | Licence label "Free Standard" (Sketchfab Standard): no redistribution |
| Nature Vegetation Pack | AnderArts | https://sketchfab.com/3d-models/nature-vegetation-pack-c257b444645542da867fce0cf221e52d | CC BY, 5 LODs, but self-described "Low Poly Stylized": style |
| Forest Demo | patrix | https://sketchfab.com/3d-models/forest-demo-1269b7e00f9d4ce09931c0c95967bc33 | CC BY-SA 4.0, but a "vanilla minecraft build": block style, and third-party game textures |
| Other CC BY-SA trees on Sketchfab (Fur Tree, Low-poly trees, Low Poly Stylized Tree, Dead tree by Pixel-bit) | various | Sketchfab | Low-poly or pixel style; the BY-SA filter returned no realistic tree or bush |
| Low Poly Forest Tree Pack, Low Poly Winter Tree Pack, Free Low Poly Forest, Birch Tree Proto Series, Handpainted Tree Pack, PSX Dead Tree Pack, Free Pack Rocks Stylized, Lowpoly Mushrooms | 99.Miles, purepoly, bitgem, rudolfs, FlunkedPunk, polyone, norgeotloic | Sketchfab | CC BY but low-poly, hand-painted or retro: style |
| Maple Trees, Animated Oak Trees, Mighty Oak Trees, Weeping Willows, Locust Tree Pack, Tree Grove | Jagobo | https://sketchfab.com/Jagobo | CC BY and one consistent author, but 165k to 760k faces per file (Locust pack 18k excepted) and rigged for animation: too heavy as they stand. Reconsider only as atlas sources |
| Oak Forest, Pine Forest tree packs; 100 Random Low-Poly Trees | Sereib | https://sketchfab.com/Sereib | CC BY; 280k to 1.17M faces per file, whole forests in one mesh: split and measure before use. One of the author's models is titled "Comicstyle", so the style varies |
| Oak scans (Queen Elizabeth oak and others) | kungphil | Sketchfab | CC BY, but face count 0: point clouds |
| Oak Tree - Savernake forest; Skovfogedegen oak tree; Fagus Sylvatica | Mario_Wallner; rigsters; Valery.Li | Sketchfab | CC BY single-tree scans, 54k to 2.3M faces with baked leaves: not card foliage |
| Vegetation Pack | mortalityrexotable | https://sketchfab.com/3d-models/da04bbf692c14d39a6afe63d565af073 | CC BY label, 1.3M faces; contents and origin not read: not verified, possible rip |
| Botanic-garden photogrammetry (Montigny-lès-Metz frieze and similar) | various | Sketchfab | Search summary: CC BY-NC-SA; non-commercial |
| Stylized Trees Pack | ElijahCobden | https://elijahcobden.itch.io/stylized-trees-pack | CC BY 4.0 by search summary, but stylised |
| Low Poly Trees | Purple Sands Studio | https://purplesandsstudio.itch.io/low-poly-trees | CC BY-SA 4.0 by search summary, but low-poly |
| CGTrader, Blender Market, Fab, Superhive, RenderHub packs returned by the searches | various | various | Marketplace "Royalty Free" licences |

## Not found or not verified

- Sketchfab (CC BY, downloadable) returned nothing usable for heather, gorse, "maple poplar ash", wildflowers
  or "wild plants pack"; alder, ash, larch, yew, hazel and bramble were not queried one by one (request cap).
- Second pages of the lists of evolveduk, Sereib and PlantCatalog were not read (the API returns 24 a page);
  LOLIPOP's list was read in full (30 downloadable models).
- Per-model records (deed URL) were read for 12 models; every other Sketchfab row rests on the listing label.
  Upload formats and texture contents of "label" rows are unknown until the page is opened.
- The LOLIPOP oak pack keeps part of its textures on a file-sharing folder linked from the description; the
  licence of those files is implied by the model's, not stated there.
- Blend Swap: the search returned no Blend Swap page at all; not searched on the site itself.
- GitHub: no repository of realistic tree models with a licence file was found (only low-poly CC0 packs).
- Godot Asset Library and Blender Extensions were not searched for asset packs (request cap).
- Wikimedia Commons 3D and national museum, botanic or forestry collections: nothing usable found. One lead
  unread: "3D Reconstruction of Plantae (PBA441) via Photogrammetry" on data.public.lu, licence unknown.
- OpenGameArt "Trees pack" (Zsky) and "Old oak tree" (Julius): licences from search summaries only.
