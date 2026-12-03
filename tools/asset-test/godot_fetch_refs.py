#!/usr/bin/env python3
"""Download the Poly Haven (CC0) reference props shown beside the cleaned props.

  python3 -I godot_fetch_refs.py [dest_dir]      (default $AT_TOOLS/polyhaven)

Each asset goes into its own directory <dest>/<id>/ as glTF with 1K textures; every file is
checked against the md5 the Poly Haven API gives. The licence sentence is read from
https://polyhaven.com/license and recorded with each asset's URL in <dest>/LICENCE-RECORD.json.
The requests carry a generic client name and nothing else. Downloads are data only: nothing in
them is executed.
"""
import hashlib, json, os, re, sys, urllib.request

REFS = {
    # id: (what it stands beside, largest dimension in metres used for scale check)
    "wine_barrel_01": "barrel, large containers",
    "wooden_crate_01": "crates, chests and other furniture",
    "jug_01": "jugs, tankards and other held vessels",
    "wooden_bowl_02": "bowls, plates and small tabletop objects",
}
UA = {"User-Agent": "asset-test-client/1.0"}
dest = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
    os.environ.get("AT_TOOLS", os.path.expanduser("~/.cache/the-unmapped/tools/asset-test")), "polyhaven")
os.makedirs(dest, exist_ok=True)


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120) as r:
        return r.read()


page = re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", get("https://polyhaven.com/license").decode("utf-8", "replace")))
m = re.search(r"Our assets are all licensed as CC0[^.]*\.", page)
if not m:
    sys.exit("licence sentence not found on polyhaven.com/license: refusing to download")
sentence = re.sub(r"\s+,", ",", m.group(0))
record = {"licence_url": "https://polyhaven.com/license", "licence_sentence": sentence, "assets": {}}

for aid, why in REFS.items():
    files = json.loads(get(f"https://api.polyhaven.com/files/{aid}"))["gltf"]["1k"]["gltf"]
    adir = os.path.join(dest, aid)
    entries = [(f"{aid}.gltf", files["url"], files.get("md5"))]
    entries += [(p, f["url"], f.get("md5")) for p, f in files.get("include", {}).items()]
    for rel, url, md5 in entries:
        if ".." in rel or rel.startswith("/"):
            sys.exit(f"unsafe path in API answer: {rel}")
        out = os.path.join(adir, rel)
        if os.path.exists(out) and md5 and hashlib.md5(open(out, "rb").read()).hexdigest() == md5:
            continue
        data = get(url)
        if md5 and hashlib.md5(data).hexdigest() != md5:
            sys.exit(f"md5 mismatch for {url}")
        os.makedirs(os.path.dirname(out), exist_ok=True)
        open(out, "wb").write(data)
    record["assets"][aid] = {"page": f"https://polyhaven.com/a/{aid}", "gltf_url": files["url"], "used_for": why}
    print("REF", aid)

json.dump(record, open(os.path.join(dest, "LICENCE-RECORD.json"), "w"), indent=1)
print("LICENCE:", sentence)
