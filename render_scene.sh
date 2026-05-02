#!/usr/bin/env bash
#
# Build ray and render a scene at a sweep of SPP values (powers of 2).
#
# Usage:
#   ./render_scene.sh -r <depth> -m <max_spp> [-s <start_spp>] <scene_name>
#
#   <scene_name>     name of scene file (without .json) under scenes/
#   -r <depth>       recursion / bounce depth (required)
#   -m <max_spp>     max samples per pixel for the sweep (required)
#   -s <start_spp>   starting samples per pixel (default 64)
#
# Renders the scene at every power of 2 in [start_spp, max_spp].
# Outputs go to rendered_scenes/<scene_name>/<scene_name>_r<r>_w256_s<spp>.png
#
# Example:
#   ./render_scene.sh -r 4 -m 1024 cornell_basic
#     -> renders cornell_basic at 64, 128, 256, 512, 1024 spp

set -euo pipefail

usage() {
  cat >&2 <<EOF
Usage: $0 -r <depth> -m <max_spp> [-s <start_spp>] <scene_name>
  -r <depth>       recursion / bounce depth (required)
  -m <max_spp>     max samples per pixel (required)
  -s <start_spp>   starting samples per pixel (default 64)
  -D [optional]    disable denoising (default: enabled)
  <scene_name>     scene file under scenes/ without .json extension
EOF
  exit 1
}

R=""
M=""
S=64
D=""

while getopts "r:s:m:Dh" opt; do
  case "$opt" in
    r) R="$OPTARG" ;;
    s) S="$OPTARG" ;;
    m) M="$OPTARG" ;;
    D) D="true" ;;
    h|*) usage ;;
  esac
done
shift $((OPTIND - 1))

if [[ -z "$R" || -z "$M" || $# -lt 1 ]]; then
  usage
fi

SCENE_INPUT="${1%.json}"                          # strip trailing .json if present
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SCENE_PATH="$SCRIPT_DIR/${SCENE_INPUT}.json"
SCENE_BASE="$(basename "$SCENE_INPUT")"           # strips any leading dirs (e.g. scenes/) for naming
OUT_DIR="$SCRIPT_DIR/rendered_scenes/${SCENE_BASE}"
RAY_BIN="$SCRIPT_DIR/ray/build/bin/ray"
W=256

if [[ ! -f "$SCENE_PATH" ]]; then
  echo "Scene file not found: $SCENE_PATH" >&2
  exit 1
fi

mkdir -p "$OUT_DIR"

echo "==> Building ray..."
( cd "$SCRIPT_DIR/ray/build" && make -j8 )

if [[ ! -x "$RAY_BIN" ]]; then
  echo "Ray binary not found or not executable: $RAY_BIN" >&2
  exit 1
fi

echo "==> Rendering $SCENE_BASE at SPP sweep [$S .. $M]..."
spp=$S
while (( spp <= M )); do
  out="$OUT_DIR/${SCENE_BASE}_r${R}_w${W}_s${spp}.png"
  echo "  -> $(basename "$out")"
  if [[ "$D" == "true" ]]; then
    "$RAY_BIN" -r "$R" -w "$W" -s "$spp" -D "$SCENE_PATH" "$out"
  else 
    "$RAY_BIN" -r "$R" -w "$W" -s "$spp" "$SCENE_PATH" "$out"
  fi
  spp=$(( spp * 2 ))
done

echo "==> Done. Outputs in $OUT_DIR"
