#!/bin/sh
# Build the Godot project of the cleaned props, import it headless and capture one Movie Maker
# frame per view scene on a virtual display (no desktop window), then the contact sheets.
#   tools/asset-test/godot_capture.sh [scene-name-filter]
# Output: $AT_OUT/clean/shots/<scene>.png, $AT_OUT/clean/contact-1m.png/.jpg, contact-05m, contact-lods
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
AT_OUT="${AT_OUT:-$HOME/.cache/the-unmapped/out/asset-test}"
CLEAN="$AT_OUT/clean"
PROJ="$AT_OUT/godot"
FRAMES="$CLEAN/frames"
GODOT="${GODOT:-$HOME/.cache/the-unmapped/tools/godot-4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64}"
FILTER="${1:-}"
mkdir -p "$CLEAN/shots" "$FRAMES"
python3 -I "$HERE/godot_views.py" "$CLEAN" "$PROJ"
env -u WAYLAND_DISPLAY "$GODOT" --headless --path "$PROJ" --import > "$CLEAN/godot-import.log" 2>&1 || true
grep -E "ERROR|SCRIPT ERROR" "$CLEAN/godot-import.log" | head -n 10 || true
while read -r name; do
    case "$name" in *"$FILTER"*) ;; *) continue ;; esac
    rm -f "$FRAMES/$name"*.png
    timeout 300 env -u WAYLAND_DISPLAY xvfb-run -a -s "-screen 0 1600x900x24" \
        "$GODOT" --display-driver x11 --path "$PROJ" "res://$name.tscn" \
        --write-movie "$FRAMES/$name.png" --fixed-fps 60 --quit-after 3 \
        > "$FRAMES/$name.log" 2>&1 || echo "godot failed: $name"
    grep -E "^ERROR|SCRIPT ERROR" "$FRAMES/$name.log" | head -n 3 || true
    last=$(ls "$FRAMES/$name"[0-9]*.png 2>/dev/null | sort | tail -n 1)
    if [ -n "$last" ]; then cp "$last" "$CLEAN/shots/$name.png"; echo "shot $name"; else echo "no frame: $name"; fi
done < "$PROJ/scenes.txt"
for kind in 1m 05m lods detail; do
    set -- "$CLEAN"/shots/view_*_"$kind".png
    [ -e "$1" ] && python3 -I "$HERE/godot_contact_sheet.py" "$CLEAN/contact-$kind.png" "$@"
done
echo CAPTURE_DONE
