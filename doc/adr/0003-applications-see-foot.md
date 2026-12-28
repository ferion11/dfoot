# 0003: Applications see foot

- **Status:** Accepted
- **Date:** 2026-12-28

## Context

Applications enable features by `TERM` and by the reply to XTVERSION or DA, some
comparing the version. `TERM=foot` is known to ncurses on most systems, so it
works over SSH.

## Decision

- `TERM` is `foot` by default.
- XTVERSION, and secondary and tertiary DA, reply as foot, with the version of
  the release dfoot is based on: `foot_version` in `meson.build`.
- dfoot's own version is only in `--version`. Its tags are `vX.Y.Z`; the tags
  without `v` in the repository are foot's.

## Consequences

- An application cannot tell dfoot from foot. If one ever has to, add something
  new rather than change these.
- The AppImage bundles the terminfo, searched after the system's.
