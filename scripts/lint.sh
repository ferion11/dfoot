#!/usr/bin/env bash
# Static checks that need no build. Fails if a tool is missing, so that CI
# never skips one silently; --available skips those not installed.
#   scripts/lint.sh [--available]
set -euo pipefail
cd "$(dirname "$0")/.."
available=${1:-}
status=0

run() { # <tool> <arguments...>
    if ! command -v "$1" > /dev/null; then
        if [[ $available == --available ]]; then
            echo "skipped: $1 is not installed"
        else
            echo "error: $1 is not installed" >&2
            status=1
        fi
        return
    fi
    echo "== $1"
    "$@" || status=1
}

mapfile -t scripts < <(git ls-files 'scripts/*.sh' 'tests/*.sh' 'packaging/*' generate-version.sh |
    xargs grep -lE '^#!.*(ba)?sh$')
run shellcheck -x "${scripts[@]}"
run desktop-file-validate dfoot.desktop dfootclient.desktop dfoot-server.desktop
run codespell
run ruff check --no-cache scripts tests/e2e
run mypy --cache-dir=/dev/null
run actionlint
exit "$status"
