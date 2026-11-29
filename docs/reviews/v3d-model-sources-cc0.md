# Freely reusable vegetation sources (researched 2026-11-29)

Scope: realistic trees, shrubs, ground plants and rocks for a real-time first-person game.
Accepted outright: CC0 / public domain only. Nothing was downloaded; pages and public search APIs were read.
"Verified yes" means the licence label or wording was read on the asset's own page (or the site's API record) in this run.
"Snippet" means only a search-engine summary was seen; treat as not verified.

## Summary: the best route to variety

No CC0 source offers a ready library of realistic, game-ready European broadleaf trees (oak, beech, birch, willow,
alder, ash). Every realistic broadleaf pack found was paid, marketplace-licensed or all-rights-reserved. The CC0
supply is strong in three other places, which together give a workable route:

1. **Generate the trees ourselves.** Use an open-source generator for trunk and branch structure and put our own
   card foliage on it. EZ-Tree (MIT; has LOD output, presets such as "Ash Medium", bark and leaf types such as
   Oak; GLB export) is the quickest to try; Blender's Sapling Tree Gen (GPL add-on, output is ordinary Blender
   artwork) gives finer control and already produced the CC0 "free vegetation asset pack" on OpenGameArt at
   700 to 900 triangles a tree. The output of both is ours; only the bundled leaf textures of EZ-Tree need a check.
2. **Feed the generators with CC0 foliage cards.** ambientCG leaf atlases (already known), the OpenGameArt CC0
   branch and plant texture packs by Yughues (Branches textures packs 01 to 04, Plants textures packs 01 to 04),
   paramecij's photo cut-outs, and "high-res tree textures" (7 conifers and 8 dead conifers with normal maps,
   useful as impostor cards). For species the atlases lack, bake our own cards from the CC0 photogrammetry
   plant scans of the Sketchfab account ffishAsia-and-floraZia (pine boughs, bracken, reeds, silver grass,
   ferns, mosses; 0.2 to 3 M triangles each, so they are atlas sources, not game meshes).
3. **Take shrubs, grass, weeds and rocks ready-made** from Yughues' CC0 packs on OpenGameArt (Bushes, Free Hedges,
   Grass Pack 01 to 03, Tiny weeds 1 to 3, Free 3D plants models, Rocks 01 to 03, Free Photogrammetric Rock 1, 2
   and Cluster). They are 2013 to 2017 game assets with alpha-card foliage: realistic in intent, dated in
   texture resolution; some are tropical.

Dead standing trees: a generator tree without leaves, plus the dead-conifer cards above. Heather and flowers have
no good CC0 model source; build cards from photo cut-outs (paramecij, "Flowers Cutouts", "60 CC0 Vegetation
textures") or from our own photographs.

Caution on ShareTextures: its licence is a "Custom CC0 ... with specific restrictions" that forbids
redistribution in collections without written permission. Shipping its files inside a public repository may
breach that; it is listed under rejected/needs decision, not under CC0.

## 1. CC0 game-ready models

OpenGameArt pages were read directly; each shows the licence label "CC0" (the site's label, linking to the
Creative Commons CC0 1.0 deed). Author names come from the site's search listing where the page did not print them.

| Name | URL | Contents | Licence wording | Verified | Fit |
| --- | --- | --- | --- | --- | --- |
| Bushes (Yughues) | https://opengameart.org/content/bushes | Bush models with alpha-card foliage; counts not stated on page | Label "CC0" | yes | Good for 0.5 to 2 m shrubs; dated textures |
| Free Hedges (Yughues) | https://opengameart.org/content/free-hedges | Hedge / dense shrub models | Label "CC0" | yes | Usable as thicket; garden look may need retexture |
| Grass Pack #01, #02, #03 (Yughues) | https://opengameart.org/content/grass-pack-01 (also -02, -03) | Grass clump card models and textures | Label "CC0" | yes (01 read; 02, 03 in the CC0-filtered listing) | Good |
| Tiny weeds 1, 2, 3 (Yughues) | https://opengameart.org/content/tiny-weeds | Small weed and herb card models | Label "CC0" (CC0-filtered listing) | listing only | Good ground cover |
| Free 3D plants models (Yughues) | https://opengameart.org/content/free-3d-plants-models | `plants_meshes.7z`: assorted plant meshes | Label "CC0" | yes | Mixed; partly tropical |
| Tropical shrubs (Yughues) | https://opengameart.org/content/tropical-shrubs | Shrub models, tropical species | Label "CC0" | yes | Wrong biome for lowland broadleaf; fine for warm regions |
| Rocks, Rocks 02, Rocks 03 (Yughues) | https://opengameart.org/content/rocks-0 | Rock sets, game resolution | Label "CC0" | yes (Rocks read) | Good |
| Free Photogrammetric Rock, Rock 2, Rock Cluster (Yughues) | https://opengameart.org/content/free-photogrammetric-rock | Scanned rocks reduced for games | Label "CC0" | yes (Rock and Cluster read) | Very good |
| Treestump - Photogrammetry | https://opengameart.org/content/treestump-photogrammetry | One scanned stump, "res-ed down to 1.5k polys", engine-ready zips | Label "CC0" | yes | Very good |
| free vegetation asset pack | https://opengameart.org/content/free-vegetation-asset-pack | Sapling-made trees with 3 LODs (leafy 880/525/321 tris, bare 720/462/227), branch, bush 424/290/153, cut trunk, 5 mushrooms; own textures | Label "CC0" | yes | Thin: far below the 20k budget; useful as proof of the Sapling route and for the bare (dead) tree |
| free plant pack | https://opengameart.org/content/free-plant-pack | 13 small plants with variants, 24 to 700 tris each; textures own or "from duions CC0 texture archive" | Label "CC0" | yes | Undergrowth filler |
| Foliage_1 | https://opengameart.org/content/foliage1 | "grass, trees, shrub and alot of leaf on a stick", 2k textures, FBX, .blend and a Godot folder, 7,134 tris in total | "License: Creative Commons 0 / CC0" | yes | Small set; style not seen, check previews |
| old tree | https://opengameart.org/content/old-tree | One old tree model | Label "CC0" | yes | Unknown style; check preview |
| FREE Remastered - Free Mid Poly Meadows | https://opengameart.org/content/free-remastered-free-mid-poly-meadows | 7 trees, 11 rocks, 3 branches, 6 roots, fences, 3 ground textures | Label "CC0" | yes | "Mid poly"; likely semi-stylised, rocks and roots may serve |
| ffishAsia-and-floraZia plant scans | https://sketchfab.com/ffishAsia-and-floraZia | Photogrammetry of real plants: Japanese red and black pine boughs, bracken, holly fern, tongue fern, common reed (Phragmites australis), silver grass, horsetail, mosses, evergreen oak (Quercus gilva); 0.15 to 3 M faces each | API record: licence "CC0 Public Domain"; titles begin "CC0" | yes (API) | Not game-ready: use as sources for baked card atlases or decimate. Japanese species; reed, bracken, pine and moss carry over well |
| Museum and survey rock scans | https://sketchfab.com (accounts CoKerry3D, Mayo3D, galway3d) | Scans of carved and standing stones, 15k to 500k faces | API record: "CC0 Public Domain" | yes (API) | Only for standing stones or rock-art props, not generic boulders |
| Midge Sinnaeve free trees | https://www.cgchannel.com/tag/midge-sinnaeve | 35 hi-res trees in FBX with textures: fir, spruce, birch, cherry, maple | Snippet: "with a CC0 licence" | no (page refused automated reading) | Realistic but hi-res; would need reduction to cards. Worth a manual check of licence and size |

## 2. CC0 foliage atlases and cut-out textures

| Name | URL | Contents | Licence wording | Verified | Fit |
| --- | --- | --- | --- | --- | --- |
| Branches textures pack 01 to 04 (Yughues) | https://opengameart.org/content/branches-textures-pack-01 (to -04) | About 40 branch cards with alpha (pack 04 holds numbers 36 to 40; "the 3 lasts are the same in 3 different colors (spring, autumn, dead)") | Label "CC0" | yes (01, 04 read) | Good first source for broadleaf crown cards |
| Plants textures Pack 01 to 04 (Yughues) | https://opengameart.org/content/plants-textures-pack-01 | Plant and leaf cards with alpha | Label "CC0" | yes (01 read) | Good for undergrowth |
| paramecij's vegetation base texture pack | https://opengameart.org/content/paramecijs-vegetation-base-texture-pack | Photo cut-outs, about 1k to 2k, transparent PNG | "All photos were taken by me ... already cut-out (transparent .pngs) - public domain"; label "CC0" | yes | Good; real photographs |
| high-res tree textures | https://opengameart.org/content/high-res-tree-textures | "7 pine trees / conifers and 8 dead pine trees / conifers including normalmaps", 2K and 1K high, from the author's photos | Label "CC0" | yes | Very good for distant impostors and dead conifers |
| 60 CC0 Vegetation textures | https://opengameart.org/content/60-cc0-vegetation-textures | 60 plant photos, about half with the background removed, sourced from Burning Well | Label "CC0" | yes | Mixed quality; provenance is a third-party public-domain photo site |
| grass blades alpha card texture (side view) | https://opengameart.org/content/grass-blades-alpha-card-texture-side-view | One seamless 1024 x 256 grass card | "public domain"; label "CC0" | yes | Drawn, plain; a fallback |
| Fern Branch Cutout | https://opengameart.org/content/fern-branch-cutout | One fern frond card | Label "CC0" | yes | Good for fern cards |
| Tree Leaves Pack 1 | https://opengameart.org/content/tree-leaves-pack-1 | Leaf designs | Label "CC0" | yes | Probably drawn; check style |
| 50 Dry Leaf Textures; Flowers Cutouts; Clover Cutouts; Leaf Masked Texture | https://opengameart.org/content/vegetationfoliage-textures-cutoutstexture-cards (collection) | Single cards and small sets; the collection mixes licences | Not read per item | no | Check each page; the collection also holds CC BY-SA items |
| cgbookcase leaf materials | https://www.cgbookcase.com/textures/oak-leaf-03 | Single-leaf PBR materials with opacity (oak and others) | Snippet: "free PBR material ... (cc0 texture)" | no | Single leaves, not branch atlases; good for building our own atlas |
| ambientCG atlases | (known) | Leaf sets and foliage atlases | CC0 (known) | known | Still the best-quality CC0 atlas source |

## 3. Generators

| Tool | URL | Tool licence | Output | Verified | Notes |
| --- | --- | --- | --- | --- | --- |
| EZ-Tree | https://github.com/dgreenheck/ez-tree | "MIT License. Copyright (c) 2024 Daniel Greenheck" (LICENSE file read) | MIT places no terms on output. Bundled textures: bark reported as ambientCG CC0, leaf textures "under the project's own license" (snippet from the package README) | tool yes; texture terms snippet only | Browser app and library; deciduous and other types, bark and leaf types, `generateLODs()`, export GLB and PNG. A Godot port exists in the Godot asset store. Replace the leaf textures with our own CC0 cards to be safe |
| Sapling Tree Gen (Blender) | https://extensions.blender.org/add-ons/sapling-tree-gen/ | Snippet: "GNU General Public License v2.0 or later" | GPL covers the add-on code, not the meshes it makes (Blender's licence page was fetched but its wording was not extracted in this run; quote it before relying on it) | no (snippets) | Weber and Penn parameters, many species presets; leaves as quads, so card foliage is direct |
| tree-gen (friggog) | https://github.com/friggog/tree-gen | "The code is under GPL-3.0 License" | "any models generated using the tool are free for use without restriction in any context apart from direct sale as assets" | yes | The exception only forbids selling the trees as assets; shipping them in a free game is allowed, but it is not strictly "unencumbered" for a repository others may resell from. Owner should note |
| Modular Tree (MTree) | https://github.com/MaximeHerpin/modular_tree | Library "under the MIT license"; Blender add-on GPLv3 | No statement on output; nothing restricts it | yes | Node-based; needs Blender 2.93 or newer; 110 open issues, maintenance unclear. Also on extensions.blender.org |
| Tree It | https://www.evolved-software.com/treeit/treeit | Free, closed source, no formal licence text | FAQ: "Can I sell tree models made in tree it?" "Yes you can! so long as its your own work." | yes | Exports OBJ, FBX (ASCII), wind in vertex colours. Terms are an informal FAQ line, and the terms of any bundled leaf textures are not stated: use only with our own textures, or treat as not accepted |
| The Grove | https://www.thegrove3d.com/learn/license/ | Commercial | Trees may ship in a game only if "the trees can not be extracted"; "may not sell or distribute simulations or 3D models of trees grown with The Grove Core" | yes | Not compatible with an open repository. Rejected |

## 4. CC BY candidates (needs attribution, owner must decide)

| Name | URL | Contents | Licence wording | Verified | Fit |
| --- | --- | --- | --- | --- | --- |
| Free Fern Plant | https://opengameart.org/content/free-fern-plant | Fern model | Labels "CC-BY 4.0", "CC-BY 3.0" | yes | Good fern, if attribution is acceptable |
| Sketchfab tree-trunk and stump scans (various authors) | e.g. https://sketchfab.com/3d-models/cornwall-park-tree-stump-bceee1e582174c4e91f22c13f81e3b76 | Photogrammetry of trunks, stumps, nordic tree trunk | Snippet: "CC Attribution" | no | Good for stumps and fallen logs after reduction; check each page, several neighbours are NC or NC-SA |
| Free Palm Plant / palm packs (Yughues) | https://opengameart.org/content/free-palm-plant | Palm plants | Snippet: "CC-BY 4.0 / CC-BY 3.0" | no | Wrong biome |

## 5. Rejected

| Name | URL | Reason |
| --- | --- | --- |
| ShareTextures foliage atlases and rock models | https://www.sharetextures.com/p/license | "licensed under the Custom CC0 (Creative Commons Zero) license with specific restrictions": no republishing "on other websites, in plugins, or in collections" "without our written permission", plus content-use limits. Not true CC0; a public repository redistributes the files. Could be reconsidered only with written permission |
| darkcomdev Trees and Bushes Pack / English Trees and Bushes Pack | https://darkcomdev.itch.io/trees-and-bushes-pack | Paid ($8); "All Rights Reserved"; "redistribution or resale of the original files is not permitted". Otherwise the closest match in content (200 meshes, Scots pine, willows, one 4k atlas) |
| Replica Tree Pack | https://anarchisedlute.itch.io/replica-tree-pack | CC0 by its page, but 2D pixel-art sprites, not 3D |
| Cutout plant textures 1 (Quercus robur, Ulmus glabra, bracken and others) | https://opengameart.org/content/cutout-plant-textures-1 | "CC-BY-SA 3.0", "GPL 3.0": share-alike. A pity: exactly the wanted species |
| "Trees: Mega Pack CC0" compilations | https://opengameart.org/content/trees-mega-pack-cc0-0 | Page gives "Access denied"; a commenter reports a bundled piece is CC BY-SA. Mixed provenance |
| OpenGameArt "CC0 - 3D Plants" collection, remaining entries | https://opengameart.org/node/66750 | Mostly low-poly or cartoon (Low Poly Nature Pack, Cartoony tree set, Simple Low Poly Trees ...); style. The realistic entries are listed in table 1 |
| Avramania "Low Poly Medieval" birch | Sketchfab | CC0 but low-poly style |
| Poliigon, Textures.com atlases | poliigon.com, textures.com | Proprietary site licences, paid |
| Fab / Quixel, CGTrader, TurboSquid, Renderhub, Superhive packs | various | Marketplace licences |
| Meshy and similar "free CC0" generated models | https://www.meshy.ai/tags/tree | AI-generated, terms unclear |
| Sketchfab "lichen covered rock" and similar | Sketchfab | Page states AI assistance; CC BY |
| BlenderKit | https://www.blenderkit.com | Licence page redirected to a different domain and was not read: not verified. Its "Royalty Free" tier forbids redistribution as far as known; any CC0 item would need checking one by one |
| The Plant Library (Superhive, free) | superhivemarket.com | "Royalty Free" marketplace licence, not CC0 |
| Wojciech Piwowarczyk leaf scans (Gumroad) | via cgchannel | "licensed for commercial use" only; no CC0 statement found |

## Not found or not verified

- Government, forestry or university libraries of game-usable tree meshes: none found. Research tree data is
  mostly laser-scan point clouds, not textured models.
- itch.io: no realistic CC0 3D tree pack found; the CC0 packs there are low-poly, retro or 2D.
- Sketchfab filtered to CC0 and downloadable returned no realistic game-ready trees, shrubs, dead trees or
  generic boulders for the queries tree, oak, birch, pine, shrub, dead tree, stump, heather, rock.
- OpenGameArt refuses the page-reading tool (HTTP 403) but answered a plain HTTP request; licence labels above
  were read that way. Tiny weeds, Grass Pack 02/03 and Rocks 02/03 were seen only in the CC0-filtered listing.
- Triangle counts for the Yughues packs are not stated on their pages; open the archives to measure.
- One commenter notes that a Yughues readme asks for a credit link although the page licence is CC0; the
  licence is still CC0, a credit line would be a courtesy.
