#!/usr/bin/env bash
# Asset generation test, phase A: environments for TRELLIS.2 and the concept-image model.
#
# Run by hand; idempotent (each step is skipped when its result is already there).
# Needs no root. Everything goes under $AT_TOOLS (default ~/.cache/the-unmapped/tools/asset-test),
# which must be on a disk with room (about 60 GB with the weights).
#
#   tools/asset-test/setup_env.sh            # everything
#   tools/asset-test/setup_env.sh envs       # environments only
#   tools/asset-test/setup_env.sh weights    # model weights only
#
# Result:
#   $AT_TOOLS/bin/micromamba
#   $AT_TOOLS/envs/trellis2   python 3.10, CUDA 12.4 toolkit, GCC 13, torch 2.6.0+cu124, TRELLIS.2 extensions
#   $AT_TOOLS/envs/concept    python 3.12, torch (cu128), diffusers: the concept-image model
#   $AT_TOOLS/src/...         pinned source checkouts
#   $AT_TOOLS/hf              HF_HOME: pinned model snapshots
# Source tools/asset-test/env.sh to get the variables in another shell.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=env.sh
source "$HERE/env.sh"
WHAT="${1:-all}"

mkdir -p "$AT_TOOLS"/{bin,src,envs,hf,pip-cache,pkgs,tmp} "$AT_OUT"

MM_VERSION=2.10.0-0
TRELLIS2_COMMIT=75fbf0183001ed9876c8dbb35de6b68552ee08bd
CUMESH_COMMIT=12289e1062f0603f2f0d0771b02e1395d247f26f
FLEXGEMM_COMMIT=6dd94a859c26ee8246888502eada3dd8ad85532e
NVDIFFRAST_COMMIT=253ac4fcea7de5f396371124af597e6cc957bfae   # tag v0.4.0
NVDIFFREC_COMMIT=b296927cc7fd01c2ac1087c8065c4d7248f72da4    # branch renderutils
UTILS3D_COMMIT=9a4eb15e4021b67b12c460c7057d642626897ec8      # as in TRELLIS.2 setup.sh

log() { printf '\n=== %s\n' "$*"; }

checkout() { # url dir commit
    local url=$1 dir=$AT_TOOLS/src/$2 commit=$3
    if [ ! -d "$dir/.git" ]; then git clone -q "$url" "$dir"; fi
    if [ "$(git -C "$dir" rev-parse HEAD)" != "$commit" ]; then
        git -C "$dir" fetch -q origin "$commit" 2>/dev/null || git -C "$dir" fetch -q --all
        git -C "$dir" -c advice.detachedHead=false checkout -q "$commit"
    fi
    git -C "$dir" submodule update -q --init --recursive
}

envs() {
    # --- micromamba (static binary from the official release page)
    if [ ! -x "$AT_TOOLS/bin/micromamba" ]; then
        log "micromamba $MM_VERSION"
        curl -fsSL -o "$AT_TOOLS/bin/micromamba" \
            "https://github.com/mamba-org/micromamba-releases/releases/download/$MM_VERSION/micromamba-linux-64"
        chmod +x "$AT_TOOLS/bin/micromamba"
    fi
    MM="$AT_TOOLS/bin/micromamba"

    # --- sources
    log "sources"
    checkout https://github.com/microsoft/TRELLIS.2.git TRELLIS.2 "$TRELLIS2_COMMIT"
    checkout https://github.com/JeffreyXiang/CuMesh.git CuMesh "$CUMESH_COMMIT"
    checkout https://github.com/JeffreyXiang/FlexGEMM.git FlexGEMM "$FLEXGEMM_COMMIT"
    checkout https://github.com/NVlabs/nvdiffrast.git nvdiffrast "$NVDIFFRAST_COMMIT"
    checkout https://github.com/JeffreyXiang/nvdiffrec.git nvdiffrec "$NVDIFFREC_COMMIT"

    # --- trellis2 env: python, CUDA 12.4 toolkit (NVIDIA channel), GCC 13 (conda-forge)
    local E=$AT_TOOLS/envs/trellis2
    if [ ! -x "$E/bin/nvcc" ]; then
        log "trellis2 conda env"
        "$MM" create -y -p "$E" -c nvidia/label/cuda-12.4.1 -c conda-forge --override-channels \
            python=3.10 cuda-toolkit=12.4.1 cuda-driver-dev=12.4.127 gcc_linux-64=13 gxx_linux-64=13 ninja git
    fi
    if [ ! -e "$E/lib/stubs/libcuda.so" ]; then
        # libcuda stub for linking (nvdiffrec's renderutils links -lcuda); the driver's library is used at run time
        "$MM" install -y -p "$E" -c nvidia/label/cuda-12.4.1 --override-channels cuda-driver-dev=12.4.127
    fi
    local PY=$E/bin/python
    local PIP="$PY -m pip"
    if ! "$PY" -c 'import torch; assert torch.__version__.startswith("2.6.0")' 2>/dev/null; then
        log "torch 2.6.0 cu124"
        $PIP install torch==2.6.0 torchvision==0.21.0 --index-url https://download.pytorch.org/whl/cu124
    fi
    log "basic python packages"
    $PIP install -q imageio imageio-ffmpeg tqdm easydict opencv-python-headless ninja trimesh \
        transformers==4.56.2 huggingface_hub safetensors accelerate kornia timm==1.0.22 einops zstandard pandas \
        pillow "numpy<2.3" scipy psutil
    if ! "$PY" -c 'import utils3d' 2>/dev/null; then
        $PIP install "git+https://github.com/EasternJournalist/utils3d.git@$UTILS3D_COMMIT"
    fi
    if ! "$PY" -c 'import flash_attn' 2>/dev/null; then
        log "flash-attn 2.7.3 (prebuilt wheel from the official release)"
        $PIP install "https://github.com/Dao-AILab/flash-attention/releases/download/v2.7.3/flash_attn-2.7.3+cu12torch2.6cxx11abiFALSE-cp310-cp310-linux_x86_64.whl"
    fi

    # Build variables for the CUDA extensions: the env's nvcc and GCC 13, Ada only.
    (
        export CUDA_HOME=$E PATH=$E/bin:$PATH
        export CC=$E/bin/x86_64-conda-linux-gnu-gcc CXX=$E/bin/x86_64-conda-linux-gnu-g++
        export CUDAHOSTCXX=$CXX NVCC_CCBIN=$CXX
        export CPATH=$E/targets/x86_64-linux/include${CPATH:+:$CPATH}
        export LIBRARY_PATH=$E/lib:$E/lib/stubs:$E/targets/x86_64-linux/lib${LIBRARY_PATH:+:$LIBRARY_PATH}
        export TORCH_CUDA_ARCH_LIST=8.9 MAX_JOBS=${MAX_JOBS:-8}
        build() { # module dir
            if "$PY" -c "import $1" 2>/dev/null; then echo "[ok] $1"; return; fi
            log "build $1"
            $PIP install --no-build-isolation "$2"
        }
        build nvdiffrast.torch "$AT_TOOLS/src/nvdiffrast"
        build nvdiffrec_render "$AT_TOOLS/src/nvdiffrec"
        build cumesh "$AT_TOOLS/src/CuMesh"
        build flex_gemm "$AT_TOOLS/src/FlexGEMM"
        # o-voxel is built from a copy, as the official setup.sh does, so the checkout stays clean
        if ! "$PY" -c 'import o_voxel' 2>/dev/null; then
            rm -rf "$AT_TOOLS/tmp/o-voxel" && cp -r "$AT_TOOLS/src/TRELLIS.2/o-voxel" "$AT_TOOLS/tmp/o-voxel"
            build o_voxel "$AT_TOOLS/tmp/o-voxel"
        fi
    )

    # --- concept env: current torch and diffusers for the image model and nothing else
    local C=$AT_TOOLS/envs/concept
    if [ ! -x "$C/bin/python" ]; then
        log "concept conda env"
        "$MM" create -y -p "$C" -c conda-forge --override-channels python=3.12
    fi
    if ! "$C/bin/python" -c 'import diffusers, torch' 2>/dev/null; then
        log "concept python packages"
        "$C/bin/python" -m pip install torch==2.9.1 torchvision --index-url https://download.pytorch.org/whl/cu128
        "$C/bin/python" -m pip install diffusers==0.43.0 transformers==5.25.0 accelerate safetensors huggingface_hub \
            sentencepiece pillow tomli-w
    fi
}

weights() {
    log "model weights (pinned revisions, anonymous)"
    "$AT_TOOLS/envs/trellis2/bin/python" -I "$HERE/fetch_weights.py" "$@"
}

case "$WHAT" in
    all) envs; weights ;;
    envs) envs ;;
    weights) shift || true; weights "$@" ;;
    *) echo "usage: $0 [all|envs|weights]"; exit 2 ;;
esac
log "done"
