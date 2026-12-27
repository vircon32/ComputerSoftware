#!/usr/bin/env bash
# Ubuntu 24.04 does not ship sdl2-compat, so this script builds it with 
# SDL3 for the release packages. Not needed in more recent Ubuntu versions
set -euo pipefail

# Install both libraries into the private prefix passed by the workflow.
prefix="$1"

# Install development headers for the Linux audio, input and video backends.
sudo apt-get install -y \
  pkg-config libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev \
  libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev \
  libx11-dev libxcursor-dev libxext-dev libxi-dev libxfixes-dev libxrandr-dev \
  libxss-dev libxtst-dev libgl-dev libegl-dev libgles-dev libdrm-dev libgbm-dev

build_sdl() {
  local project="$1" version="$2"
  shift 2
  local source="$RUNNER_TEMP/$project"

  # Fetch the selected release and configure a Ninja build.
  git clone --quiet --depth 1 --branch "release-$version" \
    "https://github.com/libsdl-org/$project.git" "$source"

  # The $ORIGIN runtime path lets sdl2-compat load SDL3 from the same directory.
  cmake -S "$source" -B "$source/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$prefix" \
    -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_INSTALL_LIBDIR=lib \
    '-DCMAKE_INSTALL_RPATH=$ORIGIN' \
    "$@"
  cmake --build "$source/build"
  cmake --install "$source/build"
}

# Build SDL3 first so sdl2-compat can find its headers in the private prefix.
build_sdl SDL 3.4.22 -DSDL_TESTS=OFF -DSDL_TEST_LIBRARY=OFF
build_sdl sdl2-compat 2.32.76 -DSDL2COMPAT_TESTS=OFF
