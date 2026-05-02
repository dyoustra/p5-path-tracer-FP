#!/bin/sh
#
# Build a submission tarball. Run from the repo root (final-path-tracer/),
# NOT from inside ray/.
#
# usage:
#   ./ray/create-submission-archive.sh <ARCHIVE_NAME>
# example:
#   ./ray/create-submission-archive.sh nschell_youstra_pathtracer
#
# Produces <ARCHIVE_NAME>.tgz at the repo root containing:
#   ray/src, ray/cmake, ray/CMakeLists.txt   (source code + build config)
#   scenes/                                  (path-tracer scene files)
#   rendered_scenes/                         (precomputed renders referenced by README)
#   render_scene.sh                          (SPP-sweep convenience script)
#   README.md                                (path-tracer README)
#   report.pdf                               (final writeup)

set -e

if [ -z "$1" ]; then
  echo "usage: $0 <ARCHIVE_NAME>" >&2
  exit 1
fi

TMP=submission_tmp
rm -rf "$TMP"
mkdir -p "$TMP/ray"

# Code (from ray/)
cp -r ray/src             "$TMP/ray/src"
cp -r ray/cmake           "$TMP/ray/cmake"
cp -r ray/tests           "$TMP/ray/tests"
cp -r ray/third-party     "$TMP/ray/third-party"
cp    ray/CMakeLists.txt  "$TMP/ray/CMakeLists.txt"

# Path-tracer scenes (root-level scenes/, not ray/scenes/)
cp -r scenes              "$TMP/scenes"

# Cubemaps (used by the cubeMap toggle / -c flag)
cp -r cubemaps            "$TMP/cubemaps"

# Report and supporting materials (root-level)
cp    README.md           "$TMP/README.md"
cp    report.pdf          "$TMP/report.pdf"
cp    report.md           "$TMP/report.md"
cp    render_scene.sh     "$TMP/render_scene.sh"
cp -r rendered_scenes     "$TMP/rendered_scenes"

tar -czvf "$1.tgz" -C "$TMP" .
rm -rf "$TMP"

echo
echo "Created $1.tgz"
echo "Contents preview:"
tar -tzf "$1.tgz" | head -20
