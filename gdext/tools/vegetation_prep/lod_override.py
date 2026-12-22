"""Build a model root that overrides some prepared models, for a local run with --model-root
(spec V3D-16 part 8). Run by hand with -I, never by the build:

  python3 -I lod_override.py <art vegetation dir> <manifest.toml> <prep out dir> <override dir>

<prep out dir> holds <asset>/<asset>.glb and prep.json as prep_pack.py writes them (with --glb-only:
the other files of an asset stay the art folder's). Writes <override dir>: one link per entry of the
art folder, and for each asset of <prep out dir> a folder with the new glb and links to the asset's
other files; a copy of the manifest with that glb's bytes and sha256 and the asset's `tris` row
rewritten; the licence texts beside the manifest, copied; and changed.tsv (asset, file, old bytes,
old sha256, new bytes, new sha256, old tris, new tris). An asset whose new glb equals the old one
byte for byte is left as a link. Nothing is written outside <override dir>.
"""
import hashlib, json, os, re, shutil, sys

sys.dont_write_bytecode = True
ART, MANIFEST, PREP, OUT = (os.path.abspath(a) for a in sys.argv[1:5])
assert not os.path.exists(OUT), OUT + " exists"
os.makedirs(OUT)


def sha(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


text = open(MANIFEST).read()
changed = []
new_assets = {}
for name in sorted(os.listdir(PREP)):
    glb = os.path.join(PREP, name, name + ".glb")
    if os.path.isfile(glb) and os.path.isfile(os.path.join(ART, name, name + ".glb")) and sha(glb) != sha(os.path.join(ART, name, name + ".glb")):
        new_assets[name] = glb
for name in sorted(os.listdir(ART)):
    src = os.path.join(ART, name)
    if name not in new_assets:
        os.symlink(src, os.path.join(OUT, name))
        continue
    os.mkdir(os.path.join(OUT, name))
    for f in sorted(os.listdir(src)):
        if f == name + ".glb":
            shutil.copyfile(new_assets[name], os.path.join(OUT, name, f))
        else:
            os.symlink(os.path.join(src, f), os.path.join(OUT, name, f))
    old, new = os.path.join(src, name + ".glb"), new_assets[name]
    tris = json.load(open(os.path.join(PREP, name, "prep.json")))["tris"]
    a = text.index('\nname = "%s"\n' % name)
    b = text.find("\n[[asset]]\n", a)
    b = len(text) if b < 0 else b
    block = text[a:b]
    m = re.search(r"\ntris = \[([0-9, ]+)\]\n", block)
    old_tris = m.group(1)
    block = block.replace(m.group(0), "\ntris = [%s]\n" % ", ".join(str(t) for t in tris))
    fm = re.search(r'\nfile = "%s"\nbytes = (\d+)\nsha256 = "([0-9a-f]{64})"\n' % re.escape(name + ".glb"), block)
    assert int(fm.group(1)) == os.path.getsize(old) and fm.group(2) == sha(old), name + ": the manifest does not describe the art folder's glb"
    block = block.replace(fm.group(0), '\nfile = "%s"\nbytes = %d\nsha256 = "%s"\n' % (name + ".glb", os.path.getsize(new), sha(new)))
    text = text[:a] + block + text[b:]
    changed.append((name, name + "/" + name + ".glb", fm.group(1), fm.group(2), str(os.path.getsize(new)), sha(new),
                    "[" + old_tris + "]", str(tris)))
open(os.path.join(OUT, "manifest.toml"), "w").write(text)
for f in sorted(os.listdir(os.path.dirname(MANIFEST))):
    if f.startswith("LICENSE"):
        shutil.copyfile(os.path.join(os.path.dirname(MANIFEST), f), os.path.join(OUT, f))
with open(os.path.join(OUT, "changed.tsv"), "w") as fh:
    fh.write("asset\tfile\told_bytes\told_sha256\tnew_bytes\tnew_sha256\told_tris\tnew_tris\n")
    for row in changed:
        fh.write("\t".join(row) + "\n")
print("override:", len(changed), "assets changed,", OUT)
