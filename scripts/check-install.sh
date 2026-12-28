#!/bin/sh
# Checks that dfoot can be installed next to foot: every installed file is
# named after dfoot, or is in a directory that is, and no terminfo is
# installed (foot and ncurses own those names).
#   scripts/check-install.sh <build-dir>
set -eu
build=${1:?usage: check-install.sh <build-dir>}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/dfoot-install.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

DESTDIR="$tmp/root" meson install -C "$build" --no-rebuild --quiet \
       --skip-subprojects > "$tmp/log" 2>&1 || { cat "$tmp/log" >&2; exit 1; }

prefix=$(meson introspect --buildoptions "$build" | python3 -c '
import json, sys
print(next(o["value"] for o in json.load(sys.stdin) if o["name"] == "prefix"))')

(cd "$tmp/root" && find . -type f) | sort > "$tmp/files"

# The prefix itself may contain "dfoot"
sed "s|^\.$prefix/||" "$tmp/files" | grep -v dfoot > "$tmp/bad" || true
grep terminfo "$tmp/files" >> "$tmp/bad" || true
if [ -s "$tmp/bad" ]; then
    echo "FAIL: these files may conflict with foot:" >&2
    cat "$tmp/bad" >&2
    exit 1
fi

for f in bin/dfoot bin/dfootclient share/applications/dfoot.desktop \
         share/icons/hicolor/scalable/apps/dfoot.svg; do
    [ -f "$tmp/root$prefix/$f" ] || { echo "FAIL: $f not installed" >&2; exit 1; }
done
echo "ok: $(wc -l < "$tmp/files") files, none in foot's place"
