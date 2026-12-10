#!/usr/bin/env python3
"""Runs an older reference at generator 0.37.0 (FA-03 integration parts 2 and 3), and the 0.37.0 pieces it adds.

    python3 -B worldgen/tests/reference/fa_03_serve.py MODULE [ARGS...]

As fa_02_serve.py one version on. A 0.37.0 world is the 0.36.0 world with FA-03's items:

- the catalogue with kinds 132 to 135 (11.1; salience and template of 11.2, which equal the shipped history.report rows,
  checked by `self-test`);
- table `guild_kind` (12.1: the six rows echoing the root's guild data, side 0 both, 1 bright, 2 dark) and the column
  `faction.subkind` (0 for a cult, the guild kind for a guild);
- (integration part 3) the guilds subsystem: every history run of the chain gets the guild data of its root
  (attach_guilds; fa_03_guilds_reference.GUILD_OVERRIDE for a fixture tuning), so p3_conflict_reference.World installs
  fa_03_guilds_reference.Guilds after the pantheon; kind 134 joins P5-06 6.4 rule 3; the faction rows hold the guilds;
- meta content_hash: the 0.37.0 content hash of the root (content_hash_on).

Part 2 ran the older stages on a guild-off copy of the data (no Python replay of a guild existed); part 3 replaces that
with the replay, so the older stages' tests and golden files run on worlds with guilds. This driver makes every
use_version call of p3_conflict_reference and p3_engine_reference serve that chain (through fa_02_serve, whose 0.36.0
chain it extends), then runs MODULE.main(ARGS). p3_report_reference's `--version 0.37.0` uses use_037() directly. The
data: a 0.37.0 root is read at the earlier versions without its 0.37.0 items (p3_data_reference.strip_037, applied in
load_root). Nothing is copied from C++ output.
"""
import os
import sys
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


# ---------------------------------------------------------------------------
# Data
# ---------------------------------------------------------------------------

def content_hash_on(root=None):
    """meta.content_hash of a 0.37.0 world generated on `root` (default game/data), guilds as the root has them
    (integration part 3)."""
    root = root or os.path.join(REPO, "game", "data")
    # FA-03a integration part 2: a 0.38.0 world carries the 0.38.0 content hash (fa_03_guilds_reference.use_038 on)
    import fa_04_serve as s4   # FA-04 integration part 2: a 0.39.0 world (fa_04_serve on) carries the 0.39.0 one
    import fa_04a_serve as s4a   # FA-04a integration: a 0.41.0 world (fa_04a_serve on) carries the 0.41.0 one
    if s4a.ON:
        return pdr.content_hash_041(root)
    if s4.ON:
        return pdr.content_hash_039(root)
    return pdr.content_hash_038(root) if f3.FA03A else pdr.content_hash_037(root)


def _root_of(dat):
    for x in (dat, getattr(dat, "base", None), getattr(getattr(dat, "base", None), "base", None)):
        r = getattr(x, "root", None) if x is not None else None
        if r:
            return r
    return os.path.join(REPO, "game", "data")


_GD = {}


def attach_guilds(dat):
    """Integration part 3: the guild data of the run's root (fa_03_guilds_reference.guild_data_of_root, with
    GUILD_OVERRIDE for a fixture tuning) on dat, so p3_conflict_reference.World installs the guilds."""
    root = _root_of(dat)
    key = (os.path.abspath(root), repr(f3.GUILD_OVERRIDE))
    if key not in _GD:
        gd = f3.guild_data_of_root(root, f3.GUILD_OVERRIDE)
        if gd is None:
            raise RuntimeError("fa_03_serve: the data root %s has no guild data" % root)
        _GD[key] = gd
    dat.guilds = _GD[key]
    return dat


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
        k = pe.kind_def(kid, key, 1, ru, su, tuple((r, t, lo, 0 if hi is None else hi)   # unbounded: max_count 0 (P3-04, as kinds 38 to 40)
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
            attach_guilds(a[0])
        elif a and getattr(a[0], "guilds", None) is not None:
            a[0].guilds = None
            if k.get("report") is not None:
                k["report"] = with_report_037(type("D", (), {"report": k["report"]})()).report
        res = orig(*a, **k)
        if ON:
            w = res.get("_world")
            if w is not None and getattr(w, "pantheon", None) is not None:
                res["faction"] = f3.faction_rows_with_guilds(w.pantheon)
            elif "faction" in res:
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
    """0.37.0 on whatever 0.36.0 chain is served: the catalogue with 132 to 135, faction.subkind, guild_kind, and
    (integration part 3) the guilds subsystem, installed on every history run (attach_guilds), kind 134 in P5-06 6.4
    rule 3."""
    global ON
    import p5_06_figures_reference as p506
    p506.FA03_GUILD_DEED = True
    _patch_once()
    pe.COMPILED_037 = compiled_037()
    pe.COMPILED = pe.COMPILED_037
    pe.FACTION_COLUMNS = 14
    ON = True


def unuse_037():
    global ON
    import p5_06_figures_reference as p506
    p506.FA03_GUILD_DEED = False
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


def use_guilds_chain():
    """The whole 0.37.0 chain for fa_03_guilds_reference.run_named: fa_02_faiths_reference.use_036 (the 0.36.0
    chain), then use_037."""
    import fa_02_faiths_reference as f2
    f2.use_036()
    use_037()


def use_038():
    """FA-03a (docs/specs/fa-03a-guild-followups.md r1, 7.3): 0.38.0 on the served chain: fa_03_guilds_reference's
    0.38.0 constants and rules (use_038), then use_037 (which compiles the catalogue from them: 132 values occasion and
    band, 133 how 0-5, 134 role settlement)."""
    f3.use_038()
    use_037()


def main(argv):
    """`fa_03_serve.py [--038] MODULE ARGS`: with --038 (FA-03a) the served chain is 0.38.0's."""
    if argv[:1] == ["--038"]:
        argv = argv[1:]
        f3.use_038()
    s2._serve_036 = _serve_037
    import fa_02_faiths_reference as f2
    f2_use = f2.use_036

    def use_036():   # fa_02_faiths_reference.use_036 sets the 0.36.0 catalogue after the chain: 0.37.0 after it
        f2_use()
        use_037()
    f2.use_036 = use_036
    return s2.main(argv)


def self_test():
    """11.2's transcription equals the shipped history.report rows; the catalogue and guild_kind of game/data.
    FA-03a integration part 2: game/data is 0.38.0's, so the rows are compared with FA-03a 3.3's (use_038)."""
    f3.use_038()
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
