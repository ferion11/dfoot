#!/usr/bin/env bash
# End-to-end test of the AppImage: what differs from an installed dfoot.
#   tests/e2e/appimage.sh <dfoot.AppImage>
# Set APPIMAGE_EXTRACT_AND_RUN=1 where FUSE is not available.
set -euo pipefail

appimage=$(realpath "${1:?usage: appimage.sh <dfoot.AppImage>}")

# shellcheck source=tests/e2e/lib.sh
. "$(dirname "$0")/lib.sh"

"$appimage" --version | tee "$tmp/version.txt"
grep -q '^dfoot version: ' "$tmp/version.txt" || fail "--version"
ln -s "$appimage" "$tmp/dfootclient"
grep -q '^dfootclient version: ' <<< "$("$tmp/dfootclient" --version)" ||
    fail "a link named dfootclient does not run dfootclient"
ok "dfoot and dfootclient"

"$appimage" > "$tmp/dfoot.log" 2>&1 &
pid=$!
pids+=("$pid")
sleep 3
first=$(shell_pid)

cat > "$tmp/env.sh" << 'EOF'
{
    [ -z "${APPIMAGE+x}${APPDIR+x}${ARGV0+x}${OWD+x}" ] || echo "AppImage variables leaked"
    [ -f "${TERMINFO_DIRS##*:}/f/foot" ] || echo "no terminfo in $TERMINFO_DIRS"
    echo "done"
} > "$1.tmp"
mv "$1.tmp" "$1"
EOF
type_line "sh $tmp/env.sh $tmp/env"
wait_for "the environment" has_file "$tmp/env"
[[ $(cat "$tmp/env") == "done" ]] || fail "$(cat "$tmp/env")"
ok "clean environment, bundled terminfo"

# The AppImage is unmounted when the first instance exits
key ctrl shift n
sleep 3
second=$(shell_pid)
[[ $first != "$second" ]] || fail "spawn-terminal did not open a new window"
pids+=("$second")
kill -HUP "$first"
wait_for "the first instance to exit" gone "$pid"
sleep 0.5
[[ $(shell_pid) == "$second" ]] || fail "the new instance did not survive the first"
key ctrl shift t
sleep 0.5
[[ $(shell_pid) != "$second" ]] || fail "no new tab in the new instance"
ok "a spawned instance outlives the first one"
type_line exit
type_line exit

check_sanitizers
echo "all passed ($compositor)"
