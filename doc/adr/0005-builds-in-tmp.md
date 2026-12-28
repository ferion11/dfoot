# 0005: Build and test output lives in /tmp/dfoot

- **Status:** Accepted
- **Date:** 2026-12-28

## Context

The maintainer wants only source files in the source directory.

## Decision

- The scripts write to `${DFOOT_OUT:-/tmp/dfoot}`, and CI does the same.
- `scripts/make-appimage.sh` builds a copy of the sources, because meson
  downloads subprojects into the source directory.

## Consequences

- `/tmp` may be emptied at a reboot: build again.
- Where fcft, tllist or wayland-protocols are missing or too old, meson still
  downloads them into `subprojects/`, which git ignores.
