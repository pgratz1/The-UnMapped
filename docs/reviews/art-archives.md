# Art archives, steps 1 and 2 (build engineer, 2026-12-16)

Brief: `docs/handoff-art-archives.md`. Branch `build/art-archives`. The art is **still in `game/assets/`**; nothing was removed, nothing merged, nothing uploaded. No world byte, no generator code.

## What was built

| File | Role |
| --- | --- |
| `tools/ci/art-archives.pin` | One line per archive: set, version, size, SHA-512, addresses. Addresses are the placeholder `UNSET`. |
| `tools/ci/make-art-archives.py` | Makes the archives from `game/assets/` (default output `~/.cache/the-unmapped/out/art-archives/`, refuses the source tree), rewrites size and digest in the pin file. |
| `tools/ci/fetch-art.sh` | Fetch, verify, install (`--art-dir`, `--from FOLDER`, `--set`, `--print-dir`, `--pin-hash`). POSIX sh, needs curl (not with `--from`), sha512sum or shasum, unzip or Python 3. |
| `gdext/cmake/UnmappedArt.cmake`, `assemble_art.cmake` | Cache options `UNMAPPED_ART_SOURCE` (`checkout` default, or `fetched`) and `UNMAPPED_ART_ROOT`; sets `UNMAPPED_ART_DIR`. |
| `gdext/cmake/assemble_project.cmake`, `gdext/CMakeLists.txt` | The run copy's `assets` link points at the art tree when `fetched`; `UNMAPPED_ART_DIR` is a compile definition of `gdext-terrain-tests`. |
| `gdext/tests/{credits,species,species_v9,texture_set,vegetation_lods}_test.cpp` | Read `UNMAPPED_ART_DIR` instead of `game/assets`. |
| `.github/workflows/ci.yml` | Cache and fetch steps in the `gdext` job, switched off with `if: ${{ false }}`. |
| `gdext/README.md` | New section "Art archives". |

**Archive contents.** `unmapped-art-<set>-v<N>.zip` holds every file in a sub-folder of the set (`<set>/<folder>/...`, which includes the 12 rock `.import` files) and a member `SHA512SUMS`. Files directly in a set folder (`manifest.toml`, `LICENSE-*.txt`, `.gdignore`) and `CREDITS.txt` stay in git, where the build reads them; copies of the manifest, licence texts and `CREDITS.txt` go into the archive's `NOTICES/` folder (lead, 2026-12-16), because 58 vegetation assets are CC BY and an archive with its own public link must carry its credits. That changed the digests after the check runs above; the art files are the same byte for byte, and the fetch script was run again on the final archives. Zip, stored (not deflated, so the bytes do not depend on the zlib version; the art is already compressed), members sorted, time 1980-01-01, mode 0644. Making them twice gave identical digests. Git Bash unpacks them with `unzip` or `python -m zipfile`, as `fetch-godot.sh` does.

**Install.** `<art dir>/<set>-v<N>/` (default `~/.cache/the-unmapped/assets`, `%LOCALAPPDATA%\the-unmapped\assets`). The script checks size and SHA-512 of the zip, unpacks to a scratch folder, checks every file against `SHA512SUMS` (and that no other file is there), then renames the folder into place.

**Run copy.** In `fetched` mode the build assembles `<build>/art/`: the checkout's manifests, licence texts, `.gdignore` and `CREDITS.txt` copied, one symlink (Windows: junction) per art folder. The run copy links `assets/` to it. Tests read the same tree, so `credits_test` compares the checkout's `CREDITS.txt` with the manifests of the same tree.

**Missing archive.** Configure stops: "UNMAPPED_ART_SOURCE=fetched, but these art archives are not installed: ... Install them with tools/ci/fetch-art.sh (...)". A build without `UNMAPPED_BUILD_GDEXT` never reads the art (checked: configure with `fetched` and no extension succeeds).

## Archives (`~/.cache/the-unmapped/out/art-archives/`)

| Archive | Bytes | SHA-512 (first 16) |
| --- | --- | --- |
| `unmapped-art-terrain-v1.zip` | 194,139,427 | 4c2028d12eb2aa6c |
| `unmapped-art-vegetation-v1.zip` | 79,263,945 | 124d28d26c574f26 |
| `unmapped-art-rock-v1.zip` | 9,532,002 | 0ab5007a90edfd57 |

Full digests are in the pin file.

## Tests

- Script: fresh install from a local folder (3 sets, exit 0); second run does nothing ("already installed and verified"); one installed jpg altered: stops, exit 1, file untouched; one byte of an archive altered: refused before unpacking (digest), nothing installed; no folder and `UNSET`: plain message, exit 1; `--art-dir` inside the source tree: exit 2; configure with an empty art root: the message above.
- `linux-gcc-release` with `-DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON`, targets `worldgen-cli unmapped_gdext gdext-terrain-tests gdext-trace`:
  - from the checkout's art: `gdext-headless-check` 244 s, `gdext-terrain-check` 481 s, `gdext-terrain-tests` 229 s, `gdext-prop-room-check` 3 s, `gdext-vr-script-check` 2 s, all passed (machine under load, `-j 2`).
  - from the fetched copy (`-DUNMAPPED_ART_SOURCE=fetched`, run copy `assets` linked to `<build>/art`): all five passed: headless 217 s, prop room 3 s, VR script 2 s, and after one rerun each alone (first run: the terrain check hit its own 120 s step limit at `--at-water stream` and the unit tests the 300 s CTest limit, both under load with another agent building; no art error) terrain check 463 s and unit tests 99 s. A first fetched run found a real defect in `UnmappedArt.cmake` (the archive list's `;` was split twice, so only terrain was linked); fixed with a `|` separator.
- Determinism lint: self-test and default scope pass (0 findings).

## Clone size

Pack of the repository today: 351 MiB; 271 MiB of it are the objects of `game/assets/` (all history holds one version of each file). Working tree: 271 MB less once removed. Removing the art in a commit leaves the pack at 351 MiB for every clone; a history rewrite (not proposed unless Paul asks) would bring a fresh clone to about 80 MiB. After step 3 a fresh checkout: working tree about 271 MB smaller; plus, for the 3D checks, a one-time 283 MB fetch (cached in CI). CI times for the `gdext` jobs, cold and warm cache: open until the addresses exist.

## What V3D-14 will need

`origin/v3d/14-atmosphere` changes no art file, no manifest and no `CREDITS.txt`. Its `gdext/CMakeLists.txt` hunks only add source files to the lists, and its `terrain_check.cmake` changes do not touch art paths, so the merge with this branch should be textual-clean except possibly neighbouring lines of `gdext/CMakeLists.txt`. After step 3 on `main`, the track must: (1) merge `main` before its next stage; (2) if it adds or changes art files, run `tools/ci/make-art-archives.py`, raise the version in the pin line (a new version, never an edit), and commit the pin file and manifests, since the lead publishes the archives; (3) read art in new tests through `UNMAPPED_ART_DIR`, never `UNMAPPED_SOURCE_DIR/game/assets`; (4) tools under `gdext/tools/vegetation_prep` and `tools/asset-test` still read `game/assets/` and need a note or an `--assets` option once the art is gone (not changed here).

## Step 3 checklist (removal commit)

1. Land between two 3D stages; the track merges `main` first.
2. The owner has created the links; put them in `art-archives.pin`; run `fetch-art.sh` from them to prove the digests.
3. Remove sub-folders of `game/assets/{terrain,vegetation,rock}/`, keep `manifest.toml`, `LICENSE-*.txt`, `.gdignore`, `CREDITS.txt`.
4. Flip the default in `gdext/cmake/UnmappedArt.cmake`: `set(UNMAPPED_ART_SOURCE "checkout" ...)` becomes `"fetched"` (one word).
5. Switch on the two CI steps (`if: ${{ false }}` to `true`), pass `-DUNMAPPED_ART_SOURCE=fetched -DUNMAPPED_ART_ROOT="$ART_DIR"` is then unnecessary except the root; measure the cold and warm times.
6. `.gitattributes`: the `game/assets/** -text` rules stay for the manifests; nothing to change.
7. Update `gdext/README.md` (older art paragraphs), `CLAUDE.md`, `extern/README.md` (does not mention the art).

## Proposed CLAUDE.md wording (not edited)

Replace "Art is vendored under `game/assets/terrain/` and `game/assets/vegetation/` (about 255 MB ...)" with: "Large art lives in versioned archives pinned by SHA-512 in `tools/ci/art-archives.pin` and installed by `tools/ci/fetch-art.sh`; `game/assets/` holds only the licence manifests, licence texts and `CREDITS.txt`." In "Build and test" add: "Art for the viewer: run `tools/ci/fetch-art.sh` once (like `fetch-godot.sh`); `-DUNMAPPED_ART_SOURCE=checkout|fetched` and `-DUNMAPPED_ART_ROOT=<dir>` choose the source; a missing archive stops configure with the command to run. The `build` CI jobs never fetch art."

## Open points

- The owner creates the public links (Dropbox direct-download addresses; check that `curl -L` receives the file bytes, not a web page) and puts them in the pin file; the mirror is one more address on the line.
- Questions for Paul (not added to the questions file by this branch): rewrite history to save about 270 MiB per clone?
- Generated props: the manifest fields `generated = true` and `baker = "<name>"` and the set name `props-generated` are documented; no archive exists.
- Windows: the script and CMake junction code are untested here (no Windows runner on this branch).
- A built `fetched` tree keeps copies of manifests; a manifest edit shows up after the next build of the extension.
