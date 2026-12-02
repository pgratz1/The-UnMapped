#!/bin/sh
# Build the throwaway Godot project for the kit houses, import it headless and capture
# one Movie Maker frame per camera scene on a virtual display (no desktop window).
#   tools/asset-test/kit/capture.sh [scene-name-filter]
# Output: ~/.cache/the-unmapped/out/asset-test/kit/shots/<house>_<view>.png
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
OUT="${AT_OUT:-$HOME/.cache/the-unmapped/out/asset-test}/kit"
PROJ="$OUT/godot"
GODOT="${GODOT:-$HOME/.cache/the-unmapped/tools/godot-4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64}"
FILTER="${1:-}"
mkdir -p "$OUT/shots" "$OUT/frames"
python3 -I "$HERE/make_godot.py" "$OUT/glb" "$PROJ"
env -u WAYLAND_DISPLAY "$GODOT" --headless --path "$PROJ" --import > "$OUT/godot-import.log" 2>&1 || true
for scene in "$PROJ"/*_exterior.tscn "$PROJ"/*_door.tscn "$PROJ"/*_inside.tscn; do
    name=$(basename "$scene" .tscn)
    case "$name" in *"$FILTER"*) ;; *) continue ;; esac
    rm -f "$OUT/frames/$name"*.png
    timeout 600 env -u WAYLAND_DISPLAY xvfb-run -a -s "-screen 0 1600x900x24" \
        "$GODOT" --display-driver x11 --path "$PROJ" "res://$name.tscn" \
        --write-movie "$OUT/frames/$name.png" --fixed-fps 60 --quit-after 3 \
        > "$OUT/frames/$name.log" 2>&1 || echo "godot failed: $name"
    last=$(ls "$OUT/frames/$name"[0-9]*.png 2>/dev/null | sort | tail -n 1)
    [ -n "$last" ] && cp "$last" "$OUT/shots/$name.png" && echo "shot $name"
done
echo CAPTURE_DONE
