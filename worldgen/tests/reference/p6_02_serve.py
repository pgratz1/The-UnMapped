#!/usr/bin/env python3
"""Runs an older reference at generator 0.44.0 (P6-02, docs/specs/p6-02-roads-passes-sea.md r2).

    python3 -B worldgen/tests/reference/p6_02_serve.py MODULE [ARGS...]
    python3 -B worldgen/tests/reference/p6_02_serve.py self-test

As fa_05_serve.py two versions on (P6-01's 0.43.0 changed no catalogue row). A 0.44.0 catalogue is the 0.42.0 one with
11.1's rows: kinds 142 to 148 appended, and the values `landing` then `gate` appended to kinds 22, 71 and 85.

What this does NOT serve (reading T-1 of docs/reviews/p6-02-tests-notes.md): the roads subsystem itself. A served
older reference therefore models a 0.44.0 world only where no road, harbour or voyage exists and no battle carries a
landing or a gate, i.e. a world of the `zero` fixture (16 I0); whether the zero values of `landing` and `gate` are
written as rows on every battle is spec ambiguity A-1 and waits for the lead's ruling. Nothing is copied from C++
output.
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
    ON = True
    if getattr(pe, "COMPILED", None) is not None:
        pe.COMPILED = pe.COMPILED_044 = compiled_044(pe.COMPILED)


def use_044():
    s5.use_042()
    _on()


def main(argv):
    """`p6_02_serve.py MODULE ARGS`: the older reference MODULE served the 0.42.0 chain with the 0.44.0 catalogue."""
    _on()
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
