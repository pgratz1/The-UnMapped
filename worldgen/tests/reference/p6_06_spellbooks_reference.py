#!/usr/bin/env python3
"""The test writer's independent reference for P6-06, spellbooks (docs/specs/p6-06-spellbooks.md r1: generator 0.49.0,
schema 26, world report v8, no new stream). Written from the spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_06_spellbooks_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_06_spellbooks_reference.py identity [--inputs DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_06_spellbooks_reference.py inputs [--cli PATH] [--out DIR] [--jobs N]
    python3 -B worldgen/tests/reference/p6_06_spellbooks_reference.py check-world DB [--tuning shipped|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_06_spellbooks_reference.py dump DB [--tuning shipped|DIR]
    python3 -B worldgen/tests/reference/p6_06_spellbooks_reference.py census [--dir DIR] [--pattern w%d.db] [--seeds 0-199]
    python3 -B worldgen/tests/reference/p6_06_spellbooks_reference.py selfcheck

What it holds (section numbers of the spec):
  - the tuning `derive.spellbooks` (7), the meta keys (8.3) and the codes (8.2);
  - the terms of 2 (faith of a book, lore following, guilds of learning, a guild's house, a caster's tomb with P6-04 7.1
    rule 1 and L-S6, last book, sanctums of a following, sacked towns), the candidates of 4, the fate of 5
    (`plunder_target`, `place_fate`), duplicates (4.3), the remnant (4.4), the order of 6 and the meta counts;
  - the `[spellbooks]` block of world report v8 (11), the reader checks SP0 to SP8 (10) and the invariants of 13;
  - the hand-made grids of worldgen/tests/data/spellbooks/grids.txt with hand-worked `expect` lines;
  - `check-world DB`: on a 0.48.0 world (no `spellbooks` stage) it computes the rows, runs its own reader and the
    invariants on them; on a 0.49.0 world it compares every stored `spellbook` row and the meta keys with the
    recomputation (and with --cli the `[spellbooks]` block of `report`).
History and every earlier derived table are never changed by this stage (13 invariant 1), so a 0.48.0 world is the
stage's exact input. Readings where the spec is open are SB-T1 to SB-Tn in docs/reviews/p6-06-tests-notes.md (marked
`T-n` below); where two readings are possible this file takes the most literal one (P6-04a L-P5).
Never regenerate the golden file to make a C++ test pass.
"""

import hashlib
import os
import sqlite3
import struct
import subprocess
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

VERSION = "0.49.0"
SCHEMA = 26
REPORT_HEADER = "# worldgen report v8"
STREAM_COUNT = 165
EMPTY_WORLD_PAGES = 63
DDL_COUNT = 49
STAGE = "spellbooks"
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-06-spellbooks.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-06-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "spellbooks")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
PRIZES_FIXTURE = os.path.join(REPO, "worldgen", "tests", "data", "prizes", "derive", "prizes.toml")
SITES_FIXTURE = os.path.join(REPO, "worldgen", "tests", "data", "sites", "derive", "sites.toml")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-06", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_048 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-06-tests", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")

# 7: the fields of derive.spellbooks, in file order: (name, lo, hi, shipped)
FIELDS = (("tomb_copy", 0, 1, 1), ("guild_copy", 0, 1, 1), ("lore_temple_copy", 0, 1, 1), ("sanctum_copy", 0, 1, 1),
          ("plunder", 0, 1, 1), ("remnant", 0, 1, 1))
FIELD_NAMES = tuple(f[0] for f in FIELDS)
META_LOST = "spellbooks.lost"
META_REMNANTS = "spellbooks.remnants"
META_KEYS = tuple(sorted(["spellbooks." + n for n in FIELD_NAMES] + [META_LOST, META_REMNANTS]))   # 8.3: key order

# 8.2
PLACE_WRITTEN, PLACE_TOMB, PLACE_GUILD, PLACE_LORE_TEMPLE, PLACE_SANCTUM, PLACE_REMNANT = 1, 2, 3, 4, 5, 6
COPY_KEPT, COPY_LEFT, COPY_PLUNDERED, COPY_ENTOMBED = 1, 2, 3, 4
PLACE_WORDS = {0: "", 1: "written", 2: "tomb", 3: "guild", 4: "lore temple", 5: "sanctum", 6: "remnant"}
STATE_WORDS = {0: "", 1: "kept", 2: "left", 3: "plundered", 4: "entombed"}

SITE_TOWER, SITE_TEMPLE, SITE_SANCTUM, SITE_HOUSE, SITE_TOMB = 4, 6, 7, 8, 13
FACTION_CULT, FACTION_GUILD = 1, 2
DOMAIN_LORE = 8
ROLE_CASTER, ROLE_RULER = 5, 1
LOST = "lost"

GOLDEN_CASES = ([("spellbooks-small-%d-512" % s, "prizes-small", s, 512) for s in range(5)] +
                [("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024)])
IDENTITY_CASES = (("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024),
                  ("roads-sea-8-512", "roads-sea", 8, 512))
EXTRA_INPUTS = ([("spellbooks-small-%d-512" % s, "prizes-small", s, 512) for s in range(5, 10)] +
                [("shipped-%d-512" % s, "shipped", s, 512) for s in range(10)] +
                [("shipped-3-2048", "shipped", 3, 2048)])


class Fatal(Exception):
    pass


def fatal(msg):
    raise Fatal(msg)


# ---------------------------------------------------------------------------
# Tuning (7)
# ---------------------------------------------------------------------------

def shipped_tuning():
    return {n: v for n, _lo, _hi, v in FIELDS}


def read_tuning_file(path):
    with open(path, "rb") as f:
        t = tomllib.load(f)["derive"]["spellbooks"]
    if list(t) != list(FIELD_NAMES):
        fatal("%s: fields %s, expected %s in this order" % (path, list(t), list(FIELD_NAMES)))
    for n, lo, hi, _v in FIELDS:
        if not (isinstance(t[n], int) and lo <= t[n] <= hi):
            fatal("%s: %s out of range" % (path, n))
    return dict(t)


def tuning_for(name):
    if name == "shipped":
        return shipped_tuning()
    if os.path.isdir(name):
        return read_tuning_file(os.path.join(name, "derive", "spellbooks.toml"))
    return read_tuning_file(name)


def tuning_text(t, head):
    L = [head, "[derive.spellbooks]"]
    L += ["%s = %d" % (n, t[n]) for n in FIELD_NAMES]
    return "\n".join(L) + "\n"


SHIPPED_TEXT = """# Spellbooks (spec P6-06 7). Generator 0.49.0. Each switch turns one place of
# a copy on (1) or off (0); place 1, the tower or library where a book was
# written, has no switch. Every field is read by the derivation stage
# `spellbooks` only and changes nothing but the table spellbook and its meta keys.
[derive.spellbooks]
tomb_copy = 1
guild_copy = 1
lore_temple_copy = 1
sanctum_copy = 1
plunder = 1
remnant = 1
"""


# ---------------------------------------------------------------------------
# Inputs: a world file or a hand-made grid
# ---------------------------------------------------------------------------

class World:
    def __init__(self):
        self.E = 0
        self.stages = []
        self.meta = {}
        self.kind_of_key = {}   # event kind key -> id
        self.events = {}        # id -> (kind, year)
        self.roles = {}         # event -> {role: [entity ids]} (the kinds read)
        self.books = []         # (id, title, author, site, year, event) ascending id
        self.figures = {}       # id -> dict(role, status, died, death_event, death_settlement)
        self.sites = {}         # history `site`: id -> dict(kind, settlement, ended, origin_event, name)
        self.dsites = {}        # `derived_site`: id -> dict(kind, settlement, origin_event)
        self.settlements = {}   # id -> dict(ruined, ruin_event, name)
        self.civs = {}          # id -> dict(capital, ended)
        self.factions = {}      # id -> dict(kind, subkind, god, founder, seat, founding_event, ended)
        self.gods = {}          # id -> domain
        self.guild_kinds = {}   # key -> id
        self.faith_of = []      # (a_id, b_id, since, until, since_event) in table order
        self.chapters = []      # (a_id, b_id, since, until, since_event) in table order
        self.dungeons = {}      # site -> (goal_type, goal)
        self.stored = None      # stored `spellbook` rows (8 columns) or None when the table is absent

    def kind(self, key):
        return self.kind_of_key.get(key, -1)

    def role(self, eid, name):
        v = self.roles.get(eid, {}).get(name)
        return v[0] if v else 0

    def ran(self):
        return STAGE in self.stages


READ_KEYS = ("book_written", "sacked", "cult_suppressed", "cult_uncovered", "guild_founded", "guild_house_moved",
             "tower_founded", "tower_taken_up")


def load_world(path):
    w = World()
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        q = lambda s, a=(): conn.execute(s, a).fetchall()   # noqa: E731
        w.meta = dict(q("SELECT key, value FROM meta"))
        w.E = int(w.meta.get("history_end_year", "0"))
        w.stages = [s for s in w.meta.get("stages", "").split(",") if s]
        tables = {r[0] for r in q("SELECT name FROM sqlite_master WHERE type = 'table'")}
        if "event" not in tables:
            return w
        w.kind_of_key = {k: i for i, k in q("SELECT id, key FROM event_kind")}
        role = {(k, s): n for k, s, n in q("SELECT kind, seq, role FROM event_kind_role")}
        for eid, year, kind in q("SELECT id, year, kind FROM event ORDER BY id"):
            w.events[eid] = (kind, year)
        ks = ",".join(str(w.kind(k)) for k in READ_KEYS)
        for eid, kind, r, ent in q("SELECT p.event, e.kind, p.role, p.entity_id FROM event_participant p JOIN event e ON "
                                   "e.id = p.event WHERE e.kind IN (%s) ORDER BY p.event, p.seq" % ks):
            w.roles.setdefault(eid, {}).setdefault(role[(kind, r)], []).append(ent)
        if "book" in tables:
            w.books = [tuple(r) for r in q("SELECT id, title, author, site, year, event FROM book ORDER BY id")]
        for fid, rl, st, died, de, ds in q("SELECT id, role, status, died, death_event, death_settlement FROM figure ORDER BY id"):
            w.figures[fid] = dict(role=rl, status=st, died=died, death_event=de, death_settlement=ds)
        for sid, name, kind, s, oe, ended in q("SELECT id, name, kind, settlement, origin_event, ended_year FROM site ORDER BY id"):
            w.sites[sid] = dict(kind=kind, settlement=s, origin_event=oe, ended=ended, name=name)
        if "derived_site" in tables:
            for sid, kind, s, oe in q("SELECT id, kind, settlement, origin_event FROM derived_site ORDER BY id"):
                w.dsites[sid] = dict(kind=kind, settlement=s, origin_event=oe)
        for sid, name, ry, re in q("SELECT id, name, ruined_year, ruin_event FROM settlement ORDER BY id"):
            w.settlements[sid] = dict(ruined=ry, ruin_event=re, name=name)
        for cid, cap, ended in q("SELECT id, capital, ended_year FROM civilization ORDER BY id"):
            w.civs[cid] = dict(capital=cap, ended=ended)
        if "faction" in tables:
            for r in q("SELECT id, kind, subkind, god, founder, seat, founding_event, ended_year FROM faction ORDER BY id"):
                w.factions[r[0]] = dict(zip(("kind", "subkind", "god", "founder", "seat", "founding_event", "ended"), r[1:]))
        w.gods = dict(q("SELECT id, domain FROM god ORDER BY id"))
        if "guild_kind" in tables:
            w.guild_kinds = {k: i for i, k in q("SELECT id, key FROM guild_kind ORDER BY id")}
        # 15: relation rows by (kind, key) in table order (the primary key's order)
        for kind, dst in (("faith_of", w.faith_of), ("chapter", w.chapters)):
            bt = 3 if kind == "faith_of" else 4
            for r in q("SELECT a_id, b_id, since, until, since_event FROM relation WHERE kind = ? AND a_type = 7 AND "
                       "b_type = ? ORDER BY a_type, a_id, b_type, b_id, kind, since", (kind, bt)):
                dst.append(tuple(r))
        if "dungeon" in tables:
            for s, gt, g in q("SELECT site, goal_type, goal FROM dungeon ORDER BY site"):
                w.dungeons[s] = (gt, g)
        if "spellbook" in tables:
            w.stored = [tuple(r) for r in q("SELECT id, book, place, state, site, settlement, from_site, event FROM "
                                            "spellbook ORDER BY id")]
    finally:
        conn.close()
    return w


# ---------------------------------------------------------------------------
# Terms (2)
# ---------------------------------------------------------------------------

def in_force(since, until, y):
    return since <= y and (until is None or y < until)


def stands(w, u):
    """2: u stands at E when ruined_year is NULL."""
    s = w.settlements.get(u)
    return s is not None and s["ruined"] is None


def site_row(w, s):
    return w.sites.get(s) or w.dsites.get(s)


def open_at_e(w, s):
    """2: a `site` row with ended_year NULL, or any derived_site row."""
    if s in w.sites:
        return w.sites[s]["ended"] is None
    return s in w.dsites


def tower_of(w, f):
    """P6-04 2 (for died_at_home): the site of the 90 or 109 of largest id naming f as `figure`, year <= its death."""
    died = w.figures[f]["died"]
    best = 0
    for eid in sorted(w.roles):
        kind, year = w.events[eid]
        if kind in (w.kind("tower_founded"), w.kind("tower_taken_up")) and f in w.roles[eid].get("figure", []) and \
                died is not None and year <= died:
            best = eid
    return w.role(best, "site") if best else 0


def died_at_home(w, f):
    """P6-04 5.1: a ruler of status 3 with a death settlement, or a caster of status 3 with a tower."""
    x = w.figures[f]
    if x["status"] != 3:
        return False
    if x["role"] == ROLE_RULER and x["death_settlement"] > 0:
        return True
    return x["role"] == ROLE_CASTER and tower_of(w, f) > 0


def tombs_keyed(w):
    """P6-04 7.1 rule 1 with L-S6: the tombs of one death event pair with its home-dying figures in ascending id."""
    by_event = {}
    for sid in sorted(w.dsites):
        if w.dsites[sid]["kind"] == SITE_TOMB:
            by_event.setdefault(w.dsites[sid]["origin_event"], []).append(sid)
    keyed = {}
    for e, tombs in sorted(by_event.items()):
        fs = [f for f in sorted(w.figures) if w.figures[f]["death_event"] == e and died_at_home(w, f)]
        for f, t in zip(fs, tombs):
            keyed[f] = t
    return keyed, by_event


def tomb_of(w, f, keyed, by_event):
    """2: rest(f) when it is a tomb: the tomb keyed on f, else the tomb of smallest id whose origin is f's death event."""
    if f in keyed:
        return keyed[f]
    de = w.figures[f]["death_event"] if f in w.figures else 0
    if de and de in by_event:
        return by_event[de][0]
    return 0


def last_books(w):
    last = {}
    for b in w.books:
        last[b[2]] = b[0]
    return last


def faith_row(w, c, y):
    """2: the faith_of row of smallest a_id over c in force at y (T-3: the first in table order for that a_id)."""
    best = None
    for r in w.faith_of:
        a, bid, since, until, _e = r
        if bid == c and in_force(since, until, y) and (best is None or a < best[0]):
            best = r
    return best


def is_lore(w, x):
    f = w.factions.get(x)
    return f is not None and f["kind"] == FACTION_CULT and w.gods.get(f["god"]) == DOMAIN_LORE


def guilds_of_learning(w):
    keys = {w.guild_kinds[k] for k in ("college", "coven") if k in w.guild_kinds}
    return [g for g in sorted(w.factions) if w.factions[g]["kind"] == FACTION_GUILD and w.factions[g]["subkind"] in keys]


def house_of(w, g):
    """2: the open kind-8 site whose origin event (132 or 135) names g as `guild`, smallest id; 0 for none."""
    for sid in sorted(w.sites):
        s = w.sites[sid]
        if s["kind"] != SITE_HOUSE or s["ended"] is not None:
            continue
        oe = s["origin_event"]
        if w.events.get(oe, (0,))[0] in (w.kind("guild_founded"), w.kind("guild_house_moved")) and \
                g in w.roles.get(oe, {}).get("guild", []):
            return sid
    return 0


def sanctums_of(w, x):
    out = []
    for sid in sorted(w.sites):
        s = w.sites[sid]
        if s["kind"] != SITE_SANCTUM:
            continue
        oe = s["origin_event"]
        if w.events.get(oe, (0,))[0] in (w.kind("cult_suppressed"), w.kind("cult_uncovered")) and \
                x in w.roles.get(oe, {}).get("faction", []):
            out.append(sid)
    return out


def chapter_row(w, g, u, y):
    """3 (b): the chapter row (a = g, b = u) in force at y; T-4: the first in table order (ascending since)."""
    for r in w.chapters:
        if r[0] == g and r[1] == u and in_force(r[2], r[3], y):
            return r
    return None


# ---------------------------------------------------------------------------
# The fate of a place (5)
# ---------------------------------------------------------------------------

def plunder_target(w, u):
    """5.1: C, LOST or None."""
    s = w.settlements.get(u)
    if s is None or s["ruined"] is None:
        return None
    re = s["ruin_event"]
    if w.events.get(re, (0,))[0] != w.kind("sacked"):
        return None
    S = w.role(re, "attacker")
    civ = w.civs.get(S)
    if civ is None:
        return LOST
    C = civ["capital"]
    if civ["ended"] is None and C != 0 and C != u and stands(w, C):
        return C
    return LOST


def place_fate(w, t, s, place, e, following=0):
    """5.2: (state, site, settlement, from_site, event) or None for a copy lost (F2)."""
    u = site_row(w, s)["settlement"]
    if t["plunder"] == 1 and u != 0:
        C = plunder_target(w, u)
        if C == LOST:
            return None
        if C is not None:
            return (COPY_PLUNDERED, 0, C, s, w.settlements[u]["ruin_event"])
    ok = open_at_e(w, s) and (u == 0 or stands(w, u))
    if ok and place == PLACE_SANCTUM:
        ok = w.factions[following]["ended"] is None
    return ((COPY_KEPT if ok else COPY_LEFT), s, u, 0, e)


# ---------------------------------------------------------------------------
# The places of a copy (4) and the order of work (6)
# ---------------------------------------------------------------------------

class Result:
    def __init__(self):
        self.rows = []          # (id, book, place, state, site, settlement, from_site, event)
        self.lost = 0
        self.remnants = 0
        self.trace = []         # (book, place, site, outcome) for the grids


def candidates(w, t, b, keyed, by_event, last, guilds):
    bid, _title, f, T, y, be = b
    c = w.role(be, "civilization")
    out = [(PLACE_WRITTEN, T, be, 0)]
    if t["tomb_copy"] == 1 and f in w.figures:
        tomb = tomb_of(w, f, keyed, by_event)
        if tomb and last.get(f) == bid:
            out.append((PLACE_TOMB, tomb, w.figures[f]["death_event"], 0))
    if t["guild_copy"] == 1:
        u_T = w.sites[T]["settlement"] if T in w.sites else 0
        for g in guilds:
            gr = w.factions[g]
            e = None
            if gr["founder"] == f:
                e = gr["founding_event"]
            elif u_T != 0:
                ch = chapter_row(w, g, u_T, y)
                if ch is not None:
                    e = ch[4]
            if e is None:
                continue
            H = house_of(w, g)
            if H:
                out.append((PLACE_GUILD, H, e, 0))
    fr = faith_row(w, c, y) if c else None
    X = fr[0] if fr else 0
    if t["lore_temple_copy"] == 1 and X and is_lore(w, X) and w.factions[X]["seat"] != 0:
        out.append((PLACE_LORE_TEMPLE, w.factions[X]["seat"], fr[4], 0))
    if t["sanctum_copy"] == 1 and X:
        for s in sanctums_of(w, X):
            out.append((PLACE_SANCTUM, s, w.sites[s]["origin_event"], X))
    return out


def derive(w, t):
    keyed, by_event = tombs_keyed(w)
    last = last_books(w)
    guilds = guilds_of_learning(w)
    res = Result()
    rows = []
    for b in w.books:
        bid, T = b[0], b[3]
        mine = []
        for place, s, e, x in candidates(w, t, b, keyed, by_event, last, guilds):
            if place == PLACE_TOMB:
                r = (COPY_ENTOMBED, s, w.dsites[s]["settlement"], 0, e)
            else:
                r = place_fate(w, t, s, place, e, x)
            if r is None:
                res.lost += 1
                res.trace.append((bid, place, s, "lost"))
                continue
            if any((m[3], m[4]) == (r[1], r[2]) for m in mine):   # 4.3
                res.trace.append((bid, place, s, "duplicate"))
                continue
            mine.append((bid, place) + r)
        if not mine and t["remnant"] == 1:
            mine.append((bid, PLACE_REMNANT, COPY_LEFT, T, w.sites[T]["settlement"], 0, b[5]))
            res.remnants += 1
        rows += mine
    rows.sort(key=lambda r: (r[0], r[1], r[3], r[4]))
    res.rows = [(i + 1,) + r for i, r in enumerate(rows)]
    return res


def meta_of(t, res):
    m = {"spellbooks." + n: str(t[n]) for n in FIELD_NAMES}
    m[META_LOST] = str(res.lost)
    m[META_REMNANTS] = str(res.remnants)
    return {k: m[k] for k in META_KEYS}


def tuning_from_meta(meta):
    return {n: int(meta["spellbooks." + n]) for n in FIELD_NAMES}


# ---------------------------------------------------------------------------
# World report v8 (11)
# ---------------------------------------------------------------------------

def pq(xs, q):
    xs = sorted(xs)
    return xs[(len(xs) - 1) * q // 100] if xs else 0


def block_lines(w, rows, lost):
    per_book = {b[0]: 0 for b in w.books}
    for r in rows:
        per_book[r[1]] = per_book.get(r[1], 0) + 1
    by_place = [sum(1 for r in rows if r[2] == p) for p in range(1, 7)]
    by_state = [sum(1 for r in rows if r[3] == s) for s in range(1, 5)]
    at_site = {}
    for r in rows:
        if r[4] != 0:   # T-6: a plundered row (site 0) lies at no site
            at_site[r[4]] = at_site.get(r[4], 0) + 1
    counts = list(per_book.values())
    return ["[spellbooks]", "books = %d" % len(w.books), "copies = %d" % len(rows),
            "copies_by_place = %s" % "/".join(str(x) for x in by_place),
            "copies_by_state = %s" % "/".join(str(x) for x in by_state),
            "copies_per_book = %d/%d" % (pq(counts, 50), max(counts) if counts else 0),
            "books_with_one_copy = %d" % sum(1 for x in counts if x == 1),
            "lost = %d" % lost, "most_at_one_site = %d" % (max(at_site.values()) if at_site else 0)]


def report_block(text, name="spellbooks"):
    """The `[<name>]` block of a `report` text: its header and the lines up to the next blank line or block."""
    lines = text.splitlines()
    if "[%s]" % name not in lines:
        return None
    i = lines.index("[%s]" % name)
    out = [lines[i]]
    for ln in lines[i + 1:]:
        if not ln or ln.startswith("["):
            break
        out.append(ln)
    return out


# ---------------------------------------------------------------------------
# Reader checks (10): the first error, or "" (T-7: check by check over all rows, rows in id order)
# ---------------------------------------------------------------------------

def canonical(v):
    return v.isdigit() and (v == "0" or not v.startswith("0"))


def reader_problem(w, rows, meta):
    ran = STAGE in [s for s in meta.get("stages", "").split(",") if s]
    if not ran:
        return "spellbook: rows in a world without spellbooks" if rows else ""
    # SP1
    for n, lo, hi, _v in FIELDS:
        k = "spellbooks." + n
        v = meta.get(k)
        if v is None or not canonical(v) or not (lo <= int(v) <= hi):
            return "meta: %s" % k
    for k in (META_LOST, META_REMNANTS):
        v = meta.get(k)
        if v is None or not canonical(v):
            return "meta: %s" % k
    # SP2
    prev = None
    seen = set()
    for i, r in enumerate(rows):
        key = (r[1], r[2], r[4], r[5])
        u = (r[1], r[4], r[5])
        if r[0] != i + 1 or (prev is not None and key <= prev) or u in seen:
            return "spellbook: c%d is out of place" % r[0]
        prev = key
        seen.add(u)
    # SP3
    books = {b[0]: b for b in w.books}
    for r in rows:
        rid, book, place, state, site, sett, frm, ev = r
        for col, ok in (("book", book in books), ("place", 1 <= place <= 6), ("state", 1 <= state <= 4),
                        ("site", site_row(w, site) is not None or (state == COPY_PLUNDERED and site == 0)),
                        ("settlement", sett == 0 or sett in w.settlements),
                        ("from_site", frm == 0 or site_row(w, frm) is not None), ("event", ev in w.events)):
            if not ok:
                return "spellbook: c%d names a missing %s" % (rid, col)
    # SP4
    for r in rows:
        rid, book, place, state, site, _s, frm, _e = r
        ok = ((state == COPY_PLUNDERED) == (site == 0 and frm != 0)) and ((place == PLACE_TOMB) == (state == COPY_ENTOMBED))
        if place == PLACE_REMNANT:
            ok = ok and state == COPY_LEFT and site == books[book][3]
        if not ok:
            return "spellbook: c%d has state %d at place %d" % (rid, state, place)
    # SP5
    keyed, by_event = tombs_keyed(w)
    last = last_books(w)
    for r in rows:
        if r[2] != PLACE_TOMB:
            continue
        f = books[r[1]][2]
        if tomb_of(w, f, keyed, by_event) != r[4] or last.get(f) != r[1] or r[4] == 0:
            return "spellbook: c%d is not its author's tomb" % r[0]
    # SP6 (lead ruling L-B1: only when spellbooks.tomb_copy is 1)
    have = {(r[1], r[4]) for r in rows if r[2] == PLACE_TOMB}
    for s, (gt, g) in sorted(w.dungeons.items() if tuning_from_meta(meta)["tomb_copy"] == 1 else []):
        if gt == 3 and (g, s) not in have:
            return "spellbook: the tomb s%d holds book b%d and no copy" % (s, g)
    # SP7, SP8
    t = tuning_from_meta(meta)
    res = derive(w, t)
    want = {}
    for r in res.rows:
        want.setdefault(r[1], []).append(r[1:])
    got = {}
    for r in rows:
        got.setdefault(r[1], []).append(r[1:])
    for b in sorted(set(want) | set(got)):
        if want.get(b) != got.get(b):
            return "spellbook: rows disagree at b%d" % b
    for k, v in ((META_LOST, res.lost), (META_REMNANTS, res.remnants)):
        if int(meta[k]) != v:
            return "meta: %s is %s and does not fit the copies" % (k, meta[k])
    return ""


# ---------------------------------------------------------------------------
# Invariants (13, those of one world: 2 to 6)
# ---------------------------------------------------------------------------

def invariants(w, rows, t):
    bad = []
    books = {b[0]: b for b in w.books}
    have = {r[1] for r in rows}
    if t["remnant"] == 1:
        for b in books:
            if b not in have:
                bad.append("2: book b%d has no copy" % b)
    keyed, by_event = tombs_keyed(w)
    last = last_books(w)
    tombs = {(r[1], r[4]) for r in rows if r[2] == PLACE_TOMB}
    for s, (gt, g) in sorted(w.dungeons.items() if t["tomb_copy"] == 1 else []):   # T-8
        if gt == 3 and (g, s) not in tombs:
            bad.append("3: dungeon s%d names book b%d and holds no copy" % (s, g))
        if gt == 3 and sum(1 for r in rows if r[1] == g and r[4] == s) != 1:
            bad.append("3: dungeon s%d: not exactly one row of book b%d" % (s, g))
    for r in rows:
        rid, b, place, state, site, sett, frm, ev = r
        if place == PLACE_TOMB:
            f = books[b][2]
            if tomb_of(w, f, keyed, by_event) != site or last.get(f) != b:
                bad.append("3: c%d is not its author's tomb" % rid)
            gt = w.dungeons.get(site)
            if gt is not None and gt[0] == 3 and gt[1] != b:
                bad.append("3: c%d names b%d at a tomb whose goal is b%d" % (rid, b, gt[1]))
        k = w.events.get(ev, (0, 0))[0]
        f = books[b][2]
        want = {PLACE_WRITTEN: k == w.kind("book_written"), PLACE_REMNANT: k == w.kind("book_written") and ev == books[b][5],
                PLACE_TOMB: ev == w.figures[f]["death_event"],
                PLACE_GUILD: k in (w.kind("guild_founded"), w.kind("chapter_opened")),
                PLACE_LORE_TEMPLE: k in (w.kind("cult_adopted"), w.kind("faith_changed")),
                PLACE_SANCTUM: k in (w.kind("cult_suppressed"), w.kind("cult_uncovered"))}
        ok = k == w.kind("sacked") if state == COPY_PLUNDERED else want[place]
        if not ok:
            bad.append("4: c%d event e%d of kind %d at place %d state %d" % (rid, ev, k, place, state))
        if state == COPY_KEPT and not (open_at_e(w, site) and (sett == 0 or stands(w, sett))):
            bad.append("5: c%d kept at a closed site or a fallen town" % rid)
        if state == COPY_PLUNDERED:
            owners = [c for c in w.civs if w.civs[c]["capital"] == sett and w.civs[c]["ended"] is None]
            if not (stands(w, sett) and owners):
                bad.append("5: c%d plundered into a town that is no standing capital of a live realm" % rid)
        if (state == COPY_ENTOMBED) != (place == PLACE_TOMB):
            bad.append("5: c%d entombed off place 2" % rid)
        if not (1 <= place <= 6 and 1 <= state <= 4):
            bad.append("6: c%d codes" % rid)
    if [r[0] for r in rows] != list(range(1, len(rows) + 1)):
        bad.append("6: ids not contiguous")
    keys = [(r[1], r[2], r[4], r[5]) for r in rows]
    if keys != sorted(keys) or len({(r[1], r[4], r[5]) for r in rows}) != len(rows):
        bad.append("6: order or uniqueness")
    return bad


# ---------------------------------------------------------------------------
# Hand-made grids (worldgen/tests/data/spellbooks/grids.txt)
# ---------------------------------------------------------------------------

GRID_KINDS = {"book_written": 91, "sacked": 25, "cult_adopted": 107, "faith_changed": 130, "cult_suppressed": 108,
              "cult_uncovered": 131, "guild_founded": 132, "chapter_opened": 133, "guild_house_moved": 135,
              "tower_founded": 90, "tower_taken_up": 109, "figure_died": 80, "settlement_abandoned": 16, "settlement_overrun": 49}


def _kv(tokens):
    out = {}
    for t in tokens:
        k, v = t.split("=", 1)
        out[k] = v
    return out


def _opt(v):
    return None if v in (None, "-") else int(v)


def parse_grids(path=GRIDS):
    grids = []
    cur = None
    with open(path, encoding="ascii") as f:
        for raw in f:
            ln = raw.split("#", 1)[0].strip()
            if not ln:
                continue
            tk = ln.split()
            h, kv = tk[0], _kv(tk[1:]) if tk[0] not in ("grid", "expect", "end") else None
            if h == "grid":
                base = None
                if len(tk) > 2 and tk[2].startswith("from="):
                    base = next(g for g in grids if g["name"] == tk[2][5:])
                cur = dict(name=tk[1], lines=list(base["lines"]) if base else [], tuning=dict(base["tuning"]) if base else
                           shipped_tuning(), end=base["end"] if base else 1000, expects=[], drop=[])
                grids.append(cur)
            elif h == "expect":
                cur["expects"].append(" ".join(tk[1:]))
            elif h == "end":
                cur["end"] = int(tk[1])
            elif h == "tuning":
                for k, v in kv.items():
                    if k not in FIELD_NAMES:
                        fatal("grid %s: unknown field %s" % (cur["name"], k))
                    cur["tuning"][k] = int(v)
            elif h == "drop":   # drop the inherited records of this head whose id matches
                cur["lines"] = [x for x in cur["lines"] if not (x[0] == kv["head"] and x[1].get("id") == kv["id"])]
            elif h == "set":    # change fields of an inherited record of a head and id
                for i, (hh, kk) in enumerate(cur["lines"]):
                    if hh == kv["head"] and kk.get("id") == kv["id"]:
                        cur["lines"][i] = (hh, dict(kk, **{k: v for k, v in kv.items() if k not in ("head", "id")}))
            else:
                cur["lines"].append((h, kv))
    return grids


def grid_world(g):
    w = World()
    w.E = g["end"]
    w.stages = [STAGE]
    w.kind_of_key = dict(GRID_KINDS)
    w.guild_kinds = {"company": 1, "college": 2, "warband": 3, "coven": 4, "thieves": 5, "assassins": 6}
    for h, kv in g["lines"]:
        i = lambda k, d=0: int(kv.get(k, d))   # noqa: E731
        if h == "event":
            w.events[i("id")] = (GRID_KINDS[kv["kind"]] if not kv["kind"].isdigit() else i("kind"), i("year"))
            for k, v in kv.items():
                if k.startswith("r."):
                    w.roles.setdefault(i("id"), {}).setdefault(k[2:], []).extend(int(x) for x in v.split(","))
        elif h == "book":
            w.books.append((i("id"), kv.get("title", "B%s" % kv["id"]), i("author"), i("site"), i("year"), i("event")))
        elif h == "figure":
            w.figures[i("id")] = dict(role=i("role", ROLE_CASTER), status=i("status", 3), died=_opt(kv.get("died")),
                                      death_event=i("death_event"), death_settlement=i("death_settlement"))
        elif h == "site":
            w.sites[i("id")] = dict(kind=i("kind"), settlement=i("settlement"), origin_event=i("origin_event"),
                                    ended=_opt(kv.get("ended")), name="s%s" % kv["id"])
        elif h == "tomb":
            w.dsites[i("id")] = dict(kind=SITE_TOMB, settlement=i("settlement"), origin_event=i("origin_event"))
        elif h == "settlement":
            w.settlements[i("id")] = dict(ruined=_opt(kv.get("ruined")), ruin_event=i("ruin_event"), name="u%s" % kv["id"])
        elif h == "civ":
            w.civs[i("id")] = dict(capital=i("capital"), ended=_opt(kv.get("ended")))
        elif h == "faction":
            w.factions[i("id")] = dict(kind=i("kind"), subkind=i("subkind"), god=i("god"), founder=i("founder"),
                                       seat=i("seat"), founding_event=i("founding_event"), ended=_opt(kv.get("ended")))
        elif h == "god":
            w.gods[i("id")] = i("domain")
        elif h == "faith":
            w.faith_of.append((i("faction"), i("civ"), i("since"), _opt(kv.get("until")), i("since_event")))
        elif h == "chapter":
            w.chapters.append((i("guild"), i("settlement"), i("since"), _opt(kv.get("until")), i("since_event")))
        elif h == "dungeon":
            w.dungeons[i("site")] = (i("goal_type"), i("goal"))
        else:
            fatal("grid %s: unknown head %s" % (g["name"], h))
    w.books.sort()
    w.faith_of.sort(key=lambda r: (r[0], r[1], r[2]))
    w.chapters.sort(key=lambda r: (r[0], r[1], r[2]))
    return w


def grid_result_lines(g):
    w = grid_world(g)
    res = derive(w, g["tuning"])
    out = ["row %s" % " ".join(str(x) for x in r) for r in res.rows]
    out += ["lost %d" % res.lost, "remnants %d" % res.remnants]
    bad = invariants(w, res.rows, g["tuning"])
    if bad:
        fatal("grid %s: invariants: %s" % (g["name"], bad))
    return out


def check_expects(grids=None):
    grids = grids if grids is not None else parse_grids()
    bad = []
    for g in grids:
        got = grid_result_lines(g)
        if got != g["expects"]:
            bad.append("grid %s:\n  expect %s\n  got    %s" % (g["name"], g["expects"], got))
    return bad


def grid_lines(grids=None):
    grids = grids if grids is not None else parse_grids()
    out = []
    for g in grids:
        out += ["grid %s %s" % (g["name"], ln) for ln in grid_result_lines(g)]
    return out


# ---------------------------------------------------------------------------
# Golden file, identity golden, inputs
# ---------------------------------------------------------------------------

def table_hash(ncols, rows):
    h = hashlib.sha256(struct.pack("<Q", ncols))
    for r in rows:
        assert len(r) == ncols
        for v in r:
            h.update(b"\x01" + struct.pack("<q", v))
    return h.hexdigest()


def world_lines(name, path, t):
    w = load_world(path)
    res = derive(w, t)
    bad = invariants(w, res.rows, t)
    if bad:
        fatal("%s: invariants: %s" % (name, bad[:5]))
    m = meta_of(t, res)
    prob = reader_problem(w, res.rows, dict(m, stages=",".join(w.stages + [STAGE])))
    if prob:
        fatal("%s: own reader: %s" % (name, prob))
    out = ["case %s rows %d" % (name, len(res.rows)), "case %s table spellbook %s" % (name, table_hash(8, res.rows))]
    out += ["case %s %s" % (name, ln) for ln in block_lines(w, res.rows, res.lost)]
    out += ["case %s meta %s %s" % (name, k, v) for k, v in m.items()]
    return out


DDL_SPELLBOOK = ("CREATE TABLE spellbook (id INTEGER PRIMARY KEY, book INTEGER NOT NULL, place INTEGER NOT NULL, state "
                 "INTEGER NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, event "
                 "INTEGER NOT NULL) STRICT")
READER_BASE = "spellbooks-small-1-512"
# 16.1 item 7: one failing copy per reader check on the base world (the C++ test applies the same SQL to its 0.49.0
# world); names starting `SP1` compare the message as a prefix (10 gives `meta: <key> ...`).
CORRUPTIONS = (
    ("SP0", "UPDATE meta SET value = replace(value, ',spellbooks', '') WHERE key = 'stages'"),
    ("SP1-missing", "DELETE FROM meta WHERE key = 'spellbooks.plunder'"),
    ("SP1-range", "UPDATE meta SET value = '2' WHERE key = 'spellbooks.tomb_copy'"),
    ("SP1-noncanonical", "UPDATE meta SET value = '00' WHERE key = 'spellbooks.lost'"),
    ("SP2-order", "UPDATE spellbook SET book = 4 WHERE id = 3"),
    ("SP2-id", "UPDATE spellbook SET id = 99 WHERE id = 21"),
    ("SP3-book", "UPDATE spellbook SET book = 99 WHERE id = 21"),
    ("SP3-site", "UPDATE spellbook SET site = 999999 WHERE id = 20"),
    ("SP3-event", "UPDATE spellbook SET event = 999999 WHERE id = 21"),
    ("SP4-tomb", "UPDATE spellbook SET state = 1 WHERE id = 4"),
    ("SP4-plundered", "UPDATE spellbook SET from_site = 0 WHERE id = 7"),
    ("SP5", "UPDATE spellbook SET site = 41 WHERE id = 4"),
    ("SP6", "DELETE FROM spellbook WHERE id = 4; UPDATE spellbook SET id = id + 1000 WHERE id > 4; "
            "UPDATE spellbook SET id = id - 1001 WHERE id > 1000"),
    ("SP7", "UPDATE spellbook SET state = 2 WHERE id = 19"),
    ("SP8-lost", "UPDATE meta SET value = '3' WHERE key = 'spellbooks.lost'"),
    ("SP8-remnants", "UPDATE meta SET value = '1' WHERE key = 'spellbooks.remnants'"),
)


def stamped_copy(src, dst):
    """A 0.48.0 world with this stage's rows, meta keys and stage name added (the reference's 0.49.0 stand-in)."""
    import shutil
    shutil.copyfile(src, dst)
    w = load_world(src)
    t = shipped_tuning()
    res = derive(w, t)
    conn = sqlite3.connect(dst)
    try:
        conn.execute(DDL_SPELLBOOK)
        conn.executemany("INSERT INTO spellbook VALUES (?, ?, ?, ?, ?, ?, ?, ?)", res.rows)
        conn.executemany("INSERT INTO meta (key, value) VALUES (?, ?)", list(meta_of(t, res).items()))
        conn.execute("UPDATE meta SET value = value || ',spellbooks' WHERE key = 'stages'")
        conn.commit()
    finally:
        conn.close()


def reader_lines(inputs=INPUTS):
    import tempfile
    src = os.path.join(inputs, READER_BASE + ".db")
    out = []
    with tempfile.TemporaryDirectory() as d:
        base = os.path.join(d, "base.db")
        stamped_copy(src, base)
        w = load_world(base)
        p = reader_problem(w, w.stored, w.meta)
        if p:
            fatal("reader base: %s" % p)
        for name, sql in CORRUPTIONS:
            path = os.path.join(d, name + ".db")
            import shutil
            shutil.copyfile(base, path)
            conn = sqlite3.connect(path)
            try:
                conn.executescript(sql)
                conn.commit()
            finally:
                conn.close()
            w = load_world(path)
            msg = reader_problem(w, w.stored or [], w.meta)
            if not msg:
                fatal("corruption %s is not refused" % name)
            want = name.split("-")[0]
            out.append("reader %s | %s | %s" % (name, sql, msg))
            if want == "SP0" and not msg.startswith("spellbook: rows in a world"):
                fatal("corruption %s fires %s" % (name, msg))
    return out


def golden_text(inputs=INPUTS):
    if tuning_for(DATA_DIR) != shipped_tuning():
        fatal("worldgen/tests/data/spellbooks/derive/spellbooks.toml is not the fixture of 16.3 (all switches 1)")
    L = ["# P6-06 spellbooks: golden vectors (docs/specs/p6-06-spellbooks.md r1, 16.4).",
         "# Written by worldgen/tests/reference/p6_06_spellbooks_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.48.0 input worlds (the stage changes no earlier byte, so a 0.48.0 world is its exact",
         "# input), generated by `p6_06_spellbooks_reference.py inputs`; spellbooks-small is the prizes-small world (P6-04a",
         "# 20.4) with worldgen/tests/data/spellbooks/derive/spellbooks.toml (all switches 1).",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT, "constant empty_world_pages %d" % EMPTY_WORLD_PAGES,
         "constant ddl_statements %d" % DDL_COUNT, "constant stage %s" % STAGE, "constant stage_index 12"]
    L += ["code place %d %s" % (k, v.replace(" ", "_")) for k, v in sorted(PLACE_WORDS.items()) if k]
    L += ["code state %d %s" % (k, v) for k, v in sorted(STATE_WORDS.items()) if k]
    L += ["field %s %d %d %d" % f for f in FIELDS]
    L += ["meta_key %s" % k for k in META_KEYS]
    L += grid_lines()
    L.append("reader_base %s" % READER_BASE)
    L += reader_lines(inputs)
    for name, _root, _seed, _size in GOLDEN_CASES:
        path = os.path.join(inputs, "%s.db" % name)
        if not os.path.exists(path):
            fatal("missing input world %s (run `inputs`)" % path)
        L += world_lines(name, path, shipped_tuning())
    return "\n".join(L) + "\n"


def root_of(name):
    """Data roots of the 0.48.0 generator: `shipped` is game/data without derive/spellbooks.toml (new at 0.49.0)."""
    return os.path.join(OUT, "roots", name)


def make_roots():
    """roads-small and roads-sea (P6-03's), sites-small (P6-04 23.4) and prizes-small (P6-04a 20.4) under OUT/roots,
    as data roots of the 0.48.0 generator (without derive/spellbooks.toml, which 0.48.0 does not know)."""
    import shutil
    import p6_03_routes_reference as r3
    r3.OUT = OUT
    for name in ("roads-small", "roads-sea"):
        r3.make_root(name)
        sp = os.path.join(root_of(name), "derive", "spellbooks.toml")
        if os.path.exists(sp):
            os.remove(sp)
    dst = root_of("shipped")
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(os.path.join(REPO, "game", "data"), dst)
    if os.path.exists(os.path.join(dst, "derive", "spellbooks.toml")):
        os.remove(os.path.join(dst, "derive", "spellbooks.toml"))
    dst = root_of("prizes-small")
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(root_of("roads-small"), dst)
    shutil.copyfile(SITES_FIXTURE, os.path.join(dst, "derive", "sites.toml"))
    shutil.copyfile(PRIZES_FIXTURE, os.path.join(dst, "derive", "prizes.toml"))


def cmd_inputs(argv):
    cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_048
    out = argv[argv.index("--out") + 1] if "--out" in argv else INPUTS
    jobs = int(argv[argv.index("--jobs") + 1]) if "--jobs" in argv else 4
    os.makedirs(out, exist_ok=True)
    make_roots()
    cases = [(n, root, s, z) for n, root, s, z in GOLDEN_CASES] + list(EXTRA_INPUTS) + list(IDENTITY_CASES)
    todo, names = [], set()
    for name, root, seed, size in cases:
        p = os.path.join(out, name + ".db")
        if os.path.exists(p) or p in names:
            continue
        names.add(p)
        todo.append((p, [cli, "generate", "--seed", str(seed), "--map-size", str(size), "--data", root_of(root), "--out", p]))
    todo.sort(key=lambda x: "2048" not in x[0])
    running, bad = [], 0
    while todo or running:
        while todo and len(running) < jobs:
            p, cmd = todo.pop(0)
            running.append((p, subprocess.Popen(cmd, stdout=subprocess.DEVNULL)))
        p, proc = running.pop(0)
        if proc.wait() != 0:
            print("generate failed: %s" % p)
            bad += 1
    return 1 if bad else 0


def detail_lines(path, cli=CLI_048):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    return [ln for ln in r.stdout.splitlines() if not (ln.startswith("file ") or ln.startswith("schema ") or
                                                        ln.startswith("table meta ") or ln.startswith("table spellbook "))]


def identity_text(inputs=INPUTS, cli=CLI_048):
    L = ["# P6-06 identity golden (docs/specs/p6-06-spellbooks.md 16.4, invariant 1).",
         "# Recorded by the test writer from generator 0.48.0 (schema 25) before the P6-06 change, with worldgen-cli",
         "# 0.48.0 linux-gcc-release, from the input worlds of `p6_06_spellbooks_reference.py inputs`:",
         "#   shipped-0-1024, shipped-1-1024: generate --seed S --map-size 1024 --data game/data",
         "#   roads-sea-8-512: generate --seed 8 --map-size 512 --data <game/data with roads-sea's history.roads>",
         "# Lines: <case> <hash --detail line> without `file`, `schema`, `table meta` and `table spellbook` (every history",
         "# table, every layer and every derived table of 0.48.0); then <case> history <level> <sha256 of",
         "# `report --history --level <level>` without its generator_version line>; then <case> block <name> <sha256 of the",
         "# `report` block [routes], [derived_sites] or [land_marks]: its lines, each ended by LF>. Never re-recorded."]
    for name, _root, _seed, _size in IDENTITY_CASES:
        path = os.path.join(inputs, name + ".db")
        L += ["%s %s" % (name, ln) for ln in detail_lines(path, cli)]
        for level in ("summary", "full"):
            r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True)
            txt = b"\n".join(x for x in r.stdout.split(b"\n") if b"generator_version" not in x)
            L.append("%s history %s %s" % (name, level, hashlib.sha256(txt).hexdigest()))
        rep = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True).stdout
        for blk in ("routes", "derived_sites", "land_marks"):
            lines = report_block(rep, blk)
            L.append("%s block %s %s" % (name, blk, hashlib.sha256("".join(x + "\n" for x in lines).encode()).hexdigest()))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# check-world, dump, census, selfcheck
# ---------------------------------------------------------------------------

def check_world(path, tname, cli=None):
    w = load_world(path)
    t = tuning_for(tname)
    if w.ran():
        t = tuning_from_meta(w.meta)
    res = derive(w, t)
    bad = invariants(w, res.rows, t)
    if w.stored is not None and w.ran():
        if w.stored != res.rows:
            bad.append("stored spellbook rows differ (%d stored, %d recomputed)" % (len(w.stored), len(res.rows)))
            for a, b in zip(w.stored, res.rows):
                if a != b:
                    bad.append("  first difference: stored %s, reference %s" % (a, b))
                    break
        for k, v in meta_of(t, res).items():
            if w.meta.get(k) != v:
                bad.append("meta %s: stored %s, reference %s" % (k, w.meta.get(k), v))
        p = reader_problem(w, w.stored, w.meta)
        if p:
            bad.append("reader: %s" % p)
        if cli:
            r = subprocess.run([cli, "report", "--db", path], capture_output=True, text=True)
            if r.returncode != 0:
                bad.append("report failed: %s" % r.stderr.strip())
            else:
                if not r.stdout.startswith(REPORT_HEADER):
                    bad.append("report header is not %s" % REPORT_HEADER)
                got = report_block(r.stdout)
                if got != block_lines(w, res.rows, res.lost):
                    bad.append("[spellbooks] block differs: %s" % got)
    else:
        p = reader_problem(w, res.rows, dict(meta_of(t, res), stages=",".join(w.stages + [STAGE])))
        if p:
            bad.append("own reader: %s" % p)
    print("%s: %d books, %d copies, lost %d, remnants %d: %s" % (os.path.basename(path), len(w.books), len(res.rows),
                                                              res.lost, res.remnants, "ok" if not bad else "FAIL"))
    for b in bad[:20]:
        print("  " + b)
    return 1 if bad else 0


def dump(path, tname):
    w = load_world(path)
    t = tuning_from_meta(w.meta) if w.ran() else tuning_for(tname)
    res = derive(w, t)
    for r in res.rows:
        print("c%d b%d %s %s site %d settlement %d from %d e%d" % (r[0], r[1], PLACE_WORDS[r[2]], STATE_WORDS[r[3]],
                                                                  r[4], r[5], r[6], r[7]))
    print("\n".join(block_lines(w, res.rows, res.lost)))
    for k, v in meta_of(t, res).items():
        print("%s = %s" % (k, v))
    return 0


def world_stats(path, t):
    w = load_world(path)
    res = derive(w, t)
    rows = res.rows
    blk = block_lines(w, rows, res.lost)
    dungeon_sites = set(w.dungeons)
    per_book = {}
    for r in rows:
        per_book[r[1]] = per_book.get(r[1], 0) + 1
    return dict(books=len(w.books), copies=len(rows), per_book=[per_book.get(b[0], 0) for b in w.books],
                places={r[2] for r in rows}, states={r[3] for r in rows},
                in_dungeon=any(r[4] in dungeon_sites for r in rows),
                most=int(blk[-1].split("= ")[1]), lost=res.lost, remnants=res.remnants,
                bad=invariants(w, rows, t))


def census(directory, pattern, seeds):
    t = shipped_tuning()
    stats = {}
    for s in seeds:
        p = os.path.join(directory, pattern % s)
        if os.path.exists(p):
            stats[s] = world_stats(p, t)
    sets = [("A", [s for s in stats if s < 100]), ("B", [s for s in stats if s >= 100]), ("pooled", sorted(stats))]
    for name, ss in sets:
        if not ss:
            continue
        n = len(ss)
        wb = [s for s in ss if stats[s]["books"] > 0]
        nb = max(len(wb), 1)
        per = sorted(x for s in ss for x in stats[s]["per_book"])
        pct = lambda k: 100.0 * k / nb   # noqa: E731
        print("set %s: %d worlds" % (name, n))
        print("  BK1 worlds with a book %d (%.1f%%); without: %s" % (len(wb), 100.0 * len(wb) / n,
                                                                       [s for s in ss if stats[s]["books"] == 0]))
        print("  BK2 worlds with a book without a copy: %d; invariant failures: %d" %
              (sum(1 for s in wb if 0 in stats[s]["per_book"]), sum(1 for s in ss if stats[s]["bad"])))
        print("  BK3 copies per book median %s, max %s (books %d)" % (pq(per, 50), max(per) if per else 0, len(per)))
        print("  BK4 two or more place codes %.1f%%" % pct(sum(1 for s in wb if len(stats[s]["places"]) >= 2)))
        print("  BK5 a copy in a dungeon %.1f%%" % pct(sum(1 for s in wb if stats[s]["in_dungeon"])))
        print("  BK6 a kept copy %.1f%%" % pct(sum(1 for s in wb if COPY_KEPT in stats[s]["states"])))
        print("  BK7 plundered %.1f%%, lore temple %.1f%%, sanctum %.1f%%, tomb %.1f%%; remnant rows %d in %d worlds; lost %d" % (
            pct(sum(1 for s in wb if COPY_PLUNDERED in stats[s]["states"])),
            pct(sum(1 for s in wb if PLACE_LORE_TEMPLE in stats[s]["places"])),
            pct(sum(1 for s in wb if PLACE_SANCTUM in stats[s]["places"])),
            pct(sum(1 for s in wb if PLACE_TOMB in stats[s]["places"])),
            sum(stats[s]["remnants"] for s in ss), sum(1 for s in ss if stats[s]["remnants"]), sum(stats[s]["lost"] for s in ss)))
        print("  BK8 guild copies %.1f%% of worlds with a book (%.1f%% of all)" % (
            pct(sum(1 for s in wb if PLACE_GUILD in stats[s]["places"])),
            100.0 * sum(1 for s in ss if PLACE_GUILD in stats[s]["places"]) / n))
        most = max(ss, key=lambda s: (stats[s]["most"], -s))
        print("  BK9 most_at_one_site max %d (seed %d); worlds above 25: %d" % (stats[most]["most"], most,
                                                                               sum(1 for s in ss if stats[s]["most"] > 25)))
        if wb:
            poor = min(wb, key=lambda s: (stats[s]["copies"], s))
            print("  poorest world with a book: seed %d, %d books, %d copies, places %s" % (
                poor, stats[poor]["books"], stats[poor]["copies"], sorted(stats[poor]["places"])))
    return 0


def selfcheck():
    bad = check_expects()
    for b in bad:
        print(b)
    n = 0
    for name, _r, _s, _z in GOLDEN_CASES + EXTRA_INPUTS + list(IDENTITY_CASES):
        p = os.path.join(INPUTS, name + ".db")
        if os.path.exists(p):
            n += 1
            w = load_world(p)
            res = derive(w, shipped_tuning())
            b = invariants(w, res.rows, shipped_tuning())
            if b:
                bad.append(name)
                print(name, b[:5])
    print("selfcheck: grids and %d worlds: %s" % (n, "ok" if not bad else "FAIL"))
    return 1 if bad else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    inputs = argv[argv.index("--inputs") + 1] if "--inputs" in argv else INPUTS
    tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "shipped"
    if cmd == "golden":
        text = golden_text(inputs)
        if "--check" in argv:
            with open(GOLDEN, encoding="ascii") as f:
                same = f.read() == text
            print("golden: %s" % ("same" if same else "DIFFERS"))
            return 0 if same else 1
        with open(GOLDEN, "w", encoding="ascii", newline="\n") as f:
            f.write(text)
        return 0
    if cmd == "identity":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_048
        with open(IDENTITY, "w", encoding="ascii", newline="\n") as f:
            f.write(identity_text(inputs, cli))
        return 0
    if cmd == "inputs":
        return cmd_inputs(argv[1:])
    if cmd == "check-world":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else None
        return check_world(argv[1], tname, cli)
    if cmd == "dump":
        return dump(argv[1], tname)
    if cmd == "census":
        d = argv[argv.index("--dir") + 1] if "--dir" in argv else os.path.join(os.path.expanduser("~"), ".cache",
                                                                               "the-unmapped", "out", "p6-04a", "val", "sw")
        pattern = argv[argv.index("--pattern") + 1] if "--pattern" in argv else "w%d.db"
        lo, hi = (argv[argv.index("--seeds") + 1] if "--seeds" in argv else "0-199").split("-")
        return census(d, pattern, range(int(lo), int(hi) + 1))
    if cmd == "selfcheck":
        return selfcheck()
    if cmd == "grids":
        sys.stdout.write("\n".join(grid_lines()) + "\n")
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Fatal as e:
        print("fatal: %s" % e, file=sys.stderr)
        sys.exit(2)
