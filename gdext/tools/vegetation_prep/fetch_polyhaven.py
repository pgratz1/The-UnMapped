"""Download Poly Haven assets for the vegetation prep (spec V3D-08 7.2, 7.3). Run by hand with -I.

  python3 -I fetch_polyhaven.py <dest root> <asset id> <res> [maps...]

Models: the glTF at <res> with every file it includes. Textures: the named maps (Diffuse,
nor_gl, Rough, ...) as JPG (PNG when no JPG is offered). Each asset goes into its own new
directory <dest root>/<asset id>/ (refused if it exists and is not empty), and
<dest root>/<asset id>.sources.json records url, bytes and sha256 of each downloaded file,
for the manifest's [[asset.source_file]] rows. Requests carry a generic client name only.
"""
import hashlib, json, os, sys, urllib.request

UA = {"User-Agent": "asset-fetch/1.0"}


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120) as r:
        return r.read()


def main():
    root, asset, res = sys.argv[1], sys.argv[2], sys.argv[3]
    maps = sys.argv[4:]
    dest = os.path.join(root, asset)
    if os.path.isdir(dest) and os.listdir(dest):
        sys.exit("%s exists and is not empty" % dest)
    os.makedirs(dest, exist_ok=True)
    info = json.loads(get("https://api.polyhaven.com/info/" + asset))
    files = json.loads(get("https://api.polyhaven.com/files/" + asset))
    todo = []
    if not maps:
        g = files["gltf"][res]["gltf"]
        todo.append((g["url"], os.path.basename(g["url"])))
        for rel, f in g.get("include", {}).items():
            todo.append((f["url"], rel))
    else:
        for m in maps:
            e = files[m][res]
            f = e.get("jpg") or e.get("png") or e.get("exr")
            todo.append((f["url"], os.path.basename(f["url"])))
    rec = []
    for url, rel in todo:
        rel = os.path.normpath(rel)
        if rel.startswith("..") or os.path.isabs(rel):
            sys.exit("refused path " + rel)
        data = get(url)
        p = os.path.join(dest, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as fh:
            fh.write(data)
        rec.append({"url": url, "file": rel, "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()})
        print(rel, len(data))
    page = get("https://polyhaven.com/a/" + asset).decode("utf-8", "replace")
    licence = "CC0-1.0" if "CC0" in page else "UNCONFIRMED"
    out = {"asset": asset, "page": "https://polyhaven.com/a/" + asset, "res": res,
           "license": licence, "name": info.get("name", ""), "authors": info.get("authors", {}), "files": rec}
    json.dump(out, open(os.path.join(root, asset + ".sources.json"), "w"), indent=1)


main()
