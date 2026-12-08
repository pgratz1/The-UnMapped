#!/usr/bin/env python3
"""Runs an older reference at generator 0.36.0 (FA-02 integration part 2).

    python3 -B worldgen/tests/reference/fa_02_serve.py MODULE [ARGS...]

As fa_01a_serve.py one version on: the references written before FA-02 serve their own last version through
p3_conflict_reference.use_version (or p3_engine_reference.use_version). 0.36.0 is served on the 0.33.0 chain with the
flags fa01 and vassalage, fa_01_vassalage_reference.V035, and fa_02_faiths_reference's pieces (the catalogue with
kinds 129 to 131, FaithPantheon in place of p5_08's Pantheon, the figures' deed of P5-06 6.4 rule 3). This driver makes
every use_version call of those two modules serve that chain, whatever version the module asks for, then runs
MODULE.main(ARGS).

Data: a 0.36.0 root is read by the older data readers through fa_02_faiths_reference.stripped_root (without the 10.2
fields, occasion row 15 and the report rows of 129 to 131) and fa_01_vassalage_reference.stripped_root; the run's data
then get back, from the root: the vassalage tuning (fa_01_vassalage_reference.data_034), the 10.2 pantheon values (an
absent field takes its code default in FaithPantheon), the report rows of 121 to 131 with the 0.36.0 cause words
(fa_02_faiths_reference.report_rows_036) and occasion row 15 when the root holds it. Nothing else is changed; the
golden texts come from the references alone (never from C++ output).
"""
import copy
import os
import sys
import tomllib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fa_01_vassalage_reference as fa  # noqa: E402
import fa_02_faiths_reference as f2  # noqa: E402
import p3_conflict_reference as pcr  # noqa: E402
import p3_engine_reference as pe  # noqa: E402
import p5_08_pantheon_reference as p508  # noqa: E402

_pcr_use = pcr.use_version
_pe_use = pe.use_version


def _serve_036():
    pcr.FLAGS["fa01"] = True
    pcr.FLAGS["vassalage"] = True
    fa.V035 = True
    pe.COMPILED_036 = f2.compiled_036()
    pe.COMPILED = pe.COMPILED_036
    p508.Pantheon = f2.FaithPantheon
    f2._patch_figures(True)
    f2.ON = True


def pcr_use(v):
    _pcr_use("0.33.0")
    _serve_036()


def pe_use(v):
    _pe_use("0.33.0")
    _serve_036()


def _is_034_root(root):
    return os.path.exists(os.path.join(root, "history", "vassalage.toml"))


def _root_events(root):
    with open(os.path.join(root, "history", "report.toml"), "rb") as f:
        return tomllib.load(f)["history"]["report"]["events"]


def _root_has_row15(root):
    p = os.path.join(root, "history", "artifacts.toml")
    if not os.path.exists(p):
        return False
    with open(p, "rb") as f:
        occ = tomllib.load(f)["history"]["artifacts"].get("occasions", [])
    return any(o.get("kind") == "faith_changed" for o in occ)


def _add_036(d, root):
    """The 0.36.0 items of `root` on run data d read from its stripped copy."""
    rv = f2.root_pantheon_036(root)
    if rv and getattr(d, "pantheon", None) is not None:
        d.pantheon = dict(copy.deepcopy(d.pantheon), **copy.deepcopy(rv))
    if f2.is_036_root(root):
        d.report = f2.report_rows_036(d.report)
    if getattr(d, "artifacts", None) is not None and _root_has_row15(root):
        d.artifacts = copy.deepcopy(d.artifacts)
        if not any(o["kind"] == "faith_changed" for o in d.artifacts["occasions"]):
            d.artifacts["occasions"] = list(d.artifacts["occasions"]) + [copy.deepcopy(f2.OCCASION_15)]
    return d


def _patch_data():
    import p3_data_reference as pdr
    load = pdr.load_root

    def load_root(root, *a, **k):
        if pdr.DATA_VERSION != "0.36.0":
            root = f2.stripped_root(root)
            if pdr.DATA_VERSION not in ("0.34.0", "0.35.0") and _is_034_root(root):
                root = fa.stripped_root(root)
        return load(root, *a, **k)
    pdr.load_root = load_root

    init = pe.Data.__init__

    def data_init(self, root):
        init(self, root)
        if _is_034_root(root):
            have = {x[0] for x in self.report}
            self.report = list(self.report) + [(x["kind"], x["salience"], x["template"]) for x in _root_events(root)
                                               if x["kind"] in fa.K and x["kind"] not in have]
        _add_036(self, root)
    pe.Data.__init__ = data_init

    fa_data_of_root = fa.data_of_root

    def data_of_root(root=None):
        """fa_01_vassalage_reference.data_of_root of a 0.36.0 root: read through its stripped copy, then the 0.36.0
        items of the root put back on the base (fa.data_034 keeps them)."""
        root = root or "game/data"
        base, blight = fa_data_of_root(f2.stripped_root(root))
        return _add_036(copy.copy(base), root), blight
    fa.data_of_root = data_of_root

    cache = {}

    def data(root="game/data"):
        fa34 = _is_034_root(root)
        key = (root, bool(fa34 and pcr.FLAGS.get("vassalage")), fa.V035, f2.ON)
        if key not in cache:
            if key[1]:
                base, blight = fa.data_of_root(root)
                t = dict(fa.starts(), **fa.tuning_named("shipped", root))
                cache[key] = fa.data_034(t, base, blight=blight)
            else:
                cache[key] = pcr.Data(fa.stripped_root(f2.stripped_root(root)) if fa34 else root)
        return cache[key]
    pcr.data = data


def _patch_fa_use():
    """fa_01_vassalage_reference.use() (and use_035) set the 0.34.0 catalogue after the version call: serve 0.36.0
    after them."""
    use = fa.use

    def fa_use():
        use()
        _serve_036()
    fa.use = fa_use


def main(argv):
    _patch_fa_use()
    pcr.use_version = pcr_use
    pe.use_version = pe_use
    _patch_data()
    mod = __import__(argv[0])
    if getattr(mod, "use_version", None) is _pcr_use:
        mod.use_version = pcr_use
    if getattr(mod, "use_version", None) is _pe_use:
        mod.use_version = pe_use
    pcr_use("0.36.0")
    return mod.main(argv[1:])


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]) or 0)
