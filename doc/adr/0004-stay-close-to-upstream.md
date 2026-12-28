# 0004: Stay close to upstream's code

- **Status:** Accepted
- **Date:** 2026-12-28

## Context

Most of the code is foot's, and its fixes should be easy to import. The same goes
for foot-tabs.

## Decision

- Only names the user sees are changed. C identifiers, macros and files like
  `foot.info` and `foot-features.c` keep theirs.
- Inherited code is not reformatted or restructured, and formatters and
  linters for C are not run on it.
- Commits are imported with `git cherry-pick -x`.

## Consequences

- `foot_*` in the code is not a leftover of the renaming.
- New code follows the style of the file it is in.
