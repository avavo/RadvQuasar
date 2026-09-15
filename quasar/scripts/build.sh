#!/bin/sh
set -eu
BUILD_DIR=${1:-build}
if [ -f "$BUILD_DIR/build.ninja" ]; then
    meson setup "$BUILD_DIR" --reconfigure
else
    meson setup "$BUILD_DIR"
fi
meson compile -C "$BUILD_DIR"
meson test -C "$BUILD_DIR"
