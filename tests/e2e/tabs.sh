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

key shift Down
wait_for "a second tab" has_slaves 2
second=$(shell_pid)
[[ $first != "$second" ]] || fail "the new tab is not focused"
ok "new tab"

key ctrl 1
[[ $(shell_pid) == "$first" ]] || fail "Control+1 did not go to the first tab"
key shift Right
[[ $(shell_pid) == "$second" ]] || fail "Shift+Right did not go to the second tab"
key ctrl shift F3
[[ $(shell_pid) == "$first" ]] || fail "tab-last-used did not go back"
key shift Left
[[ $(shell_pid) == "$second" ]] || fail "Shift+Left did not wrap around"
key alt F1
[[ $(shell_pid) == "$first" ]] || fail "Alt+F1 did not go to the first tab"
ok "switching tabs"

# The first tab, moved to the left, becomes the last one
key ctrl Left
key ctrl 1
[[ $(shell_pid) == "$second" ]] || fail "Control+Left did not wrap around"
key ctrl Left
key ctrl 1
[[ $(shell_pid) == "$first" ]] || fail "Control+Left did not move the tab back"
key ctrl Right
key ctrl 1
[[ $(shell_pid) == "$second" ]] || fail "Control+Right did not move the tab"
key ctrl 2
key ctrl Right
key ctrl 1
[[ $(shell_pid) == "$first" ]] || fail "Control+Right did not wrap around"

# Keyboard input goes to the name, not to the shell
key shift Up
type_line "exit"
[[ $(shell_pid) == "$first" ]] || fail "Shift+Up did not rename the tab"
ok "moving and renaming tabs"

# The exit code of dfoot is that of its first tab: close the other one
key shift Right
key ctrl shift w
wait_for "the tab to close" has_slaves 1
[[ $(shell_pid) == "$first" ]] || fail "wrong tab focused after closing one"
ok "closing a tab"

type_line exit
wait_for "dfoot to exit" gone "$pid"
wait "$pid" || fail "dfoot exited with $?"
ok "exits with its last tab"

# --- the first tab is closed before the others
"$dfoot" > "$tmp/first.log" 2>&1 &
pid=$!
pids+=("$pid")
wait_for "the first shell" has_slaves 1
sleep 0.5
key shift Down
wait_for "a second tab" has_slaves 2
is_dark || fail "the initial theme is not the dark one: $(background)"
kill -USR2 "$pid"
sleep 0.3
is_light || fail "SIGUSR2 did not switch the active tab's theme"
key ctrl 1
is_light || fail "SIGUSR2 did not switch the background tab's theme"
key shift Down
wait_for "a third tab" has_slaves 3
is_light || fail "a new tab does not have the current theme"
ok "theme signals switch all tabs"

# The first tab's client ignores SIGHUP: it has no window, but still exists
key ctrl 1
type_line "trap '' HUP; exec sh -c 'echo \$\$ > $tmp/stubborn; while :; do sleep 1; done'"
wait_for "a client that ignores SIGHUP" has_file "$tmp/stubborn"
key ctrl shift w
kill -USR1 "$pid"
sleep 0.3
is_dark || fail "SIGUSR1 did not switch theme"
kill -KILL "$(cat "$tmp/stubborn")"
wait_for "the first tab to be destroyed" has_slaves 2
kill -USR2 "$pid"
sleep 0.3
is_light || fail "SIGUSR2 did not switch theme"
ok "theme signals after closing the first tab"

# Close a tab while the clipboard's owner has not sent the data yet
printf 'slow' | wl-copy
sleep 0.3
owner=$(pgrep -n -x wl-copy)
kill -STOP "$owner"
key ctrl shift v
key ctrl shift w
wait_for "the tab to close" has_slaves 1
sleep 2.5 # the paste times out after 2 s
kill -CONT "$owner"
kill "$owner"
gone "$pid" && fail "dfoot is gone after closing a tab that was pasting"
ok "closing a tab while pasting"

# The search dims the window: not anymore when its tab is closed
screenshot() { grim -g '0,0 400x300' "$1"; }
type_line clear
sleep 0.5
screenshot "$tmp/before.png"
key shift Down
wait_for "a second tab" has_slaves 2
type_line "sleep 2; exit"
key ctrl shift r
screenshot "$tmp/search.png"
wait_for "the tab to exit" has_slaves 1
sleep 0.5
screenshot "$tmp/after.png"
cmp -s "$tmp/before.png" "$tmp/search.png" && fail "the search is not visible"
cmp -s "$tmp/before.png" "$tmp/after.png" || fail "still dimmed after the searching tab exited"
ok "no overlay left from a closed tab"

# Aborted with several tabs, which have asked for focus events
type_line "printf '\033[?1004h'"
key shift Down
wait_for "a second tab" has_slaves 2
type_line "printf '\033[?1004h'"
sleep 0.3
kill "$pid"
wait_for "dfoot to exit" gone "$pid"
if grep 'err:' "$tmp/first.log"; then fail "errors when terminated"; fi
ok "terminated with several tabs"

# --- server and client
"$dfoot" --server > "$tmp/server.log" 2>&1 &
pid=$!
pids+=("$pid")
wait_for "the server's socket" test -S "$XDG_RUNTIME_DIR/dfoot-$WAYLAND_DISPLAY.sock"
"$client" --no-wait > "$tmp/client.log" 2>&1
wait_for "a client window" has_slaves 1
sleep 0.5
key shift Down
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
