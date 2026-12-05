#!/usr/bin/env python3
"""Runs an older reference at generator 0.37.0 (FA-03 integration part 2), and the 0.37.0 pieces it adds.

    python3 -B worldgen/tests/reference/fa_03_serve.py MODULE [ARGS...]

As fa_02_serve.py one version on. The references written before FA-03 have no whole-chain replay of the guilds (FA-03
tests notes F-T1), so the tests of the earlier stages and their golden files run on worlds with history.guilds
`enabled = 0` (worldgen/tests/guilds_off.hpp; docs/reviews/fa-03-integration-notes.md, part 2). Such a world is the
0.36.0 world with FA-03's items that do not depend on a guild being founded:

- the catalogue with kinds 132 to 135 (11.1; salience and template of 11.2, which equal the shipped history.report rows,
  checked by `self-test`);
- table `guild_kind` (12.1: the six rows echoing the root's guild data, side 0 both, 1 bright, 2 dark) and the column
  `faction.subkind` (0 for a cult);
- meta content_hash: the 0.37.0 content hash of the root with `enabled = 0` (guilds_off_root).

This driver makes every use_version call of p3_conflict_reference and p3_engine_reference serve that chain (through
fa_02_serve, whose 0.36.0 chain it extends), then runs MODULE.main(ARGS). p3_report_reference's `--version 0.37.0` uses
use_037() directly. The data: a 0.37.0 root is read at the earlier versions without its 0.37.0 items
(p3_data_reference.strip_037, applied in load_root). Nothing is copied from C++ output.
"""
import atexit
import os
import shutil
import sys
import tempfile
import tomllib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fa_02_serve as s2  # noqa: E402
import fa_03_guilds_reference as f3  # noqa: E402
import p3_conflict_reference as pcr  # noqa: E402
import p3_data_reference as pdr  # noqa: E402
import p3_engine_reference as pe  # noqa: E402
import p3_peoples_reference as pp  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ON = False
SIDE_CODE = {"both": 0, "bright": 1, "dark": 2}
_OFF = {}


# ---------------------------------------------------------------------------
# Data
# ---------------------------------------------------------------------------

def guilds_off_root(root):
    """A copy of a 0.37.0 root with history/guilds.toml `enabled = 0` (the content the older stages' tests use), in the
    system temp directory, cached per root. A root without the file is returned as is."""
    p = os.path.join(root, "history", "guilds.toml")
    if not os.path.exists(p):
        return root
    key = os.path.abspath(root)
    if key not in _OFF:
        tmp = tempfile.mkdtemp(prefix="fa03-off-")
        atexit.register(shutil.rmtree, tmp, True)
        shutil.copytree(root, tmp, dirs_exist_ok=True)
        q = os.path.join(tmp, "history", "guilds.toml")
        with open(q, encoding="utf-8") as f:
            txt = f.read()
        assert "\nenabled = 1\n" in txt, "history/guilds.toml without 'enabled = 1'"
        with open(q, "w", encoding="utf-8", newline="\n") as f:
            f.write(txt.replace("\nenabled = 1\n", "\nenabled = 0\n", 1))
        _OFF[key] = tmp
    return _OFF[key]


def content_hash_off(root=None):
    """meta.content_hash of a guild-off world generated on `root` (default game/data)."""
    return pdr.content_hash_037(guilds_off_root(root or os.path.join(REPO, "game", "data")))


def guild_kind_rows(root=None):
    """12.1: the guild_kind rows (id, key, title, noun, side, hidden, min_kind, work) of a root, ascending id."""
    root = root or os.path.join(REPO, "game", "data")
    d = os.path.join(root, "guilds")
    out = []
    for fn in sorted(os.listdir(d)):
        if not fn.endswith(".toml"):
            continue
        with open(os.path.join(d, fn), "rb") as f:
            doc = tomllib.load(f)
        for key, g in doc["guild"].items():
            out.append((g["order"], key, g["title"], g["noun"], SIDE_CODE[g["side"]], g["hidden"], g["min_kind"],
                        g["work"]))
    return sorted(out)


def root_report_rows_037(root=None):
    """The history.report rows of kinds 132 to 135 of a root: {key: (salience, template)}."""
    root = root or os.path.join(REPO, "game", "data")
    with open(os.path.join(root, "history", "report.toml"), "rb") as f:
        ev = tomllib.load(f)["history"]["report"]["events"]
    return {x["kind"]: (x["salience"], x["template"]) for x in ev if x["kind"] in f3.K}


# ---------------------------------------------------------------------------
# The 0.37.0 pieces on the 0.36.0 chain
# ---------------------------------------------------------------------------

def compiled_037():
    """The 0.36.0 catalogue (pe.COMPILED_036) with kinds 132 to 135 (11.1)."""
    out = list(pe.COMPILED_036)
    for kid, key, ru, su, roles, values in f3.KINDS:
        k = pe.kind_def(kid, key, 1, ru, su, tuple((r, t, lo, 2 ** 31 - 1 if hi is None else hi)
                                                   for r, t, lo, hi in roles), tuple(v[0] for v in values))
        k["salience"] = f3.SALIENCE[kid]
        out.append(k)
    assert [k["id"] for k in out] == list(range(1, f3.KIND_COUNT + 1))
    return tuple(out)


_ORIG = {}


def _event_catalogue(report):
    cat = _ORIG["event_catalogue"](report)
    if ON:
        have = {k for k, _s, _t in report}
        for k in cat:
            if k["id"] in f3.KEY and k["key"] not in have:   # the stripped data lack 11.2's rows
                k["salience"], k["templ"] = f3.SALIENCE[k["id"]], f3.TEMPLATES[k["id"]]
    return cat


def with_report_037(dat):
    """dat.report with 11.2's rows of 132 to 135 appended when absent (a stripped root lacks them)."""
    have = {x[0] for x in dat.report}
    if any(key not in have for key in f3.K):
        dat.report = list(dat.report) + [(f3.KEY[kid], f3.SALIENCE[kid], f3.TEMPLATES[kid]) for kid in sorted(f3.KEY)
                                         if f3.KEY[kid] not in have]
    return dat


def _wrap(orig):
    def history_stage(*a, **k):
        if ON and a:
            with_report_037(a[0])
            if k.get("report") is not None:
                k["report"] = with_report_037(type("D", (), {"report": k["report"]})()).report
        res = orig(*a, **k)
        if ON:
            if "faction" in res:
                res["faction"] = [tuple(r) + (0,) if len(r) == 13 else tuple(r) for r in res["faction"]]
            res["guild_kind"] = guild_kind_rows()
        return res
    return history_stage


def _patch_once():
    """The three history_stage functions of the chain (conflict, peoples, engine) gain 11.2's rows on their data and
    the 0.37.0 tables on their result."""
    if _ORIG:
        return
    _ORIG["event_catalogue"] = pp.event_catalogue
    pp.event_catalogue = _event_catalogue
    for name, mod in (("pcr", pcr), ("pp", pp), ("pe", pe)):
        _ORIG[name] = mod.history_stage
        mod.history_stage = _wrap(mod.history_stage)


def use_037():
    """0.37.0 on whatever 0.36.0 chain is served: the catalogue with 132 to 135, faction.subkind, guild_kind."""
    global ON
    _patch_once()
    pe.COMPILED_037 = compiled_037()
    pe.COMPILED = pe.COMPILED_037
    pe.FACTION_COLUMNS = 14
    ON = True


def unuse_037():
    global ON
    if ON:
        pe.COMPILED = pe.COMPILED_036
    pe.FACTION_COLUMNS = 13
    ON = False


# ---------------------------------------------------------------------------
# Driver
# ---------------------------------------------------------------------------

_serve_036 = s2._serve_036


def _serve_037():
    _serve_036()
    use_037()


def main(argv):
    s2._serve_036 = _serve_037
    import fa_02_faiths_reference as f2
    f2_use = f2.use_036

    def use_036():   # fa_02_faiths_reference.use_036 sets the 0.36.0 catalogue after the chain: 0.37.0 after it
        f2_use()
        use_037()
    f2.use_036 = use_036
    return s2.main(argv)


def self_test():
    """11.2's transcription equals the shipped history.report rows; the catalogue and guild_kind of game/data."""
    bad = 0
    rows = root_report_rows_037()
    for kid, key in f3.KEY.items():
        if rows.get(key) != (f3.SALIENCE[kid], f3.TEMPLATES[kid]):
            print("FAIL: report row of %s differs from 11.2's" % key)
            bad += 1
    gk = guild_kind_rows()
    if [r[0] for r in gk] != [1, 2, 3, 4, 5, 6]:
        print("FAIL: guild_kind ids %s" % [r[0] for r in gk])
        bad += 1
    print("fa_03_serve self-test: %d failures" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    if sys.argv[1:2] == ["self-test"]:
        sys.exit(self_test())
    sys.exit(main(sys.argv[1:]) or 0)
