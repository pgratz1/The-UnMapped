"""Download the model weights of the asset generation test at pinned revisions (anonymous).

Run through setup_env.sh (it sets HF_HOME under the tools folder). Arguments name groups to fetch;
default: all groups.  Groups: trellis2, concept-klein, concept-zimage.

Not downloaded on purpose:
  briaai/RMBG-2.0 (named by TRELLIS.2's pipeline.json): non-commercial licence, gated.
  facebook/dinov3-vitl16-pretrain-lvd1689m (named by pipeline.json): gated on Hugging Face; the
  same weights come from timm/vit_large_patch16_dinov3.lvd1689m, ungated and redistributed by the
  timm maintainers under the DINOv3 License with the licence file (see notes.md).
"""
import sys
from huggingface_hub import snapshot_download

GROUPS = {
    "trellis2": [
        ("microsoft/TRELLIS.2-4B", "af44b45f2e35a493886929c6d786e563ec68364d", None),
        # sparse-structure decoder named by TRELLIS.2's pipeline.json
        ("microsoft/TRELLIS-image-large", "25e0d31ffbebe4b5a97464dd851910efc3002d96",
         ["ckpts/ss_dec_conv3d_16l8_fp16.*", "README.md"]),
        # background remover: BiRefNet general model, MIT
        ("ZhengPeng7/BiRefNet", "e2bf8e4460fc8fa32bba5ea4d94b3233d367b0e4", None),
        # image encoder: DINOv3 ViT-L/16 LVD-1689M, DINOv3 License
        ("timm/vit_large_patch16_dinov3.lvd1689m", "30c1109559f65dea34316b0d4842d35c5771fe11",
         ["model.safetensors", "config.json", "LICENSE.md", "README.md"]),
    ],
    "concept-klein": [
        ("black-forest-labs/FLUX.2-klein-4B", "e7b7dc27f91deacad38e78976d1f2b499d76a294",
         ["model_index.json", "LICENSE.md", "README.md", "scheduler/*", "text_encoder/*", "tokenizer/*",
          "transformer/*", "vae/*"]),
    ],
    "concept-zimage": [
        ("Tongyi-MAI/Z-Image-Turbo", "f332072aa78be7aecdf3ee76d5c247082da564a6",
         ["model_index.json", "README.md", "LICENSE*", "scheduler/*", "text_encoder/*", "tokenizer/*",
          "transformer/*", "vae/*"]),
    ],
}


def main(argv):
    groups = argv or list(GROUPS)
    for g in groups:
        for repo, rev, patterns in GROUPS[g]:
            path = snapshot_download(repo, revision=rev, allow_patterns=patterns)
            print(f"{g}: {repo}@{rev[:10]} -> {path}", flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
