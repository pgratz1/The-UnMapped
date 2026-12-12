#!/usr/bin/env python3
"""The rarity census of FA-05 (docs/specs/fa-05-stage-close.md r1, 8; FA-00 6).

    python3 -B tools/census/rarity_census.py --worlds DIR [--seeds A-B] --out DIR [--compare FILE]
    python3 -B tools/census/rarity_census.py --self-test

Reads the world files DIR/<label>-<seed>.db (default worlds at 1024; any label, one seed per file; sample A is seeds 0
to 99, sample B seeds 100 to 199) read-only, and writes into --out:

    census.md      sections A to E as docs/reviews/rarity-census-0.33.0.md, F "Banded items" and G "Targets" (8.2,
                   8.4), H "Reported by race" (8.3); A, B and pooled columns
    items.tsv      <item>\\t<worlds A>\\t<worlds B>\\t<worlds pooled>\\t<band or ->\\t<met|miss|accepted|reported>, by key
    per_world.tsv  <seed>\\t<item count>\\t<item keys, comma separated>, ascending seed
    with --compare FILE (an earlier items.tsv): two more columns in items.tsv, the earlier pooled count and the change

A world whose meta.schema_version is not 20 is refused. Python 3.8, standard library only; not part of ctest; outside
the determinism lint's scope. Written by the test writer from the spec; run by validation; kept for later stages.

Items (8.2): every event kind that occurs in 1% to 75% of the worlds, except the retired kinds 4, 12, 19 and the
background kinds 135 and 138; and the derived happenings below while they occur in at most 75% of the worlds. A derived
happening that only repeats a kind (`dup`) keeps the kind item. Definitions are those of the 0.33.0 census
("Definitions") and of FA-01 17.2, FA-02 14.2, FA-03 16.2 and FA-04 17.2; `faith_to_overlord`, `guild_house_moved`
and `order_seat_taken` are not items.
"""
import argparse
import math
import os
import re
import sqlite3
import sys
import tempfile

SCHEMA = "21"
RETIRED = {4, 12, 19}
BACKGROUND = {135, 138}
CIV, SETTLEMENT, MONSTER, SITE, FACTION, ARTIFACT = 3, 4, 8, 9, 7, 10

# (key, source, band (lo %, hi %) or None, accepted by name, dup kind or None, title)
DERIVED = [
    ("race_no_living_realm", "0.33.0", None, True, None, "race with no living realm"),
    ("last_refuge_held", "0.33.0", None, True, 36, "last refuge held"),
    ("realm_ended_by_deep", "0.33.0", None, True, None, "realm ended by the deep"),
    ("ruler_corrupted_through_faith", "0.33.0", None, False, None, "ruler corrupted through a faith"),
] + [("dark_deed_%d" % k, "0.33.0", None, False, 120 if k == 7 else None, "dark deed %s" % w)
     for k, w in enumerate(("war", "claim", "betray", "expel", "suppress", "exile", "tyranny"), 1)] + [
    ("goblin_warren_woke_horror", "0.33.0", None, False, None, "goblin warren woke a horror"),
    ("forsworn_hero", "0.33.0", None, False, None, "Forsworn hero"),
    ("butcher_general", "0.33.0", None, False, None, "Butcher general"),
    ("artifact_hoarded_at_end", "0.33.0", None, False, None, "artifact hoarded by a monster at the end"),
    ("hidden_cult_sanctum_at_end", "0.33.0", None, False, None, "hidden cult sanctum at the end"),
    ("tower_taken_up", "0.33.0", None, False, 109, "tower taken up after empty"),
    ("artifact_recovered_from_hoard", "0.33.0", None, False, None, "artifact recovered from a hoard"),
    ("god_made_artifact", "0.33.0", None, False, None, "god-made artifact"),
    ("plague_ruined_settlement", "0.33.0", None, False, None, "plague ruined a settlement"),
    ("realm_never_beaten", "0.33.0", None, False, None, "realm never beaten"),
    ("rebellion_won", "FA-01", (5, 40), False, None, "rebellion won"),
    ("rebellion_lost", "FA-01", (5, 40), False, None, "rebellion lost"),
    ("vassal_absorbed", "FA-01", (2, 15), False, 127, "vassal absorbed"),
    ("freed_by_fall", "FA-01", (5, 40), True, None, "freed by the overlord's fall"),
    ("vassal_released", "FA-01", (3, 100), False, None, "vassal released"),
    ("abandoned_rebellion", "FA-01", (2, 20), False, None, "abandoned rebellion"),
    ("defiant_town", "FA-01", (2, 20), False, None, "defiant town ceded"),
    ("settlements_ceded", "FA-01", (2, 100), False, 40, "settlements ceded"),
    ("faith_changed", "FA-02", (5, 40), False, 130, "faith changed"),
    ("hidden_in_homeland", "FA-02", (2, 30), False, None, "hidden in its homeland"),
    ("cult_uncovered", "FA-02", (2, 20), False, 131, "cult uncovered"),
    ("faith_corruption", "FA-02", (2, 100), False, None, "ruler corrupted through a faith (117 citing 107 or 130)"),
    ("hidden_at_end", "FA-02", (20, 60), False, None, "hidden cult at the end"),
    ("exile_refuge_at_end", "FA-02", (0, 20), False, None, "exile refuge at the end"),
    ("guild_by_outlaw", "FA-03", (2, 30), False, None, "guild founded by an outlaw"),
    ("guild_driven_out", "FA-03", (5, 35), False, 134, "guild driven out"),
    ("guild_founder_fell", "FA-03", (2, 30), False, None, "guild founder fell"),
    ("guild_realm_ended", "FA-03", (5, 75), False, None, "guild's founding realm ended"),
    ("guild_dark_heart", "FA-03", (2, 100), False, None, "guild driven out by a darkened ruler"),
    ("order_outlived_realm", "FA-04", (5, 40), False, None, "order outlived its realm"),
    ("order_in_exile_at_end", "FA-04", (2, 30), False, None, "order in exile at the end"),
    ("order_keeps_watch_at_end", "FA-04", (2, 30), False, None, "order keeping watch at the end"),
    ("order_guards_horror", "FA-04", (2, 30), False, None, "order guarding a horror"),
    ("order_god_across_realms", "FA-04", (5, 40), False, 141, "order chapter in another realm"),
    ("order_disbanded", "FA-04", (2, 40), False, None, "order disbanded"),
    ("order_relic", "FA-04", (2, 30), False, None, "order's relic left its realm"),
    ("landfall", "P6-02", None, False, 146, "landfall (a people reaches a new landmass)"),
    ("pass_improved_capped", "P6-02", None, False, None, "improved pass of a capped pass row (143 with capped 1)"),
    ("harbour_lost", "P6-02", None, False, None, "harbour lost (site kind 10 ended 4 or 5)"),
    ("cut", "P6-02", None, False, None, "road with a cut (142 with cuts above 0)"),
]
DERIVED_BY_KEY = {d[0]: d for d in DERIVED}
TARGETS = (("fewest items in a world", ">=", 5), ("worlds with fewer than 8 items (%)", "<=", 5.0),
           ("median items per world", ">=", 20), ("mean pairwise Jaccard similarity", "<=", 0.30),
           ("ruler corrupted through a faith, worlds", ">=", 4), ("kind 40 (settlements ceded), worlds", ">=", 4))


# ---------------------------------------------------------------------------
# Reading one world
# ---------------------------------------------------------------------------

class World:
    """The tables the census reads, by column name."""

    def __init__(self, conn):
        self.c = conn
        self.meta = dict(conn.execute("SELECT key, value FROM meta"))
        self.kind_key = dict(conn.execute("SELECT id, key FROM event_kind"))
        self.kid = {v: k for k, v in self.kind_key.items()}
        self.role_seq = {}
        for k, s, r in conn.execute("SELECT kind, seq, role FROM event_kind_role"):
            self.role_seq.setdefault(k, {})[r] = s
        self.val_seq = {}
        for k, s, key in conn.execute("SELECT kind, seq, key FROM event_kind_value"):
            self.val_seq.setdefault(k, {})[key] = s
        self.ev = {e: (y, k) for e, y, k in conn.execute("SELECT id, year, kind FROM event")}
        self.parts = {}
        for e, r, t, x in conn.execute("SELECT event, role, entity_type, entity_id FROM event_participant "
                                       "ORDER BY event, seq"):
            self.parts.setdefault(e, []).append((r, t, x))
        self.vals = {}
        for e, s, v in conn.execute("SELECT event, seq, value FROM event_value"):
            self.vals.setdefault(e, {})[s] = v
        self.causes = {}
        for e, c in conn.execute("SELECT event, cause FROM event_cause ORDER BY event, cause"):
            self.causes.setdefault(e, []).append(c)
        self.by_kind = {}
        for e in sorted(self.ev):
            self.by_kind.setdefault(self.ev[e][1], []).append(e)
        self.civ = {r[0]: r for r in conn.execute("SELECT id, race, founded_year, ended_year FROM civilization")}
        self.race = {r[0]: r for r in conn.execute("SELECT id, key, present, awakening_year FROM race")}
        self.rows = {}

    def table(self, sql):
        if sql not in self.rows:
            self.rows[sql] = list(self.c.execute(sql))
        return self.rows[sql]

    def of(self, key):
        return self.by_kind.get(self.kid.get(key, -1), [])

    def key(self, e):
        return self.kind_key.get(self.ev[e][1], "") if e in self.ev else ""

    def role(self, e, r):
        s = self.role_seq.get(self.ev[e][1], {}).get(r) if e in self.ev else None
        return [x for rr, _t, x in self.parts.get(e, []) if rr == s]

    def one(self, e, r):
        x = self.role(e, r)
        return x[0] if x else 0

    def val(self, e, k):
        s = self.val_seq.get(self.ev[e][1], {}).get(k) if e in self.ev else None
        return self.vals.get(e, {}).get(s)

    def year(self, e):
        return self.ev[e][0] if e in self.ev else None

    def race_key(self, c):
        cv = self.civ.get(c)
        rc = self.race.get(cv[1]) if cv else None
        return rc[1] if rc else ""


def derived(w):
    """{derived key: True} for the happenings of 8.2 that occur in world w."""
    out = {}

    def has(key, pred=lambda e: True):
        return any(pred(e) for e in w.of(key))
    living = {cv[1] for cv in w.civ.values() if cv[3] is None}
    out["race_no_living_realm"] = any(r[2] == 1 and r[0] not in living for r in w.race.values())
    out["last_refuge_held"] = has("refuge_held")

    def deep_back(e, depth):
        for c in w.causes.get(e, []):
            if w.key(c) in ("hold_lost", "deep_woken") or (depth > 1 and deep_back(c, depth - 1)):
                return True
        return False
    ended_by_deep = has("civ_ended", lambda e: deep_back(e, 3))
    for c, cv in w.civ.items():
        if cv[3] is not None and any(c in [x for _r, t, x in w.parts.get(h, []) if t == CIV] and
                                     abs(w.year(h) - cv[3]) <= 1 for h in w.of("hold_lost")):
            ended_by_deep = True
    out["realm_ended_by_deep"] = ended_by_deep
    hold = w.table("SELECT artifact, from_year, to_year, state FROM artifact_holding")
    out["ruler_corrupted_through_faith"] = has("artifact_corrupted", lambda e: any(
        h[0] == w.one(e, "artifact") and h[3] == 6 and h[1] <= w.year(e) and (h[2] is None or h[2] > w.year(e))
        for h in hold))
    for k in range(1, 8):
        out["dark_deed_%d" % k] = has("artifact_corrupted", lambda e, k=k: w.val(e, "deed") == k)
    out["goblin_warren_woke_horror"] = has("deep_woken", lambda e: w.race_key(w.one(e, "civilization")) == "goblin")
    out["forsworn_hero"] = has("bearer_corrupted", lambda e: w.val(e, "role") == 4)
    out["butcher_general"] = has("bearer_corrupted", lambda e: w.val(e, "role") == 3)
    out["artifact_hoarded_at_end"] = any(h[3] == 3 and h[2] is None for h in hold)
    sites = w.table("SELECT id, kind, origin_event, ended_year FROM site")
    out["hidden_cult_sanctum_at_end"] = any(s[1] == 7 and s[3] is None for s in sites)
    out["tower_taken_up"] = has("tower_taken_up")
    out["artifact_recovered_from_hoard"] = has("artifact_recovered",
                                               lambda e: any(t == MONSTER for _r, t, _x in w.parts.get(e, [])))
    out["god_made_artifact"] = any(a[0] == 4 for a in w.table("SELECT maker_kind FROM artifact"))
    out["plague_ruined_settlement"] = any(s[0] == 3 for s in w.table("SELECT ending FROM settlement"))
    beaten = set()
    for e in w.of("war_won"):
        beaten.add(w.one(e, "loser"))
    for e in w.of("sacked"):
        beaten.add(w.one(e, "defender"))
    for e in w.of("civ_conquered"):
        beaten.add(w.one(e, "civilization"))
    out["realm_never_beaten"] = any(cv[3] is None and w.race.get(cv[1]) is not None and
                                    cv[2] == w.race[cv[1]][3] and c not in beaten for c, cv in w.civ.items())
    # FA-01 17.2
    out["rebellion_won"] = has("vassal_freed", lambda e: w.val(e, "how") in (0, 1))
    rels = w.table("SELECT a_type, a_id, b_type, b_id, kind, since, until, since_event, until_event FROM relation")
    lost = False
    for d in w.of("war_declared"):
        rb = [r for c in w.causes.get(d, []) if w.key(c) in ("claim", "claim_settlements")
              for r in w.causes.get(c, []) if w.key(r) == "vassal_rebelled"]
        if not rb:
            continue
        o = w.one(rb[0], "overlord")
        for q in rels:
            if q[4] == "war" and q[7] == d and q[8] and w.key(q[8]) in ("peace", "war_won") and w.one(q[8], "winner") == o:
                lost = True
    out["rebellion_lost"] = lost
    out["vassal_absorbed"] = has("vassal_absorbed")
    out["freed_by_fall"] = has("vassal_freed", lambda e: w.val(e, "how") == 2)
    out["vassal_released"] = has("vassal_freed", lambda e: w.val(e, "how") == 5)
    out["abandoned_rebellion"] = has("vassal_rebelled", lambda e: w.val(e, "motive") == 6)
    out["defiant_town"] = has("settlements_ceded", lambda e: any(w.key(c) == "vassal_refused" for c in w.causes.get(e, [])))
    out["settlements_ceded"] = has("settlements_ceded")
    # FA-02 14.2
    fac = {f[0]: f for f in w.table("SELECT id, kind, civ, founder, status, subkind FROM faction")}
    out["faith_changed"] = has("faith_changed")
    out["hidden_in_homeland"] = has("cult_hidden", lambda e: fac.get(w.one(e, "faction"), (0, 0, -1))[2] ==
                                    w.one(e, "civilization"))
    out["cult_uncovered"] = has("cult_uncovered")
    out["faith_corruption"] = has("artifact_corrupted", lambda e: any(w.key(c) in ("cult_adopted", "faith_changed")
                                                                     for c in w.causes.get(e, [])))
    out["hidden_at_end"] = any(q[4] == "hidden_in" and q[6] is None for q in rels)
    out["exile_refuge_at_end"] = any(s[1] == 7 and s[3] is None and w.key(s[2]) == "cult_uncovered" for s in sites)
    # FA-03 16.2
    fig_status = {f[0]: f[1] for f in w.table("SELECT id, status FROM figure")}
    guilds = [f for f in fac.values() if f[1] == 2]
    out["guild_by_outlaw"] = has("guild_founded", lambda e: w.val(e, "fit") in (5, 6, 7))
    out["guild_driven_out"] = has("guild_driven_out")
    out["guild_founder_fell"] = any(fig_status.get(g[3]) in (4, 5) for g in guilds)
    out["guild_realm_ended"] = any(g[2] in w.civ and w.civ[g[2]][3] is not None for g in guilds)
    out["guild_dark_heart"] = has("guild_driven_out", lambda e: w.val(e, "motive") == 1)
    # FA-04 17.2
    orders = [f for f in fac.values() if f[1] == 3]
    out["order_outlived_realm"] = has("order_bereft", lambda e: w.val(e, "outcome") in (0, 1))
    out["order_in_exile_at_end"] = any(o[4] == 4 for o in orders)
    out["order_keeps_watch_at_end"] = any(o[4] == 5 for o in orders)
    out["order_guards_horror"] = any(o[5] == 4 for o in orders)
    out["order_god_across_realms"] = has("order_chapter")
    out["order_disbanded"] = any(o[4] == 3 for o in orders)
    relic = False
    for o in orders:
        if o[5] != 5:
            continue
        for q in rels:
            if q[4] == "sworn" and q[0] == FACTION and q[1] == o[0] and q[2] == ARTIFACT:
                open_h = [h for h in w.table("SELECT artifact, state, holder_type, holder, to_year FROM artifact_holding")
                          if h[0] == q[3] and h[4] is None]
                if not any(h[1] == 1 and h[2] == CIV and h[3] == o[2] for h in open_h):
                    relic = True
    out["order_relic"] = relic
    out["landfall"] = has("landfall")
    out["pass_improved_capped"] = has("pass_improved", lambda e: w.val(e, "capped") == 1)
    out["cut"] = has("road_built", lambda e: (w.val(e, "cuts") or 0) > 0)
    try:
        out["harbour_lost"] = w.c.execute("SELECT count(*) FROM site WHERE kind = 10 AND ending IN (4, 5)").fetchone()[0] > 0
    except sqlite3.OperationalError:  # the self-test fixture has a reduced site table
        out["harbour_lost"] = False
    return out


def by_race(w):
    """8.3: (races whose realm founded an order, races whose realm served an order, dwarven border or pass order)."""
    founded = {w.race_key(w.one(e, "civilization")) for e in w.of("order_founded")}
    rels = w.table("SELECT a_type, a_id, b_type, b_id, kind, since, until, since_event, until_event FROM relation")
    served = {w.race_key(q[3]) for q in rels if q[4] == "serves" and q[0] == FACTION and q[2] == CIV}
    dwarf = any(w.race_key(w.one(e, "civilization")) == "dwarf" and w.val(e, "charge") in (1, 2)
                for e in w.of("order_founded"))
    return founded - {""}, served - {""}, dwarf


def read_world(path):
    conn = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    try:
        w = World(conn)
        if w.meta.get("schema_version") != SCHEMA:
            raise SystemExit("%s: schema_version %s, the census reads %s" % (path, w.meta.get("schema_version"), SCHEMA))
        kinds = {w.ev[e][1] for e in w.ev}
        return dict(kinds=kinds, derived=derived(w), races=by_race(w), names=dict(w.kind_key))
    finally:
        conn.close()


# ---------------------------------------------------------------------------
# The census over many worlds
# ---------------------------------------------------------------------------

def kind_item(k, names):
    return "kind.%03d.%s" % (k, names.get(k, "k%d" % k))


def census(worlds):
    """worlds: {seed: read_world(...)}. Returns the census dict (items, per world, counts)."""
    seeds = sorted(worlds)
    n = len(seeds)
    names = {}
    for x in worlds.values():
        names.update(x["names"])
    kind_n = {}
    for s in seeds:
        for k in worlds[s]["kinds"]:
            kind_n[k] = kind_n.get(k, 0) + 1
    der_n = {d[0]: sum(1 for s in seeds if worlds[s]["derived"].get(d[0])) for d in DERIVED}
    items = {}
    for k in sorted(names):
        if k in RETIRED or k in BACKGROUND:
            continue
        c = kind_n.get(k, 0)
        if n and 0.01 * n <= c <= 0.75 * n:
            items[kind_item(k, names)] = ("kind", k)
    for d in DERIVED:
        dup = d[4]
        if dup is not None and kind_item(dup, names) in items:
            continue
        if dup is not None and (dup in RETIRED or dup in BACKGROUND):
            continue
        if der_n[d[0]] <= 0.75 * n and der_n[d[0]] > 0:
            items["derived." + d[0]] = ("derived", d[0])
    per = {}
    for s in seeds:
        x = worlds[s]
        have = []
        for it, (t, k) in items.items():
            if (t == "kind" and k in x["kinds"]) or (t == "derived" and x["derived"].get(k)):
                have.append(it)
        per[s] = sorted(have)
    return dict(seeds=seeds, n=n, names=names, kind_n=kind_n, der_n=der_n, items=items, per=per)


def jaccard(per):
    seeds = sorted(per)
    tot, pairs = 0.0, 0
    for i in range(len(seeds)):
        a = set(per[seeds[i]])
        for j in range(i + 1, len(seeds)):
            b = set(per[seeds[j]])
            u = a | b
            tot += 1.0 if not u else len(a & b) / len(u)
            pairs += 1
    return tot / pairs if pairs else 1.0


def quantiles(xs):
    xs = sorted(xs)
    if not xs:
        return 0, 0, 0, 0, 0

    def q(p):
        i = (len(xs) - 1) * p
        lo = int(math.floor(i))
        hi = min(lo + 1, len(xs) - 1)
        return xs[lo] + (xs[hi] - xs[lo]) * (i - lo)
    return xs[0], q(0.25), q(0.5), q(0.75), xs[-1]


def sample_of(seed):
    return "A" if seed < 100 else "B"


def counts_by_sample(worlds, pred):
    a = sum(1 for s, x in worlds.items() if sample_of(s) == "A" and pred(x))
    b = sum(1 for s, x in worlds.items() if sample_of(s) == "B" and pred(x))
    return a, b, a + b


def item_status(key, worlds, n):
    """(band text, status) of an item key of items.tsv (8.4)."""
    if key.startswith("derived."):
        d = DERIVED_BY_KEY[key[8:]]
        pooled = sum(1 for x in worlds.values() if x["derived"].get(d[0]))
        if d[3]:
            return ("%d%% to %d%%" % d[2] if d[2] else "-"), "accepted"
        if d[2]:
            share = 100.0 * pooled / n if n else 0.0
            return "%d%% to %d%%" % d[2], ("met" if d[2][0] <= share <= d[2][1] else "miss")
        return "-", ("met" if pooled >= 4 * n / 200.0 else "miss")
    return "-", "reported"


def run(worlds_dir, seeds_range, out_dir, compare=None):
    files = {}
    for fn in sorted(os.listdir(worlds_dir)):
        m = re.match(r"^(.*)-(\d+)\.db$", fn)
        if not m:
            continue
        s = int(m.group(2))
        if seeds_range and not (seeds_range[0] <= s <= seeds_range[1]):
            continue
        if s in files:
            raise SystemExit("two worlds of seed %d in %s" % (s, worlds_dir))
        files[s] = os.path.join(worlds_dir, fn)
    worlds = {s: read_world(p) for s, p in sorted(files.items())}
    write_outputs(worlds, out_dir, compare)
    return 0


def write_outputs(worlds, out_dir, compare=None):
    os.makedirs(out_dir, exist_ok=True)
    c = census(worlds)
    n, names = c["n"], c["names"]
    earlier = {}
    if compare:
        with open(compare, encoding="utf-8") as f:
            for ln in f:
                p = ln.rstrip("\n").split("\t")
                if len(p) >= 4 and p[3].isdigit():
                    earlier[p[0]] = int(p[3])
    # items.tsv: every kind item, every derived happening (banded or not), sorted by key
    keys = sorted(set(c["items"]) | {"derived." + d[0] for d in DERIVED})
    rows = []
    for key in keys:
        if key.startswith("derived."):
            dk = key[8:]
            a, b, p = counts_by_sample(worlds, lambda x, dk=dk: x["derived"].get(dk))
        else:
            k = c["items"][key][1]
            a, b, p = counts_by_sample(worlds, lambda x, k=k: k in x["kinds"])
        band, status = item_status(key, worlds, n)
        if key.startswith("derived.") and key not in c["items"] and status == "met" and DERIVED_BY_KEY[key[8:]][2] is None:
            status = "reported"   # a derived happening above 75% (or a dup) is no item
        cols = [key, str(a), str(b), str(p), band, status]
        if compare:
            e = earlier.get(key)
            cols += ["-" if e is None else str(e), "-" if e is None else "%+d" % (p - e)]
        rows.append(cols)
    with open(os.path.join(out_dir, "items.tsv"), "w", encoding="utf-8", newline="\n") as f:
        for r in rows:
            f.write("\t".join(r) + "\n")
    with open(os.path.join(out_dir, "per_world.tsv"), "w", encoding="utf-8", newline="\n") as f:
        for s in c["seeds"]:
            f.write("%d\t%d\t%s\n" % (s, len(c["per"][s]), ",".join(c["per"][s])))
    counts = [len(c["per"][s]) for s in c["seeds"]]
    mn, q1, med, q3, mx = quantiles(counts)
    jac = jaccard(c["per"])
    md = ["# Rarity census of %d worlds (seeds %s)" % (n, ("%d to %d" % (c["seeds"][0], c["seeds"][-1])) if n else "none"),
          "", "Written by tools/census/rarity_census.py (FA-05 8). Sample A: seeds 0 to 99; B: 100 to 199.", ""]
    md += ["## A. Event kinds that are rare, uncommon or dead", "",
           "| class | kind | A | B | pooled | share |", "|---|---|---|---|---|---|"]
    for k in sorted(names):
        if k in RETIRED:
            continue
        a, b, p = counts_by_sample(worlds, lambda x, k=k: k in x["kinds"])
        share = 100.0 * p / n if n else 0.0
        cls = "dead" if p == 0 else "rare" if share <= 40 else "uncommon" if share <= 75 else None
        if cls:
            md.append("| %s | %s [%d]%s | %d | %d | %d | %.1f%% |" % (cls, names[k], k, " (background)" if k in BACKGROUND
                                                                   else "", a, b, p, share))
    md += ["", "## B. Derived rare happenings", "", "| happening | source | A | B | pooled | share |",
           "|---|---|---|---|---|---|"]
    for d in DERIVED:
        a, b, p = counts_by_sample(worlds, lambda x, k=d[0]: x["derived"].get(k))
        md.append("| %s%s | %s | %d | %d | %d | %.1f%% |" % (d[5], " (dup)" if d[4] else "", d[1], a, b, p,
                                                           100.0 * p / n if n else 0.0))
    md += ["", "## C. Items per world", "", "Min %d, Q1 %g, median %g, Q3 %g, max %d (%d items in all)." % (
        mn, q1, med, q3, mx, len(c["items"])), "", "| items | worlds |", "|---|---|"]
    hist = {}
    for x in counts:
        hist[x] = hist.get(x, 0) + 1
    md += ["| %d | %d |" % kv for kv in sorted(hist.items())]
    md += ["", "## D. How different are the worlds", "",
           "- Distinct item sets: %d of %d." % (len({tuple(v) for v in c["per"].values()}), n),
           "- Mean pairwise Jaccard similarity: %.3f." % jac, ""]
    pairs = []
    its = sorted(c["items"])
    occ = {it: {s for s in c["seeds"] if it in c["per"][s]} for it in its}
    for i in range(len(its)):
        for j in range(i + 1, len(its)):
            both = len(occ[its[i]] & occ[its[j]])
            if both >= 10 and occ[its[i]] and occ[its[j]]:
                pairs.append((both * n / (len(occ[its[i]]) * len(occ[its[j]])), both, its[i], its[j]))
    pairs.sort(key=lambda p: (-p[0], p[2], p[3]))
    md += ["| pair | worlds with both | lift |", "|---|---|---|"]
    md += ["| %s + %s | %d | %.2f |" % (p[2], p[3], p[1], p[0]) for p in pairs[:10]]
    md += ["", "## E. What looks wrong", ""]
    dead = [k for k in sorted(names) if k not in RETIRED and c["kind_n"].get(k, 0) == 0]
    md.append("Dead kinds (0 worlds): %s." % (", ".join("%s [%d]" % (names[k], k) for k in dead) or "none"))
    md.append("Retired kinds (never items): %s." % ", ".join(str(k) for k in sorted(RETIRED)))
    md.append("Background kinds (never items): %s." % ", ".join("%s [%d]" % (names.get(k, "?"), k)
                                                               for k in sorted(BACKGROUND)))
    rare = [d[0] for d in DERIVED if c["der_n"][d[0]] <= 3 * n / 200.0]
    md.append("Derived happenings in at most 1.5%% of worlds: %s." % (", ".join(rare) or "none"))
    md += ["", "## F. Banded items", "", "| item | source | band | A | B | pooled | share | status |",
           "|---|---|---|---|---|---|---|---|"]
    for d in DERIVED:
        a, b, p = counts_by_sample(worlds, lambda x, k=d[0]: x["derived"].get(k))
        band, status = item_status("derived." + d[0], worlds, n)
        md.append("| %s | %s | %s | %d | %d | %d | %.1f%% | %s |" % (d[0], d[1], band, a, b, p,
                                                                   100.0 * p / n if n else 0.0, status))
    md += ["", "## G. Targets (FA-00 6)", "", "| target | bound | measured | status |", "|---|---|---|---|"]
    meas = [mn, 100.0 * sum(1 for x in counts if x < 8) / n if n else 0.0, med, jac,
            c["der_n"]["faith_corruption"], c["kind_n"].get(40, 0)]
    for (name, op, bound), m in zip(TARGETS, meas):
        ok = m >= bound if op == ">=" else m <= bound
        md.append("| %s | %s %s | %s | %s |" % (name, op, bound, ("%.3f" % m) if isinstance(m, float) else m,
                                                "met" if ok else "miss"))
    md += ["", "## H. Reported by race (8.3)", "", "| race | worlds where a realm founded an order | worlds where one "
           "served an order |", "|---|---|---|"]
    races = sorted({r for x in worlds.values() for r in (x["races"][0] | x["races"][1])})
    for r in races:
        fo = sum(1 for x in worlds.values() if r in x["races"][0])
        se = sum(1 for x in worlds.values() if r in x["races"][1])
        md.append("| %s | %d | %d |" % (r, fo, se))
    md.append("")
    md.append("Worlds with a dwarven order of charge 1 or 2: %d." % sum(1 for x in worlds.values() if x["races"][2]))
    with open(os.path.join(out_dir, "census.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(md) + "\n")
    return c


# ---------------------------------------------------------------------------
# Self-test: three small worlds from fixture tables
# ---------------------------------------------------------------------------

DDL = [
    "CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT NOT NULL)",
    "CREATE TABLE event_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL)",
    "CREATE TABLE event_kind_role (kind INTEGER, seq INTEGER, role TEXT)",
    "CREATE TABLE event_kind_value (kind INTEGER, seq INTEGER, key TEXT)",
    "CREATE TABLE event (id INTEGER PRIMARY KEY, year INTEGER, kind INTEGER)",
    "CREATE TABLE event_participant (event INTEGER, seq INTEGER, role INTEGER, entity_type INTEGER, entity_id INTEGER)",
    "CREATE TABLE event_value (event INTEGER, seq INTEGER, value INTEGER)",
    "CREATE TABLE event_cause (event INTEGER, cause INTEGER)",
    "CREATE TABLE civilization (id INTEGER PRIMARY KEY, race INTEGER, founded_year INTEGER, ended_year INTEGER)",
    "CREATE TABLE race (id INTEGER PRIMARY KEY, key TEXT, present INTEGER, awakening_year INTEGER)",
    "CREATE TABLE settlement (id INTEGER PRIMARY KEY, ending INTEGER)",
    "CREATE TABLE site (id INTEGER PRIMARY KEY, kind INTEGER, origin_event INTEGER, ended_year INTEGER)",
    "CREATE TABLE artifact (id INTEGER PRIMARY KEY, maker_kind INTEGER)",
    "CREATE TABLE artifact_holding (artifact INTEGER, seq INTEGER, from_year INTEGER, to_year INTEGER, state INTEGER, "
    "holder_type INTEGER, holder INTEGER)",
    "CREATE TABLE figure (id INTEGER PRIMARY KEY, status INTEGER)",
    "CREATE TABLE faction (id INTEGER PRIMARY KEY, kind INTEGER, civ INTEGER, founder INTEGER, status INTEGER, "
    "subkind INTEGER)",
    "CREATE TABLE relation (a_type INTEGER, a_id INTEGER, b_type INTEGER, b_id INTEGER, kind TEXT, since INTEGER, "
    "until INTEGER, since_event INTEGER, until_event INTEGER)",
]
# the kinds the self-test worlds use: (id, key, roles, values)
SELF_KINDS = [
    (18, "civ_ended", ("civilization",), ()), (20, "claim", ("claimant", "holder"), ()),
    (21, "war_declared", ("attacker", "defender"), ()), (25, "sacked", ("attacker", "defender"), ()),
    (27, "peace", ("winner", "loser"), ()), (30, "civ_conquered", ("civilization", "conqueror"), ()),
    (34, "war_won", ("winner", "loser"), ()), (36, "refuge_held", ("civilization",), ()),
    (40, "settlements_ceded", ("from", "to"), ()), (94, "deep_woken", ("civilization", "lair"), ()),
    (96, "hold_lost", ("civilization",), ()), (107, "cult_adopted", ("civilization", "faction"), ()),
    (109, "tower_taken_up", ("figure",), ()), (115, "artifact_recovered", ("artifact", "monster"), ()),
    (117, "artifact_corrupted", ("artifact", "civilization"), ("deed",)),
    (118, "bearer_corrupted", ("figure",), ("role",)), (124, "vassal_refused", ("vassal", "overlord"), ()),
    (125, "vassal_rebelled", ("rebel", "overlord"), ("motive",)), (126, "vassal_freed", ("vassal", "overlord"), ("how",)),
    (127, "vassal_absorbed", ("vassal", "overlord"), ()), (129, "cult_hidden", ("civilization", "faction"), ()),
    (130, "faith_changed", ("civilization", "faction"), ()), (131, "cult_uncovered", ("civilization", "faction"), ()),
    (132, "guild_founded", ("guild", "civilization"), ("fit",)), (134, "guild_driven_out", ("guild", "civilization"),
                                                                    ("motive",)),
    (135, "guild_house_moved", ("guild",), ()), (136, "order_founded", ("order", "civilization"), ("charge",)),
    (138, "order_seat_lost", ("order",), ()), (139, "order_bereft", ("order", "civilization"), ("outcome",)),
    (141, "order_chapter", ("order",), ()), (4, "quiet_era", (), ()),
]


def make_world(path, seed, events, civs, races, extra=None):
    """A census world: events [(id, year, kind, [(role, type, id)], {value: v}, [causes])]."""
    conn = sqlite3.connect(path)
    for s in DDL:
        conn.execute(s)
    conn.executemany("INSERT INTO meta VALUES (?, ?)", [("schema_version", SCHEMA), ("seed", str(seed))])
    for kid, key, roles, values in SELF_KINDS:
        conn.execute("INSERT INTO event_kind VALUES (?, ?)", (kid, key))
        conn.executemany("INSERT INTO event_kind_role VALUES (?, ?, ?)", [(kid, i + 1, r) for i, r in enumerate(roles)])
        conn.executemany("INSERT INTO event_kind_value VALUES (?, ?, ?)", [(kid, i + 1, v) for i, v in enumerate(values)])
    kinds = {k[0]: k for k in SELF_KINDS}
    for eid, year, kid, parts, vals, causes in events:
        conn.execute("INSERT INTO event VALUES (?, ?, ?)", (eid, year, kid))
        roles = kinds[kid][2]
        for i, (r, t, x) in enumerate(parts):
            conn.execute("INSERT INTO event_participant VALUES (?, ?, ?, ?, ?)", (eid, i + 1, roles.index(r) + 1, t, x))
        for k, v in vals.items():
            conn.execute("INSERT INTO event_value VALUES (?, ?, ?)", (eid, kinds[kid][3].index(k) + 1, v))
        conn.executemany("INSERT INTO event_cause VALUES (?, ?)", [(eid, c) for c in causes])
    conn.executemany("INSERT INTO civilization VALUES (?, ?, ?, ?)", civs)
    conn.executemany("INSERT INTO race VALUES (?, ?, ?, ?)", races)
    for table, rows in (extra or {}).items():
        for r in rows:
            conn.execute("INSERT INTO %s VALUES (%s)" % (table, ", ".join("?" * len(r))), r)
    conn.commit()
    conn.close()


def self_test():
    bad = 0

    def eq(what, got, want):
        nonlocal bad
        if got != want:
            print("FAIL %s: got %r, want %r" % (what, got, want))
            bad += 1
    d = tempfile.mkdtemp(prefix="census-self-")
    races = [(1, "human", 1, 100), (2, "goblin", 1, 50), (3, "dwarf", 1, 10), (4, "elf", 0, None)]
    # world 0 (sample A): a deep ending, a dwarven border order in exile, a goblin waking, deeds, a rebellion lost
    ev0 = [
        (1, 200, 94, [("civilization", CIV, 2), ("lair", SITE, 1)], {}, []),
        (2, 201, 96, [("civilization", CIV, 2)], {}, [1]),
        (3, 202, 18, [("civilization", CIV, 2)], {}, [2]),
        (4, 300, 117, [("artifact", ARTIFACT, 1), ("civilization", CIV, 1)], {"deed": 2}, []),
        (5, 310, 117, [("artifact", ARTIFACT, 1), ("civilization", CIV, 1)], {"deed": 7}, [8]),
        (6, 320, 118, [("figure", 6, 1)], {"role": 3}, []),
        (7, 330, 118, [("figure", 6, 2)], {"role": 4}, []),
        (8, 290, 107, [("civilization", CIV, 1), ("faction", FACTION, 9)], {}, []),
        (9, 400, 125, [("rebel", CIV, 3), ("overlord", CIV, 1)], {"motive": 6}, []),
        (10, 401, 20, [("claimant", CIV, 3), ("holder", CIV, 1)], {}, [9]),
        (11, 402, 21, [("attacker", CIV, 3), ("defender", CIV, 1)], {}, [10]),
        (12, 410, 27, [("winner", CIV, 1), ("loser", CIV, 3)], {}, [11]),
        (13, 500, 136, [("order", FACTION, 20), ("civilization", CIV, 3)], {"charge": 1}, []),
        (14, 510, 139, [("order", FACTION, 20), ("civilization", CIV, 3)], {"outcome": 1}, []),
        (15, 520, 4, [], {}, []), (16, 530, 135, [("guild", FACTION, 30)], {}, []),
        (17, 540, 36, [("civilization", CIV, 1)], {}, []),
        (18, 550, 40, [("from", CIV, 3), ("to", CIV, 1)], {}, [19]),
        (19, 545, 124, [("vassal", CIV, 3), ("overlord", CIV, 1)], {}, []),
        (20, 560, 126, [("vassal", CIV, 3), ("overlord", CIV, 1)], {"how": 2}, []),
    ]
    ex0 = {"settlement": [(1, 3)], "site": [(1, 7, 0, None)], "artifact": [(1, 4)],
           "artifact_holding": [(1, 1, 250, 305, 6, 3, 1), (1, 2, 305, None, 3, MONSTER, 1)],
           "figure": [(1, 1), (2, 1), (3, 4)],
           "faction": [(9, 1, 1, 0, 1, 0), (20, 3, 3, 0, 4, 1), (30, 2, 2, 3, 1, 1)],
           "relation": [(3, 2, 3, 1, "war", 402, 410, 11, 12),
                        (FACTION, 20, CIV, 1, "serves", 510, None, 14, 0)]}
    ev0[-1] = ev0[-1]
    make_world(os.path.join(d, "t-0.db"), 0, ev0, [(1, 1, 100, None), (2, 2, 50, 202), (3, 3, 10, None)], races, ex0)
    # world 1 (sample A): faiths, guilds, a relic order, a released vassal, a hidden row at the end
    ev1 = [
        (1, 100, 130, [("civilization", CIV, 1), ("faction", FACTION, 9)], {}, []),
        (2, 110, 129, [("civilization", CIV, 1), ("faction", FACTION, 9)], {}, []),
        (3, 120, 131, [("civilization", CIV, 1), ("faction", FACTION, 9)], {}, []),
        (4, 130, 117, [("artifact", ARTIFACT, 1), ("civilization", CIV, 1)], {"deed": 5}, [1]),
        (5, 140, 132, [("guild", FACTION, 30), ("civilization", CIV, 1)], {"fit": 6}, []),
        (6, 150, 134, [("guild", FACTION, 30), ("civilization", CIV, 1)], {"motive": 1}, []),
        (7, 160, 136, [("order", FACTION, 40), ("civilization", CIV, 1)], {"charge": 5}, []),
        (8, 170, 141, [("order", FACTION, 40)], {}, []),
        (9, 180, 126, [("vassal", CIV, 2), ("overlord", CIV, 1)], {"how": 5}, []),
        (10, 190, 127, [("vassal", CIV, 2), ("overlord", CIV, 1)], {}, []),
        (11, 200, 115, [("artifact", ARTIFACT, 1), ("monster", MONSTER, 3)], {}, []),
        (12, 210, 109, [("figure", 6, 1)], {}, []),
        (13, 220, 34, [("winner", CIV, 2), ("loser", CIV, 1)], {}, []),
    ]
    ex1 = {"site": [(1, 7, 3, None)], "artifact": [(1, 2)],
           "artifact_holding": [(1, 1, 160, None, 1, CIV, 2)], "figure": [(1, 5)],
           "faction": [(9, 1, 1, 0, 1, 0), (30, 2, 2, 1, 1, 1), (40, 3, 1, 0, 5, 5)],
           "relation": [(FACTION, 9, SETTLEMENT, 4, "hidden_in", 110, None, 2, 0),
                        (FACTION, 40, ARTIFACT, 1, "sworn", 160, None, 7, 0),
                        (FACTION, 40, CIV, 2, "serves", 160, None, 7, 0)]}
    make_world(os.path.join(d, "t-1.db"), 1, ev1, [(1, 1, 100, None), (2, 2, 60, 300)], races, ex1)
    # world 100 (sample B): nearly empty; a realm never beaten; a goblin realm
    ev2 = [(1, 50, 20, [("claimant", CIV, 1), ("holder", CIV, 2)], {}, [])]
    make_world(os.path.join(d, "t-100.db"), 100, ev2, [(1, 1, 100, None), (2, 2, 50, None)], races,
               {"faction": [], "relation": []})
    ws = {s: read_world(os.path.join(d, "t-%d.db" % s)) for s in (0, 1, 100)}
    d0, d1, d2 = ws[0]["derived"], ws[1]["derived"], ws[100]["derived"]
    want0 = {"realm_ended_by_deep", "ruler_corrupted_through_faith", "dark_deed_2", "dark_deed_7",
             "goblin_warren_woke_horror", "butcher_general", "forsworn_hero", "artifact_hoarded_at_end",
             "hidden_cult_sanctum_at_end", "god_made_artifact", "plague_ruined_settlement", "realm_never_beaten",
             "rebellion_lost", "abandoned_rebellion", "order_outlived_realm", "order_in_exile_at_end", "last_refuge_held",
             "settlements_ceded", "defiant_town", "freed_by_fall", "faith_corruption", "guild_founder_fell",
             "guild_realm_ended", "race_no_living_realm"}
    eq("world 0 derived", sorted(k for k, v in d0.items() if v), sorted(want0))
    want1 = {"faith_changed", "hidden_in_homeland", "cult_uncovered", "faith_corruption", "dark_deed_5",
             "guild_by_outlaw", "guild_driven_out", "guild_dark_heart", "order_god_across_realms", "order_relic",
             "vassal_released", "vassal_absorbed", "hidden_at_end", "exile_refuge_at_end", "artifact_recovered_from_hoard",
             "tower_taken_up", "hidden_cult_sanctum_at_end", "order_keeps_watch_at_end", "guild_realm_ended",
             "guild_founder_fell", "race_no_living_realm"}
    eq("world 1 derived", sorted(k for k, v in d1.items() if v), sorted(want1))
    eq("world 100 derived", sorted(k for k, v in d2.items() if v), ["race_no_living_realm", "realm_never_beaten"])
    eq("8.3 by race", (sorted(ws[0]["races"][0]), sorted(ws[0]["races"][1]), ws[0]["races"][2]),
       (["dwarf"], ["human"], True))
    c = census(ws)
    eq("retired and background kinds are no items", [it for it in c["items"] if it.startswith("kind.004") or
                                                    it.startswith("kind.135") or it.startswith("kind.138")], [])
    eq("a dup derived item keeps the kind item", ("derived.faith_changed" in c["items"], "kind.130.faith_changed" in
                                                  c["items"]), (False, True))
    eq("an item above 75% is none", "derived.race_no_living_realm" in c["items"], False)
    out = os.path.join(d, "out")
    write_outputs(ws, out)
    with open(os.path.join(out, "items.tsv"), encoding="utf-8") as f:
        rows = [ln.rstrip("\n").split("\t") for ln in f]
    eq("items.tsv sorted", [r[0] for r in rows], sorted(r[0] for r in rows))
    row = {r[0]: r for r in rows}
    eq("items.tsv freed_by_fall accepted", row["derived.freed_by_fall"][1:], ["1", "0", "1", "5% to 40%", "accepted"])
    eq("items.tsv guild_driven_out", row["derived.guild_driven_out"][1:4], ["1", "0", "1"])
    with open(os.path.join(out, "per_world.tsv"), encoding="utf-8") as f:
        pw = [ln.split("\t") for ln in f]
    eq("per_world.tsv seeds", [int(x[0]) for x in pw], [0, 1, 100])
    eq("per_world.tsv counts", [int(x[1]) for x in pw], [len(c["per"][s]) for s in (0, 1, 100)])
    write_outputs(ws, os.path.join(d, "out2"), compare=os.path.join(out, "items.tsv"))
    with open(os.path.join(d, "out2", "items.tsv"), encoding="utf-8") as f:
        r2 = [ln.rstrip("\n").split("\t") for ln in f]
    eq("--compare adds two columns", {len(r) for r in r2}, {8})
    eq("--compare no change", {r[7] for r in r2 if r[6] != "-"}, {"+0"})
    with open(os.path.join(out, "census.md"), encoding="utf-8") as f:
        md = f.read()
    for sec in ("## A.", "## B.", "## C.", "## D.", "## E.", "## F.", "## G.", "## H."):
        eq("census.md has %s" % sec, sec in md, True)
    bad_schema = os.path.join(d, "bad-5.db")
    make_world(bad_schema, 5, [], [], races)
    conn = sqlite3.connect(bad_schema)
    conn.execute("UPDATE meta SET value = '19' WHERE key = 'schema_version'")
    conn.commit()
    conn.close()
    try:
        read_world(bad_schema)
        eq("schema 19 refused", False, True)
    except SystemExit as e:
        eq("schema 19 refused", "schema_version 19" in str(e), True)
    eq("jaccard of two equal and one empty", round(jaccard({1: ["a"], 2: ["a"], 3: []}), 4), round(1 / 3, 4))
    eq("quantiles", quantiles([1, 2, 3, 4, 5]), (1, 2.0, 3.0, 4.0, 5))
    import shutil
    shutil.rmtree(d, True)
    print("rarity_census self-test: %d failures" % bad)
    return 1 if bad else 0


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--worlds")
    ap.add_argument("--seeds")
    ap.add_argument("--out")
    ap.add_argument("--compare")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args(argv)
    if a.self_test:
        return self_test()
    if not a.worlds or not a.out:
        ap.error("--worlds and --out are required")
    rng = None
    if a.seeds:
        lo, hi = a.seeds.split("-")
        rng = (int(lo), int(hi))
    return run(a.worlds, rng, a.out, a.compare)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
