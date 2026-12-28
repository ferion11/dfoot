# dfoot identity, process and CI — design

Approved by the maintainer on 2026-12-28.

## Intent

dfoot is a fork of foot 1.29.0 plus the foot-tabs commits. It must be
installable next to the distribution's foot without conflicts, have its own
documentation and engineering process, and be built, tested and packaged by
GitHub Actions.

## Goals

1. **Names.** Programs `dfoot` and `dfootclient`; configuration
   `dfoot/dfoot.ini` (foot's is never read); sockets, app-ids, systemd units,
   desktop files, icons, completions, man pages, themes and documentation
   directories all use dfoot. No installed path collides with foot's.
2. **Terminal identity stays foot's.** `TERM=foot`, and XTVERSION and the
   secondary/tertiary DA replies report foot and the upstream base version
   (1.29.0): programs enable features by them. dfoot installs no terminfo by
   default; the AppImage carries a copy.
3. **Version.** Own SemVer from 0.1.0; `--version` also states the foot base.
4. **Process.** AGENTS.md, ADRs in `doc/adr`, Conventional Commits, issue and
   PR templates, builds only under `/tmp/dfoot`.
5. **Tests.** Unit tests (URI, base64, tokenizer), configuration fuzzer,
   headless tab test, installed-files check.
6. **CI.** Linux only: GCC, Clang, ASan/UBSan (Arch), minimum versions
   (Ubuntu 24.04), lint, fuzzing. Woodpecker, `.builds` and `.forgejo` go.
7. **AppImage.** Continuous pre-release for every push to `master`; a release
   for a tag `vX.Y.Z` with notes from the CHANGELOG. Built on Ubuntu 24.04,
   because libxkbcommon >= 1.6 is required: glibc 2.39+.

## Non-goals

- Renaming C identifiers (`foot_exe`, `FOOT_*`) or reformatting inherited code.
- Removing BSD code paths: kept, unsupported.
- Reading or migrating foot's configuration.

## Approaches

- **Rename every user-visible name, keep internal ones** (chosen): coexists
  with foot, upstream fixes still cherry-pick cleanly.
- Rename the C code too: every later import would conflict.
- Rename only the executables: config, sockets and man pages would collide.
