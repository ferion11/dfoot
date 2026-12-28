#!/usr/bin/env bash
# Fuzzes the configuration parser with libFuzzer (clang). The corpus is kept in
# ${DFOOT_OUT:-/tmp/dfoot}/fuzz, and seeded with dfoot.ini and the themes.
#   scripts/fuzz.sh [seconds]
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
out=${DFOOT_OUT:-/tmp/dfoot}
seconds=${1:-60}
build=$out/build/fuzz

reconfigure=()
[[ ! -f $build/build.ninja ]] || reconfigure=(--reconfigure)
CC=clang meson setup "${reconfigure[@]}" --buildtype=debugoptimized -Dwerror=false \
  -Dfuzz=true -Db_lundef=false -Db_sanitize=address,undefined "$build" "$repo"
meson compile -C "$build" fuzz-config

mkdir -p "$out/fuzz/"{corpus,seeds,crashes}
cp "$repo"/themes/* "$out/fuzz/seeds/"
# The template has every option commented out
sed 's/^# *\([a-z0-9-]*=\)/\1/' "$repo/dfoot.ini" > "$out/fuzz/seeds/dfoot.ini"
"$build/tests/fuzz-config" -max_total_time="$seconds" -timeout=10 \
    -print_final_stats=1 -artifact_prefix="$out/fuzz/crashes/" \
    "$out/fuzz/corpus" "$out/fuzz/seeds"
