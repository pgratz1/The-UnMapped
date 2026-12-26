#!/usr/bin/env python3
"""Reference of FA-04 "Knightly orders" (docs/specs/fa-04-knightly-orders.md r2, generator 0.39.0, schema 19, history
report format v20), written by the test writer from the spec alone, without the engineer's branch. r2 adds the sixth
charge, 6 `hunt` (a monster slain by the realm's hero or champion, kind 88; readings R-T22 to R-T28 of the notes' section
"Hunt charge (r2)").

What it holds (section numbers of the spec in the comments; readings R-T1 ... in docs/reviews/fa-04-tests-notes.md):
  - the constants of 11.1 (streams 153 to 158), 12.1 (kinds 136 to 141), 12.2 (templates, salience, summary flags),
    the tuning of 11.3 (bounds, shipped values, code defaults, the data checks with their messages), the culture forms
    and emblems of 11.4 and 11.5, and the fixture tunings `orders-small`, `orders-forced` and `zero`
    (worldgen/tests/data/orders/, written by `fixtures`);
  - the arithmetic and decisions of the rules as pure functions (the windows, the great war, the fate of 6.1, the
    host of 6.3, the seat places of 5.1 and 5.2, the tellings, the quiet chance), checked by `self-test` and recorded
    as formula vectors in worldgen/tests/golden/fa-04-orders.txt;
  - `Orders`, the subsystem of 3 to 9 in the Python chain: installed by p3_conflict_reference.World after the guilds
    on every 0.39.0 history run (fa_04_serve.attach_orders; a fixture tuning through ORDER_OVERRIDE), taking faction,
    site and figure ids from the same sequences as the engine;
  - on the rows of a world file: the reader checks O1 to O13 of 13.2 with their messages, the invariants of 16 that
    rows show, the draw-level checks of streams 153, 156, 157 and 158, the stats of 14.1 item 7, the [orders] block,
    the realm `orders:` lines, the seat's [sites] head and the summary pins of 12.2.

Commands (from the repository root):
  python3 -B worldgen/tests/reference/fa_04_orders_reference.py self-test     formulas, data, rows checks by hand
  python3 -B worldgen/tests/reference/fa_04_orders_reference.py fixtures      writes and checks the tuning fixtures
  python3 -B worldgen/tests/reference/fa_04_orders_reference.py check-world DB [DB ...] [--tuning NAME] [--replay]
                         [--data ROOT]   rows checks (O1 to O13, 16); --replay: the draw-level checks and the
                         whole-world replay, every history table compared with the file (a 0.39.0 world)
  python3 -B worldgen/tests/reference/fa_04_orders_reference.py selfcheck DB [DB ...] [--tuning NAME] [--data ROOT]
                         the 0.39.0 replay of each world's geography and the rows checks on the replayed rows
  python3 -B worldgen/tests/reference/fa_04_orders_reference.py i0 DB [DB ...]  (16 item 14 on a 0.38.0 world) the
                         replay with `zero` equals the 0.38.0 file in every history table
  python3 -B worldgen/tests/reference/fa_04_orders_reference.py root-039 SRC DST   SRC with 11.3 to 11.5's data and
                         12.2's report rows (the verification root while game/data is 0.38.0's)
  python3 -B worldgen/tests/reference/fa_04_orders_reference.py golden [PATH|-] [--inputs DIR]
  python3 -B worldgen/tests/reference/fa_04_orders_reference.py vectors NAME  prints one vector's lines
"""

import hashlib
import os
import re
import sqlite3
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import fa_03_guilds_reference as f3  # noqa: E402
import p3_names_reference as pnr  # noqa: E402

VERSION = "0.39.0"
SCHEMA = 20   # P1-07 6.1 (no DDL change); 19 at FA-04
HEADER = "# worldgen history v20"
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "fa-04-orders.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "orders")
GOD, CIV, SETTLEMENT, FIGURE, FACTION, MONSTER, SITE, ARTIFACT = 2, 3, 4, 6, 7, 8, 9, 10
ORDER_KIND, SEAT_KIND = 3, 9                       # faction.kind 3, site.kind 9 (13.1)
SERVING, DISBANDED, EXILE, WATCH = 1, 3, 4, 5      # faction.status (6.4)
ENDING_DISBANDED = 3                               # faction.ending 3
SITE_ABANDONED, SITE_TAKEN = 7, 9                  # site.ending 7 (a 139), 9 (a 138)
ONE = 1 << 32
SUMMARY_ORDER_PINNED = 6                           # 12.2
SUMMARY_LINES_MAX = 770                            # 14.1 item 8
ORDER_EVENTS_MAX = 150                             # 16 item 13
GLYPH_SEAT = 26                                    # 14.4

# 11.1: streams 153 to 158, in this order (158 in all)
STREAMS = ("hist.orders.found", "hist.orders.name", "hist.orders.seat_name", "hist.orders.fate", "hist.orders.master",
           "hist.orders.chapter")
STREAM_COUNT = 158
KIND_COUNT = 141
CHARGES = ("border", "pass", "holy", "horror", "relic", "hunt")   # ch 1 to 6 (2.1; 6 hunt from r2)
HUNT = 6
FITS = ("ruler", "hero", "champion")                         # fit 0 to 2 (2.2)
FIT_WORDS = ("a ruler", "a hero", "a champion")              # 14.1 item 2
STATE_WORDS = {SERVING: "serving", EXILE: "in exile", WATCH: "keeping watch", DISBANDED: "disbanded"}
OATH_TYPE = {1: CIV, 2: SITE, 3: GOD, 4: SITE, 5: ARTIFACT, 6: CIV}  # 2.1: the `sworn` row's b type by charge
TAG = {CIV: "c", SITE: "si", GOD: "g", ARTIFACT: "ar"}
BATTLE_KEYS = ("battle", "battle_at_pass", "allied_battle", "battle_led")   # 1 "Battle"
END_KEYS = ("peace", "truce", "war_won")                                    # 3.3: a great war's ending

# 12.1: kinds 136 to 141 (caused 1): id, key, region_use, settlement_use, roles (role, type, min, max), values
KINDS = (
    (136, "order_founded", 1, 2, (("order", FACTION, 1, 1), ("founder", FIGURE, 1, 1), ("civilization", CIV, 1, 1),
                                  ("site", SITE, 1, 1), ("god", GOD, 0, 1), ("guarded", SITE, 0, 1),
                                  ("artifact", ARTIFACT, 0, 1), ("foe", CIV, 0, 1), ("monster", MONSTER, 0, 1)),
     (("charge", 1, 6), ("fit", 0, 2), ("record", 0, 1), ("telling", 0, 2))),
    (137, "order_fought", 1, 0, (("order", FACTION, 1, 1), ("civilization", CIV, 1, 1), ("enemy", CIV, 1, 1),
                                 ("master", FIGURE, 0, 1)),
     (("won", 0, 1), ("at_seat", 0, 1), ("telling", 0, 2))),
    (138, "order_seat_lost", 1, 2, (("order", FACTION, 1, 1), ("civilization", CIV, 1, 1), ("former", SITE, 1, 1),
                                    ("site", SITE, 0, 1), ("taker", CIV, 0, 1)),
     (("how", 0, 2), ("outcome", 0, 1), ("telling", 0, 2))),
    (139, "order_bereft", 1, 2, (("order", FACTION, 1, 1), ("civilization", CIV, 1, 1), ("former", SITE, 1, 1),
                                 ("host", CIV, 0, 1), ("site", SITE, 0, 1)),
     (("outcome", 0, 2), ("telling", 0, 2))),
    (140, "order_master", 0, 0, (("order", FACTION, 1, 1), ("figure", FIGURE, 1, 1), ("civilization", CIV, 1, 1)),
     (("fit", 1, 2), ("telling", 0, 2))),
    (141, "order_chapter", 1, 1, (("order", FACTION, 1, 1), ("civilization", CIV, 1, 1),
                                  ("settlement", SETTLEMENT, 1, 1), ("god", GOD, 1, 1)),
     (("telling", 0, 2),)),
)
KEY = {k[0]: k[1] for k in KINDS}
K = {k[1]: k[0] for k in KINDS}
SALIENCE = {136: 60, 137: 15, 138: 45, 139: 55, 140: 25, 141: 20}
SUMMARY = {136: True, 137: False, 138: True, 139: True, 140: False, 141: False}
TEMPLATES = {
    136: "{record?At the close of an age of wars, |}{charge?|After the long war, |Where its people had held the pass, "
         "|Hallowed by the favour of its god, |Above the sealed deep, |To keep a treasure of the realm, }{founder} of "
         "{civilization}{civilization:under} founded {order}{charge?|, sworn to the realm|, sworn to hold the pass|, "
         "sworn to {god:all}|, sworn to keep the horror bound|, sworn to guard {artifact:all}}, {telling?with its seat "
         "at|raising its hall at|and raised} {site}.",
    137: "{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:all}{at_seat?, beneath "
         "the walls of its seat|}.",
    138: "{order} lost {former}{how? to ruin| to the enemy| with its land}{taker:all}{outcome?, and was disbanded|, and "
         "raised a new seat at {site:all}}.",
    139: "When {civilization} fell, {order} {outcome?kept its watch at {former}|went into exile with {host:all}|was "
         "disbanded}.",
    140: "{@causes:figure_died=the death of its master,fell_in_battle=the fall of its master,hero_slain=the fall of its "
         "master|After |, }{figure} {fit?the hero|the champion} took up the mastery of {order}.",
    141: "{order} {telling?opened a chapter house in|was welcomed in|came to} {settlement} of {civilization}, where {god} "
         "was worshipped.",
}
# R-T4 (O-R7's fallback): the renderer of P3-04 8.4 refuses a placeholder inside a choice word ("unclosed placeholder"),
# so 136, 138 and 139 move the role out of the choice (an optional role renders nothing when absent); 139's outcome 0
# no longer names the seat. The chain and the verification root use these; TEMPLATES keeps 12.2's text.
TEMPLATES_SPEC = dict(TEMPLATES)
TEMPLATES_O_R7 = dict(TEMPLATES)
# Lead ruling L-O4 (FA-04 integration): roles stand outside choice words (the engineer's form); no names glued, no
# founder named twice, one opening clause, no capital mid-sentence, and 139's watch names the seat.
TEMPLATES_O_R7[136] = '{record?At the close of an age of wars, |}{charge?||where its people had held the pass, |hallowed by the favour of its god, |above the sealed deep, |to keep a treasure of the realm, |}{founder} of {civilization} founded {order}{charge?|, sworn to the realm|, sworn to hold the pass|, sworn to |, sworn to keep the horror bound|, sworn to guard |, sworn to hunt what preys on the realm, having slain }{god:all}{artifact:all}{monster:all}{foe:against}, {telling?with its seat at|raising its hall at|and raised} {site}.'   # r2: a seventh word in both charge choices and {monster:all}
TEMPLATES_O_R7[137] = '{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:under}{at_seat?, beneath the walls of its seat|}.'
TEMPLATES_O_R7[138] = '{order} lost {former}{how? to ruin| to the enemy| with its land}{outcome?, and was disbanded|, and raised a new seat at }{site:all}.'
TEMPLATES_O_R7[139] = 'When {civilization} fell, {order} {outcome?kept its watch at|left|was disbanded at} {former}{outcome?| for exile with |}{host:all}.'
TEMPLATES = TEMPLATES_O_R7
TEMPLATES_SPEC[136] = TEMPLATES_O_R7[136]   # r2: 12.2 prints the templates as built (L-O4) with charge 6
# 12.2: the choice counts and placeholders a template of each kind must hold (the structure; the words are taste)
STRUCTURE = {136: (("record", 2), ("charge", 7), ("telling", 3)), 137: (("won", 2), ("at_seat", 2)),
             138: (("how", 3), ("outcome", 2)), 139: (("outcome", 3),), 140: (("fit", 2),), 141: (("telling", 3),)}
PLACEHOLDERS = {136: ("{founder}", "{civilization}", "{order}", "{site}", "{god:all}", "{artifact:all}", "{monster:all}"),
                137: ("{order}", "{civilization}", "{enemy}", "{master:under}"),
                138: ("{order}", "{former}", "{site:all}"), 139: ("{civilization}", "{order}", "{former}", "{host:all}"),
                140: ("{figure}", "{order}", "{@causes:"), 141: ("{order}", "{settlement}", "{civilization}", "{god}")}

# 14.1 item 7: the stats, in order (appended after FA-03a's guild stats)
STATS_KEYS = ("orders_founded", "orders_by_charge", "orders_by_fit", "orders_record", "orders_at_end", "order_fates",
              "order_seats_lost", "orders_fought", "order_masters", "order_chapters_opened", "order_chapters_at_end",
              "order_events", "order_summary_pinned")

# 11.5: the shipped emblems (twelve per charge), the culture forms and the tuning's default forms
EMBLEMS = {
    "border": ("Grey Tower", "Iron Gate", "Long Wall", "Red Rampart", "Watchfire", "Shield Wall", "Broken Lance",
               "Silver Bastion", "Last Stand", "Stone March", "High Beacon", "Sable Hound"),
    "pass": ("Cold Col", "High Road", "Narrow Way", "Eagle Gate", "Snow Crown", "Stone Stair", "Windward Path",
             "Hidden Saddle", "Grey Notch", "Iron Pass", "White Ridge", "Mountain Door"),
    "holy": ("Sacred Flame", "White Lamp", "Golden Bell", "Seventh Seal", "Open Hand", "Holy Spring", "Silver Chalice",
             "Morning Hymn", "Blessed Shield", "Bright Altar", "Kneeling Knight", "Pilgrim Staff"),
    "horror": ("Sealed Gate", "Deep Watch", "Iron Seal", "Last Door", "Black Chain", "Unsleeping Eye", "Buried Dark",
               "Stone Ward", "Barred Deep", "Silent Lock", "Ninth Bolt", "Long Vigil"),
    "relic": ("Kept Flame", "Golden Key", "Hidden Crown", "Silver Casket", "Holy Relic", "Ancient Oath", "Sleeping King",
              "Guarded Hoard", "Bright Gem", "First Blade", "Old Charter", "Faithful Hand"),
    "hunt": ("Hunting Horn", "Black Arrow", "Slain Wyrm", "Broken Fang", "Red Spear", "Silver Boar", "Grey Falcon",
             "Long Bow", "Watchful Hound", "Iron Snare", "Burning Lair", "Wolfsbane"),
}
CULTURE_FORMS = {
    "human": dict(order_forms=("The Order of the {emblem}", "The Knights of the {emblem}",
                               "The Brotherhood of the {emblem}"),
                  order_holy_forms=("The Knights of {god}", "The Order of {god}"),
                  order_seat_forms=("The Commandery of the {emblem}", "{emblem} Keep")),
    "elven": dict(order_forms=("The {emblem} Wardens", "The Wardens of the {emblem}"),
                  order_holy_forms=("The Wardens of {god}",),
                  order_seat_forms=("The {emblem} Watch", "The Bower of the {emblem}")),
    "dwarven": dict(order_forms=("The Oath-Guard of the {emblem}", "The {emblem} Oathguard"),
                    order_holy_forms=("The Oath-Guard of {god}",),
                    order_seat_forms=("The {emblem} Gatehall", "The Oathhall of the {emblem}")),
    "faerie": dict(order_forms=("The Thorn Wardens of the {emblem}", "The {emblem} Briarguard"),
                   order_holy_forms=("The Thorn Wardens of {god}",),
                   order_seat_forms=("The {emblem} Thicket", "The Hollow of the {emblem}")),
    "goblin": dict(order_forms=("The Sworn Band of the {emblem}", "The {emblem} Sworn"),
                   order_holy_forms=("The Sworn of {god}",),
                   order_seat_forms=("The {emblem} Redoubt", "The Den of the {emblem}")),
    "orcish": dict(order_forms=("The Sworn Band of the {emblem}", "The Chief's Blades of the {emblem}"),
                   order_holy_forms=("The Blades of {god}",),
                   order_seat_forms=("The {emblem} Stockade", "The War Hall of the {emblem}")),
}
CULTURE_FIELDS = ("order_forms", "order_holy_forms", "order_seat_forms")
DEFAULT_FORMS = ("The Order of the {emblem}", "The Sworn of the {emblem}")
DEFAULT_HOLY_FORMS = ("The Order of {god}",)
DEFAULT_SEAT_FORMS = ("The Hall of the {emblem}", "{emblem} Keep")

# 11.3: (field, kind, lo, hi, shipped, code default); kind "int", "rec" (a record by charge, or fate's three keys),
# "founders" (a record by charge of word lists), "emblems" (a record by charge of string lists), "forms" (a list)
FATE_KEYS = ("watch", "exile", "end")
FIELDS = (
    ("enabled", "int", 0, 1, 1, 0),
    ("open_permille", "int", 0, 1000, 200, 0),
    ("close_permille", "int", 0, 1000, 800, 1000),
    ("great_war_battles", "int", 1, 1000, 3, 1),
    ("great_war_years", "int", 1, 10000, 40, 1),
    ("found_permille", "rec", 0, 1000, dict(border=250, **{"pass": 1000}, holy=400, horror=1000, relic=600, hunt=1000),
     dict.fromkeys(CHARGES, 0)),
    ("founders", "founders", 1, 3, dict(border=["hero", "champion", "ruler"], **{"pass": ["hero", "ruler"]},
                                        holy=["champion", "hero", "ruler"], horror=["hero", "ruler"],
                                        relic=["hero", "champion", "ruler"], hunt=["hero", "champion"]),
     dict({c: ["ruler"] for c in CHARGES}, hunt=["hero"])),
    ("realm_orders_max", "int", 1, 8, 2, 1),
    ("world_orders_max", "int", 1, 64, 12, 1),
    ("seat_spacing", "int", 0, 200, 30, 0),
    ("fate", "fate", 0, 1000, dict(watch=600, exile=300, end=100), dict(watch=0, exile=0, end=1000)),
    ("master_permille", "int", 0, 1000, 100, 0),
    ("chapter_permille", "int", 0, 1000, 5, 0),
    ("chapter_max", "int", 0, 16, 3, 0),
    ("emblems", "emblems", 4, 32, {c: list(EMBLEMS[c]) for c in CHARGES}, None),
    ("default_forms", "forms", 1, 9, list(DEFAULT_FORMS), None),
    ("default_holy_forms", "forms", 1, 9, list(DEFAULT_HOLY_FORMS), None),
    ("default_seat_forms", "forms", 1, 9, list(DEFAULT_SEAT_FORMS), None),
)
FIELD_NAMES = tuple(f[0] for f in FIELDS)
INT_FIELDS = tuple(f[0] for f in FIELDS if f[1] == "int")

# 11.3 fixture tunings: edits over the shipped values
SMALL_EDITS = dict(open_permille=50, close_permille=900, great_war_battles=1, great_war_years=1,
                   found_permille=dict.fromkeys(CHARGES, 500), master_permille=500, chapter_permille=300,
                   world_orders_max=12)   # P6-01 4.2: 24 -> 12 (the field's range is 1 to 12 at 0.43.0)
FORCED_EDITS = dict(SMALL_EDITS, found_permille=dict.fromkeys(CHARGES, 1000), fate=dict(watch=1000, exile=1000, end=1))
ZERO_EDITS = dict(enabled=0)

# 20: the world cases of the golden file (name -> (tuning, seed, size))
GOLDEN_CASES = [("orders-small-%d-512" % s, "orders-small", s, 512) for s in range(5)] + \
    [("orders-forced-0-512", "orders-forced", 0, 512), ("zero-0-512", "zero", 0, 512),
     ("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024)]


# ---------------------------------------------------------------------------
# Tuning and data (11.3, 11.4)
# ---------------------------------------------------------------------------

def shipped():
    import copy
    return {f[0]: copy.deepcopy(f[4]) for f in FIELDS}


def defaults():
    """The code defaults of a hand-made tuning (11.3); the lists without a default stay the shipped ones."""
    import copy
    return {f[0]: copy.deepcopy(f[5] if f[5] is not None else f[4]) for f in FIELDS}


def tuning_named(name):
    """A fixture tuning (11.3) or `shipped`, as a full tuning."""
    t = shipped()
    if name == "shipped":
        return t
    edits = {"orders-small": SMALL_EDITS, "orders-forced": FORCED_EDITS, "zero": ZERO_EDITS,
             "orders-late": dict(SMALL_EDITS, late_window=1)}[name]   # FA-05 10: orders-late
    p = os.path.join(DATA_DIR, name + ".toml")
    if os.path.exists(p):
        edits = read_fixture(p)
    import copy
    t.update(copy.deepcopy(edits))
    return t


def tuning_messages(t):
    """11.3's checks on a tuning: the bounds (P3-01's form, reading R-T2: `history.orders <field> ...`), then the five
    named checks with their exact messages."""
    out = []
    for name, kind, lo, hi, _s, _d in FIELDS:
        if name not in t:
            if kind in ("emblems", "forms"):
                out.append("history.orders %s is missing" % name)
            continue
        v = t[name]
        if kind == "int":
            if not (lo <= v <= hi):
                out.append("history.orders %s %d is outside %d to %d" % (name, v, lo, hi))
        elif kind in ("rec", "fate"):
            keys = CHARGES if kind == "rec" else FATE_KEYS
            for k in keys:
                if k not in v:
                    out.append("history.orders %s lacks %s" % (name, k))
                elif not (lo <= v[k] <= hi):
                    out.append("history.orders %s.%s %d is outside %d to %d" % (name, k, v[k], lo, hi))
        elif kind == "founders":
            for c in CHARGES:
                ws = v.get(c, [])
                if not (1 <= len(ws) <= 3):
                    out.append("history.orders founders %s holds %d words" % (c, len(ws)))
        elif kind == "emblems":
            for c in CHARGES:
                es = v.get(c, [])
                if not (lo <= len(es) <= hi):
                    out.append("history.orders emblems %s holds %d strings" % (c, len(es)))
        elif kind == "forms":
            if not (lo <= len(v) <= hi):
                out.append("history.orders %s holds %d strings" % (name, len(v)))
    if t.get("open_permille", 0) >= t.get("close_permille", 1000):
        out.append("orders open_permille %d is not below close_permille %d" % (t["open_permille"], t["close_permille"]))
    for c in CHARGES:
        seen = set()
        for w in t.get("founders", {}).get(c, []):
            if w not in FITS or w in seen or (c == "hunt" and w == "ruler"):   # 11.3 r2: no ruler founds a hunt order
                out.append("orders founders %s word %s is unknown" % (c, w))
            seen.add(w)
    for f in list(t.get("default_forms", [])) + list(t.get("default_seat_forms", [])):
        if "{emblem}" not in f:
            out.append('orders default form "%s" has no {emblem}' % f)
    for f in t.get("default_holy_forms", []):
        if "{god}" not in f:
            out.append('orders default holy form "%s" has no {god}' % f)
    if t.get("enabled", 0) == 1 and t.get("fate", {}).get("end", 1) == 0:
        out.append("orders fate end is 0")
    return out


def culture_messages(cforms):
    """11.4's checks on the culture fields {culture key: {field: [forms]}}, by key then field order."""
    out = []
    for ck in sorted(cforms):
        cf = cforms[ck]
        for f in cf.get("order_forms", ()):
            if "{emblem}" not in f:
                out.append('culture %s order form "%s" has no {emblem}' % (ck, f))
        for f in cf.get("order_holy_forms", ()):
            if "{god}" not in f:
                out.append('culture %s order holy form "%s" has no {god}' % (ck, f))
        for f in cf.get("order_seat_forms", ()):
            if "{emblem}" not in f:
                out.append('culture %s order seat form "%s" has no {emblem}' % (ck, f))
    return out


def _tv(v):
    if isinstance(v, str):
        return '"%s"' % v.replace("\\", "\\\\").replace('"', '\\"')
    if isinstance(v, (list, tuple)):
        return "[" + ", ".join(_tv(x) for x in v) + "]"
    if isinstance(v, dict):
        return "{ " + ", ".join("%s = %s" % (k, _tv(x)) for k, x in v.items()) + " }"
    return str(v)


def toml_text(name, edits):
    """A fixture file: the edits over the shipped history.orders, one `key = value` line each (records inline)."""
    head = {"orders-small": "11.3 orders-small: every charge, fate, master and chapter path in a 512 world",
            "orders-forced": "11.3 orders-forced: orders-small with every found_permille 1000 and fate {1000, 1000, 1}",
            "zero": "11.3 zero: the shipped tuning with the orders off (I0, 16 item 14)"}[name]
    lines = ["# FA-04 %s." % head,
             "# Edits over game/data/history/orders.toml (history.orders); written by",
             "# worldgen/tests/reference/fa_04_orders_reference.py fixtures (never from C++ output)."]
    for k in FIELD_NAMES:
        if k in edits:
            lines.append("%s = %s" % (k, _tv(edits[k])))
    return "\n".join(lines) + "\n"


def read_fixture(path):
    import tomllib
    with open(path, "rb") as f:
        return tomllib.loads("[t]\n" + f.read().decode("ascii"))["t"]


def _toml(path):
    import tomllib
    with open(path, "rb") as f:
        return tomllib.load(f)


def order_data_of_root(root, override=None):
    """11.3 and 11.4 of a data root: dict(t=history.orders, cforms={culture key: {field: [forms]}}). A root without
    history/orders.toml (a 0.38.0 root, reading R-T1) is read with 11.3's shipped values and 11.5's culture forms;
    override (a full tuning) replaces the tuning."""
    import copy
    hp = os.path.join(root, "history", "orders.toml")
    have = os.path.exists(hp)
    t = dict(shipped(), **(_toml(hp)["history"]["orders"] if have else {}))
    cforms = {}
    cd = os.path.join(root, "cultures")
    for fn in sorted(os.listdir(cd)) if os.path.isdir(cd) else ():
        if fn.endswith(".toml"):
            for ck, c in _toml(os.path.join(cd, fn)).get("culture", {}).items():
                nm = c.get("naming", {})
                got = {k: list(nm[k]) for k in CULTURE_FIELDS if k in nm}
                if got:
                    cforms[ck] = got
    if not have and not cforms:
        cforms = {ck: {k: list(v) for k, v in d.items()} for ck, d in CULTURE_FORMS.items()}
    if override is not None:
        t = copy.deepcopy(override)
    return dict(t=t, cforms=cforms)


# ---------------------------------------------------------------------------
# Pure functions (1, 4 to 9)
# ---------------------------------------------------------------------------

def chance_pm(u, p):
    """FA-03 1 / P3-05 3.3: u passes a chance of p per mille."""
    return (u >> 32) < min(ONE, p * ONE // 1000)


def quiet_p(p, L):
    """8, 9.1: min(1000, p * L) in a quiet step of L years (None: a tick step)."""
    return p if L is None else min(1000, p * L)


def windows(E, open_pm, close_pm):
    """1: (Y_open, Y_close)."""
    return E * open_pm // 1000, E * close_pm // 1000


def great_war(won_sum, years, gwb, gwy):
    """1: a great war by its battles won by both sides or by its length."""
    return won_sum >= gwb or years >= gwy


def fate_weights(watch_ok, host, fate):
    """6.1: W."""
    return (fate["watch"] if watch_ok else 0) + (fate["exile"] if host else 0) + fate["end"]


def fate_outcome(watch_ok, host, fate, u):
    """6.1: (outcome, drawn) for the draw u of stream 156 (u unused when only the end is possible)."""
    W = fate_weights(watch_ok, host, fate)
    if W == fate["end"]:
        return 2, False
    x = u % W
    if watch_ok and x < fate["watch"]:
        return 0, True
    if host and x < (fate["watch"] if watch_ok else 0) + fate["exile"]:
        return 1, True
    return 2, True


def most_populous(towns):
    """[(u, pop)]: the largest population, then the smallest id; 0 none."""
    return min(towns, key=lambda x: (-x[1], x[0]))[0] if towns else 0


def realm_seat_place(cap_free, free_towns):
    """5.2 (and 5.1 ch 5): cap(r) when it is a free town, else the most populous free town [(u, pop)], else 0."""
    return cap_free or most_populous(free_towns)


def border_place(regions, owner, free_in, cap_free, free_towns):
    """5.1 ch 1: over the regions (ascending), the first owned by c holding a free town of c: its most populous; else
    cap(c) free; else the most populous free town of c; 0 none. owner: region -> owned by c; free_in: region ->
    [(u, pop)] of c's free towns there."""
    for r in sorted(regions):
        if owner.get(r) and free_in.get(r):
            return most_populous(free_in[r])
    return realm_seat_place(cap_free, free_towns)


def host_of(classes, pop):
    """6.3: the most populous of the first non-empty class (population, then the smallest id); 0 none."""
    for cl in classes:
        if cl:
            return min(cl, key=lambda c: (-pop[c], c))
    return 0


def telling_founded(o):
    return o % 3


def telling_bereft(o, s):
    return (o + s) % 3


def telling_seat_lost(o, h):
    return (o + h) % 3


def telling_pair(o, x):
    """137 (o + b), 140 (o + f), 141 (o + a)."""
    return (o + x) % 3


def chebyshev(a, b):
    return max(abs(a[0] - b[0]), abs(a[1] - b[1]))


def col_ok(cell, region_of_cell, r, taken, seats, spacing):
    """5.1 ch 2: the col cell lies in r, is not taken and is farther than seat_spacing from every open seat."""
    return region_of_cell == r and cell not in taken and all(chebyshev(cell, s) > spacing for s in seats)


def fill_parts(form, emblem="", place="", god=""):
    """A form with its slots filled: (name, parts); parts the literal runs and the slot values in form order."""
    vals = {"{emblem}": emblem, "{place}": place, "{god}": god}
    parts = []
    rest = form
    while rest:
        idx = [rest.find(k) for k in vals if rest.find(k) >= 0]
        i = min(idx) if idx else -1
        if i < 0:
            parts.append(rest)
            break
        if i > 0:
            parts.append(rest[:i])
        k = next(k for k in vals if rest.startswith(k, i))
        parts.append(vals[k])
        rest = rest[i + len(k):]
    parts = [x for x in parts if x]
    return "".join(parts), parts


def pick_name(attempts, place, registry, fatal_text):
    """FA-03 4.6 with FA-03a 1.6 item 2 over the attempts [(name, parts, emblem)]: (name, emblem)."""
    ok = lambda nm, parts: not f3._filtered(parts) and not f3.repeats_word_r2(nm)  # noqa: E731
    for nm, parts, em in attempts:
        if nm not in registry and ok(nm, parts):
            return nm, em
    ofs = [(nm + f3.joiner(nm) + place, parts + [f3.joiner(nm), place], em) for nm, parts, em in attempts]
    for nm, parts, em in ofs:
        if nm not in registry and ok(nm, parts):
            return nm, em
    base = next(((nm, em) for nm, parts, em in ofs if ok(nm, parts)), None)
    if base is None:
        base = (ofs[0][0], ofs[0][2])
    for k in range(2, 101):
        nm = base[0] + " " + pnr.roman(k)
        if nm not in registry:
            return nm, base[1]
    raise ValueError(fatal_text)


def pick_plain(attempts, place, registry):
    """pick_name without the name filter (the vectors; the C++ port has no filter data): registry and repeat tests,
    the " of " / " at " joiner (FA-03a 1.6 item 2: " at " when the attempt holds the word "of"), the numerals."""
    def ok(nm):
        return nm not in registry and not f3.repeats_word_r2(nm)
    for nm, _parts, em in attempts:
        if ok(nm):
            return nm, em
    ofs = [(nm + (" at " if f3.has_of_word(nm) else " of ") + place, em) for nm, _p, em in attempts]
    for nm, em in ofs:
        if ok(nm):
            return nm, em
    base = next(((nm, em) for nm, em in ofs if not f3.repeats_word_r2(nm)), ofs[0])
    for k in range(2, 101):
        if base[0] + " " + pnr.roman(k) not in registry:
            return base[0] + " " + pnr.roman(k), base[1]
    return "", ""


def hunt_founder(words, H, realm_hero, champion, alive, status, corrupted, master):
    """2.2 "Charge 6" (r2): the fit of the slayer H as the hunt order's founder, None when H founds nothing. H is a fit 1
    candidate when `hero` is in founders.hunt and H is the realm's hero, a fit 2 candidate when `champion` is in it and
    H is its champion; either way H must be alive, of status 1, not corrupted and master of no order not ended. The
    words are tried in list order (a figure is one of the two at most, so the order only matters for a bad tuning)."""
    if not H:
        return None
    for word in words:
        if word == "hero" and H == realm_hero:
            fit = 1
        elif word == "champion" and H == champion:
            fit = 2
        else:
            continue
        if alive and status == 1 and not corrupted and not master:
            return fit
    return None


def summary_pins_of(events):
    """12.2: P_O over [(id, key, fit, outcome)] ascending: every 139, then every 136 with fit 1 or 2, then every 138
    with outcome 1, each added while |P_O| < 6."""
    out = []
    for want in ("bereft", "founded", "lost"):
        for e, key, fit, outcome in sorted(events):
            if len(out) >= 6:   # FA-04 12.2 (FA-04a 3.2 is summary_pins_041)
                return out
            if want == "bereft" and key == "order_bereft":
                out.append(e)
            elif want == "founded" and key == "order_founded" and fit in (1, 2):
                out.append(e)
            elif want == "lost" and key == "order_seat_lost" and outcome == 1:
                out.append(e)
    return out


# ---------------------------------------------------------------------------
# The subsystem (3 to 9) for p3_conflict_reference.World
# ---------------------------------------------------------------------------

ORDER_OVERRIDE = None     # a full tuning (tuning_named) for the next runs; None: the root's values
PASS_COL_CELL = False     # L-O5 (O-R9): the col cell is not readable in history; a wild seat uses height_cell
HERO_ROLE_ONLY = True     # R-T5: the hero candidate is the realm's living hero of role 4 (not hero_of's champion)


class Orders:
    """OrdersSubsystem (3 to 9) for a conflict World w (installed by p3_conflict_reference.World when dat.orders is
    set: fa_04_serve.use_039)."""

    def __init__(self, w, dat, inp):
        import core_reference as cr
        self.w = w
        od = dat.orders
        self.t = dict(defaults(), **od["t"])
        self.cforms = od["cforms"]
        self.on = bool(self.t["enabled"])
        for s in STREAMS:
            w.keys[s] = cr.stream_key(inp.seed, s)
        self.inp = inp
        self.E = inp.params["span"]
        self.Y_open, self.Y_close = windows(self.E, self.t["open_permille"], self.t["close_permille"])
        self.passes = getattr(inp, "passes", None) or {}
        self.god_name = {g[0]: g[1] for g in inp.gods}
        self.o = {}               # orders_: faction -> record
        self.fought = set()       # fought_: (faction, war)
        self.masters = {}         # masters_: faction -> figure
        self.chapters = {}        # chapters_: (faction, settlement) -> opening event
        self.scanned = 0          # scanned_
        self.step_no = 0
        self.exiled_ev = {}       # figure -> its latest exiled (82), from the scans
        self.draws = {s: 0 for s in STREAMS}
        self.log = []
        self.parts_seen = 0       # FA-04a 2: parts_seen_ (the last battle whose records were read)
        if V041:                  # FA-04a 1.8: conflict reads the orders' view (set_orders); order_parts_ on the World
            w.order_view = self
            w.order_parts = []

    # --- reads
    def civ(self, c):
        return self.w.civ(c)

    def live(self, c):
        cv = self.civ(c)
        return cv["ended_year"] is None and self.w.visible(cv)

    def stl(self, u):
        return self.w.stl(u)

    def sok(self, u):
        s = self.stl(u)
        return self.w.standing(s) and self.w.visible(s)

    def owner(self, u):
        return self.stl(u)["owner_civ"]

    def cap(self, c):
        u = self.civ(c)["capital"]
        return u if u and self.sok(u) and self.owner(u) == c else 0

    def seat_towns(self):
        return {s["settlement"] for s in self.w.monsters.sites if s["kind"] == SEAT_KIND and s["ending"] == 0 and
                s["settlement"]}

    def free(self, u):
        return self.sok(u) and u not in self.seat_towns()

    def free_towns(self, c):
        st = self.seat_towns()
        return [(s["id"], s["population"]) for s in self.w.settlements
                if s["owner_civ"] == c and s["id"] not in st and self.sok(s["id"])]

    def cap_free(self, c):
        k = self.cap(c)
        return k if k and k not in self.seat_towns() else 0

    def realm_place(self, c):
        """5.2: a town place in realm c, 0 none."""
        return realm_seat_place(self.cap_free(c), self.free_towns(c))

    def pop(self, c):
        return sum(s["population"] for s in self.w.settlements if s["owner_civ"] == c and self.sok(s["id"]))

    def faith(self, c):
        """DivineView::faith(c): (faction, its god, the event that opened the row); (0, 0, 0) none."""
        pan = self.w.pantheon
        k = pan.faith_of(c) if pan is not None else 0
        if not k:
            return 0, 0, 0
        return k, pan.cults[k - 1]["god"], self.w.relations[(FACTION, k, CIV, c, "faith_of")]

    def L(self):
        return self.w.years if self.w.quiet_used is not None else None

    def blocked(self, c):
        return self.w.quiet_used is not None and self.w.quiet_events_left(c) <= 0

    def D(self, s, a, b, k):
        self.draws[s] += 1
        return self.w.draw(s, a, b, k)

    def role_of(self, ev, role):
        seqs = [q["seq"] for q in self.w.cat_by_key[ev["key"]]["roles"] if q["role"] == role]
        if not seqs:
            return []
        return [x for (_i, s, _t, x) in ev["participants"] if s == seqs[0]]

    def one(self, ev, role):
        xs = self.role_of(ev, role)
        return xs[0] if xs else 0

    def val(self, ev, name):
        vs = self.w.cat_by_key[ev["key"]]["values"]
        return ev["values"][vs.index(name) + 1] if name in vs else 0

    def region_now(self, r):
        """RenamingSubsystem::name_now: the region's latest name, else its geographic name."""
        rn = getattr(self.w, "renaming", None)
        if rn is not None:
            for row in reversed(rn.rows):
                if row[0] == r:
                    return row[2]
        return self.w.region[r]["name"]

    def ids(self, waits=True):
        """The orders not ended, ascending; waits: without those founded in this step (3.2)."""
        return sorted(o for o, x in self.o.items() if x["status"] != DISBANDED and
                      not (waits and x["step"] == self.step_no))

    def acting(self):
        """Not ended and not keeping watch, founded before this step."""
        return [o for o in self.ids() if self.o[o]["status"] != WATCH]

    def master_now(self, o):
        f = self.masters.get(o, 0)
        return f if f and self.w.figures.brief(f)["alive"] else 0

    def is_master(self, f):
        return any(self.master_now(o) == f for o in self.o if self.o[o]["status"] != DISBANDED)

    def hero_cand(self, c):
        """2.2 fit 1."""
        fv = self.w.figures
        f = fv.hero.get(c, 0) if HERO_ROLE_ONLY else fv.hero_of(c)[0]
        if not f:
            return 0
        x = fv.fig(f)
        if x["status"] != 1 or (x.get("corrupted") and x["role"] in (3, 4)) or self.is_master(f):
            return 0
        return f

    def champion_cand(self, c):
        """2.2 fit 2."""
        fv = self.w.figures
        f = fv.champion_of(c)
        if not f or fv.fig(f)["status"] != 1 or self.is_master(f):
            return 0
        return f

    def hunt_cand(self, c, H):
        """2.2 "Charge 6": (fit, H) when the slayer H founds the hunt order of c at this pass; None none."""
        fv = self.w.figures
        if not H or not fv.figure_exists(H):
            return None
        x = fv.fig(H)
        fit = hunt_founder(self.t["founders"]["hunt"], H, fv.hero.get(c, 0), fv.champion_of(c), fv.brief(H)["alive"],
                           x["status"], bool(x.get("corrupted")), self.is_master(H))
        return None if fit is None else (fit, H)

    def founder_of(self, ch, c, en=None):
        """2.2: (fit, figure or 0 for an unrecorded reign) of the first candidate of founders(ch); None none. Charge 6:
        the entry's slayer only."""
        fv = self.w.figures
        if ch == HUNT:
            return self.hunt_cand(c, en["hero"])
        for word in self.t["founders"][CHARGES[ch - 1]]:
            if word == "ruler":
                L = fv.lines.get(c)
                if L is not None and L["s"] <= self.w.year:   # L-O8: the reign has begun by the founding year
                    return 0, (L["f"] or 0)
            elif word == "hero":
                f = self.hero_cand(c)
                if f:
                    return 1, f
            elif word == "champion":
                f = self.champion_cand(c)
                if f:
                    return 2, f
        return None

    # --- the steps (3.2)
    def t4(self):
        self.step_no += 1
        if self.on:
            self.run(full=True)

    def q4(self):
        self.step_no += 1
        if self.on:
            self.run(full=True)

    def t6(self):
        if not self.on:
            return
        if V042 and self.w.year != self.E - 1:   # FA-05 1 (H1): every tick year's T6 runs step 5 only
            self.fight_041()
            return
        if self.w.year != self.E - 1:
            return
        self.run(full=False)

    def run(self, full):
        occ, bats = self.scan()
        self.chapter_closings()
        self.realms_fallen(t6=not full)
        self.seats_lost()
        if full:
            if V042:
                pass                  # FA-05 1 (H1): step 5 runs in T6 only
            elif V041:
                self.fight_041()      # FA-04a 2: from conflict's records (1.6)
            else:
                self.fight(bats)
            self.masters_step()
            self.chapters_open()
            self.foundings(occ)
            if self.w.year >= self.Y_close:
                self.record_founding()
        else:
            if V042:
                self.fight_041()      # FA-05 1: T6 in E - 1 runs 1, 2, 3, 4, then 5 (then the record founding)
            self.record_founding()

    # --- 3.3 the scan
    def scan(self):
        w = self.w
        occ, bats = [], []
        last = len(w.events)
        wars_by_end = {}
        for war in w.wars:
            if war.get("end_event"):
                wars_by_end.setdefault(war["end_event"], war)
        for e in range(self.scanned + 1, last + 1):
            ev = w.events[e - 1]
            k = ev["key"]
            if k == "exiled":
                self.exiled_ev[self.one(ev, "figure")] = e
            if k in BATTLE_KEYS:
                bats.append(e)
            if ev["year"] < self.Y_open:
                continue
            if k in END_KEYS:
                war = wars_by_end.get(e)
                if war is not None and war["end_event"] == e:
                    yrs = ev["year"] - war["start"]
                    if great_war(war["won"][war["a"]] + war["won"][war["b"]], yrs, self.t["great_war_battles"],
                                 self.t["great_war_years"]):
                        occ.append(dict(e=e, c=war["a"], ch=1, war=war, foe=war["b"]))
                        occ.append(dict(e=e, c=war["b"], ch=1, war=war, foe=war["a"]))
            elif k in BATTLE_KEYS and k != "battle":
                p = self.val(ev, "pass")
                if p:
                    occ.append(dict(e=e, c=self.one(ev, "winner"), ch=2, pass_id=p, region=ev["region"]))
            elif k == "divine_champion":
                occ.append(dict(e=e, c=self.one(ev, "civilization"), ch=3, god=self.one(ev, "actor"), site=0))
            elif k == "divine_mark" and self.val(ev, "profane") == 0:
                occ.append(dict(e=e, c=self.one(ev, "civilization"), ch=3, god=self.one(ev, "actor"),
                                site=self.one(ev, "site")))
            elif k == "cult_adopted":
                occ.append(dict(e=e, c=self.one(ev, "civilization"), ch=3, god=self.one(ev, "god"),
                                site=self.one(ev, "site")))
            elif k in ("deep_sealed", "warren_sealed"):
                occ.append(dict(e=e, c=self.one(ev, "civilization"), ch=4, lair=self.one(ev, "lair"),
                                stl=ev["settlement"]))
            elif k == "monster_slain_by_hero":   # 4.1 r2: ch 6, the realm is the slayer's
                occ.append(dict(e=e, c=self.one(ev, "slayer"), ch=HUNT, hero=self.one(ev, "hero"),
                                monster=self.one(ev, "monster")))
            elif k == "artifact_made" and w.artifacts is not None:
                a = self.one(ev, "artifact")
                if 1 <= a <= len(w.artifacts.arts) and w.artifacts.cls(w.artifacts.arts[a - 1]) in (3, 4):
                    occ.append(dict(e=e, c=self.one(ev, "civilization"), ch=5, artifact=a))
        self.scanned = last
        if V042 and self.t.get("late_window", 0):   # FA-05 10 (C1): an entry only from Y_open(c)
            occ = [en for en in occ if en["c"] and w.events[en["e"] - 1]["year"] >= self.window_c(en["c"])[0]]
        return occ, bats

    def window_c(self, c):
        """FA-05 10 (C1): (Y_open(c), Y_close(c)); the world's window unless late_window and A > Y_open."""
        if not (V042 and self.t.get("late_window", 0)) or not c:
            return self.Y_open, self.Y_close
        A = self.w.race[self.civ(c)["race"]][10]
        if A is None or A <= self.Y_open:
            return self.Y_open, self.Y_close
        return (A + (self.E - A) * self.t["open_permille"] // 1000, A + (self.E - A) * self.t["close_permille"] // 1000)

    # --- rows
    def latest(self, o, e):
        self.o[o]["latest"] = max(self.o[o]["latest"], e)

    def open_chapter(self, o, u, e):
        self.w.open_rel((FACTION, o, SETTLEMENT, u, "chapter"), e)
        self.chapters[(o, u)] = e

    def close_chapter(self, o, u, e):
        self.w.close_rel((FACTION, o, SETTLEMENT, u, "chapter"), e)
        del self.chapters[(o, u)]

    def state(self, o, status, ended_year=None, ending_event=0, ending=0):
        """PantheonSubsystem::order_state_seam."""
        if (status == DISBANDED) != (ending == ENDING_DISBANDED) or status not in (1, 3, 4, 5):
            _pcr().fatal("history: pantheon: order_state_seam: faction %d" % o)
        x = self.o[o]
        x["status"], x["ended_year"], x["ending_event"], x["ending"] = status, ended_year, ending_event, ending
        x["entry"]["row"] = self.row(o)

    def row(self, o):
        x = self.o[o]
        return (o, x["name"], ORDER_KIND, x["civ"], x["god"], x["founder"], x["first_seat"], x["year"], x["event"],
                x["ended_year"], x["ending_event"], x["ending"], x["status"], x["ch"])

    def open_seat(self, h, name, P, c, e):
        m = self.w.monsters
        if h != len(m.sites) + 1:
            _pcr().fatal("history: monsters: open_site: site %d of kind 9 is not the next site" % h)
        m.sites.append(dict(id=h, name=name, kind=SEAT_KIND, region=P["region"], x=P["x"], y=P["y"],
                            settlement=P["settlement"], founder=c, monster=0, origin_year=self.w.year, origin_event=e,
                            ended_year=None, ending_event=0, ending=0, hostile=None))

    def town(self, u):
        s = self.stl(u)
        return dict(region=s["region"], x=s["x"], y=s["y"], settlement=u)

    def disband(self, o, e):
        """6.1 outcome 2, 6.2 outcome 1: close serves (when open), sworn and every open chapter with e; state 3."""
        w = self.w
        x = self.o[o]
        if x["serves"]:
            w.close_rel((FACTION, o, CIV, x["serves"], "serves"), e)
            x["serves"] = 0
        w.close_rel((FACTION, o, x["target"][0], x["target"][1], "sworn"), e)
        for (o2, u) in sorted(self.chapters):
            if o2 == o:
                self.close_chapter(o, u, e)
        self.state(o, DISBANDED, w.year, e, ENDING_DISBANDED)

    # --- 9.2 chapter closings
    def chapter_closings(self):
        w = self.w
        for (o, u) in sorted(self.chapters):
            x = self.o[o]
            if x["status"] == DISBANDED:
                continue
            s = self.stl(u)
            op = self.chapters[(o, u)]
            if not w.standing(s):
                ev = s["ruin_event"] or s["owner_event"]
            else:
                ow = s["owner_civ"]
                _k, god, fe = self.faith(ow) if ow else (0, 0, 0)
                if ow and god == x["god"]:
                    continue
                ev = fe if (ow and fe > op) else s["owner_event"]
            if ev < op:
                continue   # an ending event older than the row's opening waits (FA-02 7.1)
            self.close_chapter(o, u, ev)
            self.log.append((w.year, "chapter closed", o, u, ev))

    # --- 6.3 the host
    def host(self, o, s, x_ev):
        w = self.w
        ev = w.events[x_ev - 1] if x_ev else None
        bar = set(self.role_of(ev, "conqueror") + self.role_of(ev, "taker")) if ev is not None else set()
        C = [c for c in w.avc() if c != s and c not in bar and self.realm_place(c)]
        rs = self.civ(s)["race"]
        cl1 = [c for c in C if self.faith(c)[1] == self.o[o]["god"]] if self.o[o]["ch"] == 3 else []
        cl2 = [c for c in C if self.civ(c)["race"] == rs]
        rr = getattr(w, "race_relations", None)
        cl3 = [c for c in C if rr is not None and self.civ(c)["race"] != rs and
               rr.band(self.civ(c)["race"], rs) == 2]
        return host_of((cl1, cl2, cl3), {c: self.pop(c) for c in C})

    # --- 6.1 realms fallen
    def realms_fallen(self, t6=False):
        w, t = self.w, self.t
        m = w.monsters
        for o in self.acting():
            x = self.o[o]
            s = x["serves"]
            if not s or self.civ(s)["ended_year"] is None:
                continue
            if not t6 and self.blocked(s):
                continue
            xe = self.civ(s)["ending_event"]
            H = m.site(x["seat"])
            hs = H["settlement"]
            watch_ok = H["ending"] == 0 and (hs == 0 or not w.standing(self.stl(hs)) or self.owner(hs) == 0)
            hc = self.host(o, s, xe)
            W = fate_weights(watch_ok, hc, t["fate"])
            u = self.D("hist.orders.fate", o, xe, 0) if W != t["fate"]["end"] else 0
            out, _drawn = fate_outcome(watch_ok, hc, t["fate"], u)
            h2, P = 0, None
            if out == 1:
                P = self.new_seat_place(hc) if V041 else self.realm_place(hc)   # FA-04a 3.4
                if not P:
                    out = 2
                else:
                    h2 = m.next_site_id() if hasattr(m, "next_site_id") else len(m.sites) + 1
            ps = (("order", FACTION, o), ("civilization", CIV, s), ("former", SITE, x["seat"]))
            if out == 1:
                ps += (("host", CIV, hc), ("site", SITE, h2))
            e = w.append("order_bereft", region=H["region"], settlement=hs, participants=ps,
                         values=(out, telling_bereft(o, s)), causes=(xe,))
            self.latest(o, e)
            w.close_rel((FACTION, o, CIV, s, "serves"), e)
            x["serves"] = 0
            if out == 0:
                self.state(o, WATCH)
            elif out == 1:
                m.end_site(x["seat"], e, SITE_ABANDONED, year=w.year)
                name = self.seat_name(o, h2, self.town(P))
                self.open_seat(h2, name, self.town(P), hc, e)
                w.open_rel((FACTION, o, CIV, hc, "serves"), e)
                x["serves"], x["seat"] = hc, h2
                self.state(o, EXILE)
            else:
                if H["ending"] == 0:
                    m.end_site(x["seat"], e, SITE_ABANDONED, year=w.year)
                self.disband(o, e)
            self.log.append((w.year, "bereft", o, s, out, hc, e))

    # --- 6.2 seats lost
    def seats_lost(self):
        w = self.w
        m = w.monsters
        for o in self.acting():
            x = self.o[o]
            s = x["serves"]
            if not s or self.civ(s)["ended_year"] is not None:
                continue
            H = m.site(x["seat"])
            if H["ending"] != 0:
                continue
            hs = H["settlement"]
            how, xe, taker = None, 0, 0
            if hs:
                st = self.stl(hs)
                if not w.standing(st):
                    how, xe = 0, (st["ruin_event"] or st["owner_event"])
                elif st["owner_civ"] != s:
                    how, xe, taker = 1, st["owner_event"], st["owner_civ"]
            else:
                ow, oe = w.owner[H["region"]]
                if ow != s:
                    how, xe, taker = 2, oe, ow
            if how is None:
                continue
            if xe and xe < H["origin_event"]:
                continue   # R-T9: an ending event older than the seat's origin event waits
            if self.blocked(s):
                continue
            P = self.new_seat_place(s) if V041 else self.realm_place(s)   # FA-04a 3.4
            out = 0 if P else 1
            h2 = (m.next_site_id() if hasattr(m, "next_site_id") else len(m.sites) + 1) if out == 0 else 0
            cause = xe or x["latest"]
            ps = (("order", FACTION, o), ("civilization", CIV, s), ("former", SITE, x["seat"]))
            if out == 0:
                ps += (("site", SITE, h2),)
            if taker:
                ps += (("taker", CIV, taker),)
            vals = (how, out, telling_seat_lost(o, x["seat"]))
            if V041:   # FA-04a 3.3: the value `ruin` (the seat town's settlement.ending when how is 0)
                vals += (ruin_value(how, w.ending_now(self.stl(hs)) if (how == 0 and hs) else 0),)
            e = w.append("order_seat_lost", region=H["region"], settlement=hs, participants=ps,
                         values=vals, causes=(cause,))
            self.latest(o, e)
            m.end_site(x["seat"], e, SITE_TAKEN, year=w.year)
            if out == 0:
                name = self.seat_name(o, h2, self.town(P))
                self.open_seat(h2, name, self.town(P), s, e)
                x["seat"] = h2
            else:
                self.disband(o, e)
            self.log.append((w.year, "seat lost", o, how, out, e))

    # --- 7 fought
    def fight(self, bats):
        w = self.w
        for b in bats:
            ev = w.events[b - 1]
            win, lose = self.one(ev, "winner"), self.one(ev, "loser")
            wars = [c for c in ev["causes"] if w.events[c - 1]["key"] == "war_declared"]
            war = min(wars) if wars else 0
            for o in self.acting():
                x = self.o[o]
                p = x["serves"]
                if p not in (win, lose) or not p:
                    continue
                r = w.monsters.site(x["seat"])["region"]
                br = ev["region"]
                if not (br == r or (min(br, r), max(br, r)) in w.border):
                    continue
                if war == 0 or (o, war) in self.fought:
                    continue
                if self.blocked(p):
                    continue
                mf = self.master_now(o)
                ps = (("order", FACTION, o), ("civilization", CIV, p), ("enemy", CIV, lose if p == win else win))
                if mf:
                    ps += (("master", FIGURE, mf),)
                e = w.append("order_fought", region=br, participants=ps,
                             values=(1 if p == win else 0, 1 if br == r else 0, telling_pair(o, b)), causes=(b,))
                self.latest(o, e)
                self.fought.add((o, war))
                self.log.append((w.year, "fought", o, b, war, e))

    # --- 8 masters
    def masters_step(self):
        w, t = self.w, self.t
        fv = w.figures
        for o in self.acting():
            x = self.o[o]
            s = x["serves"]
            if not s:
                continue
            mf = self.masters[o]
            fb = fv.fig(mf)
            if fv.brief(mf)["alive"] and fb["status"] != 2:
                continue
            C = []
            if x["ch"] == 3:
                f = self.champion_cand(s)
                if f:
                    C.append((2, f))
            f = self.hero_cand(s)
            if f:
                C.append((1, f))
            if not C:
                continue
            if self.blocked(s):
                continue
            if not chance_pm(self.D("hist.orders.master", o, 0, 0), quiet_p(t["master_permille"], self.L())):
                continue
            fit, f = C[0]
            de = fb["death_event"]
            cause = de or self.exiled_ev.get(mf, 0) or x["event"]
            ps = (("order", FACTION, o), ("figure", FIGURE, f), ("civilization", CIV, s))
            vals = (fit, telling_pair(o, f))
            if V041:   # FA-04a 3.7: role `former` (masters_[o]) and value `vacancy` from the cause's kind
                ps += (("former", FIGURE, mf),)
                vals += (vacancy_of(w.events[cause - 1]["key"]),)
            e = w.append("order_master", participants=ps, values=vals, causes=(cause,))
            self.latest(o, e)
            self.masters[o] = f
            x["masters"].append(f)
            self.log.append((w.year, "master", o, f, fit, e))

    # --- 9.1 chapters
    def chapters_open(self):
        w, t = self.w, self.t
        for o in self.acting():
            x = self.o[o]
            if x["ch"] != 3:
                continue
            if sum(1 for (o2, _u) in self.chapters if o2 == o) >= t["chapter_max"]:
                continue
            for a in w.avc():
                if a == x["serves"] or self.faith(a)[1] != x["god"]:
                    continue
                k = self.cap(a)
                if not k or any(o2 == o and self.owner(u) == a for (o2, u) in self.chapters):
                    continue
                if self.blocked(a):
                    continue
                if not chance_pm(self.D("hist.orders.chapter", o, a, 0), quiet_p(t["chapter_permille"], self.L())):
                    continue
                st = self.stl(k)
                e = w.append("order_chapter", region=st["region"], settlement=k,
                             participants=(("order", FACTION, o), ("civilization", CIV, a), ("settlement", SETTLEMENT, k),
                                           ("god", GOD, x["god"])),
                             values=(telling_pair(o, a),), causes=tuple(sorted({self.faith(a)[2], x["event"]} - {0})))
                self.latest(o, e)
                self.open_chapter(o, k, e)
                self.log.append((w.year, "chapter", o, a, k, e))
                break

    # --- 5.1 the seat place
    def place(self, en, c):
        """5.1: a place dict(region, x, y, settlement) or None."""
        w = self.w
        ch = en["ch"]
        if ch == 1:
            war = en.get("war")
            regs = sorted(war["fought"]) if war else []
            ft = self.free_towns(c)
            free_in = {}
            for u, p in ft:
                free_in.setdefault(self.stl(u)["region"], []).append((u, p))
            u = border_place(regs, {r: w.owner[r][0] == c for r in regs}, free_in, self.cap_free(c), ft)
            return self.town(u) if u else None
        if ch == 2:
            r = en["region"]
            if w.owner[r][0] != c:
                return None
            m = w.monsters
            seats = [(s["x"], s["y"]) for s in m.sites if s["kind"] == SEAT_KIND and s["ending"] == 0]
            pc = self.passes.get(en["pass_id"]) if PASS_COL_CELL else None
            if pc is not None:
                n = self.inp.map_size
                reg = self.inp.peoples_layers()["region"]
                if col_ok(pc, reg[pc[1] * n + pc[0]], r, m.taken(), seats, self.t["seat_spacing"]):
                    return dict(region=r, x=pc[0], y=pc[1], settlement=0)
            import p5_06_figures_reference as p506
            cell = p506.height_cell(m, r, seats, self.t["seat_spacing"])
            return dict(region=r, x=cell[0], y=cell[1], settlement=0) if cell is not None else None
        if ch == 3:
            sid = en.get("site", 0)
            if sid:
                u = self.w.monsters.site(sid)["settlement"]
                if u and self.owner(u) == c and self.free(u):
                    return self.town(u)
            k = self.cap_free(c)
            return self.town(k) if k else None
        if ch == 4:
            u = en.get("stl", 0)
            if u and self.owner(u) == c and self.free(u):
                return self.town(u)
            return None
        u = self.realm_place(c)
        return self.town(u) if u else None

    # --- 4.2 foundings
    def counts(self, c):
        serving = [o for o in self.o if self.o[o]["status"] != DISBANDED and self.o[o]["serves"] == c]
        return serving

    def foundings(self, occ):
        w, t = self.w, self.t
        Y = w.year
        done = set()
        for en in occ:
            c, ch = en["c"], en["ch"]
            lo, hi = self.window_c(c) if V042 else (self.Y_open, self.Y_close)   # FA-05 10 (C1)
            if not (lo <= Y < hi):
                continue
            if not c or not self.live(c) or c in done:
                continue
            serving = self.counts(c)
            if len(serving) >= t["realm_orders_max"] or len(self.o) >= t["world_orders_max"]:
                continue
            if any(self.o[o]["ch"] == ch for o in serving):
                continue
            if ch == 3 and any(self.o[o]["god"] == en["god"] for o in serving):
                continue
            if ch == 4 and any(x["target"] == (SITE, en["lair"]) and x["ch"] == 4 for x in self.o.values()):
                continue
            if ch == 5 and any(x["target"] == (ARTIFACT, en["artifact"]) for x in self.o.values()):
                continue
            F = self.founder_of(ch, c, en)
            if F is None:
                continue
            P = self.place(en, c)
            if P is None:
                continue
            if self.blocked(c):
                continue
            p = t["found_permille"][CHARGES[ch - 1]]
            if chance_pm(self.D("hist.orders.found", en["e"], c, ch), p):
                self.found(ch, F, c, P, en, record=0)
                done.add(c)

    # --- 4.4 the record founding
    def record_founding(self):
        w = self.w
        if self.o:
            return
        fv = w.figures
        C = [c for c in w.avc() if self.cap(c) and fv.lines.get(c) is not None and fv.lines[c]["s"] <= w.year]
        if not C:
            return
        c = min(C, key=lambda c: (-self.pop(c), c))
        ended = [war for war in w.wars if war.get("end_event") and not war["open"] and c in (war["a"], war["b"])]
        war = max(ended, key=lambda q: q["end_event"]) if ended else None
        en = dict(e=war["end_event"] if war else self.civ(c)["founding_event"], c=c, ch=1, war=war,
                  foe=(war["b"] if war["a"] == c else war["a"]) if war else 0)
        P = self.place(en, c)
        if P is None or self.blocked(c):
            return
        L = fv.lines.get(c)
        self.found(1, (0, L["f"] or 0), c, P, en, record=1)

    # --- 4.3 the writes
    def found(self, ch, F, c, P, en, record):
        w = self.w
        fv, pan, m = w.figures, w.pantheon, w.monsters
        fit, f = F
        o = len(pan.cults) + 1
        h = len(m.sites) + 1
        if fit == 0 and not f:
            f = fv.next_figure_id()
        god = en.get("god", 0) if ch == 3 else 0
        place = self.stl(P["settlement"])["name"] if P["settlement"] else self.region_now(P["region"])
        name, emblem = self.order_name(o, c, ch, place, self.god_name.get(god, ""))
        x = dict(id=o, ch=ch, civ=c, god=god, name=name, emblem=emblem, seat=h, first_seat=h, serves=c, year=w.year,
                 event=0, step=self.step_no, founder=f, status=SERVING, ended_year=None, ending_event=0, ending=0,
                 latest=0, masters=[], fit=fit, record=record)
        self.o[o] = x
        sname = self.seat_name(o, h, P)
        ps = [("order", FACTION, o), ("founder", FIGURE, f), ("civilization", CIV, c), ("site", SITE, h)]
        if ch == 3:
            ps.append(("god", GOD, god))
            if en.get("site"):
                ps.append(("guarded", SITE, en["site"]))
        if ch == 4:
            ps.append(("guarded", SITE, en["lair"]))
        if ch == 5:
            ps.append(("artifact", ARTIFACT, en["artifact"]))
        if ch == 1 and en.get("foe"):
            ps.append(("foe", CIV, en["foe"]))
        if ch == HUNT:
            ps.append(("monster", MONSTER, en["monster"]))
        vals = (ch, fit, record, telling_founded(o))
        if V041:   # FA-04a 3.1: the value `war` from the founding's cause
            ce = w.events[en["e"] - 1] if en["e"] else None
            vals += (war_value(ch, record, ce["key"] if ce else "", self.one(ce, "winner") if ce else 0,
                               self.one(ce, "loser") if ce else 0, c),)
        e = w.append("order_founded", region=P["region"], settlement=P["settlement"], participants=tuple(ps),
                     values=vals, causes=(en["e"],))
        x["event"] = x["latest"] = e
        if fit == 0:
            self.found_order(f, c, e)
        self.open_seat(h, sname, P, c, e)
        entry = dict(id=o, kind=ORDER_KIND, name=name, god=0, civ=c, founder=f, seat=h, founded=w.year, event=e,
                     status=0, ended=None, ending_event=0, ending=0, sanctum=0, serial=w.serial, prophet=False, row=None)
        x["entry"] = entry
        entry["row"] = self.row(o)
        pan.cults.append(entry)
        target = {1: (CIV, c), 2: (SITE, h), 3: (GOD, god), 4: (SITE, en.get("lair", 0)),
                  5: (ARTIFACT, en.get("artifact", 0)), 6: (CIV, c)}[ch]
        x["target"] = target
        w.open_rel((FACTION, o, target[0], target[1], "sworn"), e)
        w.open_rel((FACTION, o, CIV, c, "serves"), e)
        self.masters[o] = f
        x["masters"].append(f)
        self.log.append((w.year, "founded", o, ch, fit, f, c, record, e))

    def found_order(self, f, c, e):
        """FiguresSubsystem::found_order (3.4)."""
        fv = self.w.figures
        L = fv.lines.get(c)
        if L is None or self.civ(c)["ended_year"] is not None:
            _pcr().fatal("history: figures: found_order: civilization %d" % c)
        if L["f"]:
            if L["f"] != f:
                _pcr().fatal("history: figures: found_order: the ruler named is not figure %d" % f)
        else:
            if f != fv.next_figure_id():
                _pcr().fatal("history: figures: found_order: figure %d is not the next id" % f)
            fv.name_by_deed(c, e)
            if L["f"] != f:
                _pcr().fatal("history: figures: found_order: the reign was not recorded as figure %d" % f)
        fv.fig(f)["order"] = 1

    # --- FA-04a 1.2: the view conflict reads (OrderBattleView)
    def side_battle_max(self):
        return self.t.get("side_battle_max", 0) if self.on else 0

    def battle_terms(self, c, R):
        """FA-04a 1.2: [dict(order, strength, service_event, at_seat)] in ascending faction id; no draw."""
        w, t = self.w, self.t
        if not self.on or not t.get("side_battle_max", 0) or not c:
            return []
        out = []
        for o in sorted(self.o):
            x = self.o[o]
            if x["status"] in (DISBANDED, WATCH) or x["serves"] != c:
                continue
            if x["entry"]["serial"] >= w.serial:          # item 2: created in an earlier step than the battle's
                continue
            H = w.monsters.site(x["seat"])
            if H["ending"] != 0:
                continue
            r = H["region"]
            if H["settlement"]:                             # item 3: held
                st = self.stl(H["settlement"])
                if not w.standing(st) or st["owner_civ"] != c:
                    continue
            elif w.owner[r][0] != c:
                continue
            if not (R == r or (min(R, r), max(R, r)) in w.border):   # item 4: near
                continue
            if V042 and x["ch"] == HUNT and t.get("hunt_seat_only", 0) and R != r:   # FA-05 11 (C2): its seat only
                continue
            mf = self.master_now(o)
            b = order_strength(t, R == r, bool(mf) and self.w.figures.fig(mf)["status"] == 1)
            if b == 0:
                continue
            out.append(dict(order=o, strength=b, service_event=w.relations[(FACTION, o, CIV, c, "serves")],
                            at_seat=R == r))
        return out

    # --- FA-04a 2: the 137 from conflict's records
    def fight_041(self):
        w = self.w
        recs = [p for p in getattr(w, "order_parts", []) if p["battle"] > self.parts_seen]
        groups = []
        for p in recs:
            if not groups or (groups[-1][0]["battle"], groups[-1][0]["civ"]) != (p["battle"], p["civ"]):
                groups.append([p])
            else:
                groups[-1].append(p)
        for g in groups:
            cand = [r for r in g if r["order"] in self.o and self.o[r["order"]]["status"] not in (DISBANDED, WATCH) and
                    self.o[r["order"]]["serves"] == r["civ"] and (r["order"], r["war"]) not in self.fought and
                    (r["decisive"] or r["at_seat"])]
            if not cand:
                continue
            r = fought_pick(cand)
            if not V042 and self.blocked(r["civ"]):   # FA-05 1: the Q4 budget line is removed (no 137 in Q4)
                continue
            o, b = r["order"], r["battle"]
            mf = self.master_now(o)
            ps = (("order", FACTION, o), ("civilization", CIV, r["civ"]), ("enemy", CIV, r["enemy"]))
            if mf:
                ps += (("master", FIGURE, mf),)
            vals = (1 if r["won"] else 0, 1 if r["at_seat"] else 0, telling_pair(o, b), 1 if r["decisive"] else 0,
                    r["strength"])
            if V042:   # FA-05 5.1: clause
                vals += (clause_of(vals[1], vals[2]),)
            e = w.append("order_fought", region=w.events[b - 1]["region"], participants=ps, values=vals, causes=(b,))
            self.latest(o, e)
            self.fought.add((o, r["war"]))
            self.log.append((w.year, "fought", o, b, r["war"], e))
        if recs:
            self.parts_seen = max(p["battle"] for p in recs)

    # --- FA-04a 3.4: a new seat away from the front
    def exposed(self, u, c):
        w = self.w
        enemies = {war["b"] if war["a"] == c else war["a"] for war in w.wars if war["open"] and c in (war["a"], war["b"])}
        if not enemies:
            return False
        r = self.stl(u)["region"]
        return any(w.owner[q][0] in enemies for q in [r] + self.neighbours(r))

    def neighbours(self, r):
        nb = getattr(self, "_nb", None)
        if nb is None:
            nb = self._nb = {}
            for a, b in sorted(self.w.border):
                nb.setdefault(a, []).append(b)
                nb.setdefault(b, []).append(a)
        return nb.get(r, [])

    def new_seat_place(self, c):
        cf = self.cap_free(c)
        towns = [(u, p, self.exposed(u, c)) for u, p in self.free_towns(c)]
        u = new_seat_choice(cf, self.exposed(cf, c) if cf else False, towns)
        self.log.append((self.w.year, "new seat", c, u, any(not x for _u, _p, x in towns)))
        return u

    # --- 4.6 names
    def forms(self, c, field, default):
        ck = self.w.culture[self.civ(c)["culture"]][1]
        return list(self.cforms.get(ck, {}).get(field) or self.t[default])

    def order_name(self, o, c, ch, place, god_name):
        w = self.w
        forms = self.forms(c, "order_holy_forms" if ch == 3 else "order_forms",
                           "default_holy_forms" if ch == 3 else "default_forms")
        ems = self.t["emblems"][CHARGES[ch - 1]]
        att = []
        if V041:   # FA-04a 3.6: attempts 0 to 15 also refuse an emblem an earlier order holds (reading T-A5)
            used = {x["emblem"] for x in self.o.values()}
            for tt in range(16):
                form = forms[self.D("hist.orders.name", o, tt, 0) % len(forms)]
                em = ems[self.D("hist.orders.name", o, tt, 1) % len(ems)]
                nm, parts = fill_parts(form, em, place, god_name)
                if emblem_ok(tt, em, used) and nm not in w.registry and not f3._filtered(parts) and \
                        not f3.repeats_word_r2(nm):
                    w.registry.add(nm)
                    self.log.append((w.year, "emblem", o, tt, em))
                    return nm, em
            t0 = 16
        else:
            t0 = 0
        for tt in range(t0, t0 + 16):
            form = forms[self.D("hist.orders.name", o, tt, 0) % len(forms)]
            em = ems[self.D("hist.orders.name", o, tt, 1) % len(ems)]
            nm, parts = fill_parts(form, em, place, god_name)
            att.append((nm, parts, em))
            if nm not in w.registry and not f3._filtered(parts) and not f3.repeats_word_r2(nm):
                break
        name, emblem = pick_name(att, place, w.registry, "history: orders: no name for order %d" % o)
        if V041:
            self.log.append((w.year, "emblem", o, 16, emblem))
        w.registry.add(name)
        return name, emblem

    def seat_name(self, o, h, P):
        """4.6 seats: the order's founding culture's seat forms (reading R-T7), the order's emblem."""
        w = self.w
        x = self.o[o]
        forms = self.forms(x["civ"], "order_seat_forms", "default_seat_forms")
        place = self.stl(P["settlement"])["name"] if P["settlement"] else self.region_now(P["region"])
        att = []
        for tt in range(16):
            form = forms[self.D("hist.orders.seat_name", h, tt, 0) % len(forms)]
            nm, parts = fill_parts(form, x["emblem"], place)
            att.append((nm, parts, x["emblem"]))
            if nm not in w.registry and not f3._filtered(parts) and not f3.repeats_word_r2(nm):
                break
        name, _em = pick_name(att, place, w.registry, "history: orders: no name for seat %d" % h)
        w.registry.add(name)
        return name


def _pcr():
    import p3_conflict_reference as pcr
    return pcr


def faction_rows(pan):
    """The faction rows in id order: cults (subkind 0), guilds and orders as their entries hold them."""
    out = []
    for k in pan.cults:
        if k.get("kind") in (f3.GUILD_KIND, ORDER_KIND):
            out.append(tuple(k["row"]))
        else:
            out.append((k["id"], k["name"], 1, k["civ"], k["god"], k["founder"], k["seat"], k["founded"], k["event"],
                        k["ended"], k["ending_event"], k["ending"], k["status"], 0))
    return out


# ---------------------------------------------------------------------------
# The rows of a world (13.2, 16, 14.1)
# ---------------------------------------------------------------------------

rows_of_db = f3.rows_of_db


class Rows(f3.Rows):
    """f3.Rows with the order reads."""

    def __init__(self, res):
        super().__init__(res)
        self.orders = {f[0]: f for f in res.get("faction", []) if f[2] == ORDER_KIND}
        self.seats = {s[0]: s for s in res.get("site", []) if s[2] == SEAT_KIND}

    def order_rows(self, kind, o=None):
        return [q for q in self.rows(kind) if q[0] == FACTION and q[1] in self.orders and (o is None or q[1] == o)]

    def order_events(self, o=None):
        out = []
        for kid in sorted(KEY):
            for e in self.of(KEY[kid]):
                if o is None or self.one(e, "order") == o:
                    out.append(e)
        return sorted(out)

    def serves_at_end(self, o):
        q = [r for r in self.order_rows("serves", o) if r[6] is None]
        return q[0][3] if q else 0

    def in_force_year(self, q, y):
        return q[5] <= y and (q[6] is None or q[6] > y)

    def serves_at(self, o, y):
        q = [r for r in self.order_rows("serves", o) if self.in_force_year(r, y)]
        return q[-1][3] if q else 0

    def seat_at(self, o, y):
        for s in sorted(self.seats.values()):
            if self.seat_order(s[0]) == o and s[9] <= y and (s[11] is None or s[11] > y):
                return s[0]
        return 0

    def seat_order(self, sid):
        s = self.seats.get(sid)
        if s is None:
            return 0
        return self.one(s[10], "order")

    def master_at(self, o, y):
        """1's M(o, Y) from rows."""
        cands = [e for e in self.of("order_founded", "order_master") if self.one(e, "order") == o and self.year(e) <= y]
        if not cands:
            return 0
        e = max(cands)
        f = self.one(e, "founder") if self.key(e) == "order_founded" else self.one(e, "figure")
        fr = self.fig.get(f)
        if fr is None:
            return 0
        return f if fr[10] is None or fr[10] > y else 0


def ev_at(e):
    return "corrupt table 'event': row %d: " % e


def rel_at(q):
    return "corrupt table 'relation': row (%d, %d, %d, %d, %s, %d): " % (q[0], q[1], q[2], q[3], q[4], q[5])


def fac_at(o):
    return "corrupt table 'faction': row %d: " % o


def site_at(s):
    return "corrupt table 'site': row %d: " % s


def reader_problems(w, first=False):
    """13.2 O1 to O13 in the spec's order (reading R-T3 for the message prefixes, FA-03 12.2's form)."""
    out = []

    def done():
        return first and out
    oath = {}
    for o, f in sorted(w.orders.items()):
        sub, god, fd, seat, fy, fe = f[13], f[4], f[5], f[6], f[7], f[8]
        ok = 1 <= sub <= 6 and (god != 0) == (sub == 3) and w.key(fe) == "order_founded" and \
            w.one(fe, "order") == o and w.year(fe) == fy and w.val(fe, "charge") == sub and \
            w.one(fe, "founder") == fd and seat in w.seats and w.seats[seat][10] == fe
        if not ok:
            out.append(fac_at(o) + "order fa%d columns do not fit its founding" % o)
            if done():
                return out
    for o, f in sorted(w.orders.items()):
        st, end, ee, ey = f[12], f[11], f[10], f[9]
        if st not in (1, 3, 4, 5):
            ok = False
        elif st == 3:
            k = w.key(ee)
            ok = end == 3 and w.one(ee, "order") == o and w.year(ee) == ey and (
                (k == "order_seat_lost" and w.val(ee, "outcome") == 1) or
                (k == "order_bereft" and w.val(ee, "outcome") == 2))
        else:
            ok = end == 0 and ey is None and ee == 0
        if not ok:
            out.append(fac_at(o) + "order fa%d state does not fit its events" % o)
            if done():
                return out
    sworn = w.order_rows("sworn")
    per = {}
    for q in sworn:
        per.setdefault(q[1], []).append(q)
    for q in sorted(w.rows("sworn")):
        o = q[1]
        f = w.orders.get(o) if q[0] == FACTION else None
        ok = f is not None and len(per.get(o, [])) == 1
        if ok:
            fe = f[8]
            want = {1: (CIV, w.one(fe, "civilization")), 2: (SITE, w.one(fe, "site")), 3: (GOD, w.one(fe, "god")),
                    4: (SITE, w.one(fe, "guarded")), 5: (ARTIFACT, w.one(fe, "artifact")),
                    6: (CIV, w.one(fe, "civilization"))}.get(f[13])
            ok = q[7] == fe and (q[2], q[3]) == want and (q[8] == 0 or q[8] == f[10])
        if not ok:
            out.append(rel_at(q) + "sworn row of fa%d does not fit its oath" % o)
            if done():
                return out
    for o in sorted(w.orders):
        if o not in per:
            out.append(fac_at(o) + "sworn row of fa%d does not fit its oath" % o)
            if done():
                return out
    for q in sorted(w.rows("serves")):
        o = q[1]
        ok = q[0] == FACTION and o in w.orders and q[2] == CIV
        if ok:
            s = q[7]
            k = w.key(s)
            ok = (k == "order_founded" and w.one(s, "order") == o and w.one(s, "civilization") == q[3]) or \
                (k == "order_bereft" and w.val(s, "outcome") == 1 and w.one(s, "order") == o and
                 w.one(s, "host") == q[3])
            u = q[8]
            if ok and u:
                ku = w.key(u)
                ok = w.one(u, "order") == o and (
                    (ku == "order_bereft" and w.one(u, "civilization") == q[3]) or
                    (ku == "order_seat_lost" and w.val(u, "outcome") == 1))
            if ok:
                for q2 in w.order_rows("serves", o):
                    if q2 is not q and q2[7] < (q[8] or 1 << 62) and q[7] < (q2[8] or 1 << 62):
                        ok = False
        if not ok:
            out.append(rel_at(q) + "serves row of fa%d does not fit its events" % o)
            if done():
                return out
    for q in sorted(w.rows("chapter")):
        o = q[1]
        if q[0] != FACTION or o not in w.orders:
            continue
        f = w.orders[o]
        s, u = q[7], q[8]
        ok = f[13] == 3 and w.key(s) == "order_chapter" and w.one(s, "order") == o and w.one(s, "settlement") == q[3]
        if ok and u:
            ok = u > s and (u == f[10] or w.closes(u, q[3]) or w.key(u) in ("faith_changed", "cult_adopted",
                                                                          "cult_suppressed", "cult_founded"))
        if not ok:
            out.append(rel_at(q) + "order chapter since_event %d does not open it" % s)
            if done():
                return out
    for sid, s in sorted(w.seats.items()):
        oe = s[10]
        k = w.key(oe)
        # R-T6: the event's settlement is the seat's only for a 136; a 138 or 139 names the former seat's town, and the
        # seat it opens is a town seat (5.2)
        ok = k in ("order_founded", "order_seat_lost", "order_bereft") and w.one(oe, "site") == sid and \
            (w.ev[oe][6] == s[6] if k == "order_founded" else s[6] != 0)
        if ok:
            end, ee = s[13], s[12]
            if end == 0:
                ok = s[11] is None and ee == 0
            elif end == SITE_ABANDONED:
                ok = w.key(ee) == "order_bereft" and w.val(ee, "outcome") in (1, 2) and w.one(ee, "former") == sid
            elif end == SITE_TAKEN:
                ok = w.key(ee) == "order_seat_lost" and w.one(ee, "former") == sid
            else:
                ok = False
            if ok and end:
                ok = s[11] == w.year(ee)
        if not ok:
            out.append(site_at(sid) + "order seat si%d does not fit its events" % sid)
            if done():
                return out
    for e in w.of("order_founded"):
        o = w.one(e, "order")
        fit, ch, fd, c = w.val(e, "fit"), w.val(e, "charge"), w.one(e, "founder"), w.one(e, "civilization")
        fr = w.fig.get(fd)
        role = {0: 1, 1: 4, 2: 6}.get(fit)
        ok = fr is not None and fr[3] == role and fr[6] == c and \
            (w.one(e, "god") != 0) == (ch == 3) and (w.one(e, "artifact") != 0) == (ch == 5) and \
            (w.one(e, "monster") != 0) == (ch == HUNT) and \
            (w.one(e, "foe") == 0 or ch == 1) and len(w.cause_list(e)) == 1
        if ok and V041:
            ok = o7_ok(w, e)
        if ok and ch == HUNT:   # r2: fit 1 or 2; the cause a 88 of this hero, realm and monster
            x = w.cause_list(e)[0]
            ok = fit in (1, 2) and w.key(x) == "monster_slain_by_hero" and w.one(x, "hero") == fd and \
                w.one(x, "slayer") == c and w.one(x, "monster") == w.one(e, "monster")
        if not ok:
            out.append(ev_at(e) + "order_founded e%d and its order disagree" % e)
            if done():
                return out
    seen = {}
    seen_side = set()
    for e in w.of("order_fought"):
        o, c, en = w.one(e, "order"), w.one(e, "civilization"), w.one(e, "enemy")
        y = w.year(e)
        cs = w.cause_list(e)
        ok = any(q[3] == c and in_force_event(q, e) for q in w.order_rows("serves", o)) and len(cs) == 1
        if ok:
            b = cs[0]
            win, lose = w.one(b, "winner"), w.one(b, "loser")
            ok = w.key(b) in BATTLE_KEYS and {win, lose} == {c, en} and w.val(e, "won") == (1 if c == win else 0)
            wars = [x for x in w.cause_list(b) if w.key(x) == "war_declared"]
            war = min(wars) if wars else 0
            ok = ok and war != 0 and (o, war) not in seen
            seen[(o, war)] = e
        if ok and V041:
            ok = o8_ok(w, e, seen_side)
        if ok and V042:
            ok = o8_ok_042(w, e)
        del y
        if not ok:
            out.append(ev_at(e) + "order_fought e%d and its battle disagree" % e)
            if done():
                return out
    for e in w.of("order_seat_lost"):
        o, fo, si = w.one(e, "order"), w.one(e, "former"), w.one(e, "site")
        out_ = w.val(e, "outcome")
        f = w.orders.get(o)
        ok = fo in w.seats and w.seats[fo][13] == SITE_TAKEN and w.seats[fo][12] == e and \
            ((si != 0 and si in w.seats and w.seats[si][10] == e) == (out_ == 0)) and \
            (out_ == 0 or (f is not None and f[10] == e))
        if ok and V041:
            ok = o9_ok(w, e)
        if not ok:
            out.append(ev_at(e) + "order_seat_lost e%d and its seat disagree" % e)
            if done():
                return out
    for e in w.of("order_bereft"):
        o, c, ho, si = w.one(e, "order"), w.one(e, "civilization"), w.one(e, "host"), w.one(e, "site")
        oc = w.val(e, "outcome")
        cv = w.civ.get(c)
        f = w.orders.get(o)
        y = w.year(e)
        ok = cv is not None and cv[8] is not None and cv[8] <= y and \
            any(q[3] == c and q[8] == e for q in w.order_rows("serves", o))
        if ok and oc == 1:
            ok = ho != 0 and si != 0 and si in w.seats and w.seats[si][10] == e and \
                any(q[3] == ho and q[7] == e for q in w.order_rows("serves", o))
        elif ok and oc == 0:
            fo = w.one(e, "former")
            ok = ho == 0 and si == 0 and fo in w.seats and w.seats[fo][13] == 0
        elif ok:
            ok = f is not None and f[10] == e
        if not ok:
            out.append(ev_at(e) + "order_bereft e%d and its rows disagree" % e)
            if done():
                return out
    for e in w.of("order_master"):
        o, fg, c = w.one(e, "order"), w.one(e, "figure"), w.one(e, "civilization")
        fit = w.val(e, "fit")
        fr = w.fig.get(fg)
        y = w.year(e)
        ok = fr is not None and fr[3] == {1: 4, 2: 6}.get(fit) and fr[6] == c and (fr[10] is None or fr[10] >= y) and \
            any(q[3] == c and in_force_event(q, e) for q in w.order_rows("serves", o))
        if ok and V041:
            ok = o11_ok(w, e)
        if not ok:
            out.append(ev_at(e) + "order_master e%d and its figure disagree" % e)
            if done():
                return out
    for e in w.of("order_chapter"):
        o, c, u, g = w.one(e, "order"), w.one(e, "civilization"), w.one(e, "settlement"), w.one(e, "god")
        f = w.orders.get(o)
        rows = [q for q in w.order_rows("chapter", o) if q[7] == e]
        ok = f is not None and f[13] == 3 and g == f[4] and w.owned_in(u, w.year(e), c) and len(rows) == 1 and \
            rows[0][3] == u
        if not ok:
            out.append(ev_at(e) + "order_chapter e%d and its row disagree" % e)
            if done():
                return out
    if V041:   # FA-05 13 (integration ruling L-C2): O14 after O7 to O12 and before O13 at 0.41.0 too, as the C++
        out += o14_problems(w, first)
        if done():
            return out[:1]
    if V042:   # FA-05 13: O15 after O14 (reading T-2)
        out += o15_problems(w, first)
        if done():
            return out[:1]
    for o, f in sorted(w.orders.items()):
        st = f[12]
        s_end = w.serves_at_end(o)
        open_seat = any(s[13] == 0 and w.seat_order(sid) == o for sid, s in w.seats.items())
        if st == 1:
            ok = s_end == f[3]
        elif st == 4:
            ok = s_end != 0 and s_end != f[3]
        elif st == 5:
            ok = s_end == 0 and open_seat
        else:
            ok = s_end == 0
        if not ok:
            out.append(fac_at(o) + "order fa%d status %d does not fit its rows at the end" % (o, st))
            if done():
                return out
    return out


def in_force_event(q, x):
    return q[7] < x and (q[8] == 0 or q[8] > x)


def violations(w, t):
    """16's invariants as rows show them (the replay checks the rest): 1, 2, 3 (years and windows), 4, 5, 6 (one serves
    row at a time; a 139 for each order whose served realm fell before E - 1), 7 (a watch's seat open at E), 8, 10
    (chapter_max at every year; faith at E), 11, 12 (O13), 13 (budget, shipped only)."""
    out = []
    E = w.end
    yo, yc = windows(E, t["open_permille"], t["close_permille"])
    f136 = w.of("order_founded")
    if t["enabled"] and not f136 and any(w.live_at(c, yc) for c in w.civ) and yc <= E - 1:
        out.append("1: no order in a world with a live realm at Y_close %d" % yc)
    for o, f in sorted(w.orders.items()):
        if f[5] == 0 or w.one(f[8], "founder") != f[5]:
            out.append("2: fa%d has no founder of its 136" % o)
        if len(w.order_rows("sworn", o)) != 1:
            out.append("2: fa%d has %d sworn rows" % (o, len(w.order_rows("sworn", o))))
        if f[6] not in w.seats:
            out.append("2: fa%d has no first seat" % o)
    for e in f136:
        y = w.year(e)
        lo, hi = yo, yc
        if V042 and t.get("late_window", 0):   # FA-05 10 (C1): the realm's own window (invariant 14 item 9)
            c = w.one(e, "civilization")
            rc = w.race.get(w.civ[c][2]) if c in w.civ else None
            lo, hi = window_of(E, rc[10] if rc else None, t["open_permille"], t["close_permille"], 1)
        if w.val(e, "record") == 0 and not (lo <= y < hi):
            out.append("3: e%d (record 0) in %d outside [%d, %d)" % (e, y, lo, hi))
        if w.val(e, "record") == 1 and (len(f136) > 1 and e != f136[0]):
            out.append("3: record founding e%d is not the world's first order" % e)
    if len(f136) > t["world_orders_max"]:
        out.append("4: %d orders founded, cap %d" % (len(f136), t["world_orders_max"]))
    # R-T7: 4's caps and one order of a charge per realm are judged at each founding (4.2); an exile (6.3) may bring a
    # realm a third order or a second of a charge, which the property tests report (`exile_over_cap`)
    for e in f136:
        if w.val(e, "record") == 1:
            continue
        c, ch = w.one(e, "civilization"), w.val(e, "charge")
        before = [o for o in w.orders if w.orders[o][8] < e and
                  any(q[3] == c and in_force_event(q, e) for q in w.order_rows("serves", o))]
        if len(before) >= t["realm_orders_max"]:
            out.append("4: e%d founded for c%d serving %d orders" % (e, c, len(before)))
        if any(w.orders[o][13] == ch for o in before):
            out.append("4: e%d founded a second order of charge %d for c%d" % (e, ch, c))
    years = sorted({w.year(e) for e in w.order_events()} | {E})
    for y in years:
        towns = {}
        for sid, s in w.seats.items():
            if s[6] and s[9] <= y and (s[11] is None or s[11] > y):
                towns.setdefault(s[6], []).append(sid)
        for u, ss in sorted(towns.items()):
            if len(ss) > 1:
                out.append("5: s%d holds seats %s in %d" % (u, sorted(ss), y))
        for o in w.orders:
            n = sum(1 for q in w.order_rows("chapter", o) if w.in_force_year(q, y))
            if n > t["chapter_max"]:
                out.append("10: fa%d holds %d chapters in %d" % (o, n, y))
    for o, f in sorted(w.orders.items()):
        sv = w.order_rows("serves", o)
        for a in sv:
            for b in sv:
                if a < b and a[7] < (b[8] or 1 << 62) and b[7] < (a[8] or 1 << 62):
                    out.append("6: two serves rows of fa%d overlap" % o)
        for q in sv:
            cv = w.civ.get(q[3])
            if cv is not None and cv[8] is not None and cv[8] < E - 1 and q[8] == 0:
                out.append("6: fa%d still serves c%d, ended %d" % (o, q[3], cv[8]))
        opened = [s for s in w.seats.values() if w.seat_order(s[0]) == o]
        end_y = f[9] if f[9] is not None else E
        for y in sorted({s[9] for s in opened} | {end_y - 1}):
            if y < f[7] or y >= end_y:
                continue
            n = sum(1 for s in opened if s[9] <= y and (s[11] is None or s[11] > y))
            if n != 1:
                out.append("5: fa%d holds %d open seats in %d" % (o, n, y))
        if f[12] == WATCH and not any(s[13] == 0 for s in opened):
            out.append("7: fa%d keeps watch with no open seat" % o)
    out += hunt_violations(w, yo)
    wild = sorted((s[0], s[4], s[5], s[9], s[11]) for s in w.seats.values() if s[6] == 0)
    for i, a in enumerate(wild):
        for b in wild[:i]:
            if b[4] is None or b[4] > a[3]:
                if chebyshev((a[1], a[2]), (b[1], b[2])) <= t["seat_spacing"]:
                    out.append("5: wild seat si%d within %d of si%d" % (a[0], t["seat_spacing"], b[0]))
    names = {}
    for o, f in w.orders.items():
        names.setdefault(f[1], []).append("fa%d" % o)
        if f[13] == 3:
            gname = next((g[1] for g in w.res.get("god", []) if g[0] == f[4]), None)
            if gname is not None and gname not in f[1]:
                out.append("11: holy order fa%d %r lacks its god %r" % (o, f[1], gname))
        if f3.repeats_word_r2(f[1]):
            out.append("11: fa%d %r repeats a word" % (o, f[1]))
    for sid, s in w.seats.items():
        names.setdefault(s[1], []).append("si%d" % sid)
        if f3.repeats_word_r2(s[1]):
            out.append("11: si%d %r repeats a word" % (sid, s[1]))
    for nm, who in sorted(names.items()):
        if len(who) > 1:
            out.append("11: %r named %s" % (nm, who))
    return out


def hunt_violations(w, yo):
    """16 item 16 (r2) on rows: every 136 of charge 6 has fit 1 or 2 and cites exactly one 88 of year >= Y_open whose
    slayer, hero and monster are its civilization, founder and monster; the founder was alive at the 136 (no death
    before it: `died` NULL or later, or the same year with a later death event), of status 1 (no `exiled` or
    `bearer_corrupted` naming it before the 136; reading R-T25), uncorrupted, and master of no order not ended (no other
    order's latest 136 or 140 before the 136 names it while that order has not ended by then); its sworn row's b is
    its civilization."""
    out = []
    for e in w.of("order_founded"):
        if w.val(e, "charge") != HUNT:
            continue
        o, fd, c, m = w.one(e, "order"), w.one(e, "founder"), w.one(e, "civilization"), w.one(e, "monster")
        y = w.year(e)
        cs = w.cause_list(e)
        x = cs[0] if len(cs) == 1 else 0
        if w.val(e, "fit") not in (1, 2):
            out.append("16: e%d (hunt) has fit %d" % (e, w.val(e, "fit")))
        if not x or w.key(x) != "monster_slain_by_hero" or w.year(x) < yo or w.one(x, "slayer") != c or \
                w.one(x, "hero") != fd or w.one(x, "monster") != m:
            out.append("16: e%d (hunt) does not cite its slaying" % e)
        fr = w.fig.get(fd)
        if fr is None or (fr[10] is not None and (fr[10] < y or (fr[10] == y and 0 < (fr[11] or 0) < e))):
            out.append("16: e%d (hunt) founder f%d was not alive" % (e, fd))
        for k in ("exiled", "bearer_corrupted"):
            if any(q < e and w.one(q, "figure") == fd for q in w.of(k)):
                out.append("16: e%d (hunt) founder f%d was %s before it" % (e, fd, k))
        for o2, f2 in w.orders.items():
            if o2 == o or f2[8] > e or (f2[10] and f2[10] < e):
                continue
            ms = [q for q in w.of("order_founded", "order_master") if q < e and w.one(q, "order") == o2]
            if ms:
                q = max(ms)
                if (w.one(q, "founder") if w.key(q) == "order_founded" else w.one(q, "figure")) == fd:
                    out.append("16: e%d (hunt) founder f%d is master of fa%d" % (e, fd, o2))
        sw = w.order_rows("sworn", o)
        if len(sw) != 1 or (sw[0][2], sw[0][3]) != (CIV, c):
            out.append("16: fa%d (hunt) is not sworn to c%d" % (o, c))
    return out


def draw_problems(w, t, seed=None):
    """The draw-level checks (16 items 3, 7, 9, 10): each event of a drawing rule passes its keyed draw at its year
    (153 for a 136 with record 0, 157 for a 140 with the step's quiet length, 158 for a 141, 156 for a 139 whose
    outcome is 0 or 1 under some W of 6.1)."""
    out = []
    seed = int(w.meta.get("seed", 0)) if seed is None else seed
    drawn = {s: 0 for s in STREAMS}

    def Lq(e):
        return (w.phase_end(e) - w.year(e) + 1) if w.quiet(e) else None
    for e in w.of("order_founded"):
        if w.val(e, "record") == 1:
            continue
        o, c, ch = w.one(e, "order"), w.one(e, "civilization"), w.val(e, "charge")
        x = w.cause_list(e)[0] if w.cause_list(e) else 0
        u = f3.D(seed, "hist.orders.found", w.year(e), x, c, ch)
        drawn["hist.orders.found"] += 1
        if not chance_pm(u, t["found_permille"][CHARGES[ch - 1]]):
            out.append("153: e%d fails its draw" % e)
    for e in w.of("order_master"):
        o = w.one(e, "order")
        u = f3.D(seed, "hist.orders.master", w.year(e), o, 0, 0)
        drawn["hist.orders.master"] += 1
        if not chance_pm(u, quiet_p(t["master_permille"], Lq(e))):
            out.append("157: e%d fails its draw" % e)
    for e in w.of("order_chapter"):
        o, a = w.one(e, "order"), w.one(e, "civilization")
        u = f3.D(seed, "hist.orders.chapter", w.year(e), o, a, 0)
        drawn["hist.orders.chapter"] += 1
        if not chance_pm(u, quiet_p(t["chapter_permille"], Lq(e))):
            out.append("158: e%d fails its draw" % e)
    fate = t["fate"]
    for e in w.of("order_bereft"):
        o, oc = w.one(e, "order"), w.val(e, "outcome")
        x = w.cause_list(e)[0] if w.cause_list(e) else 0
        if oc == 2:
            continue
        u = f3.D(seed, "hist.orders.fate", w.year(e), o, x, 0)
        drawn["hist.orders.fate"] += 1
        hosts = (True,) if oc == 1 else (True, False)
        wok = (True, False) if oc == 1 else (True,)
        if not any(fate_outcome(a, b, fate, u)[0] == oc for a in wok for b in hosts):
            out.append("156: e%d outcome %d fails its draw" % (e, oc))
    return out, drawn


def stats_of_tables(w):
    """14.1 item 7 from rows."""
    f136 = w.of("order_founded")
    by_ch = [sum(1 for e in f136 if w.val(e, "charge") == c) for c in range(1, len(CHARGES) + 1)]
    by_fit = [sum(1 for e in f136 if w.val(e, "fit") == f) for f in range(3)]
    st = [sum(1 for f in w.orders.values() if f[12] == s) for s in (SERVING, EXILE, WATCH, DISBANDED)]
    b = w.of("order_bereft")
    fates = [sum(1 for e in b if w.val(e, "outcome") == x) for x in range(3)]
    sl = w.of("order_seat_lost")
    lost = [sum(1 for e in sl if w.val(e, "outcome") == x) for x in range(2)]
    ch_end = sum(1 for q in w.order_rows("chapter") if q[6] is None)
    return [("orders_founded", str(len(f136))), ("orders_by_charge", "/".join(map(str, by_ch))),
            ("orders_by_fit", "/".join(map(str, by_fit))),
            ("orders_record", str(sum(1 for e in f136 if w.val(e, "record") == 1))),
            ("orders_at_end", "/".join(map(str, st))), ("order_fates", "/".join(map(str, fates))),
            ("order_seats_lost", "/".join(map(str, lost))), ("orders_fought", str(len(w.of("order_fought")))),
            ("order_masters", str(len(w.of("order_master")))),
            ("order_chapters_opened", str(len(w.of("order_chapter")))), ("order_chapters_at_end", str(ch_end)),
            ("order_events", str(len(w.order_events()))), ("order_summary_pinned", str(len(summary_pins(w))))] + \
        (stats_041(w) if V041 else [])


def summary_pins(w):
    if V042:   # FA-05 6 item 3
        return summary_pins_042([(e, w.key(e), w.val(e, "outcome") if w.key(e) == "order_seat_lost" else None,
                                  w.one(e, "order")) for e in w.of("order_bereft", "order_founded", "order_seat_lost")])
    if V041:   # FA-04a 3.2
        return summary_pins_041([(e, w.key(e), w.val(e, "outcome") if w.key(e) == "order_seat_lost" else None)
                                 for e in w.of("order_bereft", "order_founded", "order_seat_lost")])
    evs = [(e, w.key(e), w.val(e, "fit") if w.key(e) == "order_founded" else None,
            w.val(e, "outcome") if w.key(e) == "order_seat_lost" else None)
           for e in w.of("order_bereft", "order_founded", "order_seat_lost")]
    return summary_pins_of(evs)


# --- 14.1 the report's text
def _fig(w, f):
    fr = w.fig.get(f)
    if fr is None:
        return "f%d" % f
    nm = fr[1] + (" " + pnr.roman(fr[16]) if fr[16] and fr[16] >= 2 else "") + (" " + fr[2] if fr[2] else "")
    return "f%d %s" % (f, nm)


def _civ(w, c):
    return "c%d %s" % (c, w.civ[c][1]) if c in w.civ else "c%d" % c


def _tagged(w, typ, i):
    if typ == CIV:
        return _civ(w, i)
    if typ == SITE:
        s = w.site.get(i)
        return "si%d %s" % (i, s[1] if s else "")
    if typ == GOD:
        g = next((g for g in w.res.get("god", []) if g[0] == i), None)
        return "g%d %s" % (i, g[1] if g else "")
    a = next((a for a in w.res.get("artifact", []) if a[0] == i), None)
    return "ar%d %s" % (i, a[1] if a else "")


def order_line(w, o):
    """14.1 item 2's order line (two leading spaces)."""
    f = w.orders[o]
    fe = f[8]
    fit = w.val(fe, "fit")
    sw = w.order_rows("sworn", o)[0]
    seat = max(sid for sid in w.seats if w.seat_order(sid) == o)   # R-T14: the seat it holds at E (or held last)
    s = w.site[seat]
    ln = "  fa%d %s (%s): founded %d e%d by %s (%s) for %s; sworn to %s; seat si%d %s" % (
        o, f[1], CHARGES[f[13] - 1], f[7], fe, _fig(w, f[5]), FIT_WORDS[fit], _civ(w, f[3]), _tagged(w, sw[2], sw[3]),
        seat, s[1])
    if s[6]:
        ln += " in s%d %s" % (s[6], w.stl[s[6]][1])
    st = f[12]
    if st == SERVING:
        ln += "; serving %s" % _civ(w, f[3])
    elif st == EXILE:
        q = [r for r in w.order_rows("serves", o) if r[6] is None][0]
        ln += "; in exile with %s since %d" % (_civ(w, q[3]), q[5])
    elif st == WATCH:
        b = [e for e in w.of("order_bereft") if w.one(e, "order") == o and w.val(e, "outcome") == 0]
        ln += "; keeping watch since %d" % w.year(b[-1])
    else:
        ln += "; disbanded %d e%d" % (f[9], f[10])
    ms = [w.one(e, "figure") for e in w.of("order_master") if w.one(e, "order") == o]
    if ms:
        ln += "; masters " + ", ".join(_fig(w, m) for m in ms)
    if V041:   # FA-04a 8 item 2
        ln += fought_part(w, o)
    ch = sorted(q[3] for q in w.order_rows("chapter", o) if q[6] is None)
    if ch:
        # integration part 2, reading for the lead: the owner of each open chapter, in settlement order (a realm with
        # two chapters is named twice), as the C++ (14.1 item 2 does not say distinct or ascending realms)
        owners = [w.stl[u][8] for u in ch]
        ln += "; chapters at E %d: %s" % (len(ch), ", ".join(_civ(w, c) for c in owners))
    return ln


def orders_block(w, level="full"):
    """14.1 item 2: the [orders] block."""
    out = ["[orders]"]
    if not w.orders:
        return out + ["orders: none"]
    f136 = w.of("order_founded")
    fits = [sum(1 for e in f136 if w.val(e, "fit") == x) for x in range(3)]
    rec = sum(1 for e in f136 if w.val(e, "record") == 1)
    st = {s: sum(1 for f in w.orders.values() if f[12] == s) for s in (SERVING, EXILE, WATCH, DISBANDED)}
    head = "orders: %d (by rulers %d, heroes %d, champions %d%s); at E serving %d, in exile %d, keeping watch %d, " \
           "disbanded %d; seats lost %d; masters %d; chapters at E %d" % (
               len(w.orders), fits[0], fits[1], fits[2], ("; at the close of the age %d" % rec) if rec else "",
               st[SERVING], st[EXILE], st[WATCH], st[DISBANDED], len(w.of("order_seat_lost")),
               len(w.of("order_master")), sum(1 for q in w.order_rows("chapter") if q[6] is None))
    out.append(head)
    for o in sorted(w.orders):
        out.append(order_line(w, o))
        if level == "full":
            for sid in sorted(s for s in w.seats if w.seat_order(s) == o):
                s = w.seats[sid]
                to = "E" if s[11] is None else str(s[11])
                word = "open" if s[13] == 0 else ("abandoned" if s[13] == SITE_ABANDONED else "taken")
                out.append("    si%d %s %d-%s (%s)" % (sid, s[1], s[9], to, word))
    return out


def realm_orders_line(w, c):
    """14.1 item 3: `  orders: ...` (None when empty); the orders serving c at E (or in its last year)."""
    serving, sworn = realm_orders(w, c)
    if not serving and not sworn:
        return None
    cv = w.civ[c]
    y = w.end if cv[8] is None else cv[8] - 1

    def one(o):
        x = "fa%d %s (%s" % (o, w.orders[o][1], CHARGES[w.orders[o][13] - 1])
        m = w.master_at(o, y) if V042 else 0   # FA-05 6 item 7: M(o, Y) at the year the line is read for
        return x + (", master %s" % _fig(w, m) if m else "") + ")"
    ln = "  orders:" + "".join((" " if i == 0 else ", ") + one(o) for i, o in enumerate(serving))
    if sworn:   # R-T15: with no order serving, the line is `  orders: sworn to it: ...`; else `; sworn to it:` (R-T26)
        ln += ("; " if serving else " ") + "sworn to it: " + ", ".join("fa%d %s (%s)" % (o, w.orders[o][1], STATE_WORDS[w.orders[o][12]])
                                           for o in sworn)
    return ln


def realm_orders(w, c):
    """14.1 item 3's two lists (serving, sworn to it) of realm c (integration part 2: shared with the browser)."""
    cv = w.civ[c]
    y = w.end if cv[8] is None else cv[8] - 1
    serving = sorted(o for o in w.orders if w.serves_at(o, y) == c)
    sworn = sorted(o for o in w.orders if w.orders[o][13] in (1, HUNT) and   # r2: charges 1 and 6
                   o not in serving and   # L-O9: an order serving c in its last year is listed once, not twice
                   any(q[2] == CIV and q[3] == c for q in w.order_rows("sworn", o)) and
                   w.orders[o][12] in (EXILE, WATCH))
    return serving, sworn


def seat_site_head(w, sid):
    """14.1 item 4: `si<id> <name>: seat of <order> (fa<k>)`."""
    o = w.seat_order(sid)
    return "si%d %s: seat of %s (fa%d)" % (sid, w.seats[sid][1], w.orders[o][1], o)


# ---------------------------------------------------------------------------
# Formula vectors (20: fate weights, record founding, seat places; the golden file's `vector` lines)
# ---------------------------------------------------------------------------

VEC_SEED = 42


def _j(xs):
    return " ".join(str(x) for x in xs)


def vectors():
    v = {}
    v["windows"] = ["%d %d %d -> %d %d" % (E, a, b, *windows(E, a, b)) for E in (2000, 6000, 12000)
                    for a, b in ((200, 800), (0, 1000), (50, 900), (999, 1000))]
    v["great_war"] = ["%d %d %d %d -> %d" % (s, y, gb, gy, great_war(s, y, gb, gy)) for s in (0, 3, 4, 8)
                      for y in (0, 24, 25, 60) for gb, gy in ((4, 25), (1, 1), (8, 60))]
    v["quiet_p"] = ["%d %s -> %d" % (p, L, quiet_p(p, L)) for p in (0, 10, 100, 500, 1000) for L in (None, 1, 7, 100)]
    v["chance_pm"] = []
    for p in (0, 1, 60, 500, 999, 1000):
        q = min(p * ONE // 1000, ONE - 1)
        for u in (0, q << 32, (q - 1) << 32 if q else 0, (ONE - 1) << 32):
            v["chance_pm"].append("%d %d -> %d" % (u, p, chance_pm(u, p)))
    fates = (dict(watch=400, exile=400, end=200), dict(watch=1000, exile=1000, end=1), dict(watch=0, exile=0, end=1000),
             dict(watch=0, exile=500, end=1))
    v["fate"] = []
    for fz in fates:
        for wok in (False, True):
            for host in (0, 7):
                for u in (0, 199, 399, 400, 799, 800, 999, 1000, 1999, 2000, 2000 * 7 + 401, (1 << 64) - 1):
                    oc, dr = fate_outcome(wok, host, fz, u)
                    v["fate"].append("%d %d %d %d %d %d -> %d %d %d" % (fz["watch"], fz["exile"], fz["end"], wok, host,
                                                                         u, fate_weights(wok, host, fz), oc, dr))
    v["host"] = []
    pops = {2: 500, 3: 800, 4: 800, 5: 100, 9: 0}
    for cls in (([], [], []), ([2], [3, 4], [5]), ([], [3, 4], [5]), ([], [], [9, 5]), ([], [4, 3], []), ([5], [], [])):
        v["host"].append("%s | %s | %s -> %d" % (_j(cls[0]), _j(cls[1]), _j(cls[2]), host_of(cls, pops)))
    v["places"] = []
    towns = [(11, 300), (12, 900), (13, 900), (14, 50)]
    for cap in (0, 11, 14):
        for ft in (towns, [], [(14, 50)]):
            v["places"].append("realm %d [%s] -> %d" % (cap, " ".join("%d:%d" % t for t in ft), realm_seat_place(cap, ft)))
    for regs, own, fin in (([1, 2], {1: True, 2: True}, {2: [(12, 900)], 1: [(11, 300)]}),
                           ([1, 2], {1: False, 2: True}, {1: [(11, 300)], 2: [(14, 50), (13, 900)]}),
                           ([3], {3: True}, {}), ([], {}, {})):
        for cap in (0, 11):
            v["places"].append("border %s %s %s cap %d -> %d" % (
                _j(regs), _j(sorted(r for r in own if own[r])), " ".join("%d:%s" % (r, _j(u for u, _p in fin[r]))
                                                                     for r in sorted(fin)), cap,
                border_place(regs, own, fin, cap, towns)))
    v["col"] = []
    for cell, rc, r, taken, seats, sp in (((10, 10), 3, 3, set(), [], 30), ((10, 10), 4, 3, set(), [], 30),
                                          ((10, 10), 3, 3, {(10, 10)}, [], 30), ((10, 10), 3, 3, set(), [(40, 10)], 30),
                                          ((10, 10), 3, 3, set(), [(41, 10)], 30), ((10, 10), 3, 3, set(), [(10, 10)], 0),
                                          ((10, 10), 3, 3, set(), [(11, 11)], 0)):
        v["col"].append("%d %d %d %d %d [%s] %d -> %d" % (cell[0], cell[1], rc, r, int(cell in taken),
                                                          " ".join("%d:%d" % s for s in seats), sp,
                                                          col_ok(cell, rc, r, taken, seats, sp)))
    v["tellings"] = ["%d %d -> %d %d %d %d" % (o, x, telling_founded(o), telling_bereft(o, x), telling_seat_lost(o, x),
                                                telling_pair(o, x)) for o in (1, 2, 3, 17, 40) for x in (0, 1, 5, 98)]
    v["draws"] = []
    for i, s in enumerate(STREAMS):
        for y, a, b, k in ((1200, 1, 2, 3), (4799, 517, 9, 0), (0, 0, 0, 0), (5999, 3, 14, 1)):
            v["draws"].append("%s %d %d %d %d -> %d" % (s, y, a, b, k, f3.D(VEC_SEED, s, y, a, b, k)))
    v["names"] = []
    reg = {"The Order of the Grey Tower"}
    for o, form_set, ems, place, god in ((3, DEFAULT_FORMS, EMBLEMS["border"], "Harl", ""),
                                         (4, DEFAULT_HOLY_FORMS, EMBLEMS["holy"], "Esk", "Aumar"),
                                         (5, CULTURE_FORMS["dwarven"]["order_forms"], EMBLEMS["pass"], "Durn", ""),
                                         (6, ("The {emblem}",), ("Grey Tower",), "Harl", ""),
                                         (7, ("The {emblem}",), ("Grey Tower",), "Harl", ""),
                                         (8, ("The {emblem}",), ("Grey Tower",), "Harl", ""),
                                         (9, DEFAULT_HOLY_FORMS, ("Open Hand",), "Esk", "Aumar"),
                                         (10, ("The {emblem} of the {emblem}",), ("Grey Tower",), "Harl", ""),
                                         (11, DEFAULT_FORMS, EMBLEMS["hunt"], "Harl", "")):   # r2: emblems.hunt
        att = []
        for tt in range(16):
            form = form_set[f3.D(VEC_SEED, "hist.orders.name", 4000, o, tt, 0) % len(form_set)]
            em = ems[f3.D(VEC_SEED, "hist.orders.name", 4000, o, tt, 1) % len(ems)]
            nm, parts = fill_parts(form, em, place, god)
            att.append((nm, parts, em))
            if nm not in reg and not f3.repeats_word_r2(nm):
                break
        nm, em = pick_plain(att, place, reg)
        reg.add(nm)
        v["names"].append("%d %s -> %s | %s" % (o, place, nm, em))
    t = shipped()
    v["tuning_messages"] = []
    for edit in (dict(), dict(open_permille=800), dict(open_permille=900, close_permille=800),
                 dict(founders=dict(t["founders"], border=["ruler", "ruler"])),
                 dict(founders=dict(t["founders"], relic=["king"])),
                 dict(default_forms=["The Order"]), dict(default_seat_forms=["Keep"]),
                 dict(default_holy_forms=["The Order of the {emblem}"]), dict(fate=dict(watch=1, exile=1, end=0)),
                 dict(enabled=0, fate=dict(watch=1, exile=1, end=0)), dict(realm_orders_max=9),
                 dict(seat_spacing=-1),
                 # r2: founders.hunt refuses `ruler` and a repeated word; found_permille and founders need `hunt`
                 dict(founders=dict(t["founders"], hunt=["ruler"])),
                 dict(founders=dict(t["founders"], hunt=["hero", "champion", "ruler"])),
                 dict(founders=dict(t["founders"], hunt=["hero", "hero"])),
                 dict(founders=dict(t["founders"], hunt=[])),
                 dict(found_permille={k: x for k, x in t["found_permille"].items() if k != "hunt"})):
        v["tuning_messages"].append("%s -> %s" % (sorted(edit), " | ".join(tuning_messages(dict(t, **edit)))))
    v["hunt_founder"] = []   # 2.2 "Charge 6" (r2)
    for words in (["hero", "champion"], ["champion", "hero"], ["hero"], ["champion"]):
        for H, rh, chp, alive, status, corr, master in ((7, 7, 0, 1, 1, 0, 0), (7, 0, 7, 1, 1, 0, 0),
                                                        (7, 7, 0, 0, 1, 0, 0), (7, 0, 7, 1, 2, 0, 0),
                                                        (7, 7, 0, 1, 1, 1, 0), (7, 0, 7, 1, 1, 0, 1),
                                                        (7, 3, 5, 1, 1, 0, 0), (0, 0, 0, 1, 1, 0, 0)):
            fit = hunt_founder(words, H, rh, chp, bool(alive), status, bool(corr), bool(master))
            v["hunt_founder"].append("%s %d %d %d %d %d %d %d -> %s" % (",".join(words), H, rh, chp, alive, status, corr,
                                                                       master, "-" if fit is None else fit))
    v["culture_messages"] = [" | ".join(culture_messages({"human": dict(order_forms=["The Knights"]),
                                                          "elven": dict(order_holy_forms=["The Wardens"],
                                                                        order_seat_forms=["{place} Watch"])}))]
    v["pins"] = [_j(summary_pins_of(evs)) for evs in (
        [(1, "order_founded", 0, None), (2, "order_bereft", None, None)],
        [(i, "order_founded", 1, None) for i in range(1, 9)],
        [(9, "order_seat_lost", None, 1), (3, "order_bereft", None, None), (5, "order_founded", 2, None),
         (7, "order_seat_lost", None, 0), (8, "order_founded", 0, None)],
        [(i, "order_bereft", None, None) for i in range(10, 13)] + [(i, "order_seat_lost", None, 1) for i in range(1, 5)])]
    return v


def vec_hash(lines):
    return hashlib.sha256("".join(ln + "\n" for ln in lines).encode()).hexdigest()


# ---------------------------------------------------------------------------
# Golden file (20)
# ---------------------------------------------------------------------------

GOLDEN_HEADER = """\
# FA-04 20: golden values of the knightly orders (generator 0.39.0, schema 19), written by
# worldgen/tests/reference/fa_04_orders_reference.py golden (the test writer's reference, never from C++ output).
# Lines: vector <name> <count> <sha256 of the lines, each followed by LF> (the formulas of 1, 4.6, 5.1, 5.2, 6.1,
# 6.3, 11.3 and 12.2 with seed 42 for the draws; `vectors NAME` prints them); streams <the six names of 11.1>;
# kinds <136 to 141 keys>; salience <id>=<salience>; template <id> <sha256 of 12.2's template>; fixture <name>
# <sha256 of its file>; then the world cases of 20 from the whole-world replay: `case <name> <tuning> <seed> <size>`,
# `table <what> <rows> <sha256 of the rows' repr>` for the kind 3 factions, the sworn, serves and order chapter rows,
# the kind 9 sites, the events 136 to 141 with their participants, values and causes, `table history <sha256>` over
# every history table, and `stat <key> <value>` (14.1 item 7); `case <name> PENDING` when its world was not given
# (`golden PATH --inputs DIR`, DIR/<name>.db: a world of that seed and size whose geography is replayed).
"""

REPLAY_TABLES = f3.REPLAY_TABLES


def table_hash(rows):
    return hashlib.sha256(repr([tuple(None if x == -1 else x for x in r) for r in rows]).encode()).hexdigest()


def world_case_lines(name, res):
    w = Rows(res)
    out = []
    oe = set(w.order_events())
    tabs = [("factions", [f for f in res.get("faction", []) if f[2] == ORDER_KIND]),
            ("sworn", w.order_rows("sworn")), ("serves", w.order_rows("serves")),
            ("chapters", w.order_rows("chapter")), ("seats", sorted(w.seats.values())),
            ("events", [e for e in res.get("event", []) if e[0] in oe]),
            ("participants", [p for p in res.get("event_participant", []) if p[0] in oe]),
            ("values", [v for v in res.get("event_value", []) if v[0] in oe]),
            ("causes", [c for c in res.get("event_cause", []) if c[0] in oe])]
    for what, rows in tabs:
        out.append("table %s %d %s" % (what, len(rows), table_hash(rows)))
    allrows = [(tb, res.get(tb, [])) for tb in REPLAY_TABLES]
    out.append("table history %s" % hashlib.sha256(repr(allrows).encode()).hexdigest())
    out += ["stat %s %s" % kv for kv in stats_of_tables(w)]
    return out


def fixture_hash(name):
    p = os.path.join(DATA_DIR, name + ".toml")
    if not os.path.exists(p):
        return "MISSING"
    with open(p, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def golden_text(inputs=None, root=None):
    out = [GOLDEN_HEADER.rstrip("\n")]
    for name, lines in sorted(vectors().items()):
        out.append("vector %s %d %s" % (name, len(lines), vec_hash(lines)))
    out.append("streams " + " ".join(STREAMS))
    # FA-04a (reading T-A14, as FA-03a's R-T10): the vectors, kinds and templates stay FA-04's; the world cases follow
    # the version run
    key039 = {k[0]: k[1] for k in KINDS_039}
    out.append("kinds " + " ".join("%d=%s" % (k, key039[k]) for k in sorted(key039)))
    out.append("salience " + " ".join("%d=%d" % (k, SALIENCE[k]) for k in sorted(SALIENCE)))
    for k in sorted(TEMPLATES_039):
        out.append("template %d %s" % (k, hashlib.sha256(TEMPLATES_039[k].encode()).hexdigest()))
    for nm in ("orders-small", "orders-forced", "zero"):
        out.append("fixture %s %s" % (nm, fixture_hash(nm)))
    for name, tname, seed, size in GOLDEN_CASES:
        db = os.path.join(inputs, name + ".db") if inputs else None
        if db is None or not os.path.exists(db):
            out.append("case %s PENDING" % name)
            continue
        res = run_named(db, tname, root)
        res["race"] = rows_of_db(db).get("race", [])
        out.append("case %s %s %d %d" % (name, tname, seed, size))
        out += world_case_lines(name, res)
    return "\n".join(out) + "\n"


# ---------------------------------------------------------------------------
# Whole-world replay
# ---------------------------------------------------------------------------

def run_named(path, tname="shipped", root=None):
    """The 0.39.0 history (the fa_04_serve chain with the orders) on the geography of `path`, with the order tuning
    `tname` (shipped: the root's own, or 11.3's on a 0.38.0 root; a fixture: its edits over shipped)."""
    global ORDER_OVERRIDE
    import fa_04_serve as s4
    import fa_02_faiths_reference as f2
    root = root or os.path.join(REPO, "game", "data")
    if V042:   # FA-05 16.3: the 0.42.0 chain
        import fa_05_serve as s5
        s5.use_042()
    elif V041:   # FA-04a 14.3: the 0.41.0 chain
        import fa_04a_serve as s4a
        s4a.use_041()
    else:
        s4.use_orders_chain()
    ORDER_OVERRIDE = None if tname == "shipped" else tuning_named(tname)
    try:
        base, blight, rv = f2.data_of_root(root)
        res = f2.run_world(path, f2.data_036("shipped", base, blight, rv, vassal_root=f2.stripped_root(root)))
    finally:
        ORDER_OVERRIDE = None
    return f2.with_chronology(res)


def replay_differences(path, tname="shipped", root=None, file_rows=None):
    res = file_rows or rows_of_db(path)
    rep = run_named(path, tname, root)
    out = []
    for tb in REPLAY_TABLES:
        a = [tuple(None if x == -1 else x for x in r) for r in res.get(tb, [])]
        b = [tuple(None if x == -1 else x for x in r) for r in rep.get(tb, [])]
        if a != b:
            i = next((j for j in range(min(len(a), len(b))) if a[j] != b[j]), min(len(a), len(b)))
            out.append("replay: table %s differs at row %d of %d/%d: file %s, replay %s" % (
                tb, i, len(a), len(b), a[i] if i < len(a) else None, b[i] if i < len(b) else None))
    return out, rep


# ---------------------------------------------------------------------------
# Self-test (formulas and rows checks by hand)
# ---------------------------------------------------------------------------

class Checker:
    def __init__(self):
        self.n = 0
        self.bad = 0

    def eq(self, what, got, want):
        self.n += 1
        if got != want:
            self.bad += 1
            print("FAIL %s: got %r, want %r" % (what, got, want))


def hand_res():
    """A hand-made world's rows (two realms, one order of each fate path) for the reader checks."""
    kinds = [(i, "k%d" % i) for i in range(1, 136)] + [(k, KEY[k]) for k in sorted(KEY)]
    kinds = [(i, key, 1, 1, 1, 0) for i, key in kinds]
    roles, values = [], []
    for kid, key, _ru, _su, rs, vs in KINDS:
        for i, r in enumerate(rs):
            roles.append((kid, i + 1, r[0], r[1], r[2], r[3]))
        for i, x in enumerate(vs):
            values.append((kid, i + 1, x[0]))
    for kid, key, rs, vs in ((22, "battle", ("winner", "loser"), ()), (21, "war_declared", ("attacker", "defender"), ()),
                             (30, "civ_conquered", ("civilization", "conqueror"), ())):
        kinds[kid - 1] = (kid, key, 1, 1, 1, 0)
        for i, r in enumerate(rs):
            roles.append((kid, i + 1, r, CIV, 1, 1))
    ev, parts, vals, causes = [], [], [], []

    def add(eid, kid, year, ps, vs=(), cs=(), region=1, settlement=0):
        ev.append((eid, year, year, kid, 1, region, settlement, 50))
        seqs = {r[2]: r[1] for r in roles if r[0] == kid}
        for i, (r, t, x) in enumerate(ps):
            parts.append((eid, i + 1, seqs[r], t, x))
        vseq = {v[2]: v[1] for v in values if v[0] == kid}
        for k, x in vs:
            vals.append((eid, vseq[k], x))
        for c in cs:
            causes.append((eid, c))
    add(1, 21, 100, (("attacker", CIV, 1), ("defender", CIV, 2)))
    add(2, 22, 110, (("winner", CIV, 1), ("loser", CIV, 2)), cs=(1,))
    add(3, 136, 1300, (("order", FACTION, 1), ("founder", FIGURE, 1), ("civilization", CIV, 1), ("site", SITE, 1)),
        (("charge", 1), ("fit", 0), ("record", 0), ("telling", 1)), (2,), settlement=1)
    add(4, 22, 1310, (("winner", CIV, 1), ("loser", CIV, 2)), cs=(1,))
    add(5, 137, 1310, (("order", FACTION, 1), ("civilization", CIV, 1), ("enemy", CIV, 2), ("master", FIGURE, 1)),
        (("won", 1), ("at_seat", 1), ("telling", 2)), (4,))
    add(6, 30, 1400, (("civilization", CIV, 1), ("conqueror", CIV, 2)), cs=(1,))
    add(7, 139, 1400, (("order", FACTION, 1), ("civilization", CIV, 1), ("former", SITE, 1)),
        (("outcome", 2), ("telling", 2)), (6,), settlement=1)
    res = dict(event_kind=kinds, event_kind_role=roles, event_kind_value=values, event=ev, event_participant=parts,
               event_value=vals, event_cause=causes, phase=[(1, 0, 1, 0, 5999)],
               civilization=[(1, "Harl", 1, 1, 1, 1, 0, 0, 1400, 6), (2, "Esk", 1, 1, 2, 2, 0, 0, None, 0)],
               settlement=[(1, "Harl", 5, 5, 1, 1, 0, 0, 2, 3, 1, 900, None, 0, 0),
                           (2, "Esk", 9, 9, 2, 2, 0, 0, 2, 3, 1, 900, None, 0, 0)],
               site=[(1, "The Hall of the Grey Tower", 9, 1, 5, 5, 1, 1, 0, 1300, 3, 1400, 7, 7)],
               figure=[(1, "Aldred", "", 1, 1, 1, 1, 1250, 1280, 3, None, 0, 0, 0, 1, 1, 0, 0, 0)],
               faction=[(1, "The Order of the Grey Tower", 3, 1, 0, 1, 1, 1300, 3, 1400, 7, 3, 3, 1)],
               relation=[(FACTION, 1, CIV, 1, "serves", 1300, 1400, 3, 7), (FACTION, 1, CIV, 1, "sworn", 1300, 1400, 3, 7)],
               settlement_census=[(1, 0, 1, 3, 1, 900), (1, 1400, 2, 3, 1, 900), (2, 0, 2, 3, 1, 900)],
               race=[(1, "human", "Human", 0, 0, 0, 0, 0, 0, 1, 0)], god=[], _end=6000, meta={"seed": "1"})
    return res


def hand_res_hunt():
    """hand_res with a hunt order (r2): the hero f2 of c1 slays the monster m1 (e8, kind 88, 1350) and founds fa2 (e9,
    charge 6, fit 1, a wild seat si2, sworn to c1), disbanded when c1 falls (e10, a 139 with outcome 2)."""
    res = hand_res()
    kinds = res["event_kind"]
    kinds[87] = (88, "monster_slain_by_hero", 1, 1, 1, 0)
    for i, (r, t) in enumerate((("monster", MONSTER), ("slayer", CIV), ("hero", FIGURE))):
        res["event_kind_role"].append((88, i + 1, r, t, 1, 1))
    roles, values = res["event_kind_role"], res["event_kind_value"]

    def add(eid, kid, year, ps, vs=(), cs=(), region=1, settlement=0):
        res["event"].append((eid, year, year, kid, 1, region, settlement, 50))
        seqs = {r[2]: r[1] for r in roles if r[0] == kid}
        for i, (r, t, x) in enumerate(ps):
            res["event_participant"].append((eid, i + 1, seqs[r], t, x))
        vseq = {v[2]: v[1] for v in values if v[0] == kid}
        for k, x in vs:
            res["event_value"].append((eid, vseq[k], x))
        for c in cs:
            res["event_cause"].append((eid, c))
    add(8, 88, 1350, (("monster", MONSTER, 1), ("slayer", CIV, 1), ("hero", FIGURE, 2)), cs=(4,))
    add(9, 136, 1350, (("order", FACTION, 2), ("founder", FIGURE, 2), ("civilization", CIV, 1), ("site", SITE, 2),
                       ("monster", MONSTER, 1)), (("charge", 6), ("fit", 1), ("record", 0), ("telling", 2)), (8,))
    add(10, 139, 1400, (("order", FACTION, 2), ("civilization", CIV, 1), ("former", SITE, 2)),
        (("outcome", 2), ("telling", 0)), (6,))
    res["site"].append((2, "The Hall of the Black Arrow", 9, 1, 50, 50, 0, 1, 0, 1350, 9, 1400, 10, 7))
    res["figure"].append((2, "Ulric", "", 4, 1, 1, 1, 1320, 1340, 1, None, 0, 0, 0, 1, 1, 0, 0, 0))
    res["faction"].append((2, "The Order of the Black Arrow", 3, 1, 0, 2, 2, 1350, 9, 1400, 10, 3, 3, 6))
    res["relation"] += [(FACTION, 2, CIV, 1, "serves", 1350, 1400, 9, 10), (FACTION, 2, CIV, 1, "sworn", 1350, 1400, 9, 10)]
    return res


def corrupt(res, table, i, col, value):
    import copy
    r = copy.deepcopy(res)
    row = list(r[table][i])
    row[col] = value
    r[table][i] = tuple(row)
    return r


def self_test():
    c = Checker()
    t = shipped()
    c.eq("11.3 shipped passes", tuning_messages(t), [])
    c.eq("11.3 defaults pass", tuning_messages(defaults()), [])
    for nm in ("orders-small", "orders-forced", "zero"):
        c.eq("fixture %s passes" % nm, tuning_messages(tuning_named(nm)), [])
    c.eq("orders_window", tuning_messages(dict(t, open_permille=800)),
         ["orders open_permille 800 is not below close_permille 800"])
    c.eq("orders_founder repeated", tuning_messages(dict(t, founders=dict(t["founders"], border=["ruler", "ruler"]))),
         ["orders founders border word ruler is unknown"])
    c.eq("orders_form_emblem", tuning_messages(dict(t, default_seat_forms=["Keep"])),
         ['orders default form "Keep" has no {emblem}'])
    c.eq("orders_form_god", tuning_messages(dict(t, default_holy_forms=["The Order"])),
         ['orders default holy form "The Order" has no {god}'])
    c.eq("orders_fate", tuning_messages(dict(t, fate=dict(watch=1, exile=1, end=0))), ["orders fate end is 0"])
    c.eq("orders_fate off", tuning_messages(dict(t, enabled=0, fate=dict(watch=1, exile=1, end=0))), [])
    c.eq("culture checks", culture_messages(CULTURE_FORMS), [])
    c.eq("12.1 kinds", sorted(KEY), list(range(136, 142)))
    c.eq("11.1 streams", len(STREAMS), 6)
    # 6.1
    fz = dict(watch=400, exile=400, end=200)
    c.eq("6.1 W all", fate_weights(True, 5, fz), 1000)
    c.eq("6.1 only end: no draw", fate_outcome(False, 0, fz, 12345), (2, False))
    c.eq("6.1 watch edge", fate_outcome(True, 5, fz, 399), (0, True))
    c.eq("6.1 exile edge", fate_outcome(True, 5, fz, 400), (1, True))
    c.eq("6.1 exile last", fate_outcome(True, 5, fz, 799), (1, True))
    c.eq("6.1 end", fate_outcome(True, 5, fz, 800), (2, True))
    c.eq("6.1 no watch: exile first", fate_outcome(False, 5, fz, 0), (1, True))
    c.eq("6.1 no watch: W 600", fate_outcome(False, 5, fz, 400), (2, True))
    c.eq("6.1 no host: W 600", fate_outcome(True, 0, fz, 401), (2, True))
    c.eq("6.3 host classes", host_of(([], [3, 4], [5]), {3: 10, 4: 10, 5: 99}), 3)
    c.eq("6.3 host first class", host_of(([5], [3], []), {3: 10, 5: 1}), 5)
    c.eq("5.2 cap free", realm_seat_place(11, [(12, 900)]), 11)
    c.eq("5.2 most populous", realm_seat_place(0, [(12, 900), (13, 900), (11, 1)]), 12)
    c.eq("5.1 border region", border_place([2, 1], {1: True, 2: True}, {1: [(11, 3)], 2: [(12, 9)]}, 0, []), 11)
    c.eq("5.1 col spacing", col_ok((10, 10), 3, 3, set(), [(40, 10)], 30), False)
    c.eq("5.1 col spacing + 1", col_ok((10, 10), 3, 3, set(), [(41, 10)], 30), True)
    c.eq("12.2 pins order", summary_pins_of([(9, "order_seat_lost", None, 1), (3, "order_bereft", None, None),
                                             (5, "order_founded", 2, None), (8, "order_founded", 0, None)]), [3, 5, 9])
    c.eq("12.2 pins cap", len(summary_pins_of([(i, "order_bereft", None, None) for i in range(1, 10)])), 6)
    # rows checks on a hand-made world
    res = hand_res()
    w = Rows(res)
    c.eq("hand world passes O1 to O13", reader_problems(w), [])
    c.eq("O1 subkind", reader_problems(Rows(corrupt(res, "faction", 0, 13, 6)), True),
         ["corrupt table 'faction': row 1: order fa1 columns do not fit its founding"])
    c.eq("O2 status", reader_problems(Rows(corrupt(res, "faction", 0, 12, 1)), True),
         ["corrupt table 'faction': row 1: order fa1 state does not fit its events"])
    c.eq("O3 sworn b", reader_problems(Rows(corrupt(res, "relation", 1, 3, 2)), True),
         ["corrupt table 'relation': row (7, 1, 3, 2, sworn, 1300): sworn row of fa1 does not fit its oath"])
    c.eq("O4 serves b", reader_problems(Rows(corrupt(res, "relation", 0, 3, 2)), True),
         ["corrupt table 'relation': row (7, 1, 3, 2, serves, 1300): serves row of fa1 does not fit its events"])
    c.eq("O6 seat ending", reader_problems(Rows(corrupt(res, "site", 0, 13, 9)), True),
         ["corrupt table 'site': row 1: order seat si1 does not fit its events"])
    c.eq("O8 won", reader_problems(Rows(corrupt(res, "event_value", 4, 2, 0)), True),
         ["corrupt table 'event': row 5: order_fought e5 and its battle disagree"])
    c.eq("O10 outcome", reader_problems(Rows(corrupt(res, "event_value", 7, 2, 0)), True)[:1],
         ["corrupt table 'faction': row 1: order fa1 state does not fit its events"])
    c.eq("hand world stats", stats_of_tables(w)[0], ("orders_founded", "1"))
    c.eq("hand world block", orders_block(w, "summary")[2][:41], "  fa1 The Order of the Grey Tower (border")
    c.eq("hand world pins", summary_pins(w), [7])
    # r2: the hunt charge
    c.eq("2.2 ch 6 hero", hunt_founder(["hero", "champion"], 7, 7, 0, True, 1, False, False), 1)
    c.eq("2.2 ch 6 champion", hunt_founder(["hero", "champion"], 7, 0, 7, True, 1, False, False), 2)
    c.eq("2.2 ch 6 champion not listed", hunt_founder(["hero"], 7, 0, 7, True, 1, False, False), None)
    c.eq("2.2 ch 6 dead", hunt_founder(["hero", "champion"], 7, 7, 0, False, 1, False, False), None)
    c.eq("2.2 ch 6 exiled", hunt_founder(["hero", "champion"], 7, 7, 0, True, 2, False, False), None)
    c.eq("2.2 ch 6 corrupted", hunt_founder(["hero", "champion"], 7, 7, 0, True, 1, True, False), None)
    c.eq("2.2 ch 6 a master", hunt_founder(["hero", "champion"], 7, 0, 7, True, 1, False, True), None)
    c.eq("2.2 ch 6 neither hero nor champion", hunt_founder(["hero", "champion"], 7, 3, 5, True, 1, False, False), None)
    c.eq("orders_founder hunt ruler", tuning_messages(dict(t, founders=dict(t["founders"], hunt=["ruler"]))),
         ["orders founders hunt word ruler is unknown"])
    c.eq("found_permille lacks hunt", tuning_messages(dict(t, found_permille=dict(border=1, **{"pass": 1}, holy=1,
                                                                                     horror=1, relic=1))),
         ["history.orders found_permille lacks hunt"])
    c.eq("12.2 charge choices hold seven words", TEMPLATES[136].count("|, sworn to") + 1, 7)
    hres = hand_res_hunt()
    hw = Rows(hres)
    c.eq("hunt hand world passes O1 to O13", reader_problems(hw), [])
    c.eq("hunt hand world invariant 16", hunt_violations(hw, 0), [])
    c.eq("hunt hand world stats", stats_of_tables(hw)[1], ("orders_by_charge", "1/0/0/0/0/1"))
    c.eq("O1 subkind 7", reader_problems(Rows(corrupt(hres, "faction", 1, 13, 7)), True),
         ["corrupt table 'faction': row 2: order fa2 columns do not fit its founding"])
    c.eq("O3 hunt sworn b", reader_problems(Rows(corrupt(hres, "relation", 3, 3, 2)), True),
         ["corrupt table 'relation': row (7, 2, 3, 2, sworn, 1350): sworn row of fa2 does not fit its oath"])
    ip = next(i for i, q in enumerate(hres["event_value"]) if q[0] == 9 and q[1] == 2)
    c.eq("O7 hunt fit 0", reader_problems(Rows(corrupt(hres, "event_value", ip, 2, 0)), True),
         ["corrupt table 'event': row 9: order_founded e9 and its order disagree"])
    import copy
    nm = copy.deepcopy(hres)
    nm["event_participant"] = [q for q in nm["event_participant"] if not (q[0] == 9 and q[2] == 9)]
    c.eq("O7 hunt without monster", reader_problems(Rows(nm), True),
         ["corrupt table 'event': row 9: order_founded e9 and its order disagree"])
    ic = next(i for i, q in enumerate(hres["event_cause"]) if q[0] == 9)
    c.eq("O7 hunt citing a battle", reader_problems(Rows(corrupt(hres, "event_cause", ic, 1, 4)), True),
         ["corrupt table 'event': row 9: order_founded e9 and its order disagree"])
    im = next(i for i, q in enumerate(hres["event_participant"]) if q[0] == 8 and q[2] == 3)
    c.eq("O7 hunt citing another hero's slaying", reader_problems(Rows(corrupt(hres, "event_participant", im, 4, 1)),
                                                                  True),
         ["corrupt table 'event': row 9: order_founded e9 and its order disagree"])
    c.eq("16 hunt slaying before Y_open", hunt_violations(Rows(dict(hres, event=hres["event"])), 1400),
         ["16: e9 (hunt) does not cite its slaying"])
    c.eq("14.1 item 3 sworn to it: charge 6", realm_orders_line(Rows(corrupt(hand_res_hunt(), "faction", 1, 12, 5)), 1),
         "  orders: fa1 The Order of the Grey Tower (border), fa2 The Order of the Black Arrow (hunt)")
    # R-T27 and L-O9: an ended realm's line is read at its last year, so fa2 (serving then, keeping watch at E) is
    # listed once, among the orders serving it, and not again after "sworn to it"
    v = vectors()
    c.eq("vectors nonempty", all(v.values()), True)
    n039 = c.n
    use_041()
    self_test_041(c)
    n041 = c.n
    use_042()
    self_test_042(c)
    print("fa_04_orders_reference self-test: %d checks (%d at 0.39.0, %d at 0.41.0, %d at 0.42.0), %d failures" % (
        c.n, n039, n041 - n039, c.n - n041, c.bad))
    return 1 if c.bad else 0


# ===========================================================================
# FA-04a "Orders in battle, and order follow-ups" (docs/specs/fa-04a-orders-in-battle.md r1; generator 0.41.0, schema 20
# unchanged, history report v21). Switched on by use_041() (as FA-03a's use_038()); readings T-A1 ... in
# docs/reviews/fa-04a-tests-notes.md.
# ===========================================================================

V041 = False
GOLDEN_041 = os.path.join(REPO, "worldgen", "tests", "golden", "fa-04a-orders.txt")
VERSION_039, HEADER_039, KINDS_039 = VERSION, HEADER, KINDS
TEMPLATES_039, STRUCTURE_039, PLACEHOLDERS_039 = dict(TEMPLATES), dict(STRUCTURE), dict(PLACEHOLDERS)
FIELDS_039, STATS_KEYS_039, SUMMARY_ORDER_PINNED_039 = FIELDS, STATS_KEYS, SUMMARY_ORDER_PINNED
BATTLE_KINDS_041 = ("battle", "battle_at_pass", "allied_battle", "battle_led")   # 8 item 5: kinds 22, 23, 71, 85

# 7.1: the four fields, appended after chapter_max (field, kind, lo, hi, shipped, code default)
BATTLE_FIELDS = (("battle_permille", "int", 0, 500, 108, 0), ("seat_battle_permille", "int", 0, 500, 95, 0),
                 ("master_battle_permille", "int", 0, 500, 67, 0), ("side_battle_max", "int", 0, 1000, 270, 0))
_ix = [f[0] for f in FIELDS].index("chapter_max") + 1
FIELDS_041 = FIELDS[:_ix] + BATTLE_FIELDS + FIELDS[_ix:]
del _ix


def _kinds_041():
    out = []
    for kid, key, ru, su, roles, values in KINDS_039:
        if kid == 136:
            values = values + (("war", 0, 3),)
        elif kid == 137:
            values = values + (("decisive", 0, 1), ("strength", 0, 1500))
        elif kid == 138:
            values = values + (("ruin", 0, 6),)
        elif kid == 140:
            roles = roles + (("former", FIGURE, 1, 1),)
            values = values + (("vacancy", 0, 3),)
        out.append((kid, key, ru, su, roles, values))
    return tuple(out)


KINDS_041 = _kinds_041()

# 7.3: the templates (words are taste; the structure is normative)
TEMPLATES_041 = dict(TEMPLATES_039)
TEMPLATES_041[136] = TEMPLATES_039[136].replace(
    "{record?At the close of an age of wars, |}",
    "{record?At the close of an age of wars, |}{war?|victorious in a long war, |embittered by a long war lost, "
    "|when a long war ended with no victor, }", 1)
TEMPLATES_041[137] = ("{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:under}"
                      "{at_seat?, beneath the walls of its seat|}{decisive?, and its charge turned the day|}.")
TEMPLATES_041[138] = ("{order} lost {former}{how?| to the enemy| with its land}{ruin?| when its town was sacked| when its "
                      "town was overrun| when plague emptied its town| when famine emptied its town| when its town was "
                      "left| when its people fled}{outcome?, and was disbanded|, and raised a new seat at }{site:all}.")
TEMPLATES_041[139] = ("When {civilization} fell, {order} {outcome?kept its watch at|left|was disbanded at} {former}"
                      "{outcome?| for exile with |}{host:all}{outcome?, where its oath is kept still|| and its oath was "
                      "broken with its realm}.")
TEMPLATES_041[140] = ("{vacancy?After the death of |After the fall of |After the exile of |When the mastery passed from }"
                      "{former}, {figure}, {fit?a hero|a champion} of {civilization}, {telling?took up the mastery of|was "
                      "raised to the mastery of|swore the oath as master of} {order}.")
TEMPLATES_041[141] = ("{order} {telling?opened a chapter house in|found welcome in|came to} {settlement} of {civilization}, "
                      "where {god} was worshipped.")
STRUCTURE_041 = dict(STRUCTURE_039)
STRUCTURE_041.update({136: (("record", 2), ("war", 4), ("charge", 7), ("telling", 3)),
                      137: (("won", 2), ("at_seat", 2), ("decisive", 2)),
                      138: (("how", 3), ("ruin", 7), ("outcome", 2)),
                      139: (("outcome", 3),),
                      140: (("vacancy", 4), ("fit", 2), ("telling", 3)), 141: (("telling", 3),)})
PLACEHOLDERS_041 = dict(PLACEHOLDERS_039)
PLACEHOLDERS_041[140] = ("{former}", "{figure}", "{civilization}", "{order}")
STATS_KEYS_041 = STATS_KEYS_039 + ("orders_fought_at_seat", "orders_fought_decisive", "battles_citing_orders",
                                   "order_seats_lost_by_ruin")
GOLDEN_CASES_041 = list(GOLDEN_CASES)   # 14.3: the same world cases


def use_041():
    """FA-04a: the 0.41.0 constants and rules (the replay's Orders, conflict's battle through the orders' view, the
    pantheon's ordering fix through fa_04a_serve.use_041)."""
    global V041, VERSION, HEADER, KINDS, KEY, K, TEMPLATES, STRUCTURE, PLACEHOLDERS, FIELDS, FIELD_NAMES, INT_FIELDS
    global STATS_KEYS, SUMMARY_ORDER_PINNED
    if V041:
        return
    V041 = True
    VERSION, HEADER = "0.41.0", "# worldgen history v21"
    KINDS = KINDS_041
    KEY = {k[0]: k[1] for k in KINDS}
    K = {k[1]: k[0] for k in KINDS}
    TEMPLATES, STRUCTURE, PLACEHOLDERS = dict(TEMPLATES_041), dict(STRUCTURE_041), dict(PLACEHOLDERS_041)
    FIELDS = FIELDS_041
    FIELD_NAMES = tuple(f[0] for f in FIELDS)
    INT_FIELDS = tuple(f[0] for f in FIELDS if f[1] == "int")
    STATS_KEYS = STATS_KEYS_041
    SUMMARY_ORDER_PINNED = 12


# --- pure functions of FA-04a ------------------------------------------------------------------------------------

def order_strength(t, at_seat, master_standing):
    """1.2: b(o)."""
    return t["battle_permille"] + (t["seat_battle_permille"] if at_seat else 0) + \
        (t["master_battle_permille"] if master_standing else 0)


def side_term(side_max, strengths):
    """1.2: T_c = min(side_battle_max, sum of b(o)); the list is empty with side_battle_max 0."""
    return min(side_max, sum(strengths)) if side_max > 0 else 0


def multiplier(skill, arms, T):
    """1.3: m = 1000 + skill + arms + T."""
    return 1000 + skill + arms + T


def win_p(A, D, dv, mx, my):
    """1.3: p, x's win chance per mille."""
    a2 = A * mx // 1000
    d1 = D * dv // 1000
    d2 = d1 * my // 1000
    return a2 * 1000 // (a2 + d2) if a2 + d2 > 0 else 500


def built_p(A, D, dv, gx=None, gy=None):
    """The 0.40.0 formulas: unled `battle_permille_of` (gx None) and the led branch (gx, gy = (skill, arms))."""
    if gx is None:
        D2 = D * dv // 1000
        return A * 1000 // (A + D2) if A + D2 > 0 else 500
    A1 = A * (1000 + gx[0] + gx[1]) // 1000
    D2 = D * dv // 1000 * (1000 + gy[0] + gy[1]) // 1000
    return A1 * 1000 // (A1 + D2) if A1 + D2 > 0 else 500


def decisive_of(u, A, D, dv, sx, ax, Tx, sy, ay, Ty, x_won):
    """1.4: the winning side's orders were decisive (it would have lost with its own term 0)."""
    if x_won:
        return Tx > 0 and not chance_pm(u, win_p(A, D, dv, multiplier(sx, ax, 0), multiplier(sy, ay, Ty)))
    return Ty > 0 and chance_pm(u, win_p(A, D, dv, multiplier(sx, ax, Tx), multiplier(sy, ay, 0)))


def fought_pick(cand):
    """2: the largest strength, then the smallest order id."""
    return min(cand, key=lambda r: (-r["strength"], r["order"]))


def war_value(charge, record, cause_key, winner, loser, c):
    """3.1: the value `war` of a 136."""
    if charge != 1 or record == 1:
        return 0
    if cause_key in ("peace", "war_won"):
        return 1 if winner == c else (2 if loser == c else 0)
    if cause_key == "truce":
        return 3
    return 0


def ruin_value(how, ending):
    """3.3: the value `ruin` of a 138."""
    return ending if how == 0 else 0


def vacancy_of(cause_key):
    """3.7: the value `vacancy` of a 140 from its cause's kind."""
    if cause_key == "figure_died":
        return 0
    if cause_key == "exiled":
        return 2
    if cause_key == "order_founded":
        return 3
    return 1


def new_seat_choice(cap_free, cap_exposed, towns):
    """3.4: towns [(u, pop, exposed)] are r's free towns; cap_free cap(r) when a free town, else 0."""
    if cap_free and not cap_exposed:
        return cap_free
    ne = [(u, p) for u, p, x in towns if not x]
    if ne:
        return most_populous(ne)
    return realm_seat_place(cap_free, [(u, p) for u, p, _x in towns])


def emblem_ok(t, emblem, used):
    """3.6: attempts 0 to 15 refuse an emblem an earlier order holds; 16 to 31 do not."""
    return t >= 16 or emblem not in used


def summary_pins_041(events):
    """3.2: P_O over [(id, key, outcome)]: every 139, then every 136, then every 138 with outcome 1, each added while
    |P_O| < 12."""
    out = []
    for want in ("order_bereft", "order_founded", "order_seat_lost"):
        for e, key, outcome in sorted(events):
            if len(out) >= 12:
                return out
            if key == want and (key != "order_seat_lost" or outcome == 1):
                out.append(e)
    return out


def exposed_of(region, neighbours, owner, enemies):
    """3.4 exposure (pure): the town's region or a neighbour owned by an open-war enemy of its realm."""
    return any(owner.get(q, 0) in enemies for q in [region] + list(neighbours))


def name_attempts_041(form_set, ems, place, god, used, registry, o, year=4000, seed=None):
    """3.6 without the name filter (the vectors): (name, emblem, attempt index or 'fallback')."""
    seed = VEC_SEED if seed is None else seed
    for tt in range(16):
        form = form_set[f3.D(seed, "hist.orders.name", year, o, tt, 0) % len(form_set)]
        em = ems[f3.D(seed, "hist.orders.name", year, o, tt, 1) % len(ems)]
        nm, _parts = fill_parts(form, em, place, god)
        if emblem_ok(tt, em, used) and nm not in registry and not f3.repeats_word_r2(nm):
            return nm, em, tt
    att = []
    for tt in range(16, 32):
        form = form_set[f3.D(seed, "hist.orders.name", year, o, tt, 0) % len(form_set)]
        em = ems[f3.D(seed, "hist.orders.name", year, o, tt, 1) % len(ems)]
        nm, parts = fill_parts(form, em, place, god)
        att.append((nm, parts, em))
        if nm not in registry and not f3.repeats_word_r2(nm):
            break
    nm, em = pick_plain(att, place, registry)
    return nm, em, "fallback"


# --- rows: reader checks O7, O8, O9, O11 (amended) and O14, the invariants of 6 that rows show -----------------

def _neighbours_of_rows(w):
    nb = getattr(w, "_nb041", None)
    if nb is None:
        nb = {}
        for b in w.res.get("region_border", []):
            nb.setdefault(b[0], set()).add(b[1])
            nb.setdefault(b[1], set()).add(b[0])
        w._nb041 = nb
    return nb


def near_rows(w, a, b):
    return a == b or b in _neighbours_of_rows(w).get(a, set())


def previous_master(w, o, e):
    """3.7: the order's master before the 140 e: the figure of the order's latest earlier 140, else the 136's founder."""
    ms = [q for q in w.of("order_master") if q < e and w.one(q, "order") == o]
    if ms:
        return w.one(max(ms), "figure")
    f = w.orders.get(o)
    return w.one(f[8], "founder") if f is not None else 0


def order_cause_fits(w, b, x):
    """6 item 2's first sentence (O14) for the battle b and its cause x of kind 136 or 139."""
    o = w.one(x, "order")
    f = w.orders.get(o)
    win = w.one(b, "winner")
    if f is None or f[8] >= b:
        return False
    if not any(q[3] == win and q[7] == x and in_force_event(q, b) for q in w.order_rows("serves", o)):
        return False
    r = w.ev[b][5]
    for sid, s in w.seats.items():
        if w.seat_order(sid) != o or s[10] >= b or (s[12] and s[12] < b):
            continue
        if near_rows(w, r, s[3]):
            return True
    return False


def o7_ok(w, e):
    """11 O7 (added): `war` as 3.1 from the 136's cause and `record`. Integration (as the C++ reading I-9): an event
    without the value (an older catalogue) keeps FA-04's checks only."""
    if w.val(e, "war") is None:
        return True
    cs = w.cause_list(e)
    x = cs[0] if cs else 0
    return w.val(e, "war") == war_value(w.val(e, "charge"), w.val(e, "record"), w.key(x) if x else "",
                                        w.one(x, "winner") if x else 0, w.one(x, "loser") if x else 0,
                                        w.one(e, "civilization"))


def o8_ok(w, e, seen_side):
    """11 O8 (amended): 6 item 4 in full (decisive or at_seat; one per battle and civilization; one per order and war,
    FA-04's own test) and decisive 1 implies won 1."""
    b = (w.cause_list(e) or [0])[0]
    dec, at = w.val(e, "decisive"), w.val(e, "at_seat")
    if dec is None:   # integration, reading I-9: an older catalogue keeps FA-04's checks only
        return True
    key = (b, w.one(e, "civilization"))
    ok = (dec == 1 or at == 1) and (dec == 0 or w.val(e, "won") == 1) and key not in seen_side
    seen_side.add(key)
    return ok


def o9_ok(w, e):
    """11 O9 (added): `ruin` is the settlement.ending of `former`'s settlement when `how` is 0, else 0."""
    if w.val(e, "ruin") is None:   # integration, reading I-9: an older catalogue keeps FA-04's checks only
        return True
    fo = w.one(e, "former")
    u = w.seats[fo][6] if fo in w.seats else 0
    want = (w.stl[u][14] if u in w.stl and len(w.stl[u]) > 14 else 0) if w.val(e, "how") == 0 and u else 0
    return w.val(e, "ruin") == want


def o11_ok(w, e):
    """11 O11 (added): `former` is the previous master; `vacancy` agrees with the 140's cause kind (3.7)."""
    if w.val(e, "vacancy") is None:   # integration, reading I-9: an older catalogue keeps FA-04's checks only
        return True
    cs = w.cause_list(e)
    x = cs[0] if len(cs) == 1 else 0
    return w.one(e, "former") == previous_master(w, w.one(e, "order"), e) and x != 0 and \
        w.val(e, "vacancy") == vacancy_of(w.key(x))


def o14_problems(w, first=False):
    """11 O14: every battle cause of kind 136 or 139 is the service event of an order then serving the battle's
    winner, near its seat (6 item 2's first sentence)."""
    out = []
    for b in sorted(w.of(*BATTLE_KINDS_041)):
        for x in w.cause_list(b):
            if w.key(x) in ("order_founded", "order_bereft") and not order_cause_fits(w, b, x):
                out.append(ev_at(b) + "battle e%d cites order fa%d that did not fight beside its winner" %
                           (b, w.one(x, "order")))
                if first:
                    return out
    return out


def violations_041(w, t):
    """6 items 3, 4, 5 and 10 on rows (2 is O14; 6 is O7, O9, O11; 7, 8 and the converse of 2 are the replay's)."""
    out = []
    for e in w.of("order_fought"):
        o, dec = w.one(e, "order"), w.val(e, "decisive")
        b = (w.cause_list(e) or [0])[0]
        if dec == 1:
            cites = any(w.key(x) in ("order_founded", "order_bereft") and w.one(x, "order") == o
                        for x in w.cause_list(b))
            if w.val(e, "won") != 1 or not cites:
                out.append("3: decisive e%d does not cite a battle that cites fa%d" % (e, o))
        s = w.val(e, "strength")
        top = t["battle_permille"] + t["seat_battle_permille"] + t["master_battle_permille"]
        if s > top or (w.val(e, "at_seat") == 1 and s < t["battle_permille"] + t["seat_battle_permille"]):
            out.append("5: e%d strength %d outside its bounds" % (e, s))
        if s <= 0:
            out.append("5: e%d strength %d" % (e, s))
    seen = {}
    for e in w.of("order_fought"):
        b = (w.cause_list(e) or [0])[0]
        wars = [x for x in w.cause_list(b) if w.key(x) == "war_declared"]
        k = (w.one(e, "order"), min(wars) if wars else 0)
        if k in seen:
            out.append("4: e%d and e%d of fa%d in war e%d" % (seen[k], e, k[0], k[1]))
        seen[k] = e
    if len(w.order_events()) > ORDER_EVENTS_MAX:
        out.append("10: %d order events" % len(w.order_events()))
    return out


def stats_041(w):
    """8 item 5: the four stats after order_summary_pinned."""
    f137 = w.of("order_fought")
    cit = [b for b in w.of(*BATTLE_KINDS_041) if any(w.key(x) in ("order_founded", "order_bereft")
                                                     for x in w.cause_list(b))]
    ruin = [sum(1 for e in w.of("order_seat_lost") if w.val(e, "ruin") == k) for k in range(1, 7)]
    return [("orders_fought_at_seat", str(sum(1 for e in f137 if w.val(e, "at_seat") == 1))),
            ("orders_fought_decisive", str(sum(1 for e in f137 if w.val(e, "decisive") == 1))),
            ("battles_citing_orders", str(len(cit))), ("order_seats_lost_by_ruin", "/".join(map(str, ruin)))]


def fought_part(w, o):
    """8 item 2: `; fought <n>[, decisive <d>]` when n > 0."""
    es = [e for e in w.of("order_fought") if w.one(e, "order") == o]
    if not es:
        return ""
    d = sum(1 for e in es if w.val(e, "decisive") == 1)
    return "; fought %d%s" % (len(es), (", decisive %d" % d) if d else "")


# --- FA-04a: verification root, vectors, golden file, self-test ---------------------------------------------------

def write_root_041(src, dst):
    """A copy of the data root `src` at `dst` with 7.1's four fields (shipped values, after chapter_max) and 7.3's
    report rows of 136 to 141: the verification root while game/data is 0.40.0's (unchanged where already 0.41.0)."""
    import shutil
    if os.path.exists(dst):
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    op = os.path.join(dst, "history", "orders.toml")
    with open(op, encoding="utf-8") as f:
        text = f.read()
    if "battle_permille" not in text:
        m = re.search(r"^chapter_max = .*$", text, re.M)
        add = "".join("\n%s = %d" % (f[0], f[4]) for f in BATTLE_FIELDS)
        text = text[:m.end()] + add + text[m.end():]
        with open(op, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    rp = os.path.join(dst, "history", "report.toml")
    with open(rp, encoding="utf-8") as f:
        lines = f.read().split("\n")
    out = []
    for ln in lines:
        m = re.match(r'^  \{ kind = "([a-z_]+)", salience = (\d+), template = ', ln)
        if m and m.group(1) in K and K[m.group(1)] in TEMPLATES_041:
            kid = K[m.group(1)]
            ln = '  { kind = "%s", salience = %d, template = %s },' % (m.group(1), SALIENCE[kid], _tv(TEMPLATES_041[kid]))
        out.append(ln)
    with open(rp, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    return dst


def vectors_041():
    """FA-04a 14.3: the formula vectors of golden/fa-04a-orders.txt."""
    v = {}
    t = dict(shipped(), **{f[0]: f[4] for f in BATTLE_FIELDS})
    v["strength"] = []
    for bp, sp, mp in ((80, 70, 50), (0, 0, 0), (0, 70, 0), (500, 500, 500), (1, 0, 0)):
        tt = dict(t, battle_permille=bp, seat_battle_permille=sp, master_battle_permille=mp)
        for at in (False, True):
            for ms in (False, True):
                v["strength"].append("%d %d %d %d %d -> %d" % (bp, sp, mp, at, ms, order_strength(tt, at, ms)))
    v["side_term"] = ["%d [%s] -> %d" % (mx, _j(ss), side_term(mx, ss)) for mx in (0, 1, 200, 1000)
                      for ss in ([], [80], [200], [200, 150], [500, 500, 500])]
    v["win_p"] = []
    for A, D, dv in ((1000, 1000, 1000), (1000, 1000, 1300), (0, 0, 1000), (1, 0, 1000), (0, 5, 1000),
                     (987654, 123457, 1150), (1 << 39, (1 << 39) - 7, 1500)):
        for sx, ax, sy, ay in ((0, 0, 0, 0), (600, 0, 0, 0), (900, 150, 700, 0), (0, 0, 800, 200)):
            for Tx, Ty in ((0, 0), (200, 0), (0, 200), (200, 120), (1000, 1000)):
                p = win_p(A, D, dv, multiplier(sx, ax, Tx), multiplier(sy, ay, Ty))
                v["win_p"].append("%d %d %d %d %d %d %d %d %d -> %d" % (A, D, dv, sx, ax, Tx, sy, ay, Ty, p))
    v["built"] = []   # 1.3: every term 0 equals the built formulas (unled and led)
    for A, D, dv in ((1000, 1000, 1000), (987654, 123457, 1150), (0, 0, 1000), (17, 3, 1400)):
        v["built"].append("unled %d %d %d -> %d %d" % (A, D, dv, built_p(A, D, dv), win_p(A, D, dv, 1000, 1000)))
        for gx, gy in (((600, 0), (0, 0)), ((900, 150), (700, 0)), ((0, 0), (800, 200))):
            v["built"].append("led %d %d %d %s %s -> %d %d" % (
                A, D, dv, _j(gx), _j(gy), built_p(A, D, dv, gx, gy),
                win_p(A, D, dv, multiplier(gx[0], gx[1], 0), multiplier(gy[0], gy[1], 0))))
    v["decisive"] = []   # 1.4: u at the edges of [p'_W, p)
    for A, D, dv, sx, sy, Tx, Ty in ((1000, 1000, 1000, 0, 0, 200, 0), (1000, 1000, 1000, 0, 0, 0, 200),
                                    (1000, 1000, 1000, 0, 0, 200, 150), (5000, 1000, 1200, 700, 0, 120, 0),
                                    (1000, 1000, 1000, 0, 0, 0, 0)):
        p = win_p(A, D, dv, multiplier(sx, 0, Tx), multiplier(sy, 0, Ty))
        px = win_p(A, D, dv, multiplier(sx, 0, 0), multiplier(sy, 0, Ty))
        py = win_p(A, D, dv, multiplier(sx, 0, Tx), multiplier(sy, 0, 0))
        us = set()
        for q in (p, px, py):
            qq = min(q * ONE // 1000, ONE - 1)
            us |= {qq << 32, max(qq - 1, 0) << 32}
        for u in sorted(us):
            xw = chance_pm(u, p)
            v["decisive"].append("%d %d %d %d %d %d %d u=%d -> p %d won %s decisive %d" % (
                A, D, dv, sx, sy, Tx, Ty, u, p, "x" if xw else "y",
                decisive_of(u, A, D, dv, sx, 0, Tx, sy, 0, Ty, xw)))
    v["fought_pick"] = []
    for cand in ([dict(order=4, strength=150), dict(order=2, strength=200)],
                 [dict(order=5, strength=200), dict(order=3, strength=200)], [dict(order=9, strength=80)]):
        v["fought_pick"].append("%s -> %d" % (" ".join("%d:%d" % (c["order"], c["strength"]) for c in cand),
                                              fought_pick(cand)["order"]))
    v["war"] = ["%d %d %s %d %d %d -> %d" % (ch, rec, k, wn, ls, c, war_value(ch, rec, k, wn, ls, c))
                for ch in (1, 2) for rec in (0, 1) for k in ("peace", "war_won", "truce", "battle", "civ_founded", "")
                for wn, ls, c in ((3, 5, 3), (3, 5, 5), (3, 5, 7))]
    v["ruin"] = ["%d %d -> %d" % (h, en, ruin_value(h, en)) for h in (0, 1, 2) for en in range(0, 7)]
    v["vacancy"] = ["%s -> %d" % (k, vacancy_of(k)) for k in ("figure_died", "fell_in_battle", "hero_slain", "exiled",
                                                              "order_founded", "bearer_corrupted", "civ_conquered")]
    v["seat_choice"] = []
    towns = [(11, 300, False), (12, 900, True), (13, 900, False), (14, 50, False)]
    for cap, cx in ((0, False), (11, False), (11, True), (12, True)):
        for ts in (towns, [(12, 900, True), (14, 50, True)], [(14, 50, False)], []):
            v["seat_choice"].append("%d %d [%s] -> %d" % (cap, cx, " ".join("%d:%d:%d" % x for x in ts),
                                                          new_seat_choice(cap, cx, ts)))
    v["exposed"] = []
    for reg, nbs, owner, enemies in ((1, [2, 3], {1: 7, 2: 7, 3: 7}, {9}), (1, [2, 3], {1: 7, 2: 9, 3: 7}, {9}),
                                     (1, [2, 3], {1: 9}, {9}), (1, [], {1: 7}, set()), (4, [5], {4: 7, 5: 8}, {8, 9})):
        v["exposed"].append("%d [%s] %s [%s] -> %d" % (reg, _j(nbs), " ".join("%d:%d" % kv for kv in sorted(owner.items())),
                                                       _j(sorted(enemies)), exposed_of(reg, nbs, owner, enemies)))
    v["emblem_ok"] = ["%d %s -> %d" % (tt, em, emblem_ok(tt, em, {"Grey Tower", "Iron Gate"}))
                      for tt in (0, 15, 16, 31) for em in ("Grey Tower", "Long Wall")]
    v["names_041"] = []
    reg = {"The Order of the Grey Tower"}
    used = set()
    for o, form_set, ems, place, god in ((3, DEFAULT_FORMS, EMBLEMS["border"], "Harl", ""),
                                         (4, DEFAULT_FORMS, EMBLEMS["border"], "Esk", ""),
                                         (5, ("The {emblem}",), ("Grey Tower", "Iron Gate"), "Harl", ""),
                                         (6, ("The {emblem}",), ("Grey Tower", "Iron Gate"), "Harl", ""),
                                         (7, ("The {emblem}",), ("Grey Tower", "Iron Gate"), "Harl", ""),
                                         (8, DEFAULT_HOLY_FORMS, EMBLEMS["holy"], "Esk", "Aumar")):
        nm, em, how = name_attempts_041(form_set, ems, place, god, used, reg, o)
        reg.add(nm)
        used.add(em)
        v["names_041"].append("%d %s -> %s | %s | %s" % (o, place, nm, em, how))
    v["pins_041"] = [_j(summary_pins_041(evs)) for evs in (
        [(1, "order_founded", None), (2, "order_bereft", None)],
        [(i, "order_founded", None) for i in range(1, 16)],
        [(9, "order_seat_lost", 1), (3, "order_bereft", None), (5, "order_founded", None), (7, "order_seat_lost", 0)],
        [(i, "order_bereft", None) for i in range(20, 25)] + [(i, "order_founded", None) for i in range(1, 9)] +
        [(30, "order_seat_lost", 1)])]
    v["tuning_041"] = []
    for edit in (dict(), dict(battle_permille=501), dict(seat_battle_permille=-1), dict(master_battle_permille=500),
                 dict(side_battle_max=1001), dict(side_battle_max=0)):
        v["tuning_041"].append("%s -> %s" % (sorted(edit), " | ".join(_tuning_messages_041(dict(t, **edit)))))
    return v


def _tuning_messages_041(t):
    """11.3's bounds with 7.1's four fields (the other checks as FA-04's)."""
    out = []
    for name, _k, lo, hi, _s, _d in BATTLE_FIELDS:
        if name in t and not (lo <= t[name] <= hi):
            out.append("history.orders %s %d is outside %d to %d" % (name, t[name], lo, hi))
    return out


GOLDEN_041_HEADER = """\
# FA-04a 14.3: golden values of the orders in battle and the order follow-ups (generator 0.41.0, schema 20, report
# v21), written by worldgen/tests/reference/fa_04_orders_reference.py golden-041 (the test writer's reference, never
# from C++ output). Lines: vector <name> <count> <sha256 of the lines, each followed by LF> (1.2's b(o) and T, 1.3's
# p with and without terms and against the built formulas, 1.4's decisiveness at the band edges, 2's pick, 3.1's
# war, 3.3's ruin, 3.4's exposure and seat choice, 3.6's emblem rule and names, 3.7's vacancy, 3.2's pins, 7.1's
# bounds; `vectors-041 NAME` prints them); fields <7.1's four with their shipped values>; kind <id> values <...>
# roles <...> (7.2); template <id> <sha256 of 7.3's template>; stats <8 item 5's keys>; then the world cases of 14.3
# from the whole-world replay at 0.41.0: `case <name> <tuning> <seed> <size>`, `table <what> <rows> <sha256>` (as
# fa-04-orders.txt, with `battles` the battle events citing an order and their causes), `table history <sha256>` over
# every history table, and `stat <key> <value>` (FA-04 14.1 item 7 and 8 item 5); `case <name> PENDING` when its
# world was not given (`golden-041 PATH --inputs DIR [--data ROOT]`, DIR/<name>.db: a world of that seed and size
# whose geography is replayed; ROOT a 0.41.0 data root, `root-041` while game/data is 0.40.0's).
"""


def world_case_lines_041(name, res):
    w = Rows(res)
    out = world_case_lines(name, res)
    cit = [b for b in w.of(*BATTLE_KINDS_041) if any(w.key(x) in ("order_founded", "order_bereft")
                                                     for x in w.cause_list(b))]
    rows = [(b, tuple(w.cause_list(b))) for b in cit]
    out.insert(len(out) - len(stats_of_tables(w)) - 1, "table battles %d %s" % (len(rows), table_hash(rows)))
    return out


def golden_text_041(inputs=None, root=None):
    out = [GOLDEN_041_HEADER.rstrip("\n")]
    for name, lines in sorted(vectors_041().items()):
        out.append("vector %s %d %s" % (name, len(lines), vec_hash(lines)))
    out.append("fields " + " ".join("%s=%d" % (f[0], f[4]) for f in BATTLE_FIELDS))
    for kid, key, _ru, _su, roles, values in KINDS_041:
        if kid in (136, 137, 138, 140):
            out.append("kind %d %s values %s roles %s" % (kid, key, ",".join("%s:%d-%d" % v for v in values),
                                                          ",".join(r[0] for r in roles)))
    for k in sorted(TEMPLATES_041):
        out.append("template %d %s" % (k, hashlib.sha256(TEMPLATES_041[k].encode()).hexdigest()))
    out.append("stats " + " ".join(STATS_KEYS_041[len(STATS_KEYS_039):]))
    out.append("summary_order_pinned 12")
    for name, tname, seed, size in GOLDEN_CASES_041:
        db = os.path.join(inputs, name + ".db") if inputs else None
        if db is None or not os.path.exists(db):
            out.append("case %s PENDING" % name)
            continue
        res = run_named(db, tname, root)
        res["race"] = rows_of_db(db).get("race", [])
        out.append("case %s %s %d %d" % (name, tname, seed, size))
        out += world_case_lines_041(name, res)
    return "\n".join(out) + "\n"


def hand_res_041():
    """A hand-made 0.41.0 world (two realms, one border order fa1 of c1): the war e1, a battle e2, the founding e3
    (war 0: its cause is a battle), a battle e4 citing the order (the 136 is its service event; seat si1 in region 1,
    the battle's region), the 137 e5 (won, at its seat, decisive, strength 200), the death of the founder f1 (e6,
    figure_died), the 140 e7 (the hero f2, former f1, vacancy 0), c1 conquered (e8), the 139 e9 (disbanded)."""
    kinds = [(i, "k%d" % i) for i in range(1, 136)] + [(k, KEY[k]) for k in sorted(KEY)]
    kinds = [(i, key, 1, 1, 1, 0) for i, key in kinds]
    roles, values = [], []
    for kid, key, _ru, _su, rs, vs in KINDS:
        for i, r in enumerate(rs):
            roles.append((kid, i + 1, r[0], r[1], r[2], r[3]))
        for i, x in enumerate(vs):
            values.append((kid, i + 1, x[0]))
    for kid, key, rs in ((22, "battle", ("winner", "loser")), (21, "war_declared", ("attacker", "defender")),
                         (30, "civ_conquered", ("civilization", "conqueror")), (80, "figure_died", ("figure",))):
        kinds[kid - 1] = (kid, key, 1, 1, 1, 0)
        for i, r in enumerate(rs):
            roles.append((kid, i + 1, r, FIGURE if r == "figure" else CIV, 1, 1))
    ev, parts, vals, causes = [], [], [], []

    def add(eid, kid, year, ps, vs=(), cs=(), region=1, settlement=0):
        ev.append((eid, year, year, kid, 1, region, settlement, 50))
        seqs = {r[2]: r[1] for r in roles if r[0] == kid}
        for i, (r, t, x) in enumerate(ps):
            parts.append((eid, i + 1, seqs[r], t, x))
        vseq = {v[2]: v[1] for v in values if v[0] == kid}
        for k, x in vs:
            vals.append((eid, vseq[k], x))
        for c in cs:
            causes.append((eid, c))
    add(1, 21, 100, (("attacker", CIV, 1), ("defender", CIV, 2)))
    add(2, 22, 110, (("winner", CIV, 1), ("loser", CIV, 2)), cs=(1,))
    add(3, 136, 1300, (("order", FACTION, 1), ("founder", FIGURE, 1), ("civilization", CIV, 1), ("site", SITE, 1)),
        (("charge", 1), ("fit", 0), ("record", 0), ("telling", 1), ("war", 0)), (2,), settlement=1)
    add(4, 22, 1310, (("winner", CIV, 1), ("loser", CIV, 2)), cs=(1, 3))
    add(5, 137, 1310, (("order", FACTION, 1), ("civilization", CIV, 1), ("enemy", CIV, 2), ("master", FIGURE, 1)),
        (("won", 1), ("at_seat", 1), ("telling", 2), ("decisive", 1), ("strength", 200)), (4,))
    add(6, 80, 1350, (("figure", FIGURE, 1),))
    add(7, 140, 1350, (("order", FACTION, 1), ("figure", FIGURE, 2), ("civilization", CIV, 1), ("former", FIGURE, 1)),
        (("fit", 1), ("telling", 0), ("vacancy", 0)), (6,))
    add(8, 30, 1400, (("civilization", CIV, 1), ("conqueror", CIV, 2)), cs=(1,))
    add(9, 139, 1400, (("order", FACTION, 1), ("civilization", CIV, 1), ("former", SITE, 1)),
        (("outcome", 2), ("telling", 2)), (8,), settlement=1)
    return dict(event_kind=kinds, event_kind_role=roles, event_kind_value=values, event=ev, event_participant=parts,
                event_value=vals, event_cause=causes, phase=[(1, 0, 1, 0, 5999)],
                civilization=[(1, "Harl", 1, 1, 1, 1, 0, 0, 1400, 8), (2, "Esk", 1, 1, 2, 2, 0, 0, None, 0)],
                settlement=[(1, "Harl", 5, 5, 1, 1, 0, 0, 2, 3, 1, 900, None, 0, 0),
                            (2, "Esk", 9, 9, 2, 2, 0, 0, 2, 3, 1, 900, None, 0, 0)],
                site=[(1, "The Hall of the Grey Tower", 9, 1, 5, 5, 1, 1, 0, 1300, 3, 1400, 9, 7)],
                figure=[(1, "Aldred", "", 1, 1, 1, 1, 1250, 1280, 3, 1350, 6, 1, 0, 1, 1, 0, 0, 0),
                        (2, "Orrel", "", 4, 1, 1, 1, 1320, 1340, 0, None, 0, 0, 0, 1, 0, 0, 0, 0)],
                faction=[(1, "The Order of the Grey Tower", 3, 1, 0, 1, 1, 1300, 3, 1400, 9, 3, 3, 1)],
                relation=[(FACTION, 1, CIV, 1, "serves", 1300, 1400, 3, 9),
                          (FACTION, 1, CIV, 1, "sworn", 1300, 1400, 3, 9)],
                settlement_census=[(1, 0, 1, 3, 1, 900), (1, 1400, 2, 3, 1, 900), (2, 0, 2, 3, 1, 900)],
                region_border=[(1, 2)], race=[(1, "human", "Human", 0, 0, 0, 0, 0, 0, 1, 0)], god=[], _end=6000,
                meta={"seed": "1"})


def self_test_041(c):
    """The 0.41.0 checks (after use_041)."""
    t = dict(shipped())
    c.eq("7.1 shipped fields", [t[f[0]] for f in BATTLE_FIELDS], [f[4] for f in BATTLE_FIELDS])
    # 7.1's starting values (the calibrated shipped values of 10.2 are in BATTLE_FIELDS; FA-05 test writer: the
    # worked figures below are the spec's at its starting values)
    t = dict(t, battle_permille=80, seat_battle_permille=70, master_battle_permille=50, side_battle_max=200)
    c.eq("7.1 shipped passes", tuning_messages(t), [])
    c.eq("7.1 bound", tuning_messages(dict(t, battle_permille=501)),
         ["history.orders battle_permille 501 is outside 0 to 500"])
    c.eq("7.1 at starting values: one order at its seat under a living master", order_strength(t, True, True), 200)
    c.eq("7.1 even odds 500 -> 545", win_p(1000, 1000, 1000, multiplier(0, 0, 200), multiplier(0, 0, 0)), 545)
    c.eq("1.2 cap", side_term(200, [200, 150]), 200)
    c.eq("1.2 side_battle_max 0", side_term(0, [200]), 0)
    for A, D, dv in ((1000, 1000, 1000), (987654, 123457, 1150), (0, 0, 1000)):
        c.eq("1.3 terms 0 = unled %d" % A, win_p(A, D, dv, 1000, 1000), built_p(A, D, dv))
        c.eq("1.3 terms 0 = led %d" % A, win_p(A, D, dv, 1900, 1700), built_p(A, D, dv, (900, 0), (700, 0)))
    p = win_p(1000, 1000, 1000, 1200, 1000)
    q = 500 * ONE // 1000
    c.eq("1.4 u just below p' (x wins anyway): not decisive", decisive_of((q - 1) << 32, 1000, 1000, 1000, 0, 0, 200,
                                                                         0, 0, 0, True), False)
    c.eq("1.4 u at p' (in the band): decisive", decisive_of(q << 32, 1000, 1000, 1000, 0, 0, 200, 0, 0, 0, True), True)
    qp = p * ONE // 1000
    c.eq("1.4 u at p: x lost", chance_pm(qp << 32, p), False)
    c.eq("1.4 y's band", decisive_of(((min(win_p(1000, 1000, 1000, 1000, 1200) * ONE // 1000, ONE)) << 32), 1000, 1000,
                                     1000, 0, 0, 0, 0, 0, 200, False), True)
    c.eq("1.4 loser never decisive (no term)", decisive_of(q << 32, 1000, 1000, 1000, 0, 0, 0, 0, 0, 0, True), False)
    c.eq("3.1 war", [war_value(1, 0, "peace", 3, 5, 3), war_value(1, 0, "war_won", 3, 5, 5), war_value(1, 0, "truce", 0, 0, 3),
                     war_value(1, 1, "peace", 3, 5, 3), war_value(2, 0, "peace", 3, 5, 3), war_value(1, 0, "battle", 3, 5, 3)],
         [1, 2, 3, 0, 0, 0])
    c.eq("3.4 cap exposed: the most populous unexposed",
         new_seat_choice(11, True, [(11, 300, True), (12, 900, False), (13, 50, False)]), 12)
    c.eq("3.4 all exposed: the built rule", new_seat_choice(11, True, [(11, 300, True), (12, 900, True)]), 11)
    c.eq("3.4 none", new_seat_choice(0, False, []), 0)
    c.eq("3.6 emblem at 15 refused, at 16 not", (emblem_ok(15, "A", {"A"}), emblem_ok(16, "A", {"A"})), (False, True))
    c.eq("3.7 vacancy", [vacancy_of(k) for k in ("figure_died", "hero_slain", "exiled", "order_founded")], [0, 1, 2, 3])
    c.eq("3.2 pins 12", len(summary_pins_041([(i, "order_founded", None) for i in range(1, 20)])), 12)
    res = hand_res_041()
    w = Rows(res)
    c.eq("041 hand world passes O1 to O14", reader_problems(w), [])
    c.eq("041 hand world invariants", violations_041(w, t), [])
    st = dict(stats_of_tables(w))
    c.eq("8 item 5 stats", [st[k] for k in STATS_KEYS_041[-4:]], ["1", "1", "1", "0/0/0/0/0/0"])
    c.eq("8 item 2 fought part", fought_part(w, 1), "; fought 1, decisive 1")
    iv = lambda e, k: next(i for i, q in enumerate(res["event_value"]) if q[0] == e and q[1] == w.val_seq[w.ev[e][3]][k])  # noqa: E731
    c.eq("O7 war", reader_problems(Rows(corrupt(res, "event_value", iv(3, "war"), 2, 1)), True),
         ["corrupt table 'event': row 3: order_founded e3 and its order disagree"])
    c.eq("O8 neither decisive nor at seat", reader_problems(
        Rows(corrupt(corrupt(res, "event_value", iv(5, "decisive"), 2, 0), "event_value", iv(5, "at_seat"), 2, 0)),
        True), ["corrupt table 'event': row 5: order_fought e5 and its battle disagree"])
    r2 = corrupt(res, "event_value", iv(5, "won"), 2, 0)
    c.eq("O8 decisive without won", reader_problems(Rows(r2), True),
         ["corrupt table 'event': row 5: order_fought e5 and its battle disagree"])
    ip = next(i for i, q in enumerate(res["event_participant"]) if q[0] == 7 and q[2] == 4)
    c.eq("O11 former", reader_problems(Rows(corrupt(res, "event_participant", ip, 4, 2)), True),
         ["corrupt table 'event': row 7: order_master e7 and its figure disagree"])
    c.eq("O11 vacancy", reader_problems(Rows(corrupt(res, "event_value", iv(7, "vacancy"), 2, 1)), True),
         ["corrupt table 'event': row 7: order_master e7 and its figure disagree"])
    import copy
    r3 = copy.deepcopy(res)
    r3["event_cause"].append((2, 3))
    c.eq("O14 a battle before the founding", reader_problems(Rows(r3), True),
         ["corrupt table 'event': row 2: battle e2 cites order fa1 that did not fight beside its winner"])
    r4 = copy.deepcopy(res)
    r4["event"][3] = (4, 1310, 1310, 22, 1, 7, 0, 50)
    c.eq("O14 far from its seat", o14_problems(Rows(r4)),
         ["corrupt table 'event': row 4: battle e4 cites order fa1 that did not fight beside its winner"])
    r5 = copy.deepcopy(res)
    r5["event"][3] = (4, 1310, 1310, 22, 1, 2, 0, 50)
    c.eq("O14 a neighbour region", o14_problems(Rows(r5)), [])
    c.eq("3 decisive without its battle citing", violations_041(Rows(dict(res, event_cause=[q for q in res["event_cause"]
                                                                                          if q != (4, 3)])), t)[:1],
         ["3: decisive e5 does not cite a battle that cites fa1"])
    c.eq("5 strength above the sum", violations_041(Rows(corrupt(res, "event_value", iv(5, "strength"), 2, 201)), t),
         ["5: e5 strength 201 outside its bounds"])
    c.eq("7.3 structure 138 ruin words", TEMPLATES_041[138].count(" when "), 6)
    c.eq("7.3 140 has {former}", "{former}" in TEMPLATES_041[140], True)
    c.eq("vectors 041 nonempty", all(vectors_041().values()), True)


# ===========================================================================
# FA-05 "Stage close" (docs/specs/fa-05-stage-close.md r1; generator 0.42.0, schema 20 unchanged, history report v22).
# Switched on by use_042() (which implies use_041() and fa_03_guilds_reference.use_042()); lead ruling L-C1: C1
# (late_window) and C2 (hunt_seat_only) are built behind their fields, shipped 1. Readings T-1 ... in
# docs/reviews/fa-05-tests-notes.md.
# ===========================================================================

V042 = False
GOLDEN_042 = os.path.join(REPO, "worldgen", "tests", "golden", "fa-05-close.txt")
FIELDS_041_ = FIELDS_041
KINDS_041_ = KINDS_041
# 10, 11: (field, kind, lo, hi, shipped, code default), appended after side_battle_max (C1 first)
CLOSE_FIELDS = (("late_window", "int", 0, 1, 1, 0), ("hunt_seat_only", "int", 0, 1, 1, 0))
_ix = [f[0] for f in FIELDS_041].index("side_battle_max") + 1
FIELDS_042 = FIELDS_041[:_ix] + CLOSE_FIELDS + FIELDS_041[_ix:]
del _ix
# 12: the battle kinds' appended role and value; 137's value `clause` (seq 6)
BATTLE_IDS_042 = ((22, "battle"), (23, "battle_at_pass"), (71, "allied_battle"), (85, "battle_led"))
ORDER_ROLE_042 = ("order", FACTION, 0, 12)
ORDERED_VALUE_042 = ("ordered", 0, 1)
OPENER_VALUE_042 = ("opener", 0, 16)
CLAUSE_VALUE_042 = ("clause", 0, 3)


def _kinds_042():
    return tuple((kid, key, ru, su, roles, values + (CLAUSE_VALUE_042,)) if kid == 137 else
                 (kid, key, ru, su, roles, values) for kid, key, ru, su, roles, values in KINDS_041)


KINDS_042 = _kinds_042()
# 5.1, 5.2: the templates of 137 to 139 at 0.42.0 (normative text)
TEMPLATES_042 = dict(TEMPLATES_041)
TEMPLATES_042[137] = ("{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:under}"
                      "{clause?|, beneath the walls of its seat|, in defence of its own hall|, before the gates it was "
                      "sworn to keep}{decisive?, and its charge turned the day|}.")
TEMPLATES_042[138] = TEMPLATES_041[138].replace("{outcome?, and was disbanded|", "{outcome?, and disbanded|")
TEMPLATES_042[139] = TEMPLATES_041[139].replace("|was disbanded at}", "|disbanded at}")
STRUCTURE_042 = dict(STRUCTURE_041)
STRUCTURE_042[137] = (("won", 2), ("clause", 4), ("decisive", 2))
# 2.2: the battle templates of 0.41.0 (game/data/history/report.toml at 0.41.0) and the order clause inserted before
# the `; ` that opens the casualty clause (in 85 after the Butcher clause)
BATTLE_TEMPLATES_041 = {
    22: "{@causes:arms_sold=new-bought arms|With |, }{winner} defeated {loser} in {@region}; {loser_dead?none|one|#} of "
        "the defeated{winner_dead? fell, and none of the victors| and one of the victors fell| and # of the victors fell}.",
    23: "{@causes:arms_sold=new-bought arms|With |, }{winner} defeated {loser} at the pass into {@region}; "
        "{loser_dead?none|one|#} of the defeated{winner_dead? fell, and none of the victors| and one of the victors "
        "fell| and # of the victors fell}.",
    71: "{@causes:arms_sold=new-bought arms|With |, }{winner}{winner_ally:with} defeated {loser}{loser_ally:with} "
        "{pass?in|at the pass into|at the pass into} {@region}; {loser_dead?none|one|#} of the defeated{winner_dead? "
        "fell, and none of the victors| and one of the victors fell| and # of the victors fell}.",
    85: "{@causes:arms_sold=new-bought arms|With |, }{winner}{winner_general:under}{winner_ally:with} defeated {loser}"
        "{loser_general:under}{loser_ally:with} {pass?in|at the pass into|at the pass into} {@region}"
        "{@causes:bearer_corrupted=gave no quarter| and |}; {loser_dead?none|one|#} of the defeated{winner_dead? fell, "
        "and none of the victors| and one of the victors fell| and # of the victors fell}.",
}
ORDER_CLAUSE_042 = "{ordered?, with |}{order:all}{ordered? at its side|}"
CASUALTY_OPEN = "; {loser_dead?"


def battle_template_042(t):
    """2.2: the order clause immediately before the casualty clause's `; ` (unchanged when already there)."""
    if ORDER_CLAUSE_042 in t:
        return t
    i = t.index(CASUALTY_OPEN)
    return t[:i] + ORDER_CLAUSE_042 + t[i:]


BATTLE_TEMPLATES_042 = {k: battle_template_042(v) for k, v in BATTLE_TEMPLATES_041.items()}
# P6-01 1 (docs/specs/p6-01-carried-followups.md r1, generator 0.43.0): FA-05 2.2 amended for kinds 71 and 85 only;
# 22 and 23 keep the clause above (lead ruling L-3). The 0.42.0 rules are served unchanged; the golden-042 lines and
# root-042 use the amended text while STAMP_043 is on (as p3_report_reference.STAMP_043).
ORDER_CLAUSE_043 = "{ordered?, and |}{order:all}{ordered? fought on the winning side|}"
STAMP_043 = True
BATTLE_TEMPLATES_043 = {k: (v.replace(ORDER_CLAUSE_042, ORDER_CLAUSE_043) if k in (71, 85) else v)
                        for k, v in BATTLE_TEMPLATES_042.items()}


def battle_templates_current():
    """The battle templates of the served stamp: 0.43.0's (P6-01 1) or FA-05's."""
    return BATTLE_TEMPLATES_043 if STAMP_043 else BATTLE_TEMPLATES_042
OCCASION_LATE_YEARS = 100   # 5.3 (guilds.hpp; report wording, not a rule)
SUMMARY_FAITH_PINNED = 4    # 6 item 4 (digest.hpp)
SUMMARY_LINES_MAX_042 = 800   # 6 item 9
LATE_EDITS = dict(SMALL_EDITS, late_window=1)   # 10: orders-late (orders-small with humans' windows open)
GOLDEN_CASES_042 = list(GOLDEN_CASES_041)        # 16.3: the same world cases


def use_042():
    """FA-05: the 0.42.0 constants and rules (H1, the battle's orders through conflict, 5.1's clause, C1, C2, the
    reader order of 13, 6's pins and master); the guild side (5.2, 5.3) through fa_03_guilds_reference.use_042."""
    global V042, VERSION, HEADER, KINDS, KEY, K, TEMPLATES, STRUCTURE, FIELDS, FIELD_NAMES, INT_FIELDS
    if V042:
        return
    use_041()
    f3.use_042()
    V042 = True
    VERSION, HEADER = "0.42.0", "# worldgen history v22"
    KINDS = KINDS_042
    KEY = {k[0]: k[1] for k in KINDS}
    K = {k[1]: k[0] for k in KINDS}
    TEMPLATES, STRUCTURE = dict(TEMPLATES_042), dict(STRUCTURE_042)
    FIELDS = FIELDS_042
    FIELD_NAMES = tuple(f[0] for f in FIELDS)
    INT_FIELDS = tuple(f[0] for f in FIELDS if f[1] == "int")


def unuse_042():
    """P6-01 8.1: back to the 0.41.0 constants after a served 0.42.0 chain (p3_report_reference's default version turns
    0.42.0 on at import), so that a script that builds on the 0.41.0 catalogue gets it whatever was imported first."""
    global V042, VERSION, HEADER, KINDS, KEY, K, TEMPLATES, STRUCTURE, FIELDS, FIELD_NAMES, INT_FIELDS
    if not V042:
        return
    V042 = False
    VERSION, HEADER = "0.41.0", "# worldgen history v21"
    KINDS = KINDS_041
    KEY = {k[0]: k[1] for k in KINDS}
    K = {k[1]: k[0] for k in KINDS}
    TEMPLATES, STRUCTURE = dict(TEMPLATES_041), dict(STRUCTURE_041)
    FIELDS = FIELDS_041
    FIELD_NAMES = tuple(f[0] for f in FIELDS)
    INT_FIELDS = tuple(f[0] for f in FIELDS if f[1] == "int")


def tuning_named_042(name):
    """tuning_named with orders-late (10)."""
    if name == "orders-late":
        import copy
        t = shipped()
        p = os.path.join(DATA_DIR, name + ".toml")
        t.update(copy.deepcopy(read_fixture(p) if os.path.exists(p) else LATE_EDITS))
        return t
    return tuning_named(name)


# --- pure functions of FA-05 -------------------------------------------------------------------------------------

def clause_of(at_seat, telling):
    """5.1: 0 when at_seat is 0, else 1 + telling."""
    return 0 if not at_seat else 1 + telling


def opener_of(occasion, occ_year, year):
    """5.3: 0 when occasion is 0; occasion when the cited occasion is at most OCCASION_LATE_YEARS old, else
    occasion + 8."""
    if not occasion:
        return 0
    return occasion if occ_year >= year - OCCASION_LATE_YEARS else occasion + 8


def window_of(E, A, open_pm, close_pm, late):
    """10 (C1): (Y_open(c), Y_close(c)) of a realm whose race awoke in A (None: never)."""
    yo, yc = windows(E, open_pm, close_pm)
    if late and A is not None and A > yo:
        return A + (E - A) * open_pm // 1000, A + (E - A) * close_pm // 1000
    return yo, yc


def term_near(charge, hunt_seat_only, R, r, border):
    """FA-04a 1.2 item 4 with 11 (C2): is an order seated in region r near a battle in region R."""
    if not (R == r or (min(R, r), max(R, r)) in border):
        return False
    return not (charge == HUNT and hunt_seat_only and R != r)


def summary_pins_042(events):
    """6 item 3: P_O over [(id, key, outcome, order)]: every 139, every 136, every 138 with outcome 1, then the first
    138 of each order, ascending id; each added while |P_O| < 12 (an event already in P_O is not added again)."""
    out = []
    evs = sorted(events)

    def add(e):
        if len(out) < 12 and e not in out:
            out.append(e)
    for want in ("order_bereft", "order_founded"):
        for e, key, _oc, _o in evs:
            if key == want:
                add(e)
    for e, key, oc, _o in evs:
        if key == "order_seat_lost" and oc == 1:
            add(e)
    seen = set()
    for e, key, _oc, o in evs:
        if key == "order_seat_lost" and o not in seen:
            seen.add(o)
            add(e)
    return out


def faith_pins(events):
    """6 item 4: P_F over [(id, key)]: every 130 ascending, then every 131 ascending, while |P_F| < 4."""
    out = []
    for want in ("faith_changed", "cult_uncovered"):
        for e, key in sorted(events):
            if key == want and len(out) < SUMMARY_FAITH_PINNED:
                out.append(e)
    return out


def tribute_part(n, p):
    """6 item 5: the bond line's tribute part."""
    return "; tribute %d %s, %d %s" % (n, "time" if n == 1 else "times", p, "person" if p == 1 else "people")


def betrayal_share(w):
    """3.3: (betrayed, closed) of a world: `alliance` rows with until_event != 0, and those closed by a 67."""
    closed = [q for q in w.rel if q[4] == "alliance" and q[8] not in (None, 0)]
    return sum(1 for q in closed if w.key(q[8]) == "alliance_betrayed"), len(closed)


# --- reader checks of 13 on rows -----------------------------------------------------------------------------------

def o8_ok_042(w, e):
    """13 O8 (amended): when the catalogue holds `clause`, the 137's year equals its battle's, and clause is 5.1's."""
    if w.val(e, "clause") is None:
        return True
    b = (w.cause_list(e) or [0])[0]
    return w.year(e) == w.year(b) and w.val(e, "clause") == clause_of(w.val(e, "at_seat"), w.val(e, "telling"))


def battle_orders_want(w, b):
    """13 O15: the orders whose service events (136, or 139 with outcome 1) are b's causes, ascending."""
    return sorted({w.one(x, "order") for x in w.cause_list(b) if w.key(x) in ("order_founded", "order_bereft")})


def o15_problems(w, first=False):
    """13 O15: every battle's `order` participants are the orders of its service-event causes, ascending; `ordered`
    is 1 exactly when there is one (only when the catalogue holds `ordered`)."""
    out = []
    for b in sorted(w.of(*BATTLE_KINDS_041)):
        od = w.val(b, "ordered")
        if od is None:
            continue
        want = battle_orders_want(w, b)
        if w.role(b, "order") != want or od != (1 if want else 0):
            out.append(ev_at(b) + "battle e%d names orders that do not match its causes" % b)
            if first:
                return out
    return out


def violations_042(w, t):
    """14 items 1 (on rows: year, a greater id, no 137 in a quiet phase), 2 (O15), 4, 6 (P_O), 8 (budget), 9 (C1),
    10 (C2) as rows show them."""
    out = []
    for e in w.of("order_fought"):
        b = (w.cause_list(e) or [0])[0]
        if w.year(e) != w.year(b) or e <= b:
            out.append("1: 137 e%d and its battle e%d" % (e, b))
        if w.quiet(e):
            out.append("1: 137 e%d in a quiet step" % e)
    out += ["2: " + m for m in o15_problems(w)]
    for e in w.of("order_fought"):
        if w.val(e, "clause") is not None and w.val(e, "clause") != clause_of(w.val(e, "at_seat"), w.val(e, "telling")):
            out.append("4: 137 e%d clause" % e)
    if len(w.order_events()) > 150:
        out.append("8: %d order events" % len(w.order_events()))
    if t.get("late_window", 0):
        E = w.end
        for e in w.of("order_founded"):
            if w.val(e, "record") == 1:
                continue
            c = w.one(e, "civilization")
            rc = w.race.get(w.civ[c][2]) if c in w.civ else None
            lo, hi = window_of(E, rc[10] if rc else None, t["open_permille"], t["close_permille"], 1)
            if not (lo <= w.year(e) < hi):
                out.append("9: 136 e%d of c%d in %d outside [%d, %d)" % (e, c, w.year(e), lo, hi))
    if t.get("hunt_seat_only", 0):
        for b in sorted(w.of(*BATTLE_KINDS_041)):
            for x in w.cause_list(b):
                if w.key(x) not in ("order_founded", "order_bereft"):
                    continue
                o = w.one(x, "order")
                f = w.orders.get(o)
                if f is None or f[13] != HUNT:
                    continue
                r = w.ev[b][5]
                ok = any(w.seat_order(sid) == o and s[10] < b and not (s[12] and s[12] < b) and s[3] == r
                         for sid, s in w.seats.items())
                if not ok:
                    out.append("10: battle e%d cites hunt order fa%d away from its seat's region" % (b, o))
    return out


# --- the golden file ---------------------------------------------------------------------------------------------

def vectors_042():
    """16.3: the formula vectors of golden/fa-05-close.txt."""
    v = {}
    v["clause"] = ["%d %d -> %d" % (a, t, clause_of(a, t)) for a in (0, 1) for t in (0, 1, 2)]
    v["opener"] = ["%d %d %d -> %d" % (o, oy, y, opener_of(o, oy, y)) for o in range(0, 9)
                   for oy, y in ((4000, 4000), (3901, 4000), (3900, 4000), (3899, 4000), (3801, 4000), (0, 99),
                                 (0, 100), (0, 101))]
    v["window_c"] = []
    for E, A in ((6000, None), (6000, 0), (6000, 1200), (6000, 1201), (6000, 4932), (6000, 5006), (6000, 5543),
                 (6000, 5637), (2000, 1500), (12000, 11999)):
        for op, cl in ((200, 800), (50, 900), (0, 1000)):
            for late in (0, 1):
                lo, hi = window_of(E, A, op, cl, late)
                v["window_c"].append("%d %s %d %d %d -> %d %d" % (E, "-" if A is None else A, op, cl, late, lo, hi))
    v["term_near"] = ["%d %d %d %d -> %d" % (ch, hs, R, r, term_near(ch, hs, R, r, {(1, 2)}))
                      for ch in (1, 3, HUNT) for hs in (0, 1) for R, r in ((1, 1), (2, 1), (1, 2), (3, 1))]
    v["pins_042"] = [_j(summary_pins_042(evs)) for evs in (
        [],
        [(5, "order_seat_lost", 0, 1), (7, "order_seat_lost", 0, 1), (9, "order_seat_lost", 0, 2)],
        [(1, "order_founded", None, 1), (2, "order_seat_lost", 1, 1), (3, "order_seat_lost", 0, 1),
         (4, "order_bereft", None, 2), (6, "order_seat_lost", 0, 2)],
        [(i, "order_founded", None, i) for i in range(1, 12)] + [(20, "order_seat_lost", 0, 1),
                                                                  (21, "order_seat_lost", 0, 2)],
        [(i, "order_bereft", None, i) for i in range(1, 15)])]
    v["faith_pins"] = [_j(faith_pins(evs)) for evs in (
        [], [(3, "cult_uncovered"), (2, "faith_changed")],
        [(i, "faith_changed") for i in (9, 4, 7)] + [(1, "cult_uncovered"), (2, "cult_uncovered")],
        [(i, "cult_uncovered") for i in range(1, 7)])]
    v["tribute"] = [tribute_part(n, p) for n in (1, 2, 11) for p in (0, 1, 40)]
    bt = battle_templates_current()   # P6-01 1
    v["battle_template"] = ["%d %s" % (k, bt[k]) for k in sorted(bt)]
    v["tuning_042"] = ["%s -> %s" % (sorted(edit), " | ".join(tuning_messages(dict(shipped_042(), **edit))))
                       for edit in ({}, {"late_window": 2}, {"late_window": -1}, {"hunt_seat_only": 2},
                                    {"late_window": 0, "hunt_seat_only": 0})]
    return v


def shipped_042():
    import copy
    return {f[0]: copy.deepcopy(f[4]) for f in FIELDS_042}


def world_case_lines_042(name, res):
    """16.3: the 0.41.0 case lines, then the battles naming orders, the 137 years and the betrayal share."""
    w = Rows(res)
    out = world_case_lines_041(name, res)
    named = [(b, tuple(w.role(b, "order")), w.val(b, "ordered")) for b in w.of(*BATTLE_KINDS_041)
             if w.val(b, "ordered")]
    fy = [(e, w.year(e), (w.cause_list(e) or [0])[0], w.year((w.cause_list(e) or [0])[0])) for e in w.of("order_fought")]
    bt, cl = betrayal_share(w)
    at = len(out) - len(stats_of_tables(w)) - 1
    out[at:at] = ["table battle_orders %d %s" % (len(named), table_hash(named)),
                  "table fought_years %d %s" % (len(fy), table_hash(fy)),
                  "betrayals %d %d" % (bt, cl)]
    return out


GOLDEN_042_HEADER = """\
# FA-05 16.3: golden values of the stage close (generator 0.42.0, schema 20, report v22), written by
# worldgen/tests/reference/fa_04_orders_reference.py golden-042 (the test writer's reference, never from C++ output).
# Lines: vector <name> <count> <sha256 of the lines, each followed by LF> (5.1's clause, 5.3's opener, 10's windows
# (C1), 11's nearness (C2), 6's pins P_O and P_F, 6 item 5's tribute part, 2.2's battle templates, the bounds of the
# two fields; `vectors-042 NAME` prints them); fields <10, 11 with their shipped values>; kind <id> <key> values
# <...> roles <...> (12); template <id> <sha256> (2.2, 5.1 to 5.3); constant <name> <value>; then the world cases of
# 16.3 from the whole-world replay at 0.42.0: `case <name> <tuning> <seed> <size>`, the lines of fa-04a-orders.txt,
# `table battle_orders <n> <sha256>` (battles with `ordered` 1: id, order participants, ordered), `table fought_years
# <n> <sha256>` (137 id, year, battle id, battle year), `betrayals <betrayed> <closed>` (3.3); `case <name> PENDING`
# when its world was not given (`golden-042 PATH --inputs DIR [--data ROOT]`; ROOT a 0.42.0 data root, `root-042`
# while game/data is 0.41.0's). The world cases follow the calibrated allied_strain_permille (17.2): re-record them
# at integration from the merged game/data.
"""


def _prr_v23():
    """P6-02 round two: the header constant follows the served report version (v23 at 0.44.0)."""
    import p3_report_reference as prr
    rm = sys.modules.get("p6_02_roads_model")
    # use_042 below the serve resets the model's ON, not the serve's (run as a script, the serve is __main__)
    served = any(getattr(m, "ON", False) and hasattr(m, "use_044") for m in
                 (sys.modules.get("p6_02_serve"), sys.modules.get("__main__")) if m is not None)
    return bool(getattr(prr, "V23", False)) or bool(rm is not None and getattr(rm, "ON", False)) or served


def golden_text_042(inputs=None, root=None):
    # P6-02 round two: the world cases run first; vectors_042 leaves module state behind (its fixture worlds) that
    # changed the replayed worlds (orders-small-0-512 founded 5 orders against the C++ world's and the replay's 4)
    cases = []
    for name, tname, seed, size in GOLDEN_CASES_042:
        db = os.path.join(inputs, name + ".db") if inputs else None
        if db is None or not os.path.exists(db):
            cases.append("case %s PENDING" % name)
            continue
        res = run_named(db, tname, root)
        res["race"] = rows_of_db(db).get("race", [])
        cases.append("case %s %s %d %d" % (name, tname, seed, size))
        cases += world_case_lines_042(name, res)
    out = [GOLDEN_042_HEADER.rstrip("\n")]
    for name, lines in sorted(vectors_042().items()):
        out.append("vector %s %d %s" % (name, len(lines), vec_hash(lines)))
    out.append("fields " + " ".join("%s=%d" % (f[0], f[4]) for f in CLOSE_FIELDS))
    rows = {kid: (key, roles, values) for kid, key, _ru, _su, roles, values in KINDS_042}
    for kid, key in BATTLE_IDS_042:
        out.append("kind %d %s values +%s:%d-%d roles +%s:%d-%d" % ((kid, key) + ORDERED_VALUE_042 + (ORDER_ROLE_042[0],)
                                                                      + ORDER_ROLE_042[2:]))
    out.append("kind 132 guild_founded values +%s:%d-%d roles +" % OPENER_VALUE_042)
    k137 = rows[137]
    out.append("kind 137 %s values %s roles %s" % (k137[0], ",".join("%s:%d-%d" % v for v in k137[2]),
                                                   ",".join(r[0] for r in k137[1])))
    tpl = dict(battle_templates_current())   # P6-01 1
    tpl.update({k: TEMPLATES_042[k] for k in (137, 138, 139)})
    tpl.update({k: f3.TEMPLATES_042[k] for k in (132, 133, 135)})
    for k in sorted(tpl):
        out.append("template %d %s" % (k, hashlib.sha256(tpl[k].encode()).hexdigest()))
    out += ["constant OCCASION_LATE_YEARS %d" % OCCASION_LATE_YEARS, "constant SUMMARY_FAITH_PINNED %d" %
            SUMMARY_FAITH_PINNED, "constant SUMMARY_ORDER_PINNED 12", "constant header # worldgen history " + ("v24" if _prr_v23() else "v22")]   # P6-09a (L-M1 as L-A1): v24 (P6-02: v23)
    out += cases
    return "\n".join(out) + "\n"


def write_root_042(src, dst):
    """A copy of `src` at `dst` with 0.42.0's data: the two fields of 10 and 11 (shipped 1, after side_battle_max),
    the report rows of 22, 23, 71, 85 (2.2), 132, 133, 135 (5.2, 5.3) and 137 to 139 (5.1, 5.2). allied_strain_permille
    keeps the source's value (3: calibrated by validation, 17.2). Unchanged where already 0.42.0."""
    write_root_041(src, dst)
    op = os.path.join(dst, "history", "orders.toml")
    with open(op, encoding="utf-8") as f:
        text = f.read()
    if "late_window" not in text:
        m = re.search(r"^side_battle_max = .*$", text, re.M)
        text = text[:m.end()] + "".join("\n%s = %d" % (f[0], f[4]) for f in CLOSE_FIELDS) + text[m.end():]
        with open(op, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    bt = battle_templates_current()   # P6-01 1
    tpl = {"battle": bt[22], "battle_at_pass": bt[23], "allied_battle": bt[71], "battle_led": bt[85]}
    tpl.update({KEY[k]: TEMPLATES_042[k] for k in (137, 138, 139)})
    tpl.update({f3.KEY_042[k]: f3.TEMPLATES_042[k] for k in (132, 133, 135)})
    rp = os.path.join(dst, "history", "report.toml")
    with open(rp, encoding="utf-8") as f:
        lines = f.read().split("\n")
    out = []
    for ln in lines:
        m = re.match(r'^  \{ kind = "([a-z_]+)", salience = (\d+), template = ', ln)
        if m and m.group(1) in tpl:
            ln = '  { kind = "%s", salience = %s, template = %s },' % (m.group(1), m.group(2), _tv(tpl[m.group(1)]))
        out.append(ln)
    with open(rp, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    return dst


def hand_res_042():
    """hand_res_041 at 0.42.0: battle e2 names no order (ordered 0), battle e4 names fa1 (its cause e3; ordered 1),
    the 137 e5 in its battle's year with clause 1 + telling 2 = 3."""
    res = hand_res_041()
    res["event_kind_role"].append((22, 3, "order", FACTION, 0, 12))
    res["event_kind_value"].append((22, 1, "ordered"))
    res["event_participant"].append((4, 3, 3, FACTION, 1))
    res["event_value"] += [(2, 1, 0), (4, 1, 1)]
    cseq = [i + 1 for i, v in enumerate(next(k for k in KINDS if k[0] == 137)[5]) if v[0] == "clause"][0]
    res["event_value"].append((5, cseq, 3))
    return res


def self_test_042(c):
    """The 0.42.0 checks (after use_042)."""
    import copy
    t = dict(shipped())
    c.eq("10, 11 shipped fields", [t["late_window"], t["hunt_seat_only"]], [1, 1])
    c.eq("10, 11 after side_battle_max", FIELD_NAMES[FIELD_NAMES.index("side_battle_max") + 1:][:2],
         ("late_window", "hunt_seat_only"))
    c.eq("10 bound", tuning_messages(dict(t, late_window=2)), ["history.orders late_window 2 is outside 0 to 1"])
    c.eq("5.1 clause", [clause_of(a, x) for a in (0, 1) for x in (0, 1, 2)], [0, 0, 0, 1, 2, 3])
    c.eq("5.3 opener", [opener_of(0, 1, 2), opener_of(3, 3900, 4000), opener_of(3, 3899, 4000), opener_of(8, 0, 5000)],
         [0, 3, 11, 16])
    c.eq("10 humans", window_of(6000, 4932, 200, 800, 1), (4932 + 1068 * 200 // 1000, 4932 + 1068 * 800 // 1000))
    c.eq("10 an early race keeps the world's window", window_of(6000, 1200, 200, 800, 1), (1200, 4800))
    c.eq("10 late 0", window_of(6000, 4932, 200, 800, 0), (1200, 4800))
    c.eq("11 hunt in a neighbour region", (term_near(HUNT, 1, 2, 1, {(1, 2)}), term_near(HUNT, 0, 2, 1, {(1, 2)}),
                                           term_near(1, 1, 2, 1, {(1, 2)}), term_near(HUNT, 1, 1, 1, set())),
         (False, True, True, True))
    c.eq("6 item 3 pins: the first 138 of each order",
         summary_pins_042([(3, "order_seat_lost", 0, 1), (5, "order_seat_lost", 0, 1), (6, "order_seat_lost", 0, 2),
                           (1, "order_founded", None, 1)]), [1, 3, 6])
    c.eq("6 item 4 pins", faith_pins([(9, "cult_uncovered"), (2, "faith_changed"), (1, "cult_uncovered")]), [2, 1, 9])
    c.eq("6 item 5", (tribute_part(1, 1), tribute_part(2, 40)), ("; tribute 1 time, 1 person", "; tribute 2 times, 40 people"))
    c.eq("2.2 battle 22", BATTLE_TEMPLATES_042[22].count(ORDER_CLAUSE_042 + "; {loser_dead?"), 1)
    c.eq("2.2 battle 85 after the Butcher clause",
         ("gave no quarter| and |}" + ORDER_CLAUSE_042) in BATTLE_TEMPLATES_042[85], True)
    c.eq("5.2 138, 139", ("and was disbanded" in TEMPLATES_042[138], "|disbanded at}" in TEMPLATES_042[139]), (False, True))
    res = hand_res_042()
    w = Rows(res)
    c.eq("042 hand world passes O1 to O15", reader_problems(w), [])
    c.eq("042 hand world invariants", violations_042(w, t), [])
    iv = lambda r, e, k: next(i for i, q in enumerate(r["event_value"]) if q[0] == e and q[1] == w.val_seq[w.ev[e][3]][k])  # noqa: E731
    c.eq("O8 clause", reader_problems(Rows(corrupt(res, "event_value", iv(res, 5, "clause"), 2, 2)), True),
         ["corrupt table 'event': row 5: order_fought e5 and its battle disagree"])
    r2 = copy.deepcopy(res)
    r2["event"][4] = (5, 1311, 1311) + tuple(r2["event"][4][3:])
    c.eq("O8 a year after the battle", reader_problems(Rows(r2), True),
         ["corrupt table 'event': row 5: order_fought e5 and its battle disagree"])
    c.eq("O15 ordered without an order", reader_problems(Rows(corrupt(res, "event_value", iv(res, 2, "ordered"), 2, 1)),
                                                         True),
         ["corrupt table 'event': row 2: battle e2 names orders that do not match its causes"])
    r3 = copy.deepcopy(res)
    r3["event_participant"] = [p for p in r3["event_participant"] if not (p[0] == 4 and p[2] == 3)]
    c.eq("O15 a cited order not named", reader_problems(Rows(r3), True),
         ["corrupt table 'event': row 4: battle e4 names orders that do not match its causes"])
    r4 = copy.deepcopy(res)
    r4["event_cause"].append((2, 3))
    c.eq("13 O14 before O15", reader_problems(Rows(r4), True),
         ["corrupt table 'event': row 2: battle e2 cites order fa1 that did not fight beside its winner"])
    r5 = copy.deepcopy(res)
    r5["faction"] = [tuple(f[:12]) + (4,) + tuple(f[13:]) for f in r5["faction"]]   # status in exile with no host
    r5["event_cause"].append((2, 3))
    ms = reader_problems(Rows(r5))
    c.eq("13 O14, O15, then O13", [m.split(": ", 2)[-1][:20] for m in ms[1:]],
         ["battle e2 cites orde", "battle e2 names orde", "order fa1 status 4 d"])
    c.eq("3.3 betrayal share", betrayal_share(Rows(dict(res, relation=res["relation"] + [
        (CIV, 1, CIV, 2, "alliance", 100, 200, 1, 2), (CIV, 1, CIV, 2, "alliance", 300, None, 4, 0)]))), (0, 1))
    c.eq("vectors 042 nonempty", all(vectors_042().values()), True)
    c.eq("fa_03 0.42.0 templates", (f3.TEMPLATES_042[133].count("came by word to"), f3.TEMPLATES_042[135].count("|fled}")),
         (1, 1))


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

def _opt(argv, name, default=None):
    return argv[argv.index(name) + 1] if name in argv and argv.index(name) + 1 < len(argv) else default


def _paths(argv):
    skip = {i + 1 for i, a in enumerate(argv) if a in ("--tuning", "--data", "--inputs", "--version")}
    return [a for i, a in enumerate(argv) if not a.startswith("--") and i not in skip]


def cmd_fixtures(_argv):
    os.makedirs(DATA_DIR, exist_ok=True)
    bad = 0
    for name, edits in (("orders-small", SMALL_EDITS), ("orders-forced", FORCED_EDITS), ("zero", ZERO_EDITS)) + \
            ((("orders-late", dict(SMALL_EDITS, late_window=1)),) if V042 else ()):
        p = os.path.join(DATA_DIR, name + ".toml")
        with open(p, "w", encoding="ascii", newline="\n") as f:
            f.write(toml_text(name, edits))
        back = read_fixture(p)
        if back != edits:
            print("fixture %s does not read back: %r" % (name, back))
            bad += 1
        msgs = tuning_messages(dict(shipped(), **back))
        if msgs:
            print("fixture %s: %s" % (name, msgs))
            bad += 1
        print("wrote %s (%d fields)" % (p, len(edits)))
    return 1 if bad else 0


def _check(paths, tname, root, replay):
    t = tuning_named(tname)
    bad = 0
    for path in paths:
        fr = rows_of_db(path)
        w = Rows(fr)
        probs = reader_problems(w) + violations(w, t) + (violations_041(w, t) if V041 else []) + \
            (violations_042(w, t) if V042 else [])
        drawn = {}
        if replay:
            dp, drawn = draw_problems(w, t)
            probs += dp
            import time
            t0 = time.time()
            rd, _rep = replay_differences(path, tname, root, fr)
            probs += rd
            print("%s: whole-world replay in %.1fs, %d differences" % (path, time.time() - t0, len(rd)))
        print("%s %s: %d problems; %s%s" % (path, tname, len(probs), " ".join("%s=%s" % kv for kv in stats_of_tables(w)),
                                            (" draws " + " ".join("%s=%d" % kv for kv in sorted(drawn.items())))
                                            if drawn else ""))
        for p in probs[:40]:
            print("  problem: %s" % p)
        bad += len(probs)
    return 1 if bad else 0


def cmd_selfcheck(argv):
    """The 0.39.0 replay of each world's geography and the rows checks on the replayed rows (the reference against
    itself: 13.2, 16 and the draws)."""
    tname = _opt(argv, "--tuning", "shipped")
    root = _opt(argv, "--data")
    t = tuning_named(tname)
    bad = 0
    import time
    for path in _paths(argv):
        fr = rows_of_db(path)
        t0 = time.time()
        res = run_named(path, tname, root)
        res["race"] = fr["race"]
        res["meta"] = fr["meta"]
        res["_end"] = fr["_end"]
        res["region_border"] = fr.get("region_border", [])   # FA-04a O14's neighbours (geography, not replayed)
        w = Rows(res)
        probs = reader_problems(w) + violations(w, t) + (violations_041(w, t) if V041 else []) + \
            (violations_042(w, t) if V042 else [])
        dp, drawn = draw_problems(w, t)
        probs += dp
        n136 = len(w.of("order_founded"))
        wo = res.get("_world")
        if V041 and wo is not None:   # 10.1 OB4 from the records of 1.6; 6 items 7 and 8 from the replay's log
            parts = getattr(wo, "order_parts", [])
            sides = {(q["battle"], q["civ"]): q["won"] for q in parts}
            ol = wo.orders.log if wo.orders is not None else []
            print("  OB4 sides with a term %d, won %d; records %d, decisive %d; new seats %s; emblems %s" % (
                len(sides), sum(1 for v in sides.values() if v), len(parts), sum(1 for q in parts if q["decisive"]),
                [x[3:] for x in ol if x[1] == "new seat"], [x[2:] for x in ol if x[1] == "emblem"]))
        print("%s %s %s replay (%.1fs): %d problems; %s; draws %s; orders %d" % (
            path, tname, VERSION, time.time() - t0, len(probs), " ".join("%s=%s" % kv for kv in stats_of_tables(w)),
            " ".join("%s=%d" % kv for kv in sorted(drawn.items())), n136))
        for p in probs[:20]:
            print("  problem: %s" % p)
        if "--block" in argv:
            for ln in orders_block(w, "full"):
                print("    " + ln)
        bad += len(probs)
    return 1 if bad else 0


def cmd_i0(argv):
    """16 item 14 on 0.38.0 worlds: the replay with `zero` equals the file in every history table."""
    bad = 0
    for path in _paths(argv):
        rd, _rep = replay_differences(path, "zero", _opt(argv, "--data"))
        print("%s: I0 replay (zero) %d differences" % (path, len(rd)))
        for p in rd[:10]:
            print("  " + p)
        bad += len(rd)
    return 1 if bad else 0


def add_hunt_039(path):
    """R-T24: an r1 history/orders.toml (game/data at the FA-04 integration, before the engineer's r2 change) with 11.3
    r2's hunt fields added: found_permille.hunt 900 (interim), founders.hunt and emblems.hunt (11.5). Unchanged when
    found_permille already holds `hunt`."""
    t = shipped()
    with open(path, encoding="utf-8") as f:
        text = f.read()
    m = re.search(r"^found_permille = \{[^}\n]*\}", text, re.M)
    if m is None or "hunt" in m.group(0):
        return False
    text = text[:m.end() - 1].rstrip() + ", hunt = %d }" % t["found_permille"]["hunt"] + text[m.end():]
    for table, value in (("founders", t["founders"]["hunt"]), ("emblems", t["emblems"]["hunt"])):
        head = "[history.orders.%s]\n" % table
        i = text.index(head) + len(head)
        j = text.find("\n[", i)
        rest = "" if j < 0 else "\n" + text[j:].lstrip("\n")
        text = text[:len(text) if j < 0 else j].rstrip("\n") + "\nhunt = %s\n" % _tv(list(value)) + rest
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return True


def write_root_039(src, dst):
    """A copy of the data root `src` at `dst` with 11.3's history/orders.toml (shipped values), 11.5's culture forms
    and 12.2's report rows: the verification root of `selfcheck` while game/data is 0.38.0's."""
    import shutil
    if os.path.exists(dst):
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    op = os.path.join(dst, "history", "orders.toml")
    if os.path.exists(op):
        add_hunt_039(op)   # r2: a root of r1 (no `hunt`) gains 11.3's hunt fields; an r2 root is copied as it is
        return dst
    t = shipped()
    with open(os.path.join(dst, "history", "orders.toml"), "w", encoding="ascii", newline="\n") as f:
        f.write("# FA-04 verification root (fa_04_orders_reference.py root-039): 11.3's shipped values\n"
                "[history.orders]\n")
        for k in FIELD_NAMES:
            f.write("%s = %s\n" % (k, _tv(t[k])))
    cd = os.path.join(dst, "cultures")
    for fn in sorted(os.listdir(cd)):
        ck = fn[:-5]
        if ck not in CULTURE_FORMS:
            continue
        p = os.path.join(cd, fn)
        with open(p, encoding="utf-8") as f:
            lines = f.read().split("\n")
        out = []
        for x in lines:
            out.append(x)
            if x.strip() == "[culture.%s.naming]" % ck:
                out += ["%s = %s" % (k, _tv(list(v))) for k, v in CULTURE_FORMS[ck].items()]
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(out))
    rp = os.path.join(dst, "history", "report.toml")
    with open(rp, encoding="utf-8") as f:
        text = f.read()
    i = text.rindex("]")
    rows = "".join('  { kind = "%s", salience = %d, template = %s },\n' % (KEY[k], SALIENCE[k], _tv(TEMPLATES[k]))
                   for k in sorted(KEY))
    head = text[:i].rstrip()
    if not head.endswith(","):
        head += ","
    with open(rp, "w", encoding="utf-8", newline="\n") as f:
        f.write(head + "\n" + rows + text[i:])
    return dst


def cmd_golden(argv):
    path = argv[0] if argv and not argv[0].startswith("--") else GOLDEN
    text = golden_text(_opt(argv, "--inputs"), _opt(argv, "--data"))
    if path == "-":
        sys.stdout.write(text)
    else:
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("wrote %s" % path)
    return 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd, rest = argv[0], argv[1:]
    if _opt(rest, "--version") == "0.42.0" or cmd in ("golden-042", "vectors-042", "root-042"):
        use_042()
    elif _opt(rest, "--version") == "0.41.0" or cmd in ("golden-041", "vectors-041", "root-041"):
        use_041()
    elif cmd in ("check-world", "selfcheck") and _paths(rest) and _opt(rest, "--version") is None:
        gv = rows_of_db(_paths(rest)[0])["meta"].get("generator_version", "")
        if tuple(int(x) for x in gv.split(".")) >= (0, 42, 0):
            use_042()
        elif tuple(int(x) for x in gv.split(".")) >= (0, 41, 0):
            use_041()
    if cmd == "self-test":
        return self_test()
    if cmd == "fixtures":
        return cmd_fixtures(rest)
    if cmd == "check-world":
        return _check(_paths(rest), _opt(rest, "--tuning", "shipped"), _opt(rest, "--data"), "--replay" in rest)
    if cmd == "selfcheck":
        return cmd_selfcheck(rest)
    if cmd == "i0":
        return cmd_i0(rest)
    if cmd == "root-039":
        print(write_root_039(rest[0], rest[1]))
        return 0
    if cmd == "golden":
        return cmd_golden(rest)
    if cmd == "golden-041":
        path = rest[0] if rest and not rest[0].startswith("--") else GOLDEN_041
        text = golden_text_041(_opt(rest, "--inputs"), _opt(rest, "--data"))
        if path == "-":
            sys.stdout.write(text)
        else:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            print("wrote %s" % path)
        return 0
    if cmd == "golden-042":
        path = rest[0] if rest and not rest[0].startswith("--") else GOLDEN_042
        text = golden_text_042(_opt(rest, "--inputs"), _opt(rest, "--data"))
        if path == "-":
            sys.stdout.write(text)
        else:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            print("wrote %s" % path)
        return 0
    if cmd == "vectors-042":
        for ln in vectors_042()[rest[0]]:
            print(ln)
        return 0
    if cmd == "root-042":
        print(write_root_042(rest[0], rest[1]))
        return 0
    if cmd == "vectors-041":
        for ln in vectors_041()[rest[0]]:
            print(ln)
        return 0
    if cmd == "root-041":
        print(write_root_041(rest[0], rest[1]))
        return 0
    if cmd == "vectors":
        for ln in vectors()[rest[0]]:
            print(ln)
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.modules.setdefault("fa_04_orders_reference", sys.modules["__main__"])
    sys.exit(main(sys.argv[1:]))
