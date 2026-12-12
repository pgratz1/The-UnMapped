#!/usr/bin/env python3
"""Runs an older reference at generator 0.44.0 (P6-02, docs/specs/p6-02-roads-passes-sea.md r2).

    python3 -B worldgen/tests/reference/p6_02_serve.py MODULE [ARGS...]
    python3 -B worldgen/tests/reference/p6_02_serve.py self-test

As fa_05_serve.py two versions on (P6-01's 0.43.0 changed no catalogue row). A 0.44.0 catalogue is the 0.42.0 one with
11.1's rows: kinds 142 to 148 appended, and the values `landing` then `gate` appended to kinds 22, 71 and 85.

Round two: the served chain also runs the roads subsystem (p6_02_roads_model.py: roads, passes, harbours, voyages,
landfalls, sea routes, the gate and the enrichment), reading a 0.44.0 data root through stripped_root with the roads'
own data taken from the root (ROOT_DATA), and writes the zero `landing` and `gate` values sparsely (L-R8). Nothing is
copied from C++ output.
"""
import copy
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fa_05_serve as s5  # noqa: E402
import p3_engine_reference as pe  # noqa: E402
import p6_02_roads_reference as rr  # noqa: E402

ON = False
CAUSED = 1   # adapter guess: every kind of 11.1 may hold causes


def compiled_044(base):
    """11.1: kinds 142 to 148 and the appended values (idempotent)."""
    out = []
    add = {}
    for kid, _key, _seq, vk, _lo, _hi in rr.APPENDED:
        add.setdefault(kid, []).append(vk)
    for k in base:
        extra = [v for v in add.get(k["id"], ()) if v not in k["values"]]
        if extra:
            k = copy.deepcopy(k)
            k["values"] = list(k["values"]) + extra
        out.append(k)
    have = {k["id"] for k in out}
    for kid, key, ru, su, roles, vals in rr.KINDS:
        if kid in have:
            continue
        out.append(pe.kind_def(kid, key, CAUSED, ru, su, roles, [v[0] for v in vals]))
    return tuple(out)


def _on():
    global ON
    s5._on()
    import fa_04_serve as s4
    if not getattr(s4, "_p602_core", None):
        orig = s4._use_039_core   # fa_05_serve's core (0.42.0 rows) once s5._on has run

        def core():
            orig()
            if ON:   # the 0.44.0 rows on every rebuilt chain (a served chain rebuilds the catalogue)
                pe.COMPILED = pe.COMPILED_044 = compiled_044(pe.COMPILED)
        s4._p602_core = orig
        s4._use_039_core = core
    ON = True
    if getattr(pe, "COMPILED", None) is not None:
        pe.COMPILED = pe.COMPILED_044 = compiled_044(pe.COMPILED)


_STRIPPED = {}
ROAD_RACE_FIELDS = ("road_permille", "sea_permille", "gate_defense_permille")


def is_044_root(root):
    return os.path.exists(os.path.join(root, "history", "roads.toml"))


def stripped_root(root):
    """A 0.44.0 data root without the 0.44.0 items the 0.42.0 data reader refuses (history/roads.toml and the three
    race fields of 10.2), in the system temp directory, cached per root; an older root is returned as it is. The roads'
    own data (the tuning and the race fields) are read from the original root (p6_02_roads_model.road_data)."""
    import atexit
    import re
    import shutil
    import tempfile
    if not is_044_root(root):
        return root
    key = os.path.abspath(root)
    if key not in _STRIPPED:
        tmp = tempfile.mkdtemp(prefix="p602-root-")
        atexit.register(shutil.rmtree, tmp, True)
        shutil.copytree(root, tmp, dirs_exist_ok=True)
        os.remove(os.path.join(tmp, "history", "roads.toml"))
        pat = re.compile(r"^\s*(%s)\s*=" % "|".join(ROAD_RACE_FIELDS))
        rd = os.path.join(tmp, "races")
        for fn in sorted(os.listdir(rd)):
            fp = os.path.join(rd, fn)
            with open(fp, encoding="utf-8") as f:
                lines = f.read().split("\n")
            with open(fp, "w", encoding="utf-8", newline="\n") as f:
                f.write("\n".join(x for x in lines if not pat.search(x)))
        _STRIPPED[key] = tmp
    return _STRIPPED[key]


_LOAD_PATCHED = []


def _patch_loader():
    """The data reader of the served chain reads a 0.44.0 root without its 0.44.0 items (stripped_root); the roads'
    data of that root (history.roads and the race fields) go to the model as its fallback (ROOT_DATA)."""
    if _LOAD_PATCHED:
        return
    import p3_data_reference as pdr
    import p6_02_roads_model as rm
    orig = pdr.load_root

    def load_root(root, kinds=None, from_spec=False):
        if root and is_044_root(root):
            rm.ROOT_DATA = rr.data_tuning(root)
            root = stripped_root(root)
        return orig(root, kinds, from_spec)
    pdr.load_root = load_root
    _LOAD_PATCHED.append(orig)


def _serve_roads():
    import p6_02_roads_model as rm
    _patch_loader()
    rm.install()
    rm.ON = True


def use_044():
    s5.use_042()
    _on()
    _serve_roads()


def roads_tuning(tname, root):
    """history.roads of a run: the root's roads.toml (`shipped`) or a fixture's edits over it (reading T-2)."""
    t, races = rr.data_tuning(root)
    if t is None:
        return None, races
    t = dict(t)
    if tname != "shipped":
        t.update(rr.FIXTURES[tname])
    return t, races


def run_world(path, tname="shipped", root=None):
    """The 0.44.0 history (the 0.42.0 chain of fa_04_orders_reference.run_named with the 0.44.0 catalogue and the roads
    subsystem of p6_02_roads_model) on the geography of `path`, with the roads tuning `tname`."""
    import fa_04_orders_reference as f4
    import p6_02_roads_model as rm
    root = root or os.path.join(s5.REPO, "game", "data")
    use_044()
    rm.DATA = roads_tuning(tname, root)
    try:
        res = f4.run_named(path, "shipped", stripped_root(root))
    finally:
        rm.DATA = None
    return res


def replay_differences(path, tname="shipped", root=None, file_rows=None):
    import fa_04_orders_reference as f4
    res = file_rows or f4.rows_of_db(path)
    rep = run_world(path, tname, root)
    out = []
    for tb in f4.REPLAY_TABLES:
        a = [tuple(None if x == -1 else x for x in r) for r in res.get(tb, [])]
        b = [tuple(None if x == -1 else x for x in r) for r in rep.get(tb, [])]
        if a != b:
            i = next((j for j in range(min(len(a), len(b))) if a[j] != b[j]), min(len(a), len(b)))
            out.append("replay: table %s differs at row %d of %d/%d: file %s, replay %s" % (
                tb, i, len(a), len(b), a[i] if i < len(a) else None, b[i] if i < len(b) else None))
    return out, rep


def main(argv):
    """`p6_02_serve.py MODULE ARGS`: the older reference MODULE served the 0.42.0 chain with the 0.44.0 catalogue."""
    _on()
    _serve_roads()
    return s5.main(argv)


def self_test():
    use_044()
    bad = 0

    def eq(what, got, want):
        nonlocal bad
        if got != want:
            print("FAIL: %s: %r != %r" % (what, got, want))
            bad += 1
    cat = {k["id"]: k for k in pe.COMPILED}
    eq("kind count", len(cat), rr.CONSTANTS["kind_count"] if hasattr(rr, "CONSTANTS") else 148)
    for kid, key, ru, su, roles, vals in rr.KINDS:
        eq("kind %d key" % kid, cat[kid]["key"], key)
        eq("kind %d values" % kid, cat[kid]["values"], [v[0] for v in vals])
        eq("kind %d roles" % kid, [r["role"] for r in cat[kid]["roles"]], [r[0] for r in roles])
    for kid, key, seq, vk, _lo, _hi in rr.APPENDED:
        eq("appended %d %s" % (kid, vk), cat[kid]["values"].index(vk) + 1, seq)   # seq is 1-based
        eq("appended %d key" % kid, cat[kid]["key"], key)
    again = compiled_044(pe.COMPILED)
    eq("idempotent", again, pe.COMPILED)
    print("p6_02_serve self-test: %d failures" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    import p6_02_serve as _m
    if sys.argv[1:2] == ["self-test"]:
        sys.exit(_m.self_test())
    sys.exit(_m.main(sys.argv[1:]) or 0)
