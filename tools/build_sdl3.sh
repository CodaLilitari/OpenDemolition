#!/bin/bash
# Build SDL3 from its source and install it into a new folder, for the downloads and their tests:
#   SDL3_VERSION=3.4.22 bash tools/build_sdl3.sh /tmp/sdl3
# On macOS it is for Macs with an Apple chip and with an Intel one, and MACOSX_DEPLOYMENT_TARGET says from which version on.
# SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
set -euo pipefail
to="$1"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
if command -v ninja > /dev/null; then export CMAKE_GENERATOR=Ninja; fi
if [ "$(uname)" = Darwin ]; then export CMAKE_OSX_ARCHITECTURES="arm64;x86_64"; fi
git clone --quiet --depth 1 --branch "release-$SDL3_VERSION" https://github.com/libsdl-org/SDL.git "$work/source"
cmake -S "$work/source" -B "$work/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$to" \
  -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_FRAMEWORK=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
cmake --build "$work/build" --parallel 4
cmake --install "$work/build"
