#!/bin/sh
# Vendors the standalone cui-beam package into this repository.
#
#   scripts/sync-cui-beam.sh           copy the sibling checkout into vendor/
#   scripts/sync-cui-beam.sh --check   fail if the two differ
#
# CUI_BEAM_SRC overrides the source checkout. When it is absent (CI, a tarball
# clone), --check says so and passes: for anyone without the sibling checkout
# the vendored copy is the source of truth.
#
# The file list is explicit on purpose: examples, tests, docs and build output
# of the package do not belong in this app's release tarball.
set -eu

repo=$(cd "$(dirname "$0")/.." && pwd)
src=${CUI_BEAM_SRC:-"$repo/../cui-beam"}
dst="$repo/vendor/cui-beam"
check=false
[ "${1:-}" = "--check" ] && check=true

files="CMakeLists.txt LICENSE README.md CHANGELOG.md
include/cui/cui_beam.h src/cui_beam.c src/cui_beam_internal.h
cmake/cui_beamConfig.cmake.in"

if [ ! -f "$src/CMakeLists.txt" ]; then
  if $check; then
    echo "sync-cui-beam: no checkout at $src; vendored copy only, nothing to compare"
    exit 0
  fi
  echo "sync-cui-beam: no cui-beam checkout at $src (set CUI_BEAM_SRC)" >&2
  exit 1
fi

status=0
for f in $files; do
  if $check; then
    cmp -s "$src/$f" "$dst/$f" || { echo "DIFFERS: $f"; status=1; }
  else
    mkdir -p "$dst/$(dirname "$f")"
    cp "$src/$f" "$dst/$f"
  fi
done
if $check && [ "$status" -ne 0 ]; then
  echo "run scripts/sync-cui-beam.sh to re-vendor" >&2
  exit "$status"
fi

if ! $check; then
  version=$(sed -n 's/^project(cui_beam VERSION \([0-9.]*\).*/\1/p' "$src/CMakeLists.txt")
  # macOS ships shasum, Linux ships sha256sum; neither is universal.
  if command -v shasum >/dev/null 2>&1; then
    hash=$( (cd "$src" && cat $files) | shasum -a 256 )
  else
    hash=$( (cd "$src" && cat $files) | sha256sum )
  fi
  {
    echo "source  $src"
    echo "version $version"
    echo "synced  $(date +%Y-%m-%d)"
    echo "$hash" | sed 's/^/sha256 /'
  } > "$dst/UPSTREAM"
  echo "vendored cui-beam $version -> vendor/cui-beam"
else
  echo "vendor/cui-beam matches $src"
fi
