"""Convert timm's copy of DINOv3 ViT-L/16 (LVD-1689M) to the transformers DINOv3ViTModel layout.

TRELLIS.2 loads `facebook/dinov3-vitl16-pretrain-lvd1689m` with transformers. That repository is
gated. timm/vit_large_patch16_dinov3.lvd1689m holds the same weights, ungated, redistributed under
the DINOv3 License with the licence file; its card notes that the original QKV biases are all zero
and were dropped. This script renames the tensors (zero q/v biases and mask token restored), saves
a transformers model directory with the licence beside it, and checks that both implementations
give the same features as TRELLIS.2's DinoV3FeatureExtractor computes them, at 512 and 1024 pixels.

Runs in the trellis2 env:  $AT_TOOLS/envs/trellis2/bin/python tools/asset-test/convert_dinov3.py
"""
import json
import os
import pathlib
import shutil

import torch
import torch.nn.functional as F
import timm
from huggingface_hub import snapshot_download
from safetensors.torch import load_file
from transformers import DINOv3ViTConfig, DINOv3ViTModel

REPO, REV = "timm/vit_large_patch16_dinov3.lvd1689m", "30c1109559f65dea34316b0d4842d35c5771fe11"
OUT = pathlib.Path(os.environ["AT_TOOLS"]) / "models/dinov3-vitl16-lvd1689m-hf"
LAYERS, DIM = 24, 1024


def main():
    src = pathlib.Path(snapshot_download(REPO, revision=REV,
                                         allow_patterns=["model.safetensors", "config.json", "LICENSE.md", "README.md"]))
    t = load_file(str(src / "model.safetensors"))
    hf = {
        "embeddings.cls_token": t["cls_token"],
        "embeddings.mask_token": torch.zeros(1, 1, DIM),
        "embeddings.register_tokens": t["reg_token"],
        "embeddings.patch_embeddings.weight": t["patch_embed.proj.weight"],
        "embeddings.patch_embeddings.bias": t["patch_embed.proj.bias"],
        "norm.weight": t["norm.weight"], "norm.bias": t["norm.bias"],
    }
    for i in range(LAYERS):
        b, h = f"blocks.{i}.", f"layer.{i}."
        q, k, v = t[b + "attn.qkv.weight"].chunk(3, dim=0)
        hf.update({
            h + "norm1.weight": t[b + "norm1.weight"], h + "norm1.bias": t[b + "norm1.bias"],
            h + "attention.q_proj.weight": q, h + "attention.q_proj.bias": torch.zeros(DIM),
            h + "attention.k_proj.weight": k,
            h + "attention.v_proj.weight": v, h + "attention.v_proj.bias": torch.zeros(DIM),
            h + "attention.o_proj.weight": t[b + "attn.proj.weight"], h + "attention.o_proj.bias": t[b + "attn.proj.bias"],
            h + "layer_scale1.lambda1": t[b + "gamma_1"], h + "layer_scale2.lambda1": t[b + "gamma_2"],
            h + "norm2.weight": t[b + "norm2.weight"], h + "norm2.bias": t[b + "norm2.bias"],
            h + "mlp.up_proj.weight": t[b + "mlp.fc1.weight"], h + "mlp.up_proj.bias": t[b + "mlp.fc1.bias"],
            h + "mlp.down_proj.weight": t[b + "mlp.fc2.weight"], h + "mlp.down_proj.bias": t[b + "mlp.fc2.bias"],
        })
    cfg = DINOv3ViTConfig(hidden_size=DIM, num_hidden_layers=LAYERS, num_attention_heads=16, intermediate_size=4096,
                          num_register_tokens=4, patch_size=16, image_size=224, layer_norm_eps=1e-5, rope_theta=100.0,
                          query_bias=True, key_bias=False, value_bias=True, proj_bias=True, mlp_bias=True)
    model = DINOv3ViTModel(cfg)
    missing, unexpected = model.load_state_dict(hf, strict=True), None
    model.eval()

    tm = timm.create_model("vit_large_patch16_dinov3", pretrained=False, dynamic_img_size=True)
    tm.load_state_dict(t, strict=True)
    tm.eval()

    report = {"source": f"{REPO}@{REV}", "checks": []}
    with torch.no_grad():
        for res in (512, 1024):
            g = torch.Generator().manual_seed(res)
            x = torch.randn(1, 3, res, res, generator=g)
            # transformers path, exactly as TRELLIS.2's DinoV3FeatureExtractor.extract_features
            hs = model.embeddings(x, bool_masked_pos=None)
            pe = model.rope_embeddings(x)
            for layer in model.layer:
                hs = layer(hs, position_embeddings=pe)
            a = F.layer_norm(hs, hs.shape[-1:])
            # timm path: all blocks, no final norm
            captured = {}
            tm.blocks[-1].register_forward_hook(lambda m, i, o: captured.__setitem__("x", o))
            tm.forward_features(x)
            b = F.layer_norm(captured["x"], captured["x"].shape[-1:])
            diff = (a - b).abs().max().item()
            report["checks"].append({"resolution": res, "tokens": list(a.shape), "max_abs_diff": diff})
            print(f"{res}: tokens {tuple(a.shape)}, max |transformers - timm| = {diff:.2e}", flush=True)
            if diff > 1e-3:
                raise SystemExit("conversion check failed")
    OUT.mkdir(parents=True, exist_ok=True)
    model.save_pretrained(str(OUT))
    shutil.copy(src / "LICENSE.md", OUT / "LICENSE.md")
    (OUT / "conversion.json").write_text(json.dumps(report, indent=2))
    print(f"saved {OUT}")


if __name__ == "__main__":
    main()
