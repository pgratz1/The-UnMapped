# P6-07a Rock character

Status: **r2, approved by the lead, 2026-12-17**, with the recommendations of section 21 and the rulings L-R1 (RC10), L-R2 (the speckle pass, 5.3) and L-R3 (RC8). Baseline: generator 0.52.0 (P6-07b), schema 28, world report v11, history report v23, 165 streams, 23 `world-hashes.sh` cases. This stage is generator **0.53.0**, schema **29** (one table, one layer), world report **v12**, history report v23 unchanged, **168** streams. It changes no history byte and no row of any table or layer that exists at 0.52.0 except `meta` (overview 5.2).

Read: P6-00 (3.1 row P6-07a, 3.2, 5, 6); proposals "A geology field is a world input the generator could own" and Paul's answers of 2026-12-15 (a stage of its own before P6-08); the 3D track's input of 2026-12-16 (proposals entry "The rock character layer: what the 3D view needs from P6-07a", on `v3d/14-atmosphere`); P6-05 (form); P1-05 (form of a stored layer); P0-02 7.3 (the layer codec); `gdext/src/terrain/crags.{hpp,cpp}` (`crag_geology`, `district_rock`, `joint_dir`).

# Part 1. Rules

## 1. Purpose

The 3D view gives mountains a character (bare, boulder, buttress, pavement, jointed, scree), a rock type, a density of placed rock and a joint direction per district of about 640 m. Today it makes these up from the seed in `crag_geology`. Ruins, caves, mines and building stone should follow the same rock, so the generator owns it. This stage, the pipeline stage **`rock`**, writes a layer **`rock_district`** (u16, the district of every cell, water included) and a table **`rock_district`** (one row per district). Districts are cells of a jittered lattice with warped borders; their character and type are drawn by keyed draws from the 3D track's shares, lightly steered by the ground (steep land, height, ore). A floor makes every world show every character and every rock type in its mountains.

Not here: pockets and blobs under 150 m, colours, materials, piece sizes and forms (the 3D track's); building stone (P6-08), cave and mine shapes (P6-09).

## 2. Terms and inputs

- N the map size; cell (x, y), index y × N + x, y southward. Cells are 16 m. **Map metres**: a point (X, Y) with 0 ≤ X, Y ≤ 16N − 1; the centre of cell (x, y) is (16x + 8, 16y + 8).
- `div` and `mod` are floor division and its non-negative remainder (Python `//` and `%`), also for negative numerators. `h mod M` of a u64 hash is unsigned.
- seed: the world seed (`meta.seed`, u64). Keys: `K_site = stream_key(seed, "derive.rock.site")` (stream 166), `K_warp = stream_key(seed, "derive.rock.warp")` (167), `K_draw = stream_key(seed, "derive.rock.draw")` (168). Draws are `hash_at3(key, a, b, k)` only (P0-01 7.3); no `Rng`.
- Layers read (the run's stored layers): `elevation` (i16), `water` (u8), `ore` (u8). `height_mm(e)` of `worldgen/stages/elevation.hpp`.
- **Land** cell: `water` ∈ {0, 1}. **rise**(c) = max over the 4-neighbours n of c inside the map of |height_mm(e(n)) − height_mm(e(c))|. **Rock cell**: land and (rise ≥ `rock_rise_mm` or height_mm(e(c)) ≥ `rock_height_mm`). "Mountain area" in the targets is the rock cells.
- Codes: **character** 0 bare, 1 boulder, 2 buttress, 3 pavement, 4 jointed, 5 scree. **rock_type** 0 granite, 1 basalt, 2 banded, 3 limestone. Both as in `crags.hpp` (`GEO_*`, `CRAG_ROCK_TYPE_NAMES`).

## 3. Place in the pipeline

- Stage **`rock`**, after `hooks`, the last stage, listed in `meta.stages`. `generate --until hooks` skips it. It runs whenever `resources` ran in the same run (it reads no history; a world with history span 0 still gets it). A world without it has no `rock_district` layer and an empty table.
- Code: `worldgen/src/derive/rock.cpp` (field and stage), `rock_checks.cpp`, `rock_draw.cpp`; public `worldgen/derive/rock.hpp`, `worldgen/stages/rock.hpp`; reader `worldgen/inspect/rock_index.hpp` (`src/inspect/rock_index.cpp`); report `src/inspect/rock_report.cpp`. Tuning: kind `derive`, id **`rock`**, `game/data/derive/rock.toml` (8), in `content_hash`.
- The cell pass (5.1 to 5.3, 6.1) may run in row blocks on the run's threads; no output depends on the thread count. Steps 6.2 to 7 run on one thread in ascending district id. It writes the layer, the table, its `meta.stages` entry and the meta keys of 9.3, and nothing else.

## 4. Storage (decision)

Both forms were weighed. The layer codec (P0-02 7.3) stores a run of equal ids as one zero-run token (2 bytes) after a delta token (1 byte, since neighbouring ids differ by 1 or by L). A row of N cells crosses about N/40 districts, so the layer costs about 3 × (N/40) × N bytes: **about 80 KB at 1024 (1.2% of a 6.8 MB world) and 320 KB at 2048**. The table is L² rows of about 20 bytes: 14 KB at 1024, 54 KB at 2048.

Storing only the sites and letting a library index rebuild the cells would save that space, but every reader (the viewer, the 3D track, the Python reference, P6-08) would rerun the warp and the speckle pass, and a reader in another language would need the hash. **Decision: store the u16 layer and the table.** The library index `RockIndex` (10) gives the cell lookup from the layer and offers the field function for sub-cell borders.

## 5. The district shape

Constants (not tuning: the exactness of 5.2 depends on them): `ROCK_SQUARE_M` 640, `ROCK_JITTER_MIN_M` 128, `ROCK_JITTER_SPAN_M` 384, `ROCK_WARP_M` 120, `ROCK_WARP_WAVE_M` 400. Lattice size **L = (16N + 639) div 640** (N = 512: 13; 1024: 26; 2048: 52). Fatal if L² > 65535.

### 5.1 Warp

Warp nodes at multiples of 400 m. Node value of field f (0 for X, 1 for Y): `v_f(a, b) = (hash_at3(K_warp, a, b, f) mod 241) − 120` metres (−120 to 120). Weight `s(t) = (t² × (1200 − 2t) × 4096) div 64000000` for t in 0..399 (smoothstep × 4096; s(0) = 0, s(200) = 2048, s(399) = 4095).

For a point (X, Y): a = X div 400, tx = X mod 400, b = Y div 400, ty = Y mod 400, sx = s(tx), sy = s(ty).

```
A = v(a,b) × (4096 − sx) + v(a+1,b) × sx
B = v(a,b+1) × (4096 − sx) + v(a+1,b+1) × sx
W = A × (4096 − sy) + B × sy                 // |W| ≤ 120 × 4096², int64
w_f(X, Y) = (W + 2^23) div 2^24              // round half up, floor division
```

### 5.2 Nearest site

Site of lattice square (i, j), 0 ≤ i, j < L: `ox = 128 + (hash_at3(K_site, i, j, 0) mod 384)`, `oy = 128 + (hash_at3(K_site, i, j, 1) mod 384)`; site (sx, sy) = (640 i + ox, 640 j + oy) in map metres (it may lie past the map's edge). District id = **j × L + i + 1**.

**Raw field** at (X, Y): P = (clamp(X + w_0(X, Y), 0, 16N − 1), clamp(Y + w_1(X, Y), 0, 16N − 1)); i0 = Px div 640, j0 = Py div 640. Candidates: the squares (i0 + di, j0 + dj), di, dj ∈ {−1, 0, 1}, with both coordinates in 0..L − 1. The district is the candidate with the smallest d² = (Px − sx)² + (Py − sy)²; ties go to the smallest id.

Exactness: the own square is always a candidate, and its site is at most 511 m away on each axis (d² ≤ 522,242); a site two squares away is at least 769 m away on one axis (d² ≥ 591,361). So the 3 × 3 rule equals the nearest of all sites.

Edges: the clamp pins warped points to the map, so squares outside 0..L − 1 never exist. A square whose site lies past the edge may own few or no cells; its row is still written (cells 0).

### 5.3 The layer, and the speckle pass

R(x, y) = raw field at the cell centre (16x + 8, 16y + 8). The stored value F(x, y) = R(x, y), except that a cell none of whose 4-neighbours inside the map holds R(x, y) takes the value that occurs most often in R among those neighbours, ties to the smallest id (L-R2; it covers junctions and the map's edge, where a cell has three or two neighbours). The pass reads R only and runs once, so the order of cells does not matter. `rock.speckle_cells` counts the changed cells. Larger fragments are not removed; they are counted (`pieces_extra`, 13) and bounded by a target (RC3).

### 5.4 Worked example (N = 1024, L = 26; the hash results are invented, the arithmetic is exact)

Cell (100, 37): centre (1608, 600). X field: a = 4, tx = 8, b = 1, ty = 200; s(8) = (64 × 1184 × 4096) div 64000000 = 4; s(200) = 2048. Say v_0(4,1) = 30, v_0(5,1) = −60, v_0(4,2) = 90, v_0(5,2) = 0. A = 30 × 4092 − 60 × 4 = 122,520; B = 90 × 4092 = 368,280; W = 122,520 × 2048 + 368,280 × 2048 = 1,005,158,400; w_0 = (1,005,158,400 + 8,388,608) div 16,777,216 = **60**. Say the four Y-field nodes are all −45: W = −45 × 4096², w_1 = (−754,974,720 + 8,388,608) div 16,777,216 = −44.5 floored = **−45**.

P = (1668, 555); i0 = 2, j0 = 0; candidates i ∈ {1, 2, 3}, j ∈ {0, 1} (j = −1 does not exist). Say the offsets give the sites:

| Square | (ox, oy) | Site | d² |
| --- | --- | --- | --- |
| (1,0) | (500, 300) | (1140, 300) | 528² + 255² = 343,809 |
| (2,0) | (130, 400) | (1410, 400) | 258² + 155² = 90,589 |
| (3,0) | (200, 200) | (2120, 200) | 452² + 355² = 330,329 |
| (1,1) | (300, 150) | (940, 790) | 728² + 235² = 585,209 |
| (2,1) | (450, 140) | (1730, 780) | 62² + 225² = **54,469** |
| (3,1) | (128, 128) | (2048, 768) | 380² + 213² = 189,769 |

R(100, 37) = 1 × 26 + 2 + 1 = **29**: the warped point lies in square (2, 0) but belongs to district (2, 1).

## 6. Character, rock type, density, joints

### 6.1 Per-district counts (from F)

For each district d: `cells` (cells with F = d), `land_cells`, `rock_cells`, and over its land cells `H = Σ max(0, height_mm(e)) div land_cells` and `O = Σ ore × 1000 div land_cells` (0 when land_cells = 0); `S = rock_cells × 1000 div land_cells` (0 when none).

### 6.2 Steering features

S_land = the districts with land_cells ≥ 1, n = |S_land|. For a feature value v of district d ∈ S_land: less = members with value < v, equal = members with value = v (d included); **mid-rank** `f = (2 × less + equal) × 1000 div (2n)`. Districts outside S_land get f = 500. So f_steep, f_height, f_ore are in 0..999 and rank a district against its own world. Example: values [0,0,0,0,0,0,120,300,300,610] (n = 10): a 300 gives (14 + 2) × 1000 div 20 = 800; a 0 gives 6000 div 20 = 300.

### 6.3 Weights

With `steer` = 1, for character c: `fac_c = clamp(1000 + (k_steep_c × (f_steep − 500)) div 1000, steer_min, steer_max)` and `wc_c = share_c × fac_c`. For type t given the character c: `fac_t = clamp(1000 + (k_height_t × (f_height − 500) + k_ore_t × (f_ore − 500)) div 1000, steer_min, steer_max)` and `wt_t = base_{c,t} × fac_t`. With `steer` = 0 every fac is 1000. The k values are the tuning fields `<character>_steep`, `<type>_height`, `<type>_ore` (8).

**Weighted pick** of a list w with total T > 0 by a hash h: r = h mod T; the first index whose running sum exceeds r. Example (shipped, f_steep = 850): fac = 930, 860, 1175, 720, 1105, 1210; weights 167,400, 154,800, 258,500, 86,400, 143,650, 205,700; T = 1,016,450. With r = 600,000 the running sums 167,400, 322,200, 580,700, 667,100 give **pavement**.

### 6.4 Draws, in ascending id; (i, j) = ((id − 1) mod L, (id − 1) div L)

1. character = pick(wc, hash_at3(K_draw, i, j, 0)). With `reroll` = 1: if it equals the final character of the west district (i ≥ 1) or of the north district (j ≥ 1), character = pick(wc, hash_at3(K_draw, i, j, 4)), kept whatever it gives.
2. rock_type = pick(wt for that character, hash_at3(K_draw, i, j, 1)); the same reroll against the west and north final types with k = 5.
3. u = hash_at3(K_draw, i, j, 2) mod 1000. density = u < `dens_low_share` ? `dens_low_min` + (u × (`dens_low_max` − `dens_low_min`)) div `dens_low_share` : `dens_high_min` + ((u − `dens_low_share`) × (`dens_high_max` − `dens_high_min`)) div (1000 − `dens_low_share`). Shipped: u = 120 gives 220; u = 640 gives 700 + 390 × 900 div 750 = 1168. Range 100 to 1598.
4. joint = hash_at3(K_draw, i, j, 3) mod 360: whole degrees clockwise from map north (−y); the joint axis has map direction (sin θ, −cos θ). θ and θ + 180 are the same joints.

Every district is drawn, water and lowland included, so the 3D track and P6-08 always find a row.

## 7. The floor (Paul's "no boring worlds")

With `floor` = 1, after 6.4. E = districts with rock_cells ≥ `floor_min_cells`. count(x) = members of E with that character (or type).

1. Characters: need = `floor_characters` − (characters present in E). For each missing character c ascending while need > 0: the donor is the member of E with count(its character) ≥ 2 that is first by (larger count of its character, larger rock_cells, smaller id). If there is none, stop. Set its character to c, its rock_type = pick(wt for c, hash_at3(K_draw, i, j, 6)) (no reroll); need −= 1; floor_applied += 1.
2. Types: likewise with `floor_types`, over missing types ascending; a donor must also have base_{its character, t} > 0. Set its rock_type to t; floor_applied += 1.

`rock.floor_applied` records the count. Density and joint never change.

# Part 2. Data

## 8. Tuning `derive.rock` (`game/data/derive/rock.toml`)

Flat integer fields in this order, all required; `RockTuning{}` equals the shipped file. Every data root with the kind `derive` gains the shipped file; `worldgen/tests/data/rock` holds the fixtures (18.4).

| Field | Range | Shipped |
| --- | --- | --- |
| `steer`, `reroll`, `floor` | 0 to 1 | 1, 1, 1 |
| `<ch>_share` for ch = bare, boulder, buttress, pavement, jointed, scree | 0 to 1000 | 180, 180, 220, 120, 130, 170 |
| `<ch>_granite`, `<ch>_basalt`, `<ch>_banded`, `<ch>_limestone` (24 fields, by character in code order) | 0 to 1000 | bare 400 300 300 0; boulder 500 150 150 200; buttress 250 350 300 100; pavement 200 0 300 500; jointed 250 300 350 100; scree 300 300 250 150 |
| `<ch>_steep` (6) | −2000 to 2000 | −200, −400, 500, −800, 300, 600 |
| `<ty>_height` for ty = granite, basalt, banded, limestone | −2000 to 2000 | 100, 0, 200, −600 |
| `<ty>_ore` (4) | −2000 to 2000 | −200, 600, 0, −300 |
| `steer_min`, `steer_max` | 1 to 1000; 1000 to 10000 | 250, 2000 |
| `dens_low_share` | 1 to 999 | 250 |
| `dens_low_min`, `dens_low_max`, `dens_high_min`, `dens_high_max` | 0 to 4000 each | 100, 350, 700, 1600 |
| `rock_rise_mm` | 1 to 1000000 | 6000 (6 m over 16 m, about 21 degrees) |
| `rock_height_mm` | 0 to 2000000 | 500000 |
| `floor_min_cells` | 1 to 1600 | 64 |
| `floor_characters`, `floor_types` | 0 to 6; 0 to 4 | 6, 4 |

59 fields. Loader messages as P6-05 8. Data check `rock_shares`, all failing messages joined by `; `: `rock: character shares sum to <s>, expected 1000`; `rock: <ch> types sum to <s>, expected 1000`; `rock: density bounds out of order` unless low_min < low_max ≤ high_min < high_max.

`steer` 0 turns the steering off (the 3D track's plain shares); `reroll` 0 and `floor` 0 turn those rules off. Shipped shares and type rows are the 3D track's figures unchanged; the k values are first proposals, measured in 17 (one calibration round may move the k values and the two `rock_*_mm` fields).

# Part 3. Schema, reader and checks

## 9. Schema 29

### 9.1 DDL

Every table of schema 28 is unchanged. One table, after the last table of schema 28:

```sql
CREATE TABLE rock_district (id INTEGER PRIMARY KEY, site_x INTEGER NOT NULL, site_y INTEGER NOT NULL, cells INTEGER NOT NULL, land_cells INTEGER NOT NULL, rock_cells INTEGER NOT NULL, character INTEGER NOT NULL, rock_type INTEGER NOT NULL, density INTEGER NOT NULL, joint INTEGER NOT NULL) STRICT
```

Rows ascending id, 1 to L². Created in every world (empty unless `rock` ran; an empty world gains one page). `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` are 29; readers refuse 28. `schema.md` gains the DDL, the codes of 2 and a changelog row.

### 9.2 The layer

Layer **`rock_district`**: u16, N × N, codec 1, written after every existing layer (layer id 20). Values 1 to L². A layer catalogue entry (14.1).

### 9.3 Meta keys

`rock.<field>` for each of the 59 fields of 8, and `rock.lattice` (L), `rock.speckle_cells`, `rock.floor_applied`: 62 keys, canonical decimal, in key order. Missing or not canonical in a world that ran `rock` is `meta_value_invalid`.

## 10. Library

`worldgen/derive/rock.hpp` (pure): `rock_lattice(n)`, `rock_warp(seed, f, X, Y)`, `rock_site(seed, i, j)`, `rock_field_district(seed, n, X, Y)` (the raw field of 5.2 at any map metre point), `rock_layer(seed, n)` (R and the speckle pass), `rock_mid_rank`, `rock_pick`, `rock_tuning_from`, `rock_tuning_from_meta`, `rock_tables_problem`; constants of 5 and the codes.

`worldgen/inspect/rock_index.hpp`:

```cpp
struct RockDistrict { std::int64_t id; std::int32_t site_x, site_y; std::int64_t cells, land_cells, rock_cells;
                      int character, rock_type, density, joint; };
class RockIndex {
public:
    static db::Result<RockIndex> load(const db::WorldReader& world);   // runs rock_tables_problem, returns its first error
    static RockIndex from_rows(std::vector<RockDistrict> rows, std::vector<std::uint16_t> layer, std::int32_t n); // test seam
    bool has_rock() const;
    std::int32_t lattice() const;
    const std::vector<RockDistrict>& rows() const;                 // ascending id
    const RockDistrict* row(std::int64_t id) const;
    const RockDistrict* at_cell(std::int32_t x, std::int32_t y) const;   // nullptr outside the map
    std::span<const std::uint16_t> layer() const;
};
std::string_view rock_character_word(int);   // "bare", "boulder", "buttress", "pavement", "jointed", "scree"
std::string_view rock_type_word(int);        // "granite", "basalt", "banded", "limestone"
std::string rock_district_text(const RockDistrict&);  // "district 29: buttress, basalt, density 1168, joints 47 deg"
```

Every consumer (report, `render`, the viewer, P6-08, P6-09, the 3D track) loads through `RockIndex`.

## 11. Reader checks (`rock_tables_problem`, prefix `rock_district: `; first failure returned)

| # | Check | Message |
| --- | --- | --- |
| RK0 | `rock` not in `meta.stages`: no rows, no layer; in it: both | `rows or layer in a world without rock`; `the world ran rock but has no rows or no layer` |
| RK1 | ids 1 to L² ascending, no gap; L = `rock.lattice` = (16N + 639) div 640 | `r<id> is out of place` |
| RK2 | character 0 to 5, rock_type 0 to 3, density in [dens_low_min, dens_high_max), joint 0 to 359, site in its square's jitter box, 0 ≤ rock_cells ≤ land_cells ≤ cells | `r<id> has a bad value` |
| RK3 | layer u16, N × N, every value 1 to L² | `layer has a bad value at (<x>, <y>)` |
| RK4 | cells, land_cells, rock_cells equal the counts over the layer (2, 6.1) | `r<id> has bad counts` |
| RK5 | the layer equals 5.3 from the seed; `rock.speckle_cells` matches | `layer differs from the field at (<x>, <y>)` (first cell in index order) |
| RK6 | every row equals 6 and 7 under the meta tuning; `rock.floor_applied` matches | `r<id> has bad values` |

RK5 and RK6 recompute everything; the earlier checks give a telling message first.

## 12. Determinism notes (for the auditor)

- Integers only. Largest products: W ≤ 120 × 4096² ≈ 2.0 × 10⁹; s(t) numerator ≤ 64,000,000 × 4096 ≈ 2.6 × 10¹¹; d² ≤ 2 × 1300²; weights ≤ 1000 × 10000. All int64.
- Floor division and non-negative `mod` on negative numerators (5.1, 6.3) must be written out; C++ `/` and `%` truncate.
- Draws: `hash_at3` with stored-world keys (lattice coordinates, node coordinates, a constant k). No `Rng`, no sequential generator, no standard distribution. Lint rule `history-sequential-rng` covers `worldgen/src/derive/`.
- The cell pass is a pure function per cell (the speckle pass reads R only), so row blocks give the same bytes at any thread count. Mid-ranks use counts, not sort positions; draws run in ascending id; ties are broken by id.
- No floating point anywhere, drawing included; no unordered container.

# Part 4. Report, drawing, viewer

## 13. World report v12

Header `# worldgen report v12`. Every v11 line unchanged. A section `[rock]` is appended last when `meta.stages` holds `rock`:

```
[rock]
districts = <L²>
lattice = <L>
land_districts = <rows with land_cells ≥ 1>
rock_districts = <rows with rock_cells ≥ 1>
rock_cells_permille = <Σ rock_cells × 1000 div Σ land_cells>
by_character = <c0>/<c1>/<c2>/<c3>/<c4>/<c5>              (rock districts)
character_area_permille = <a0>/.../<a5>                   (rock cells × 1000 div Σ rock_cells)
by_type = <t0>/<t1>/<t2>/<t3>
type_area_permille = <a0>/.../<a3>
same_character_pairs_permille = <same> × 1000 div <pairs>
same_type_pairs_permille = <same> × 1000 div <pairs>
density_p50 = <lower median of density over rock districts>
speckle_cells = <n>
pieces_extra = <4-connected components of the layer − rows with cells ≥ 1>
floor_applied = <n>
```

Pairs: lattice neighbours (i, j)–(i + 1, j) and (i, j)–(i, j + 1) with both rock districts. Zero denominators print 0. Lower median: index (n − 1) div 2 of the ascending list, 0 when empty.

## 14. Drawing and CLI

### 14.1 Layer catalogue

Entry 20: `rock_district`, group Terrain, u16, 1 to 65535, palette `ids`, unit "district id", description "The rock district of the cell (P6-07a).", value text `district <v>`.

### 14.2 Composites `rock` and `rock_type`

`Composite::rock` = 3, `Composite::rock_type` = 4 (ALL_COMPOSITES grows to 5); available when the layer `rock_district` and the table rows exist. Start from the composite `map` at scale 1. For each cell with `water` ∈ {0, 1}: tint each channel `out = (c × (16 − a) + t × a + 8) div 16`, a = 11 on rock cells, 5 on other land; t the colour of its district's character (`rock`) or type (`rock_type`). Then a land cell whose east or south neighbour is a land cell of another district is darkened `out = c × 9 div 16`. Water cells keep the map's colour. Each cell is then a scale × scale block. Colours: bare (200, 190, 170), boulder (150, 120, 90), buttress (170, 60, 50), pavement (220, 210, 110), jointed (70, 90, 170), scree (125, 125, 125); granite (210, 140, 150), basalt (50, 50, 60), banded (180, 150, 60), limestone (235, 235, 215). Legends: one row per code, and `district border`. Descriptions: "rock character by district, shaded by slope", "rock type by district, shaded by slope".

`render --composite rock|rock_type` and `render --layer rock_district` work as for other composites and layers; no new option.

### 14.3 The 2D viewer

- The two composites appear in the composite list; the layer appears under Terrain.
- Hover on any view: `; rock: <rock_district_text>` for the cell's district.
- Headless checks: **RC0** (`--expect-rock`): both composites equal `render` pixel for pixel, and the layer is listed; **RC1**: a rock cell's hover names its district's character and type as `RockIndex` gives them. Check world: seed 90 at 512 (every check world holds the stage).

## 15. For later stages and the runtime

- **P6-08 settlement plans** read `RockIndex::at_cell` at a settlement's cell: `rock_type` for building stone. The plan spec decides what a town in a district with no rock cells uses (interim reading: its own district's type, since every district has one).
- **P6-09 site plans** read character (pavement and limestone for caves, jointed and buttress for cut mine faces), rock type and joint direction for mines, caves, holds and ruins.
- The runtime reads the same rows; nothing is replayed.

# Part 5. Invariants, targets, tests

## 16. Invariants (every seed)

1. Every cell has a district in 1 to L²; Σ cells = N²; rows 1 to L², gapless.
2. The layer equals 5.3; every row equals 6 and 7 under the meta tuning (RK5, RK6).
3. No cell whose four neighbours share another district (5.3).
4. Identity (overview 5.2): every layer and table of 0.52.0 other than `meta` is byte-identical on the same seed and parameters; both history reports differ only in `generator_version`.
5. Determinism: two runs and any thread count give the same bytes.

## 17. Targets (1024 defaults; A = seeds 0 to 99, B = 100 to 199; X = 2048 seeds 0 to 9, reported)

| # | Target | Bound |
| --- | --- | --- |
| RC1 | invariants 1 to 3, 5 | hard, every world of A, B, X |
| RC2 | identity | hard; `hash --detail` differs from 0.52.0 only in `file`, `schema`, `table meta`, `table rock_district` and the new layer's line (and a whole-table line of `layer`, if `hash --detail` prints one) |
| RC3 | shape | `pieces_extra` median 0 and at most 5 in any world; median district size of land districts 1,200 to 2,000 cells |
| RC4 | shares (the 3D track's bound) | pooled over A: every character and every type 60 to 333 per mille of rock area; per world: the largest character and the largest type at most 450 per mille in at least 95% of worlds |
| RC5 | neighbours differ | `same_character_pairs_permille` at most 150 pooled; `same_type_pairs_permille` at most 200 pooled |
| RC6 | steering shows | pooled over A: limestone's share of rock area in the lowest third of rock districts by H is at least 1.3 times its share in the highest third; basalt's in the highest third by O at least 1.2 times its share in the lowest |
| RC7 | floor (poorest world) | every world of A and B shows all 6 characters and all 4 types among districts with at least 64 rock cells; `floor_applied` > 0 in at most 10% of worlds (reported) |
| RC8 | rock area | `rock_cells_permille` per-world median 30 to 220 (L-R3: 205 on A and 194 on B in the reference's census) |
| RC9 | size | layer plus table at most 160 KB at 1024 (median), 640 KB at 2048 |
| RC10 | time | `generate` seed 0, release: at most 0.52.0 + 0.3 s processor time at 1024, + 1.2 s at 2048; `RockIndex::load` at most 100 ms at 1024 (L-R1: RK5 recomputes every cell; precompute sites and warp nodes) |

Calibration: at most one round (a Sonnet agent) on the k fields and the two `rock_*_mm` fields for RC4, RC6 and RC8; a move changes only `rock_district` rows, the layer's rock counts and `meta`. Any other miss goes to the lead.

## 18. Tests

### 18.1 CTest entries (new only)

| Entry | Content |
| --- | --- |
| `worldgen-tests-rock` | `derive_rock_p607a_test.cpp`: data and `rock_shares`, schema 29 refusal of 28, meta keys, RK0 to RK6 on corrupt copies (exact messages, first error), report v12, both composites |
| `worldgen-tests-rock-unit` | `derive_rock_p607a_unit_test.cpp`: s(t) at 0, 1, 200, 399; warp rounding at ±0.5; the 5.4 example with injected draws; tie to the smaller id; edge clamp; the exactness bound (brute force over all sites on random points); speckle on hand grids (four agreeing neighbours, a junction of three districts, a two-two tie, a map edge, a map corner, a two-cell fragment that stays); mid-rank with ties; pick at r = 0 and T − 1; density at u = 0, 249, 250, 999; reroll; floor (a donor tie, no donor, a type with base 0) |
| `worldgen-tests-rock-golden` | `derive_rock_p607a_golden_test.cpp` |
| `worldgen-tests-rock-property` | shipped seeds 0 to 9 at 512 and a `rock-forced` fixture: invariants 1 to 3 and 5, thread counts 1 and 4 |
| `worldgen-tests-slow-rock` | suite `rock-slow`: seeds 0 and 1 at 1024, identity against 0.52.0's golden; seed 3 at 2048 |
| `worldgen-cli-tests-rock` | `cli_rock_test.cpp`: `--until hooks` and the full run, report v12 with and without `[rock]`, `render --composite rock` and `rock_type` |

Adapter `worldgen/tests/derive/p6_07a_api.hpp`.

### 18.2 Reference

`worldgen/tests/reference/p6_07a_rock_reference.py` recomputes from a world file and this text alone: the layer, every row, the meta keys and the `[rock]` lines. Commands `golden [--check]`, `vectors` (s(t), node values, sites and the raw field at fixed points for seeds 0 and 42), `check-world <db> [--tuning shipped|DIR]`, `dump`, `selfcheck`. It needs P0-01's `hash_at3` and `stream_key`, which earlier references already carry.

### 18.3 Golden files

- `worldgen/tests/golden/p6-07a-rock.txt`: constants, vectors, the hand grids, reader lines, `[rock]` lines and table and layer hashes of `rock-small` seeds 0 to 4 at 512 and shipped 0 and 1 at 1024.
- `worldgen/tests/golden/p6-07a-identity.txt`: every layer and table of 0.52.0 but `meta`, and both history reports, of shipped 0 and 1 at 1024, recorded from 0.52.0; it must not move.
- Older goldens by L-M1 only (version constants, whole-world and whole-report hashes, table and layer lists of fixtures, `p3-01-data.txt` for the new data file). Tests that list layers (`p1-07-identity.txt` comparisons, the catalogue's 19 entries, ALL_COMPOSITES of 3) are updated to the new counts; no existing value changes.

### 18.4 Fixtures

`worldgen/tests/data/rock/derive/rock.toml` variants: `rock-small` (shipped values), `rock-plain` (`steer` 0, `reroll` 0, `floor` 0), `rock-forced` (`bare_share` 1000, the others 0, `floor_min_cells` 1, so the floor must fire for five characters).

### 18.5 Hash cases

The 23 cases that run the whole pipeline gain the layer, the table and the `[rock]` block in their detail lines and reports. No case is added: the rules have no rare branch that a world must witness, and the floor is covered by `rock-forced`. Validation reports `floor_applied` across the cases.

# Part 6. The 3D track, proposals, open points

## 19. For the 3D track (its own V3D stage; nothing in `gdext/src/terrain/` changes here)

- Load `RockIndex` with the world. When `has_rock()`: district id, character, rock type, density and joint direction come from it in place of `crag_geology`'s district part, `district_rock` and `joint_dir`. The id is `at_cell(x, y)` (map metre X lies in cell X div 16); for sub-cell borders `rock_field_district(seed, n, X, Y)` gives the same field at any metre point (it differs from the layer only at cells the speckle pass changed; prefer the layer there).
- Density is per mille (100 to 1598): use density / 1000 where `crag_geology` uses its float, then the pocket factor as today. Joint θ: the axis (sin θ, −cos θ) in map x east, y south.
- Pockets, blobs, family weights, forms and materials stay the track's. A world from before 0.53.0 has no layer: keep the seeded field as the fallback.
- `gdext-terrain-check` stays green in this branch with no change to the track's code.

## 20. Proposals entry (for the lead to file, "P6-07a Rock character")

The rock character per district is a stored layer `rock_district` (u16) and a table `rock_district` (schema 29), written by the derivation stage `rock` after `hooks`; districts on a jittered 640 m lattice with warped borders, characters and types from the 3D track's shares lightly steered by steepness, height and ore, a reroll against lattice neighbours, and a floor of all six characters and four types in every world's mountains. Readings: R-1 the stage runs at the end of the pipeline although it reads only geography (5.3 convention, no `--until` change for earlier stages); R-2 every lattice square has a row, also with no cells; R-3 the speckle pass removes single cells only, at junctions and the map's edge too (L-R2).

## 21. Open points for the lead

All six decided as recommended (lead, 2026-12-17).

1. **Pipeline place.** At the end (recommended: the derivation convention of P6-00 5.3, and `--until` and the stage lists of every earlier stage stay as they are). The alternative, after `regions`, would give geography-only worlds rock too; no current reader needs that.
2. **Fragments.** Only single-cell specks are cleaned (5.3); RC3 bounds the rest. Recommend accepting; if validation sees larger fragments, a component pass can follow without changing the field.
3. **Flat tuning fields** (59 scalars) in place of arrays, so the loader needs no new field type. Recommend keeping.
4. **Two composites** (`rock`, `rock_type`) in place of one with an option. Recommend two: no new CLI option.
5. **Steering strength.** The shipped k values give at most about ×1.2 to ×1.3 in the mountains (6.3 example). Recommend accepting the k values as first proposals, with the one calibration round of 17.
6. **Lowland types.** Every district gets a type, lowland included, so P6-08 always finds building stone; the steering by height makes lowland types limestone-leaning. Recommend this reading and leaving it to P6-08 to say whether stone is carried from the nearest rock district.

## 22. Questions for Paul

None. The shares are the 3D track's, and the steering and the floor follow the lead's leaning and Paul's "no boring worlds".

## Revision notes

- r1 (2026-12-17): first text.
- r2 (2026-12-17): lead rulings after the test writer's census of 200 worlds. L-R2: the speckle pass cleaned almost nothing (extra pieces median 6, at most 12, all single cells at junctions or the map's edge), so it now cleans every cell without a 4-neighbour of its own district. L-R3: the upper bound of RC8 is 220.
