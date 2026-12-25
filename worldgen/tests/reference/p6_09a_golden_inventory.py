#!/usr/bin/env python3
"""P6-09a 20.2 step 2: the inventory of the golden files (docs/specs/p6-09a-named-monsters.md r1).

Classifies every line of every file under worldgen/tests/golden/ as

  F    fixture root, hand grid, formula or hand-made fixture: must not move at 0.61.0 (20.1 item 1)
  S-H  shipped data, history tables or history report: moves; re-recorded from the replay or retired (step 7)
  S-D  shipped data, derived tables or world report: moves; re-recorded by its derived reference (step 8)
  V    version, schema, catalogue, stream and kind counts, data hash, `table meta`, whole-report and whole-file
       hashes that hold them: re-recorded with constants only (L-M1 extended, lead ruling L-A1)

and two reported sub-classes, which the spec's four classes do not name:

  S-G  (counted inside F) a line of a world made from the shipped data that holds only geography, chronology or a
       static data table: I-1 says it must not move, so its gate is F's (reading T-1 of the tests notes)
  syn  (counted inside F, column `syn`) a case on a synthetic geography (syn-N, stress-N, monsters-small-N, ...,
       map size 0). Its reference reads game/data today; it is F only if its C++ test reads a nine-kind root (the
       fixture root geo, or the kinds-off root). Where the test reads game/data it moves (reading T-2)
  t    (counted inside S-H or S-D, column `tuned`) a fixture TUNING applied over the shipped data root (orders-small,
       roads-sea, sites-small, ... on a 512 or 1024 world). Its name says fixture, but its history is made from
       game/data and gains the four kinds, so it moves unless its test is moved to the kinds-off root (reading T-2)

Comment and blank lines are class C and are not counted in a class.

The classification is a set of rules over the line's shape, not a run of the references: see RULES below and
`--rules`, which prints for every file the rule that classified it and whether that rule is a heuristic.

    python3 -B worldgen/tests/reference/p6_09a_golden_inventory.py                 the per-file table
    python3 -B worldgen/tests/reference/p6_09a_golden_inventory.py --rules         the rule of each file
    python3 -B worldgen/tests/reference/p6_09a_golden_inventory.py --lines CLASS [FILE ...]
                                                   the lines of a class (F, S-G, syn, S-H, S-D, V, t, C); `--max N`
    python3 -B worldgen/tests/reference/p6_09a_golden_inventory.py --families      case names by family, per file
    python3 -B worldgen/tests/reference/p6_09a_golden_inventory.py --self-test
"""
import os
import re
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
GOLDEN_DIR = os.path.join(REPO, "worldgen", "tests", "golden")

# 16 I-1: byte-identical on every shipped-data seed (the sky tables are "expected identical")
GEO_TABLES = frozenset((
    "pass", "climate", "biome", "region", "region_border", "region_biome", "rock_district", "layer",
    "race", "race_biome", "culture", "god", "age", "beast",
    "artifact_kind", "guild_kind", "quest_template", "quest_template_param", "plan_kit", "structure_kit",
    "structure_style", "creature_kind", "creature_rule", "sky_day",
    "sky_tide", "sky_constellation", "sky_star", "sky_line"))
V_TABLES = frozenset(("meta", "event_kind", "event_kind_role", "event_kind_value"))
HISTORY_TABLES = frozenset((
    "event", "event_participant", "event_cause", "event_value", "phase", "civilization", "settlement",
    "settlement_census", "region_control", "relation", "region_name", "beast_population", "monster", "monster_kind",
    "site", "race_relation", "settlement_race", "figure", "book", "faction", "artifact", "artifact_holding"))

# file -> (rule, heuristic?, note)
WHOLE = {
    "core_vectors.txt": ("F", False, "vectors of the deterministic core; no world"),
    "p3-02-names.txt": ("F", False, "keyed draws and names on hand inputs; no world"),
    "p3-01-data.txt": ("V", False, "content hashes of the three data roots (step 10, validation)"),
    "p0-worlds.txt": ("V", False, "whole-file hashes of the empty and pattern worlds: only meta and the catalogue move"),
    "p1-worlds.txt": ("S-H", False, "whole-file hashes of shipped worlds (step 10, validation)"),
    "p3-worlds.txt": ("S-H", False, "whole-file hashes of shipped worlds (step 10, validation)"),
}
GEOGRAPHY_FILES = frozenset("p1-0%d-%s.txt" % x for x in (
    (1, "elevation"), (2, "hydrology"), (3, "climate"), (4, "biomes"), (5, "resources"), (6, "regions")))
# every shipped-data line of these holds only what I-1 lists (rock reads geography; chronology and sky read no history)
STATIC_FILES = frozenset(("p3-03-chronology.txt", "p6-07a-rock.txt", "p6-08d-sky.txt"))
HISTORY_FILES_RE = re.compile(r"^(p3-0[4-7]|p4-0\d|p5-\d\d[ab]?|fa-0\d[a]?|p6-01-followups|p6-02)-?")
IDENTITY_RE = re.compile(r"-identity\.txt$")

HAND_RE = re.compile(r"^(h\d+[a-z]?-|t\d-)")
ROOT_RE = re.compile(r"(^small-|^small-neutral-|^designed-|^elevation-\d|ferry)")
SYN_RE = re.compile(
    r"^(syn-\d+|stress-\d+|norefuge-\d+|monsters-small-(fear-)?\d+|relations-small-\d+|rename-small-\d+|off-\d+|zero-\d+"
    r"|seam-.*|collision-.*|sched.*|E\d.*|tuned"
    r"|.*-stress-\d+|pantheon-(activity|acts|creators|cults|flare|followups|report)-\d+|depths-forced-\d+"
    r"|artifacts-(deep|h21)-\d+)$")
SHIPPED_RE = re.compile(
    r"^(geo-seed-\d+-\d+|geo-phrase-\d+|hist-[a-z0-9,-]+|seed-\d+-\d+|civs4-seed-\d+-\d+|sample-\d+-\d+"
    r"|shipped-\d+-\d+|shipped-\d+-s\d+|shipped-\d+-phrase|shipped-neutral-.*|shipped-\d+-s\d+-.*|p5-monsters-high-\d+)$")
TUNED_RE = re.compile(r"^[a-z][a-z0-9-]*-(\d+|W)-(512|1024|2048)$|^example-\d+-\d+(-ft\d+)?$")

SECTION_MEMBERS = frozenset(("table", "stat", "path", "betrayals", "B"))
V_CONSTANT_RE = re.compile(
    r"^constant (report_header|schema_refusal|generator\S*|schema\S*|kind_count|stream_count|streams|kinds|history_report\S*)( |$)")
# in a history golden only: catalogue rows, templates, saliences, stream and kind counts, report line lists
V_HISTORY_RE = re.compile(r"^(streams|kinds|kind|appended|template|salience|report_events|stats|summary|summary_order_pinned)( |$)")
VERSION_META_KEYS = frozenset(("generator_version", "schema_version", "content_hash", "format", "data_hash"))
HASH_RE = re.compile(r"^[0-9a-f]{64}$")


def family(name):
    """hand, root, syn (all F), shipped, tuned, or None when the token is not a case name."""
    if HAND_RE.search(name):
        return "hand"
    if ROOT_RE.search(name):
        return "root"
    if SYN_RE.match(name):
        return "syn"
    if SHIPPED_RE.match(name):
        return "shipped"
    if TUNED_RE.match(name):
        return "tuned"
    return None


def is_history_file(f):
    return bool(HISTORY_FILES_RE.match(f)) and not IDENTITY_RE.search(f)


def table_class(fam, table, fname=""):
    if table in V_TABLES:
        return "V"
    if fam in ("hand", "root", "syn"):
        return "F"
    if table in GEO_TABLES:
        return "S-G"
    if is_history_file(fname):   # a history golden names its own row sets (factions, sworn, events, ...)
        return "S-H"
    return "S-H" if table in HISTORY_TABLES else "S-D"


class FileState:
    def __init__(self, fname):
        self.fname = fname
        self.case = None
        self.fams = {}
        self.rules = set()
        self.last_fam = None

    def note(self, name, fam):
        self.fams.setdefault(fam or "none", set()).add(name)


def classify(st, line):
    """(class, tuned?) of one line."""
    f = st.fname
    st.last_fam = None
    if not line.strip() or line.startswith("#"):
        return "C", False
    if f in WHOLE:
        st.rules.add("whole file")
        return WHOLE[f][0], False
    t = line.split()
    name, rest, header = None, [], False
    if t[0] == "case" and len(t) > 1:
        name, rest = t[1], t[2:]
        st.case = name
        header = not rest or family(name) is not None and (len(t) == 2 or not HASH_RE.match(t[-1]) and t[2:3] != ["table"])
    elif t[0] in ("world", "fixture") and len(t) > 2 and family(t[1]) is not None:
        name, rest, header = t[1], [], True
    elif t[0] in ("detail", "history") and len(t) > 2 and family(t[1]) is not None:
        name, rest = t[1], (t[2:] if t[0] == "detail" else ["report"] + t[2:])
    elif family(t[0]) is not None:
        name, rest = t[0], t[1:]
    elif st.case is not None and t[0] in SECTION_MEMBERS:
        name, rest = st.case, t
    if name is None:
        if V_CONSTANT_RE.match(line) or is_history_file(f) and V_HISTORY_RE.match(line):
            st.rules.add("global catalogue, count or report-format line -> V (heuristic)")
            return "V", False
        st.rules.add("global line (vector, grid, field, reader, formula) -> F")
        return "F", False
    fam = family(name)
    st.last_fam = fam
    st.note(name, fam)
    if fam is None:   # a `case` line whose name no family knows: a hand grid or unit case
        st.rules.add("case of no world family (hand grid or unit) -> F")
        return "F", False
    tuned = fam == "tuned"
    if f in GEOGRAPHY_FILES:
        st.rules.add("geography golden: shipped tuning -> S-G, fixture root -> F")
        return ("S-G" if fam in ("shipped", "tuned") else "F"), False
    kind = rest[0] if rest else ""
    if kind in ("schema", "file"):
        st.rules.add("schema or file hash -> V")
        return "V", False
    if kind in ("table", "layer") and len(rest) > 1:
        cls = "S-G" if kind == "layer" and fam in ("shipped", "tuned") else table_class(fam, rest[1], f)
        if kind == "layer" and fam not in ("shipped", "tuned"):
            cls = "F"
        st.rules.add("table or layer hash by table name")
        return cls, tuned and cls in ("S-H", "S-D")
    if kind == "meta" and len(rest) > 1 and rest[1].split("=")[0] in VERSION_META_KEYS:
        st.rules.add("meta line of a version key -> V")
        return "V", False
    if kind in ("summary", "full") and len(rest) == 2 and HASH_RE.match(rest[1]):
        if fam in ("hand", "root", "syn"):
            st.rules.add("whole-report hash of a fixture -> V (the header holds the format and versions)")
            return "V", False
        return "S-H", tuned
    if fam in ("hand", "root", "syn"):
        st.rules.add("fixture case by its name -> F (heuristic: the family is read from the case name)")
        return "F", False
    if f in STATIC_FILES:
        st.rules.add("shipped case of a stage that reads no history -> S-G")
        return "S-G", False
    if IDENTITY_RE.search(f):
        cls = "S-D"
    else:
        cls = "S-H" if is_history_file(f) else "S-D"
    st.rules.add("shipped or tuned case by its name -> %s (heuristic: the family is read from the case name)" % cls)
    return cls, tuned


def scan(fname):
    st = FileState(fname)
    out = []
    with open(os.path.join(GOLDEN_DIR, fname), encoding="utf-8", newline="") as fh:
        for i, line in enumerate(fh.read().split("\n")):
            cls, tuned = classify(st, line)
            out.append((i + 1, cls, tuned, line, cls == "F" and st.last_fam == "syn"))
    if out and out[-1][3] == "":
        out.pop()   # the empty string after the last LF
    return st, out


def files():
    return sorted(x for x in os.listdir(GOLDEN_DIR) if x.endswith(".txt"))


COLS = ("F", "S-G", "S-H", "S-D", "V")


def counts(lines):
    c = dict.fromkeys(COLS + ("C", "tH", "tD", "syn"), 0)
    for _n, cls, tuned, _l, syn in lines:
        c[cls] += 1
        c["syn"] += 1 if syn else 0
        if tuned:
            c["tH" if cls == "S-H" else "tD"] += 1
    return c


def table_text():
    o = ["%-26s %7s %7s %7s %7s %7s %7s %7s %7s %7s  %s" % ("file", "lines", "F", "(S-G)", "(syn)", "S-H", "(tuned)", "S-D",
                                                             "(tuned)", "V", "note")]
    tot = dict.fromkeys(COLS + ("C", "tH", "tD", "syn", "n"), 0)
    for f in files():
        st, lines = scan(f)
        c = counts(lines)
        n = sum(c[k] for k in COLS)
        note = WHOLE[f][2] if f in WHOLE else ("identity record of a past version: not re-recorded, its test narrowed to "
                                               "the I-1 lines (step 9)" if IDENTITY_RE.search(f) else "")
        o.append("%-26s %7d %7d %7d %7d %7d %7d %7d %7d %7d  %s" % (f, n, c["F"] + c["S-G"], c["S-G"], c["syn"], c["S-H"],
                                                                   c["tH"], c["S-D"], c["tD"], c["V"], note))
        for k in c:
            tot[k] += c[k]
        tot["n"] += n
    o.append("%-26s %7d %7d %7d %7d %7d %7d %7d %7d %7d  (%d comment or blank lines besides)" % (
        "total", tot["n"], tot["F"] + tot["S-G"], tot["S-G"], tot["syn"], tot["S-H"], tot["tH"], tot["S-D"], tot["tD"],
        tot["V"], tot["C"]))
    return "\n".join(o) + "\n"


def rules_text():
    o = []
    for f in files():
        st, _lines = scan(f)
        for r in sorted(st.rules):
            o.append("%-26s %s" % (f, r))
    return "\n".join(o) + "\n"


def families_text():
    o = []
    for f in files():
        st, _lines = scan(f)
        for fam in sorted(st.fams):
            names = sorted(st.fams[fam])
            o.append("%-26s %-8s %d: %s" % (f, fam, len(names), " ".join(names[:12]) + (" ..." if len(names) > 12 else "")))
    return "\n".join(o) + "\n"


def lines_text(cls, only, limit):
    o = []
    for f in files():
        if only and f not in only:
            continue
        _st, lines = scan(f)
        n = 0
        for num, c, tuned, line, syn in lines:
            hit = (cls == "t" and tuned) or (cls == "syn" and syn) or c == cls or (cls == "F" and c == "S-G")
            if hit:
                n += 1
                if limit and n > limit:
                    continue
                o.append("%s:%d:%s" % (f, num, line))
        if limit and n > limit:
            o.append("%s: ... %d more" % (f, n - limit))
    return "\n".join(o) + ("\n" if o else "")


def self_test():
    bad = 0

    def eq(what, got, want):
        nonlocal bad
        if got != want:
            print("FAIL: %s: %r != %r" % (what, got, want))
            bad += 1
    for name, fam in (("h1-war-and-ruin", "hand"), ("h3b-runaway-2", "hand"), ("t2-markers", "hand"),
                      ("small-128-s8", "root"), ("designed-0-shipped", "root"), ("plans-ferry-251-512", "root"),
                      ("ferry-57-1024", "root"), ("syn-4", "syn"), ("stress-12", "syn"), ("monsters-small-7", "syn"),
                      ("monsters-small-fear-2", "syn"), ("zero-1", "syn"), ("artifacts-small-a-stress-13", "syn"),
                      ("pantheon-acts-5", "syn"), ("depths-forced-48", "syn"), ("seam-0-2000-elf,orc", "syn"),
                      ("geo-seed-0-512", "shipped"), ("geo-phrase-512", "shipped"), ("hist-conflict-civs4-512", "shipped"),
                      ("hist-races-elf-orc-1024", "shipped"), ("shipped-42-1024", "shipped"), ("seed-0-1024", "shipped"),
                      ("civs4-seed-12-1024", "shipped"), ("sample-42-1024", "shipped"),
                      ("p5-monsters-high-1024", "shipped"), ("shipped-512-phrase", "shipped"),
                      ("orders-small-0-512", "tuned"), ("zero-0-512", "tuned"), ("roads-sea-W-512", "tuned"),
                      ("roads-sea-8-512", "tuned"), ("pantheon-small-3-512", "tuned"), ("holds-r2-0-512", "tuned"),
                      ("example-42-1024-ft500", "tuned"), ("vector", None), ("grid", None), ("table", None)):
        eq("family " + name, family(name), fam)
    st = FileState("fa-04-orders.txt")
    eq("section header", classify(st, "case orders-small-0-512 orders-small 0 512"), ("S-H", True))
    eq("section table", classify(st, "table factions 4 " + "0" * 64), ("S-H", True))
    eq("section catalogue", classify(st, "table event_kind 141 " + "0" * 64), ("V", False))
    eq("global vector", classify(st, "vector founders 12 " + "0" * 64), ("F", False))
    eq("global kinds", classify(st, "kinds 141"), ("V", False))
    st = FileState("p6-09d-identity.txt")
    eq("identity geo", classify(st, "shipped-0-1024 table region " + "0" * 64), ("S-G", False))
    eq("identity layer", classify(st, "shipped-0-1024 layer elevation " + "0" * 64), ("S-G", False))
    eq("identity history", classify(st, "shipped-0-1024 table event " + "0" * 64), ("S-H", False))
    eq("identity derived", classify(st, "shipped-0-1024 table road " + "0" * 64), ("S-D", False))
    eq("identity schema", classify(st, "shipped-0-1024 schema " + "0" * 64), ("V", False))
    st = FileState("p3-07-report.txt")
    eq("fixture report hash", classify(st, "h1-war-and-ruin summary " + "0" * 64), ("V", False))
    eq("fixture table", classify(st, "h1-war-and-ruin table age " + "0" * 64), ("F", False))
    eq("fixture meta", classify(st, "h1-war-and-ruin table meta " + "0" * 64), ("V", False))
    eq("shipped stats", classify(st, "seed-0-1024 stats wars 25"), ("S-H", False))
    st = FileState("p1-04-biomes.txt")
    eq("geography shipped", classify(st, "shipped-512-s42 layer biome " + "0" * 64), ("S-G", False))
    eq("geography small", classify(st, "small-128-s1 layer biome " + "0" * 64), ("F", False))
    st = FileState("p6-04-sites.txt")
    eq("derived shipped", classify(st, "case shipped-0-1024 rows 101 164 31 103"), ("S-D", False))
    eq("derived tuned", classify(st, "case sites-small-0-512 rows 106 148 23 108"), ("S-D", True))
    eq("derived grid", classify(st, "grid 3 dungeon 1 2 3"), ("F", False))
    total = 0
    for f in files():
        _st, lines = scan(f)
        with open(os.path.join(GOLDEN_DIR, f), encoding="utf-8", newline="") as fh:
            want = fh.read().count("\n")
        eq("every line of %s classified once" % f, len(lines), want)
        total += len(lines)
    print("p6_09a_golden_inventory self-test: %d files, %d lines, %d failures" % (len(files()), total, bad))
    return 1 if bad else 0


def main(argv):
    if "--self-test" in argv:
        return self_test()
    if "--rules" in argv:
        sys.stdout.write(rules_text())
        return 0
    if "--families" in argv:
        sys.stdout.write(families_text())
        return 0
    if "--lines" in argv:
        i = argv.index("--lines")
        cls = argv[i + 1]
        limit = 0
        rest = argv[i + 2:]
        if "--max" in rest:
            j = rest.index("--max")
            limit = int(rest[j + 1])
            del rest[j:j + 2]
        if cls not in COLS + ("t", "syn", "C"):
            print("unknown class " + cls)
            return 2
        sys.stdout.write(lines_text(cls, set(rest), limit))
        return 0
    sys.stdout.write(table_text())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
