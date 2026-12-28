# Contributing to dfoot

[AGENTS.md](AGENTS.md) is the single source of truth for how to work on this
project: commands, invariants, conventions and the definition of done. It
applies to humans and AI agents alike.

Quick start:

```sh
scripts/build.sh gcc            # build and test, in /tmp/dfoot/build/gcc
scripts/lint.sh --available
```

[INSTALL.md](INSTALL.md) lists the dependencies.

- Decisions about the design need an ADR, in [doc/adr](doc/adr/README.md).
- Every pull request fills in the checklist of the template.

## AI-assisted contributions

They are accepted here. You are responsible for what you submit: understand it,
test it, and say that it was assisted.

**This does not apply to foot.** The foot project forbids any use of generative
AI in contributions, including bug reports and comments. Do not send dfoot's
changes there, nor report dfoot's bugs there.
