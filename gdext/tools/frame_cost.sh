#!/bin/sh
# V3D-16 5.7: the measured flat tour (spec docs/specs/v3d-16-frame-cost.md 5.5).
#
#   gdext/tools/frame_cost.sh [--preset linux-gcc-release] [--build-dir DIR] [--world FILE]
#                             [--stereo] [--virtual] [--vsync on|off|both] [--extra "<viewer options>"]
#   gdext/tools/frame_cost.sh --attribute [<stops>] [--preset ...] [--build-dir DIR] [--world FILE]
#                             [--virtual] [--extra "<viewer options>"]
#
# Runs --tour-run gdext/tools/tours/frame-cost-1024.txt at noon in clear
# weather, quality flat, full screen at the monitor's own resolution, with the
# tour's per-place pitch, fly and weather step; with --stereo also a second run
# through the stereo proxy (two eye views of 2368 x 2536, quality vr) as an
# estimate for a VR machine. --vsync both runs each with vsync on and then off
# (default on). A run draws about 55,000 frames (ten places of a settle of at
# most 900 frames, 2700 still and 2700 looking; place 8 also flies 1080),
# since poses go by frame, not by clock: about 15 minutes at 60 Hz with vsync
# on, less at a higher refresh or with vsync off. Do not touch the mouse or
# keyboard while it runs.
#
# It builds nothing; the build tree must hold the extension and Terrain3D
# (-DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON). The world is
# seed 42 at 1024 from this build's generator: <root>/out/perf/seed42-1024-g<generator version>-s<schema>.db,
# generated once when missing (--world names another file). It prints only
# the UNMAPPED-FLAT lines, the stops lines and the adapter (paste that block
# back); the full log and the frame traces go to
# <root>/out/perf/frame-cost-<date>-<time>.log and .<n>.trace. Nothing is
# written into the source tree. On the real display the viewer is pushed onto
# the discrete NVIDIA GPU when nvidia-smi exists (as perf_bench.sh does);
# --virtual wraps each run in xvfb-run (a virtual display, frame times
# indicative only): agents use only that form.
#
# --attribute [<stops>] (spec 5.3, r4) runs the viewer's --attribute instead
# of the tour run, once per stop (default 2,3,5,6,7,8: one control and the
# five expensive stops; a comma list of stops of the tour), at the stop's
# pose and pitch, noon, clear weather, quality vr through the stereo proxy at
# the headset's eye size (2368 x 2536), vsync off, with Godot's --gpu-profile
# so that the lines' passes (opaque, transparent, shadow) are timed. For each stop it prints the
# base GPU time (p10 and mean; the headset's stops figures are means), the
# classes sorted by milliseconds saved, largest first, and the total line.
# Each stop draws about 48,000 frames (18 classes, 4 rounds of 660) after a
# start and settle of about 2 minutes: about 10 minutes a stop at 8 to 11 ms a
# frame, so the default six stops take about an hour (timeout 40 minutes a
# stop). Do not touch the mouse or keyboard.

set -eu

preset=linux-gcc-release
build_dir=
world=
stereo=0
virtual=0
vsyncs=on
extra=
attribute=0
stops=2,3,5,6,7,8
while [ $# -gt 0 ]; do
    case "$1" in
        --preset) preset=$2; shift 2 ;;
        --build-dir) build_dir=$2; shift 2 ;;
        --world) world=$2; shift 2 ;;
        --stereo) stereo=1; shift ;;
        --virtual) virtual=1; shift ;;
        --vsync) case "$2" in on|off) vsyncs=$2 ;; both) vsyncs="on off" ;; *) echo "frame_cost.sh: --vsync $2: on, off or both" >&2; exit 2 ;; esac; shift 2 ;;
        --extra) extra=$2; shift 2 ;;
        --attribute)
            attribute=1; shift
            case "${1:-}" in [0-9]*) stops=$1; shift ;; esac ;;
        -h|--help) sed -n '2,40p' "$0"; exit 0 ;;
        *) echo "frame_cost.sh: unknown argument $1" >&2; exit 2 ;;
    esac
done

src=$(cd "$(dirname "$0")/../.." && pwd -P)
root=${UNMAPPED_BUILD_ROOT:-$HOME/.cache/the-unmapped}
if [ -z "$build_dir" ]; then
    build_dir=$HOME/.cache/the-unmapped/build/$(basename "$src")/$preset
fi
out=$root/out/perf
case "$out/" in
    "$src"/*) echo "frame_cost.sh: $out is inside the source tree" >&2; exit 2 ;;
esac
godot=${GODOT:-$HOME/.cache/the-unmapped/tools/godot-4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64}
cli=$build_dir/tools/worldgen-cli/worldgen-cli
game=$build_dir/game
trace_tool=$build_dir/gdext/gdext-trace
tour=$src/gdext/tools/tours/frame-cost-1024.txt

missing=
[ -x "$godot" ] || missing="$missing the pinned editor ($godot; tools/ci/fetch-godot.sh);"
[ -x "$cli" ] || missing="$missing worldgen-cli ($cli);"
ls "$game"/bin/*unmapped* >/dev/null 2>&1 || missing="$missing the extension ($game/bin);"
[ -e "$game/addons/terrain_3d/bin/libterrain3d.so" ] || missing="$missing Terrain3D ($game/addons/terrain_3d/bin);"
if [ -n "$missing" ]; then
    echo "frame_cost.sh: the build tree $build_dir lacks:$missing build it with -DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON" >&2
    exit 2
fi

mkdir -p "$out"
stamp=$(date +%Y%m%d-%H%M%S)
log=$out/frame-cost-$stamp.log
: > "$log"

if [ -z "$world" ]; then
    # "worldgen-cli <generator version> schema <n> sqlite <version>": the fields are taken by
    # the word before them, never by position, and a line that does not parse is refused.
    vline=$("$cli" --version 2>/dev/null | sed -n '1p')
    version=$(printf '%s\n' "$vline" | awk '{ for (i = 1; i < NF; ++i) if ($i == "worldgen-cli") { print $(i + 1); exit } }')
    schema=$(printf '%s\n' "$vline" | awk '{ for (i = 1; i < NF; ++i) if ($i == "schema") { print $(i + 1); exit } }')
    case $version in
        [0-9]*.[0-9]*.[0-9]*) ;;
        *) echo "frame_cost.sh: no generator version in '$vline' ($cli --version)" >&2; exit 2 ;;
    esac
    case $schema in
        ''|*[!0-9]*) echo "frame_cost.sh: no schema version in '$vline' ($cli --version)" >&2; exit 2 ;;
    esac
    world=$out/seed42-1024-g$version-s$schema.db
    if [ ! -f "$world" ]; then
        echo "frame_cost.sh: generating seed 42 at 1024 (once, a few minutes)"
        "$cli" generate --seed 42 --map-size 1024 --data "$src/game/data" --out "$world" >> "$log" 2>&1
    fi
fi
[ -f "$world" ] || { echo "frame_cost.sh: no world file $world" >&2; exit 2; }

if [ "$virtual" -eq 0 ]; then
    echo "Before the run: plug the laptop in, close other GPU programs (games, video, browsers with"
    echo "hardware acceleration), and set the power profile to performance. Do not touch the window."
    echo "This script changes no system setting."
fi
have_smi=0
command -v nvidia-smi >/dev/null 2>&1 && have_smi=1

# The tour's per-place options (5.5): pitches of stops 3 to 9, stop 8's fly, stop 10's storm.
pitches="3 -33 4 -13 5 -19 6 26 9 -7"
places=
set -- $pitches
while [ $# -gt 0 ]; do places="$places--tour-pitch $1 $2 "; shift 2; done
places="$places--tour-fly 8 90 40 12 --tour-step 10 storm"
display=real
[ "$virtual" -eq 1 ] && display=virtual

if [ "$attribute" -eq 1 ]; then
    start=$(date +%s)
    failed=0
    adapter_shown=0
    for s in $(echo "$stops" | tr ',' ' '); do
        line=$(grep -E "^$s " "$tour" || true)
        case "$line" in *": --at "*) ;; *) echo "frame_cost.sh: --attribute: no stop $s in $tour" >&2; failed=1; continue ;; esac
        name=$(echo "$line" | sed 's/: --at .*//; s/^[0-9]* //')
        pose=$(echo "$line" | sed 's/.*: \(--at .*\)$/\1/')
        pitch=0
        set -- $pitches
        while [ $# -gt 0 ]; do [ "$1" = "$s" ] && pitch=$2; shift 2; done
        set -- "$godot"
        if [ "$virtual" -eq 1 ]; then
            set -- env -u WAYLAND_DISPLAY xvfb-run -a -s "-screen 0 1600x900x24" "$@" --display-driver x11
        elif [ "$have_smi" -eq 1 ]; then
            set -- env __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only "$@"
        fi
        # shellcheck disable=SC2086 # the pose is a list of options
        # --gpu-profile (an engine option) makes Godot capture the render
        # passes' timestamps, which fill the lines' "passes" fields.
        set -- "$@" --gpu-profile --path "$game" res://viewer3d/terrain_preview.tscn -- "$world" \
            --attribute "stop$s" $pose --pitch "$pitch" --time noon --weather clear \
            --stereo-proxy 2368x2536 --quality vr
        # shellcheck disable=SC2086
        [ -n "$extra" ] && set -- "$@" $extra
        echo "==== attribute stop $s: $*" >> "$log"
        t0=$(date +%s)
        command -v timeout >/dev/null 2>&1 && set -- timeout 2400 "$@"
        rc=0
        part=$out/frame-cost-$stamp.part
        (cd /tmp && exec "$@") > "$part" 2>&1 || rc=$?
        t1=$(date +%s)
        cat "$part" >> "$log"
        echo "==== attribute stop $s: exit $rc, $((t1 - t0)) s" >> "$log"
        echo
        echo "== stop $s, $name (pitch $pitch; $((t1 - t0)) s, exit $rc)"
        grep -a "^UNMAPPED-ATTRIB v1: stop$s class " "$part" | awk '
            { if (match($0, /means [-0-9.]+,/)) { m[n++] = substr($0, RSTART + 6, RLENGTH - 7) + 0 } }
            END {
                if (n == 0) exit
                for (i = 0; i < n; i++) for (j = i + 1; j < n; j++) if (m[j] < m[i]) { t = m[i]; m[i] = m[j]; m[j] = t }
                med = (n % 2) ? m[(n - 1) / 2] : (m[n / 2 - 1] + m[n / 2]) / 2
                printf "   BASE GPU (mean, median over the class lines) %.2f ms\n", med
            }' || true
        grep -a "^UNMAPPED-ATTRIB v1: stop$s total: " "$part" | sed 's/.* total: base \([-0-9.]*\) ms.*/   BASE GPU (p10, median of every base measure) \1 ms/' || true
        grep -a "^UNMAPPED-ATTRIB v1: stop$s class " "$part" \
            | sed 's/^\(.*saves \([-0-9.]*\) ms.*\)$/\2	\1/' | sort -t '	' -k1,1 -g -r | cut -f 2- || true
        grep -a -e "^UNMAPPED-ATTRIB v1: stop$s total: " -e "^UNMAPPED-ATTRIB v1: stop$s passes " -e 'not settled after' -e '^SCRIPT ERROR' -e '^--' -e 'cannot be combined' "$part" || true
        if [ "$adapter_shown" -eq 0 ]; then
            grep -a -m 1 -o 'Vulkan [^ ]* - [^-]* - Using Device #[0-9]*: .*' "$part" && adapter_shown=1 || true
        fi
        rm -f "$part"
        [ "$rc" -eq 0 ] || failed=1
    done
    end=$(date +%s)
    echo
    echo "Shadows: casters-near, casters-rocks and casters-terrain keep the class drawn and stop it casting (its shadow cost);"
    echo "near, rocks and terrain hide the class in colour and shadow; shadows turns the sun's shadow off; each line's"
    echo "'shadow a -> b' is the shadow pass. Plants' colour cost is roughly near less casters-near."
    echo "frame_cost.sh: $((end - start)) s in all; full log $log"
    exit "$failed"
fi
views=mono
[ "$stereo" -eq 1 ] && views="mono stereo"
start=$(date +%s)
failed=0
n=0
for view in $views; do
    for vs in $vsyncs; do
        n=$((n + 1))
        trace=$out/frame-cost-$stamp.$n.trace
        set -- "$godot"
        if [ "$virtual" -eq 1 ]; then
            set -- env -u WAYLAND_DISPLAY xvfb-run -a -s "-screen 0 1600x900x24" "$@" --display-driver x11
        elif [ "$have_smi" -eq 1 ]; then
            set -- env __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only "$@"
        fi
        set -- "$@" --path "$game" res://viewer3d/terrain_preview.tscn -- "$world" \
            --tour-run "$tour" --time noon --weather clear --fullscreen --vsync "$vs" --perf-display "$display" \
            --trace "$trace"
        # shellcheck disable=SC2086 # lists of options
        set -- "$@" $places
        if [ "$view" = stereo ]; then
            set -- "$@" --stereo-proxy 2368x2536 --quality vr
        else
            set -- "$@" --quality flat
        fi
        # shellcheck disable=SC2086
        [ -n "$extra" ] && set -- "$@" $extra
        label="$view vsync $vs"
        echo "==== $label: $*" >> "$log"
        t0=$(date +%s)
        command -v timeout >/dev/null 2>&1 && set -- timeout 2400 "$@"
        rc=0
        part=$out/frame-cost-$stamp.part
        (cd /tmp && exec "$@") > "$part" 2>&1 || rc=$?
        t1=$(date +%s)
        cat "$part" >> "$log"
        echo "==== $label: exit $rc, $((t1 - t0)) s" >> "$log"
        echo "== $label ($((t1 - t0)) s, exit $rc)"
        grep -a -e '^UNMAPPED-FLAT' -e '^UNMAPPED-VR-TRACE: stop ' -e 'not settled after' -e 'the tour waits' -e 'drawing again after' -e '^SCRIPT ERROR' -e 'refused\|cannot be combined' "$part" || true
        grep -a -m 1 -o 'Vulkan [^ ]* - [^-]* - Using Device #[0-9]*: .*' "$part" || true
        rm -f "$part"
        [ "$rc" -eq 0 ] || failed=1
    done
done
end=$(date +%s)
echo "frame_cost.sh: $((end - start)) s in all; full log $log; traces $out/frame-cost-$stamp.*.trace (read with $trace_tool summary|stops <file>)"
exit "$failed"
