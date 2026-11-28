#!/bin/bash
# Build dsaudio for macOS and package it as build/dsaudio.app.
# Usage: bash scripts/build_mac.sh [Debug|Release]
set -e
cd "$(dirname "$0")/.."
TYPE="${1:-Release}"

# Pin the floor explicitly: without it the macOS 26 SDK stamps the binary at
# 15.0 while Info.plist still claims 11.0, and older Macs refuse to open it.
if [ "$(uname -s)" = "Darwin" ]; then
    # The SDK's own curl, not Homebrew's: a Homebrew libcurl is built for the
    # running OS release, which quietly raises the floor the pin above sets.
    cmake -S . -B build -DCMAKE_BUILD_TYPE="$TYPE" \
          -DCMAKE_OSX_ARCHITECTURES="${CMAKE_OSX_ARCHITECTURES:-$(uname -m)}" \
          -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
          -DCURL_ROOT_DIR="$(xcrun --show-sdk-path)/usr"
else
    cmake -S . -B build -DCMAKE_BUILD_TYPE="$TYPE"
fi
cmake --build build -j"$(sysctl -n hw.ncpu)"
bash scripts/make_app.sh
