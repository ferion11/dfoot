#!/usr/bin/env bash
# End-to-end test of the context menu, and of answering questions with the
# mouse. Also needs python3 and wl-clipboard.
#   tests/e2e/menu.sh <build-dir>
set -euo pipefail

build=$(realpath "${1:?usage: menu.sh <build-dir>}")
here=$(realpath "$(dirname "$0")")

# shellcheck source=tests/e2e/lib.sh
. "$here/lib.sh"

# Links are "opened" by writing them to a file
# fluxland uses the edges of the window itself: keep the text away from them
sed -i '1i initial-window-mode=fullscreen\npad=40x40' "$XDG_CONFIG_HOME/dfoot/dfoot.ini"
cat > "$tmp/launch.sh" << 'EOS'
printf '%s' "$2" > "$1"
EOS
# shellcheck disable=SC2016 # ${url} is for dfoot
printf '[key-bindings]\nquit=Control+Shift+q\n[url]\nlaunch=sh %s %s ${url}\n' "$tmp/launch.sh" "$tmp/link" \
    >> "$XDG_CONFIG_HOME/dfoot/dfoot.ini"

mkfifo "$tmp/mouse"
"$here/pointer.py" < "$tmp/mouse" > "$tmp/pointer.log" 2>&1 &
pids+=($!)
exec 9> "$tmp/mouse"
mouse() { echo "$*" >&9; sleep 0.15; }
click() { # <x> <y>
    mouse move "$1" "$2"
    mouse down left
    mouse up left
    sleep 0.2
}
# In sway, the window loses the keyboard focus, which closes the menu, when the
# last keyboard goes away: this one stays, idle
wtype -s 600000 &
pids+=($!)
ctrl_right() { # <down|click>, at the current position
    wtype -M ctrl -s 700 -m ctrl &
    local keyboard=$!
    sleep 0.3
    mouse down right
    [[ $1 == down ]] || mouse up right
    wait "$keyboard"
}

"$build/dfoot" > "$tmp/dfoot.log" 2>&1 &
pid=$!
pids+=("$pid")
wait_for "the first shell" has_slaves 1
sleep 0.5

# Cell size (CSI 16 t), from which all positions follow
cat > "$tmp/cell.sh" << 'EOS'
stty raw -echo min 0 time 10
printf '\033[16t'
dd bs=64 count=1 2> /dev/null | tr -d '\033' > "$1.tmp"
stty sane
mv "$1.tmp" "$1"
EOS
type_line "sh $tmp/cell.sh $tmp/cell"
wait_for "the cell size" has_file "$tmp/cell"
IFS=";" read -r _ cell_height cell_width < "$tmp/cell" || true # no newline
cell_width=${cell_width%t*}
row=$((cell_height + cell_height / 4))
separator=$((cell_height / 2 > 3 ? cell_height / 2 : 3))

# The menu is opened here, with its title under the pointer
menu_x=640 menu_y=300
entry() { # <copy|clipboard|primary|spaces|quote|link>: its y coordinate
    local -A at=([copy]=2 [clipboard]=3 [primary]=4 [spaces]=5 [quote]=6 [link]=7)
    local n=${at[$1]}
    echo $((menu_y + n * row + (n >= 5 ? 2 : 1) * separator))
}
open_menu() {
    mouse move $menu_x $menu_y
    ctrl_right click
}
choose() { open_menu; click $menu_x "$(entry "$1")"; }
yes_x=$((640 - 11 * cell_width / 2)) no_x=$((640 + 11 * cell_width / 2))
answer() { # <yes|no> [lines in the question]
    local x=$no_x
    [[ $1 == no ]] || x=$yes_x
    click $x $((360 + (${2:-1} + 1) * cell_height / 2 - cell_height / 4))
}
is_clipboard() { [[ $(timeout 2 wl-paste --no-newline 2> /dev/null) == "$1" ]]; }
is_primary() { [[ $(timeout 2 wl-paste --primary --no-newline 2> /dev/null) == "$1" ]]; }
screenshot() { grim "$1"; }

# Prints text at the top of the window, and selects <n> rows of it
select_rows() { # <rows> <printf format>
    type_line "clear; printf '$2'; read x"
    sleep 0.3
    mouse move 41 $((40 + cell_height / 2))
    mouse down left
    mouse move 1200 $((40 + cell_height * $1 - cell_height / 2))
    mouse up left
}
end_read() { key Return; }

# --- the menu
type_line clear
sleep 0.7
screenshot "$tmp/before.png"
open_menu
screenshot "$tmp/menu.png"
cmp -s "$tmp/before.png" "$tmp/menu.png" && fail "Control+right did not open the menu"
mouse move $menu_x "$(entry quote)"
screenshot "$tmp/disabled.png"
cmp -s "$tmp/menu.png" "$tmp/disabled.png" || fail "a disabled entry reacts to the pointer"
key Escape
screenshot "$tmp/after.png"
cmp -s "$tmp/before.png" "$tmp/after.png" || fail "Escape did not close the menu"
open_menu
click 60 640
screenshot "$tmp/after.png"
cmp -s "$tmp/before.png" "$tmp/after.png" || fail "a click outside did not close the menu"
# In a corner, the menu opens with an entry under the pointer: a simple click
# must not choose it
printf 'corner' | wl-copy
mouse move 1230 670
ctrl_right click
screenshot "$tmp/corner.png"
cmp -s "$tmp/before.png" "$tmp/corner.png" && fail "a simple click chose an entry"
key Escape
ok "opening and closing the menu"

select_rows 1 'one two'
choose copy
is_clipboard "one two" || fail "not copied: $(wl-paste 2>&1)"
end_read
ok "copy"

type_line clear
choose clipboard
type_line "> $tmp/pasted-one"
sleep 0.3
type_line "echo done > $tmp/done"
wait_for "the shell" has_file "$tmp/done"
key ctrl c
type_line "cat > $tmp/pasted"
choose clipboard
key Return
key ctrl d
wait_for "the pasted text" has_file "$tmp/pasted"
[[ $(cat "$tmp/pasted") == "one two" ]] || fail "pasted: $(cat "$tmp/pasted")"
ok "paste the clipboard"

select_rows 2 "a b\nc d"
choose spaces
is_primary "a b c d" || fail "newlines to spaces: $(wl-paste --primary 2>&1)"
is_clipboard "one two" || fail "newlines to spaces changed the clipboard"
choose quote
is_primary "'a b c d'" || fail "shell quote: $(wl-paste --primary 2>&1)"
end_read
rm "$tmp/pasted"
type_line "cat > $tmp/pasted"
choose primary
key Return
key ctrl d
wait_for "the pasted text" has_file "$tmp/pasted"
[[ $(cat "$tmp/pasted") == "'a b c d'" ]] || fail "pasted: $(cat "$tmp/pasted")"
ok "transform, and paste the primary selection"

# Hold the button, drag, and release
select_rows 1 'https://example.org/a?b=c'
mouse move $menu_x $menu_y
ctrl_right down
mouse move $menu_x "$(entry copy)"
mouse move $menu_x "$(entry link)"
screenshot "$tmp/link.png"
mouse up right
wait_for "the link to be opened" has_file "$tmp/link"
[[ $(cat "$tmp/link") == "https://example.org/a?b=c" ]] || fail "link: $(cat "$tmp/link")"
end_read
ok "open a link, by dragging"

# The client has the mouse, but doesn't see the menu being used
type_line "printf '\033[?1000h\033[?1006h'; stty raw -echo; dd bs=1 count=9 of=$tmp/events 2> /dev/null; stty sane; printf '\033[?1000l'"
sleep 0.5
choose copy
is_clipboard "https://example.org/a?b=c" || fail "no menu while the client has the mouse"
click 41 41
wait_for "the client's mouse event" has_file "$tmp/events"
[[ $(tr -d '\033' < "$tmp/events") == "[<0;1;1M" ]] ||
    fail "the client saw: $(od -c "$tmp/events")"
key ctrl c
ok "the menu in clients that use the mouse"

# --- questions
# Asked in a client without bracketed paste
printf 'line 1\nline 2\n' | wl-copy
type_line "cat > $tmp/lines; echo done > $tmp/lines-done"
choose clipboard
screenshot "$tmp/question.png"
click 60 640 # does nothing
answer no 2
choose clipboard
answer yes 2
key ctrl d
wait_for "the client to exit" has_file "$tmp/lines-done"
[[ $(cat "$tmp/lines") == $'line 1\nline 2' ]] ||
    fail "expected one paste, got: $(cat "$tmp/lines")"
ok "confirming a paste with the mouse"

key shift Down
wait_for "a second tab" has_slaves 2
key ctrl shift q
screenshot "$tmp/close.png"
answer no
has_slaves 2 || fail "No closed the window"
key ctrl shift q
click 60 640
has_slaves 2 || fail "a click elsewhere closed the window"
# Pressed on Yes, but released elsewhere
mouse move $yes_x $((360 + 3 * cell_height / 4))
mouse down left
mouse move 60 640
mouse up left
has_slaves 2 || fail "releasing the button outside Yes closed the window"
answer yes
wait_for "dfoot to exit" gone "$pid"
ok "closing the window with the mouse"

exec 9>&-
check_sanitizers
echo "all passed ($compositor)"
