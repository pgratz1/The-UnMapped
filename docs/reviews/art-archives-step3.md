# Art archives, step 3: the art leaves the repository (2026-12-20)

Branch `build/art-archives`; steps 1 and 2 of `docs/handoff-art-archives.md` were merged earlier.

**Removed:** 409 files, 282,411,779 bytes (terrain 15 sets, vegetation, rock), every one verified byte-identical (`cmp`) to its member of the local copies of `unmapped-art-{terrain,vegetation,rock}-v1.zip` (installed with `tools/ci/fetch-art.sh --from ~/Dropbox/UnMapped-Art`, which also checked size and SHA-512 against the pin). No file differed or was missing; the archives hold no stale text (only `NOTICES/` copies, which nothing reads). No new archive version is needed.

**Stays in git (10 files, 340 KB):** `game/assets/CREDITS.txt`, each set's `manifest.toml` and `LICENSE-*.txt`, and `.gdignore` of terrain and vegetation. `.gitattributes` and `.gitignore` need no change.

**Other changes:** `UNMAPPED_ART_SOURCE` now defaults to `fetched` (`gdext/cmake/UnmappedArt.cmake`; `checkout` stays for older branches); CI's two `gdext` jobs restore, fetch and verify the art (the `if: false` switches are gone) and pass `-DUNMAPPED_ART_ROOT`; `gdext/README.md` and `CLAUDE.md` (Godot extension section) say where the art lives and how to fetch it. `extern/README.md` does not mention the art. No change under `gdext/src/`.

**Fresh clone:** `git clone`, then `tools/ci/fetch-art.sh` (about 283 MB to `~/.cache/the-unmapped/assets/`), then configure with `-DUNMAPPED_BUILD_GDEXT=ON`; configure stops with that command if an archive is missing. A build without the extension needs no art.

**Clone size.** The working tree falls by 282 MB (to 340 KB). The pack does not shrink: history still holds the art. Measured: `size-pack` 382.6 MiB; the 438 art blobs are 283,967,517 bytes on disk (about 271 MiB, 300,755,277 bytes raw). A history rewrite (filter the art out of all commits) would leave about 110 MiB, a saving of about 270 MiB for every new full clone and about the same for the Dropbox-synced `.git`. Not done; Paul's question.

**Checks** (`linux-gcc-release`, extension and Terrain3D on, art fetched, machine at load 8 to 11 from other work):
see the results block below.

- Fetch from the pin (`--from` the Dropbox copies): three sets installed and verified. `linux-gcc-release` configure with `UNMAPPED_BUILD_GDEXT=ON UNMAPPED_BUILD_TERRAIN3D=ON` (default `fetched`), build 198 s for the re-link after a 50-minute first build.
- `ctest -R gdext`: `gdext-headless-check` passed (145 s), `gdext-prop-room-check` passed (4.9 s), `gdext-vr-script-check` passed (0.4 s), `gdext-terrain-tests` passed (126 s; reads `terrain/` through the fetched tree), all from the fetched art.
- `gdext-terrain-check` did NOT pass in four runs, each time on a different timing-dependent check, none about art: run 1 (593 s) `T253` walk-query budget (max 3.03 ms, load average 11); run 2 timed out one 512 water step (load); runs 3 and 4 (71 to 78 s into the check, load 6 to 9) `T264` fen-edge step 734 to 1000 per mille against the bound 17, where run 1 read 16 on the same world and code. T264 walks 0.25 m steps through `wind_update`, apparently time-smoothed per call, so it varies with frame timing. Every art-reading step before the failing ones (texture sets, vegetation models and levels of detail, rock, the 512 and 1024 worlds) passed. `gdext/src/` is unchanged by this branch. For the 3D track to trace; the check should be run on a quiet machine before the merge decision. Logs: `~/.cache/the-unmapped/out/art-archives/{gdext,terrain2,terrain3,terrain4}.log`.
- Plain `linux-gcc-release` configure (no extension): no art needed; `ctest -R 'partition|worldgen-cli-version'` 3 of 3 passed (6.4 s).
