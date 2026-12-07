#!/bin/sh
# V3D-10 6.4: the owner's one command for the 3D terrain viewer's bench.
#
#   gdext/tools/perf_bench.sh [--preset linux-gcc-release] [--quality flat|vr|all] [--virtual] [--build-dir DIR]
#                             [--water] [--view mono|stereo|all] [--size 1024|2048|all] [--extra "<viewer options>"]
#
# --water runs the water paths of V3D-12 6.4 (--perf water: P-shore,
# P-river, P-stream) instead of --perf all; --extra appends viewer options to
# every run (for example --extra "--look-v3d11 water" for the before
# figures); --view and --size pick the runs (default all).
# Runs the preview's uncapped bench (--perf all: the five camera paths of
# spec docs/specs/v3d-10-performance.md 5) on seed 42 at 1024 and 2048, for
# each requested quality level, once in the 1600 x 900 window (mono) and
# once with the stereo proxy (two eye views of 2368 x 2536, the Quest 3 under SteamVR). It builds
# nothing; the preset's build tree must hold the extension and Terrain3D
# (configure with -DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON).
#
# It prints only the UNMAPPED-PERF lines and the GPU memory read by
# nvidia-smi before and after each run (paste that block back); the full log
# goes to ~/.cache/the-unmapped/out/perf/<date>-<time>.log. The worlds are
# generated there too when missing. Nothing is written into the source tree.
#
# On the real display the viewer is pushed onto the discrete NVIDIA GPU
# (PRIME render offload and the NVIDIA Vulkan layer's NVIDIA_only) when
# nvidia-smi exists; every line names the adapter actually used. --virtual
# wraps each run in xvfb-run (a virtual X display, frame times indicative
# only): agents use only that form.

set -eu

preset=linux-gcc-release
quality=all
virtual=0
build_dir=
paths=all
views="mono stereo"
sizes="1024 2048"
extra=
while [ $# -gt 0 ]; do
    case "$1" in
        --preset) preset=$2; shift 2 ;;
        --quality) quality=$2; shift 2 ;;
        --virtual) virtual=1; shift ;;
        --build-dir) build_dir=$2; shift 2 ;;
        --water) paths=water; shift ;;
        --view) case "$2" in all) views="mono stereo" ;; mono|stereo) views=$2 ;; *) echo "perf_bench.sh: --view $2: mono, stereo or all" >&2; exit 2 ;; esac; shift 2 ;;
        --size) case "$2" in all) sizes="1024 2048" ;; 1024|2048) sizes=$2 ;; *) echo "perf_bench.sh: --size $2: 1024, 2048 or all" >&2; exit 2 ;; esac; shift 2 ;;
        --extra) extra=$2; shift 2 ;;
        -h|--help) sed -n '2,30p' "$0"; exit 0 ;;
        *) echo "perf_bench.sh: unknown argument $1" >&2; exit 2 ;;
    esac
done
case "$quality" in
    flat) levels=flat ;;
    vr) levels=vr ;;
    all) levels="flat vr" ;;
    *) echo "perf_bench.sh: --quality $quality: flat, vr or all" >&2; exit 2 ;;
esac

src=$(cd "$(dirname "$0")/../.." && pwd -P)
root=${UNMAPPED_BUILD_ROOT:-$HOME/.cache/the-unmapped}
if [ -z "$build_dir" ]; then
    build_dir=$HOME/.cache/the-unmapped/build/$(basename "$src")/$preset
fi
out=$root/out/perf
case "$out/" in
    "$src"/*) echo "perf_bench.sh: $out is inside the source tree" >&2; exit 2 ;;
esac
godot=${GODOT:-$HOME/.cache/the-unmapped/tools/godot-4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64}
cli=$build_dir/tools/worldgen-cli/worldgen-cli
game=$build_dir/game

missing=
[ -x "$godot" ] || missing="$missing the pinned editor ($godot; tools/ci/fetch-godot.sh);"
[ -x "$cli" ] || missing="$missing worldgen-cli ($cli);"
ls "$game"/bin/*unmapped* >/dev/null 2>&1 || missing="$missing the extension ($game/bin);"
[ -e "$game/addons/terrain_3d/bin/libterrain3d.so" ] || missing="$missing Terrain3D ($game/addons/terrain_3d/bin);"
if [ -n "$missing" ]; then
    echo "perf_bench.sh: the build tree $build_dir lacks:$missing build it with -DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON" >&2
    exit 2
fi

mkdir -p "$out"
stamp=$(date +%Y%m%d-%H%M%S)
log=$out/$stamp.log
: > "$log"

for n in 1024 2048; do
    if [ ! -f "$out/seed42-$n.db" ]; then
        echo "perf_bench.sh: generating seed 42 at $n (once)"
        "$cli" generate --seed 42 --map-size "$n" --data "$src/game/data" --out "$out/seed42-$n.db" >> "$log" 2>&1
    fi
done

if [ "$virtual" -eq 0 ]; then
    echo "Before the run: plug the laptop in, close other GPU programs (games, video, browsers with"
    echo "hardware acceleration), and set the power profile to performance. Do not touch the window."
    echo "This script changes no system setting."
fi

have_smi=0
command -v nvidia-smi >/dev/null 2>&1 && have_smi=1
gpu_mem() {
    if [ "$have_smi" -eq 1 ]; then
        nvidia-smi --query-gpu=name,memory.used --format=csv,noheader 2>/dev/null | head -n 1
    else
        echo "no nvidia-smi"
    fi
}

display=real
[ "$virtual" -eq 1 ] && display=virtual
start=$(date +%s)
failed=0
for n in $sizes; do
    for level in $levels; do
        for view in $views; do
            label="$level $view map $n"
            set -- "$godot"
            if [ "$virtual" -eq 1 ]; then
                set -- env -u WAYLAND_DISPLAY xvfb-run -a -s "-screen 0 1600x900x24" "$@" --display-driver x11
            elif [ "$have_smi" -eq 1 ]; then
                set -- env __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only "$@"
            fi
            set -- "$@" --resolution 1600x900 --path "$game" res://viewer3d/terrain_preview.tscn -- "$out/seed42-$n.db" \
                --perf "$paths" --perf-display "$display" --hud off --quality "$level"
            [ "$view" = stereo ] && set -- "$@" --stereo-proxy
            # shellcheck disable=SC2086 # --extra is a list of options
            [ -n "$extra" ] && set -- "$@" $extra
            before=$(gpu_mem)
            echo "==== $label: $*" >> "$log"
            t0=$(date +%s)
            if command -v timeout >/dev/null 2>&1; then
                set -- timeout 2400 "$@"
            fi
            rc=0
            part=$out/$stamp.part
            (cd /tmp && exec "$@") > "$part" 2>&1 &
            pid=$!
            # The GPU memory in use while the viewer runs: the largest of
            # nvidia-smi's readings every 5 s (the engine reads 0 there).
            peak=0
            while kill -0 "$pid" 2>/dev/null; do
                if [ "$have_smi" -eq 1 ]; then
                    used=$(nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits 2>/dev/null | head -n 1 | tr -dc '0-9')
                    [ -n "$used" ] && [ "$used" -gt "$peak" ] && peak=$used
                fi
                sleep 5
            done
            wait "$pid" || rc=$?
            after=$(gpu_mem)
            t1=$(date +%s)
            cat "$part" >> "$log"
            echo "==== $label: exit $rc, $((t1 - t0)) s" >> "$log"
            # Among them the watchdog's line when frames stopped for 60 s
            # (UNMAPPED-PERF v1: hang path <name> phase <what> in <stage>
            # frame <n>, exit 3); the next run then goes on.
            grep -a -e '^UNMAPPED-PERF' -e 'ribbon vertices drawn' -e '^UNMAPPED-TERRAIN-BENCH: water' "$part" || true
            rm -f "$part"
            echo "UNMAPPED-PERF v1: gpu memory $label: before $before; peak while running $peak MiB; after $after; run $((t1 - t0)) s, exit $rc"
            [ "$rc" -eq 0 ] || failed=1
        done
    done
done
end=$(date +%s)
echo "perf_bench.sh: $((end - start)) s in all; full log $log"
exit "$failed"
