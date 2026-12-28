# dfoot identity, process and CI — implementation plan

**Goal:** implement `../specs/2026-12-28-dfoot-identity-design.md` on branch
`feat/dfoot-identity`. Executed natively, one commit per task.

## Constraints

- All output under `/tmp/dfoot`; `git status` clean after build and test.
- Upstream URLs, copyright, LICENSE and released CHANGELOG sections unchanged.
- Kept as `foot`: `TERM`, `foot.info`, XTVERSION, DA replies, C identifiers.

## Tasks

- [x] **1. Rename.** `git mv` the packaging, doc, completion and icon files;
  change the names in C strings, meson and docs. Test:
  `scripts/check-install.sh` (no path shared with foot, no terminfo).
- [x] **2. Version.** `generate-version.sh` takes the dfoot version and the
  foot base; only `v*` tags count. Test: `--version`; XTVERSION `foot(1.29.0)`.
- [x] **3. Unit tests and fuzzer.** `tests/test-{uri,base64,tokenize}.c`,
  `tests/fuzz-config.c` behind `-Dfuzz=true`.
- [x] **4. Headless tab test.** `tests/e2e/tabs.sh`, Sway + wtype.
- [x] **5. Scripts.** `scripts/{build,lint,fuzz}.sh`: CI runs the same commands
  as a developer.
- [x] **6. AppImage.** `scripts/make-appimage.sh`, AppRun, release scripts and
  their test. An instance spawned by the AppImage must outlive its parent;
  `APPIMAGE`, `APPDIR`, `ARGV0` and `OWD` must not leak into the shell.
- [x] **7. Workflows.** `ci.yml`, `appimage-build.yml`, `appimage.yml`,
  `release.yml`; old CI removed.
- [x] **8. Process documents.** README, INSTALL, CONTRIBUTING, AGENTS,
  SECURITY, ADRs, templates.

## Review focus

- foot and dfoot servers running at once: separate sockets.
- Only `~/.config/foot/foot.ini` present: dfoot ignores it.
- AppImage on a system without foot's terminfo: the shell still finds it.
- Upstream numeric tags (`1.29.0`) in the clone: never dfoot's version.
- Tag that does not match the project version: refused before building.
