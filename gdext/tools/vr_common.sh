# Shared by vr_view.sh (V3D-11 8) and vr_props.sh (V3D-11a 5.2); sourced,
# not run. POSIX sh. The caller sets vr_tag (its name, the prefix of every
# line), preset and build_dir, and calls, in order:
#
#   vr_paths                  src, root, build_dir, godot, game
#   vr_check_build <0|1>      the editor, the extension, and Terrain3D when 1
#   vr_check_runtime          the active OpenXR runtime must be SteamVR
#   vr_launch <log stem> <command...>
#                             the NVIDIA GPU, Steam's environment removed,
#                             --dry-run's print (dry=1), or the run with its
#                             log; exits with Godot's status. When the
#                             caller sets vr_stamp, the log is
#                             <log stem><vr_stamp>.log (vr_view.sh: the
#                             trace's stem)

vr_paths() {
    src=$(cd "$(dirname "$0")/../.." && pwd -P)
    root=${UNMAPPED_BUILD_ROOT:-$HOME/.cache/the-unmapped}
    if [ -z "$build_dir" ]; then
        build_dir=$HOME/.cache/the-unmapped/build/$(basename "$src")/$preset
    fi
    godot=${GODOT:-$HOME/.cache/the-unmapped/tools/godot-4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64}
    game=$build_dir/game
}

# 1. The build tree (as perf_bench.sh).
vr_check_build() {
    missing=
    [ -x "$godot" ] || missing="$missing the pinned editor ($godot; tools/ci/fetch-godot.sh);"
    ls "$game"/bin/*unmapped* >/dev/null 2>&1 || missing="$missing the extension ($game/bin);"
    if [ "$1" = 1 ]; then
        [ -e "$game/addons/terrain_3d/bin/libterrain3d.so" ] || missing="$missing Terrain3D ($game/addons/terrain_3d/bin);"
    fi
    if [ -n "$missing" ]; then
        echo "$vr_tag: the build tree $build_dir lacks:$missing build it with -DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON" >&2
        exit 2
    fi
}

# 3. The active OpenXR runtime must be SteamVR.
vr_check_runtime() {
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
        echo "$vr_tag: the active OpenXR runtime is $shown, not SteamVR." >&2
        echo "Fix: SteamVR > Settings > OpenXR (or Developer) > \"Set SteamVR as OpenXR runtime\"," >&2
        echo "or: mkdir -p ~/.config/openxr/1 && ln -sf ~/.steam/steam/steamapps/common/SteamVR/steamxr_linux64.json ~/.config/openxr/1/active_runtime.json" >&2
        exit 2
    fi
    echo "$vr_tag: OpenXR runtime $shown"
    if command -v pgrep >/dev/null 2>&1 && ! pgrep -x vrserver >/dev/null 2>&1; then
        echo "$vr_tag: SteamVR is not running; it will be started by the runtime. Connect Steam Link on the headset first."
    fi
}

# 4. The GPU, and Steam's environment (W73); 5. the run.
vr_launch() {
    log_stem=$1
    shift
    if command -v nvidia-smi >/dev/null 2>&1; then
        set -- env __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only "$@"
    fi
    if [ "${UNMAPPED_VR_KEEP_STEAM_ENV:-0}" != 1 ]; then
        if [ -n "${LD_PRELOAD:-}" ]; then
            echo "$vr_tag: removed LD_PRELOAD ($LD_PRELOAD) for Godot (UNMAPPED_VR_KEEP_STEAM_ENV=1 keeps it)"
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
                echo "$vr_tag: removed Steam's entries from LD_LIBRARY_PATH for Godot ($dropped)"
                if [ -n "$kept" ]; then
                    export LD_LIBRARY_PATH="$kept"
                else
                    unset LD_LIBRARY_PATH
                fi
            fi
        fi
    fi

    if [ "$dry" -eq 1 ]; then
        printf '%s: command:' "$vr_tag"
        for a in "$@"; do
            printf ' %s' "$a"
        done
        printf '\n'
        exit 0
    fi

    out=$root/out/vr
    case "$out/" in
        "$src"/*) echo "$vr_tag: $out is inside the source tree" >&2; exit 2 ;;
    esac
    mkdir -p "$out"
    log=$out/$log_stem${vr_stamp:-$(date +%Y%m%d-%H%M%S)}.log
    status=$log.status
    echo "$vr_tag: log $log"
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
        echo "$vr_tag: the viewer exited with $rc (log $log)." >&2
        echo "$vr_tag: if SteamVR stopped or crashed, quit and restart SteamVR before the next run; its own logs are in the Steam 'logs' directory (~/.steam/steam/logs/, for example vrserver.txt and vrcompositor.txt)." >&2
    fi
    exit "$rc"
}
