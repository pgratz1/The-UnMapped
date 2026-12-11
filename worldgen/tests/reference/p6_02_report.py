"""P6-02 14.1 (docs/specs/p6-02-roads-passes-sea.md r2): the history report v23 pieces of the test writer's report
reference (p3_report_reference.py with use_version("0.44.0")): the [roads] block (item 2), the realm `roads:` line
(item 3), the harbour line of [sites] (item 4), the pins P_R (item 5, 11.2) and the stats (item 6). Written from the
spec; `w` is p3_report_reference.World.

Readings (round two, docs/reviews/p6-02-tests-notes.md):
- T-R5 `roads: <n> (...)` counts the 142s; `open at E` the open `road` rows; `abandoned` the 148s with `way` 1. The
  sea line's `open at E` counts open harbour sites and open `sea_route` rows. `roads: none` when there is no 142, and
  `sea: none` when there is no harbour (no voyage, landfall or sea route can exist without one).
- T-R6 A route line names its from town with the builder's tag and its to town with the partner's (the builder's for a
  road without a partner); a sea route's towns are its harbours' towns, as its `from` and `to` participants.
- T-R7 The harbour line's `(lost)` and `(fell)` are site endings 4 and 5 (P5-04 6.12's mine words); its voyages are the
  145s with that harbour as `site`, `L<landmass> <year> e<id>`; its landfalls the 146s with that harbour as `site`.
- T-R8 The realm line counts the 142s whose builder is the realm, `open` those whose `road` row is open; its harbours
  are every kind 10 site the realm founded, ascending; its landfalls the 146s of the realm, `L<landmass> <year>`.
- T-R10 A landfall in the harbour line is `s<id> <name> <year>` (the spec writes `s<id> <year>`; every other town
  reference of the block carries its name, and all references are segments).
- T-R11 The summary's routes are the routes of 9 (roads of motive 1 or 2, and sea routes), not realm or pass roads.
- T-R9 The [sites] harbour line is `si<id> <name>: harbour of c<id> <name>` and then the block's usual tail (region,
  cell, since, `, of`, `, at`, state), as the spec says (the realm thus appears twice).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import p6_02_roads_reference as rr  # noqa: E402

RACE, CIV, SETTLEMENT, REGION, SITE = 1, 3, 4, 5, 9
MOTIVE_WORD = {1: "trade", 2: "opening", 3: "realm", 4: "pass"}
REASON_WORD = {0: "ruined", 1: "lost", 2: "ended", 3: "idle"}
HARBOUR_END = {4: "lost", 5: "fell"}


class _R:
    """The report world's rows as p6_02_roads_reference.World reads them."""

    def __init__(self, w):
        t = w.t
        res = {k: t.get(k, []) for k in ("event", "event_participant", "event_cause", "event_value", "event_kind",
                                         "event_kind_role", "event_kind_value", "civilization", "settlement",
                                         "settlement_census", "region_control", "relation", "region", "site",
                                         "race")}
        res["region_border"] = []
        res["pass"] = []
        self.res = res
        self.W = rr.World(res)
        self.w = self.W.w


def rows(w):
    r = getattr(w, "_p602_rows", None)
    if r is None:
        r = w._p602_rows = _R(w)
    return r


def _tag(prefix, i, name):
    return "%s%d %s" % (prefix, i, name)


def _town(w, s):
    return _tag("s", s, w.settlement[s][1]) if s in w.settlement else "s%d" % s


def _civ(w, c):
    return _tag("c", c, w.civ[c][1]) if c in w.civ else "c%d" % c


def _pop_at(w, s, y):
    """The population of settlement s in its census row at or before year y (0 when none)."""
    by = getattr(w, "_p602_census", None)
    if by is None:
        by = {}
        for r in w.t["settlement_census"]:   # (settlement, year, owner_civ, kind, status, population)
            by.setdefault(r[0], []).append((r[1], r[5]))
        w._p602_census = by
    p = 0
    for yy, n in by.get(s, ()):
        if yy <= y:
            p = n
    return p


def _routes(R):
    """(opening event, row) of every road and sea_route row, by opening event id."""
    return sorted(((q[7], q) for q in R.res["relation"] if q[4] in ("road", "sea_route")), key=lambda x: x[0])


def _harbours(w):
    return [x for x in w.t["site"] if x[2] == rr.SITE_HARBOUR]


def _of(R, key):
    return sorted(e for e in R.w.ev if R.w.key(e) == key)


def route_line(w, R, oe, q):
    ww = R.w
    E = w.E
    b, p = ww.one(oe, "builder"), ww.one(oe, "partner")
    frm, to = ww.one(oe, "from"), ww.one(oe, "to")
    pc = p or b
    head = "  e%d %d %s %s (c%d) - %s (c%d)" % (oe, ww.ev[oe][1], "road" if q[4] == "road" else "sea route",
                                              _town(w, frm), b, _town(w, to), pc)
    if q[4] == "road":
        v = lambda k: ww.val(oe, k) or 0   # noqa: E731
        head += ": %s, %d borders" % (MOTIVE_WORD.get(v("motive"), "?"), v("borders"))
        for k, word in (("passes", "passes"), ("cuts", "cuts"), ("bridges", "bridges")):
            if v(k):
                head += ", %d %s" % (v(k), word)
        route = v("motive") in (1, 2)
    else:
        sites = ww.role(oe, "site") if hasattr(ww, "role") else []
        sites = [x for x in sites]
        head += " by %s" % " - ".join("si%d" % x for x in sites)
        route = True
    if q[6] is None:
        head += "; open"
        until = E
    else:
        ce = q[8]
        reason = ww.val(ce, "reason")
        head += "; abandoned %d e%d (%s)" % (q[6], ce, REASON_WORD.get(reason, "?"))
        until = q[6]
    if route:
        head += "; ends grew %d/%d to %d/%d" % (_pop_at(w, frm, ww.ev[oe][1]), _pop_at(w, to, ww.ev[oe][1]),
                                                _pop_at(w, frm, until), _pop_at(w, to, until))
    return head


def harbour_line(w, R, x):
    ww = R.w
    c = x[7]
    line = "  si%d %s: harbour of %s at %s, %d-%s (%s)" % (
        x[0], x[1], _civ(w, c), _town(w, x[6]), x[9], "E" if x[11] is None else str(x[11]),
        "open" if x[13] == 0 or x[11] is None else HARBOUR_END.get(x[13], "lost"))
    voy = [e for e in _of(R, "voyage") if x[0] in ww.role(e, "site")]
    if voy:
        line += "; voyages " + ", ".join("L%d %d e%d" % (ww.val(e, "landmass") or 0, ww.ev[e][1], e) for e in voy)
    lf = [e for e in _of(R, "landfall") if x[0] in ww.role(e, "site")]
    if lf:
        line += "; landfalls " + ", ".join("%s %d" % (_town(w, ww.one(e, "settlement")), ww.ev[e][1]) for e in lf)
    return line


def roads_block(w, level):
    """14.1 item 2."""
    R = rows(w)
    ww = R.w
    if "road_built" not in w.K or isinstance(w.K["road_built"], tuple):
        return ["[roads]", "roads: none", "sea: none"]
    built = _of(R, "road_built")
    o = ["[roads]"]
    if not built:
        o.append("roads: none")
    else:
        mot = [sum(1 for e in built if ww.val(e, "motive") == m) for m in (1, 2, 3, 4)]
        road_rows = [q for q in R.res["relation"] if q[4] == "road"]
        o.append("roads: %d (trade %d, opening %d, realm %d, pass %d); open at E %d; abandoned %d; passes improved %d; "
                 "cuts %d; bridges %d" % (
                     len(built), mot[0], mot[1], mot[2], mot[3], sum(1 for q in road_rows if q[6] is None),
                     sum(1 for e in _of(R, "road_abandoned") if ww.val(e, "way") == 1), len(_of(R, "pass_improved")),
                     sum(ww.val(e, "cuts") or 0 for e in built), sum(ww.val(e, "bridges") or 0 for e in built)))
    hs = _harbours(w)
    if not hs:
        o.append("sea: none")
    else:
        sr = [q for q in R.res["relation"] if q[4] == "sea_route"]
        o.append("sea: harbours %d (open at E %d); voyages %d; landfalls %d; sea routes %d (open at E %d)" % (
            len(hs), sum(1 for x in hs if x[11] is None), len(_of(R, "voyage")), len(_of(R, "landfall")), len(sr),
            sum(1 for q in sr if q[6] is None)))
    routes = _routes(R)
    if level != "full":
        # reading T-R11: the summary's routes are the routes of 9 (roads of motive 1 or 2, and sea routes)
        routes = [(oe, q) for oe, q in routes if q[4] == "sea_route" or (ww.val(oe, "motive") or 0) in (1, 2)]
        routes = routes[:rr.SUMMARY_ROADS_MAX]
        hs = [x for x in hs if any(x[0] in ww.role(e, "site") for e in _of(R, "landfall"))]
    o += [route_line(w, R, oe, q) for oe, q in routes]
    o += [harbour_line(w, R, x) for x in hs]
    return o


def realm_line(w, cid):
    """14.1 item 3, or None."""
    if "road_built" not in w.K or isinstance(w.K["road_built"], tuple):
        return None
    R = rows(w)
    ww = R.w
    mine = [e for e in _of(R, "road_built") if ww.one(e, "builder") == cid]
    open_ = {q[7] for q in R.res["relation"] if q[4] == "road" and q[6] is None}
    hs = [x for x in _harbours(w) if x[7] == cid]
    lf = [e for e in _of(R, "landfall") if ww.one(e, "civilization") == cid]
    if not mine and not hs and not lf:
        return None
    line = "  roads: %d built (%d open)" % (len(mine), sum(1 for e in mine if e in open_))
    if hs:
        line += "; harbours " + ", ".join("si%d %s" % (x[0], x[1]) for x in hs)
    if lf:
        line += "; landfalls on " + ", ".join("L%d %d" % (ww.val(e, "landmass") or 0, ww.ev[e][1]) for e in lf)
    return line


def harbour_site_head(w, x):
    """14.1 item 4 (reading T-R9)."""
    return "si%d %s: harbour of %s" % (x[0], x[1], _civ(w, x[7]))


def pins(w):
    """11.2 P_R."""
    if "road_built" not in w.K or isinstance(w.K["road_built"], tuple):
        return []
    R = rows(w)
    ww = R.w
    keys = set(rr.ROAD_KEYS)
    # L-R13: (id, key, builder or civilization, cuts of a 142)
    evs = [(e, ww.key(e), ww.one(e, "civilization") or ww.one(e, "builder"),
            (ww.val(e, "cuts") or 0) if ww.key(e) == "road_built" else 0) for e in sorted(ww.ev) if ww.key(e) in keys]
    return rr.summary_pins(evs)


def stats(w):
    """14.1 item 6 (full only)."""
    R = rows(w)
    return rr.stats_of(R.res)
