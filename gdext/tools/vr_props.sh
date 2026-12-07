#!/bin/sh
# V3D-11a 5.2: the prop room in the headset (Linux only).
#
#   gdext/tools/vr_props.sh [--preset linux-gcc-release] [--build-dir DIR] [--dry-run] [<prop folder>] [room options]
#
# Opens the prop room (spec docs/specs/v3d-11a-prop-room.md) in VR through
# OpenXR with SteamVR as the runtime: Godot's --xr-mode on, the room's --vr,
# a 960 x 540 mirror window. The checks, the GPU, Steam's environment and
# the log are vr_view.sh's (vr_common.sh); the log is
# ~/.cache/the-unmapped/out/vr/props-<date>-<time>.log. It builds nothing:
# the preset's build tree must hold the extension.
#
# The prop folder defaults to ~/.cache/the-unmapped/out/asset-test/clean
# (each <name>/<name>.glb is a prop); a relative path is made absolute. When
# no --refs is given and ~/.cache/the-unmapped/tools/asset-test/polyhaven
# exists, it is added as --refs. Room options: --refs <dir> (repeatable).
# --dry-run does the checks and prints the command. Exit status: Godot's, or
# 2 for a check.

set -eu
vr_tag=vr_props.sh
. "$(dirname "$0")/vr_common.sh"

preset=linux-gcc-release
build_dir=
dry=0
while [ $# -gt 0 ]; do
    case "$1" in
        --preset) preset=$2; shift 2 ;;
        --build-dir) build_dir=$2; shift 2 ;;
        --dry-run) dry=1; shift ;;
        -h|--help) sed -n '2,19p' "$0"; exit 0 ;;
        --) shift; break ;;
        *) break ;;
    esac
done
folder=$HOME/.cache/the-unmapped/out/asset-test/clean
if [ $# -gt 0 ]; then
    case "$1" in
        -*) ;;
        *) folder=$1; shift ;;
    esac
fi

vr_paths

vr_check_build 0

# 2. The prop folder.
case "$folder" in
    /*) ;;
    *) folder=$(pwd -P)/$folder ;;
esac
if [ ! -d "$folder" ]; then
    echo "$vr_tag: $folder: no such prop folder" >&2
    exit 2
fi
has_refs=0
for a in "$@"; do
    [ "$a" = --refs ] && has_refs=1
done
refs=$HOME/.cache/the-unmapped/tools/asset-test/polyhaven
if [ "$has_refs" -eq 0 ] && [ -d "$refs" ]; then
    set -- "$@" --refs "$refs"
fi

vr_check_runtime

vr_launch props- "$godot" --xr-mode on --resolution 960x540 --path "$game" res://terrain/prop_room.tscn -- "$folder" --vr "$@"
