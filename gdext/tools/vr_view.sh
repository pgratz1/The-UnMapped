#!/bin/sh
# V3D-11 8: the owner's one command for the VR viewer (Linux only).
#
#   gdext/tools/vr_view.sh [--preset linux-gcc-release] [--build-dir DIR] [--dry-run] [--no-trace] <world.db> [viewer options]
#
# Starts the 3D preview in VR through OpenXR with SteamVR as the runtime
# (spec docs/specs/v3d-11-vr-viewer.md): Godot's --xr-mode on, the
# preview's --vr, a 960 x 540 mirror window on the laptop. It builds
# nothing; the preset's build tree must hold the extension and Terrain3D
# (configure with -DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON).
#
# In order: the build tree; the world file (a relative path is made
# absolute); the active OpenXR runtime must be SteamVR (else it prints the
# fix and exits 2; it never changes the setting itself); the NVIDIA GPU
# when nvidia-smi exists; then the run, its output to the terminal and to
# ~/.cache/the-unmapped/out/vr/<date>-<time>.log (under UNMAPPED_BUILD_ROOT
# when set); pictures taken with the left controller's Y button go to
# out/vr/shots/ beside the logs. The frame trace (one record a frame: the
# head's pose and the frame's times) goes beside the log as <date>-<time>.trace
# and its summary follows the UNMAPPED-VR line; --no-trace leaves it out
# (read an old trace with gdext-trace summary <file>, replay it with
# --replay; gdext/README.md, "The frame trace"). --dry-run does the checks and
# prints the command instead of running it, and writes nothing. Exit status:
# Godot's, or 2 for a check.
#
# Started from a Steam shortcut, Steam's LD_PRELOAD (its overlay) and the
# Steam runtime's LD_LIBRARY_PATH entries are removed before Godot starts,
# and the script says so (W73); UNMAPPED_VR_KEEP_STEAM_ENV=1 keeps them.
#
# Viewer options after the world: --vr-move head|hand, --vr-lift <m>,
# --vr-eye <m>, --at x y, --at-forest, --at-peak, --at-marker <v>,
# --heading <deg>, --above <m>, --alt <m>, --quality, --lod-scale, ...
# Without --relief the script adds --relief 0.4 (the owner's choice).
# (gdext/README.md, "V3D-11 VR viewer").

set -eu
vr_tag=vr_view.sh
. "$(dirname "$0")/vr_common.sh"

preset=linux-gcc-release
build_dir=
dry=0
trace=1
while [ $# -gt 0 ]; do
    case "$1" in
        --preset) preset=$2; shift 2 ;;
        --build-dir) build_dir=$2; shift 2 ;;
        --dry-run) dry=1; shift ;;
        --no-trace) trace=0; shift ;;
        -h|--help) sed -n '2,34p' "$0"; exit 0 ;;
        --) shift; break ;;
        -*) echo "vr_view.sh: unknown option $1 (the world file comes before the viewer options)" >&2; exit 2 ;;
        *) break ;;
    esac
done
if [ $# -lt 1 ]; then
    echo "vr_view.sh: no world file; usage: vr_view.sh [--preset P] [--build-dir DIR] [--dry-run] <world.db> [viewer options]" >&2
    exit 2
fi
world=$1
shift

vr_paths

vr_check_build 1

# 2. The world.
case "$world" in
    /*) ;;
    *) world=$(pwd -P)/$world ;;
esac
if [ ! -f "$world" ] || [ ! -r "$world" ]; then
    echo "vr_view.sh: $world: no such world file" >&2
    exit 2
fi

vr_check_runtime

# 4, 5: the GPU, Steam's environment, the run (vr_common.sh).
# Headset feedback 4 (Q): the left controller's Y button saves a picture into
# <root>/out/vr/shots/ (made on the first press).
# Headset feedback 3 (V3D-12, finding 9): the relief preview at 0.4 unless
# the caller gives --relief.
has_relief=0
for a in "$@"; do
    [ "$a" = --relief ] && has_relief=1
done
[ "$has_relief" -eq 1 ] || set -- "$@" --relief 0.4
# The run's log and trace share a stem (vr_launch writes the log under vr_stamp).
vr_stamp=$(date +%Y%m%d-%H%M%S)
if [ "$trace" -eq 1 ]; then
    set -- "$@" --trace "$root/out/vr/$vr_stamp.trace"
fi
vr_launch "" "$godot" --xr-mode on --resolution 960x540 --path "$game" res://viewer3d/terrain_preview.tscn -- "$world" --vr --vr-shot-dir "$root/out/vr/shots" "$@"
