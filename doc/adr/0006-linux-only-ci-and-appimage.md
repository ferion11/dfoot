# 0006: Linux only; CI and AppImage on GitHub Actions

- **Status:** Accepted
- **Date:** 2026-12-28

## Context

foot also supports the BSDs, and uses Woodpecker and SourceHut. dfoot is on
GitHub, and is only used on Linux.

## Decision

- CI builds on Arch (the newest compilers and libraries) and on Ubuntu 24.04 (the
  oldest supported ones). Code for the BSDs is kept, to stay close to upstream.
- Workflows only call scripts from the repository.
- The AppImage is the only binary published: a pre-release for every push to
  `master`, and a release for every tag `vX.Y.Z`.
- It is built on Ubuntu 24.04: older versions lack libxkbcommon 1.6. It needs
  glibc 2.39.
- fcft and tllist are linked statically, from the versions pinned in
  `subprojects/*.wrap`.

## Consequences

- A new compiler on Arch may break the build with new warnings: fix them, or
  disable that one, rather than drop `-Werror`.
- In the AppImage, new instances are started through `$APPIMAGE`, since the
  file system of the first one is unmounted when it exits.
