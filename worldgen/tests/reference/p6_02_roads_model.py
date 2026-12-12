#!/usr/bin/env python3
"""The roads subsystem of P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) inside the Python history chain.

Installed by `install()` (called by p6_02_serve._on) on p3_conflict_reference.World: the subsystem `Roads` between
peoples and conflict (3.1: T2 after peoples' foundings, Q4 after peoples' foundings, T6 of E - 1 before conflict's T6),
the graph rebuild of 5.2 feeding peoples' open graph (and so conflict, alliances, relations and figures, which read it
live), the shares of 9.2, the promotions' cause of 9.3, the landing and the gate of 9.4 and 9.7 in conflict's battle,
siege and sack, and the meeting cause of 9.5. Harbour sites come from the monsters' sequence (P5-04 7.16).

The rules are read from the spec; the readings of the integration notes (L-R8, L-R9, G-4, G-11) and of the engineer's
notes (I-5, I-6, I-11 to I-16, I-22, R-H1, R-H2) are followed where the spec is silent; the readings made here are in
docs/reviews/p6-02-tests-notes.md, "Round two". Nothing is copied from C++ output.
"""
import os
import sys
import tomllib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import p6_02_roads_reference as rr  # noqa: E402

CIV, SETTLEMENT, REGION, SITE = 3, 4, 5, 9
THRIVING_DECLINING = None
ROOT_DATA = None   # the roads data of the last 0.44.0 root the data reader was given (p6_02_serve)
INSTALLED = False
ON = False
# The roads' data of the run (set by run_world / road_data): tuning dict and race fields by race key
DATA = None
TUNING_OVERRIDE = None


def road_data(root):
    """(history.roads, {race key: {road_permille, sea_permille, gate_defense_permille}}) of a data root; (None, {})
    for an older root (then no road is ever built: the subsystem is not installed)."""
    t, races = rr.data_tuning(root)
    return t, races


def _pcr():
    import p3_conflict_reference as pcr
    return pcr


def _pe():
    import p3_engine_reference as pe
    return pe


# ---------------------------------------------------------------------------
# The subsystem
# ---------------------------------------------------------------------------

class Roads:
    def __init__(self, w, inp, tuning, race_fields):
        self.w = w
        self.t = dict(tuning)
        self.inp = inp
        self.N = inp.map_size
        rk = {r[0]: r[1] for r in inp.races}           # race id -> key
        self.rf = {rid: race_fields.get(key, {}) for rid, key in rk.items()}
        self.seed = inp.seed
        import core_reference as cr
        for st in rr.STREAMS:
            w.keys[st] = cr.stream_key(inp.seed, st)
        ex = inp.road_extra
        self.landmass = ex["landmass"]                  # region -> landmass
        self.coast = ex["coast_cells"]                  # region -> coast cells
        self.seedxy = ex["seed_xy"]
        self.border = ex["borders"]                     # (a, b) -> dict with low_dm, walk_pairs, pass_id, ...
        self.pass_row = ex["passes"]                    # id -> dict(capped, col_x, col_y)
        self.share_pm = w.t["river_border_share_permille"]
        self.ready = False                              # I-12: no pass before conflict has prepared
        self.B = {}                                     # (a, b) -> the event that first built it (5.1 item 1)
        self.routes = {}                                # opening event -> record (roads and sea routes)
        self.harbours = {}                              # site id -> record (open harbours)
        self.had_harbour = set()                        # settlements that ever had a harbour (7.1)
        self.voyaged = {}                               # (civ, landmass) -> the 145
        self.cursor = 0                                 # 7.3's landfall cursor
        self.waiting = []                               # 7.3's waiting list (Q4 without budget)
        self.lanes_cache = {}                           # quay cell -> lane list
        self.edges = {}                                 # (u, v) -> (kind, event) of the merged open graph
        self.e = {}                                     # settlement -> e(s) (9.2)
        self.cause = {}                                 # settlement -> enrich_cause(s) (9.3)
        self.closed_now = set()                         # pairs (min, max) whose route closed in this pass
        self.built_now = set()                          # builders of a road in this pass
        self.draws = set()
        self.log = []
        # the base graph (2): peoples' open graph at load
        self.base = {r: list(v) for r, v in w.geo.nb.items()}

    # --- reads
    def rp(self, c, field):
        return self.rf.get(self.w.race_c(c), {}).get(field, 0)

    def quiet(self):
        return self.w.quiet_used is not None

    def L(self):
        return self.w.years if self.quiet() else None

    def budget(self, c, n=1):
        return not self.quiet() or self.w.quiet_events_left(c) >= n

    def avf(self, c):
        w = self.w
        cv = w.civ(c)
        return cv["ended_year"] is None and w.visible(cv) and not w.hides(c)

    def av(self, c):
        cv = self.w.civ(c)
        return cv["ended_year"] is None and self.w.visible(cv)

    def alive(self, c):
        return self.w.civ(c)["ended_year"] is None

    def chance(self, stream, a, b, k, p):
        self.draws.add(stream)
        return rr.chance_pm(self.w.draw(stream, a, b, k), p)

    def d(self, x, y):
        return self.w.disp(x, y)

    def band(self, x, y):
        w = self.w
        rx, ry = w.race_c(x), w.race_c(y)
        if rx == ry or w.race_relations is None:
            return 2
        return w.race_relations.band(rx, ry)

    def met(self, x, y):
        w = self.w
        rx, ry = w.race_c(x), w.race_c(y)
        if rx == ry or w.race_relations is None:
            return True
        return w.race_relations.pair(rx, ry)["met"]

    def lately_at_war(self, x, y):
        w = self.w
        if w.at_war(x, y):
            return True
        lp = w.last_peace.get((min(x, y), max(x, y)))
        return lp is not None and lp[0] > w.year - self.t["road_after_war_years"]

    def trade_key(self, x, y):
        return _pcr().sym_key(x, y, "trade")

    def trading(self, x, y):
        return self.trade_key(x, y) in self.w.relations

    def trade_event(self, x, y):
        return self.w.relations.get(self.trade_key(x, y), 0)

    def last_trade_broken(self, x, y, since=0):
        """The closing event of the pair's last closed trade row (0 none)."""
        k = self.trade_key(x, y)
        best = 0
        for r in self.w.rel_rows:
            if tuple(r[:5]) == k and r[8]:
                best = max(best, r[8])
        for op, key, e in self.w.rel_log:
            if op == "close" and key == k:
                best = max(best, e)
        return best

    def home(self, c):
        """I-6: H(c), the landmass of the capital's region, else of its first settlement's region."""
        cv = self.w.civ(c)
        if cv["capital"]:
            return self.landmass[self.w.stl(cv["capital"])["region"]]
        ss = [s for s in self.w.settlements if s["founder_civ"] == c]
        if ss:
            return self.landmass[ss[0]["region"]]
        return self.landmass.get(cv["home_region"], 0)

    def holds_on(self, c, L):
        return any(self.landmass[r] == L for r in self.w.held(c))

    def coastal(self, r):
        return self.coast.get(r, 0) >= self.t["coast_min_cells"] and not self.w.geo.islet(r)

    def open_roads(self, c):
        return sum(1 for r in self.routes.values() if r["way"] == 1 and c in (r["builder"], r["partner"]))

    def open_realm_roads(self, c):
        return sum(1 for r in self.routes.values() if r["way"] == 1 and r["motive"] == 3 and r["builder"] == c)

    def route_between(self, x, y):
        """An open route (a motive 1 or 2 road, or a sea route) between x and y."""
        s = {x, y}
        return any(r["motive"] in (1, 2) and {r["builder"], r["partner"]} == s for r in self.routes.values())

    def svis(self, c):
        return self.w.svis(c)

    def presence(self, c):
        w = self.w
        return sorted(set(w.held(c)) | {s["region"] for s in w.svis(c)})

    def hops_between(self, x, y):
        geo = self.w.geo
        best = None
        py = self.presence(y)
        for rx in self.presence(x):
            h = geo.hops(rx)
            for ry in py:
                v = h.get(ry)
                if v is not None and (best is None or v < best):
                    best = v
        return best

    # --- the pass
    def run(self, quiet):
        if not self.t["enabled"]:
            return
        if not self.ready:
            self.ready = True   # I-12: conflict prepares in this step, after the roads
            return
        self.closed_now = set()
        self.built_now = set()
        self.harbour_closings()
        self.endings()
        self.landfalls()
        self.working()
        self.harbour_openings()
        self.voyages()
        self.trade_roads()
        self.opening_roads()
        self.realm_roads()
        self.pass_roads()
        self.rebuild()

    def run_t6(self):
        if not self.t["enabled"] or not self.ready:
            return
        self.closed_now = set()
        self.built_now = set()
        self.harbour_closings()
        self.endings()
        self.working()
        self.rebuild()

    # --- 7.5
    def harbour_closings(self):
        w = self.w
        m = w.monsters
        for sid in sorted(self.harbours):
            h = self.harbours[sid]
            c, st = h["civ"], w.stl(h["town"])
            if not self.alive(c):
                ev, ending = w.civ(c)["ending_event"], 5
            elif not w.standing(st):
                ev, ending = st["ruin_event"], 4
            elif st["owner_civ"] != c:
                ev, ending = st["owner_event"], 4
            elif w.owner[h["region"]][0] != c:
                ev, ending = w.owner[h["region"]][1], 4
            else:
                continue
            m.end_site(sid, ev, ending, year=w.events[ev - 1]["year"])
            del self.harbours[sid]
            self.log.append((w.year, "harbour-closed", sid, ending, ev))

    # --- 8
    def endings(self):
        w = self.w
        for oe in sorted(self.routes):
            r = self.routes[oe]
            b, p = r["builder"], r["partner"]
            fs, ts = w.stl(r["from"]), w.stl(r["to"])
            reason = ev = None
            if not self.alive(b):
                reason, ev = 2, w.civ(b)["ending_event"]
            elif p and not self.alive(p):
                reason, ev = 2, w.civ(p)["ending_event"]
            if reason is None:
                for s in (fs, ts):
                    if not w.standing(s):
                        reason, ev = 0, s["ruin_event"]
                        break
            if reason is None and r["way"] == 2:
                for hid in (r["h_from"], r["h_to"]):
                    if hid not in self.harbours:
                        reason, ev = 0, w.monsters.site(hid)["ending_event"]
                        break
            if reason is None:
                to_owner = p if r["motive"] in (1, 2) else b
                if fs["owner_civ"] != b:
                    reason, ev = 1, fs["owner_event"]
                elif ts["owner_civ"] != to_owner:
                    reason, ev = 1, ts["owner_event"]
            if reason is None and r["motive"] in (1, 2) and r["idle"] is not None and \
                    w.year - r["idle"][0] >= self.t["idle_years"]:
                reason, ev = 3, r["idle"][1]
            if reason is None:
                continue
            ch = b if self.alive(b) else (p if p and self.alive(p) else 0)
            if not self.budget(ch):
                continue
            nid = len(w.events) + 1
            causes = {oe} | ({ev} if ev and ev != oe and ev < nid else set())
            parts = (("builder", CIV, b),) + ((("partner", CIV, p),) if p else ()) + \
                (("from", SETTLEMENT, r["from"]), ("to", SETTLEMENT, r["to"]))
            e = self.append_charged(ch, "road_abandoned", region=fs["region"], settlement=r["from"], participants=parts,
                                    values=(reason, r["way"], w.year - r["year"], (r["from"] + w.year) % 3),
                                    causes=tuple(sorted(causes)))
            w.close_rel(r["key"], e)
            del self.routes[oe]
            if p:
                self.closed_now.add((min(b, p), max(b, p)))
            self.log.append((w.year, "abandoned", oe, reason, ev, e))

    def append_charged(self, ch, key, **kw):
        """Append with the quiet budget charged to ch (8's charged civilization) in place of the first participant."""
        w = self.w
        first = 0
        for (_role, typ, x) in kw.get("participants", ()):
            if typ == CIV:
                first = x
                break
        if w.quiet_used is None or first == ch:
            return w.append(key, **kw)
        # charge ch: the engine's writer charges the first civilization; move it
        before = w.quiet_used.get(first, 0)
        e = w.append(key, **kw)
        w.quiet_used[first] = before
        if before == 0:
            w.quiet_used.pop(first, None)
        w.quiet_used[ch] = w.quiet_used.get(ch, 0) + 1
        w.charged.add(ch)
        return e

    # --- 7.3
    def landfalls(self):
        w = self.w
        n = len(w.settlements)
        cand = sorted(set(self.waiting) | set(range(self.cursor + 1, n + 1)))
        self.cursor = n
        self.waiting = []
        for sid in cand:
            s = w.stl(sid)
            c = s["founder_civ"]
            if not c or not self.alive(c):
                continue
            L = self.landmass[s["region"]]
            if L == self.home(c) or (c, L) not in self.voyaged:
                continue
            if any(x["id"] != sid and x["founder_civ"] == c and self.landmass[x["region"]] == L
                   for x in w.settlements):
                continue
            if not self.budget(c):
                self.waiting.append(sid)
                continue
            v = self.voyaged[(c, L)]
            site = w.events[v - 1]["site_id"]
            peopled = 1 if any(self.holds_on(o, L) for o in w.avc() if o != c) else 0
            e = w.append("landfall", region=s["region"], settlement=sid,
                         participants=(("civilization", CIV, c), ("settlement", SETTLEMENT, sid), ("site", SITE, site)),
                         values=(L, peopled, (sid + w.year) % 3), causes=tuple(sorted({s["founding_event"], v})))
            self.log.append((w.year, "landfall", sid, c, L, e))

    # --- 9.1, 9.2
    def working(self):
        w = self.w
        W = {}
        oldest = {}
        for oe in sorted(self.routes):
            r = self.routes[oe]
            if r["motive"] not in (1, 2):
                continue
            x, y = r["builder"], r["partner"]
            ev = None
            if not self.trading(x, y):
                tb = self.last_trade_broken(x, y)
                ev = tb if (tb and tb > oe) or r["motive"] == 1 else oe
                if not ev:
                    ev = oe
            elif w.at_war(x, y):
                ev = self.war_event(x, y)
            elif r["way"] == 1:
                for g in r["path"]:
                    o = w.owner[g][0]
                    if o and o not in (x, y) and (w.at_war(o, x) or w.at_war(o, y)):
                        ev = w.owner[g][1]
                        break
            if ev is None:
                fs, ts = w.stl(r["from"]), w.stl(r["to"])
                if not (w.standing(fs) and w.standing(ts) and fs["owner_civ"] == x and ts["owner_civ"] == y):
                    ev = oe
                elif r["way"] == 2 and not (r["h_from"] in self.harbours and r["h_to"] in self.harbours):
                    ev = oe
            if ev is None:
                r["idle"] = None
                for s in (r["from"], r["to"]):
                    W[s] = W.get(s, 0) + 1
                    oldest.setdefault(s, oe)
            elif r["idle"] is None:
                r["idle"] = (w.year, ev)
        t = self.t
        self.e = {s: min(t["rich_max_permille"], t["rich_permille"] * n) for s, n in W.items()}
        self.cause = oldest

    def war_event(self, x, y):
        w = self.w
        for war in w.wars:
            if war["open"] and {war["a"], war["b"]} == {x, y}:
                return war["w"]
        for war in w.wars:   # a joined war row between them
            if not war["open"]:
                continue
            for q in war.get("allies", ()):
                if q.get("open") and {q.get("z"), war["a"] if q.get("side") == war["b"] else war["b"]} == {x, y}:
                    return q.get("event", war["w"])
        return 0

    # --- 7.1
    def quay(self, s):
        geo = self.w.geo
        lay = self.inp.peoples_layers()
        return rr.quay(self.N, lay["water"], s["y"] * self.N + s["x"], geo.t["port_radius"])

    def lanes(self, q):
        if q not in self.lanes_cache:
            lay = self.inp.peoples_layers()
            self.lanes_cache[q] = rr.lane_list(self.N, lay["water"], lay["region"], q, self.t["sail_cells"],
                                               self.coastal)
        return self.lanes_cache[q]

    def near_sea(self, s):
        geo = self.w.geo
        geo.layers()
        return (geo.near_sea[s["y"]] >> s["x"]) & 1

    def harbour_openings(self):
        w, t = self.w, self.t
        m = w.monsters
        for c in sorted(cv["id"] for cv in w.civs):
            if not self.avf(c):
                continue
            sp = self.rp(c, "sea_permille")
            if sp <= 0:
                continue
            if sum(1 for h in self.harbours.values() if h["civ"] == c) >= t["harbours_max"]:
                continue
            towns = [s for s in self.svis(c) if s["kind"] >= t["harbour_kind_min"] and s["id"] not in self.had_harbour
                     and w.owner[s["region"]][0] == c and self.near_sea(s)
                     and w.year - s["founded_year"] >= t.get("harbour_min_years", 0)]   # L-R14: last of the filter
            towns.sort(key=lambda s: (-s["population"], s["id"]))
            Hc = self.home(c)
            alone = not any(self.holds_on(o, Hc) for o in w.avc() if o != c)
            pick = None
            for s in towns:
                q = self.quay(s)
                if q < 0:
                    continue
                lam = self.lanes(q)
                Ls = self.landmass[s["region"]]
                other = any(self.landmass[C] != Ls for C, _r in lam)
                regs = {C for C, _r in lam}
                tev = 0
                for y in sorted(cv["id"] for cv in w.civs):
                    if y == c or not self.trading(c, y) or self.route_between(c, y):
                        continue
                    if any(h["civ"] == y and h["region"] in regs for h in self.harbours.values()):
                        tev = self.trade_event(c, y)
                        break
                mv = rr.harbour_motive(alone, other, tev)
                if mv is None:
                    continue
                pick = (s, q, lam, mv, tev)
                break
            if pick is None:
                continue
            s, q, lam, (motive, fkey), tev = pick
            factor = t[fkey] if fkey else 1000
            p = min(1000, t["harbour_permille"] * sp // 1000 * factor // 1000)
            if self.quiet():
                p = min(1000, p * w.years)
                if w.quiet_events_left(c) <= 0:
                    continue
            if not self.chance("hist.roads.harbour", c, s["id"], 0, p):
                continue
            sid = len(m.sites) + 1
            cause = tev if motive == 2 else max(s["founding_event"], w.owner[s["region"]][1])
            e = w.append("harbour_built", region=s["region"], settlement=s["id"],
                         participants=(("civilization", CIV, c), ("settlement", SETTLEMENT, s["id"]), ("site", SITE, sid)),
                         values=(motive, (sid + w.year) % 3), causes=(cause,))
            name = _p504().mine_name(t["harbour_forms"], sid, s["name"])
            m.sites.append(dict(id=sid, name=name, kind=rr.SITE_HARBOUR, region=s["region"], x=q % self.N,
                                y=q // self.N, settlement=s["id"], founder=c, monster=0, origin_year=w.year,
                                origin_event=e, ended_year=None, ending_event=0, ending=0, hostile=None))
            self.harbours[sid] = dict(id=sid, civ=c, town=s["id"], region=s["region"], quay=q, lanes=lam, event=e,
                                      new=True)
            self.had_harbour.add(s["id"])
            self.log.append((w.year, "harbour", sid, c, s["id"], motive))

    # --- 7.2
    def voyages(self):
        w, t = self.w, self.t
        for hid in sorted(self.harbours):
            h = self.harbours[hid]
            c = h["civ"]
            if not self.alive(c):
                continue
            Lh = self.landmass[h["region"]]
            done = {L for (cc, L) in self.voyaged if cc == c}
            cands = rr.voyage_candidates(h["lanes"], self.landmass, Lh, done)
            if h.get("new"):
                go = cands[:t["voyages_first"]]
            else:
                go = []
                if cands:
                    p = t["voyage_permille"] * self.rp(c, "sea_permille") // 1000
                    if self.quiet():
                        p = min(1000, p * w.years)
                    if self.chance("hist.roads.voyage", hid, cands[0][0], 0, p):
                        go = cands[:1]
            for L, Cs, reach in go:
                if not self.budget(c):
                    continue
                holders = [o for o in w.avc() if o != c and self.holds_on(o, L)]
                met = holders[:4]
                e = w.append("voyage", region=Cs, participants=(("civilization", CIV, c), ("site", SITE, hid),
                                                                ("settlement", SETTLEMENT, h["town"])) +
                             tuple(("met", CIV, o) for o in met),
                             values=(L, reach, 1 if met else 0, (hid + w.year) % 3), causes=(h["event"],))
                w.events[e - 1]["site_id"] = hid
                self.voyaged[(c, L)] = e
                self.log.append((w.year, "voyage", hid, c, L, e))
            h["new"] = False

    # --- 6.4
    def search(self, S, T, allowed):
        w = self.w
        owner = {r: w.owner[r][0] for r in w.geo.ids}
        return rr.search(self.border, owner, allowed, S, T, set(self.B), self.t, self.share_pm)

    def end_town(self, c, region):
        ss = [s for s in self.svis(c) if s["region"] == region]
        return min(ss, key=lambda s: (-s["population"], s["id"]))["id"] if ss else 0

    def build(self, motive, b, p, path, frm, to, cause):
        w, t = self.w, self.t
        pairs = list(zip(path, path[1:]))
        n_pass = sum(1 for u, v in pairs if (min(u, v), max(u, v)) not in self.B and
                     rr.border_class(self.border[(min(u, v), max(u, v))]) == "pass")
        if not self.budget(b, n_pass + 1):
            return False
        Y = w.year
        p143 = []
        lay = self.inp.peoples_layers()
        for u, v in pairs:
            k = (min(u, v), max(u, v))
            row = self.border[k]
            if k in self.B or rr.border_class(row) != "pass":
                continue
            pr = self.pass_row.get(row["pass_id"])
            if pr is None:   # a border whose pass has no row (the synthetic maps): capped 0, the smaller region
                pr, reg = dict(capped=0), k[0]
            else:
                col = lay["region"][pr["col_y"] * self.N + pr["col_x"]] if \
                    0 <= pr["col_x"] < self.N and 0 <= pr["col_y"] < self.N else 0
                reg = col if col in k else k[0]
            e = w.append("pass_improved", region=reg,
                         participants=(("builder", CIV, b), ("region", REGION, k[0]), ("region", REGION, k[1])),
                         values=(row["pass_id"], pr["capped"], (row["pass_id"] + Y) % 3), causes=(cause,))
            p143.append((k, e))
        bridges = passes = cuts = 0
        for u, v in pairs:
            k = (min(u, v), max(u, v))
            if k in self.B:
                continue
            arc = rr.build_arc(self.border[k], False, t, self.share_pm)
            if arc[1] == "bridge":
                bridges += 1
            elif arc[1] == "pass":
                passes += 1
            elif arc[1] == "cut":
                cuts += 1
        fs = w.stl(frm)
        parts = (("builder", CIV, b),) + ((("partner", CIV, p),) if p else ()) + \
            (("from", SETTLEMENT, frm), ("to", SETTLEMENT, to)) + tuple(("region", REGION, g) for g in path)
        e = w.append("road_built", region=fs["region"], settlement=frm, participants=parts,
                     values=(motive, len(pairs), bridges, passes, cuts, rr.works_of(cuts, passes, bridges), (frm + Y) % 3,
                             rr.road_opener(motive, (frm + Y) % 3, self.rp(b, "gate_defense_permille") > 0)),
                     causes=tuple(sorted({cause} | {x for _k, x in p143})))
        pe143 = dict(p143)
        for u, v in pairs:
            k = (min(u, v), max(u, v))
            if k not in self.B:
                self.B[k] = pe143.get(k, e)
        key = (SETTLEMENT, frm, SETTLEMENT, to, "road")
        w.open_rel(key, e)
        self.routes[e] = dict(way=1, motive=motive, builder=b, partner=p, frm=frm, **{"from": frm}, to=to,
                              path=list(path), year=Y, key=key, idle=((Y, e) if motive == 2 else None))
        self.built_now.add(b)
        if motive in (1, 2):
            self.credit(b, p, e)
        self.log.append((Y, "road", e, motive, b, p, tuple(path)))
        return True

    def credit(self, b, p, e):
        w = self.w
        rel = w.race_relations
        ra, rb = w.race_c(b), w.race_c(p)
        if rel is None or ra == rb:
            return
        rel.credit(ra, rb, self.t["road_memory"], e)

    def land_road(self, motive, b, p, cause, S=None, T=None, allowed=None, far=None):
        w = self.w
        if S is None:
            S = {s["region"] for s in self.svis(b)}
            T = {s["region"] for s in self.svis(p)}
            allowed = {0, b, p}
        res = self.search(S, T, allowed)
        if res["refused"]:
            return None
        path = res["path"]
        frm = w.civ(b)["capital"] if motive == 3 else self.end_town(b, path[0])
        to = far if motive == 3 else self.end_town(p, path[-1])
        return path, frm, to

    # --- 6.2, 7.4
    def keener(self, x, y):
        rx, ry = self.rp(x, "road_permille"), self.rp(y, "road_permille")
        return (x, y) if (rx, -x) >= (ry, -y) else (y, x)

    def can_build(self, c):
        return c not in self.built_now and self.open_roads(c) < self.t["roads_max"]

    def trade_roads(self):
        w, t = self.w, self.t
        pairs = sorted((k[1], k[3]) for k in w.relations if k[4] == "trade" and k[0] == CIV)
        for x, y in pairs:
            if not (self.avf(x) and self.avf(y)):
                continue
            if self.d(x, y) < t["road_min_disposition"] or self.band(x, y) < 1 or w.at_war(x, y):
                continue
            if self.route_between(x, y) or (x, y) in self.closed_now:
                continue
            b, p = self.keener(x, y)
            if not self.can_build(b) or self.open_roads(p) >= t["roads_max"]:
                continue
            wr = rr.warmth(self.d(x, y), t["road_min_disposition"], t["road_full_disposition"])
            pr = rr.trade_p(t, self.rp(b, "road_permille"), wr, self.L())
            if pr <= 0:
                continue
            if self.quiet() and w.quiet_events_left(b) <= 0:
                continue
            if not self.chance("hist.roads.build", x, y, 1, pr):
                continue
            cause = self.trade_event(x, y)
            got = self.land_road(1, b, p, cause)
            if got is not None:
                self.build(1, b, p, got[0], got[1], got[2], cause)
                continue
            self.sea_route(b, p, cause)

    def sea_route(self, b, p, cause):
        w = self.w
        mine = sorted(h for h in self.harbours if self.harbours[h]["civ"] == b)
        theirs = sorted(h for h in self.harbours if self.harbours[h]["civ"] == p)
        for hb in mine:
            reach = dict(self.harbours[hb]["lanes"])
            hp = next((h for h in theirs if self.harbours[h]["region"] in reach), None)
            if hp is None:
                continue
            if not self.budget(b):
                return
            Hb, Hp = self.harbours[hb], self.harbours[hp]
            e = w.append("sea_route_opened", region=Hb["region"], settlement=Hb["town"],
                         participants=(("builder", CIV, b), ("partner", CIV, p), ("from", SETTLEMENT, Hb["town"]),
                                       ("to", SETTLEMENT, Hp["town"]), ("site", SITE, hb), ("site", SITE, hp)),
                         values=(reach[Hp["region"]], (hb + w.year) % 3),
                         causes=tuple(sorted({cause, Hb["event"], Hp["event"]})))
            key = (SITE, hb, SITE, hp, "sea_route")
            w.open_rel(key, e)
            self.routes[e] = dict(way=2, motive=1, builder=b, partner=p, **{"from": Hb["town"]}, to=Hp["town"],
                                  h_from=hb, h_to=hp, path=[], year=w.year, key=key, idle=None, sea=True)
            self.credit(b, p, e)
            self.log.append((w.year, "sea-route", e, b, p, hb, hp))
            return

    # --- 6.3
    def opening_roads(self):
        w, t = self.w, self.t
        civs = sorted(cv["id"] for cv in w.civs)
        th = w.alliances.t["trade_hops"] if w.alliances is not None else -1
        for x in civs:
            if not self.avf(x) or self.rp(x, "road_permille") <= 0 or not self.can_build(x):
                continue
            for y in civs:
                if y == x or not self.avf(y) or self.open_roads(y) >= t["roads_max"]:
                    continue
                if not self.met(x, y) or self.d(x, y) < t["road_min_disposition"] or self.band(x, y) < 1:
                    continue
                if self.lately_at_war(x, y) or self.trading(x, y) or self.route_between(x, y):
                    continue
                if (min(x, y), max(x, y)) in self.closed_now:
                    continue
                h = self.hops_between(x, y)
                if h is not None and h <= th:
                    continue
                wr = rr.warmth(self.d(x, y), t["road_min_disposition"], t["road_full_disposition"])
                pr = rr.opening_p(t, self.rp(x, "road_permille"), wr, self.L())
                if self.quiet() and w.quiet_events_left(x) <= 0:
                    continue
                if not self.chance("hist.roads.build", x, y, 2, pr):
                    continue
                cause = self.opening_cause(x, y)
                got = self.land_road(2, x, y, cause)
                if got is not None and self.build(2, x, y, got[0], got[1], got[2], cause):
                    break

    def opening_cause(self, x, y):
        w = self.w
        rx, ry = w.race_c(x), w.race_c(y)
        if rx == ry or w.race_relations is None:
            return max(w.civ(x)["founding_event"], w.civ(y)["founding_event"])
        return w.race_relations.pair(rx, ry)["met_event"]

    # --- 6.5
    def realm_roads(self):
        w, t = self.w, self.t
        for c in sorted(cv["id"] for cv in w.civs):
            if not self.avf(c) or self.rp(c, "road_permille") <= 0 or not w.civ(c)["capital"]:
                continue
            if not self.can_build(c) or self.open_realm_roads(c) >= t["realm_roads_max"]:
                continue
            cap = w.civ(c)["capital"]
            cr = w.stl(cap)["region"]
            tos = {r["to"] for r in self.routes.values() if r["way"] == 1 and r["builder"] == c}
            hops = w.geo.hops(cr)
            best = None
            for s in self.svis(c):
                if s["id"] == cap or s["id"] in tos:
                    continue
                hd = hops.get(s["region"])
                key = (-(10 ** 9 if hd is None else hd), -s["population"], s["id"])
                if best is None or key < best[0]:
                    best = (key, s, hd)
            if best is None:
                continue
            _k, u, hd = best
            if hd is not None and hd <= t["realm_road_hops"]:
                continue
            pr = rr.realm_p(t, self.rp(c, "road_permille"), self.L())
            if self.quiet() and w.quiet_events_left(c) <= 0:
                continue
            if not self.chance("hist.roads.build", c, u["id"], 3, pr):
                continue
            cause = max(u["founding_event"], w.owner[u["region"]][1])
            got = self.land_road(3, c, 0, cause, S={cr}, T={u["region"]}, allowed={0, c}, far=u["id"])
            if got is not None:
                self.build(3, c, 0, got[0], got[1], got[2], cause)

    # --- 6.6
    def pass_roads(self):
        w, t = self.w, self.t
        for c in sorted(cv["id"] for cv in w.civs):
            if not self.avf(c) or self.rp(c, "road_permille") <= 0 or not self.can_build(c):
                continue
            held_towns = {s["region"] for s in self.svis(c)}
            pick = None
            for k in sorted(self.border):
                row = self.border[k]
                if rr.border_class(row) != "pass" or k in self.B:
                    continue
                a, b = k
                if w.owner[a][0] == c and w.owner[b][0] == c and a in held_towns and b in held_towns:
                    pick = k
                    break
            if pick is None:
                continue
            pid = self.border[pick]["pass_id"]
            pr = rr.pass_p(t, self.rp(c, "road_permille"), self.L())
            if self.quiet() and w.quiet_events_left(c) <= 0:
                continue
            if not self.chance("hist.roads.build", c, pid, 4, pr):
                continue
            a, b = pick
            cause = max(w.owner[a][1], w.owner[b][1])
            self.build(4, c, 0, [a, b], self.end_town(c, a), self.end_town(c, b), cause)

    # --- 5.2
    def rebuild(self):
        w, t = self.w, self.t
        edges = []
        for k, row in self.border.items():
            a, b = k
            if k in self.B:
                edges.append((a, b, t["road_cost"], rr.EDGE_BORDER, self.B[k]))
                continue
            c = rr.base_cost(row, dict(pass_cost=w.t["pass_cost"], river_cost=w.t["river_cost"],
                                       river_border_share_permille=self.share_pm))
            if c is not None:
                edges.append((a, b, c, rr.EDGE_BORDER, 0))
        for oe, r in self.routes.items():
            if r["way"] == 1:
                if r["path"][0] != r["path"][-1]:
                    edges.append((r["path"][0], r["path"][-1], t["road_cost"], rr.EDGE_ROAD, oe))
            else:
                ra, rb = self.harbours[r["h_from"]]["region"], self.harbours[r["h_to"]]["region"]
                if ra != rb:
                    edges.append((ra, rb, t["sea_cost"], rr.EDGE_SEA_ROUTE, oe))
        for hid, h in self.harbours.items():
            Lh = self.landmass[h["region"]]
            for C, _reach in h["lanes"]:
                L = self.landmass[C]
                if L != Lh and (h["civ"], L) in self.voyaged:
                    edges.append((h["region"], C, t["sea_cost"], rr.EDGE_LANE, self.voyaged[(h["civ"], L)]))
        g = rr.merge_graph(edges)
        new = {r: [(v, c) for v, c, _k, _e in g.get(r, [])] for r in w.geo.ids}
        self.edges = {(u, v): (k, e) for u, lst in g.items() for v, _c, k, e in lst}
        if new != w.geo.nb:
            w.geo.nb = new
            w.geo._hops = {}
            w._fcache = {}

    # --- RoadsView
    def edge(self, u, v):
        return self.edges.get((u, v), (0, 0))

    def enrich(self, s):
        return self.e.get(s, 0)

    def crossing_voyage(self, ra, rb):
        La, Lb = self.landmass[ra], self.landmass[rb]
        w = self.w
        best = None
        for (c, L), e in self.voyaged.items():
            hid = w.events[e - 1]["site_id"]
            Lh = self.landmass[w.monsters.site(hid)["region"]]
            if {Lh, L} == {La, Lb} and (best is None or e < best):
                best = e
        if best is not None:
            return best
        for (c, L), e in self.voyaged.items():
            if L in (La, Lb) and (best is None or e < best):
                best = e
        return best or 0


def _p504():
    import p5_04_alliances_reference as p504
    return p504


# ---------------------------------------------------------------------------
# The chain's amendments (installed once; active while ON)
# ---------------------------------------------------------------------------

_SHIPPED = None


def shipped_data():
    """(history.roads, race fields) of the checkout's game/data, read once."""
    global _SHIPPED
    if _SHIPPED is None:
        _SHIPPED = rr.data_tuning(os.path.join(rr.REPO, "game", "data"))
    return _SHIPPED


def install():
    global INSTALLED
    if INSTALLED:
        return
    INSTALLED = True
    pcr = _pcr()
    pp = __import__("p3_peoples_reference")
    W = pcr.World
    orig_init = W.__init__

    def __init__(self, dat, inp, cat, extra_draw=False, conflict=True):
        orig_init(self, dat, inp, cat, extra_draw, conflict)
        self.roads = None
        rd = getattr(dat, "roads_data", None) or DATA or ROOT_DATA
        if ON and conflict and rd is None:   # round two: a served chain whose data root predates the roads (an older
            rd = shipped_data()              # stage's fixture tuning over the shipped root) runs the shipped roads
        if ON and conflict and rd is not None and rd[0] is not None and getattr(inp, "road_extra", None) is not None:
            self.roads = Roads(self, inp, rd[0], rd[1])
    W.__init__ = __init__

    pe_ = __import__("p3_engine_reference")
    if not getattr(pe_.World, "_p602_append", None):
        orig_append = pe_.World.append

        def append(self, kind_key, *a, **kw):
            # a world without the roads subsystem (no geography rows for it) under the 0.44.0 catalogue: its battles
            # carry landing 0 and gate 0 (sparse, L-R8), as conflict writes them with no built way
            k = self.cat_by_key.get(kind_key)
            v = tuple(kw.get("values", ()))
            if k is not None and kind_key in ("battle", "allied_battle", "battle_led") and \
                    len(v) + 2 == len(k["values"]) and k["values"][-2:] == ["landing", "gate"]:
                kw["values"] = v + (0, 0)
            return orig_append(self, kind_key, *a, **kw)
        pe_.World.append = append
        pe_.World._p602_append = orig_append

    if not getattr(pp.Inputs, "_p602_init", None):
        orig_inp = pp.Inputs.__init__

        def inp_init(self, seed, map_size, params, regions, races, race_biomes, cultures, gods, ages, borders,
                     region_biomes, biomes, layers):
            orig_inp(self, seed, map_size, params, regions, races, race_biomes, cultures, gods, ages, borders,
                     region_biomes, biomes, layers)
            # round two: inputs built without a world file (the synthetic and stress geographies) carry the road
            # rows the C++ harness gives HistoryInputs: one landmass, the regions' coast cells and seeds, the
            # borders as given (low_dm 0 when absent) and no pass rows; inputs_for replaces them from the file
            self.road_extra = synthetic_road_extra(regions, borders)
        pp.Inputs.__init__ = inp_init
        pp.Inputs._p602_init = orig_inp

    orig_found = pp.World.foundings

    def foundings(self, quiet):
        orig_found(self, quiet)
        r = getattr(self, "roads", None)
        if r is not None:
            r.run(quiet)
    W.foundings = foundings

    orig_t6 = W.c_t6

    def c_t6(self):
        r = getattr(self, "roads", None)
        if r is not None and self.year == self.inp.params["span"] - 1:
            r.run_t6()
        return orig_t6(self)
    W.c_t6 = c_t6

    orig_shares = pp.World.shares

    def shares(self):
        out = orig_shares(self)
        r = getattr(self, "roads", None)
        if r is not None and r.e:
            for sid in out:
                e = r.e.get(sid, 0)
                if e:
                    out[sid] = out[sid] * (1000 + e) // 1000
        return out
    W.shares = shares

    orig_kc = pp.World.kind_changes

    def kind_changes(self):
        r = getattr(self, "roads", None)
        if r is None or not r.e:
            return orig_kc(self)
        orig_append = self.append

        def append(key, **kw):
            if key in ("became_village", "became_town", "became_city"):
                sid = kw.get("settlement")
                if r.e.get(sid, 0) > 0 and r.cause.get(sid):
                    kw["causes"] = tuple(sorted(set(kw.get("causes", ())) | {r.cause[sid]}))
            return orig_append(key, **kw)
        self.append = append
        try:
            return orig_kc(self)
        finally:
            del self.append
    W.kind_changes = kind_changes

    orig_def = W.defence

    def defence(self, r, r_from, y):
        rd = getattr(self, "roads", None)
        if rd is None:
            return orig_def(self, r, r_from, y)
        return defence_044(self, r, r_from, y)
    W.defence = defence

    orig_fight = W.fight

    def fight(self, war):
        if getattr(self, "roads", None) is None:
            return orig_fight(self, war)
        return fight_044(self, war)
    W.fight = fight

    orig_fall = W.fall

    def fall(self, war, t_s, x, y, r, siege_e):
        if getattr(self, "roads", None) is None:
            return orig_fall(self, war, t_s, x, y, r, siege_e)
        return fall_044(self, war, t_s, x, y, r, siege_e)
    W.fall = fall

    p503 = __import__("p5_03_relations_reference")
    for cls in {type(x) for x in ()} | set(_relations_classes(p503)):
        if hasattr(cls, "meetings_025") and not getattr(cls, "_p602", False):
            om = cls.meetings_025

            def meetings_025(self, quiet, _om=om):
                rd = getattr(self.w, "roads", None)
                if rd is None:
                    return _om(self, quiet)
                return meetings_044(self, quiet)
            cls.meetings_025 = meetings_025
            cls._p602 = True

    # L-R15: a reason-2 trade_broken cites the latest road_abandoned touching the pair above the pair's watermark
    p504 = _p504()
    if not getattr(p504.Alliances, "_p602_trade", False):
        p504.Alliances._p602_trade = True
        orig_tb = p504.Alliances.trade_breaks

        def trade_breaks(self):
            if not ON:
                return orig_tb(self)
            return trade_breaks_044(self)
        p504.Alliances.trade_breaks = trade_breaks

    # sparse rows (L-R8): the zero values of landing and gate are not written
    pe = _pe()
    pe.SPARSE_ZERO = {(22, 4), (22, 5), (71, 5), (71, 6), (85, 5), (85, 6)}

    orig_inputs = pcr.inputs_for

    def inputs_for(dat, conn, p, seed, size):
        inp, chron = orig_inputs(dat, conn, p, seed, size)
        if ON:
            inp.road_extra = road_extra(conn)
        return inp, chron
    pcr.inputs_for = inputs_for


def trade_breaks_044(self):
    """P5-04 6.8 with L-R15: the watermark of a trade is the last event id at the latest trade_breaks pass that found
    the pair with no reason to break (its trade_opened at the opening); a reason-2 break adds the road_abandoned of
    largest id above it whose builder or partner is either side, when there is one. A break that waits for the quiet
    budget keeps the old watermark."""
    p504 = _p504()
    w, t = self.w, self.t
    for k in sorted(self.trades):
        if k not in self.trades or self.inert(k):
            continue
        tr = self.trades[k]
        if self.d(k[0], k[1]) < t["trade_min_disposition"] - t["trade_break_margin"]:
            reason = 1
        elif p504.trade_out_of_reach(self.hops(k[0], k[1]), t["trade_hops"]):
            reason = 2
        else:
            tr["seen"] = len(w.events)
            continue
        if not self.budget(k[0]):
            continue
        causes = [tr["event"]]
        if reason == 2:
            r = road_end_cause(w, k, tr.get("seen", tr["event"]))
            if r:
                causes.append(r)
        e = w.append("trade_broken", participants=(("partner_a", CIV, k[0]), ("partner_b", CIV, k[1])),
                     values=(reason,), causes=tuple(sorted(set(causes))))
        self.close_trade(k, e)


def road_end_cause(w, k, after):
    """L-R15: the road_abandoned of largest id above `after` with builder or partner in the pair k; 0 none."""
    for e in range(len(w.events), after, -1):
        ev = w.events[e - 1]
        if ev["key"] != "road_abandoned":
            continue
        who = {x for (_i, rs, _t, x) in ev["participants"] if rs in (1, 2)}
        if who & set(k):
            return e
    return 0


def _relations_classes(mod):
    out = []
    for name in dir(mod):
        obj = getattr(mod, name)
        if isinstance(obj, type) and hasattr(obj, "meetings_025"):
            out.append(obj)
    return out


# ---------------------------------------------------------------------------
# Conflict at 0.44.0 (9.4, 9.7): copies of p3_conflict_reference's defence, fight and fall with the amendments
# ---------------------------------------------------------------------------

def defence_044(self, r, r_from, y):
    pcr = _pcr()
    FLAGS = pcr.FLAGS
    t = self.ct
    d = 1000 + t["terrain_defense"] * self.cover(r) // 1000
    pass_id = 0
    if r_from != r:
        kind, _ev = self.roads.edge(r_from, r)
        if kind in (rr.EDGE_SEA_ROUTE, rr.EDGE_LANE):
            d += self.roads.t["landing_defense"]
        else:
            b = self.border.get((min(r, r_from), max(r, r_from)))
            if b is not None:
                if b["walk_pairs"] == 0 and b["pass_id"] > 0:
                    d += t["pass_defense"]
                    pass_id = b["pass_id"]
                if self.large_river(b):
                    d += t["river_defense"]
    if any(s["region"] == r and s["kind"] == pcr.FORTRESS for s in self.svis(y)):
        d += t["fort_defense"]
    if FLAGS["home"]:
        ry = self.race_c(y)
        d += self.pd.race[ry]["home"] * max(0, self.bterm(r, ry)) // 1000
    return d, pass_id


def over_built_way(self, x, y, r, r_from):
    """9.7 conditions 1 to 3."""
    rd = self.roads
    if r_from == r:
        return False
    kind, ev = rd.edge(r_from, r)
    if kind == rr.EDGE_ROAD:
        pass
    elif kind == rr.EDGE_BORDER and ev > 0:
        b = rd.border.get((min(r, r_from), max(r, r_from)))
        if b is None or rr.border_class(b) != "closed":
            return False
    else:
        return False
    h = self.pair_hops(x, y)
    adj = {u: [v for v, _c in lst] for u, lst in rd.base.items()}
    return r not in rr.reach_within(adj, self.presence(x), h)


def fight_044(self, war):
    pcr = _pcr()
    pe = _pe()
    FLAGS = pcr.FLAGS
    CIV_, FIGURE = pcr.CIV, pe.FIGURE
    chance_pm = pcr.chance_pm
    t = self.ct
    rd = self.roads
    x = war["init"]
    y = war["b"] if x == war["a"] else war["a"]
    fr = self.front(x, y)
    if not fr:
        x, y = y, x
        fr = self.front(x, y)
    war["no_front"] = not fr
    if not fr:
        return
    ent = None
    if x == war["a"]:
        for e in fr:
            if e[0] == war["goal"]:
                ent = e
    if ent is None:
        ent = min(fr, key=lambda e: self.target_key(x, e))
    r, _cost, r_from = ent
    w = war["w"]
    if FLAGS["search"] and not (FLAGS["search_battle"] and r in war["fought"]) and \
            self.conceal_search(war, x, y, r):
        return
    if not chance_pm(self.draw("hist.conflict.battle", w, 0, 0), t["battle_permille"]):
        return
    allied = self.alliances is not None and any(q["open"] for q in war["allies"])
    if allied:
        A, fx = self.side_forces(war, x, r)
        D, fy = self.side_forces(war, y, r)
    elif FLAGS["levies"]:
        A = self.local_force(x, r) // self.open_wars_of(x)
        D = self.local_force(y, r) // self.open_wars_of(y)
    else:
        A = self.force(x) // self.wars_of(x)
        D = self.force(y) // self.wars_of(y)
    dv, pass_id = self.defence(r, r_from, y)
    # 9.4, 9.7: the edge, the landing, the approach over a built way and the gate
    ekind, eev = rd.edge(r_from, r) if r_from != r else (0, 0)
    landing = 1 if ekind in (rr.EDGE_SEA_ROUTE, rr.EDGE_LANE) else 0
    over = over_built_way(self, x, y, r, r_from)
    G = rd.rf.get(self.race_c(y), {}).get("gate_defense_permille", 0) if over else 0
    gate_b = over and G > 0
    floor = rd.t["gate_floor_permille"]

    def gated(pfun):
        if not gate_b:
            return pfun(dv)
        return max(pfun(dv + G), min(pfun(dv), floor))
    gx = gy = None
    if self.figures is not None:
        gx, gy = self.figures.general_of(w, x), self.figures.general_of(w, y)
    ov = getattr(self, "order_view", None)
    if ov is not None:
        import fa_04_orders_reference as f04a
        led = gx is not None and (gx[0] or gy[0])
        av = self.artifacts
        skx, sky = (gx[1], gy[1]) if led else (0, 0)
        bx = av.battle_permille(gx[0]) if led and av is not None and gx[0] else 0
        by = av.battle_permille(gy[0]) if led and av is not None and gy[0] else 0
        lx, ly = ov.battle_terms(x, r), ov.battle_terms(y, r)
        smax = ov.side_battle_max()
        Tx = f04a.side_term(smax, [q["strength"] for q in lx])
        Ty = f04a.side_term(smax, [q["strength"] for q in ly])

        def pf(mx, my):
            return gated(lambda d_: f04a.win_p(A, D, d_, mx, my))
        p = pf(f04a.multiplier(skx, bx, Tx), f04a.multiplier(sky, by, Ty))
    elif gx is not None and (gx[0] or gy[0]):
        av = self.artifacts
        bx = av.battle_permille(gx[0]) if av is not None and gx[0] else 0
        by = av.battle_permille(gy[0]) if av is not None and gy[0] else 0

        def led_p(d_):
            A1 = A * (1000 + gx[1] + bx) // 1000
            D2 = D * d_ // 1000 * (1000 + gy[1] + by) // 1000
            return A1 * 1000 // (A1 + D2) if A1 + D2 > 0 else 500
        p = gated(led_p)
    else:
        p = gated(lambda d_: self.battle_p(A, D, d_))
    u_win = self.draw("hist.conflict.battle_win", w, 0, 0)
    xwin = chance_pm(u_win, p)
    W, L, FW, FL = (x, y, A, D) if xwin else (y, x, D, A)
    arms_c = self.arms_cause(W)
    bcauses = tuple(sorted({w, arms_c})) if arms_c else (w,)
    if arms_c:
        self.cited_arms.add(arms_c)
    if FLAGS["p511"] and getattr(self, "pantheon", None) is not None:
        acts = {self.pantheon.force_act(W, self.year, True), self.pantheon.force_act(L, self.year, False)} - {0}
        bcauses = tuple(sorted(set(bcauses) | acts))
    if eev > 0:   # 9.4: the battle cites its edge's event
        bcauses = tuple(sorted(set(bcauses) | {eev}))
    dead_w, dead_l = self.battle_tolls(FW, FL, w)
    if FLAGS["p511a"] and self.artifacts is not None and gx is not None:
        e_b, dead_l = __import__("p5_11a_followups_reference").butcher_toll(self, (gx if xwin else gy)[0],
                                                                           dead_l, FL)
        if e_b:
            bcauses = tuple(sorted(set(bcauses) | {e_b}))
    if ov is not None:
        if xwin:
            dec = Tx > 0 and not chance_pm(u_win, pf(f04a.multiplier(skx, bx, 0), f04a.multiplier(sky, by, Ty)))
        else:
            dec = Ty > 0 and chance_pm(u_win, pf(f04a.multiplier(skx, bx, Tx), f04a.multiplier(sky, by, 0)))
        lw, ll = (lx, ly) if xwin else (ly, lx)
        if lw:
            bcauses = tuple(sorted(set(bcauses) | {q["service_event"] for q in lw}))
    some_ally = allied and (any(f > 0 for _z, f in fx[1]) or any(f > 0 for _z, f in fy[1]))
    if "ordered" in self.cat_by_key["battle"]["values"]:
        ow = sorted(q["order"] for q in lw) if ov is not None else []
        po, vo = tuple(("order", pe.FACTION, o) for o in ow), (1 if ow else 0,)
    else:
        po, vo = (), ()
    gate = rr.gate_value(over, G, not xwin, r, self.year)
    vg = (landing, gate)
    if gx is not None and (gx[0] or gy[0]):
        fw, fl = ((fx, fy) if xwin else (fy, fx)) if allied else ((0, []), (0, []))
        gw, gl = (gx, gy) if xwin else (gy, gx)
        if self.artifacts is not None and gw[0] and self.artifacts.battle_artifact(gw[0]):
            bcauses = tuple(sorted(set(bcauses) | {self.artifacts.battle_artifact(gw[0])}))
        e = self.append("battle_led", region=r,
                        participants=(("winner", CIV_, W), ("loser", CIV_, L)) +
                        tuple(("winner_ally", CIV_, z) for z, f in fw[1] if f > 0) +
                        tuple(("loser_ally", CIV_, z) for z, f in fl[1] if f > 0) +
                        ((("winner_general", FIGURE, gw[0]),) if gw[0] else ()) +
                        ((("loser_general", FIGURE, gl[0]),) if gl[0] else ()) + po,
                        values=(dead_w, dead_l, pass_id) + vo + vg, causes=bcauses)
        if some_ally:
            self.allied_casualties(W, dead_w, fw, e, war)
            self.allied_casualties(L, dead_l, fl, e, war)
    elif some_ally:
        fw, fl = (fx, fy) if xwin else (fy, fx)
        e = self.append("allied_battle", region=r,
                        participants=(("winner", CIV_, W), ("loser", CIV_, L)) +
                        tuple(("winner_ally", CIV_, z) for z, f in fw[1] if f > 0) +
                        tuple(("loser_ally", CIV_, z) for z, f in fl[1] if f > 0) + po,
                        values=(dead_w, dead_l, pass_id) + vo + vg, causes=bcauses)
        self.allied_casualties(W, dead_w, fw, e, war)
        self.allied_casualties(L, dead_l, fl, e, war)
    elif pass_id:
        e = self.append("battle_at_pass", region=r, participants=(("winner", CIV_, W), ("loser", CIV_, L)) + po,
                        values=(dead_w, dead_l, pass_id) + vo, causes=bcauses)
    else:
        e = self.append("battle", region=r, participants=(("winner", CIV_, W), ("loser", CIV_, L)) + po,
                        values=(dead_w, dead_l) + vo + vg, causes=bcauses)
    if not some_ally:
        self.casualties(W, dead_w, e, war)
        self.casualties(L, dead_l, e, war)
    if ov is not None:
        wars_c = [c for c in self.events[e - 1]["causes"] if self.events[c - 1]["key"] == "war_declared"]
        wid = min(wars_c) if wars_c else 0
        for side, civ, enemy, won in ((lw, W, L, True), (ll, L, W, False)):
            for q in side:
                self.order_parts.append(dict(battle=e, war=wid, civ=civ, enemy=enemy, order=q["order"],
                                             strength=q["strength"], at_seat=q["at_seat"], won=won,
                                             decisive=won and dec))
    war["fought"].add(r)
    war["won"][W] += 1
    war["battles"] += 1
    war["last"] = e
    war["init"] = W
    war["last_battle_winner"] = W
    if not xwin:
        return
    ss = [s for s in self.svis_seen(y) if s["region"] == r]
    if not ss:
        return
    ts = min(ss, key=lambda s: (-s["population"], s["id"]))
    G0 = self.garrison(ts, y)
    A2 = max(0, A - dead_w)
    if gate_b:   # 9.7: the siege after a gate battle won by x
        gg = G0 * (1000 + G) // 1000
        ps = max(self.siege_p(A2, gg), min(self.siege_p(A2, G0), floor))
    else:
        ps = self.siege_p(A2, G0)
    fell = chance_pm(self.draw("hist.conflict.siege", w, ts["id"], 0), ps)
    flight = None
    dest = None
    if t["last_refuge"] == 1 and fell:
        race = self.race_c(y)
        alive_same = [c["id"] for c in self.civs if c["ended_year"] is None and c["race"] == race]
        if alive_same == [y] and [s["id"] for s in self.standing_of(y)] == [ts["id"]]:
            if FLAGS["flight"] and t["refuge_flight"] == 1:
                dest = self.flight_destination(x, y, ts)
                if dest is None:
                    self.guard_no_dest += 1
                else:
                    left = ts["population"] - ts["population"] * t["sack_toll_permille"] // 1000
                    n = min(left, 2 * self.geo.capacity(dest[0], race))
                    if n >= self.t["abandon_min"]:
                        flight = dest
                    else:
                        self.guard_too_few += 1
            if flight is None:
                fell = False
                self.refuge_saves += 1
                if FLAGS["held"]:
                    reason = 1 if dest is None else 2
                    eh = self.append("refuge_held", region=r, settlement=ts["id"],
                                     participants=(("attacker", CIV_, x), ("defender", CIV_, y)), values=(reason,),
                                     causes=(e,))
                    war["last"] = eh
                    self.held_log.append((eh, ts["id"], reason))
                    return
    es = self.append("siege", region=r, settlement=ts["id"], participants=(("attacker", CIV_, x),
                                                                           ("defender", CIV_, y)),
                     values=(1 if fell else 0,), causes=(e,))
    war["last"] = es
    if flight is not None:
        self.flee(war, ts, x, y, r, es, flight)
    elif fell:
        self._gate_sack = G if gate_b else 0
        try:
            self.fall(war, ts, x, y, r, es)
        finally:
            self._gate_sack = 0


def fall_044(self, war, t_s, x, y, r, siege_e):
    pcr = _pcr()
    FLAGS = pcr.FLAGS
    CIV_ = pcr.CIV
    chance_pm = pcr.chance_pm
    t = self.ct
    war.setdefault("taken_pop", {war["a"]: 0, war["b"]: 0})[x] += t_s["population"]
    e_g = 0
    if self.artifacts is not None and self.figures is not None:
        g = self.figures.general_of(war["w"], x)[0]
        e_g = self.artifacts.bearer_corruption(g) if g else 0
    e_r = 0
    if FLAGS["p511a"] and self.artifacts is not None and self.figures is not None:
        e_r, ruler_term = __import__("p5_11a_followups_reference").sack_term(self, x)
    else:
        ruler_term = 0
    sack_p = min(1000, t["sack_base"] + self.hostility(x, y) * t["sack_hostility"] // 1000 +
                 (self.artifacts.t["corrupt_sack_permille"] if e_g else 0) + ruler_term)
    G = getattr(self, "_gate_sack", 0)
    if G > 0:   # 9.7: the sack after a siege that followed a gate battle
        sg = sack_p * 1000 // (1000 + G)
        sack_p = max(sg, min(sack_p, self.roads.t["gate_floor_permille"]))
    capital = self.civ(y)["capital"] == t_s["id"]
    if chance_pm(self.draw("hist.conflict.sack", war["w"], t_s["id"], 0), sack_p):
        if "plunder" in war:
            war["plunder"][x] += t_s["population"]
        dead = t_s["population"] * t["sack_toll_permille"] // 1000
        t_s["population"] -= dead
        e = self.append("sacked", region=r, settlement=t_s["id"],
                        participants=(("attacker", CIV_, x), ("defender", CIV_, y)),
                        values=(dead, t_s["population"]),
                        causes=tuple(sorted({siege_e} | ({e_g} if e_g else set()) | ({e_r} if e_r else set()))),
                        salience=(t["capital_sacked_salience"] if capital else None))
        if not self.standing(t_s) or t_s["owner_civ"] == 0:
            pcr.fatal("history: conflict: ruin of settlement %d, which is not standing" % t_s["id"])
        self.ruin(t_s["id"], e)
        self.version += 1
        war["sacked"] += 1
        self.wrong(y, x, r)
    else:
        dead = t_s["population"] * t["capture_toll_permille"] // 1000
        t_s["population"] -= dead
        excess = max(0, t_s["population"] - 2 * self.geo.capacity(r, self.race_c(x)))
        e = self.append("settlement_captured", region=r, settlement=t_s["id"],
                        participants=(("attacker", CIV_, x), ("defender", CIV_, y)), values=(dead, excess),
                        causes=(siege_e,), salience=(t["capital_captured_salience"] if capital else None))
        t_s["population"] -= excess
        self.refugees(y, t_s, excess, e)
        t_s["owner_civ"] = x
        t_s["owner_event"] = e
        self.version += 1
        if self.owner[r][0] == y and not any(s["region"] == r for s in self.standing_of(y)):
            self.set_owner(r, x, e)
        if capital and self.standing_of(y):
            self.move_capital(y, e)
        war["captured"] += 1
        self.wrong(y, x, r)
    war["taken"][x] += 1
    self.add_grudge(x, y, t["capture_grudge"])
    war["last"] = e
    if not self.standing_of(y):
        self.conquer(y, x, e, r)


def meetings_044(self, quiet):
    """P5-03 6.2.4 with P5-03a 4.2 and P6-02 9.5: an open meeting across water cites its voyage."""
    from p5_03_relations_reference import RACE, HATRED, plain_band
    w, t = self.w, self.t
    rd = w.roads
    civs, pres = self.presences()
    for (a, b) in sorted(self.pairs):
        p = self.pairs[(a, b)]
        if p["met"] or a not in self.awakened or b not in self.awakened:
            continue
        xs = [c for c in civs if c["race"] == a]
        ys = [c for c in civs if c["race"] == b]

        def best_key(hops_of):
            best = None
            for x in xs:
                for Rx in pres[x["id"]]:
                    hops = hops_of(Rx)
                    for y in ys:
                        for Ry in pres[y["id"]]:
                            h = hops.get(Ry)
                            if h is None:
                                continue
                            key = (h, Rx, Ry, x["id"], y["id"])
                            if best is None or key < best:
                                best = key
            return best
        sealed = 0
        best = best_key(w.geo.hops) if t["meet_hops"] >= 0 else None
        if best is not None and best[0] <= t["meet_hops"] and not (quiet and w.quiet_events_left(0) <= 0):
            pass
        else:
            bk = best_key(self.bhops)
            if bk is None or bk[0] > t["meet_sealed_hops"]:
                p["word_since"] = 0
                continue
            if p["word_since"] == 0:
                p["word_since"] = w.year
            if w.year - p["word_since"] < t["meet_sealed_years"]:
                continue
            if quiet and w.quiet_events_left(0) <= 0:
                continue
            best, sealed = bk, 1
        h, Rx, Ry, xi, yi = best
        cx, cy = w.civ(xi), w.civ(yi)
        young = cx if (cx["founded_year"], cx["id"]) > (cy["founded_year"], cy["id"]) else cy
        region = Rx if young is cx else Ry
        band = plain_band(p["B"], t)
        causes = {young["founding_event"]}
        if not sealed and rd.landmass[Rx] != rd.landmass[Ry]:
            cv = rd.crossing_voyage(Rx, Ry)
            if cv:
                causes.add(cv)
        e = w.append("peoples_met", region=region, participants=(("race_a", RACE, a), ("race_b", RACE, b)),
                     values=(p["B"], band, sealed), causes=tuple(sorted(causes)))
        p.update(met=True, met_year=w.year, met_event=e, M=0, band=band, contrib=[], pos=[], neg=[],
                 strife_year=w.year, word_since=0, sealed=sealed)
        if band == HATRED:
            p["hatred_event"] = 0
        self.rr_row(a, b, w.year)
        self.log.append((w.year, "met", a, b, h, region, sealed, Rx, Ry))


# ---------------------------------------------------------------------------
# The replay's inputs: the stored geography's region, border and pass rows the subsystem reads
# ---------------------------------------------------------------------------

def synthetic_road_extra(regions, borders):
    """road_extra of an in-memory geography (C++ p3_05_peoples_support.hpp inputs_of: landmass 1, no pass rows)."""
    ex = {"landmass": {r["id"]: r.get("landmass", 1) for r in regions},
          "coast_cells": {r["id"]: r.get("coast_cells", 0) for r in regions},
          "seed_xy": {r["id"]: (r.get("seed_x", 0), r.get("seed_y", 0)) for r in regions}}
    cols = ("a", "b", "length_m", "low_dm", "walk_pairs", "river_pairs", "pass_id")
    ex["borders"] = {(b["a"], b["b"]): {c: b.get(c, 0) for c in cols} for b in (borders or [])}
    ex["passes"] = {}
    return ex


def road_extra(conn):
    ex = {}
    ex["landmass"] = {r[0]: r[1] for r in conn.execute("SELECT id, landmass FROM region ORDER BY id")}
    ex["coast_cells"] = {r[0]: r[1] for r in conn.execute("SELECT id, coast_cells FROM region ORDER BY id")}
    ex["seed_xy"] = {r[0]: (r[1], r[2]) for r in conn.execute("SELECT id, seed_x, seed_y FROM region ORDER BY id")}
    cols = ("a", "b", "length_m", "low_dm", "walk_pairs", "river_pairs", "pass_id")
    ex["borders"] = {(r[0], r[1]): dict(zip(cols, r)) for r in conn.execute(
        "SELECT %s FROM region_border ORDER BY a, b" % ", ".join(cols))}
    ex["passes"] = {r[0]: dict(capped=r[1], col_x=r[2], col_y=r[3]) for r in conn.execute(
        "SELECT id, capped, col_x, col_y FROM pass ORDER BY id")}
    return ex
