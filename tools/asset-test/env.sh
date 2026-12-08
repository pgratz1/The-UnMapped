# Source this file: variables for the asset generation test. Keeps every cache off the root disk.
export AT_TOOLS="${AT_TOOLS:-$HOME/.cache/the-unmapped/tools/asset-test}"
export AT_OUT="${AT_OUT:-$HOME/.cache/the-unmapped/out/asset-test}"
export HF_HOME="$AT_TOOLS/hf"
export HF_HUB_DISABLE_TELEMETRY=1
export HF_HUB_OFFLINE="${HF_HUB_OFFLINE:-0}"
export PIP_CACHE_DIR="$AT_TOOLS/pip-cache"
export UV_CACHE_DIR="$AT_TOOLS/uv-cache"
export MAMBA_ROOT_PREFIX="$AT_TOOLS/mamba"
export CONDA_PKGS_DIRS="$AT_TOOLS/pkgs"
export TORCH_HOME="$AT_TOOLS/torch"
export TORCH_EXTENSIONS_DIR="$AT_TOOLS/torch-extensions"
export TRITON_CACHE_DIR="$AT_TOOLS/triton-cache"
export XDG_CACHE_HOME="$AT_TOOLS/xdg-cache"
export TMPDIR="$AT_TOOLS/tmp"
export PYTHONNOUSERSITE=1
mkdir -p "$TMPDIR"
