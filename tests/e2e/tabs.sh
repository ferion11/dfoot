#!/usr/bin/env bash
# End-to-end test: runs dfoot in a headless Wayland compositor, with its own
# runtime and home directories, and drives it with a virtual keyboard.
#   tests/e2e/tabs.sh <build-dir>
set -euo pipefail

build=$(realpath "${1:?usage: tabs.sh <build-dir>}")
dfoot=$build/dfoot
client=$build/dfootclient

# shellcheck source=tests/e2e/lib.sh
. "$(dirname "$0")/lib.sh"

# --- standalone
"$dfoot" > "$tmp/dfoot.log" 2>&1 &
pid=$!
pids+=("$pid")
wait_for "the first shell" has_slaves 1
sleep 0.5
first=$(shell_pid)
ok "dfoot starts with its own configuration, ignoring foot's"

type_line "sh $tmp/probe.sh $tmp/probe"
wait_for "an XTVERSION reply" has_file "$tmp/probe"
grep -qE '^P>\|foot\([0-9]+\.[0-9]+\.[0-9]+\) TERM=foot ' "$tmp/probe" ||
    fail "terminal identity: $(cat "$tmp/probe")"
ok "applications see foot: $(cat "$tmp/probe")"

key ctrl shift t
wait_for "a second tab" has_slaves 2
second=$(shell_pid)
[[ $first != "$second" ]] || fail "the new tab is not focused"
ok "new tab"

key ctrl 1
[[ $(shell_pid) == "$first" ]] || fail "Control+1 did not go to the first tab"
key ctrl Next
[[ $(shell_pid) == "$second" ]] || fail "Control+PageDown did not go to the second tab"
key ctrl shift F3
[[ $(shell_pid) == "$first" ]] || fail "tab-last-used did not go back"
ok "switching tabs"

# The exit code of dfoot is that of its first tab: close the other one
key ctrl Next
key ctrl shift w
wait_for "the tab to close" has_slaves 1
[[ $(shell_pid) == "$first" ]] || fail "wrong tab focused after closing one"
ok "closing a tab"

type_line exit
wait_for "dfoot to exit" gone "$pid"
wait "$pid" || fail "dfoot exited with $?"
ok "exits with its last tab"

# --- server and client
"$dfoot" --server > "$tmp/server.log" 2>&1 &
pid=$!
pids+=("$pid")
wait_for "the server's socket" test -S "$XDG_RUNTIME_DIR/dfoot-$WAYLAND_DISPLAY.sock"
"$client" --no-wait > "$tmp/client.log" 2>&1
wait_for "a client window" has_slaves 1
sleep 0.5
key ctrl shift t
wait_for "a tab in the client window" has_slaves 2
type_line exit
wait_for "the tab to exit" has_slaves 1
type_line exit
wait_for "the window to close" has_slaves 0
kill "$pid"
wait_for "the server to exit" gone "$pid"
wait "$pid" || fail "the server exited with $?"
ok "server mode"

check_sanitizers
echo "all passed ($compositor)"
