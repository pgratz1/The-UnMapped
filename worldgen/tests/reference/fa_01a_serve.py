#!/usr/bin/env python3
"""Runs an older reference at generator 0.35.0 (FA-01a integration part 2).

    python3 -B worldgen/tests/reference/fa_01a_serve.py MODULE [ARGS...]

The references written before FA-01 (p3_engine, p3_peoples, p5_12_renaming, p5_02_monsters, p5_03_relations,
p5_07_depths, p5_08_pantheon, p5_11_artifacts, p5_11a_followups, p5_11b_dark_deed) serve their own last version through
p3_conflict_reference.use_version (or p3_engine_reference.use_version). 0.34.0 and 0.35.0 are served on the 0.33.0
chain by fa_01_vassalage_reference.use_035() (the flags fa01 and vassalage, the 0.34.0 catalogue, V035). This driver
makes every use_version call of those two modules serve that chain, whatever version the module asks for, then runs
MODULE.main(ARGS). An argument `--version V` is passed through unchanged (it selects the chain above in any case).
Nothing else is changed; the golden texts come from the references alone (never from C++ output).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fa_01_vassalage_reference as fa  # noqa: E402
import p3_conflict_reference as pcr  # noqa: E402
import p3_engine_reference as pe  # noqa: E402

_pcr_use = pcr.use_version
_pe_use = pe.use_version


def _serve_035():
    pcr.FLAGS["fa01"] = True
    pcr.FLAGS["vassalage"] = True
    pe.COMPILED = pe.COMPILED_034
    fa.V035 = True


def pcr_use(v):
    _pcr_use("0.33.0")
    _serve_035()


def pe_use(v):
    _pe_use("0.33.0")
    _serve_035()


def _is_034_root(root):
    return os.path.exists(os.path.join(root, "history", "vassalage.toml"))


def _patch_data():
    """A 0.34.0 or later root (it holds history/vassalage.toml) is read by the 0.33.0 data reader through
    fa.stripped_root, and P3-04's Data gets the report rows of kinds 121 to 128 back from the root, as
    fa.data_of_root does for the conflict chain."""
    import tomllib
    import p3_data_reference as pdr
    load = pdr.load_root

    def load_root(root, *a, **k):
        if pdr.DATA_VERSION not in ("0.34.0", "0.35.0") and _is_034_root(root):
            root = fa.stripped_root(root)
        return load(root, *a, **k)
    pdr.load_root = load_root
    init = pe.Data.__init__

    def data_init(self, root):
        init(self, root)
        if _is_034_root(root):
            with open(os.path.join(root, "history", "report.toml"), "rb") as f:
                evs = tomllib.load(f)["history"]["report"]["events"]
            have = {x[0] for x in self.report}
            self.report = list(self.report) + [(x["kind"], x["salience"], x["template"]) for x in evs
                                               if x["kind"] in fa.K and x["kind"] not in have]
    pe.Data.__init__ = data_init


def main(argv):
    pcr.use_version = pcr_use
    pe.use_version = pe_use
    _patch_data()
    mod = __import__(argv[0])
    if getattr(mod, "use_version", None) is _pcr_use:
        mod.use_version = pcr_use
    if getattr(mod, "use_version", None) is _pe_use:
        mod.use_version = pe_use
    pcr_use("0.35.0")
    return mod.main(argv[1:])


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]) or 0)
