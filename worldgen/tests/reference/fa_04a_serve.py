#!/usr/bin/env python3
"""Runs an older reference at generator 0.41.0 (FA-04a, docs/specs/fa-04a-orders-in-battle.md r1), and the 0.41.0
pieces it adds to the chain.

    python3 -B worldgen/tests/reference/fa_04a_serve.py MODULE [ARGS...]
    python3 -B worldgen/tests/reference/fa_04a_serve.py self-test

As fa_04_serve.py one version on. A 0.41.0 world is the 0.40.0 world (P1-07 left every history table as 0.39.0's)
with FA-04a's items:

- the catalogue with the values and the role of 7.2 (fa_04_orders_reference.KINDS_041; templates of 7.3, preset on
  the rows, a root that has report rows for 136 to 141 overriding as for every kind);
- the orders' rules of 2 and 3 (fa_04_orders_reference.Orders with V041) and their view of 1.2, which
  p3_conflict_reference.World's battle reads (attach_orders: Orders.__init__ sets `order_view` and `order_parts` on
  the World when V041 is on; the term of 1.3, the decisiveness of 1.4, the causes of 1.5 and the records of 1.6);
- the pantheon's ordering fix of 4 (p5_08_pantheon_reference.APPLY_REALM_ENDS: a deed's suppression first applies
  the realm ends past the pantheon's realm-end cursor).

Not served here: the 0.41.0 content hash of a root (meta; p3_data_reference.py's, for integration) and the v21 report
text of the other blocks (p3_report_reference.py, for integration). Nothing is copied from C++ output.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fa_04_orders_reference as f4  # noqa: E402
import fa_04_serve as s4  # noqa: E402
import p5_08_pantheon_reference as p508  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ON = False


def attach_orders(dat):
    """14.3: the order data of the run's root on dat (fa_04_serve.attach_orders); at 0.41.0 the Orders the World
    installs after the guilds give conflict the view (Orders.__init__ with V041)."""
    return s4.attach_orders(dat)


def _on():
    global ON
    f4.use_041()
    p508.APPLY_REALM_ENDS = True
    ON = True


def use_041():
    """The whole 0.41.0 chain for fa_04_orders_reference.run_named: the 0.39.0 chain (fa_04_serve.use_orders_chain)
    built from the 0.41.0 catalogue rows, with the orders in battle and the pantheon fix."""
    _on()
    s4.use_orders_chain()


def main(argv):
    """`fa_04a_serve.py MODULE ARGS`: the older reference MODULE served the 0.41.0 chain."""
    _on()
    return s4.main(argv)


def self_test():
    """7.2's catalogue rows on the chain; root-041's report rows and order data equal the reference's."""
    import tempfile
    import tomllib
    import shutil
    import p3_engine_reference as pe
    use_041()
    bad = 0
    for kid, key, _ru, _su, roles, values in f4.KINDS_041:
        k = next(x for x in pe.COMPILED if x["id"] == kid)
        if k["key"] != key or tuple(k["values"]) != tuple(v[0] for v in values):
            print("FAIL: kind %d %s values %s" % (kid, k["key"], k["values"]))
            bad += 1
    if not p508.APPLY_REALM_ENDS:
        print("FAIL: pantheon fix off")
        bad += 1
    d = tempfile.mkdtemp(prefix="fa04a-serve-")
    root = f4.write_root_041(os.path.join(REPO, "game", "data"), os.path.join(d, "root"))
    with open(os.path.join(root, "history", "report.toml"), "rb") as f:
        ev = tomllib.load(f)["history"]["report"]["events"]
    rows = {x["kind"]: (x["salience"], x["template"]) for x in ev}
    for kid, key in f4.KEY.items():
        if rows.get(key) != (f4.SALIENCE[kid], f4.TEMPLATES_041[kid]):
            print("FAIL: root-041 report row of %s" % key)
            bad += 1
    od = f4.order_data_of_root(root)
    for name, _k, _lo, _hi, shipped, _d in f4.BATTLE_FIELDS:
        if od["t"].get(name) != shipped:
            print("FAIL: root-041 %s %r" % (name, od["t"].get(name)))
            bad += 1
    if f4.tuning_messages(od["t"]):
        print("FAIL: root-041 tuning %s" % f4.tuning_messages(od["t"]))
        bad += 1
    shutil.rmtree(d, True)
    print("fa_04a_serve self-test: %d failures" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    import fa_04a_serve as _m
    if sys.argv[1:2] == ["self-test"]:
        sys.exit(_m.self_test())
    sys.exit(_m.main(sys.argv[1:]) or 0)
