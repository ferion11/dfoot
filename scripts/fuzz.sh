#!/usr/bin/env bash
# Fuzzes a parser with libFuzzer (clang). The corpus is kept in
# ${DFOOT_OUT:-/tmp/dfoot}/fuzz.
#   scripts/fuzz.sh <config|vt> [seconds]
# config: the configuration parser, seeded with dfoot.ini and the themes
# vt: client output, resizes and selections, seeded with tests/fuzz-vt-seeds
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
out=${DFOOT_OUT:-/tmp/dfoot}
target=${1:-}
seconds=${2:-60}
build=$out/build/fuzz
work=$out/fuzz/$target

processes=1
options=()
case $target in
    config) ;;
    vt)
        # The input space is much larger
        processes=$(nproc)
        options=(-max_len=1500 -dict="$repo/tests/fuzz-vt.dict")
        ;;
    *) sed -n '2,6s/^# *//p' "$0" >&2; exit 2 ;;
esac

reconfigure=()
[[ ! -f $build/build.ninja ]] || reconfigure=(--reconfigure)
# Instruments the libraries too, not only the target itself
CC=clang meson setup "${reconfigure[@]}" --buildtype=debugoptimized -Dwerror=false \
  -Dc_args=-fsanitize=fuzzer-no-link \
  -Dfuzz=true -Db_lundef=false -Db_sanitize=address,undefined "$build" "$repo"
meson compile -C "$build" "fuzz-$target"

mkdir -p "$work/"{corpus,seeds,crashes}
if [[ $target == config ]]; then
    cp "$repo"/themes/* "$work/seeds/"
    # The template has every option commented out
    sed 's/^# *\([a-z0-9-]*=\)/\1/' "$repo/dfoot.ini" > "$work/seeds/dfoot.ini"
else
    cp "$repo"/tests/fuzz-vt-seeds/* "$work/seeds/"
fi

# Undefined behavior is an error, not just a message
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1

# The processes share the corpus. Not libFuzzer's -fork: its parent process
# itself crashes sometimes.
pids=()
trap 'kill "${pids[@]}" 2> /dev/null || true' EXIT
for ((i = 0; i < processes; i++)); do
    "$build/tests/fuzz-$target" -max_total_time="$seconds" -timeout=10 \
        -print_final_stats=1 -artifact_prefix="$work/crashes/" "${options[@]}" \
        "$work/corpus" "$work/seeds" > "$work/$i.log" 2>&1 &
    pids+=($!)
done

status=0
for ((i = 0; i < processes; i++)); do
    if wait "${pids[i]}"; then
        grep -E '^(Done|stat::number_of_executed_units)' "$work/$i.log" || true
    else
        status=1
        echo "--- process $i failed:"
        tail -n 100 "$work/$i.log"
    fi
done
exit "$status"
