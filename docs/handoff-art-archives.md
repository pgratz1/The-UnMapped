# Hand-off brief: art archives outside the repository

Written from the design conversation on 2026-12-16 for the build's lead, who passes it to the build engineer and agrees the timing with the 3D track. Read `CLAUDE.md` first; it applies in full. This changes where art files live. It changes no world byte and no generator code.

## The decision

Paul, 2026-12-15 (design doc sections 7 and 12): large art files live outside the repository, as versioned archives pinned by digest and fetched by a script. His reasons: the project will need many more models and textures, the checkout sits in a synced folder, and every clone and CI job pays for the art today (about 271 MB in `game/assets/`, 419 files).

Git LFS was considered and set aside: its free quota of bandwidth would be spent by CI, and the files would still land in the synced checkout.

## What to build

1. **Archives.** One archive per asset set (today: terrain, vegetation, rock), each with a version in its name. Use a format the fetch script can unpack on Linux and on Windows from Git Bash with the tools `fetch-godot.sh` already needs.
2. **A pin file in the repository.** For each archive: its name, its version, one or more addresses, its size and its SHA-512 digest. The licence manifests (`manifest.toml` per set) and the generated `CREDITS.txt` stay in git, so the licence record is reviewed like code.
3. **A fetch script**, modelled on `tools/ci/fetch-godot.sh`: it downloads each archive, checks it against the digest, unpacks it under the build root (`tools/` or a new `assets/` beside it), and verifies the unpacked files. When the files are there and match it does nothing; when an installed file does not match it stops and touches nothing. It is run by a person or by CI, never by the build (hard rule 5).
4. **The run copy.** The build already assembles a run copy of the Godot project in the build tree with one link per entry of `game/`. Add the fetched art to that copy at the path the loaders expect, so `game/assets/` in the checkout holds only the manifests and credits.
5. **Tests and checks that read the art.** `gdext-terrain-tests` reads `game/assets/` and the credits test compares `CREDITS.txt` with the manifests. Point them at the fetched location, and make a missing archive a clear configure-time message that names the fetch script, the way a missing Godot editor is handled.
6. **CI.** The `gdext` jobs fetch the archives with a cache keyed on the pin file, re-verified when restored. The `build` jobs need no art and must not fetch it.

## Hosting

- **Now:** Paul's Dropbox, as public links he creates. The pin file's addresses point there.
- **Before a public release:** mirror the same archives to GitHub Releases of this repository and list both addresses. Each file must stay under 2 GB.

The script should try the listed addresses in order, so a mirror is a one-line change.

## Generated props

Props made with the AI asset pipeline are exported with a baker licensed for research and evaluation only (design section 1). Keep them in an archive of their own, apart from the CC0, CC BY and CC BY-SA art, with a manifest entry that marks each prop as generated and names the baker. A commercial release would then replace one archive.

## Order of work

1. Agree the timing with the 3D track: its branches read `game/assets/` today, and the move should land between two of its stages, not during one.
2. Build the pin file, the script and the run-copy link on a branch, with the art still in the repository, and show that the 3D checks pass from the fetched copy.
3. Remove the art from `game/assets/` in one commit that leaves the manifests and credits. Do not rewrite history to shrink old clones unless Paul asks; say in the report what a rewrite would save.
4. Update `gdext/README.md`, `extern/README.md` if it mentions the art, and the build sections of `CLAUDE.md`.

## What to report

A short review in `docs/reviews/`: the archive list with sizes and digests, the measured clone size before and after, CI time for the `gdext` jobs with a cold and a warm cache, and anything in the 3D track that had to change. Questions for Paul go in `docs/questions-for-paul.md` as usual; one to expect is whether to rewrite history.

## Not in scope

Changing any asset, its licence record or the licence policy; moving `game/data/` (it is small and part of the world's content hash); any change under `worldgen/`.
