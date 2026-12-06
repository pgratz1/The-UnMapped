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

src=$(cd "$(dirname "$0")/../.." && pwd -P)
root=${UNMAPPED_BUILD_ROOT:-$HOME/.cache/the-unmapped}
if [ -z "$build_dir" ]; then
    build_dir=$HOME/.cache/the-unmapped/build/$(basename "$src")/$preset
fi
godot=${GODOT:-$HOME/.cache/the-unmapped/tools/godot-4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64}
game=$build_dir/game

# 1. The build tree (as perf_bench.sh).
missing=
[ -x "$godot" ] || missing="$missing the pinned editor ($godot; tools/ci/fetch-godot.sh);"
ls "$game"/bin/*unmapped* >/dev/null 2>&1 || missing="$missing the extension ($game/bin);"
[ -e "$game/addons/terrain_3d/bin/libterrain3d.so" ] || missing="$missing Terrain3D ($game/addons/terrain_3d/bin);"
if [ -n "$missing" ]; then
    echo "vr_view.sh: the build tree $build_dir lacks:$missing build it with -DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON" >&2
    exit 2
fi

# 2. The world.
case "$world" in
    /*) ;;
    *) world=$(pwd -P)/$world ;;
esac
if [ ! -f "$world" ] || [ ! -r "$world" ]; then
    echo "vr_view.sh: $world: no such world file" >&2
    exit 2
fi

# 3. The active OpenXR runtime must be SteamVR.
runtime=
for f in "${XR_RUNTIME_JSON:-}" "${XDG_CONFIG_HOME:-$HOME/.config}/openxr/1/active_runtime.json" /etc/xdg/openxr/1/active_runtime.json; do
    if [ -n "$f" ] && [ -e "$f" ]; then
        runtime=$f
        break
    fi
done
steamvr=0
shown='not set'
if [ -n "$runtime" ]; then
    resolved=$(readlink -f "$runtime" 2>/dev/null || echo "$runtime")
    shown=$runtime
    [ "$resolved" != "$runtime" ] && shown="$runtime -> $resolved"
    name=$(grep -o '"name"[[:space:]]*:[[:space:]]*"[^"]*"' "$resolved" 2>/dev/null | head -n 1 || true)
    if printf '%s\n%s\n%s\n' "$runtime" "$resolved" "$name" | grep -qi steamvr; then
        steamvr=1
    fi
fi
if [ "$steamvr" -ne 1 ]; then
    echo "vr_view.sh: the active OpenXR runtime is $shown, not SteamVR." >&2
    echo "Fix: SteamVR > Settings > OpenXR (or Developer) > \"Set SteamVR as OpenXR runtime\"," >&2
    echo "or: mkdir -p ~/.config/openxr/1 && ln -sf ~/.steam/steam/steamapps/common/SteamVR/steamxr_linux64.json ~/.config/openxr/1/active_runtime.json" >&2
    exit 2
fi
echo "vr_view.sh: OpenXR runtime $shown"
if command -v pgrep >/dev/null 2>&1 && ! pgrep -x vrserver >/dev/null 2>&1; then
    echo "vr_view.sh: SteamVR is not running; it will be started by the runtime. Connect Steam Link on the headset first."
fi

# 4. The GPU, and Steam's environment (W73).
# Headset feedback 4 (Q): the left controller's Y button saves a picture into
# <root>/out/vr/shots/ (made on the first press).
# Headset feedback 3 (V3D-12, finding 9): the relief preview at 0.4 unless
# the caller gives --relief.
has_relief=0
for a in "$@"; do
    [ "$a" = --relief ] && has_relief=1
done
[ "$has_relief" -eq 1 ] || set -- "$@" --relief 0.4
# The run's log and trace share a stem (step 5 writes the log).
out=$root/out/vr
stamp=$(date +%Y%m%d-%H%M%S)
if [ "$trace" -eq 1 ]; then
    set -- "$@" --trace "$out/$stamp.trace"
fi
set -- "$godot" --xr-mode on --resolution 960x540 --path "$game" res://viewer3d/terrain_preview.tscn -- "$world" --vr --vr-shot-dir "$root/out/vr/shots" "$@"
if command -v nvidia-smi >/dev/null 2>&1; then
    set -- env __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only "$@"
fi
if [ "${UNMAPPED_VR_KEEP_STEAM_ENV:-0}" != 1 ]; then
    if [ -n "${LD_PRELOAD:-}" ]; then
        echo "vr_view.sh: removed LD_PRELOAD ($LD_PRELOAD) for Godot (UNMAPPED_VR_KEEP_STEAM_ENV=1 keeps it)"
        unset LD_PRELOAD
    fi
    if [ -n "${LD_LIBRARY_PATH:-}" ]; then
        kept=
        dropped=
        old_ifs=$IFS
        IFS=:
        for p in $LD_LIBRARY_PATH; do
            case "$p" in
                *[Ss]team*) dropped="$dropped${dropped:+:}$p" ;;
                *) kept="$kept${kept:+:}$p" ;;
            esac
        done
        IFS=$old_ifs
        if [ -n "$dropped" ]; then
            echo "vr_view.sh: removed Steam's entries from LD_LIBRARY_PATH for Godot ($dropped)"
            if [ -n "$kept" ]; then
                export LD_LIBRARY_PATH="$kept"
            else
                unset LD_LIBRARY_PATH
            fi
        fi
    fi
fi

if [ "$dry" -eq 1 ]; then
    printf 'vr_view.sh: command:'
    for a in "$@"; do
        printf ' %s' "$a"
    done
    printf '\n'
    exit 0
fi

# 5. The run.
case "$out/" in
    "$src"/*) echo "vr_view.sh: $out is inside the source tree" >&2; exit 2 ;;
esac
mkdir -p "$out"
log=$out/$stamp.log
status=$log.status
echo "vr_view.sh: log $log"
cd "$out"
{
    rc=0
    "$@" 2>&1 || rc=$?
    echo "$rc" > "$status"
} | tee "$log"
rc=$(cat "$status" 2>/dev/null || echo 1)
rm -f "$status"
if [ "$rc" -ne 0 ]; then
    # Headset feedback 2: exit 4 is the viewer's VR watchdog (no frame for
    # 10 s), 5 a session the runtime reported lost; both mean SteamVR went
    # away more likely than the viewer.
    echo "vr_view.sh: the viewer exited with $rc (log $log)." >&2
    echo "vr_view.sh: if SteamVR stopped or crashed, quit and restart SteamVR before the next run; its own logs are in the Steam 'logs' directory (~/.steam/steam/logs/, for example vrserver.txt and vrcompositor.txt)." >&2
fi
exit "$rc"
