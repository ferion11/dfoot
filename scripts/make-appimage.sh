#!/usr/bin/env bash
# Builds, tests and packages dfoot as an x86_64 AppImage, with linuxdeploy.
# Used by .github/workflows/appimage-build.yml; runs the same way locally.
# Everything lands in ${DFOOT_OUT:-/tmp/dfoot}: build/appimage and
# appimage/{tools,AppDir,out}.
#   scripts/make-appimage.sh    # -> appimage/out/dfoot-git-g<sha>-x86_64.AppImage
#
# Environment:
#   DFOOT_APPIMAGE_VERSION    version in the file name (default: git-g<short sha>)
#   DFOOT_UPDATE_INFORMATION  AppImage update information; when set, a .zsync
#                             file is produced as well
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
out=${DFOOT_OUT:-/tmp/dfoot}
build=$out/build/appimage
work=$out/appimage
tools=$work/tools
appdir=$work/AppDir
dist=$work/out

# Pinned; the checksum guards against a replaced asset
linuxdeploy_url=https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage
linuxdeploy_sha=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d

linuxdeploy=$tools/$(basename "$linuxdeploy_url")
check_sum() { echo "$linuxdeploy_sha  $1" | sha256sum --check --status; }
mkdir -p "$tools"
if ! check_sum "$linuxdeploy" 2> /dev/null; then
    curl -fsSL --retry 3 -o "$linuxdeploy.part" "$linuxdeploy_url"
    check_sum "$linuxdeploy.part" || { echo "error: linuxdeploy: wrong checksum" >&2; exit 1; }
    mv "$linuxdeploy.part" "$linuxdeploy"
fi
chmod +x "$linuxdeploy"

version=${DFOOT_APPIMAGE_VERSION:-git-g$(git -C "$repo" rev-parse --short HEAD)}

# meson downloads subprojects into the source directory: use a copy
src=$work/src
rm -rf "$src"
mkdir -p "$src"
git -C "$repo" ls-files -z --cached --others --exclude-standard |
    (cd "$repo" && tar --create --null --ignore-failed-read --files-from=-) |
    tar --extract --directory="$src"
ln -s "$(git -C "$repo" rev-parse --absolute-git-dir)" "$src/.git" # for --version

# 1. Build and test. fcft and tllist are always the pinned subprojects, linked
#    statically. No utmp: the path of the helper differs between distributions.
rm -rf "$build"
meson setup --prefix=/usr --buildtype=release -Db_lto=true \
      -Dwerror=false -Dgrapheme-clustering=enabled -Dutmp-backend=none \
      -Dterminfo=enabled --force-fallback-for=fcft,tllist \
      -Dfcft:default_library=static "$build" "$src"
meson compile -C "$build"
# Without the packaging suite: no terminfo is expected there, here it is bundled
meson test -C "$build" --print-errorlogs --no-suite packaging

# 2. Stage
rm -rf "$appdir" "$dist"
mkdir -p "$dist"
DESTDIR="$appdir" meson install -C "$build" --no-rebuild --quiet --strip --skip-subprojects
# The default configuration is built in; this copy would never be read
mkdir -p "$appdir/usr/share/dfoot"
mv "$appdir/etc/xdg/dfoot/dfoot.ini" "$appdir/usr/share/dfoot/" 2> /dev/null ||
    mv "$appdir/usr/etc/xdg/dfoot/dfoot.ini" "$appdir/usr/share/dfoot/"
rm -rf "${appdir:?}/etc" "$appdir/usr/etc" \
   "$appdir/usr/share/applications/"{dfootclient,dfoot-server}.desktop

# 3. Bundle the libraries and package
export APPIMAGE_EXTRACT_AND_RUN=1 # no FUSE needed (CI, containers)
export NO_STRIP=1                 # stripped by meson
export LINUXDEPLOY_OUTPUT_VERSION=$version
if [[ -n ${DFOOT_UPDATE_INFORMATION:-} ]]; then
    export LDAI_UPDATE_INFORMATION=$DFOOT_UPDATE_INFORMATION
fi
cd "$dist"
"$linuxdeploy" --appdir "$appdir" \
    --executable "$appdir/usr/bin/dfoot" --executable "$appdir/usr/bin/dfootclient" \
    --desktop-file "$appdir/usr/share/applications/dfoot.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/scalable/apps/dfoot.svg" \
    --custom-apprun "$repo/packaging/appimage/AppRun" \
    --output appimage
ls -l "$dist"
