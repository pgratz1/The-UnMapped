#!/usr/bin/env python3
"""Runs an older reference at generator 0.39.0 (FA-04, docs/specs/fa-04-knightly-orders.md r1), and the 0.39.0 pieces
it adds to the chain.

    python3 -B worldgen/tests/reference/fa_04_serve.py MODULE [ARGS...]
    python3 -B worldgen/tests/reference/fa_04_serve.py self-test

As fa_03_serve.py one version on. A 0.39.0 world is the 0.38.0 world with FA-04's items:

- the catalogue with kinds 136 to 141 (12.1; salience and template of 12.2, preset on the rows, a root that has
  report rows for them overrides as for every kind);
- the orders subsystem: every history run of the chain gets the order data of its root (attach_orders;
  fa_04_orders_reference.ORDER_OVERRIDE for a fixture tuning), so p3_conflict_reference.World installs
  fa_04_orders_reference.Orders after the guilds; the faction rows hold the orders (kind 3, subkind the charge); a
  ruler recorded by the founding deed carries the deed `order` (P5-06's deed table, 3.4);
- the history inputs carry the passes' col cells (`pass` table: id -> (col_x, col_y)) for 5.1's pass seat.

Not served here (reading R-T20 of docs/reviews/fa-04-tests-notes.md): the 0.39.0 content hash of a root (meta), which
the replay tables do not hold. Nothing is copied from C++ output.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fa_02_serve as s2  # noqa: E402
import fa_03_guilds_reference as f3  # noqa: E402
import fa_03_serve as s3  # noqa: E402
import fa_04_orders_reference as f4  # noqa: E402
import p3_conflict_reference as pcr  # noqa: E402
import p3_engine_reference as pe  # noqa: E402
import p3_peoples_reference as pp  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ON = False
SERVING = False   # main(): an older reference served the 0.39.0 chain (fa_03_guilds_reference.run_named reads it)
_ORIG = {}
_OD = {}


def _root_of(dat):
    return s3._root_of(dat)


def attach_orders(dat):
    """The order data of the run's root (fa_04_orders_reference.order_data_of_root, ORDER_OVERRIDE for a fixture) on
    dat, so p3_conflict_reference.World installs the orders."""
    root = _root_of(dat)
    key = (os.path.abspath(root), repr(f4.ORDER_OVERRIDE))
    if key not in _OD:
        _OD[key] = f4.order_data_of_root(root, f4.ORDER_OVERRIDE)
    dat.orders = _OD[key]
    return dat


def compiled_039(base):
    """The 0.38.0 catalogue with kinds 136 to 141 (12.1)."""
    out = [k for k in base if k["id"] < 136]
    for kid, key, ru, su, roles, values in f4.KINDS:
        k = pe.kind_def(kid, key, 1, ru, su, tuple((r, t, lo, hi) for r, t, lo, hi in roles), tuple(v[0] for v in values))
        k["salience"] = f4.SALIENCE[kid]
        out.append(k)
    assert [k["id"] for k in out] == list(range(1, f4.KIND_COUNT + 1)), [k["id"] for k in out][-8:]
    return tuple(out)


def _event_catalogue(report):
    cat = _ORIG["event_catalogue"](report)
    if ON:
        have = {k for k, _s, _t in report}
        for k in cat:
            if k["id"] in f4.KEY and k["key"] not in have:
                k["salience"], k["templ"] = f4.SALIENCE[k["id"]], f4.TEMPLATES[k["id"]]
    return cat


def with_report_039(dat):
    have = {x[0] for x in dat.report}
    if any(key not in have for key in f4.K):
        dat.report = list(dat.report) + [(f4.KEY[kid], f4.SALIENCE[kid], f4.TEMPLATES[kid]) for kid in sorted(f4.KEY)
                                         if f4.KEY[kid] not in have]
    return dat


def _wrap(orig):
    def history_stage(*a, **k):
        if ON and a:
            with_report_039(a[0])
            attach_orders(a[0])
        elif a and getattr(a[0], "orders", None) is not None:
            a[0].orders = None
        res = orig(*a, **k)
        if ON:
            w = res.get("_world")
            if w is not None and getattr(w, "pantheon", None) is not None:
                res["faction"] = f4.faction_rows(w.pantheon)
        return res
    return history_stage


def _inputs_for(*a, **k):
    inp, chron = _ORIG["inputs_for"](*a, **k)
    conn = a[1] if len(a) > 1 else k.get("conn")
    try:
        inp.passes = {r[0]: (r[1], r[2]) for r in conn.execute("SELECT id, col_x, col_y FROM pass ORDER BY id")}
    except Exception:  # noqa: BLE001 (a hand-made world without the table)
        inp.passes = {}
    return inp, chron


def _deed_values(self, f):
    v = _ORIG["deed_values"](self, f)
    if ON and f["role"] == 1:
        v["order"] = 1 if f.get("order") else 0   # 3.4: the deed `order` of a ruler recorded by found_order
    return v


def _patch_once():
    if _ORIG:
        return
    import p5_06_figures_reference as p506
    _ORIG["event_catalogue"] = pp.event_catalogue
    pp.event_catalogue = _event_catalogue
    for name, mod in (("pcr", pcr), ("pp", pp), ("pe", pe)):
        _ORIG[name] = mod.history_stage
        mod.history_stage = _wrap(mod.history_stage)
    _ORIG["inputs_for"] = pcr.inputs_for
    pcr.inputs_for = _inputs_for
    _ORIG["deed_values"] = p506.Figures.deed_values
    p506.Figures.deed_values = _deed_values


def _use_039_core():
    """0.39.0 on whatever 0.38.0 chain is served."""
    global ON
    _patch_once()
    base = getattr(pe, "COMPILED_038_BASE", None) or pe.COMPILED
    pe.COMPILED_038_BASE = base
    pe.COMPILED_039 = compiled_039(base)
    pe.COMPILED = pe.COMPILED_039
    ON = True


def use_039():
    """FA-04: fa_03_serve.use_038 (the 0.38.0 chain's catalogue and guild rules), then 136 to 141 and the orders."""
    s3.use_038()
    pe.COMPILED_038_BASE = pe.COMPILED
    _use_039_core()


def unuse_039():
    global ON
    if ON and getattr(pe, "COMPILED_038_BASE", None) is not None:
        pe.COMPILED = pe.COMPILED_038_BASE
    ON = False


def use_orders_chain():
    """The whole 0.39.0 chain for fa_04_orders_reference.run_named: fa_03_guilds_reference.use_038, the 0.37.0 chain
    of fa_03_serve.use_guilds_chain (fa_02_faiths_reference.use_036, use_037), then 0.39.0."""
    f3.use_038()
    s3.use_guilds_chain()
    pe.COMPILED_038_BASE = pe.COMPILED
    _use_039_core()


def main(argv):
    """`fa_04_serve.py MODULE ARGS`: the older reference MODULE served the 0.39.0 chain."""
    global SERVING
    SERVING = True
    f3.use_038()
    orig_serve = s3._serve_036

    def serve():
        orig_serve()
        s3.use_037()
        pe.COMPILED_038_BASE = pe.COMPILED
        _use_039_core()
    s2._serve_036 = serve
    import fa_02_faiths_reference as f2
    f2_use = f2.use_036

    def use_036():
        f2_use()
        s3.use_037()
        pe.COMPILED_038_BASE = pe.COMPILED
        _use_039_core()
    f2.use_036 = use_036
    return s2.main(argv)


def self_test():
    """12.1's catalogue rows on the 0.38.0 chain; 12.2's rows of a root-039 copy equal the reference's."""
    import tempfile
    use_orders_chain()
    bad = 0
    ids = [k["id"] for k in pe.COMPILED]
    if ids != list(range(1, 142)):
        print("FAIL: catalogue ids end %s" % ids[-6:])
        bad += 1
    for kid, key, ru, su, roles, values in f4.KINDS:
        k = next(x for x in pe.COMPILED if x["id"] == kid)
        if k["key"] != key or k["values"] != [v[0] for v in values] and tuple(k["values"]) != tuple(v[0] for v in values):
            print("FAIL: kind %d %s" % (kid, k["key"]))
            bad += 1
    import tomllib
    d = tempfile.mkdtemp(prefix="fa04-serve-")
    root = f4.write_root_039(os.path.join(REPO, "game", "data"), os.path.join(d, "root"))
    with open(os.path.join(root, "history", "report.toml"), "rb") as f:
        ev = tomllib.load(f)["history"]["report"]["events"]
    rows = {x["kind"]: (x["salience"], x["template"]) for x in ev}
    for kid, key in f4.KEY.items():
        if rows.get(key) != (f4.SALIENCE[kid], f4.TEMPLATES[kid]):
            print("FAIL: root-039 report row of %s" % key)
            bad += 1
    od = f4.order_data_of_root(root)
    if f4.tuning_messages(od["t"]) or f4.culture_messages(od["cforms"]) or sorted(od["cforms"]) != sorted(f4.CULTURE_FORMS):
        print("FAIL: root-039 order data %s" % (f4.tuning_messages(od["t"]) + f4.culture_messages(od["cforms"])))
        bad += 1
    import shutil
    shutil.rmtree(d, True)
    print("fa_04_serve self-test: %d failures" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    # one module state (ON, SERVING, the patches): the served references import `fa_04_serve` by name
    import fa_04_serve as _m
    if sys.argv[1:2] == ["self-test"]:
        sys.exit(_m.self_test())
    sys.exit(_m.main(sys.argv[1:]) or 0)
