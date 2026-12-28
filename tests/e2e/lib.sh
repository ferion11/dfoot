# shellcheck shell=bash
# Shared by the end-to-end tests: starts a headless compositor, isolated from
# the user's session, and defines helpers. Needs sway or fluxland, and wtype.
# DFOOT_E2E_COMPOSITOR selects the compositor.

tmp=$(mktemp -d "${TMPDIR:-/tmp}/dfoot-e2e.XXXXXX")
pids=()

cleanup() {
    local status=$?
    trap - EXIT
    if ((status != 0)); then
        for log in "$tmp"/*.log; do
            echo "--- $(basename "$log")" >&2
            tail -n 40 "$log" >&2
        done
    fi
    for pid in "${pids[@]}"; do kill "$pid" 2> /dev/null || true; done
    wait 2> /dev/null || true
    rm -rf "$tmp"
    exit "$status"
}
trap cleanup EXIT

fail() { echo "FAIL: $*" >&2; exit 1; }
ok() { echo "ok: $*"; }

wait_for() { # <description> <command...>
    local what=$1
    shift
    for _ in $(seq 100); do
        if "$@"; then return; fi
        sleep 0.1
    done
    fail "timeout: $what"
}

mkdir -m 700 "$tmp/run"
mkdir -p "$tmp/home/.config/"{dfoot,foot,sway}
export HOME=$tmp/home XDG_RUNTIME_DIR=$tmp/run
export XDG_CONFIG_HOME=$HOME/.config XDG_CACHE_HOME=$HOME/.cache
unset DBUS_SESSION_BUS_ADDRESS WAYLAND_DISPLAY WAYLAND_SOCKET DISPLAY SWAYSOCK

cat > "$XDG_CONFIG_HOME/dfoot/dfoot.ini" << 'EOF'
shell=/bin/sh
[key-bindings]
tab-last-used=Control+Shift+F3
[colors-dark]
background=101010
[colors-light]
background=f0f0f0
EOF
# foot's configuration must be ignored: with this one, nothing would start
echo 'shell=/bin/false' > "$XDG_CONFIG_HOME/foot/foot.ini"

# --- compositor
compositor=${DFOOT_E2E_COMPOSITOR:-}
if [[ -z $compositor ]]; then
    for c in sway fluxland; do
        if command -v $c > /dev/null; then compositor=$c; break; fi
    done
fi
[[ -n $compositor ]] || fail "no compositor: install sway or fluxland"
command -v wtype > /dev/null || fail "wtype not found"

echo 'output * resolution 1280x720' > "$XDG_CONFIG_HOME/sway/config"
args=()
# Refuses to start with Nvidia's driver, which is not used here
[[ $compositor != sway ]] || args=(--unsupported-gpu)
WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman \
    "$compositor" "${args[@]}" > "$tmp/compositor.log" 2>&1 &
pids+=($!)

find_display() {
    local s
    for s in "$XDG_RUNTIME_DIR"/wayland-*; do
        if [[ -S $s ]]; then
            WAYLAND_DISPLAY=$(basename "$s")
            export WAYLAND_DISPLAY
            return 0
        fi
    done
    return 1
}
wait_for "$compositor to start" find_display

# --- helpers
# wtype creates a new keyboard each time: without the pause (-s, in ms), its
# first key is sometimes lost
key() { # [modifier...] <key>
    local args=(-s 100) mods=("${@:1:$#-1}") m
    for m in "${mods[@]}"; do args+=(-M "$m"); done
    args+=(-k "${!#}")
    for m in "${mods[@]}"; do args+=(-m "$m"); done
    wtype "${args[@]}"
    sleep 0.3
}
type_line() { wtype -s 100 -d 5 "$1" -k Return; }
slaves() { pgrep -P "$pid" | wc -l; }
has_slaves() { [[ $(slaves) -eq $1 ]]; }
has_file() { [[ -s $1 ]]; }
gone() { ! kill -0 "$1" 2> /dev/null; }

# Prints the PID of the shell in the focused tab
shell_pid() {
    rm -f "$tmp/pid"
    type_line "echo \$\$ > $tmp/pid"
    wait_for "a reply from the shell" has_file "$tmp/pid"
    cat "$tmp/pid"
}

# Asks the terminal who it is (XTVERSION)
cat > "$tmp/probe.sh" << 'EOF'
stty raw -echo min 0 time 10
printf '\033[>0q'
dd bs=64 count=1 2> /dev/null | tr -d '\033\\' > "$1.tmp"
stty sane
printf ' TERM=%s APPIMAGE=%s\n' "$TERM" "${APPIMAGE-unset}" >> "$1.tmp"
mv "$1.tmp" "$1"
EOF

# Prints the background color of the focused tab (OSC 11)
cat > "$tmp/background.sh" << 'EOF'
stty raw -echo min 0 time 10
printf '\033]11;?\033\\'
dd bs=64 count=1 2> /dev/null | tr -d '\033\\' > "$1.tmp"
stty sane
mv "$1.tmp" "$1"
EOF
background() {
    rm -f "$tmp/background"
    type_line "sh $tmp/background.sh $tmp/background"
    wait_for "the background color" has_file "$tmp/background"
    cat "$tmp/background"
}
is_dark() { [[ $(background) == *rgb:1010/1010/1010* ]]; }
is_light() { [[ $(background) == *rgb:f0f0/f0f0/f0f0* ]]; }

check_sanitizers() {
    if grep -E 'ERROR: (Address|Leak)Sanitizer|runtime error:' "$tmp"/*.log; then
        fail "sanitizer errors"
    fi
}
