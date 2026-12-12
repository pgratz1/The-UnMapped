#!/usr/bin/env python3
"""Runs an older reference at generator 0.42.0 (FA-05, docs/specs/fa-05-stage-close.md r1), and the 0.42.0 pieces it
adds to the chain.

    python3 -B worldgen/tests/reference/fa_05_serve.py MODULE [ARGS...]
    python3 -B worldgen/tests/reference/fa_05_serve.py self-test

As fa_04a_serve.py one version on. A 0.42.0 world is the 0.41.0 world with FA-05's items:

- the catalogue (12): kinds 22, 23, 71 and 85 gain the role `order` (faction, 0 to 12) and the value `ordered`
  (p3_conflict_reference's battle writes them from the orders' view), 132 the value `opener`
  (fa_03_guilds_reference.use_042), 137 the value `clause` (fa_04_orders_reference.KINDS_042);
- the orders' rules of 1 (H1: the 137 in its battle's year, by the orders' T6 pass), 5.1's `clause`, C1
  (`late_window`) and C2 (`hunt_seat_only`) (fa_04_orders_reference.use_042), with 13's reader order and 6's pins and
  master;
- the guilds' 5.2 and 5.3 (fa_03_guilds_reference.use_042);
- V14 tightened and the bond line's singulars (fa_01_vassalage_reference.use_042).

The templates of 2.2 and 5 come from the run's data root (`fa_04_orders_reference.py root-042 SRC DST` writes them
over a 0.41.0 root); allied_strain_permille (3) is the root's value. Not served here: the content hash of a 0.42.0 root
(p3_data_reference.content_hash_042). Nothing is copied from C++ output.
"""
import copy
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fa_01_vassalage_reference as f1  # noqa: E402
import fa_03_guilds_reference as f3  # noqa: E402
import fa_04_orders_reference as f4  # noqa: E402
import fa_04_serve as s4  # noqa: E402
import fa_04a_serve as s4a  # noqa: E402
import p3_engine_reference as pe  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ON = False


def compiled_042(base):
    """12: the catalogue with the appended roles and values (idempotent)."""
    out = []
    for k in base:
        kid = k["id"]
        add_v, add_r = [], []
        if kid in dict(f4.BATTLE_IDS_042):
            add_v, add_r = [f4.ORDERED_VALUE_042[0]], [f4.ORDER_ROLE_042]
        elif kid == 132:
            add_v = [f4.OPENER_VALUE_042[0]]
        elif kid == 137:
            add_v = [f4.CLAUSE_VALUE_042[0]]
        if not add_v or add_v[0] in k["values"]:
            out.append(k)
            continue
        k = copy.deepcopy(k)
        k["values"] = list(k["values"]) + add_v
        for r, t, lo, hi in add_r:
            k["roles"].append(dict(seq=len(k["roles"]) + 1, role=r, type=t, min=lo, max=hi))
        out.append(k)
    return tuple(out)


def _on():
    global ON
    s4a._on()
    pe.RENDER_R42 = True   # 5.3: the opener's seventeen words (reading T-3)
    f4.use_042()
    f3.use_042()   # FA-05 integration: f4.use_042 returns early once on, after a re-served 0.38.0 guild chain
    # FA-05 integration: only the flag here; f1.use_042() runs f1.use(), which serves the conflict reference at
    # 0.33.0 and resets the catalogue, and the served chain (p3_report_reference at 0.42.0) is not rebuilt after it.
    f1.V042 = True
    if not getattr(s4, "_fa05_core", None):
        orig = s4._use_039_core

        def core():
            orig()
            if ON:   # p3_peoples_reference.catalogue_kinds reads COMPILED_039 for a 141-kind catalogue
                pe.COMPILED = pe.COMPILED_039 = pe.COMPILED_042 = compiled_042(pe.COMPILED)
                f3.use_042()   # integration: the guild side follows the catalogue (a served chain may unuse_038)
        s4._fa05_core = orig
        s4._use_039_core = core
    ON = True
    if getattr(pe, "COMPILED", None) is not None and len(pe.COMPILED) == 141:
        pe.COMPILED = pe.COMPILED_039 = pe.COMPILED_042 = compiled_042(pe.COMPILED)


def unuse_042():
    global ON
    ON = False
    pe.RENDER_R42 = False
    f1.unuse_042()


def use_042():
    """The whole 0.42.0 chain for fa_04_orders_reference.run_named: the 0.41.0 chain (fa_04a_serve.use_041) built from
    the 0.42.0 catalogue rows."""
    _on()
    s4a.use_041()


def main(argv):
    """`fa_05_serve.py MODULE ARGS`: the older reference MODULE served the 0.42.0 chain."""
    _on()
    return s4.main(argv)


def _v14_world(change, races):
    """A hand-made pair for V14: e1 a disposition_turned of races (4, 5), e2 a rebellion of c1 (race 4) against c2
    (race races[1]) with motive 3 citing e1."""
    return dict(event_kind=[(58, "disposition_turned"), (125, "vassal_rebelled")],
                event_kind_role=[(58, 1, "race_a", 1, 1, 1), (58, 2, "race_b", 1, 1, 1), (125, 1, "rebel", 3, 1, 1),
                                 (125, 2, "overlord", 3, 1, 1)],
                event_kind_value=[(58, 1, "change"), (125, 1, "motive")],
                event=[(1, 100, 100, 58, 1, 0, 0, 0), (2, 200, 200, 125, 1, 0, 0, 0)],
                event_participant=[(1, 1, 1, 1, 4), (1, 2, 2, 1, 5), (2, 1, 1, 3, 1), (2, 2, 2, 3, 2)],
                event_value=[(1, 1, change), (2, 1, 3)], event_cause=[(2, 1)],
                civilization=[(1, "A", races[0], 1, 1, 1, 0, 0, None, 0), (2, "B", races[1], 1, 1, 1, 0, 0, None, 0)],
                relation=[], settlement=[], region_control=[], phase=[], _end=6000)


def self_test():
    """12's catalogue rows on the chain; root-042's rows and fields; V14 and the bond line's singulars; the opener."""
    import tempfile
    import tomllib
    import shutil
    use_042()
    bad = 0

    def eq(what, got, want):
        nonlocal bad
        if got != want:
            print("FAIL: %s: %r != %r" % (what, got, want))
            bad += 1
    cat = {k["id"]: k for k in pe.COMPILED}
    for kid, key in f4.BATTLE_IDS_042:
        eq("12 kind %d value" % kid, cat[kid]["values"][-1], "ordered")
        eq("12 kind %d role" % kid, (cat[kid]["roles"][-1]["role"], cat[kid]["roles"][-1]["type"],
                                     cat[kid]["roles"][-1]["min"], cat[kid]["roles"][-1]["max"]), ("order", 7, 0, 12))
    eq("12 kind 132", cat[132]["values"][-1], "opener")
    eq("12 kind 137", cat[137]["values"][-1], "clause")
    eq("12 idempotent", [k["values"] for k in compiled_042(pe.COMPILED)], [k["values"] for k in pe.COMPILED])
    eq("ids", [k["id"] for k in pe.COMPILED], list(range(1, 142)))
    d = tempfile.mkdtemp(prefix="fa05-serve-")
    root = f4.write_root_042(os.path.join(REPO, "game", "data"), os.path.join(d, "root"))
    with open(os.path.join(root, "history", "report.toml"), "rb") as f:
        ev = {x["kind"]: x["template"] for x in tomllib.load(f)["history"]["report"]["events"]}
    for kid, key in f4.BATTLE_IDS_042:
        eq("root-042 %s" % key, ev[key], f4.battle_templates_current()[kid])   # P6-01 1: 71, 85 at 0.43.0
    for kid in (137, 138, 139):
        eq("root-042 %d" % kid, ev[f4.KEY[kid]], f4.TEMPLATES_042[kid])
    for kid in (132, 133, 135):
        eq("root-042 %d" % kid, ev[f3.KEY_042[kid]], f3.TEMPLATES_042[kid])
    od = f4.order_data_of_root(root)
    eq("root-042 fields", (od["t"].get("late_window"), od["t"].get("hunt_seat_only")), (1, 1))
    eq("root-042 tuning", f4.tuning_messages(od["t"]), [])
    shutil.rmtree(d, True)
    t132 = f3.TEMPLATES_042[132]
    a = t132.index("{opener?")
    depth, n = 0, 1
    for ch in t132[a:]:
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                break
        elif ch == "|" and depth == 1:
            n += 1
    eq("5.3 seventeen words", n, 17)
    eq("5.3 no occasion choice", "{occasion?" in t132, False)
    eq("V14 the pair's races, change 0", f1.v14_ok(f1.Rows(_v14_world(0, (4, 5))), 2), True)
    eq("V14 the races in the other order", f1.v14_ok(f1.Rows(_v14_world(0, (5, 4))), 2), True)
    eq("V14 change 1", f1.v14_ok(f1.Rows(_v14_world(1, (4, 5))), 2), False)
    eq("V14 another race", f1.v14_ok(f1.Rows(_v14_world(0, (4, 6))), 2), False)
    print("fa_05_serve self-test: %d failures" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    # one module state (ON, the patches): the served references import `fa_05_serve` by name
    import fa_05_serve as _m
    if sys.argv[1:2] == ["self-test"]:
        sys.exit(_m.self_test())
    sys.exit(_m.main(sys.argv[1:]) or 0)
