"""Build a model root that overrides some prepared models, for a local run with --model-root
(spec V3D-16 part 8). Run by hand with -I, never by the build:

  python3 -I lod_override.py <art vegetation dir> <manifest.toml> <prep out dir> <override dir> [<shades.tsv>]

<prep out dir> holds <asset>/<asset>.glb and prep.json as prep_pack.py writes them (with --glb-only:
the other files of an asset stay the art folder's; without it the two impostor maps are taken too,
where they differ from the art folder's: V3D-16 part 9). Writes <override dir>: one link per entry of the
art folder, and for each asset of <prep out dir> a folder with the new glb and links to the asset's
other files; a copy of the manifest with that glb's bytes and sha256 and the asset's `tris` row
rewritten; the licence texts beside the manifest, copied; and changed.tsv (asset, file, old bytes,
old sha256, new bytes, new sha256, old tris, new tris). An asset none of whose files differs
from the art folder's is left as a link. With <shades.tsv> (shades.py: asset, lod1_shade, card_shade, per mille) the
manifest's copy also takes each listed asset's two shades (V3D-16 part 9), whether or not its files
changed. Nothing is written outside <override dir>.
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


def replaces(name, f):
    """The files a prep run may replace: the glb and (V3D-16 part 9: a run without --glb-only that
    bakes the impostor again) the two impostor maps. The other maps of a prep run are the art
    folder's own and are never taken from the prep folder."""
    return f == name + ".glb" or f.startswith(name + "_impostor_")


for name in sorted(os.listdir(PREP)):
    if not os.path.isfile(os.path.join(PREP, name, name + ".glb")) or not os.path.isfile(os.path.join(ART, name, name + ".glb")):
        continue
    fs = [f for f in sorted(os.listdir(os.path.join(PREP, name)))
          if replaces(name, f) and os.path.isfile(os.path.join(ART, name, f)) and sha(os.path.join(PREP, name, f)) != sha(os.path.join(ART, name, f))]
    if fs:
        new_assets[name] = fs
for name in sorted(os.listdir(ART)):
    src = os.path.join(ART, name)
    if name not in new_assets:
        os.symlink(src, os.path.join(OUT, name))
        continue
    os.mkdir(os.path.join(OUT, name))
    for f in sorted(os.listdir(src)):
        if f in new_assets[name]:
            shutil.copyfile(os.path.join(PREP, name, f), os.path.join(OUT, name, f))
        else:
            os.symlink(os.path.join(src, f), os.path.join(OUT, name, f))
    tris = json.load(open(os.path.join(PREP, name, "prep.json")))["tris"]
    a = text.index('\nname = "%s"\n' % name)
    b = text.find("\n[[asset]]\n", a)
    b = len(text) if b < 0 else b
    block = text[a:b]
    m = re.search(r"\ntris = \[([0-9, ]+)\]\n", block)
    old_tris = m.group(1)
    block = block.replace(m.group(0), "\ntris = [%s]\n" % ", ".join(str(t) for t in tris))
    for f in new_assets[name]:
        old, new = os.path.join(src, f), os.path.join(PREP, name, f)
        fm = re.search(r'\nfile = "%s"\nbytes = (\d+)\nsha256 = "([0-9a-f]{64})"\n' % re.escape(f), block)
        assert fm and int(fm.group(1)) == os.path.getsize(old) and fm.group(2) == sha(old), name + ": the manifest does not describe the art folder's " + f
        block = block.replace(fm.group(0), '\nfile = "%s"\nbytes = %d\nsha256 = "%s"\n' % (f, os.path.getsize(new), sha(new)))
        changed.append((name, name + "/" + f, fm.group(1), fm.group(2), str(os.path.getsize(new)), sha(new),
                        "[" + old_tris + "]", str(tris)))
    text = text[:a] + block + text[b:]
if len(sys.argv) > 5:
    for line in open(sys.argv[5]).read().splitlines()[1:]:
        name, lod1, card = line.split("\t")[:3]
        a = text.index('\nname = "%s"\n' % name)
        b = text.find("\n[[asset]]\n", a)
        b = len(text) if b < 0 else b
        block = re.sub(r"\n(lod1_shade|card_shade) = \d+(?=\n)", "", text[a:b])
        m = re.search(r"\ntris = \[[0-9, ]+\]\n", block)
        add = "".join("%s = %d\n" % (k, int(v)) for k, v in (("lod1_shade", lod1), ("card_shade", card)) if int(v) != 1000)
        text = text[:a] + block[:m.end()] + add + block[m.end():] + text[b:]
open(os.path.join(OUT, "manifest.toml"), "w").write(text)
for f in sorted(os.listdir(os.path.dirname(MANIFEST))):
    if f.startswith("LICENSE"):
        shutil.copyfile(os.path.join(os.path.dirname(MANIFEST), f), os.path.join(OUT, f))
with open(os.path.join(OUT, "changed.tsv"), "w") as fh:
    fh.write("asset\tfile\told_bytes\told_sha256\tnew_bytes\tnew_sha256\told_tris\tnew_tris\n")
    for row in changed:
        fh.write("\t".join(row) + "\n")
print("override:", len(changed), "assets changed,", OUT)
