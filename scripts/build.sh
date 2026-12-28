#!/usr/bin/env bash
# Configures, builds and tests one variant, in ${DFOOT_OUT:-/tmp/dfoot}/build.
# CI runs this same script.
#   scripts/build.sh <gcc|clang|asan|release|minimal> [meson options]
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
out=${DFOOT_OUT:-/tmp/dfoot}

usage() { sed -n '2,4s/^# *//p' "$0" >&2; exit 2; }
variant=${1:-}
[[ -n $variant ]] || usage
shift

options=(--prefix=/usr -Dsystemd-units-dir=/usr/lib/systemd/user)
case $variant in
    gcc) export CC=gcc; options+=(--buildtype=debug) ;;
    clang) export CC=clang; options+=(--buildtype=debug) ;;
    asan)
        # GCC has false positives in xmalloc.c with the sanitizers enabled
        export CC=gcc
        options+=(--buildtype=debugoptimized -Dwerror=false
                  "-Db_sanitize=address,undefined")
        ;;
    release) options+=(--buildtype=release -Db_lto=true) ;;
    # Everything optional disabled
    minimal)
        options+=(--buildtype=release -Dime=false -Dgrapheme-clustering=disabled
                  -Ddocs=disabled -Dthemes=false -Dutmp-backend=none)
        ;;
    *) usage ;;
esac

build=$out/build/$variant
reconfigure=()
[[ ! -f $build/build.ninja ]] || reconfigure=(--reconfigure)
meson setup "${reconfigure[@]}" "${options[@]}" "$@" "$build" "$repo"
meson compile -C "$build"
meson test -C "$build" --print-errorlogs
"$build/dfoot" --version
"$build/dfootclient" --version
