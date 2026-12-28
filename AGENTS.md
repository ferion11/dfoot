# AGENTS.md: instructions for coding agents (and humans)

dfoot is a fork of the [foot](https://codeberg.org/dnkl/foot) Wayland terminal
with tabs, imported from [foot-tabs](https://github.com/joshuarosato/foot-tabs).
C11, meson, Linux only, MIT. Code, comments, docs and commits are in **English**.

## Commands

All output goes to **`/tmp/dfoot/`** (`$DFOOT_OUT` overrides it). Never create
build directories, caches or reports inside the repository. CI runs these same
scripts.

```sh
scripts/build.sh gcc               # configure + build + test (debug, -Werror)
scripts/build.sh asan              # ASan + UBSan; also: clang, release, minimal
tests/e2e/tabs.sh /tmp/dfoot/build/asan   # tabs, in a headless compositor
tests/e2e/menu.sh /tmp/dfoot/build/asan   # the same, with the mouse
scripts/lint.sh --available        # without --available, a missing tool fails
scripts/fuzz.sh config [seconds]   # configuration parser (clang)
scripts/fuzz.sh vt [seconds]       # VT parser, grid, sixels, selections (clang)
scripts/make-appimage.sh           # -> /tmp/dfoot/appimage/out
tests/e2e/appimage.sh <AppImage>
meson test -C /tmp/dfoot/build/gcc uri    # one test
/tmp/dfoot/build/gcc/dfoot         # run it
```

The e2e tests need `wtype`, `wl-clipboard`, `grim`, and `sway` or `fluxland`.
They have their own runtime and home directories, and do not touch the user's
session.

## Layout

| Path | Contents |
|---|---|
| `*.c`, `*.h` | the terminal; `tabs.c` has the tabs, `client.c` is `dfootclient` |
| `tests/` | unit tests and fuzzers; `tests/e2e/` end-to-end |
| `scripts/` | build, test and release scripts; code generators |
| `packaging/appimage/` | `AppRun` |
| `doc/` | man pages (`*.scd`); `doc/adr/` decisions |

## Invariants (each comes from an ADR in `doc/adr/`)

1. **No conflict with foot** (0002): nothing is installed under a name foot
   uses, and foot's configuration and sockets are never used. Checked by the
   test `install`.
2. **Applications see foot** (0003): `TERM`, XTVERSION and the DA replies.
   `foot_version` in `meson.build` is the upstream base.
3. **Stay close to upstream** (0004): do not rename C identifiers (`foot_*`,
   `FOOT_*`), and do not reformat or restructure inherited code.
4. **Outputs outside the repository** (0005): `git status` stays clean.
5. **Linux only** (0006): inherited BSD code is kept, untested.

To break one, write a new ADR first and get the maintainer's approval.

## Conventions

- Style of the surrounding code: 4 spaces, about 70-80 columns, return type on
  its own line. See `.editorconfig`.
- Commits: [Conventional Commits](https://www.conventionalcommits.org/)
  (`fix(config): ...`), one logical change each. Work on a branch (`feat/...`,
  `fix/...`); never directly on `master`. Imported commits keep their message
  and author, with the origin (`cherry-pick -x`).
- Do not push, tag or open pull requests unless the maintainer asks.

## Definition of done

- [ ] `scripts/build.sh gcc` and `asan` pass, without new warnings
- [ ] Bug fix: a test that fails without it. New behaviour: a test
- [ ] Tabs, input or windows changed: `tests/e2e/tabs.sh` and `menu.sh` pass
      with `asan`
- [ ] Configuration parser changed: `scripts/fuzz.sh config` passes
- [ ] VT parser, grid, sixels or selections changed: `scripts/fuzz.sh vt`
      passes; crashes found get a case in `tests/test-vt.c`
- [ ] `scripts/lint.sh` clean
- [ ] New option or key binding: `dfoot.ini`, `doc/dfoot.ini.5.scd`,
      `tests/test-config.c`
- [ ] `CHANGELOG.md` (Unreleased); an ADR if a decision was made

## Importing from upstream

```sh
git remote add --no-tags foot https://codeberg.org/dnkl/foot.git
git remote add --no-tags foot-tabs https://github.com/joshuarosato/foot-tabs.git
git cherry-pick -x <commits>
```

git follows the renamed files. Then look for new user-visible names
(`git diff | grep -w foot`), and when moving to a new foot release, update
`foot_version`.

## Releasing

1. On a branch: `version` in `meson.build`, and in `CHANGELOG.md` rename
   `## [Unreleased]` to `## [X.Y.Z] - YYYY-MM-DD` (update the index).
2. Merge to `master`, push, and wait for CI to be green.
3. `git tag -a vX.Y.Z -m "dfoot X.Y.Z" && git push origin vX.Y.Z`:
   `release.yml` builds and publishes the AppImage.
