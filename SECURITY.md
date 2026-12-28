# Security policy

Report vulnerabilities privately, through GitHub's
[security advisories](https://github.com/ferion11/dfoot/security/advisories/new),
not in public issues. If the vulnerability also exists in foot itself, say so:
it has to be reported there too.

Only the latest release and `master` are supported.

A terminal processes untrusted output: anything a program, a remote host or a
file can print must not crash dfoot, corrupt its memory or run commands. The
configuration file and the user's environment are trusted.
