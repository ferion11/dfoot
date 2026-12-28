# 0002: Installed and run-time names do not conflict with foot

- **Status:** Accepted
- **Date:** 2026-12-28

## Context

dfoot is used on systems that have foot, often from the distribution.

## Decision

- Everything installed is named after dfoot, or is in a directory that is.
- The configuration is `dfoot/dfoot.ini`, in the XDG directories. foot's
  is neither read nor migrated.
- Sockets are `dfoot-$WAYLAND_DISPLAY.sock` and `dfoot.sock`; the app-ids are
  `dfoot` and `dfootclient`.
- foot's terminfo is not installed by default.

## Consequences

- The test `install` (`scripts/check-install.sh`) checks the installed files,
  and `tests/e2e/tabs.sh` that foot's configuration is ignored.
- Those who come from foot copy their `foot.ini`; the format is the same.
