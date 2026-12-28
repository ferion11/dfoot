#!/bin/sh
# Installs what is needed to build and test dfoot, and its AppImage, on Ubuntu
# 24.04 (used by CI). fcft, tllist and wayland-protocols are too old there, or
# missing: meson builds the versions pinned in subprojects/.
#   scripts/install-deps-ubuntu.sh
set -eu
sudo=
[ "$(id -u)" = 0 ] || sudo=sudo
$sudo apt-get update
$sudo apt-get install -y --no-install-recommends \
    build-essential ca-certificates curl desktop-file-utils file git meson \
    ninja-build pkg-config python3 scdoc ncurses-bin libwayland-dev \
    libwayland-bin libxkbcommon-dev libpixman-1-dev libfontconfig-dev \
    libfreetype-dev libharfbuzz-dev libutf8proc-dev fonts-dejavu-core \
    procps sway wtype
